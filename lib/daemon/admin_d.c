// Tools for the administrator, and a few for helpers. The player object passes each typed verb here.
//
//   all staff (helpers, builders too)  stat <player>   disconnect <player> [why]   announce <text>   reports
//   administrator only                summon <player>   setgold <player> <gold>   giveitem <player> <path>
//                                     takeitem <player> <thing>   economy   saveall   errors
//                                     helper add|remove|list <player>
//                                     banip <online player> [days] [why]   unbanip <address>   ipbans   reports clear
// (the systems have their own: clanadmin, houses, mailpurge and so on)
// Everything that changes anything is written to the administrators' log (see 'audit').

nosave mapping sortkey = ([ ]);

private int admin_only(object who) { return who->query_name() == query_admin(); }

// for the staff commands of the systems: is this the administrator, typing it?
int is_admin(object who) { return trusted() && objectp(who) && who->is_player() && admin_only(who); }

private string age(int seconds) {
    if (seconds < 90)
        return "/daemon/message_d"->text("admin_seconds", ({ seconds }));
    if (seconds < 5400)
        return "/daemon/message_d"->text("admin_min", ({ (seconds + 30) / 60 }));
    if (seconds < 172800)
        return "/daemon/message_d"->text("admin_hours", ({ (seconds + 1800) / 3600 }));
    return "/daemon/message_d"->text("admin_days", ({ seconds / 86400 }));
}

private string valid_name(string who) {
    if (!stringp(who))
        return 0;
    who = lower_case(who);
    return sizeof(regexp(({ who }), "^[a-z]{2,20}$")) ? who : 0;
}

string a_name(string who) { return valid_name(who); }

private string stat(object who, string arg) {
    string t = valid_name(arg);
    object p;
    mapping b;
    string out;
    if (!t)
        return "/daemon/message_d"->text("admin_stat_player", ({  })) + "\n";
    p = find_player(t);
    b = "/daemon/system_d"->first("record_of", ({ t }));
    if (!p && !"/daemon/social_d"->exists(t))
        return "/daemon/message_d"->text("admin_there_is_no_such_player", ({  })) + "\n";
    out = capitalize(t) + (p ? (interactive(p) ? "/daemon/message_d"->text("admin_online", ({ })) : "/daemon/message_d"->text("admin_link_dead", ({ }))) : "/daemon/message_d"->text("admin_offline", ({ })));
    if (t == query_admin())
        out += "/daemon/message_d"->text("admin_administrator", ({ }));
    else if ("/daemon/mod_d"->is_helper(t))
        out += "/daemon/message_d"->text("admin_helper", ({ }));
    if (t != query_admin() && p && p->is_wizard())
        out += p->is_builder() ? "/daemon/message_d"->text("admin_builder", ({ })) : "/daemon/message_d"->text("admin_wizard", ({ }));
    out += "\n";
    if (p)
        out += "/daemon/message_d"->text("admin_level_health_xp_in", ({ p->query_level(), p->query_profession() || "/daemon/message_d"->text("word_adventurer", ({ })), p->query_hp(), "/daemon/money_d"->word(), "/daemon/money_d"->bare(p->query_gold()), p->query_xp(), environment(p) ? environment(p)->short() : "nowhere" })) + "\n";
    else if (b)
        out += "/daemon/message_d"->text("admin_level_as_last_saved", ({ b["level"], "/daemon/money_d"->word(), "/daemon/money_d"->bare(b["gold"]), age(time() - b["at"]) })) + "\n";
    else
        out += "/daemon/message_d"->text("admin_nothing_is_recorded_about", ({ })) + "\n";
    out += "/daemon/system_d"->text("stat_lines", ({ t }));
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

// the last lines of a log that keeps the time in front ("[date] file: seconds words"), as how long ago it was; 0 when it is empty
string last_of(string log, int lines) {
    string *rows = trusted() ? (file_lines("/data/log/" + log) || ({ })) - ({ "" }) : ({ });
    string out = "";
    foreach (string row in sizeof(rows) > lines ? rows[sizeof(rows) - lines..] : rows) {
        string stamp, by, rest;
        int at;
        out += (sscanf(row, "[%s] %s: %d %s", stamp, by, at, rest) == 4 ? "/daemon/message_d"->text("admin_ago", ({ age(time() - at), rest })) : row) + "\n";
    }
    return sizeof(rows) ? out : 0;
}

private string reports(object who, string arg) {
    if (arg == "clear") {
        if (!admin_only(who))
            return "/daemon/message_d"->text("admin_only_the_administrator_can_clear", ({  })) + "\n";
        rm("/data/log/reports.log");
        "/daemon/mod_d"->audit(who->query_name(), "reports clear", "");
        return "/daemon/message_d"->text("admin_the_report_log_is_empty", ({  })) + "\n";
    }
    return last_of("reports.log", 20) || "/daemon/message_d"->text("admin_no_reports", ({  })) + "\n";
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
    p->passed_on();         // saved when the command is over
    "/daemon/mod_d"->audit(who->query_name(), "setgold", t + " " + n);
    "/daemon/message_d"->send(p, "admin_your_purse_has_been", ({ }));
    return "/daemon/message_d"->text("admin_now_has_gold", ({ capitalize(t), p->query_gold() })) + "\n";
}

private string giveitem(object who, string arg) {
    string t, path;
    object p, item;
    mixed err;
    if (!arg || sscanf(arg, "%s %s", t, path) != 2 || !valid_name(t))
        return "/daemon/message_d"->text("admin_giveitem_online_player_item_path", ({ implode("/daemon/config_d"->content_dirs(), ", ") })) + "\n";
    t = valid_name(t);
    p = find_player(t);
    if (!p)
        return "/daemon/message_d"->text("admin_that_player_must_be_online", ({  })) + "\n";
    if (!"/daemon/config_d"->is_content(path) || strsrch(path, "#") >= 0)
        return "/daemon/message_d"->text("admin_item_paths_are_under_area", ({ implode("/daemon/config_d"->content_dirs(), ", ") })) + "\n";
    err = catch(item = clone_object(path));
    if (err || !objectp(item))
        return "/daemon/message_d"->text("admin_can_t_make_that", ({ (stringp(err) ? err : "/daemon/message_d"->text("admin_no_such_item", ({ }))) })) + "\n";
    if (living(item) || item->is_room()) {
        destruct(item);
        return "/daemon/message_d"->text("admin_that_is_not_an_item", ({  })) + "\n";
    }
    p->receive(item);
    p->passed_on();
    "/daemon/mod_d"->audit(who->query_name(), "giveitem", t + " " + path);
    "/daemon/message_d"->send(p, "admin_the_staff_give_you", ({ item->short() }));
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
            p->passed_on();
            "/daemon/message_d"->send(p, "admin_the_staff_take_from", ({ s }));
            return "/daemon/message_d"->text("admin_removed_from", ({ s, capitalize(t) })) + "\n";
        }
    }
    return "/daemon/message_d"->text("admin_carries_nothing_like_that_items", ({ capitalize(t) })) + "\n";
}

