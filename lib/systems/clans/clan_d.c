// Clans: a name, a leader, members, and a treasury that pays the clan hall's rent.
// Membership lives here, never in a player property that a wizard could set.
//
//   clan create <name> | invite <who> | join | leave | kick <who> | disband
//   clan info | who | deposit <gold> | withdraw <gold> (leader) | hall | hall buy      cc <message>

mapping clans = ([ ]);      // lowercase name : ([ "name", "leader", "members", "treasury", "created" ])
mapping member_of = ([ ]);  // player : lowercase clan name
nosave mapping invites = ([ ]);     // player : clan name

private void save() {
    store_sync("clans.clans", clans);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    clans = store_load("clans.clans");
    found += sizeof(clans);
    if (found)
        return;
    old = load_data("clans");
    if (!mapp(old))
        return;
    clans = mapp(old["clans"]) ? old["clans"] : ([ ]);
    save();
}

private void index() {
    member_of = ([ ]);
    foreach (string id in keys(clans))
        foreach (string who in clans[id]["members"])
            member_of[who] = id;
}

void create() {
    load_all();
    index();
}

string clan_of(string who) { return member_of[who]; }
string *clan_ids() { return keys(clans); }
string clan_title(string id) { return clans[id] ? clans[id]["name"] : 0; }
string finger_lines(string who) { return member_of[who] ? "/daemon/message_d"->text("social_member_of", ({ clan_title(member_of[who]) })) + "\n" : 0; }
string stat_lines(string who) {
    string id = member_of[who];
    return id ? "/daemon/message_d"->text("admin_clan", ({ clan_title(id), who == leader_of(id) ? "/daemon/message_d"->text("admin_leader", ({ })) : "" })) + "\n" : 0;
}
string leader_of(string id) { return clans[id] ? clans[id]["leader"] : 0; }
int treasury_of(string id) { return clans[id] ? clans[id]["treasury"] : 0; }
// what the system that lets halls asks (see /systems/housing/housing_d)
string group_of(string who) { return clan_of(who); }
string group_title(string id) { return clan_title(id); }
string group_leader(string id) { return leader_of(id); }
string group_kind(string id) { return clans[id] ? "/daemon/message_d"->text("clan_word", ({ })) : 0; }
string group_hall(string id) { return clans[id] ? "/daemon/message_d"->text("clan_hall_name", ({ clan_title(id) })) : 0; }
int group_treasury(string id) { return treasury_of(id); }
int group_charge(string id, int amount) { return charge(id, amount); }
void group_notify(string id, string text) { notify(id, text); }
string *members_of(string id) { return clans[id] ? clans[id]["members"] + ({ }) : ({ }); }

// the housing daemon takes rent and the hall price from the treasury
int charge(string id, int amount) {
    if (!trusted() || !clans[id] || amount < 0 || clans[id]["treasury"] < amount)
        return 0;
    clans[id]["treasury"] -= amount;
    save();
    return 1;
}

private void tell_clan(string id, string text) {
    foreach (string who in members_of(id))
        if (find_player(who))
            "/daemon/message_d"->send(find_player(who), "clan_says", ({ clans[id]["name"], text }));
}
void notify(string id, string text) { if (trusted() && clans[id]) tell_clan(id, text); }

void speak(object who, string text) {
    string id;
    if (!trusted() || !objectp(who))
        return;
    id = member_of[who->query_name()];
    if (!id) {
        "/daemon/message_d"->send(who, "clan_you_are_not_in", ({ }));
        return;
    }
    if (!text || text == "") {
        "/daemon/message_d"->send(who, "clan_say_what_to_your", ({ }));
        return;
    }
    tell_clan(id, capitalize(who->query_name()) + ": " + text);
}

// for the administrator
string admin_list() {
    string out = "";
    if (!trusted())
        return 0;
    foreach (string id in sort_array(keys(clans), 1))
        out += "/daemon/message_d"->text("clan_leader_members_treasury", ({ id, clans[id]["leader"], sizeof(clans[id]["members"]), clans[id]["treasury"] })) + "\n";
    return out == "" ? "/daemon/message_d"->text("clan_no_clans", ({ })) + "\n" : out;
}
string admin_disband(string id) {
    if (!trusted() || !clans[id])
        return 0;
    "/daemon/system_d"->collect("close_hall", ({ id, "/daemon/message_d"->text("clan_the_clan_was_disbanded", ({ })) }));
    tell_clan(id, "/daemon/message_d"->text("clan_the_clan_was_disbanded2", ({ })));
    foreach (string who2 in clans[id]["members"])
        map_delete(member_of, who2);
    map_delete(clans, id);
    save();
    return "/daemon/message_d"->text("clan_disbanded", ({ id })) + "\n";
}
string admin_treasury(string id, int n) {
    if (!trusted() || !clans[id] || n < 0 || n > 1000000000)
        return 0;
    clans[id]["treasury"] = n;
    save();
    return "/daemon/message_d"->text("clan_the_treasury_of_is_now", ({ id, n })) + "\n";
}
int total_treasury() {
    int sum;
    if (!trusted())
        return 0;
    foreach (string id in keys(clans))
        sum += clans[id]["treasury"];
    return sum;
}

