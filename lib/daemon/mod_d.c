// Moderation: bans, player reports, the administrators' action log, and who is away.
//   ban <name> [days] [why]   unban <name>   bans   report <text>   afk [text]   audit [n]
// Everything here is kept in daemon data; only the game's own code can change it.

mapping bans = ([ ]);       // player : ([ "until": time or 0 for good, "why": text, "by": admin ])
mapping helpers = ([ ]);    // player : who named them. Helpers can look, disconnect, mute and announce; nothing else.
mapping ipbans = ([ ]);     // address : ([ "until", "why", "by" ])
mapping away = ([ ]);       // player : text (kept in memory only)
nosave mapping reported = ([ ]);   // player : ({ times of their reports today })
int reports_today;
int reports_day;

private void save() {
    store_sync("moderation.bans", bans);
    store_sync("moderation.helpers", helpers);
    store_sync("moderation.ipbans", ipbans);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    bans = store_load("moderation.bans");
    found += sizeof(bans);
    helpers = store_load("moderation.helpers");
    found += sizeof(helpers);
    ipbans = store_load("moderation.ipbans");
    found += sizeof(ipbans);
    if (found)
        return;
    old = load_data("moderation");
    if (!mapp(old))
        return;
    bans = mapp(old["bans"]) ? old["bans"] : ([ ]);
    helpers = mapp(old["helpers"]) ? old["helpers"] : ([ ]);
    ipbans = mapp(old["ipbans"]) ? old["ipbans"] : ([ ]);
    save();
}

void create() {
    load_all();
}

// a line in the administrators' log
void audit(string who, string verb, string arg) {
    if (!trusted())
        return;
    log_file("admin.log", sprintf("%d %s: %s %s\n", time(), who, verb, arg || ""));
}

// the login object asks before letting a character in
string banned(string who) {
    mapping b = bans[who];
    if (!b)
        return 0;
    if (b["until"] && b["until"] < time()) {
        map_delete(bans, who);
        save();
        return 0;
    }
    return "/daemon/message_d"->text("mod_this_character_is_banned", ({ (b["until"] ? "/daemon/message_d"->text("mod_for_more_hours", ({ ((b["until"] - time()) / 3600 + 1) })) : ""), b["why"] })) + "\n";
}

// "<name> [days] [why]" as ({ name, days (0: for good), why })
private mixed *ban_words(string arg) {
    string *words = explode(arg || "", " ") - ({ "" });
    int days, from = 1;
    if (!sizeof(words))
        return ({ "", 0, "" });
    if (sizeof(words) > 1 && sizeof(regexp(({ words[1] }), "^[0-9]{1,5}$"))) {
        days = to_int(words[1]);
        from = 2;
    }
    return ({ lower_case(words[0]), days, implode(words[from..], " ") });
}

string ban(object admin, string arg) {
    string who, why;
    int days;
    mixed *words = ban_words(arg);
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    who = words[0];
    days = words[1];
    why = words[2];
    if (who == "" || who == query_admin())
        return "/daemon/message_d"->text("mod_ban_whom", ({ })) + "\n";
    if (!find_player(who) && !"/daemon/social_d"->exists(who))
        return "/daemon/message_d"->text("mod_there_is_no_such_player", ({ })) + "\n";
    bans[who] = ([ "until": days > 0 ? time() + days * 86400 : 0, "why": why != "" ? why : "/daemon/message_d"->text("mod_no_reason_given", ({ })), "by": admin->query_name() ]);
    save();
    audit(admin->query_name(), "ban", arg);
    if (find_player(who))
        destruct(find_player(who));
    return "/daemon/message_d"->text("mod_is_banned", ({ capitalize(who), (days > 0 ? "/daemon/message_d"->text("mod_for_days", ({ days })) : "/daemon/message_d"->text("mod_for_good", ({ }))) })) + "\n";
}

