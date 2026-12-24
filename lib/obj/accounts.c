// Email addresses and linked sign-ins. One address belongs to one character.
mapping accounts = ([ ]);       // name : ([ "email": , "verified": ])
mapping emails = ([ ]);         // email : name
mapping identities = ([ ]);     // provider key : name
mapping temporary = ([ ]);      // name : password hash set by the admin

void create() { restore_object("/data/accounts"); }

private void save() { save_object("/data/accounts"); }

// the login object may act for anyone, a player only for itself
private int allowed(string name) {
    object who = previous_object();
    if (!objectp(who))
        return 0;
    if (strsrch(file_name(who), "/obj/login#") == 0)
        return 1;
    // a character acts for itself, and for the account it belongs to
    return strsrch(file_name(who), "/obj/player#") == 0 && (who->query_name() == name || who->query_account() == name);
}

private int from_login() {
    object who = previous_object();
    return objectp(who) && strsrch(file_name(who), "/obj/login#") == 0;
}

// a tidy address, or 0 if it doesn't look like one
string clean_email(string text) {
    if (!text || strlen(text) > 100)
        return 0;
    text = lower_case(text);
    return sizeof(regexp(({ text }), "^[^@ |]+@[^@ |]+\\.[^@ |]+$")) ? text : 0;
}

string owner_of_email(string email) { return from_login() ? emails[email] : 0; }

string owner_of_identity(string key) {
    object who = previous_object();
    if (!objectp(who))
        return 0;
    if (strsrch(file_name(who), "/obj/login#") != 0 && strsrch(file_name(who), "/obj/player#") != 0)
        return 0;
    return identities[key];
}

string email_of(string name) { return allowed(name) && accounts[name] ? accounts[name]["email"] : 0; }
int is_verified(string name) { return allowed(name) && accounts[name] && accounts[name]["verified"]; }

string *providers_of(string name) {
    string *found = ({ });
    if (!allowed(name))
        return found;
    foreach (string key in keys(identities))
        if (identities[key] == name)
            found += ({ key[0..strsrch(key, "|") - 1] });
    return found;
}

// could this character get the address by proving it owns it?
int can_claim(string name, string email) {
    string other = emails[email];
    if (!allowed(name))
        return 0;
    return !other || other == name || !(accounts[other] && accounts[other]["verified"]);
}

// Replaces the password until the player has chosen a new one. Admin only.
int set_temporary(string name, string hash) {
    object who = previous_object();
    if (!objectp(who) || who != find_player(query_admin()))
        return 0;
    temporary[name] = hash;
    save();
    return 1;
}

string temporary_of(string name) { return allowed(name) ? temporary[name] : 0; }

void clear_temporary(string name) {
    if (!from_login() || !temporary[name])
        return;
    m_delete(temporary, name);
    save();
}

// Returns 1 if the address is now this character's. A proven owner takes it
// away from an account that only claimed it.
int set_email(string name, string email, int verified) {
    string other;
    if (!allowed(name) || !clean_email(email))
        return 0;
    other = emails[email];
    if (other && other != name) {
        if (!verified || accounts[other] && accounts[other]["verified"])
            return 0;
        m_delete(accounts, other);
    }
    if (accounts[name] && accounts[name]["email"] != email)
        m_delete(emails, accounts[name]["email"]);
    accounts[name] = ([ "email": email, "verified": verified ]);
    emails[email] = name;
    save();
    return 1;
}

// one sign-in per provider per character
int link(string name, string key) {
    string provider;
    if (!allowed(name) || identities[key] && identities[key] != name)
        return 0;
    provider = key[0..strsrch(key, "|")];
    foreach (string old in keys(identities))
        if (identities[old] == name && strsrch(old, provider) == 0)
            m_delete(identities, old);
    identities[key] = name;
    save();
    return 1;
}

int unlink(string name, string provider) {
    int found;
    if (!allowed(name))
        return 0;
    foreach (string key in keys(identities))
        if (identities[key] == name && strsrch(key, provider + "|") == 0) {
            m_delete(identities, key);
            found = 1;
        }
    if (found)
        save();
    return found;
}

// A character becomes part of an account: its address, sign-ins and reset pass to the account.
int transfer(string from, string to) {
    object who = previous_object();
    if (!objectp(who) || file_name(who) != "/daemon/acct_d")
        return 0;
    if (accounts[from]) {
        accounts[to] = accounts[from];
        emails[accounts[from]["email"]] = to;
        m_delete(accounts, from);
    }
    foreach (string key in keys(identities))
        if (identities[key] == from)
            identities[key] = to;
    if (temporary[from]) {
        temporary[to] = temporary[from];
        m_delete(temporary, from);
    }
    save();
    return 1;
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    foreach (string email in keys(emails))
        if (emails[email] == name)
            m_delete(emails, email);
    foreach (string key in keys(identities))
        if (identities[key] == name)
            m_delete(identities, key);
    m_delete(accounts, name);
    m_delete(temporary, name);
    save();
}