// gold in circulation: online purses now, the rest as of each player's last save
private string economy() {
    mapping board = ("/daemon/system_d"->first("all_board", ({ })) || ([ ]));
    mapping online = ([ ]);
    int purses, i;
    // (a gold figure is the live purse for anyone online, the last saved one for the rest)
    string out;
    string *names;
    foreach (object p in users())
        if (p->is_player())
            online[p->query_name()] = p->query_gold();
    // everyone's purse as it was saved, and for who is here as it is now
    purses = sum_by(board, "gold");
    sortkey = ([ ]);
    foreach (string n in top_by(board, "gold", 5 + sizeof(online)))
        sortkey[n] = board[n]["gold"];
    foreach (string n in keys(online)) {
        purses += online[n] - (board[n] ? board[n]["gold"] : 0);
        sortkey[n] = online[n];
    }
    out = "/daemon/message_d"->text("admin_purses", ({ sizeof(board), sizeof(keys(online)), capitalize("/daemon/money_d"->word()), "/daemon/money_d"->bare(purses) })) + "\n";
    out += "/daemon/system_d"->text("economy_lines", ({ }));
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
            if (catch(p->save_surely()))
                return "/daemon/message_d"->text("save_trouble_admin", ({ p->query_name() })) + "\n";
            n++;
        }
    "/daemon/system_d"->collect("sync", ({ }));
    "/daemon/mod_d"->audit(who->query_name(), "saveall", "" + n);
    return "/daemon/message_d"->text("admin_saved_players_and_the_daemons", ({ n })) + "\n";
}

// An error in something that runs on its own (a job, a handler, a system that starts) was caught: into its log, and into the list of
// 'errors', since nobody was there to see it.
void caught(string log, string text) {
    if (strsrch(file_name(previous_object()), "/wizards/") == 0)
        return;
    log_file(log, text);
    note_error(text);
}

// is this problem in the code of that wizard, or was that code at work when it happened?
private int is_of(string line, string wizard) {
    string before, names;
    return strsrch(line, "/wizards/" + wizard + "/") >= 0
        || sscanf(line, "%s(code of the wizard %s was at work)", before, names) == 2 && member(explode(names, ", "), wizard) >= 0;
}

