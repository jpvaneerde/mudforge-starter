// Accounts: one login (name + password) that holds several characters: account_characters in rules.txt.
// A character that belongs to an account logs in through it; older characters still log in on their own.

mapping book = ([ ]);       // account : ([ "hash": password hash, "chars": ({ names }) ])
mapping retired = ([ ]);    // character : the account it was removed from. The save stays; the name stays taken.

void create() { restore_object("/data/acct"); }

private void save() { save_object("/data/acct"); }

private int from_login() {
    object who = previous_object();
    return objectp(who) && strsrch(file_name(who), "/obj/login#") == 0;
}

private int from_player(string name) {
    object who = previous_object();
    return objectp(who) && strsrch(file_name(who), "/obj/player#") == 0 && who->query_name() == name;
}

int query_max() { return "/obj/rules"->tune("account_characters", 5); }
int exists(string acct) { return from_login() && mapp(book[acct]); }
string hash_of(string acct) { return from_login() && book[acct] ? book[acct]["hash"] : 0; }
string *chars_of(string acct) { return from_login() && book[acct] ? book[acct]["chars"] + ({ }) : ({ }); }

private int has_file(string name) { return file_exists("/data/players/" + name + ".o"); }

// which account holds this character (or held it), or 0
string account_of(string name) {
    if (!from_login() && !from_player(name))
        return 0;
    foreach (string acct in keys(book))
        if (member(book[acct]["chars"], name) >= 0)
            return acct;
    return retired[name];
}

// can this name be a new account? Not if an account or someone else's character has it.
int name_free(string acct, string mine) {
    if (!from_login())
        return 0;
    return !book[acct] && !retired[acct] && (acct == mine || !has_file(acct));
}

int create_account(string acct, string hash) {
    if (!from_login() || book[acct])
        return 0;
    book[acct] = ([ "hash": hash, "chars": ({ }) ]);
    save();
    return 1;
}

int add_char(string acct, string name) {
    if (!from_login() || !book[acct] || sizeof(book[acct]["chars"]) >= query_max() || account_of(name))
        return 0;
    book[acct]["chars"] += ({ name });
    save();
    return 1;
}

int drop_char(string acct, string name) {
    if (!from_login() || !book[acct] || member(book[acct]["chars"], name) < 0)
        return 0;
    book[acct]["chars"] -= ({ name });
    retired[name] = acct;
    save();
    return 1;
}

// A character that has no account makes one from its own name and password.
int convert(string name, string acct, string hash) {
    if (!from_player(name) || !regexp(acct, "^[a-z]{3,16}$") || member(({ "google", "microsoft", "newaccount" }), acct) >= 0
        || book[acct] || account_of(name) || acct != name && (has_file(acct) || retired[acct]))
        return 0;
    book[acct] = ([ "hash": hash, "chars": ({ name }) ]);
    save();
    "/obj/accounts"->transfer(name, acct);
    return 1;
}

// a new password for the account (after a reset by mail, or the one the account chose after an admin reset)
int set_hash(string acct, string hash) {
    if (!from_login() || !book[acct])
        return 0;
    book[acct]["hash"] = hash;
    m_delete(book[acct], "must_change");
    save();
    return 1;
}

// the admin, and only the admin, may look at accounts by name
private int from_admin() {
    object who = previous_object();
    return objectp(who) && who == find_player(query_admin());
}

// does the admin's name belong to an account? Returns its characters, or 0.
string *admin_chars_of(string acct) { return from_admin() && book[acct] ? book[acct]["chars"] + ({ }) : 0; }

// a temporary password: the account must choose a new one at the next sign-in
int set_temporary_hash(string acct, string hash) {
    if (!from_admin() || !book[acct])
        return 0;
    book[acct]["hash"] = hash;
    book[acct]["must_change"] = 1;
    save();
    return 1;
}

int must_change(string acct) { return from_login() && book[acct] && book[acct]["must_change"]; }

// the characters of an account, also the retired ones; or the one character of this name that has no account of its own name
string *everyone_of(string name) {
    string *out = ({ });
    if (!trusted())
        return out;
    if (book[name]) {
        out = book[name]["chars"] + ({ });
        foreach (string who in keys(retired))
            if (retired[who] == name)
                out += ({ who });
        return sizeof(out) ? out : ({ name });
    }
    foreach (string acct in keys(book))
        if (member(book[acct]["chars"], name) >= 0)
            return ({ name });
    return retired[name] ? ({ name }) : out;
}
// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(book, name);
    m_delete(retired, name);
    foreach (string acct in keys(book))
        book[acct]["chars"] -= ({ name });
    save();
}
