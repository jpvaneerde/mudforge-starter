// Everyday conveniences: map, scan, recall.
//   map     the rooms around you, up to three steps away, as a little drawing
//   scan    who and what stands in the rooms next door
//   recall  back to the village square (not while fighting; recall_minutes in rules.txt)

mapping last_recall = ([ ]);    // player : time

private mapping step() { return "/daemon/direction_d"->query_steps(); }

// the map in words, for screen readers: each way out and what lies a step and two beyond
private string map_words(object who) {
    mapping exits = environment(who)->exits_for(who);
    string out = "/daemon/message_d"->text("qol_you_are_in", ({ environment(who)->short() })) + "\n";
    foreach (string dir in sort_array(keys(exits), 1)) {
        object room = load_object(exits[dir]);
        string beyond = "";
        if (!room)
            continue;
        foreach (string d2 in sort_array(keys(room->exits_for(who)), 1)) {
            object r2 = load_object(room->query_exit(d2));
            if (r2 && r2 != environment(who))
                beyond += "/daemon/message_d"->text("qol_to", ({ (beyond == "" ? "" : ", ") + d2, r2->short() }));
        }
        out += capitalize(dir) + ": " + room->short() + (beyond != "" ? "/daemon/message_d"->text("qol_from_there", ({ beyond })) : "") + ".\n";
    }
    return out;
}

// the square of the world a room is on: its own, or that of the nearest room through the exits that has one
int *locate(object room) {
    string *queue, *seen;
    int head;
    mixed sq;
    mapping exits;
    object here;
    if (!room)
        return 0;
    queue = ({ file_name(room) });
    seen = ({ file_name(room) });
    while (head < sizeof(queue) && head < 80) {
        here = load_object(queue[head++]);
        if (!here)
            continue;
        sq = here->query_square();
        if (!sq)
            sq = "/daemon/map_d"->square_of_entry(file_name(here));
        if (sq)
            return sq;
        exits = here->query_exits();
        foreach (string dir in keys(exits))
            if (stringp(exits[dir]) && member(seen, exits[dir]) < 0) {
                seen += ({ exits[dir] });
                queue += ({ exits[dir] });
            }
    }
    return 0;
}

// how far, in the words a traveller would use (squares are about a half a day's walk across country)
private string far_word(int d) {
    if (d <= 2)
        return "/daemon/message_d"->text("qol_close_by", ({ }));
    if (d <= 8)
        return "/daemon/message_d"->text("qol_a_day_or_so", ({ }));
    if (d <= 20)
        return "/daemon/message_d"->text("qol_several_days_away", ({ }));
    if (d <= 40)
        return "/daemon/message_d"->text("qol_far_away", ({ }));
    return "/daemon/message_d"->text("qol_very_far_away", ({ }));
}

// the eight compass points
private string bearing(int dx, int dy) {
    int ax = abs(dx), ay = abs(dy);
    if (ax * 2 < ay)
        dx = 0;
    if (ay * 2 < ax)
        dy = 0;
    return "/daemon/direction_d"->toward(dx, dy);
}

// the places whose names match: an exact name wins, else every name that starts with or holds the words
private string *match_places(string name) {
    string *names = "/daemon/map_d"->query_place_names();
    string *hits = ({ });
    name = lower_case(name);
    foreach (string n in names)
        if (lower_case(n) == name)
            return ({ n });
    foreach (string starts in names)
        if (strsrch(lower_case(starts), name) == 0)
            hits += ({ starts });
    if (!sizeof(hits))
        foreach (string holds in names)
            if (strsrch(lower_case(holds), name) >= 0)
                hits += ({ holds });
    return sort_array(hits, 1);
}

// "Northwatch lies to the northwest, very far away." as seen from a room; 0 if the words name no place
string directions_from(object room, string name) {
    string *hits;
    int *at;
    mixed there;
    int dx, dy, d;
    if (!stringp(name) || strlen(name) < 3)
        return 0;
    hits = match_places(name);
    if (!sizeof(hits))
        return 0;
    if (sizeof(hits) > 1)
        return "/daemon/message_d"->text("qol_that_could_be_which", ({ implode(hits[0..sizeof(hits) > 5 ? 4 : sizeof(hits) - 2], ", "), (sizeof(hits) > 5 ? "/daemon/message_d"->text("qol_and_others", ({ })) : "/daemon/message_d"->text("qol_or", ({ hits[sizeof(hits) - 1] }))) }));
    there = "/daemon/map_d"->where_is(hits[0]);
    at = locate(room);
    if (!at)
        return "/daemon/message_d"->text("qol_is_somewhere_in_the", ({ hits[0] }));
    dx = there[0] - at[0];
    dy = there[1] - at[1];
    d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (!d)
        return "/daemon/message_d"->text("qol_you_are_in_already", ({ hits[0] }));
    return "/daemon/message_d"->text("qol_lies_to_the", ({ hits[0], bearing(dx, dy), far_word(d) }));
}