string unban(object admin, string who) {
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!who || !bans[who])
        return "/daemon/message_d"->text("mod_nobody_by_that_name_is", ({  })) + "\n";
    map_delete(bans, who);
    save();
    audit(admin->query_name(), "unban", who);
    return "/daemon/message_d"->text("mod_may_come_back", ({ capitalize(who) })) + "\n";
}

string list(object admin) {
    string out = "";
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    foreach (string who in sort_array(keys(bans), 1))
        out += "/daemon/message_d"->text("mod_by", ({ who, bans[who]["why"], bans[who]["by"] })) + "\n";
    return out == "" ? "/daemon/message_d"->text("mod_no_bans", ({ })) + "\n" : out;
}

// report <text>: goes to the log, and to any wizard online. At most 5 a day per game, 3 a minute to stop floods.
string report(object who, string text) {
    if (!trusted())
        return 0;
    if (!text || text == "")
        return "/daemon/message_d"->text("mod_say_what_you_are_reporting", ({  })) + "\n";
    if (strlen(text) > 300)
        text = text[0..299];
    if (reports_day != time() / 86400) {
        reports_day = time() / 86400;
        reports_today = 0;
    }
    reported[who->query_name()] = filter_array(reported[who->query_name()] || ({ }), (: $1 > time() - 86400 :));
    if (sizeof(reported[who->query_name()]) >= "/obj/rules"->tune("reports_a_day", 5))
        return "/daemon/message_d"->text("mod_you_have_made_five_reports", ({ sizeof(reported[who->query_name()]) })) + "\n";
    if (sizeof(reported[who->query_name()]) && reported[who->query_name()][<1] > time() - "/obj/rules"->tune("report_seconds", 60))
        return "/daemon/message_d"->text("mod_please_wait_a_minute_between", ({  })) + "\n";
    if (reports_today >= "/obj/rules"->tune("reports_all", 500))
        return "/daemon/message_d"->text("mod_too_many_reports_have_been", ({  })) + "\n";
    reported[who->query_name()] += ({ time() });
    reports_today++;
    log_file("reports.log", sprintf("%d %s in %s: %s\n", time(), who->query_name(), environment(who) ? file_name(environment(who)) : "?", text));
    foreach (object p in users())
        if (p->is_wizard())
            "/daemon/message_d"->send(p, "mod_report", ({ capitalize(who->query_name()), text }));
    return "/daemon/message_d"->text("mod_thank_you_a_wizard_will", ({  })) + "\n";
}

string afk(object who, string text) {
    string name = who->query_name();
    if (!trusted())
        return 0;
    if (away[name] && (!text || text == "")) {
        map_delete(away, name);
        return "/daemon/message_d"->text("mod_you_are_back", ({  })) + "\n";
    }
    away[name] = text && text != "" ? text[0..59] : "/daemon/message_d"->text("mod_away_from_keyboard", ({ }));
    return "/daemon/message_d"->text("mod_you_are_marked_away_any", ({ away[name] })) + "\n";
}

string away_note(string name) { return away[name]; }
void back(string name) { if (trusted() && away[name]) map_delete(away, name); }

// ---------- the staff ----------

int is_helper(string who) { return stringp(who) && helpers[who] ? 1 : 0; }
// everyone who looks after the game: helpers, builders, wizards and the administrator
int is_staff(string who) {
    object p;
    if (!stringp(who))
        return 0;
    if (who == query_admin() || is_helper(who))
        return 1;
    p = find_player(who);
    return p && p->is_wizard() ? 1 : 0;
}

