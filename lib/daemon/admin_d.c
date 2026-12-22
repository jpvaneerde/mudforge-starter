// Tools for the administrator, and a few for helpers. The player object passes each typed verb here.
//
//   staff (administrator or helper)   stat <player>   disconnect <player> [why]   announce <text>   reports
//   administrator only                summon <player>   setgold <player> <gold>   giveitem <player> <path>
//                                     takeitem <player> <thing>   houses   evicthouse <player|clan>
//                                     clanadmin list|disband <clan>|treasury <clan> <gold>
//                                     auctionadmin list|cancel <id>   mailpurge <player>   economy
//                                     saveall   errors   helper add|remove|list <player>
//                                     banip <online player> [days] [why]   unbanip <address>   ipbans   reports clear
// Everything that changes anything is written to the administrators' log (see 'audit').

nosave mapping sortkey = ([ ]);

private int admin_only(object who) { return who->query_name() == query_admin(); }

private string age(int seconds) {
    if (seconds < 90)
        return seconds + " s";
    if (seconds < 5400)
        return "/daemon/message_d"->text("admin_min", ({ (seconds + 30) / 60 }));
    if (seconds < 172800)
        return (seconds + 1800) / 3600 + " h";
    return "/daemon/message_d"->text("admin_days", ({ seconds / 86400 }));
}

private string valid_name(string who) {
    if (!stringp(who))
        return 0;
    who = lower_case(who);
    return sizeof(regexp(({ who }), "^[a-z]{2,20}$")) ? who : 0;
}

private string stat(object who, string arg) {
    string t = valid_name(arg);
    object p;
    mapping b;
    string out, clan, house;
    if (!t)
        return "/daemon/message_d"->text("admin_stat_player", ({  })) + "\n";
    p = find_player(t);
    b = "/daemon/system_d"->ask("achievement_d", "board_of", ({ t }));
    if (!p && !"/daemon/social_d"->exists(t))
        return "/daemon/message_d"->text("admin_there_is_no_such_player", ({  })) + "\n";
    out = capitalize(t) + (p ? (interactive(p) ? "/daemon/message_d"->text("admin_online", ({ })) : "/daemon/message_d"->text("admin_link_dead", ({ }))) : "/daemon/message_d"->text("admin_offline", ({ })));
    if ("/daemon/mod_d"->is_staff(t))
        out += t == query_admin() ? "/daemon/message_d"->text("admin_administrator", ({ })) : "/daemon/message_d"->text("admin_helper", ({ }));
    else if (p && p->is_wizard())
        out += p->is_builder() ? "/daemon/message_d"->text("admin_builder", ({ })) : "/daemon/message_d"->text("admin_wizard", ({ }));
    out += "\n";
    if (p)
        out += "/daemon/message_d"->text("admin_level_health_xp_in", ({ p->query_level(), p->query_profession() || "adventurer", p->query_hp(), "/daemon/money_d"->word(), "/daemon/money_d"->bare(p->query_gold()), p->query_xp(), environment(p) ? environment(p)->short() : "nowhere" })) + "\n";
    else if (b)
        out += "/daemon/message_d"->text("admin_level_as_last_saved", ({ b["level"], "/daemon/money_d"->word(), "/daemon/money_d"->bare(b["gold"]), age(time() - b["at"]) })) + "\n";
    else
        out += "/daemon/message_d"->text("admin_nothing_is_recorded_about", ({ })) + "\n";
    if (b && b["legacy"])
        out += "/daemon/message_d"->text("admin_ascension_rank", ({ b["legacy"] })) + "\n";
    clan = "/daemon/system_d"->ask("clan_d", "clan_of", ({ t }));
    house = "/daemon/system_d"->ask("housing_d", "home_summary", ({ t }));
    if (clan)
        out += "/daemon/message_d"->text("admin_clan", ({ "/daemon/system_d"->ask("clan_d", "clan_title", ({ clan })), (t == "/daemon/system_d"->ask("clan_d", "leader_of", ({ clan })) ? "/daemon/message_d"->text("admin_leader", ({ })) : "") })) + "\n";
    if (house)
        out += "/daemon/message_d"->text("admin_home", ({ house })) + "\n";
    if (("/daemon/system_d"->ask("faction_d", "shop_faction", ({ })) || "none") != "none")
        out += "/daemon/message_d"->text("admin_standing_with", ({ "/daemon/system_d"->ask("faction_d", "query_name", ({ ("/daemon/system_d"->ask("faction_d", "shop_faction", ({ })) || "none") })), "/daemon/system_d"->ask("faction_d", "points", ({ t, ("/daemon/system_d"->ask("faction_d", "shop_faction", ({ })) || "none") })), "/daemon/system_d"->ask("faction_d", "level_name", ({ "/daemon/system_d"->ask("faction_d", "points", ({ t, ("/daemon/system_d"->ask("faction_d", "shop_faction", ({ })) || "none") })) })) })) + "\n";
    out += "/daemon/message_d"->text("admin_mail_waiting_unread", ({ "/daemon/system_d"->ask("mail_d", "unread", ({ t })) })) + "\n";
    if ("/daemon/mod_d"->banned(t))
        out += "/daemon/message_d"->text("admin_banned", ({ "/daemon/mod_d"->banned(t) }));
    if ("/obj/chat"->muted_for(t))
        out += "/daemon/message_d"->text("admin_muted_for", ({ age("/obj/chat"->muted_for(t)) })) + "\n";
    if (admin_only(who) && p && interactive(p))
        out += "/daemon/message_d"->text("admin_address", ({ query_ip(p) })) + "\n";
    return out;
}

