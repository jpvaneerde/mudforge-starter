// Things players have done, the titles they earn, and the rankings.
//
//   achievements      what you have done and what is left          top [clans|kills|rich]
// Other daemons report with count(who, what, n) or mark(who, flag).

mapping stats = ([ ]);      // player : ([ "kills", "deaths", "rooms", "crafted", "quests", "trades", ... ])
mapping seen = ([ ]);       // player : ([ room path : 1 ])  rooms entered, up to 300
mapping flags = ([ ]);      // player : ([ flag : 1 ])
mapping board = ([ ]);      // player : ([ "level", "xp", "gold", "legacy", "at" ])

// id : ({ title shown, stat or flag, needed, the free title it grants (or "") })
nosave mapping sortkey = ([ ]);   // what a ranking sorts by, while it sorts
mapping defs = ([
    "first_blood": ({ "First Blood", "kills", 1, "" }),
    "hunter":      ({ "Hunter", "kills", 100, "Hunter" }),
    "monster_slayer": ({ "Monster Slayer", "kills", 1500, "Monster Slayer" }),
    "explorer":    ({ "Explorer", "rooms", 15, "Explorer" }),
    "survivor":    ({ "Down but not out", "deaths", 10, "Stubborn" }),
    "apothecary":  ({ "Apothecary", "crafted", 25, "Apothecary" }),
    "helper":      ({ "Helpful", "quests", 3, "Helper" }),
    "trader":      ({ "Trader", "trades", 5, "Trader" }),
    "homeowner":   ({ "Homeowner", "house", 1, "Homeowner" }),
    "clan_founder": ({ "Clan founder", "clan", 1, "" }),
    "level_10":    ({ "Level 10", "level10", 1, "" }),
    "level_25":    ({ "Level 25", "level25", 1, "Veteran" }),
    "ascended":    ({ "Ascended", "ascended", 1, "Ascended" }),
]);
mapping done = ([ ]);       // player : ({ ids })

private void save() {
    store_sync("achievements.stats", stats);
    store_sync("achievements.seen", seen);
    store_sync("achievements.flags", flags);
    store_sync("achievements.board", board);
    store_sync("achievements.done", done);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    stats = store_load("achievements.stats");
    found += sizeof(stats);
    seen = store_load("achievements.seen");
    found += sizeof(seen);
    flags = store_load("achievements.flags");
    found += sizeof(flags);
    board = store_load("achievements.board");
    found += sizeof(board);
    done = store_load("achievements.done");
    found += sizeof(done);
    if (found)
        return;
    old = load_data("achievements");
    if (!mapp(old))
        return;
    stats = mapp(old["stats"]) ? old["stats"] : ([ ]);
    seen = mapp(old["seen"]) ? old["seen"] : ([ ]);
    flags = mapp(old["flags"]) ? old["flags"] : ([ ]);
    board = mapp(old["board"]) ? old["board"] : ([ ]);
    done = mapp(old["done"]) ? old["done"] : ([ ]);
    save();
}

void create() {
    load_all();
    "/daemon/event_d"->listen("death", this_object());
    "/daemon/event_d"->listen("enter", this_object());
    call_out("flush", 300);
}

void flush() { call_out("flush", 300); save(); }
void sync() { if (trusted()) save(); }
mapping board_of(string who) { return trusted() && board[who] ? board[who] + ([ ]) : 0; }
mapping all_board() { return trusted() ? board + ([ ]) : ([ ]); }

private int value(string who, string what) {
    if (flags[who] && flags[who][what])
        return 1;
    return stats[who] ? stats[who][what] : 0;
}

private void check(string who) {
    foreach (string id in keys(defs)) {
        mixed *d = defs[id];
        object p;
        if (member_array(id, done[who] || ({ })) >= 0 || value(who, d[1]) < d[2])
            continue;
        if (!done[who])
            done[who] = ({ });
        done[who] += ({ id });
        p = find_player(who);
        if (p) {
            tell_object(p, style("Achievement: " + d[0], "bold yellow") + (d[3] != "" ? " (title: " + d[3] + ")" : "") + "\n");
            if (d[3] != "")
                "/daemon/vanity_d"->grant(who, d[3]);
        } else if (d[3] != "")
            "/daemon/vanity_d"->grant(who, d[3]);
    }
}