string helper(object admin, string arg) {
    string verb, who;
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!arg || arg == "" || arg == "list")
        return sizeof(helpers) ? "/daemon/message_d"->text("mod_helpers", ({ implode(sort_array(keys(helpers), 1), ", ") })) + "\n" : "/daemon/message_d"->text("mod_no_helpers", ({ })) + "\n";
    if (sscanf(arg, "%s %s", verb, who) != 2 || !sizeof(regexp(({ who }), "^[a-z]+$")))
        return "/daemon/message_d"->text("mod_helper_add_player_helper", ({ })) + "\n";
    if (verb == "add") {
        if (who == query_admin())
            return "/daemon/message_d"->text("mod_you_are_the_administrator_already", ({  })) + "\n";
        if (!find_player(who) && !file_exists("/data/players/" + who + ".o"))
            return "/daemon/message_d"->text("mod_there_is_no_such_player", ({  })) + "\n";
        helpers[who] = admin->query_name();
        save();
        audit(admin->query_name(), "helper add", who);
        if (find_player(who))
            "/daemon/message_d"->send(find_player(who), "mod_you_are_now_a_helper", ({ }));
        return "/daemon/message_d"->text("mod_is_a_helper", ({ capitalize(who) })) + "\n";
    }
    if (verb == "remove") {
        if (!helpers[who])
            return "/daemon/message_d"->text("mod_that_player_is_not_a", ({  })) + "\n";
        map_delete(helpers, who);
        save();
        audit(admin->query_name(), "helper remove", who);
        return "/daemon/message_d"->text("mod_is_no_longer_a_helper", ({ capitalize(who) })) + "\n";
    }
    return "/daemon/message_d"->text("mod_helper_add_player_helper", ({ })) + "\n";
}

// ---------- bans by address ----------
// The login object asks at login. Players behind one shared address (a family, an office) share a ban,
// so use it only when a name ban is not enough.

string ip_banned(string ip) {
    mapping b = ipbans[ip];
    if (!stringp(ip) || !b)
        return 0;
    if (b["until"] && b["until"] < time()) {
        map_delete(ipbans, ip);
        save();
        return 0;
    }
    return "/daemon/message_d"->text("mod_this_address_is_banned", ({ b["why"] })) + "\n";
}

string ban_ip(object admin, string arg) {
    string who, why, ip;
    int days;
    object target;
    mixed *words = ban_words(arg);
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    who = words[0];
    days = words[1];
    why = words[2];
    if (who == "")
        return "/daemon/message_d"->text("mod_banip_online_player_days_why", ({  })) + "\n";
    target = find_player(who);
    if (!target || !interactive(target) || !(ip = query_ip(target)))
        return "/daemon/message_d"->text("mod_that_player_is_not_online", ({  })) + "\n";
    if (target == admin || ip == query_ip(admin))
        return "/daemon/message_d"->text("mod_that_is_your_own_address", ({  })) + "\n";
    ipbans[ip] = ([ "until": days > 0 ? time() + days * 86400 : 0, "why": why != "" ? why : "/daemon/message_d"->text("mod_no_reason_given", ({ })), "by": admin->query_name() ]);
    save();
    audit(admin->query_name(), "banip", who + " " + ip);
    foreach (object p in users())
        if (p != admin && interactive(p) && query_ip(p) == ip) {
            "/daemon/message_d"->send(p, "mod_your_address_has_been", ({ }));
            p->leave();
        }
    return "/daemon/message_d"->text("mod_banned_the_address_of", ({ capitalize(who), (days > 0 ? "/daemon/message_d"->text("mod_for_days", ({ days })) : "/daemon/message_d"->text("mod_for_good", ({ }))), ip })) + "\n";
}

string unban_ip(object admin, string ip) {
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!ip || !ipbans[ip])
        return "/daemon/message_d"->text("mod_no_such_address_is_banned", ({  })) + "\n";
    map_delete(ipbans, ip);
    save();
    audit(admin->query_name(), "unbanip", ip);
    return "/daemon/message_d"->text("mod_unbanned", ({ ip })) + "\n";
}

string list_ipbans(object admin) {
    string out = "";
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    foreach (string ip in sort_array(keys(ipbans), 1))
        out += "/daemon/message_d"->text("mod_by2", ({ ip, ipbans[ip]["why"], ipbans[ip]["by"] })) + "\n";
    return out == "" ? "/daemon/message_d"->text("mod_no_address_bans", ({ })) + "\n" : out;
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(bans, name);
    m_delete(helpers, name);
    m_delete(away, name);
    m_delete(reported, name);
    save();
}