private string disconnect(object who, string arg) {
    string t, why;
    object p;
    if (!arg || sscanf(arg, "%s %s", t, why) != 2)
        t = arg;
    t = valid_name(t);
    if (!t)
        return "/daemon/message_d"->text("admin_disconnect_player_why", ({  })) + "\n";
    p = find_player(t);
    if (!p)
        return "/daemon/message_d"->text("admin_that_player_is_not_in", ({  })) + "\n";
    if (t == query_admin() || p == who)
        return "/daemon/message_d"->text("admin_no", ({ })) + "\n";
    if (why && strlen(why) > 100)
        why = why[0..99];
    "/daemon/message_d"->send(p, why ? "admin_disconnected_why" : "admin_disconnected", ({ capitalize(who->query_name()), why }));
    "/daemon/mod_d"->audit(who->query_name(), "disconnect", t + (why ? " " + why : ""));
    p->leave();
    return "/daemon/message_d"->text("admin_is_disconnected", ({ capitalize(t) })) + "\n";
}

private string announce(object who, string text) {
    if (!text || text == "")
        return "/daemon/message_d"->text("admin_announce_text", ({  })) + "\n";
    if (strlen(text) > 200)
        text = text[0..199];
    foreach (object p in users())
        "/daemon/message_d"->send(p, "admin_staff_says", ({ capitalize(who->query_name()), text }));
    "/daemon/mod_d"->audit(who->query_name(), "announce", text);
    return "";
}

private string reports(object who, string arg) {
    string text, out = "";
    string *rows;
    int i, first;
    if (arg == "clear") {
        if (!admin_only(who))
            return "/daemon/message_d"->text("admin_only_the_administrator_can_clear", ({  })) + "\n";
        rm("/data/log/reports.log");
        "/daemon/mod_d"->audit(who->query_name(), "reports clear", "");
        return "/daemon/message_d"->text("admin_the_report_log_is_empty", ({  })) + "\n";
    }
    text = read_file("/data/log/reports.log");
    if (!text || text == "")
        return "/daemon/message_d"->text("admin_no_reports", ({  })) + "\n";
    rows = explode(text, "\n") - ({ "" });
    first = sizeof(rows) > 20 ? sizeof(rows) - 20 : 0;
    for (i = first; i < sizeof(rows); i++) {
        int at;
        string rest;
        if (sscanf(rows[i], "%d %s", at, rest) == 2)
            out += "/daemon/message_d"->text("admin_ago", ({ age(time() - at), rest })) + "\n";
        else
            out += rows[i] + "\n";
    }
    return out;
}

