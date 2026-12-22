// One square of the overland map. Every "/world/<x>_<y>" is made from this file; the square's place on the
// grid comes from its own name (see /daemon/map_d).
inherit "std/room";

nosave int sx, sy;                // the square
nosave string ground_code;
nosave object *wild = ({ });
nosave object giver;               // the one who gives out the square's quests
nosave string near_text = "";   // the places named as near, which fog hides
nosave int want, base_want;       // how many wild things belong here (none while a camp stands here)
nosave object *folk = ({ });      // the tinkers camped here, if any
nosave string tinker_role = 0;    // "wares" or "mending"
nosave string tinker_note = "";

private int roll(int salt) { return (sx * 7919 + sy * 104729 + salt * 31) % 100; }

int *query_square() { return ({ sx, sy }); }
// storm, rain and fog all slow the going
int query_travel_delay() {
    string w = "/daemon/time_d"->query_weather();
    return "/daemon/map_d"->step_delay(sx, sy) + "/obj/rules"->tune("weather_delay_" + w, 0);
}

// a wandering band's camp here: a shop at the wagon, mending at the fire
int is_shop() { return tinker_role == "wares" || ::is_shop(); }
string *query_stock() { return (tinker_role == "wares" ? ("/daemon/system_d"->ask("tinker_d", "query_wares", ({ })) || ({ })) : ({ })) + ::query_stock(); }

// called when a band has come or gone (and once when the square is made)
void tinker_update(int announce) {
    mixed *t = "/daemon/system_d"->ask("tinker_d", "query_at", ({ sx, sy }));
    string had = tinker_role;
    object npc;
    string half;
    foreach (object ob in folk)
        if (objectp(ob))
            destruct(ob);
    folk = ({ });
    tinker_role = t ? t[1] : 0;
    set_prop("no_combat", t ? 1 : 0);
    set_prop("mender", t && t[1] == "mending" ? 1 : 0);
    tinker_note = "";
    if (t) {
        half = "/daemon/system_d"->ask("tinker_d", "other_half", ({ sx, sy }));
        tinker_note = t[1] == "wares"
            ? "/daemon/message_d"->text("overland_the_tinkers_have_drawn", ({ t[0], half }))
            : "/daemon/message_d"->text("overland_a_tinker_s_mending", ({ half }));
        npc = clone_object("/std/tinker");
        npc->configure(t[0], t[1]);
        move_object(npc, this_object());
        folk += ({ npc });
        // the wild things keep away from a camp
        foreach (object wildling in wild)
            if (objectp(wildling))
                destruct(wildling);
        wild = ({ });
        want = 0;
        if (announce && !had)
            tell_room(this_object(), "/daemon/message_d"->text("overland_painted_wagons_roll_in", ({ })) + "\n");
    } else {
        want = base_want;
        if (had) {
            if (announce)
                tell_room(this_object(), "/daemon/message_d"->text("overland_the_tinkers_pack_up", ({ })) + "\n");
            restock();
        }
    }
}

string long() {
    string w = "/daemon/time_d"->query_weather();
    string note = w == "storm" ? "/daemon/message_d"->text("overland_a_storm_lashes_the", ({ })) :
                  w == "rain" ? "/daemon/message_d"->text("overland_rain_soaks_the_ground", ({ })) :
                  w == "fog" ? "/daemon/message_d"->text("overland_fog_hides_everything_past", ({ })) : "";
    string text = ::long();
    string smoke, roads, t;
    string *ways = ({ });
    int at, i;
    // where the road goes on from here
    mapping compass = "/daemon/direction_d"->query_steps();
    foreach (string way in "/daemon/direction_d"->query_names()) {
        if (!compass[way])
            continue;
        t = "/daemon/map_d"->query_terrain(sx + compass[way][0], sy + compass[way][1]);
        if (t == "=" || t == "#")
            ways += ({ way });
    }
    if (sizeof(ways) && w != "fog") {
        roads = ground_code == "=" || ground_code == "#" ? "/daemon/message_d"->text("overland_the_road_runs_on", ({ })) : "/daemon/message_d"->text("overland_a_road_leads_off", ({ }));
        roads += implode(ways[0..<2], ", ") + (sizeof(ways) > 1 ? (sizeof(ways) > 2 ? "/daemon/message_d"->text("overland_and", ({ })) : "/daemon/message_d"->text("overland_and2", ({ }))) : "") + ways[<1] + ".";
        at = strsrch(text, "Exits:");
        if (at > 0)
            text = text[0..at - 2] + " " + roads + "\n" + text[at..];
    }
    // smoke on the horizon, unless fog hides it
    if (w != "fog" && !tinker_role) {
        smoke = "/daemon/system_d"->ask("tinker_d", "smoke_near", ({ sx, sy }));
        at = strsrch(text, "Exits:");
        if (smoke != "" && at > 0)
            text = text[0..at - 2] + smoke + "\n" + text[at..];
    }
    // fog hides the places that lie a day's walk away
    if (w == "fog" && near_text != "") {
        at = strsrch(text, near_text);
        if (at >= 0)
            text = text[0..at - 1] + text[at + strlen(near_text)..];
    }
    note = tinker_note + note;
    return note == "" ? text : note + text;
}

