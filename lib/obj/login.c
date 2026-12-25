// Logs someone in: by character name or email with a password, or through Google or Microsoft.
#define ACCOUNTS "/obj/accounts"
#define ACCT "/daemon/acct_d"

nosave object player;
nosave string name;
nosave int tries;
nosave string email;        // typed by a new player who chooses a password
nosave mapping identity;    // what Google or Microsoft told us
nosave int linking;         // asking for a password to attach that identity
nosave int resetting;       // choosing a new password after a reset
nosave string acct;         // the account being signed in to
nosave int pick;
nosave string fresh;        // a character being made
nosave string language;     // chosen here with 'language <code>'
string query_language() { return language; }
nosave string people;
nosave string *peoples;
nosave string *paths;
nosave string *start;       // people and class chosen for a new character
nosave mixed *steps;        // the steps of /etc/login.txt that this game has
nosave int step;            // which one a new character is on
nosave string path;         // the class chosen
nosave mapping chosen;      // key : answer, from the 'choose' steps
nosave string entered;      // the password just typed, so a temporary one isn't kept

// No place left for another player: the last ones are the staff's (staff_places in rules.txt, but of a small server at most a quarter).
private int is_full() { return free_places() <= min("/obj/rules"->tune("staff_places", 5), all_places() / 4); }

// someone new hears it before choosing a name and a password
private int no_room(string who) {
    if (!is_full() || who && who == query_admin())
        return 0;
    write("/daemon/message_d"->text("login_full_now", ({ })) + "\n");
    return 1;
}

private void ask_name() {
    string *providers = auth_providers(), *tongues = "/daemon/message_d"->query_languages();
    if (sizeof(tongues) > 1)
        write("/daemon/message_d"->text("login_languages", ({ implode(map(tongues, (: $1 + " " + "/daemon/message_d"->language_name($1) :)), ", ") })));
    write("/daemon/message_d"->text("login_name_or_emailnew_here", ({ (sizeof(providers) ? "/daemon/message_d"->text("login_or_type", ({ implode(providers, "/daemon/message_d"->text("login_or", ({ }))) })) : "") })));
    input_to("get_name");
}

private void logon() {
    set_wrap("/obj/rules"->tune_text("wrap_text", "auto") == "off" ? 0 : -1);
    call_out("expire", 120);
    write("/daemon/message_d"->text("login_welcome_to", ({ "/obj/rules"->query_game_name() })) + "\n");
    no_room(0);
    ask_name();
}

// the player object found a save that cannot be read: say so, and touch nothing
void save_damaged(string who) {
    if (previous_object() != player)
        return;
    write("/daemon/message_d"->text("login_save_damaged", ({ capitalize(who) })) + "\n");
    "/daemon/admin_d"->caught("data.log", "the save of " + who + " is damaged: put back /data/players/" + who + ".o from /data/backup");
    call_out("give_up", 1);
}

void give_up() {
    if (player)
        destruct(player);
    destruct(this_object());
}

private void open_player(string who) {
    name = who;
    player = clone_object("/obj/player");
}

private void ask_password() {
    write("/daemon/message_d"->text("login_password", ({ })));
    input_to("get_password", 1);
}

private void get_name(string s) {
    string code;
    s = lower_case(s);
    if (sscanf(s, "language %s", code) == 1 && "/daemon/message_d"->language_name(code)) {
        language = code;
        ask_name();
        return;
    }
    if (member(auth_providers(), s) >= 0) {
        start_sign_in(s);
        return;
    }
    if (s == "newaccount" && no_room(0)) {
        ask_name();
        return;
    }
    if (s == "newaccount") {
        write("/daemon/message_d"->text("login_choose_an_account_name", ({ })));
        input_to("new_acct_name");
        return;
    }
    if (ACCT->exists(s)) {
        acct = s;
        write("/daemon/message_d"->text("login_password", ({ })));
        input_to("get_acct_password", 1);
        return;
    }
    if (strsrch(s, "@") >= 0) {
        string who = ACCOUNTS->owner_of_email(s);
        if (!who) {
            // answer like a real account, so addresses can't be probed
            write("/daemon/message_d"->text("login_password", ({ })));
            input_to("no_such_account", 1);
            return;
        }
        if (ACCT->exists(who)) {
            acct = who;
            write("/daemon/message_d"->text("login_password", ({ })));
            input_to("get_acct_password", 1);
            return;
        }
        open_player(who);
        player->load(who);
        ask_password();
        return;
    }
    if (!regexp(s, "^[a-z]{3,16}$") || s == "google" || s == "microsoft" || s == "newaccount") {
        write("/daemon/message_d"->text("login_use_letters", ({  })) + "\n");
        ask_name();
        return;
    }
    if (ACCT->account_of(s)) {
        write("/daemon/message_d"->text("login_that_character_belongs_to", ({  })) + "\n");
        ask_name();
        return;
    }
    if (!legacy_login()) {
        write("/daemon/message_d"->text("login_there_is_no_such", ({  })) + "\n");
        ask_name();
        return;
    }
    open_player(s);
    if (player->load(s))
        ask_password();
    else if (kept_name(s) || no_room(s))
        ask_name();
    else {
        write("/daemon/message_d"->text("login_new_character_choose_a", ({ })));
        input_to("new_password", 1);
    }
}

