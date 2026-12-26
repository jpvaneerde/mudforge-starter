// The ways to go, from /etc/directions.txt: names, short words, opposites and the steps on the overland map.
string *names = ({ });
mapping back = ([ ]);       // name : opposite
mapping longer = ([ ]);     // short word : name
mapping steps = ([ ]);      // name : ({ dx, dy })

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/directions.txt")) {
        names += ({ f[0] });
        back[f[0]] = f[1];
        if (sizeof(f) > 2 && f[2] != "")
            longer[f[2]] = f[0];
        if (sizeof(f) > 4 && f[3] != "" && f[4] != "")
            steps[f[0]] = ({ to_int(f[3]), to_int(f[4]) });
    }
    foreach (string name in names)
        if (member(names, back[name]) < 0)
            "/daemon/data_d"->wrong("/etc/directions.txt", name, name + ": its opposite '" + back[name] + "' is not a direction; a way dug to the " + name + " has no way back");
}

string *query_names() { return names + ({ }); }
// every word that makes a character walk: the names and the short words
string *query_verbs() { return names + keys(longer); }
string opposite(string dir) { return back[dir]; }
// "n" is "north"; a full name stays as it is
string full(string word) { return longer[word] || word; }
mapping query_steps() { return steps + ([ ]); }
mapping query_opposites() { return back + ([ ]); }

// the way that goes exactly this step on the map, or 0
string with_step(int dx, int dy) {
    foreach (string way in names)
        if (steps[way] && steps[way][0] == dx && steps[way][1] == dy)
            return way;
    return 0;
}

// which way something lies, in this game's own words: "north", or "northeast" (put together with direction_between of messages.txt
// when the game has no way of its own that goes there)
string toward(int dx, int dy) {
    string up, along;
    dx = dx < 0 ? -1 : dx > 0;
    dy = dy < 0 ? -1 : dy > 0;
    up = with_step(dx, dy);
    if (up)
        return up;
    up = dy ? with_step(0, dy) : 0;
    along = dx ? with_step(dx, 0) : 0;
    return up && along ? "/daemon/message_d"->text("direction_between", ({ up, along })) : up || along || "";
}