void count(string who, string what, int n) {
    if (!trusted() || !stringp(who) || n < 1)
        return;
    if (!stats[who])
        stats[who] = ([ ]);
    stats[who][what] += n;
    check(who);
}

void mark(string who, string flag) {
    if (!trusted() || !stringp(who))
        return;
    if (!flags[who])
        flags[who] = ([ ]);
    flags[who][flag] = 1;
    check(who);
}

void on_death(object victim, object killer, mixed fighters) {
    object *who = pointerp(fighters) ? fighters : ({ killer });
    if (!trusted() || !objectp(victim))
        return;
    if (victim->is_player()) {
        count(victim->query_name(), "deaths", 1);
        return;
    }
    foreach (object p in who)
        if (objectp(p) && p->is_player())
            count(p->query_name(), "kills", 1);
}

void on_enter(object who, object from) {
    string name, room;
    if (!trusted() || !objectp(who) || !who->is_player() || !environment(who))
        return;
    name = who->query_name();
    room = file_name(environment(who));
    if (strsrch(room, "#") >= 0)
        return;
    if (!seen[name])
        seen[name] = ([ ]);
    if (!seen[name][room] && sizeof(keys(seen[name])) < 300) {
        seen[name][room] = 1;
        count(name, "rooms", 1);
    }
}

// the ranking board is refreshed whenever a player is saved
void note(object who) {
    string name;
    if (!trusted() || !objectp(who) || !who->is_player())
        return;
    name = who->query_name();
    board[name] = ([ "level": who->query_level(), "xp": who->query_xp(), "gold": who->query_gold(), "legacy": "/daemon/legacy_d"->rank_of(name), "at": time(), "class": who->query_profession() || "" ]);
}

string command(object who, string arg) {
    string name = who->query_name();
    string out = "";
    int total = sizeof(keys(defs));
    if (!trusted())
        return 0;
    out += sprintf("Kills %d, deaths %d, rooms found %d, things crafted %d, quests %d, trades %d.\n", value(name, "kills"), value(name, "deaths"),
        value(name, "rooms"), value(name, "crafted"), value(name, "quests"), value(name, "trades"));
    out += "Achievements (" + sizeof(done[name] || ({ })) + " of " + total + "):\n";
    foreach (string id in sort_array(keys(defs), 1))
        out += sprintf("  %s %-18s %s\n", member_array(id, done[name] || ({ })) >= 0 ? "[x]" : "[ ]", defs[id][0],
            member_array(id, done[name] || ({ })) >= 0 ? "" : sprintf("(%d of %d)", value(name, defs[id][1]) > defs[id][2] ? defs[id][2] : value(name, defs[id][1]), defs[id][2]));
    return out;
}

private int rank_score(string who) {
    mapping b = board[who];
    return b["legacy"] * 1000000000000 + b["level"] * 1000000000 + b["xp"];
}

private string clan_name(string who) { return "/daemon/clan_d"->clan_of(who); }

string top(string what) {
    string out;
    string *names = keys(board);
    int n;
    if (what == "clans") {
        mapping size = ([ ]);
        string *ids;
        foreach (string who in names)
            if (clan_name(who))
                size[clan_name(who)] += board[who]["level"] + board[who]["legacy"] * 25;
        sortkey = size;
        ids = sort_array(keys(size), (: sortkey[$2] - sortkey[$1] :));
        out = "Clans by combined level:\n";
        foreach (string id in ids) {
            if (n++ >= 10)
                break;
            out += sprintf("  %2d. %-20s %d\n", n, "/daemon/clan_d"->clan_title(id), size[id]);
        }
        return n ? out : "No clans yet.\n";
    }
    sortkey = ([ ]);
    foreach (string who in names)
        sortkey[who] = what == "kills" ? value(who, "kills") : what == "rich" ? board[who]["gold"] : rank_score(who);
    names = sort_array(names, (: sortkey[$2] - sortkey[$1] :));
    out = "Top players" + (what == "kills" ? " by kills" : what == "rich" ? " by gold" : "") + ":\n";
    foreach (string who in names) {
        if (n++ >= 10)
            break;
        out += sprintf("  %2d. %-12s level %2d%s  kills %d\n", n, capitalize(who), board[who]["level"], board[who]["legacy"] ? " (ascended " + board[who]["legacy"] + ")" : "", value(who, "kills"));
    }
    return n ? out : "Nobody is ranked yet.\n";
}