private void no_such_account(string s) {
    if (s == "forgot" && mail_enabled()) {
        // same answer as for a real account
        name = 0;
        ask_reset_code();
        return;
    }
    write("/daemon/message_d"->text("login_wrong_password", ({  })) + "\n");
    destruct(this_object());
}

// ----- new characters -----

// A new password is typed hidden, so it is asked for once more (password_twice in game.txt).
nosave string once;          // what was typed the first time
nosave string once_for;      // which question that was, and who takes the hash
nosave string once_to;
private void ask_twice(string s, string question, string to) {
    if ("/daemon/config_d"->get("password_twice") == "0") {
        hash_password(s, to);
        return;
    }
    once = s;
    once_for = question;
    once_to = to;
    write("/daemon/message_d"->text("login_password_again", ({ })));
    input_to("same_password", 1);
}
private void same_password(string s) {
    string first = once;
    once = 0;
    if (s != first) {
        write("/daemon/message_d"->text("login_password_differs", ({ })));
        input_to(once_for, 1);
        return;
    }
    hash_password(s, once_to);
}

private void new_password(string s) {
    if (strlen(s) < 8) {
        write("/daemon/message_d"->text("login_at_least_characters", ({ })));
        input_to("new_password", 1);
        return;
    }
    if (resetting && s == entered) {
        write("/daemon/message_d"->text("login_choose_a_different_one", ({ })));
        input_to("new_password", 1);
        return;
    }
    ask_twice(s, "new_password", "hashed");
}

// Called by the driver. previous_object() is 0 then, and never for a call from other code.
void hashed(mixed hash) {
    if (!called_by_driver() || !stringp(hash))
        return;
    if (resetting) {
        set_new_password(hash);
        return;
    }
    // someone may have created the name while we waited
    if (find_player(name) || player->load(name)) {
        write("/daemon/message_d"->text("login_that_name_was_just", ({  })) + "\n");
        give_up();
        return;
    }
    player->set_password(hash);
    // exist on disk before anything is recorded against the name
    player->save_me();
    if (identity) {
        finish_sign_up();
        return;
    }
    write("/daemon/message_d"->text("login_email_to_sign_in", ({ })));
    input_to("new_email");
}

private void new_email(string s) {
    if (s != "") {
        email = ACCOUNTS->clean_email(s);
        // an address someone only typed in goes to whoever can receive mail there
        if (!email || !(ACCOUNTS->set_email(name, email, 0) || mail_enabled() && ACCOUNTS->can_claim(name, email))) {
            write("/daemon/message_d"->text("login_that_address_can_t2", ({ })));
            input_to("new_email");
            return;
        }
        if (mail_enabled() && "/daemon/post_d"->code("confirm", name, email))
            write("/daemon/message_d"->text("login_a_code_has_been", ({ email })) + "\n");
    }
    enter();
}

// ----- accounts: one login, up to five characters -----

private void show_menu();
private void start_reset();
private void choose_name();
private void begin_steps();
private void make_character();

private int name_ok(string s) {
    return regexp(s, "^[a-z]{3,16}$") && member(({ "google", "microsoft", "newaccount" }), s) < 0;
}

// The administrator's name is kept for whoever runs the game: it can be taken on the machine itself, or from elsewhere with
// the code that the server writes in its log ("name code"). These two take the code off the name, and judge it.
nosave string claim;
private string plain_name(string s) {
    string who, code;
    s = lower_case(s);
    claim = 0;
    if (query_admin() == "" || sscanf(s, "%s %s", who, code) != 2 || who != query_admin())
        return s;
    claim = code;
    return who;
}
private int kept_name(string s) {
    string from = query_ip(this_object());
    if (s != query_admin() && "/daemon/text_d"->is_kept_name(s)) {
        write("/daemon/message_d"->text("login_name_not_allowed", ({ capitalize(s) })) + "\n");
        return 1;
    }
    if (query_admin() == "" || s != query_admin() || from && (strsrch(from, "127.") == 0 || from == "::1") || admin_code(claim))
        return 0;
    write("/daemon/message_d"->text("login_kept_name", ({ capitalize(s), s })) + "\n");
    return 1;
}

// is there a character file under this name?
private int character_exists(string s) {
    int found;
    open_player(s);
    found = player->load(s);
    destruct(player);
    player = 0;
    return found;
}