private string summon(object who, string arg) {
    string t = valid_name(arg);
    object p;
    if (!t)
        return "/daemon/message_d"->text("admin_summon_player", ({  })) + "\n";
    p = find_player(t);
    if (!p || !interactive(p))
        return "/daemon/message_d"->text("admin_that_player_is_not_online", ({  })) + "\n";
    if (p == who)
        return "/daemon/message_d"->text("admin_you_are_here_already", ({  })) + "\n";
    if (!environment(who))
        return "/daemon/message_d"->text("admin_you_are_nowhere", ({  })) + "\n";
    "/daemon/mod_d"->audit(who->query_name(), "summon", t);
    p->summoned_to(environment(who), capitalize(who->query_name()));
    return "/daemon/message_d"->text("admin_is_called_to_you", ({ capitalize(t) })) + "\n";
}

private string setgold(object who, string arg) {
    string amount;
    string t;
    int n, diff;
    object p;
    if (!arg || sscanf(arg, "%s %s", t, amount) != 2 || (n = "/daemon/money_d"->parse(amount)) < 1 && amount != "0" || !valid_name(t))
        return sizeof(regexp(({ amount || "" }), "^[0-9]+$")) ? "/daemon/message_d"->text("admin_between_and_gold", ({ 0, 100000000 })) + "\n"
            : "/daemon/message_d"->text("admin_setgold_online_player_gold", ({  })) + "\n";
    t = valid_name(t);
    p = find_player(t);
    if (!p)
        return "/daemon/message_d"->text("admin_that_player_must_be_online", ({  })) + "\n";
    if (n < 0 || n > 100000000)
        return "/daemon/message_d"->text("admin_between_and_gold", ({ 0, 100000000 })) + "\n";
    diff = n - p->query_gold();
    if (diff > 0)
        p->receive_gold(diff);
    else if (diff < 0)
        p->pay(-diff);
    "/daemon/mod_d"->audit(who->query_name(), "setgold", t + " " + n);
    tell_object(p, "/daemon/message_d"->text("admin_your_purse_has_been", ({  })) + "\n");
    return "/daemon/message_d"->text("admin_now_has_gold", ({ capitalize(t), p->query_gold() })) + "\n";
}

private string giveitem(object who, string arg) {
    string t, path;
    object p, item;
    mixed err;
    if (!arg || sscanf(arg, "%s %s", t, path) != 2 || !valid_name(t))
        return "/daemon/message_d"->text("admin_giveitem_online_player_item_path", ({  })) + "\n";
    t = valid_name(t);
    p = find_player(t);
    if (!p)
        return "/daemon/message_d"->text("admin_that_player_must_be_online", ({  })) + "\n";
    if (strsrch(path, "/area/") != 0 || strsrch(path, "..") >= 0 || strsrch(path, "#") >= 0)
        return "/daemon/message_d"->text("admin_item_paths_are_under_area", ({  })) + "\n";
    err = catch(item = clone_object(path));
    if (err || !objectp(item))
        return "/daemon/message_d"->text("admin_can_t_make_that", ({ (stringp(err) ? err : "/daemon/message_d"->text("admin_no_such_item", ({ }))) })) + "\n";
    if (living(item) || item->is_room()) {
        destruct(item);
        return "/daemon/message_d"->text("admin_that_is_not_an_item", ({  })) + "\n";
    }
    p->receive(item);
    "/daemon/mod_d"->audit(who->query_name(), "giveitem", t + " " + path);
    tell_object(p, "/daemon/message_d"->text("admin_the_staff_give_you", ({ item->short() })) + "\n");
    return "/daemon/message_d"->text("admin_gave_to", ({ item->short(), capitalize(t) })) + "\n";
}

private void destroy(object ob) {
    foreach (object inside in all_inventory(ob))
        destroy(inside);
    destruct(ob);
}

private string takeitem(object who, string arg) {
    string t, thing;
    object p;
    if (!arg || sscanf(arg, "%s %s", t, thing) != 2 || !valid_name(t))
        return "/daemon/message_d"->text("admin_takeitem_online_player_thing", ({  })) + "\n";
    t = valid_name(t);
    p = find_player(t);
    if (!p)
        return "/daemon/message_d"->text("admin_that_player_must_be_online", ({  })) + "\n";
    foreach (object ob in all_inventory(p)) {
        string s = ob->short();
        if (ob->id(thing)) {
            "/daemon/mod_d"->audit(who->query_name(), "takeitem", t + " " + s);
            destroy(ob);
            tell_object(p, "/daemon/message_d"->text("admin_the_staff_take_from", ({ s })) + "\n");
            return "/daemon/message_d"->text("admin_removed_from", ({ s, capitalize(t) })) + "\n";
        }
    }
    return "/daemon/message_d"->text("admin_carries_nothing_like_that_items", ({ capitalize(t) })) + "\n";
}

