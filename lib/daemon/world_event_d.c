// World events: now and then something happens that everyone online hears about. What can happen is in /etc/world_events.txt.
// The administrator can start one by name, with 'worldevent <name>', and end them with 'worldevent stop'.

nosave mapping events = ([ ]);      // name : ({ chance, minutes, kind, value, places, begins, ends })
nosave string *names = ({ });
nosave mapping running = ([ ]);     // name : ({ when it ends, the boss or 0 })
nosave int next_at;

private int gap(string key, int minutes) { return 60 * "/daemon/config_d"->get_int(key, minutes); }
private int soon() {
    int least = gap("world_event_minutes", 120);
    return time() + least + (least > 0 ? random(least) : 0);
}

void create() {
    int first = gap("world_event_first_minutes", 60);
    foreach (string *f in "/daemon/data_d"->table("/etc/world_events.txt")) {
        events[f[0]] = ({ to_int(f[1]), to_int(f[2]), f[3], f[4], f[5], f[6], f[7] });
        names += ({ f[0] });
    }
    next_at = time() + first + random(2 * first + 1);
    call_out("tick", 60);
}

// a boss of an event pays more than any other monster may
int is_boss(object ob) {
    foreach (string name in keys(running))
        if (objectp(running[name][1]) && running[name][1] == ob)
            return 1;
    return 0;
}

// what the events going on do to a number of the game (the names of adjust() in /daemon/event_d), in percent
int percent(string what) {
    int n = 100;
    foreach (string name in keys(running))
        if (events[name][2] == what)
            n = n * to_int(events[name][3]) / 100;
    return n;
}
string *query_running() { return keys(running); }

private void announce(string key, mixed *args) {
    if (key == "")
        return;
    foreach (object p in users())
        tell_object(p, "/daemon/message_d"->tint("/daemon/message_d"->text(key, args), "reward") + "\n");
}

int begin(string name) {
    mixed *e = events[name];
    object boss = 0;
    string where = "";
    if (!trusted() || !e || running[name])
        return 0;
    if (e[2] == "boss") {
        // the monster and the rooms may be left to game.txt (raid_boss, raid_rooms)
        string path = e[3] != "" ? e[3] : "/obj/rules"->query_raid_boss();
        string *spots = e[4] != "" ? explode(e[4], ",") : "/obj/rules"->query_raid_rooms();
        object room;
        if (!path || path == "" || !sizeof(spots))
            return 0;
        room = load_object(spots[random(sizeof(spots))]);
        if (!room)
            return 0;
        boss = clone_object(path);
        move_object(boss, room);
        where = room->short();
    } else if (e[2] == "call")
        e[3]->event_begins(name);
    running[name] = ({ time() + 60 * e[1], boss });
    announce(e[5], ({ where, e[1] }));
    call_out("over", 60 * e[1], name, running[name][0]);
    "/daemon/event_d"->emit("world_event", 0, name, 1);
    return 1;
}

// its time is up (or it was stopped). A boss that has been beaten leaves without a word.
varargs void over(string name, int until) {
    mixed *e = events[name];
    int quiet;
    if (!trusted() || !running[name] || until && running[name][0] != until)
        return;
    quiet = e[2] == "boss" && !objectp(running[name][1]);
    if (objectp(running[name][1]))
        destruct(running[name][1]);
    map_delete(running, name);
    if (e[2] == "call")
        e[3]->event_ends(name);
    if (!quiet)
        announce(e[6], ({ }));
    "/daemon/event_d"->emit("world_event", 0, name, 0);
}

void tick() {
    int total, at;
    call_out("tick", 60);
    if (!trusted() || time() < next_at)
        return;
    next_at = soon();
    if (sizeof(users()) == 0)
        return;
    foreach (string one in names)
        total += events[one][0];
    if (total < 1)
        return;
    at = random(total);
    foreach (string name in names) {
        if (at < events[name][0]) {
            begin(name);
            return;
        }
        at -= events[name][0];
    }
}

// for the administrator: a name of the table, or stop
string command(string arg) {
    if (!trusted())
        return "";
    if (arg == "stop") {
        foreach (string name in keys(running))
            over(name);
        return "/daemon/message_d"->text("world_event_stopped", ({ })) + "\n";
    }
    if (arg && events[arg])
        return "/daemon/message_d"->text(begin(arg) ? "world_event_started" : "world_event_not_now", ({ capitalize(arg) })) + "\n";
    return "/daemon/message_d"->text("world_event_usage", ({ implode(names, "|") })) + "\n";
}