private void new_acct_name(string s) {
    s = plain_name(s);
    if (!name_ok(s)) {
        write("/daemon/message_d"->text("login_use_letters_account_name", ({ })));
        input_to("new_acct_name");
        return;
    }
    if (ACCT->exists(s) || !ACCT->name_free(s, "") || character_exists(s)) {
        write("/daemon/message_d"->text("login_that_name_is_taken", ({ })));
        input_to("new_acct_name");
        return;
    }
    if (kept_name(s)) {
        input_to("new_acct_name");
        return;
    }
    acct = s;
    write(identity ? "/daemon/message_d"->text("login_choose_a_password_too", ({ identity["provider"] }))
                   : "/daemon/message_d"->text("login_choose_a_password_at", ({ })));
    input_to("new_acct_password", 1);
}

private void new_acct_password(string s) {
    if (strlen(s) < 8) {
        write("/daemon/message_d"->text("login_at_least_characters", ({ })));
        input_to("new_acct_password", 1);
        return;
    }
    ask_twice(s, "new_acct_password", "acct_hashed");
}

void acct_hashed(mixed hash) {
    if (!called_by_driver() || !stringp(hash))
        return;
    if (!ACCT->create_account(acct, hash)) {
        write("/daemon/message_d"->text("login_that_name_was_just", ({  })) + "\n");
        give_up();
        return;
    }
    "/daemon/guess_d"->right(acct, query_ip(this_object()));
    if (identity) {
        // the provider vouches for the address
        if (identity["email"] != "")
            ACCOUNTS->set_email(acct, identity["email"], identity["verified"]);
        ACCOUNTS->link(acct, identity["key"]);
        write("/daemon/message_d"->text("login_your_sign_in_is_linked", ({ identity["provider"] })) + "\n");
    }
    write("/daemon/message_d"->text("login_account_created_it_can", ({ capitalize(acct), ACCT->query_max() })) + "\n");
    show_menu();
}

// after too many wrong passwords the next try has to wait (see /daemon/guess_d); 1 if this one comes too soon
private int too_soon(string who, string again) {
    int left = "/daemon/guess_d"->query_wait(who, query_ip(this_object()));
    if (!left) {
        "/daemon/guess_d"->tried(who, query_ip(this_object()));
        return 0;
    }
    write("/daemon/message_d"->text(left < 120 ? "login_wait_seconds" : "login_wait_minutes", ({ left < 120 ? left : (left + 59) / 60 })) + "\n");
    if (++tries >= 3) {
        give_up();
        return 1;
    }
    write("/daemon/message_d"->text("login_password", ({ })));
    input_to(again, 1);
    return 1;
}

private void get_acct_password(string s) {
    if (s == "forgot" && mail_enabled()) {
        name = acct;
        start_reset();
        return;
    }
    if (s == "" && linking) {
        linking = 0;
        acct = 0;
        choose_name();
        return;
    }
    if (too_soon(acct, "get_acct_password"))
        return;
    entered = s;
    check_password(s, ACCT->hash_of(acct), "acct_checked");
}

// the client can show more than text: tell it how this game wants to look
void gmcp_ready() {
    if (called_by_driver())
        gmcp("Client.Setup", "/daemon/web_d"->setup());
}

void acct_checked(int ok) {
    if (!called_by_driver())
        return;
    if (!ok) {
        tries++;
        write("/daemon/message_d"->text("login_wrong_password2", ({ (mail_enabled() ? "/daemon/message_d"->text("login_type_forgot_to_reset", ({ })) : "") })) + "\n");
        if (tries >= 3) {
            give_up();
            return;
        }
        write("/daemon/message_d"->text("login_password", ({ })));
        input_to("get_acct_password", 1);
        return;
    }
    tries = 0;
    "/daemon/guess_d"->right(acct, query_ip(this_object()));
    if (linking) {
        linking = 0;
        ACCOUNTS->link(acct, identity["key"]);
        ACCOUNTS->set_email(acct, identity["email"], 1);
        write("/daemon/message_d"->text("login_your_sign_in_is_now", ({ identity["provider"] })) + "\n");
    }
    // an admin gave this account a temporary password
    if (ACCT->must_change(acct)) {
        name = acct;
        resetting = 1;
        write("/daemon/message_d"->text("login_your_password_was_reset2", ({ })));
        input_to("new_password", 1);
        return;
    }
    show_menu();
}

// the Waiting Hall: the account's characters stand about the room and you choose one
private string *spots = ({ "by the door" });   // from hall_spots and hall_poses in /etc/game.txt
private string *poses = ({ "waits" });

// a character's details, from a copy loaded for the purpose; 0 when it was never played
private mapping glance(string who) {
    object temp = clone_object("/obj/player");
    mapping info = 0;
    if (temp->load(who))
        info = ([ "level": temp->query_level(), "race": temp->race_name(),
                  "class": temp->query_profession() ? temp->class_name(temp->query_profession()) : temp->has_classes() ? "/daemon/message_d"->text("word_newcomer", ({ })) : "/daemon/message_d"->text("word_adventurer", ({ })) ]);
    destruct(temp);
    return info;
}