private string evicthouse(object who, string arg) {
    string t = valid_name(arg);
    string key;
    if (!t)
        return "/daemon/message_d"->text("admin_evicthouse_player_clan_name", ({ })) + "\n";
    key = "/daemon/system_d"->ask("housing_d", "has_key", ({ "p:" + t })) ? "p:" + t : "/daemon/system_d"->ask("housing_d", "has_key", ({ "c:" + t })) ? "c:" + t : 0;
    if (!key)
        return "/daemon/message_d"->text("admin_no_such_house_or_hall", ({  })) + "\n";
    "/daemon/mod_d"->audit(who->query_name(), "evicthouse", key);
    "/daemon/system_d"->ask("housing_d", "evict", ({ key, "/daemon/message_d"->text("admin_an_administrator_closed_it", ({ })) }));
    return "/daemon/message_d"->text("admin_evicted_the_placed_things_wait", ({ key })) + "\n";
}

private string clanadmin(object who, string arg) {
    string verb, id;
    int n;
    if (!arg || arg == "list")
        return "/daemon/system_d"->ask("clan_d", "admin_list", ({ }));
    if (sscanf(arg, "%s %s", verb, id) != 2)
        return "/daemon/message_d"->text("admin_clanadmin_list_disband_clan", ({ })) + "\n";
    if (verb == "disband") {
        string out = "/daemon/system_d"->ask("clan_d", "admin_disband", ({ lower_case(id) }));
        if (out)
            "/daemon/mod_d"->audit(who->query_name(), "clanadmin disband", id);
        return out || "/daemon/message_d"->text("admin_no_such_clan", ({ })) + "\n";
    }
    if (verb == "treasury") {
        string name;
        string out;
        string *words = explode(id, " ");
        // a clan name may have spaces: the amount is the last word
        if (sizeof(words) < 2 || (n = "/daemon/money_d"->parse(words[sizeof(words) - 1])) < 1 && words[sizeof(words) - 1] != "0")
            return "/daemon/message_d"->text("admin_clanadmin_treasury_clan_gold", ({  })) + "\n";
        name = implode(words[0..sizeof(words) - 2], " ");
        out = "/daemon/system_d"->ask("clan_d", "admin_treasury", ({ lower_case(name), n }));
        if (out)
            "/daemon/mod_d"->audit(who->query_name(), "clanadmin treasury", name + " " + n);
        return out || "/daemon/message_d"->text("admin_no_such_clan_or", ({ })) + "\n";
    }
    return "/daemon/message_d"->text("admin_clanadmin_list_disband_clan", ({ })) + "\n";
}

private string auctionadmin(object who, string arg) {
    string verb;
    int id;
    string out;
    if (!arg || arg == "list")
        return "/daemon/system_d"->ask("auction_d", "admin_list", ({ }));
    if (sscanf(arg, "%s %d", verb, id) != 2 || verb != "cancel")
        return "/daemon/message_d"->text("admin_auctionadmin_list_cancel_id", ({ })) + "\n";
    out = "/daemon/system_d"->ask("auction_d", "admin_cancel", ({ id }));
    if (out)
        "/daemon/mod_d"->audit(who->query_name(), "auctionadmin cancel", "" + id);
    return out || "/daemon/message_d"->text("admin_no_such_listing", ({ })) + "\n";
}

private string mailpurge(object who, string arg) {
    string t = valid_name(arg);
    if (!t)
        return "/daemon/message_d"->text("admin_mailpurge_player", ({  })) + "\n";
    "/daemon/system_d"->ask("mail_d", "purge", ({ t }));
    "/daemon/mod_d"->audit(who->query_name(), "mailpurge", t);
    return "/daemon/message_d"->text("admin_cleared_the_mailbox_of", ({ capitalize(t) })) + "\n";
}