string info(string id) {
    string out;
    if (!clans[id])
        return "/daemon/message_d"->text("clan_no_such_clan", ({  })) + "\n";
    out = "/daemon/message_d"->text("clan_leader_members_treasury2", ({ clans[id]["name"], capitalize(clans[id]["leader"]), sizeof(clans[id]["members"]), "/daemon/money_d"->text(clans[id]["treasury"]) })) + "\n";
    out += "/daemon/message_d"->text("clan_members", ({ }));
    foreach (string who in sort_array(clans[id]["members"], 1))
        out += capitalize(who) + (find_player(who) ? "*" : "") + " ";
    out += "/daemon/message_d"->text("clan_online", ({ })) + "\n";
    return out;
}

private string leave_now(string who, string id) {
    clans[id]["members"] -= ({ who });
    map_delete(member_of, who);
    save();
    return 0;
}

private void new_leader(string id, string who) {
    clans[id]["leader"] = who;
    save();
    tell_clan(id, "/daemon/message_d"->text("clan_new_leader", ({ capitalize(who) })));
}

string command(object who, string arg) {
    string name, verb, rest, id, target, like;
    object other;
    int n;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    id = member_of[name];
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    switch (verb) {
    case "":
    case "info":
        return id ? info(id) : "/daemon/message_d"->text("clan_you_are_not_in2", ({ "/daemon/money_d"->text("/obj/rules"->price("clan_days", 6)) })) + "\n";
    case "who":
        return id ? info(id) : "/daemon/message_d"->text("clan_you_are_not_in3", ({ })) + "\n";
    case "create":
        if (id)
            return "/daemon/message_d"->text("clan_you_are_already_in_a", ({  })) + "\n";
        if (!environment(who)->query_prop("estate"))
            return "/daemon/message_d"->text("clan_clans_are_founded_at_the", ({  })) + "\n";
        if (!"/daemon/text_d"->is_name(rest, 3, 20))
            return "/daemon/message_d"->text("clan_give_a_name_of_to", ({  })) + "\n";
        // (nor one that only looks different to a computer)
        like = looks(rest);
        foreach (string known in keys(clans))
            if (looks(known) == like)
                return "/daemon/message_d"->text("clan_that_name_is_taken", ({  })) + "\n";
        if (who->query_gold() < "/obj/rules"->price("clan_days", 6))
            return "/daemon/message_d"->text("clan_founding_a_clan_costs", ({ "/daemon/money_d"->text("/obj/rules"->price("clan_days", 6)) })) + "\n";
        who->pay("/obj/rules"->price("clan_days", 6));
        id = lower_case(rest);
        clans[id] = ([ "name": rest, "leader": name, "members": ({ name }), "treasury": 0, "created": time() ]);
        member_of[name] = id;
        "/daemon/system_d"->ask("achievement_d", "mark", ({ name, "clan" }));
        save();
        return "/daemon/message_d"->text("clan_you_found_the_clan_invite", ({ rest })) + "\n";
    case "invite":
        if (!id || clans[id]["leader"] != name)
            return "/daemon/message_d"->text("clan_only_a_clan_leader_can", ({  })) + "\n";
        other = rest ? find_player(lower_case(rest)) : 0;
        if (!other || other->unseen_by(who))
            return "/daemon/message_d"->text("clan_invite_whom_they_must_be", ({  })) + "\n";
        if (member_of[other->query_name()])
            return "/daemon/message_d"->text("clan_they_are_in_a_clan", ({  })) + "\n";
        if (sizeof(clans[id]["members"]) >= "/obj/rules"->tune("clan_members", 30))
            return "/daemon/message_d"->text("clan_a_clan_holds_at_most", ({  })) + "\n";
        invites[other->query_name()] = id;
        "/daemon/message_d"->send(other, "clan_invites_you_to_join_the", ({ capitalize(name), clans[id]["name"] }));
        return "/daemon/message_d"->text("clan_you_invite", ({ capitalize(other->query_name()) })) + "\n";
    case "join":
        if (id)
            return "/daemon/message_d"->text("clan_you_are_already_in_a", ({  })) + "\n";
        if (!invites[name] || !clans[invites[name]])
            return "/daemon/message_d"->text("clan_you_have_no_invitation", ({  })) + "\n";
        id = invites[name];
        map_delete(invites, name);
        clans[id]["members"] += ({ name });
        member_of[name] = id;
        save();
        tell_clan(id, "/daemon/message_d"->text("clan_has_joined", ({ capitalize(name) })));
        return "/daemon/message_d"->text("clan_you_join", ({ clans[id]["name"] })) + "\n";
    case "leave":
        if (!id)
            return "/daemon/message_d"->text("clan_you_are_not_in_a", ({  })) + "\n";
        if (clans[id]["leader"] == name)
            return "/daemon/message_d"->text("clan_a_leader_can_t_leave", ({  })) + "\n";
        tell_clan(id, "/daemon/message_d"->text("clan_has_left", ({ capitalize(name) })));
        leave_now(name, id);
        return "/daemon/message_d"->text("clan_you_leave_the_clan", ({  })) + "\n";
    case "leader":
        if (!id || clans[id]["leader"] != name)
            return "/daemon/message_d"->text("clan_only_a_clan_leader_can2", ({  })) + "\n";
        target = rest ? lower_case(rest) : "";
        if (target == name || member_array(target, clans[id]["members"]) < 0)
            return "/daemon/message_d"->text("clan_leader_whom", ({  })) + "\n";
        new_leader(id, target);
        "/daemon/mod_d"->audit(name, "clan_leader", id + " " + target);
        return 0;
    case "kick":
        if (!id || clans[id]["leader"] != name)
            return "/daemon/message_d"->text("clan_only_a_clan_leader_can2", ({  })) + "\n";
        target = rest ? lower_case(rest) : "";
        if (target == name || member_array(target, clans[id]["members"]) < 0)
            return "/daemon/message_d"->text("clan_no_such_member", ({  })) + "\n";
        leave_now(target, id);
        if (find_player(target))
            "/daemon/message_d"->send(find_player(target), "clan_you_have_been_removed_from", ({ clans[id]["name"] }));
        return "/daemon/message_d"->text("clan_is_out", ({ capitalize(target) })) + "\n";
    case "deposit":
        if (!id)
            return "/daemon/message_d"->text("clan_you_are_not_in_a", ({  })) + "\n";
        if (!rest || (n = "/daemon/money_d"->parse(rest)) < 1)
            n = 0;
        if (n < 1 || n > who->query_gold())
            return "/daemon/message_d"->text("clan_deposit_how_much_you_have", ({ who->query_gold() })) + "\n";
        who->pay(n);
        clans[id]["treasury"] += n;
        save();
        tell_clan(id, "/daemon/message_d"->text("clan_puts_in_the_treasury", ({ capitalize(name), "/daemon/money_d"->text(n), "/daemon/money_d"->text(clans[id]["treasury"]) })));
        return 0;
    case "withdraw": {
        int day = time() / 86400;
        int taken, allowed;
        if (!id)
            return "/daemon/message_d"->text("clan_you_are_not_in_a", ({  })) + "\n";
        if (clans[id]["leader"] != name)
            return "/daemon/message_d"->text("clan_only_the_leader_can_take", ({  })) + "\n";
        if (!rest || (n = "/daemon/money_d"->parse(rest)) < 1)
            return "/daemon/message_d"->text("clan_withdraw_how_much_clan_withdraw", ({  })) + "\n";
        // at most a quarter of the treasury per day, so a hall's rent is never emptied in one go
        taken = clans[id]["wd_day"] == day ? clans[id]["wd_taken"] : 0;
        allowed = (clans[id]["treasury"] + taken) * "/obj/rules"->tune("clan_withdraw_percent", 25) / 100 - taken;
        if (n > allowed)
            return "/daemon/message_d"->text("clan_today_you_may_take_at", ({ (allowed > 0 ? allowed : 0) })) + "\n";
        if (!who->receive_gold(n))
            return "/daemon/message_d"->text("clan_your_purse_can_t_take", ({  })) + "\n";
        clans[id]["treasury"] -= n;
        clans[id]["wd_day"] = day;
        clans[id]["wd_taken"] = taken + n;
        save();
        "/daemon/mod_d"->audit(name, "clan_withdraw", id + " " + n);
        tell_clan(id, "/daemon/message_d"->text("clan_takes_from_the_treasury", ({ capitalize(name), "/daemon/money_d"->text(n), "/daemon/money_d"->text(clans[id]["treasury"]) })));
        return 0;
    }
    case "hall":
        if (!sizeof("/daemon/system_d"->with("buy_hall")))
            return "/daemon/message_d"->text("clan_there_are_no_halls", ({ })) + "\n";
        if (!id)
            return "/daemon/message_d"->text("clan_you_are_not_in_a", ({  })) + "\n";
        if (rest == "buy") {
            if (clans[id]["leader"] != name)
                return "/daemon/message_d"->text("clan_only_the_leader_can_rent", ({  })) + "\n";
            if (!environment(who)->query_prop("estate"))
                return "/daemon/message_d"->text("clan_the_hall_is_rented_at", ({  })) + "\n";
            return "/daemon/system_d"->first("buy_hall", ({ who, id }));
        }
        return "/daemon/system_d"->first("hall_info", ({ id, "/daemon/message_d"->text("clan_hall_buy", ({ })) }));
    case "disband":
        if (!id || clans[id]["leader"] != name)
            return "/daemon/message_d"->text("clan_only_the_leader_can_disband", ({  })) + "\n";
        if (rest != "confirm")
            return "/daemon/message_d"->text("clan_this_ends_the_clan_its", ({ clans[id]["treasury"] })) + "\n";
        "/daemon/system_d"->collect("close_hall", ({ id, "/daemon/message_d"->text("clan_the_clan_was_disbanded3", ({ })) }));
        tell_clan(id, "/daemon/message_d"->text("clan_the_clan_is_disbanded", ({ })));
        foreach (string who2 in clans[id]["members"])
            map_delete(member_of, who2);
        map_delete(clans, id);
        save();
        return 0;
    }
    return "/daemon/message_d"->text("clan_clan_commands_create_invite_join", ({  })) + "\n";
}