private void show_menu() {
    spots = "/daemon/config_d"->get_list("hall_spots");
    poses = "/daemon/config_d"->get_list("hall_poses");
    if (!sizeof(spots))
        spots = ({ "here" });
    if (!sizeof(poses))
        poses = ({ "waits" });
    string *list = ACCT->chars_of(acct);
    mapping info;
    remove_call_out("expire");
    call_out("expire", 900);
    write("/daemon/message_d"->text("login_the_waiting_hall", ({  })) + "\n");
    write("/daemon/message_d"->text("login_a_round_hall_of", ({  })) + "\n");
    if (!sizeof(list))
        write("/daemon/message_d"->text("login_the_hall_is_empty", ({  })) + "\n");
    for (int i = 0; i < sizeof(list); i += 1) {
        info = glance(list[i]);
        if (info)
            write("/daemon/message_d"->text("login_a_level", ({ i + 1, capitalize(list[i]), info["level"], info["race"], info["class"], poses[i % sizeof(poses)], spots[i % sizeof(spots)] })) + "\n");
        else
            write("/daemon/message_d"->text("login_who_has_not_yet", ({ i + 1, capitalize(list[i]), spots[i % sizeof(spots)] })) + "\n");
    }
    write("/daemon/message_d"->text("login_account_of_places", ({ capitalize(acct), sizeof(list), ACCT->query_max() })) + "\n");
    write("/daemon/message_d"->text("login_say_who_you_will", ({ (sizeof(list) < ACCT->query_max() ? "/daemon/message_d"->text("login_new_for_a_new", ({ })) : "") })));
    input_to("menu_choice");
}

// a name, a number or the start of a name: which of the account's characters
private string who_is(string arg) {
    string *list = ACCT->chars_of(acct);
    int n;
    if (!arg || arg == "")
        return 0;
    if (sscanf(arg, "%d", n) == 1)
        return n >= 1 && n <= sizeof(list) ? list[n - 1] : 0;
    foreach (string each in list)
        if (strsrch(each, arg) == 0)
            return each;
    return 0;
}

// the account's email address and Google or Microsoft sign-ins, managed from the hall
private void hall_account(string verb, string rest) {
    mixed address, result;
    string *linked;
    string url;
    if (verb == "account") {
        address = ACCOUNTS->email_of(acct);
        linked = ACCOUNTS->providers_of(acct);
        write("/daemon/message_d"->text("login_account_email_linked", ({ capitalize(acct), (address ? address + (ACCOUNTS->is_verified(acct) ? "/daemon/message_d"->text("login_verified", ({ })) : "/daemon/message_d"->text("login_not_verified", ({ }))) : "/daemon/message_d"->text("word_none", ({ }))), (sizeof(linked) ? implode(linked, ", ") : "/daemon/message_d"->text("word_nothing", ({ }))) })) + "\n");
        write("/daemon/message_d"->text("login_email_address_verify_link", ({  })) + "\n");
        return;
    }
    if (verb == "email") {
        address = ACCOUNTS->clean_email(rest);
        if (!address)
            write("/daemon/message_d"->text("login_usage_email_address", ({  })) + "\n");
        else if (mail_enabled() && ACCOUNTS->can_claim(acct, address)) {
            if (!ACCOUNTS->is_verified(acct))
                ACCOUNTS->set_email(acct, address, 0);
            if ("/daemon/post_d"->code("confirm", acct, address))
                write("/daemon/message_d"->text("login_a_code_has_been", ({ address })) + "\n");
            else
                write("/daemon/message_d"->text("login_mail_is_busy_try", ({  })) + "\n");
        } else if (!mail_enabled() && ACCOUNTS->set_email(acct, address, 0))
            write("/daemon/message_d"->text("login_email_set_to", ({ address })) + "\n");
        else
            write("/daemon/message_d"->text("login_that_address_can_t", ({  })) + "\n");
        return;
    }
    if (verb == "verify") {
        if (!mail_enabled()) {
            write("/daemon/message_d"->text("login_this_game_doesn_t", ({  })) + "\n");
            return;
        }
        if (!rest) {
            address = ACCOUNTS->email_of(acct);
            if (!address)
                write("/daemon/message_d"->text("login_set_an_address_first", ({  })) + "\n");
            else if (ACCOUNTS->is_verified(acct))
                write("/daemon/message_d"->text("login_is_already_confirmed", ({ address })) + "\n");
            else
                write("/daemon/post_d"->code("confirm", acct, address) ? "/daemon/message_d"->text("login_a_code_has_been2", ({ address })) + "\n" : "/daemon/message_d"->text("login_mail_is_busy_try2", ({ })) + "\n");
            return;
        }
        address = mail_check("confirm", acct, rest);
        if (address == 0)
            write("/daemon/message_d"->text("login_that_isn_t_the", ({  })) + "\n");
        else if (address == -1)
            write("/daemon/message_d"->text("login_no_code_is_waiting", ({  })) + "\n");
        else if (ACCOUNTS->set_email(acct, address, 1))
            write("/daemon/message_d"->text("login_is_confirmed", ({ address })) + "\n");
        else
            write("/daemon/message_d"->text("login_that_address_can_t", ({  })) + "\n");
        return;
    }
    if (verb == "unlink") {
        write(rest && ACCOUNTS->unlink(acct, lower_case(rest)) ? "/daemon/message_d"->text("login_unlinked_you_can_still", ({ })) + "\n" : "/daemon/message_d"->text("login_that_isn_t_linked", ({ })) + "\n");
        return;
    }
    // link <provider>, then link <code from the web page>
    if (!rest) {
        write("/daemon/message_d"->text("login_link_what", ({ implode(auth_providers(), "/daemon/message_d"->text("login_or", ({ }))) })) + "\n");
        return;
    }
    if (member(auth_providers(), lower_case(rest)) >= 0) {
        url = auth_start(lower_case(rest));
        write(url ? "/daemon/message_d"->text("login_open_this_link_in", ({ url })) + "\n" : "/daemon/message_d"->text("login_sign_in_is_busy2", ({ })) + "\n");
        return;
    }
    result = auth_confirm(rest);
    if (!mapp(result)) {
        write(result == 0 ? "/daemon/message_d"->text("login_that_isn_t_the2", ({ })) + "\n" : "/daemon/message_d"->text("login_nothing_to_confirm_start", ({ })) + "\n");
        return;
    }
    if (!ACCOUNTS->link(acct, result["key"])) {
        write("/daemon/message_d"->text("login_that_sign_in_is_already", ({ result["provider"] })) + "\n");
        return;
    }
    write("/daemon/message_d"->text("login_your_sign_in_is_now", ({ result["provider"] })) + "\n");
    if (result["verified"]) {
        address = ACCOUNTS->email_of(acct);
        if (!address || address == result["email"])
            ACCOUNTS->set_email(acct, result["email"], 1);
    }
}