// all of them for the administrator; for a wizard those of the wizard's own code
private string errors(string wizard) {
    string *lines = recent_errors();
    string out = "";
    foreach (string line in lines) {
        int secs;
        string rest;
        if (sscanf(line, "%d %s", secs, rest) == 2 && (!wizard || is_of(rest, wizard)))
            out += "/daemon/message_d"->text("admin_ago", ({ age(secs), rest })) + "\n";
    }
    return out == "" ? "/daemon/message_d"->text("admin_no_problems_noted_since", ({ })) + "\n" : out;
}

// ----- when something is wrong -----
// from the master: a save, or only the daily copy, went wrong; 0 when it is over
void save_trouble(mixed why, int copy) {
    object admin = find_player(query_admin());
    if (!trusted())
        return;
    if (!copy)
        foreach (object p in users())
            if (p->is_player())
                "/daemon/message_d"->send(p, why ? "save_trouble" : "save_trouble_over", ({ }));
    if (why && admin)
        "/daemon/message_d"->send(admin, "save_trouble_admin", ({ why }));
}

void create() { "/daemon/event_d"->listen("login", this_object()); }
void on_login(object who) {
    string start = "/obj/rules"->query_start_room();
    if (trusted() && is_admin(who) && !"/obj/rules"->room_loads(start))
        "/daemon/message_d"->send(who, "admin_start_room_broken", ({ start }));
}

// ----- someone who wants to be forgotten -----
// Takes away a character, or an account with all of its characters, and everything the game keeps about them. A daemon that keeps
// something by the name of a player has a function  void forget_player(string name).
private int has_folder(string name) {
    mixed files;
    return !catch(files = get_dir("/wizards/" + name + "/")) && sizeof(files) > 0;
}
private string erase(object who, string arg) {
    string name, sure, *names;
    if (!arg)
        return "/daemon/message_d"->text("admin_erase_usage", ({ })) + "\n";
    if (sscanf(arg, "%s %s", name, sure) != 2)
        name = arg;
    name = lower_case(name);
    names = "/daemon/acct_d"->everyone_of(name);
    if (!sizeof(names) && valid_name(name) && file_exists("/data/players/" + name + ".o"))
        names = ({ name });
    if (!sizeof(names))
        return "/daemon/message_d"->text("admin_erase_nobody", ({ name })) + "\n";
    foreach (string each in names) {
        if (each == query_admin())
            return "/daemon/message_d"->text("admin_erase_not_you", ({ })) + "\n";
        if (find_player(each))
            return "/daemon/message_d"->text("admin_erase_is_here", ({ capitalize(each) })) + "\n";
    }
    if (sure != "yes")
        return "/daemon/message_d"->text("admin_erase_sure", ({ name, implode(map_array(names, (: capitalize($1) :)), ", ") })) + "\n";
    // the account's own name too, which need not be a character
    foreach (string each in names - ({ name }) + ({ name })) {
        foreach (string daemon in ({ "/daemon/acct_d", "/obj/accounts", "/daemon/mod_d", "/daemon/social_d", "/daemon/guess_d", "/obj/chat", "/obj/party" }))
            daemon->forget_player(each);
        "/daemon/system_d"->collect("forget_player", ({ each }));
        rm("/data/players/" + each + ".o");
        erase_from_logs(each, "(erased)");
    }
    "/daemon/system_d"->collect("sync", ({ }));
    erase_from_logs(name, "(erased)");
    "/daemon/mod_d"->audit(who->query_name(), "erase", "");
    return "/daemon/message_d"->text("admin_erased", ({ sizeof(names) })) + "\n"
        + (has_folder(name) ? "/daemon/message_d"->text("admin_erase_wizard", ({ name })) + "\n" : "");
}

string command(object who, string verb, string arg) {
    if (!trusted() || !objectp(who) || !who->is_player() || !"/daemon/mod_d"->is_staff(who->query_name()))
        return 0;
    switch (verb) {
        case "stat": return stat(who, arg);
        case "disconnect": return disconnect(who, arg);
        case "announce": return announce(who, arg);
        case "reports": return reports(who, arg);
        case "errors": return is_admin(who) ? errors(0) : who->is_wizard() ? errors(who->query_name()) : 0;
    }
    if (!admin_only(who))
        return 0;
    switch (verb) {
        case "summon": return summon(who, arg);
        case "setgold": return setgold(who, arg);
        case "giveitem": return giveitem(who, arg);
        case "takeitem": return takeitem(who, arg);
        case "economy": return economy();
        case "saveall": return saveall(who);
        case "erase": return erase(who, arg);
        case "helper": return "/daemon/mod_d"->helper(who, arg);
        case "banip": return "/daemon/mod_d"->ban_ip(who, arg);
        case "unbanip": return "/daemon/mod_d"->unban_ip(who, arg);
        case "ipbans": return "/daemon/mod_d"->list_ipbans(who);
    }
    return 0;
}
