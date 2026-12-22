// One square of a map. Every "/world/<x>_<y>" (and "/world/<map>/<x>_<y>", on another map) is made from this file; the square's
// place on the grid comes from its own name (see /std/worldmap).
inherit "std/room";

nosave int sx, sy;                // the square
nosave string ground_code;
nosave object *wild = ({ });
nosave object giver;               // the one who gives out the square's quests
nosave string near_text = "";   // the places named as near, which fog hides
nosave int want, base_want;       // how many wild things belong here (none while a camp stands here)
nosave object *folk = ({ });      // those camped here, if any
nosave int camped;
nosave string *camp_stock = ({ });
nosave string camp_note = "";
nosave mapping camp_props = ([ ]);

private int roll(int salt) { return (sx * 7919 + sy * 104729 + salt * 31) % 100; }

nosave object grid;               // the map this square is on
int *query_square() { return ({ sx, sy }); }
object query_map() { return grid; }
// storm, rain and fog all slow the going
int query_travel_delay() {
    return grid->step_delay(sx, sy) + "/daemon/time_d"->weather_slow();
}

int is_shop() { return sizeof(camp_stock) || ::is_shop(); }
string *query_stock() { return camp_stock + ::query_stock(); }

// Someone makes camp on this square, or (with nobody in folk) breaks it. For the systems' own code: a square asks for
// square_made() when it is made, and may be told again at any time.
//   people: who stand here (they are the square's from now on)    note: what is seen, ahead of the ground's own text
//   stock: what is for sale    props: room properties while the camp stands    news: told to those present, or 0
void set_camp(object *people, string note, string *stock, mapping props, string news) {
    int had = camped;
    if (!trusted())
        return;
    foreach (object ob in folk)
        if (objectp(ob))
            destruct(ob);
    foreach (string prop in keys(camp_props))
        remove_prop(prop);
    folk = people;
    camped = sizeof(people);
    camp_note = note;
    camp_stock = stock;
    camp_props = props;
    foreach (string prop in keys(props))
        set_prop(prop, props[prop]);
    foreach (object ob in folk)
        move_object(ob, this_object());
    if (news)
        tell_room(this_object(), news + "\n");
    want = camped ? 0 : base_want;
    if (camped) {
        // the wild things keep away from a camp
        foreach (object wildling in wild)
            if (objectp(wildling))
                destruct(wildling);
        wild = ({ });
    } else if (had)
        restock();
}

string long() {
    int hidden = "/daemon/time_d"->weather_is("hides");
    string note = "/daemon/time_d"->weather_note();
    string text = ::long();
    string smoke, roads, t;
    string *ways = ({ });
    int at, i;
    // where the road goes on from here
    mapping compass = "/daemon/direction_d"->query_steps();
    foreach (string way in "/daemon/direction_d"->query_names()) {
        if (!compass[way])
            continue;
        t = grid->query_terrain(sx + compass[way][0], sy + compass[way][1]);
        if (grid->ground_is(t, "road"))
            ways += ({ way });
    }
    if (sizeof(ways) && !hidden) {
        roads = grid->ground_is(ground_code, "road") ? "/daemon/message_d"->text("overland_the_road_runs_on", ({ })) : "/daemon/message_d"->text("overland_a_road_leads_off", ({ }));
        roads += implode(ways[0..<2], ", ") + (sizeof(ways) > 1 ? (sizeof(ways) > 2 ? "/daemon/message_d"->text("overland_and", ({ })) : "/daemon/message_d"->text("overland_and2", ({ }))) : "") + ways[<1] + ".";
        at = strsrch(text, "Exits:");
        if (at > 0)
            text = text[0..at - 2] + " " + roads + "\n" + text[at..];
    }
    // smoke on the horizon, unless fog hides it
    if (!hidden && !camped) {
        smoke = "/daemon/system_d"->text("horizon", ({ sx, sy, grid }));
        at = strsrch(text, "Exits:");
        if (smoke != "" && at > 0)
            text = text[0..at - 2] + smoke + "\n" + text[at..];
    }
    // fog hides the places that lie a day's walk away
    if (hidden && near_text != "") {
        at = strsrch(text, near_text);
        if (at >= 0)
            text = text[0..at - 1] + text[at + strlen(near_text)..];
    }
    note = camp_note + note;
    return note == "" ? text : note + text;
}

private string barrier(string dir, int dx, int dy) {
    string t = grid->query_terrain(sx + dx, sy + dy);
    string key = grid->wall_text(t);
    if (key && key != "")
        return "/daemon/message_d"->text(key, ({ dir }));
    return "";
}

void create() {
    mixed *zone, *look;
    string name = file_name(this_object()), text, near, entry, walls = "";
    string *info;
    mapping dirs = "/daemon/direction_d"->query_steps();
    mixed *place, *ship;
    int variant;
    grid = "/daemon/map_d"->map_of(name);
    sscanf(name, grid->squares() + "%d_%d", sx, sy);
    ground_code = grid->query_terrain(sx, sy);
    zone = grid->query_zone(sx, sy);
    place = grid->query_place(sx, sy);
    look = grid->query_ground(ground_code);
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
        if (grid->passable(nx, ny))
            add_exit(dir, grid->path_of(nx, ny));
        else
            walls += (walls == "" ? "" : " ") + barrier(dir, dirs[dir][0], dirs[dir][1]);
    }
    entry = grid->query_entry(sx, sy);
    if (entry)
        add_exit("in", entry);
    else if (place && grid->has_inn(place[1]))
        add_exit("in", grid->squares() + "inn_" + sx + "_" + sy);
    ship = grid->query_ship(sx, sy);
    if (ship)
        add_exit(ship[0], ship[1]);
    near = grid->near_places(sx, sy);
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
    "/daemon/system_d"->collect("square_made", ({ this_object() }));
    set_respawn(240);
    restock();
}

// how many wild things belong to this square: the same squares are dangerous every time
private int spawn_count(mixed *zone) {
    int chance;
    int quiet = "/obj/rules"->tune("quiet_radius", 1);                 // near a named place the country is quiet
    chance = grid->wild_percent(ground_code);       // from ground.txt
    if (quiet > 0)
        for (int dx = -quiet; dx <= quiet; dx += 1)
            for (int dy = -quiet; dy <= quiet; dy += 1)
                if (grid->query_place(sx + dx, sy + dy))
                    chance = 0;
    if (roll(1) >= chance)
        return 0;
    return grid->ground_is(ground_code, "crowded") && roll(2) < 20 ? 2 : 1;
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
    zone = grid->query_zone(sx, sy);
    if (!zone || !stringp(file_name(this_object())))
        return;
    who = grid->query_giver(sx, sy);
    if (who && !giver) {
        giver = clone_object("/std/wayfarer");
        giver->configure(who[0], who[1], who[2], who[3], who[4]);
        move_object(giver, this_object());
        giver->set_home(this_object());
    }
    while (sizeof(wild) < want) {
        list = zone[5];
        kind = grid->query_fauna(list[(sx + sy * 3 + sizeof(wild)) % sizeof(list)]);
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