private void menu_choice(string s) {
    string *list = ACCT->chars_of(acct);
    string verb, rest, who;
    mapping info;
    s = lower_case(trim(s));
    if (sscanf(s, "%s %s", verb, rest) != 2) {
        verb = s;
        rest = 0;
    }
    if (member(({ "leave", "quit", "q", "exit" }), verb) >= 0) {
        write("/daemon/message_d"->text("login_you_step_out_into", ({  })) + "\n");
        give_up();
        return;
    }
    if (verb == "" || verb == "look" && !rest) {
        show_menu();
        return;
    }
    if (member(({ "new", "create", "n" }), verb) >= 0) {
        if (no_room(0)) {
            show_menu();
            return;
        }
        if (sizeof(list) >= ACCT->query_max()) {
            write("/daemon/message_d"->text("login_every_place_in_the", ({  })) + "\n");
            show_menu();
            return;
        }
        write("/daemon/message_d"->text("login_a_new_face_steps", ({ })));
        input_to("acct_new_name");
        return;
    }
    if (verb == "look" || verb == "l" || verb == "examine") {
        who = who_is(rest);
        info = who ? glance(who) : 0;
        if (!who)
            write("/daemon/message_d"->text("login_nobody_here_by_that", ({  })) + "\n");
        else if (!info)
            write("/daemon/message_d"->text("login_has_not_set_out", ({ capitalize(who) })) + "\n");
        else
            write("/daemon/message_d"->text("login_is_a_level", ({ capitalize(who), info["level"], info["race"], info["class"] })) + "\n");
        write("> ");
        input_to("menu_choice");
        return;
    }
    if (verb == "retire" || verb == "d" || verb == "delete") {
        who = who_is(rest);
        if (!who) {
            write("/daemon/message_d"->text("login_retire_whom_retire_name", ({ })));
            input_to("menu_choice");
            return;
        }
        pick = member(list, who) + 1;
        write("/daemon/message_d"->text("login_this_retires_from_the", ({ capitalize(who) })));
        input_to("acct_delete");
        return;
    }
    if (member(({ "account", "email", "verify", "link", "unlink" }), verb) >= 0) {
        hall_account(verb, rest);
        write("> ");
        input_to("menu_choice");
        return;
    }
    if (member(({ "pick", "play", "choose", "go", "enter", "talk" }), verb) >= 0)
        who = who_is(rest);
    else
        who = who_is(s);
    if (who) {
        play(who);
        return;
    }
    write("/daemon/message_d"->text("login_nobody_here_answers_to", ({ })));
    input_to("menu_choice");
}

