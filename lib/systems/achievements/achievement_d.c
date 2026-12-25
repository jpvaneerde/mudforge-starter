// Things players have done, the titles they earn, and the rankings.
//
//   achievements      what you have done and what is left          top [clans|kills|rich]
// Other daemons report with count(who, what, n) or mark(who, flag).

mapping stats = ([ ]);      // player : ([ "kills", "deaths", "rooms", "crafted", "quests", "trades", ... ])
mapping seen = ([ ]);       // player : ([ room path : 1 ])  rooms entered, up to rooms_kept
nosave int rooms_kept = 300;       // or as many as an achievement asks for
mapping flags = ([ ]);      // player : ([ flag : 1 ])
mapping board = ([ ]);      // player : ([ "level", "xp", "gold", "legacy", "at", "score", "kills" ])

// id : ({ title shown, stat or flag, needed, the free title it grants (or "") })
mapping defs = ([ ]);   // from /systems/achievements/achievements.txt
mapping done = ([ ]);       // player : ({ ids })

nosave mapping touched = ([ ]);   // player : 1, whose records changed since the last save

private void save() {
    string *who = keys(touched);
    if (!sizeof(who))
        return;
    store_sync("achievements.stats", stats, who);
    store_sync("achievements.seen", seen, who);
    store_sync("achievements.flags", flags, who);
    store_sync("achievements.board", board, who);
    store_sync("achievements.done", done, who);
    touched = ([ ]);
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
    foreach (mapping all in ({ stats, seen, flags, board, done }))
        foreach (string who in keys(all))
            touched[who] = 1;
    save();
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/systems/achievements/achievements.txt"))
        defs[f[0]] = ({ f[1], f[2], to_int(f[3]), f[4] });
    foreach (string id in keys(defs))
        if (defs[id][1] == "rooms")
            rooms_kept = max(rooms_kept, defs[id][2]);
    load_all();
    foreach (string who in keys(done))
        done[who] = "/daemon/renamed_d"->listed("achievement", done[who]);
    // what the rankings go by is kept with the rest; records of an older version have not got it yet
    foreach (string who in keys(board))
        if (!member(board[who], "score"))
            rate(who);
    "/daemon/event_d"->listen("death", this_object());
    "/daemon/event_d"->listen("enter", this_object());
}

// at every autosave, and when the game stops
void sync() { if (trusted()) save(); }
mapping board_of(string who) { return trusted() && board[who] ? board[who] + ([ ]) : 0; }
// what is known of someone who is not here: ([ "level", "class", "gold", "at" ... ])
mapping record_of(string who) { return board_of(who); }
void player_saved(object who) { note(who); }
mapping all_board() { return trusted() ? board + ([ ]) : ([ ]); }

private int value(string who, string what) {
    if (flags[who] && flags[who][what])
        return 1;
    return stats[who] ? stats[who][what] : 0;
}

private void rate(string who) {
    mapping b = board[who];
    b["score"] = b["legacy"] * 1000000000000 + b["level"] * 1000000000 + b["xp"];
    b["kills"] = value(who, "kills");
    touched[who] = 1;
}

private void check(string who) {
    touched[who] = 1;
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
            "/daemon/message_d"->send(p, d[3] != "" ? "achievement_earned_title" : "achievement_earned", ({ d[0], d[3] }));
            if (d[3] != "")
                "/daemon/system_d"->ask("vanity_d", "grant", ({ who, d[3] }));
        } else if (d[3] != "")
            "/daemon/system_d"->ask("vanity_d", "grant", ({ who, d[3] }));
    }
}

void count(string who, string what, int n) {
    if (!trusted() || !stringp(who) || n < 1)
        return;
    if (!stats[who])
        stats[who] = ([ ]);
    stats[who][what] += n;
    if (what == "kills" && board[who])
        board[who]["kills"] = stats[who][what];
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
    if (!trusted() || !objectp(victim) || "/daemon/event_d"->is_wizards(victim))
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
    if (!trusted() || !objectp(who) || !who->is_player() || !environment(who) || "/daemon/event_d"->is_wizards(environment(who)))
        return;
    name = who->query_name();
    room = file_name(environment(who));
    if (strsrch(room, "#") >= 0)
        return;
    if (!seen[name])
        seen[name] = ([ ]);
    if (!seen[name][room] && sizeof(keys(seen[name])) < rooms_kept) {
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
    board[name] = ([ "level": who->query_level(), "xp": who->query_xp(), "gold": who->query_gold(), "legacy": "/daemon/system_d"->ask("legacy_d", "rank_of", ({ name })), "at": time(), "class": who->query_profession() || "" ]);
    rate(name);
}

string command(object who, string arg) {
    string name = who->query_name();
    string out = "";
    int total = sizeof(keys(defs));
    if (!trusted())
        return 0;
    out += "/daemon/message_d"->text("achievement_kills_deaths_rooms_found", ({ value(name, "kills"), value(name, "deaths"), value(name, "rooms"), value(name, "crafted"), value(name, "quests"), value(name, "trades") })) + "\n";
    out += "/daemon/message_d"->text("achievement_achievements_of", ({ sizeof(done[name] || ({ })), total })) + "\n";
    foreach (string id in sort_array(keys(defs), 1))
        out += sprintf("  %s %-18s %s\n", member_array(id, done[name] || ({ })) >= 0 ? "[x]" : "[ ]", defs[id][0],
            member_array(id, done[name] || ({ })) >= 0 ? "" : "/daemon/message_d"->text("achievement_of", ({ value(name, defs[id][1]) > defs[id][2] ? defs[id][2] : value(name, defs[id][1]), defs[id][2] })));
    return out;
}

string top(string what) {
    string out;
    int n;
    if (what == "clans") {
        mapping size = ([ ]);
        foreach (string id in "/daemon/system_d"->ask("clan_d", "clan_ids", ({ })) || ({ }))
            foreach (string who in "/daemon/system_d"->ask("clan_d", "members_of", ({ id })))
                if (board[who])
                    size[id] += board[who]["level"] + board[who]["legacy"] * "/obj/rules"->query_max_level();
        string *ids = sort_array(keys(size), (: size[$2] - size[$1] :));
        out = "/daemon/message_d"->text("achievement_clans_by_combined_level", ({ })) + "\n";
        foreach (string id in ids) {
            if (n++ >= 10)
                break;
            out += sprintf("  %2d. %-20s %d\n", n, "/daemon/system_d"->ask("clan_d", "clan_title", ({ id })), size[id]);
        }
        return n ? out : "/daemon/message_d"->text("achievement_no_clans_yet", ({ })) + "\n";
    }
    out = "/daemon/message_d"->text("achievement_top_players", ({ (what == "kills" ? "/daemon/message_d"->text("achievement_by_kills", ({ })) : what == "rich" ? "/daemon/message_d"->text("achievement_by", ({ "/daemon/money_d"->word() })) : "") })) + "\n";
    foreach (string who in top_by(board, what == "kills" ? "kills" : what == "rich" ? "gold" : "score", 10)) {
        n++;
        out += "/daemon/message_d"->text("achievement_level_kills", ({ n, capitalize(who), board[who]["level"], board[who]["legacy"] ? "/daemon/message_d"->text("achievement_ascended", ({ board[who]["legacy"] })) : "", value(who, "kills") })) + "\n";
    }
    return n ? out : "/daemon/message_d"->text("achievement_nobody_is_ranked_yet", ({ })) + "\n";
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    foreach (mapping all in ({ stats, seen, flags, board, done }))
        m_delete(all, name);
    touched[name] = 1;
    save();
}
