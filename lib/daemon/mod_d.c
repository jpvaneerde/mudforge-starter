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
    log_file("admin.log", sprintf("%d %s %s %s\n", time(), who, verb, arg || ""));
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
    return "This character is banned" + (b["until"] ? " for " + ((b["until"] - time()) / 3600 + 1) + " more hours" : "") + ": " + b["why"] + "\n";
}

string ban(object admin, string arg) {
    string who, why;
    int days;
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!arg || sscanf(arg, "%s %d %s", who, days, why) < 2) {
        if (!arg || sscanf(arg, "%s %d", who, days) < 2) {
            who = arg;
            days = 0;
        }
        why = why || "";
    }
    if (!who || who == "" || who == query_admin())
        return "Ban whom?\n";
    bans[lower_case(who)] = ([ "until": days > 0 ? time() + days * 86400 : 0, "why": why != "" ? why : "no reason given", "by": admin->query_name() ]);
    save();
    audit(admin->query_name(), "ban", arg);
    if (find_player(who))
        destruct(find_player(who));
    return capitalize(who) + " is banned" + (days > 0 ? " for " + days + " days" : " for good") + ".\n";
}

string unban(object admin, string who) {
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!who || !bans[who])
        return "Nobody by that name is banned.\n";
    map_delete(bans, who);
    save();
    audit(admin->query_name(), "unban", who);
    return capitalize(who) + " may come back.\n";
}

string list(object admin) {
    string out = "";
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    foreach (string who in sort_array(keys(bans), 1))
        out += sprintf("%-12s %s (by %s)\n", who, bans[who]["why"], bans[who]["by"]);
    return out == "" ? "No bans.\n" : out;
}

// report <text>: goes to the log, and to any wizard online. At most 5 a day per game, 3 a minute to stop floods.
string report(object who, string text) {
    if (!trusted())
        return 0;
    if (!text || text == "")
        return "Say what you are reporting: report <text>\n";
    if (strlen(text) > 300)
        text = text[0..299];
    if (reports_day != time() / 86400) {
        reports_day = time() / 86400;
        reports_today = 0;
    }
    reported[who->query_name()] = filter_array(reported[who->query_name()] || ({ }), (: $1 > time() - 86400 :));
    if (sizeof(reported[who->query_name()]) >= 5)
        return "You have made five reports today. The wizards have them; please wait for an answer.\n";
    if (sizeof(reported[who->query_name()]) && reported[who->query_name()][<1] > time() - 60)
        return "Please wait a minute between reports.\n";
    if (reports_today >= 500)
        return "Too many reports have been made today. Please try again tomorrow.\n";
    reported[who->query_name()] += ({ time() });
    reports_today++;
    log_file("reports.log", sprintf("%d %s in %s: %s\n", time(), who->query_name(), environment(who) ? file_name(environment(who)) : "?", text));
    foreach (object p in users())
        if (p->is_wizard())
            tell_object(p, style("[report] " + capitalize(who->query_name()) + ": " + text, "bold red") + "\n");
    return "Thank you. A wizard will look at it.\n";
}

string afk(object who, string text) {
    string name = who->query_name();
    if (!trusted())
        return 0;
    if (away[name] && (!text || text == "")) {
        map_delete(away, name);
        return "You are back.\n";
    }
    away[name] = text && text != "" ? text[0..59] : "away from keyboard";
    return "You are marked away: " + away[name] + ". Any command returns you.\n";
}

string away_note(string name) { return away[name]; }
void back(string name) { if (trusted() && away[name]) map_delete(away, name); }

// ---------- helpers: staff who are not the administrator ----------

int is_helper(string who) { return stringp(who) && helpers[who] ? 1 : 0; }
int is_staff(string who) { return stringp(who) && (who == query_admin() || is_helper(who)); }

string helper(object admin, string arg) {
    string verb, who;
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!arg || arg == "" || arg == "list")
        return sizeof(helpers) ? "Helpers: " + implode(sort_array(keys(helpers), 1), ", ") + "\n" : "No helpers.\n";
    if (sscanf(arg, "%s %s", verb, who) != 2 || !sizeof(regexp(({ who }), "^[a-z]+$")))
        return "helper add <player> | helper remove <player> | helper list\n";
    if (verb == "add") {
        if (who == query_admin())
            return "You are the administrator already.\n";
        if (!find_player(who) && !read_file("/data/players/" + who + ".o"))
            return "There is no such player.\n";
        helpers[who] = admin->query_name();
        save();
        audit(admin->query_name(), "helper add", who);
        if (find_player(who))
            tell_object(find_player(who), "You are now a helper: stat, disconnect, mute, unmute, mutes, announce, reports.\n");
        return capitalize(who) + " is a helper.\n";
    }
    if (verb == "remove") {
        if (!helpers[who])
            return "That player is not a helper.\n";
        map_delete(helpers, who);
        save();
        audit(admin->query_name(), "helper remove", who);
        return capitalize(who) + " is no longer a helper.\n";
    }
    return "helper add <player> | helper remove <player> | helper list\n";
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
    return "This address is banned: " + b["why"] + "\n";
}

string ban_ip(object admin, string arg) {
    string who, why, ip;
    int days;
    object target;
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!arg || sscanf(arg, "%s %d %s", who, days, why) < 2) {
        if (!arg || sscanf(arg, "%s %d", who, days) < 2) {
            who = arg;
            days = 0;
        }
        why = why || "";
    }
    if (!who || who == "")
        return "banip <online player> [days] [why]\n";
    target = find_player(lower_case(who));
    if (!target || !interactive(target) || !(ip = query_ip(target)))
        return "That player is not online with a connection. banip works on who is connected now.\n";
    if (target == admin || ip == query_ip(admin))
        return "That is your own address. Banning it would lock you out.\n";
    ipbans[ip] = ([ "until": days > 0 ? time() + days * 86400 : 0, "why": why != "" ? why : "no reason given", "by": admin->query_name() ]);
    save();
    audit(admin->query_name(), "banip", lower_case(who) + " " + ip);
    foreach (object p in users())
        if (p != admin && interactive(p) && query_ip(p) == ip) {
            tell_object(p, "/daemon/message_d"->text("mod_your_address_has_been", ({  })) + "\n");
            p->leave();
        }
    return "Banned the address of " + capitalize(who) + (days > 0 ? " for " + days + " days" : " for good") + ". (" + ip + ")\n";
}

string unban_ip(object admin, string ip) {
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    if (!ip || !ipbans[ip])
        return "No such address is banned. See: ipbans\n";
    map_delete(ipbans, ip);
    save();
    audit(admin->query_name(), "unbanip", ip);
    return "Unbanned " + ip + ".\n";
}

string list_ipbans(object admin) {
    string out = "";
    if (!trusted() || admin->query_name() != query_admin())
        return 0;
    foreach (string ip in sort_array(keys(ipbans), 1))
        out += sprintf("%-40s %s (by %s)\n", ip, ipbans[ip]["why"], ipbans[ip]["by"]);
    return out == "" ? "No address bans.\n" : out;
}