private void play(string who) {
    open_player(who);
    // the account's password stands for the character's
    player->set_password(ACCT->hash_of(acct));
    if (!player->load(who))
        player->set_password(ACCT->hash_of(acct));
    if (start && who == fresh) {
        player->set_start(start[0], start[1]);
        foreach (string key in keys(chosen))
            player->set_prop("choice_" + key, chosen[key]);
    }
    start = 0;
    fresh = 0;
    enter();
}

private void acct_new_name(string s) {
    s = plain_name(s);
    if (!name_ok(s)) {
        write("/daemon/message_d"->text("login_use_letters_character_name", ({ })));
        input_to("acct_new_name");
        return;
    }
    if (ACCT->exists(s) || find_player(s) || character_exists(s)) {
        write("/daemon/message_d"->text("login_that_name_is_taken2", ({ })));
        input_to("acct_new_name");
        return;
    }
    if (kept_name(s)) {
        input_to("acct_new_name");
        return;
    }
    if (sizeof(ACCT->chars_of(acct)) >= ACCT->query_max()) {
        write("/daemon/message_d"->text("login_the_account_is_full", ({  })) + "\n");
        show_menu();
        return;
    }
    fresh = s;
    begin_steps();
}

// ----- a new character goes through the steps of /etc/login.txt -----

private mapping folk(string which) {
    object temp = clone_object("/obj/player");
    mapping all = which == "race" ? temp->query_races() : temp->query_professions();
    destruct(temp);
    return all;
}

// does this step ask the player anything? A game without peoples or classes skips those.
private int asks(mixed *st) {
    if (st[0] == "show")
        return 0;
    if (st[0] == "race")
        return "/daemon/config_d"->feature("races") && sizeof(folk("race")) > 0;
    if (st[0] == "class")
        return "/daemon/config_d"->feature("classes") && sizeof(folk("class")) > 0;
    return 1;
}

// "cancel" at the first question, "go back" after it
private int first_question() {
    for (int i = step - 1; i >= 0; i -= 1)
        if (asks(steps[i]))
            return 0;
    return 1;
}

private string back_word() { return "/daemon/message_d"->text(first_question() ? "login_c_to_cancel" : "login_b_to_go_back", ({ })); }

private void show_step() {
    mixed *st;
    mapping all;
    while (step < sizeof(steps) && !asks(steps[step])) {
        if (steps[step][0] == "show")
            write("/daemon/message_d"->text(steps[step][2], ({ })) + "\n");
        step += 1;
    }
    if (step >= sizeof(steps)) {
        make_character();
        return;
    }
    st = steps[step];
    switch (st[0]) {
    case "race":
        all = folk("race");
        peoples = sort_array(keys(all), 1);
        // a class chosen first leaves only the peoples that may take it
        if (path != "") {
            string *open_to = ({ });
            foreach (string id in peoples)
                if (member(all[id][4], path) >= 0)
                    open_to += ({ id });
            peoples = open_to;
        }
        write("/daemon/message_d"->text("login_choose_a_people_the", ({ })) + "\n");
        for (int i = 0; i < sizeof(peoples); i += 1)
            write(sprintf("  %d. %-9s %s\n", i + 1, all[peoples[i]][5], all[peoples[i]][2]));
        write("/daemon/message_d"->text("login_number", ({ back_word() })));
        break;
    case "class":
        all = folk("class");
        paths = people != "" && folk("race")[people] ? folk("race")[people][4] : sort_array(keys(all), 1);
        write("/daemon/message_d"->text("login_choose_a_class_the", ({ })) + "\n");
        for (int i = 0; i < sizeof(paths); i += 1)
            write(sprintf("  %d. %-12s %s\n", i + 1, all[paths[i]][5], all[paths[i]][4]));
        write("/daemon/message_d"->text("login_number", ({ back_word() })));
        break;
    case "agree":
        write("/daemon/message_d"->text(st[2], ({ })) + "\n");
        write("/daemon/message_d"->text("login_type_yes", ({ back_word() })));
        break;
    default:
        write("/daemon/message_d"->text(st[2], ({ })) + "\n");
        paths = explode(st[3], ",");
        for (int i = 0; i < sizeof(paths); i += 1)
            write(sprintf("  %d. %s\n", i + 1, capitalize(paths[i])));
        write("/daemon/message_d"->text("login_number", ({ back_word() })));
    }
    input_to("get_step");
}

private void begin_steps() {
    steps = "/daemon/data_d"->table("/etc/login.txt");
    step = 0;
    people = "";
    path = "";
    chosen = ([ ]);
    show_step();
}