private string barrier(string dir, int dx, int dy) {
    string t = "/daemon/map_d"->query_terrain(sx + dx, sy + dy);
    if (t == "~")
        return "/daemon/message_d"->text("overland_the_sea_lies_to", ({ dir }));
    if (t == "M")
        return "/daemon/message_d"->text("overland_mountains_too_steep_to", ({ dir }));
    if (t == "r")
        return "/daemon/message_d"->text("overland_a_river_runs_to", ({ dir }));
    return "";
}

void create() {
    mixed *zone, *look;
    string name = file_name(this_object()), text, near, entry, walls = "";
    string *info;
    mapping dirs = "/daemon/direction_d"->query_steps();
    mixed *place, *ship;
    int variant;
    sscanf(name, "/world/%d_%d", sx, sy);
    ground_code = "/daemon/map_d"->query_terrain(sx, sy);
    zone = "/daemon/map_d"->query_zone(sx, sy);
    place = "/daemon/map_d"->query_place(sx, sy);
    look = "/daemon/map_d"->query_ground(ground_code);
    if (!look)
        look = ({ "Wilderness", "/daemon/message_d"->text("overland_rough_country", ({ })) });
    variant = 1 + (sx * 3 + sy * 5) % (sizeof(look) - 1);
    set_prop("outdoors", 1);
    set_prop("overland", 1);
    if (zone) {
        set_prop("zone", zone[0]);
        set_prop("level_lo", zone[1]);
        set_prop("level_hi", zone[2]);
    }
    foreach (string dir in keys(dirs)) {
        int nx = sx + dirs[dir][0], ny = sy + dirs[dir][1];
        if ("/daemon/map_d"->passable(nx, ny))
            add_exit(dir, "/world/" + nx + "_" + ny);
        else
            walls += (walls == "" ? "" : " ") + barrier(dir, dirs[dir][0], dirs[dir][1]);
    }
    entry = "/daemon/map_d"->query_entry(sx, sy);
    if (entry)
        add_exit("in", entry);
    else if (place && (place[1] == "village" || place[1] == "city"))
        add_exit("in", "/world/inn_" + sx + "_" + sy);
    ship = "/daemon/map_d"->query_ship(sx, sy);
    if (ship)
        add_exit(ship[0], ship[1]);
    near = "/daemon/map_d"->near_places(sx, sy);
    text = look[variant];
    if (zone)
        text += " " + zone[4];
    if (place)
        set_short(place[0]);
    else if (zone)
        set_short(look[0] + ", " + zone[3]);
    else
        set_short(look[0]);
    if (place)
        text = "/daemon/message_d"->text("overland_stands_here", ({ place[0], text }));
    if (walls != "")
        text += " " + walls;
    if (near != "") {
        text += near;
        near_text = near;
    }
    set_long(text);
    base_want = zone && !place ? spawn_count(zone) : 0;
    want = base_want;
    tinker_update(0);
    set_respawn(240);
    restock();
}

// how many wild things belong to this square: the same squares are dangerous every time
private int spawn_count(mixed *zone) {
    int chance;
    string clear = "/obj/rules"->tune_text("clear_ground", "=#");       // roads and fords are kept clear
    string danger = "/obj/rules"->tune_text("danger_ground", "BX");    // poisoned ground is crowded
    int quiet = "/obj/rules"->tune("quiet_radius", 1);                 // near a named place the country is quiet
    if (strsrch(clear, ground_code) >= 0)
        chance = "/obj/rules"->tune("spawn_clear", 0);
    else if (strsrch(danger, ground_code) >= 0)
        chance = "/obj/rules"->tune("spawn_danger", 70);
    else
        chance = "/obj/rules"->tune("spawn_default", 38);
    if (quiet > 0)
        for (int dx = -quiet; dx <= quiet; dx += 1)
            for (int dy = -quiet; dy <= quiet; dy += 1)
                if ("/daemon/map_d"->query_place(sx + dx, sy + dy))
                    chance = 0;
    if (roll(1) >= chance)
        return 0;
    return ground_code == "B" && roll(2) < 20 ? 2 : 1;
}

// the wild things of the square: one kind, level from the zone's band
void restock() {
    mixed *zone, *kind, *who;
    string *list;
    object monster;
    int lvl;
    wild -= ({ 0 });
    if (!sx && !sy)
        return;
    zone = "/daemon/map_d"->query_zone(sx, sy);
    if (!zone || !stringp(file_name(this_object())))
        return;
    who = "/daemon/map_d"->query_giver(sx, sy);
    if (who && !giver) {
        giver = clone_object("/std/wayfarer");
        giver->configure(who[0], who[1], who[2], who[3], who[4]);
        move_object(giver, this_object());
        giver->set_home(this_object());
    }
    while (sizeof(wild) < want) {
        list = zone[5];
        kind = "/daemon/map_d"->query_fauna(list[(sx + sy * 3 + sizeof(wild)) % sizeof(list)]);
        if (!kind)
            return;
        lvl = zone[1] + (zone[2] > zone[1] ? roll(3 + sizeof(wild)) % (zone[2] - zone[1] + 1) : 0);
        monster = clone_object("/std/foe");
        monster->setup(kind[0], kind[1], lvl);
        monster->set_long(kind[2]);
        monster->set_ids(({ kind[1], kind[0][2..strlen(kind[0]) - 1] }));
        monster->set_aggressive(kind[3]);
        move_object(monster, this_object());
        monster->set_home(this_object());
        wild += ({ monster });
    }
}
