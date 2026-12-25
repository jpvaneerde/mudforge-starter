// Who is in which party. Parties last only while their members are logged in.
#define SIZE "/obj/rules"->tune("party_size", 6)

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
    if (other == name || !find_player(other) || find_player(other)->unseen_by(find_player(name)))
        return "/daemon/message_d"->text("party_there_is_no_such_player", ({  })) + "\n";
    if (leader_of[name] && leader_of[name] != name)
        return "/daemon/message_d"->text("party_only_the_party_leader_can", ({  })) + "\n";
    if (leader_of[other])
        return "/daemon/message_d"->text("party_they_are_already_in_a", ({  })) + "\n";
    if (sizeof(members_of(name)) >= SIZE)
        return "/daemon/message_d"->text("party_your_party_is_full", ({  })) + "\n";
    invites[other] = name;
    "/daemon/message_d"->send(find_player(other), "party_invites_you_to_a_party", ({ capitalize(name), name }));
    return "/daemon/message_d"->text("party_you_invite", ({ capitalize(other) })) + "\n";
}

string join(string host) {
    string name = caller();
    if (!name)
        return 0;
    if (leader_of[name])
        return "/daemon/message_d"->text("party_leave_your_party_first", ({  })) + "\n";
    if (invites[name] != host || !find_player(host))
        return "/daemon/message_d"->text("party_you_have_no_invitation_from", ({  })) + "\n";
    if (leader_of[host] && leader_of[host] != host)
        return "/daemon/message_d"->text("party_they_no_longer_lead_that", ({  })) + "\n";
    if (sizeof(members_of(host)) >= SIZE)
        return "/daemon/message_d"->text("party_that_party_is_full", ({  })) + "\n";
    string no = "/daemon/event_d"->may("party", find_player(name), host);
    if (no)
        return no;
    m_delete(invites, name);
    leader_of[host] = host;
    leader_of[name] = host;
    announce(name, "/daemon/message_d"->text("party_joins_the_party", ({ capitalize(name) })) + "\n");
    "/daemon/event_d"->emit("party_join", 0, find_player(name), host);
    return "";
}

private void remove_member(string name) {
    string leader = leader_of[name];
    string *rest = ({ });
    if (!leader)
        return;
    m_delete(leader_of, name);
    if (find_player(name))
        "/daemon/event_d"->emit("party_leave", 0, find_player(name), leader);
    foreach (string who in keys(leader_of))
        if (leader_of[who] == leader)
            rest += ({ who });
    if (sizeof(rest) < 2) {
        foreach (string who in rest) {
            m_delete(leader_of, who);
            if (find_player(who))
                "/daemon/message_d"->send(find_player(who), "party_the_party_is_disbanded", ({ }));
        }
        return;
    }
    if (leader == name) {
        foreach (string who in rest)
            leader_of[who] = rest[0];
        announce(rest[0], "/daemon/message_d"->text("party_now_leads_the_party", ({ capitalize(rest[0]) })) + "\n");
    }
}

void leave_party() {
    string name = caller();
    if (!name)
        return;
    m_delete(invites, name);
    if (!leader_of[name])
        return;
    announce(name, "/daemon/message_d"->text("party_leaves_the_party", ({ capitalize(name) })) + "\n");
    remove_member(name);
}

string kick(string other) {
    string name = caller();
    if (!name)
        return 0;
    if (leader_of[name] != name)
        return "/daemon/message_d"->text("party_only_the_party_leader_can2", ({  })) + "\n";
    if (other == name || leader_of[other] != name)
        return "/daemon/message_d"->text("party_they_are_not_in_your", ({  })) + "\n";
    announce(name, "/daemon/message_d"->text("party_is_removed_from_the", ({ capitalize(other) })) + "\n");
    remove_member(other);
    return "";
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(leader_of, name);
    m_delete(invites, name);
}
