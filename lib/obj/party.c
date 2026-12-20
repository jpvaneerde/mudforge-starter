// Who is in which party. Parties last only while their members are logged in.
#define SIZE 6

mapping leader_of = ([ ]);  // member name : leader name
mapping invites = ([ ]);    // invited name : who asked

object *members_of(string name) {
    object *found = ({ });
    string leader = leader_of[name];
    if (!leader)
        return found;
    foreach (string who in keys(leader_of))
        if (leader_of[who] == leader && objectp(find_player(who)))
            found += ({ find_player(who) });
    return found;
}

string query_leader(string name) { return leader_of[name]; }

// only a player object may change anything, and only as itself
private string caller() {
    object who = previous_object();
    if (!objectp(who) || strsrch(file_name(who), "/obj/player#") != 0)
        return 0;
    return who->query_name();
}

private void announce(string name, string text) {
    foreach (object who in members_of(name))
        tell_object(who, text);
}

string invite(string other) {
    string name = caller();
    if (!name)
        return 0;
    if (other == name || !find_player(other))
        return "There is no such player to invite.\n";
    if (leader_of[name] && leader_of[name] != name)
        return "Only the party leader can invite.\n";
    if (leader_of[other])
        return "They are already in a party.\n";
    if (sizeof(members_of(name)) >= SIZE)
        return "Your party is full.\n";
    invites[other] = name;
    tell_object(find_player(other), capitalize(name) + " invites you to a party. Type: join " + name + "\n");
    return "You invite " + capitalize(other) + ".\n";
}

string join(string host) {
    string name = caller();
    if (!name)
        return 0;
    if (leader_of[name])
        return "Leave your party first.\n";
    if (invites[name] != host || !find_player(host))
        return "You have no invitation from them.\n";
    if (leader_of[host] && leader_of[host] != host)
        return "They no longer lead that party.\n";
    if (sizeof(members_of(host)) >= SIZE)
        return "That party is full.\n";
    m_delete(invites, name);
    leader_of[host] = host;
    leader_of[name] = host;
    announce(name, capitalize(name) + " joins the party.\n");
    return "";
}

private void remove_member(string name) {
    string leader = leader_of[name];
    string *rest = ({ });
    if (!leader)
        return;
    m_delete(leader_of, name);
    foreach (string who in keys(leader_of))
        if (leader_of[who] == leader)
            rest += ({ who });
    if (sizeof(rest) < 2) {
        foreach (string who in rest) {
            m_delete(leader_of, who);
            if (find_player(who))
                tell_object(find_player(who), "The party is disbanded.\n");
        }
        return;
    }
    if (leader == name) {
        foreach (string who in rest)
            leader_of[who] = rest[0];
        announce(rest[0], capitalize(rest[0]) + " now leads the party.\n");
    }
}

void leave_party() {
    string name = caller();
    if (!name)
        return;
    m_delete(invites, name);
    if (!leader_of[name])
        return;
    announce(name, capitalize(name) + " leaves the party.\n");
    remove_member(name);
}

string kick(string other) {
    string name = caller();
    if (!name)
        return 0;
    if (leader_of[name] != name)
        return "Only the party leader can do that.\n";
    if (other == name || leader_of[other] != name)
        return "They are not in your party.\n";
    announce(name, capitalize(other) + " is removed from the party.\n");
    remove_member(other);
    return "";
}
