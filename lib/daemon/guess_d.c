// Slows down whoever guesses passwords. After password_tries wrong ones in a row (rules.txt) each further try has to wait, and the wait
// doubles every time, up to password_wait_most seconds.
//   Wrong tries are counted for each account, wherever they come from. An address that has signed in to the account before has a count of
//   its own, so a stranger's guesses do not keep the owner out.
//   They are counted for each address as well, whatever the account (password_tries_address), against one password tried on many names.
// The owner's count goes when the password is right, the strangers' only after a day without a wrong one. Nothing here is saved.

nosave mapping counts = ([ ]);      // what is counted : ({ wrong tries, when the last one was })
nosave mapping known = ([ ]);       // account : ({ addresses that signed in }), the last ten

private int from_login() {
    object who = previous_object();
    // (a player only asks for itself: whoever changes an address in a session left open has to know the password)
    return objectp(who) && (strsrch(file_name(who), "/obj/login#") == 0 || strsrch(file_name(who), "/obj/player#") == 0 && trusted());
}

private string key_of(string who, string ip) {
    return member(known[who] || ({ }), ip) >= 0 ? who + " " + ip : who;
}

private int seconds_left(string key, int free) {
    int wait, most = "/obj/rules"->tune("password_wait_most", 3600);
    mixed *c = counts[key];
    if (!c || c[0] < free)
        return 0;
    wait = "/obj/rules"->tune("password_wait_first", 5);
    for (int i = free; i < c[0] && wait < most; i++)
        wait *= 2;
    wait = min(wait, most) - (time() - c[1]);
    return wait > 0 ? wait : 0;
}

// how many seconds before the next try, or 0
int query_wait(string who, string ip) {
    if (!from_login())
        return 0;
    return max(seconds_left(key_of(who, ip), "/obj/rules"->tune("password_tries", 5)),
               seconds_left("from " + ip, "/obj/rules"->tune("password_tries_address", 20)));
}

private void count(string key, int n) {
    mixed *c = counts[key];
    if (!c || time() - c[1] > 86400)
        c = ({ 0, 0 });
    counts[key] = ({ max(c[0] + n, 0), time() });
}

// a try is counted before the password is looked at, so many at once are no way round it
void tried(string who, string ip) {
    if (!from_login())
        return;
    // whoever makes up names may not fill the memory
    if (sizeof(counts) > 5000)
        foreach (string key in keys(counts))
            if (time() - counts[key][1] > "/obj/rules"->tune("password_wait_most", 3600))
                map_delete(counts, key);
    count(key_of(who, ip), 1);
    count("from " + ip, 1);
}

void right(string who, string ip) {
    if (!from_login())
        return;
    if (member(known[who] || ({ }), ip) >= 0)
        map_delete(counts, key_of(who, ip));
    count("from " + ip, -1);
    known[who] = ((known[who] || ({ })) - ({ ip }) + ({ ip }))[<10..];
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(known, name);
    foreach (string key in keys(counts))
        if (key == name || strsrch(key, name + " ") == 0)
            m_delete(counts, key);
}