// for the administrator
string clanadmin(object who, string arg) {
    string verb, id;
    int n;
    if (!"/daemon/admin_d"->is_admin(who))
        return 0;
    if (!arg || arg == "list")
        return admin_list();
    if (sscanf(arg, "%s %s", verb, id) != 2)
        return "/daemon/message_d"->text("admin_clanadmin_list_disband_clan", ({ })) + "\n";
    if (verb == "disband") {
        string out = admin_disband(lower_case(id));
        if (out)
            "/daemon/mod_d"->audit(who->query_name(), "clanadmin disband", id);
        return out || "/daemon/message_d"->text("admin_no_such_clan", ({ })) + "\n";
    }
    // for a clan whose leader stays away; the name of the new one is the last word
    if (verb == "leader") {
        string *words = explode(lower_case(id), " ");
        string to = words[<1];
        string clan = implode(words[0..<2], " ");
        if (sizeof(words) < 2 || !clans[clan] || member_array(to, clans[clan]["members"]) < 0)
            return "/daemon/message_d"->text("admin_clan_leader", ({ })) + "\n";
        new_leader(clan, to);
        "/daemon/mod_d"->audit(who->query_name(), "clanadmin leader", clan + " " + to);
        return "/daemon/message_d"->text("clan_new_leader", ({ capitalize(to) })) + "\n";
    }
    if (verb == "treasury") {
        string name;
        string out;
        string *words = explode(id, " ");
        // a clan name may have spaces: the amount is the last word
        if (sizeof(words) < 2 || (n = "/daemon/money_d"->parse(words[sizeof(words) - 1])) < 1 && words[sizeof(words) - 1] != "0")
            return "/daemon/message_d"->text("admin_clanadmin_treasury_clan_gold", ({  })) + "\n";
        name = implode(words[0..sizeof(words) - 2], " ");
        out = admin_treasury(lower_case(name), n);
        if (out)
            "/daemon/mod_d"->audit(who->query_name(), "clanadmin treasury", name + " " + n);
        return out || "/daemon/message_d"->text("admin_no_such_clan_or", ({ })) + "\n";
    }
    return "/daemon/message_d"->text("admin_clanadmin_list_disband_clan", ({ })) + "\n";
}

string economy_lines() { return "/daemon/message_d"->text("admin_treasuries", ({ total_treasury() })) + "\n"; }

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    string id = member_of[name];
    if (!id)
        return;
    // the next one leads; without anyone the clan ends
    if (sizeof(clans[id]["members"]) < 2) {
        admin_disband(id);
        return;
    }
    leave_now(name, id);
    if (clans[id]["leader"] == name)
        new_leader(id, clans[id]["members"][0]);
}