private void get_step(string s) {
    mixed *st = steps[step];
    string *options = st[0] == "race" ? peoples : paths;
    int n;
    s = lower_case(trim(s));
    if (s == "c" && first_question()) {
        fresh = 0;
        show_menu();
        return;
    }
    if (s == "b" && !first_question()) {
        step -= 1;
        while (!asks(steps[step]))
            step -= 1;
        if (steps[step][0] == "race")
            people = "";
        if (steps[step][0] == "class")
            path = "";
        show_step();
        return;
    }
    if (st[0] == "agree") {
        if (s != "yes" && s != "y") {
            write("/daemon/message_d"->text("login_type_yes", ({ back_word() })));
            input_to("get_step");
            return;
        }
    } else {
        if (sscanf(s, "%d", n) != 1 || n < 1 || n > sizeof(options)) {
            write("/daemon/message_d"->text("login_type_a_number", ({ })));
            input_to("get_step");
            return;
        }
        if (st[0] == "race")
            people = options[n - 1];
        else if (st[0] == "class")
            path = options[n - 1];
        else
            chosen[st[1]] = options[n - 1];
    }
    step += 1;
    show_step();
}

private void make_character() {
    if (!ACCT->add_char(acct, fresh)) {
        write("/daemon/message_d"->text("login_the_account_is_full", ({  })) + "\n");
        show_menu();
        return;
    }
    start = ({ people, path });
    play(fresh);
}

private void acct_delete(string s) {
    string *list = ACCT->chars_of(acct);
    string who = pick >= 1 && pick <= sizeof(list) ? list[pick - 1] : 0;
    pick = 0;
    if (!who || lower_case(s) != who) {
        write("/daemon/message_d"->text("login_not_deleted", ({  })) + "\n");
        show_menu();
        return;
    }
    if (find_player(who)) {
        write("/daemon/message_d"->text("login_is_still_in_the", ({ capitalize(who) })) + "\n");
        show_menu();
        return;
    }
    ACCT->drop_char(acct, who);
    write("/daemon/message_d"->text("login_is_retired_and_its", ({ capitalize(who) })) + "\n");
    show_menu();
}

// ----- passwords -----

private void get_password(string s) {
    if (s == "forgot" && mail_enabled()) {
        start_reset();
        return;
    }
    if (linking && s == "") {
        // not their account: make a new one instead
        linking = 0;
        destruct(player);
        choose_name();
        return;
    }
    if (too_soon(name, "get_password"))
        return;
    entered = s;
    player->verify(s);
}

void password_result(int ok) {
    if (previous_object() != player)
        return;
    if (!ok) {
        tries++;
        write("/daemon/message_d"->text("login_wrong_password2", ({ (mail_enabled() ? "/daemon/message_d"->text("login_type_forgot_to_reset", ({ })) : "") })) + "\n");
        if (tries >= 3) {
            give_up();
            return;
        }
        ask_password();
        return;
    }
    "/daemon/guess_d"->right(name, query_ip(this_object()));
    if (linking) {
        ACCOUNTS->link(name, identity["key"]);
        // they know the password and the provider vouches for the address
        ACCOUNTS->set_email(name, identity["email"], 1);
        write("/daemon/message_d"->text("login_your_sign_in_is_now", ({ identity["provider"] })) + "\n");
    }
    if (ACCOUNTS->temporary_of(name)) {
        resetting = 1;
        write("/daemon/message_d"->text("login_your_password_was_reset2", ({ })));
        input_to("new_password", 1);
        return;
    }
    enter();
}

// ----- forgotten password -----

// Only a confirmed address can reset a password.
private void start_reset() {
    linking = 0;
    if (ACCOUNTS->is_verified(name))
        "/daemon/post_d"->code("reset", name, ACCOUNTS->email_of(name));
    ask_reset_code();
}

private void ask_reset_code() {
    remove_call_out("expire");
    call_out("expire", 600);
    tries = 0;
    write("/daemon/message_d"->text("login_if_that_account_has", ({ })));
    input_to("get_reset_code");
}

private void get_reset_code(string s) {
    mixed address = name ? mail_check("reset", name, s) : 0;
    // the address must still be the account's
    if (stringp(address) && address == ACCOUNTS->email_of(name)) {
        resetting = 1;
        write("/daemon/message_d"->text("login_new_password", ({ })));
        input_to("new_password", 1);
        return;
    }
    tries++;
    if (tries >= 3) {
        write("/daemon/message_d"->text("login_that_isn_t_the", ({  })) + "\n");
        give_up();
        return;
    }
    write("/daemon/message_d"->text("login_that_isn_t_the3", ({ })));
    input_to("get_reset_code");
}

private void set_new_password(string hash) {
    object old;
    if (ACCT->exists(name)) {
        ACCT->set_hash(name, hash);
        acct = name;
        resetting = 0;
        write("/daemon/message_d"->text("login_password_changed", ({  })) + "\n");
        show_menu();
        return;
    }
    old = find_player(name);
    // save the old session first, or it would write the old password back
    if (old) {
        "/daemon/message_d"->send(old, "login_your_password_was_reset", ({ }));
        old->hand_over();
    }
    player->load(name);
    player->set_password(hash);
    player->save_me();
    ACCOUNTS->clear_temporary(name);
    write("/daemon/message_d"->text("login_password_changed", ({  })) + "\n");
    enter();
}

