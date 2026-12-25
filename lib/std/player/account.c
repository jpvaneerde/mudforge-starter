// The account commands: sign-in names, email and passwords. Inherited by the player.

string name;
nosave string new_email;

// ---------- account ----------

// who sign-ins and the email address belong to: the account, or this character if it has none
private string acct_key() {
    string owner = "/daemon/acct_d"->account_of(name);
    return owner ? owner : name;
}

string query_account() { return "/daemon/acct_d"->account_of(name); }

private int account_cmd(string arg) {
    string owner = "/daemon/acct_d"->account_of(name);
    string email = "/obj/accounts"->email_of(acct_key());
    string *linked = "/obj/accounts"->providers_of(acct_key());
    if (arg && sscanf(arg, "convert %s", arg) == 1) {
        if (owner)
            return notify_fail("/daemon/message_d"->text("player_this_character_is_already", ({ capitalize(owner) })) + "\n");
        arg = lower_case(arg);
        if (!"/daemon/acct_d"->convert(name, arg, password_hash))
            return notify_fail("/daemon/message_d"->text("player_that_account_name_can", ({  })) + "\n");
        write("/daemon/message_d"->text("player_done_next_time_log", ({ capitalize(arg), capitalize(name) })) + "\n");
        return 1;
    }
    write("/daemon/message_d"->text("account_character", ({ capitalize(name), (owner ? "/daemon/message_d"->text("account_account", ({ capitalize(owner) })) : "") })) + "\n");
    if (!owner)
        write("/daemon/message_d"->text("player_to_put_this_character", ({  })) + "\n");
    write("/daemon/message_d"->text("account_email", ({ (email ? email + ("/obj/accounts"->is_verified(acct_key()) ? "/daemon/message_d"->text("account_verified", ({ })) : "/daemon/message_d"->text("account_not_verified", ({ }))) : "/daemon/message_d"->text("word_none", ({ }))) })) + "\n");
    write("/daemon/message_d"->text("account_linked", ({ (sizeof(linked) ? implode(linked, ", ") : "/daemon/message_d"->text("word_nothing", ({ }))) })) + "\n");
    return 1;
}

// "link google", then "link <code from the web page>"
private int link_cmd(string arg) {
    mixed result;
    string url;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("account_link_what", ({ implode(auth_providers(), "/daemon/message_d"->text("account_or", ({ }))) })) + "\n");
    if (member(auth_providers(), lower_case(arg)) >= 0) {
        url = auth_start(lower_case(arg));
        write(url ? "/daemon/message_d"->text("account_open_this_link_in", ({ url })) + "\n" : "/daemon/message_d"->text("account_sign_in_is_busy", ({ })) + "\n");
        return 1;
    }
    result = auth_confirm(arg);
    if (!mapp(result)) {
        write(result == 0 ? "/daemon/message_d"->text("account_that_isn_t_the", ({ })) + "\n" : "/daemon/message_d"->text("account_nothing_to_confirm_start", ({ })) + "\n");
        return 1;
    }
    if (!"/obj/accounts"->link(acct_key(), result["key"])) {
        write("/daemon/message_d"->text("account_that_account_is_already_used", ({ result["provider"] })) + "\n");
        return 1;
    }
    write("/daemon/message_d"->text("account_your_sign_in_is_now", ({ result["provider"] })) + "\n");
    if (result["verified"]) {
        string current = "/obj/accounts"->email_of(acct_key());
        if (!current || current == result["email"])
            "/obj/accounts"->set_email(acct_key(), result["email"], 1);
    }
    return 1;
}

private int unlink_cmd(string provider) {
    if (!provider || !"/obj/accounts"->unlink(acct_key(), lower_case(provider)))
        return notify_fail("/daemon/message_d"->text("player_that_isn_t_linked", ({  })) + "\n");
    write("/daemon/message_d"->text("player_unlinked_you_can_still", ({  })) + "\n");
    return 1;
}

// changing the address needs the password, so a left-open session can't take over
private int email_cmd(string address) {
    address = "/obj/accounts"->clean_email(address);
    if (!address)
        return notify_fail("/daemon/message_d"->text("login_usage_email_address", ({  })) + "\n");
    new_email = address;
    write("/daemon/message_d"->text("account_your_password", ({ })));
    input_to("email_password", 1);
    return 1;
}

private void email_password(string password) {
    int left = "/daemon/guess_d"->query_wait(name, query_ip(this_object()));
    if (left) {
        "/daemon/message_d"->send(this_object(), left < 120 ? "login_wait_seconds" : "login_wait_minutes", ({ left < 120 ? left : (left + 59) / 60 }));
        new_email = 0;
        return;
    }
    "/daemon/guess_d"->tried(name, query_ip(this_object()));
    check_password(password, password_hash, "verified");
}

private void confirm_email(int ok) {
    if (ok)
        "/daemon/guess_d"->right(name, query_ip(this_object()));
    if (!ok)
        "/daemon/message_d"->send(this_object(), "account_wrong_password", ({ }));
    else if (mail_enabled() && "/obj/accounts"->can_claim(acct_key(), new_email)) {
        // a confirmed address stays until the new one is confirmed too
        if (!"/obj/accounts"->is_verified(acct_key()))
            "/obj/accounts"->set_email(acct_key(), new_email, 0);
        send_code(new_email);
    } else if (!mail_enabled() && "/obj/accounts"->set_email(acct_key(), new_email, 0))
        "/daemon/message_d"->send(this_object(), "account_email_set_to", ({ new_email }));
    else
        "/daemon/message_d"->send(this_object(), "account_that_address_can_t_be", ({ }));
    new_email = 0;
}

private void send_code(string address) {
    if ("/daemon/post_d"->code("confirm", acct_key(), address))
        "/daemon/message_d"->send(this_object(), "account_a_code_has_been_sent", ({ address }));
    else
        "/daemon/message_d"->send(this_object(), "account_no_mail_was_sent_wait", ({ }));
}

// "verify" sends a code to your address, "verify <code>" confirms it
private int verify_cmd(string code) {
    mixed address;
    if (!mail_enabled())
        return notify_fail("/daemon/message_d"->text("login_this_game_doesn_t", ({  })) + "\n");
    if (code) {
        address = mail_check("confirm", acct_key(), code);
        if (address == 0)
            write("/daemon/message_d"->text("login_that_isn_t_the", ({  })) + "\n");
        else if (address == -1)
            write("/daemon/message_d"->text("login_no_code_is_waiting", ({  })) + "\n");
        else if ("/obj/accounts"->set_email(acct_key(), address, 1))
            write("/daemon/message_d"->text("login_is_confirmed", ({ address })) + "\n");
        else
            write("/daemon/message_d"->text("login_that_address_can_t", ({  })) + "\n");
        return 1;
    }
    address = "/obj/accounts"->email_of(acct_key());
    if (!address)
        return notify_fail("/daemon/message_d"->text("login_set_an_address_first", ({  })) + "\n");
    if ("/obj/accounts"->is_verified(acct_key()))
        write("/daemon/message_d"->text("login_is_already_confirmed", ({ address })) + "\n");
    else
        send_code(address);
    return 1;
}

// "colour off" for clients that show odd characters instead
// A couple of seconds in, the client has said what it is: a screen reader turns its mode on.
void client_ready() {
    mapping c = query_client(this_object());
    if (!trusted())
        return;
    if (!reader_set && c["screen_reader"] && !reader_mode) {
        reader_mode = 1;
        this_object()->use_colours();
        write("/daemon/message_d"->text("player_your_client_reports_a", ({  })) + "\n");
    }
}

int query_reader_mode() { return reader_mode; }