// gold in circulation: online purses now, the rest as of each player's last save
private string economy() {
    mapping board = ("/daemon/system_d"->ask("achievement_d", "all_board", ({ })) || ([ ]));
    mapping online = ([ ]);
    mapping auction = ("/daemon/system_d"->ask("auction_d", "totals", ({ })) || ([ ]));
    int purses, treasuries, i;
    // (a gold figure is the live purse for anyone online, the last saved one for the rest)
    string out;
    string *names;
    foreach (object p in users())
        if (p->is_player())
            online[p->query_name()] = p->query_gold();
    sortkey = ([ ]);
    foreach (string n in keys(board))
        sortkey[n] = board[n]["gold"];
    foreach (string n in keys(online))
        sortkey[n] = online[n];
    foreach (string n in keys(sortkey))
        purses += sortkey[n];
    treasuries = "/daemon/system_d"->ask("clan_d", "total_treasury", ({ }));
    out = "/daemon/message_d"->text("admin_in_the_bank", ({ capitalize("/daemon/money_d"->word()), "/daemon/money_d"->bare("/daemon/system_d"->ask("bank_d", "total", ({ }))) })) + "\n";
    out += "/daemon/message_d"->text("admin_players_ranked_online_in", ({ sizeof(keys(board)), sizeof(keys(online)), capitalize("/daemon/money_d"->word()), "/daemon/money_d"->bare(purses), capitalize("/daemon/money_d"->word()), "/daemon/money_d"->bare(treasuries), capitalize("/daemon/money_d"->word()), "/daemon/money_d"->bare(auction["proceeds"]), auction["listings"], "/daemon/system_d"->ask("housing_d", "home_count", ({ })) })) + "\n";
    names = sort_array(keys(sortkey), (: sortkey[$2] - sortkey[$1] :));
    out += "/daemon/message_d"->text("admin_richest", ({ })) + "\n";
    foreach (string n in names) {
        if (i++ >= 5)
            break;
        out += sprintf("  %-14s %s\n", capitalize(n), "/daemon/money_d"->text(sortkey[n]));
    }
    return out;
}

private string saveall(object who) {
    int n;
    foreach (object p in users())
        if (p->is_player()) {
            p->save_me();
            n++;
        }
    "/daemon/system_d"->ask("achievement_d", "sync", ({ }));
    "/daemon/system_d"->ask("faction_d", "sync", ({ }));
    "/daemon/system_d"->ask("profession_d", "sync", ({ }));
    "/daemon/mod_d"->audit(who->query_name(), "saveall", "" + n);
    return "/daemon/message_d"->text("admin_saved_players_and_the_daemons", ({ n })) + "\n";
}

private string errors() {
    string *lines = recent_errors();
    string out = "";
    foreach (string line in lines) {
        int secs;
        string rest;
        if (sscanf(line, "%d %s", secs, rest) == 2)
            out += "/daemon/message_d"->text("admin_ago", ({ age(secs), rest })) + "\n";
    }
    return out == "" ? "/daemon/message_d"->text("admin_no_problems_noted_since", ({ })) + "\n" : out;
}

string command(object who, string verb, string arg) {
    if (!trusted() || !objectp(who) || !who->is_player() || !"/daemon/mod_d"->is_staff(who->query_name()))
        return 0;
    switch (verb) {
        case "stat": return stat(who, arg);
        case "disconnect": return disconnect(who, arg);
        case "announce": return announce(who, arg);
        case "reports": return reports(who, arg);
    }
    if (!admin_only(who))
        return 0;
    switch (verb) {
        case "summon": return summon(who, arg);
        case "setgold": return setgold(who, arg);
        case "giveitem": return giveitem(who, arg);
        case "takeitem": return takeitem(who, arg);
        case "houses": return "/daemon/system_d"->ask("housing_d", "overview", ({ }));
        case "evicthouse": return evicthouse(who, arg);
        case "clanadmin": return clanadmin(who, arg);
        case "auctionadmin": return auctionadmin(who, arg);
        case "mailpurge": return mailpurge(who, arg);
        case "economy": return economy();
        case "saveall": return saveall(who);
        case "errors": return errors();
        case "helper": return "/daemon/mod_d"->helper(who, arg);
        case "banip": return "/daemon/mod_d"->ban_ip(who, arg);
        case "unbanip": return "/daemon/mod_d"->unban_ip(who, arg);
        case "ipbans": return "/daemon/mod_d"->list_ipbans(who);
    }
    return 0;
}
