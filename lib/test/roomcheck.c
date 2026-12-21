// Loads every room, item, monster, daemon and base object, so a syntax error anywhere shows, and follows every exit. Run by tools/check_rooms.py.
#define START "/obj/rules"->query_start_room()
// rooms that are meant to have no way in
#define HIDDEN ({ "/room/limbo" })

object who;
string *queue = ({ });
string *rooms = ({ });
int problems;

private void problem(string text) {
    problems += 1;
    tell_object(who, "PROBLEM " + text + "\n");
}

private void scan(string dir) {
    foreach (string file in get_dir(dir)) {
        int size = strlen(file);
        if (file[size - 1..size - 1] == "/")
            scan(dir + "/" + file[0..size - 2]);
        else if (file[size - 2..size - 1] == ".c") {
            queue += ({ dir + "/" + file[0..size - 3] });
            if (strsrch(dir + "/", "/room/") >= 0)
                rooms += ({ dir + "/" + file[0..size - 3] });
        }
    }
}

void create() {
    // cloning also loads the blueprint; only the clone should run the check
    if (strsrch(file_name(this_object()), "#") < 0)
        return;
    who = this_player();
    scan("/room");
    scan("/area");
    scan("/obj");
    scan("/std");
    scan("/daemon");
    call_out("load_next", 0);
}

// one file per step, so a big world stays within the evaluation limit
void load_next() {
    mixed err;
    string path;
    if (!sizeof(queue)) {
        check_exits();
        return;
    }
    path = queue[0];
    queue = queue[1..sizeof(queue) - 1];
    err = catch(load_object(path));
    if (err)
        problem(path + " does not load: " + err);
    call_out("load_next", 0);
}

void check_exits() {
    mapping back = ([ "north": "south", "south": "north", "east": "west", "west": "east", "up": "down", "down": "up", "in": "out", "out": "in", "ship": "dock", "dock": "ship", "ashore": "ship" ]);
    // new characters begin in the tutorial, which leads one way into the village
    mapping seen = ([ START: 1, "/obj/rules"->query_tutorial_room(): 1 ]);
    string *todo = ({ START, "/obj/rules"->query_tutorial_room(), "/daemon/config_d"->get("staff_room") || START }) + "/daemon/map_d"->query_entry_rooms();
    foreach (string path in rooms) {
        object room;
        mapping exits;
        if (catch(room = load_object(path)) || !room)
            continue;
        if (!room->is_room()) {
            problem(path + " does not inherit std/room");
            continue;
        }
        if (room->short() == "a thing")
            problem(path + " has no name (set_short)");
        exits = room->query_exits();
        foreach (string dir in keys(exits)) {
            object there;
            if (!back[dir]) {
                problem(path + ": players can't walk '" + dir + "'");
                continue;
            }
            if (catch(there = load_object(exits[dir])) || !there || !there->is_room())
                problem(path + ": " + dir + " leads to " + exits[dir] + ", which is not a working room");
            else if (there->query_exit(back[dir]) != path && member(room->query_prop("one_way") || ({ }), dir) < 0)
                problem(path + ": " + dir + " has no way back from " + exits[dir]);
        }
    }
    while (sizeof(todo)) {
        object room;
        mapping exits;
        string path = todo[0];
        todo = todo[1..sizeof(todo) - 1];
        if (path[0..5] == "/world")
            continue;
        if (catch(room = load_object(path)) || !room)
            continue;
        exits = room->query_exits();
        foreach (string dir in keys(exits))
            if (!seen[exits[dir]]) {
                seen[exits[dir]] = 1;
                todo += ({ exits[dir] });
            }
    }
    foreach (string path in rooms)
        if (!seen[path] && member(HIDDEN, path) < 0 && path[0..13] != "/area/demo/roo")
            problem(path + " cannot be reached from " + START + " or the tutorial");
    foreach (string text in "/daemon/data_d"->query_problems())
        problem("data file " + text);
    tell_object(who, sprintf("roomcheck done: %d rooms, %d problems\n", sizeof(rooms), problems));
}