// ----- Google and Microsoft -----

private void start_sign_in(string provider) {
    string url = auth_start(provider);
    if (!url) {
        write("/daemon/message_d"->text("login_sign_in_is_busy", ({  })) + "\n");
        ask_name();
        return;
    }
    remove_call_out("expire");
    call_out("expire", 600);
    write("/daemon/message_d"->text("login_open_this_link_in2", ({ url })));
    input_to("get_code");
}

private void get_code(string s) {
    mixed result = auth_confirm(s);
    string who;
    if (result == -1) {
        write("/daemon/message_d"->text("login_that_sign_in_was", ({  })) + "\n");
        ask_name();
        return;
    }
    if (!mapp(result)) {
        write("/daemon/message_d"->text("login_that_isn_t_the3", ({ })));
        input_to("get_code");
        return;
    }
    identity = result;
    who = ACCOUNTS->owner_of_identity(identity["key"]);
    if (who) {
        signed_in(who);
        return;
    }
    // Same address: link by itself only if BOTH sides have proved they own it.
    if (identity["verified"]) {
        who = ACCOUNTS->owner_of_email(identity["email"]);
        if (who && ACCOUNTS->is_verified(who)) {
            ACCOUNTS->link(who, identity["key"]);
            write("/daemon/message_d"->text("login_linked_to_your_which_has", ({ (ACCT->exists(who) ? "/daemon/message_d"->text("login_account", ({ })) : "/daemon/message_d"->text("login_character", ({ }))), capitalize(who) })) + "\n");
            signed_in(who);
            return;
        }
        if (who) {
            write("/daemon/message_d"->text("login_uses_your_email", ({ capitalize(who) })) + "\n");
            linking = 1;
            if (ACCT->exists(who)) {
                acct = who;
                write("/daemon/message_d"->text("login_password", ({ })));
                input_to("get_acct_password", 1);
                return;
            }
            open_player(who);
            player->load(who);
            ask_password();
            return;
        }
    }
    choose_name();
}

private void signed_in(string who) {
    if (ACCT->exists(who)) {
        acct = who;
        tries = 0;
        show_menu();
        return;
    }
    open_player(who);
    if (!player->load(who)) {
        write("/daemon/message_d"->text("login_that_character_no_longer", ({  })) + "\n");
        give_up();
        return;
    }
    enter();
}

private void choose_name() {
    write("/daemon/message_d"->text("login_new_here_if_you", ({ identity["provider"] })));
    input_to("new_acct_name");
}

private void new_name(string s) {
    s = plain_name(s);
    if (!regexp(s, "^[a-z]{3,16}$") || s == "google" || s == "microsoft" || s == "newaccount" || ACCT->exists(s)) {
        write("/daemon/message_d"->text("login_use_letters_character_name", ({ })));
        input_to("new_name");
        return;
    }
    if (kept_name(s)) {
        input_to("new_name");
        return;
    }
    open_player(s);
    if (player->load(s)) {
        destruct(player);
        write("/daemon/message_d"->text("login_that_name_is_taken2", ({ })));
        input_to("new_name");
        return;
    }
    write("/daemon/message_d"->text("login_choose_a_password_too2", ({ identity["provider"] })));
    input_to("new_password", 1);
}

private void finish_sign_up() {
    // an unproven address is only kept if nobody else has it
    if (identity["email"] != "")
        ACCOUNTS->set_email(name, identity["email"], identity["verified"]);
    ACCOUNTS->link(name, identity["key"]);
    enter();
}

// -----

private void expire() {
    write("/daemon/message_d"->text("login_login_took_too_long", ({  })) + "\n");
    give_up();
}

private void enter() {
    object old = find_player(name);
    string ban = "/daemon/mod_d"->banned(name);
    string ipban = "/daemon/mod_d"->ip_banned(query_ip(this_object()));
    if ((ban || ipban) && name != query_admin()) {
        write(ban || ipban);
        give_up();
        return;
    }
    if (old) {
        // the character is still in the world: give it this connection
        if (interactive(old)) {
            "/daemon/message_d"->send(old, "login_you_logged_in_from", ({ }));
            exec(player, old);      // closed along with the spare object
        }
        destruct(player);
        exec(old, this_object());
        if (language)
            old->set_language(language);
        old->reconnect();
        destruct(this_object());
        return;
    }
    // the last places are for the staff, so that they can always come in
    if (is_full() && !"/daemon/mod_d"->is_staff(name) && !player->is_wizard()) {
        write("/daemon/message_d"->text("login_full", ({ })) + "\n");
        give_up();
        return;
    }
    // a new character is only saved once it enters the game
    exec(player, this_object());
    if (language)
        player->set_language(language);
    player->enter_game();
    destruct(this_object());
}

void net_dead() {
    give_up();
}
