inherit "std/room";

// the administrator is the one whose name matches the game's setting
private int admin_here() { return this_player() && this_player()->query_name() == query_admin(); }

void create() {
    set_short("The Hall of Wizards");
    set_long("A long hall of dark wood and grey stone, lit by lamps that burn without oil. Maps of the Westlands " +
             "hang between the pillars, each one pinned with small red flags where something needs mending. " +
             "A reading table runs down the middle, scattered with unfinished rooms and half-written quests. " +
             "At the far end a narrow stair climbs into shadow, and a plain door stands open on the road.");
    add_detail("maps", "Pinned and re-pinned over the years. Every flag is a promise someone made to fix a place.");
    add_detail("flags", "Red for a room that needs work, green for one that is done, black for one nobody dares touch.");
    add_detail("table", "Drafts, notes and cold tea. Somebody has carved 'measure twice, update once' into the edge.");
    add_detail("lamps", "They give a steady, shadowless light and no heat at all.");
    add_detail("stair", "A narrow stair of worn oak climbs to a closed door. Only the Administrator has a key to the office above.");
    add_exit("out", "/obj/rules"->query_start_room());
    add_exit("up", "/area/wizhall/room/office");
    set_prop("one_way", ({ "out" }));
}

// the stair is there for the administrator only; everyone else sees a wall
string query_exit(string dir) {
    if (dir == "up" && this_player() && !admin_here())
        return 0;
    return ::query_exit(dir);
}

string long() {
    string out = ::long();
    if (this_player() && !admin_here())
        out = implode(explode(out, ", up"), "");
    return out;
}

void init() {
    if (this_player() && !admin_here())
        tell_object(this_player(), "A door at the top of the stair is shut. You would need the Administrator's key.\n");
}