string map(object who) {
    int r = 3;
    int w = 2 * r + 1;
    mapping at = ([ ]);      // "x,y" : room path
    mapping dist = ([ ]);
    mapping step_by = step();
    string *queue = ({ file_name(environment(who)) });
    string *canvas = ({ });
    string out = "";
    int i, j, head;
    string *keyq;
    string *lines = ({ });
    string extra = "";
    int *sq;
    string right = "/daemon/direction_d"->with_step(1, 0), below = "/daemon/direction_d"->with_step(0, 1);
    if (!trusted() || !environment(who))
        return 0;
    if (who->query_reader_mode())
        return map_words(who);
    if (environment(who)->query_square()) {
        sq = environment(who)->query_square();
        if ("/daemon/time_d"->weather_is("hides"))
            return "/daemon/message_d"->text("qol_levels_to_fog_hides", ({ environment(who)->query_map()->window(sq[0], sq[1], 4, 2) + environment(who)->query_map()->legend(), environment(who)->query_prop("zone"), environment(who)->query_prop("level_lo"), environment(who)->query_prop("level_hi") })) + "\n";
        return "/daemon/message_d"->text("qol_levels_to", ({ environment(who)->query_map()->window(sq[0], sq[1], 15, 6) + environment(who)->query_map()->legend(), environment(who)->query_prop("zone"), environment(who)->query_prop("level_lo"), environment(who)->query_prop("level_hi") })) + "\n";
    }
    at[r + "," + r] = file_name(environment(who));
    dist[r + "," + r] = 0;
    // breadth first over the compass exits
    keyq = ({ r + "," + r });
    while (head < sizeof(keyq) && sizeof(keys(at)) < 60) {
        string key = keyq[head++];
        int x, y;
        object room;
        sscanf(key, "%d,%d", x, y);
        if (dist[key] >= r)
            continue;
        room = load_object(at[key]);
        if (!room)
            continue;
        foreach (string dir in keys(step_by)) {
            string path = room->exits_for(who)[dir];
            string nk;
            if (!path)
                continue;
            nk = (x + step_by[dir][0]) + "," + (y + step_by[dir][1]);
            if (at[nk])
                continue;
            at[nk] = path;
            dist[nk] = dist[key] + 1;
            keyq += ({ nk });
        }
    }
    for (i = 0; i < 4 * w; i++)
        canvas += ({ "" });
    for (j = 0; j < w; j++) {
        string row = "";
        string link = "";
        for (i = 0; i < w; i++) {
            string key = i + "," + j;
            object room = at[key] ? load_object(at[key]) : 0;
            string cell = !room ? "   " : (i == r && j == r) ? "[@]" : "[ ]";
            row += cell;
            if (i < w - 1)
                row += room && right && room->exits_for(who)[right] && at[(i + 1) + "," + j] ? "-" : " ";
            link += !room || !below || !room->exits_for(who)[below] || !at[i + "," + (j + 1)] ? "    " : " |  ";
        }
        out += row + "\n";
        if (j < w - 1)
            out += link + "\n";
    }
    // trim empty lines and left margin
    foreach (string line in explode(out, "\n"))
        if (sizeof(regexp(({ line }), "[^ ]")))
            lines += ({ line });
    out = "";
    foreach (string line in lines)
        out += line + "\n";
    foreach (string dir in "/daemon/direction_d"->query_names())     // the ways that are not on the flat of the map
        if (!step_by[dir] && environment(who)->exits_for(who)[dir])
            extra += (extra == "" ? "" : ", ") + dir;
    foreach (string dir in sort_array(keys(environment(who)->exits_for(who)), 1))     // and those with a name of their own
        if (!step_by[dir] && !"/daemon/direction_d"->opposite(dir))
            extra += (extra == "" ? "" : ", ") + dir;
    return "/daemon/message_d"->text("qol_is_you", ({ out, (extra != "" ? "/daemon/message_d"->text("qol_also", ({ extra })) + "\n" : ""), environment(who)->short() })) + "\n";
}

string scan(object who) {
    string out = "";
    mapping exits;
    if (!trusted() || !environment(who))
        return 0;
    if (environment(who)->query_prop("outdoors") && "/daemon/time_d"->weather_is("hides"))
        return "/daemon/message_d"->text("qol_fog_hides_whatever_lies_nearby", ({  })) + "\n";
    exits = environment(who)->exits_for(who);
    foreach (string dir in sort_array(keys(exits), 1)) {
        object room = load_object(exits[dir]);
        string here = "";
        if (!room)
            continue;
        foreach (object ob in all_inventory(room))
            if (living(ob) && ob->short() && !ob->has_effect_kind("hidden") && !(ob->query_invisible() && !"/daemon/message_d"->sees_unseen(who)))
                here += (here == "" ? "" : ", ") + ob->short();
        if (here != "")
            out += sprintf("%-6s %s\n", dir + ":", here);
    }
    return out == "" ? "/daemon/message_d"->text("qol_nothing_stirs_nearby", ({ })) + "\n" : out;
}

string recall(object who) {
    string name = who->query_name(), home, no;
    int wait;
    if (!trusted())
        return 0;
    if (who->query_fell() || who->query_hp() <= 0)
        return "/daemon/message_d"->text("qol_you_are_in_no_state", ({  })) + "\n";
    if (who->query_attacker())
        return "/daemon/message_d"->text("qol_you_can_t_concentrate_while", ({  })) + "\n";
    wait = last_recall[name] + 60 * "/obj/rules"->tune("recall_minutes", 5) - time();
    if (wait > 0)
        return "/daemon/message_d"->text("qol_you_must_wait_more_seconds", ({ wait })) + "\n";
    home = "/obj/rules"->query_race_start(who->query_race());
    // a prison, a maze: a room may hold on to whoever is in it
    no = "/daemon/event_d"->may("recall", who, home);
    if (no)
        return no;
    last_recall[name] = time();
    who->recall_to(home);
    return "";
}
