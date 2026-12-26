// A map: a grid of squares, one room each. A square's room is made when someone first walks there, by /std/overland.
// /daemon/map_d is the main one, read from /map/. A folder /map/<name>/ with files of its own is another map; its squares are
// "/world/<name>/<x>_<y>" and the map itself is "/world/<name>/map".
//   terrain.txt   one letter per square                 ground.txt   what each letter is: can you walk it, how fast, how it is drawn
//   zonemap.txt   the zone letter of each square        zones.txt    zone | name | lo | hi | where | country | fauna
//   places.csv    name | x | y | kind | zone            place_kinds.txt   how each kind of place is drawn, and whether it has an inn
//   entries.txt   x | y | room: where a place leads     ships.txt    x | y | room: a ship square
//   givers.txt    quest-givers placed on squares        fauna.txt    the wild things
//   terrain_text.txt  how each kind of ground reads
// Only terrain.txt has to be there; ground.txt, place_kinds.txt, zones.txt, fauna.txt and terrain_text.txt of the main map are used
// when another map has none of its own.

string *terrain = ({ });
string *zonemap = ({ });
mapping zones = ([ ]);       // letter : ({ name, lo, hi, where, country, fauna })
mapping places = ([ ]);      // "x_y" : ({ name, kind })
mapping place_at = ([ ]);    // name : ({ x, y })
mapping givers = ([ ]);      // "x_y" : ({ title, word, description, quest ids, level })
mapping fauna = ([ ]);       // key : ({ title, word, description, aggressive })
mapping ground = ([ ]);      // letter : ({ short, text, text, ... })
mapping kinds_of_ground = ([ ]);    // letter : ({ walk, seconds, drawn, wild percent, tags, message for a wall, word for the legend })
mapping place_kinds = ([ ]);        // kind : ({ letter drawn, has an inn, squares it is seen from, word for the legend })
string *legend_order = ({ });       // what the legend names, in file order: ({ letter, word }) as "letter word"
int width, height;

// hand-written areas that open off a square: "x_y" : room you reach with "in"
mapping entries = ([ ]);     // "x_y" : room path, from /map/entries.txt (x|y|room)


// the kinds of ground and so on of the main map serve another map that has none of its own; its places do not
private mixed *table(string file) {
    if (file_exists(dir() + file))
        return "/daemon/data_d"->table(dir() + file);
    return member(({ "ground.txt", "place_kinds.txt", "zones.txt", "fauna.txt" }), file) >= 0 ? "/daemon/data_d"->table("/map/" + file) : ({ });
}

// (line by line: a large map is longer than a string can be)
private string *lines_of(string file) { return filter(file_lines(file) || ({ }), (: $1 != "" :)); }

// where this map's files are, and what its squares are called: "/map/" and "/world/", or "/map/moon/" and "/world/moon/"
string dir() { return "/map/"; }
string squares() { return "/world/"; }
string path_of(int x, int y) { return squares() + x + "_" + y; }

void create() {
    // a game without an overland map: nothing is on it (feature_map|off, or no terrain.txt)
    if (!"/daemon/config_d"->feature("map") || !file_exists(dir() + "terrain.txt"))
        return;
    foreach (string *f in table("ground.txt")) {
        kinds_of_ground[f[0]] = ({ f[1] == "yes", to_int(f[2]), f[3], to_int(f[4]), explode(f[5], ","), f[6], f[7] });
        if (f[7] != "" && member(legend_order, f[3] + " " + f[7]) < 0)
            legend_order += ({ f[3] + " " + f[7] });
    }
    foreach (string *f in table("place_kinds.txt")) {
        place_kinds[f[0]] = ({ f[1], f[2] == "yes", to_int(f[3]), f[4] });
        legend_order += ({ f[1] + " " + f[4] });
    }
    terrain = lines_of(dir() + "terrain.txt");
    zonemap = lines_of(dir() + "zonemap.txt");
    height = sizeof(terrain);
    width = height ? strlen(terrain[0]) : 0;
    foreach (string *f in table("zones.txt"))
        zones[f[0]] = ({ f[1], to_int(f[2]), to_int(f[3]), f[4], f[5], explode(f[6], ",") });
    foreach (string *f in table("places.csv")) {
        places[f[1] + "_" + f[2]] = ({ f[0], f[3] });
        place_at[f[0]] = ({ to_int(f[1]), to_int(f[2]) });
    }
    foreach (string *f in table("givers.txt"))
        givers[f[0] + "_" + f[1]] = ({ f[2], f[3], f[4], explode(f[5], ","), to_int(f[6]) });
    foreach (string *f in table("fauna.txt"))
        fauna[f[0]] = ({ f[1], f[2], f[3], to_int(f[4]) });
    foreach (string letter in keys(zones))
        foreach (string creature in zones[letter][5])
            if (creature != "" && !fauna[creature])
                "/daemon/data_d"->wrong(dir() + "zones.txt", letter, letter + ": '" + creature + "' is not a creature of fauna.txt; where it would be, there is nothing");
    foreach (string *f in table("entries.txt"))
        entries[f[0] + "_" + f[1]] = f[2];
    foreach (string *f in table("ships.txt"))
        ships[f[0] + "_" + f[1]] = ({ "ship", f[2] });
    foreach (string line in lines_of(file_exists(dir() + "terrain_text.txt") ? dir() + "terrain_text.txt" : "/map/terrain_text.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 3)
            ground[f[0]] = f[1..sizeof(f) - 1];
    }
}

int query_width() { return width; }
int query_height() { return height; }
int on_map(int x, int y) { return x >= 0 && y >= 0 && x < width && y < height; }

string query_terrain(int x, int y) {
    string row;
    if (!on_map(x, y))
        return "~";
    row = terrain[y];
    return row[x..x];
}

string query_zone_letter(int x, int y) {
    string row;
    if (!on_map(x, y) || y >= sizeof(zonemap))
        return " ";
    row = zonemap[y];
    return row[x..x];
}

// ({ name, lo, hi, where, country, fauna }) of the square's zone, or 0 at sea
mixed *query_zone(int x, int y) { return zones[query_zone_letter(x, y)]; }
mapping query_zones() { return zones; }

// can you stand here? the sea, closed regions (S), mountain walls and rivers say no; places are always open
int passable(int x, int y) {
    string t = query_terrain(x, y);
    if (member(places, x + "_" + y))
        return 1;
    return kinds_of_ground[t] ? kinds_of_ground[t][0] : 0;
}

// what a kind of ground is marked as in ground.txt: "road", "nocamp", or a word of your own
int ground_is(string t, string tag) { return kinds_of_ground[t] ? member(kinds_of_ground[t][4], tag) >= 0 : 0; }
int wild_percent(string t) { return kinds_of_ground[t] ? kinds_of_ground[t][3] : 0; }
string wall_text(string t) { return kinds_of_ground[t] ? kinds_of_ground[t][5] : ""; }
int has_inn(string kind) { return place_kinds[kind] ? place_kinds[kind][1] : 0; }

// seconds a step onto this ground takes
int step_delay(int x, int y) {
    string t = query_terrain(x, y);
    return kinds_of_ground[t] ? kinds_of_ground[t][1] : 1;
}

mixed *query_place(int x, int y) { return places[x + "_" + y]; }
string *query_entry_rooms() { return values(entries); }
mixed *query_giver(int x, int y) { return givers[x + "_" + y]; }
// a ship that leaves from a square: "x_y" : ({ direction, room })
mapping ships = ([ ]);        // "x_y" : ({ "ship", room }), from /map/ships.txt (x|y|room)
mixed *query_ship(int x, int y) { return ships[x + "_" + y]; }
string *query_ship_rooms() {
    string *out = ({ });
    foreach (string key in keys(ships))
        out += ({ ships[key][1] });
    return out;
}
string query_entry(int x, int y) { return entries[x + "_" + y]; }
mixed *where_is(string name) { return place_at[name]; }
string *query_place_names() { return keys(place_at); }
mixed *query_fauna(string key) { return fauna[key]; }
mixed *query_ground(string t) { return ground[t]; }

// the square a hand-written room stands on, found from the entry table
mixed *square_of_entry(string path) {
    foreach (string key in keys(entries))
        if (entries[key] == path) {
            int x, y;
            sscanf(key, "%d_%d", x, y);
            return ({ x, y });
        }
    return 0;
}

// a drawing of the squares round (x, y): letters of the ground, @ you, places marked
string window(int cx, int cy, int rx, int ry) {
    string out = "";
    int x, y;
    string t;
    for (y = cy - ry; y <= cy + ry; y++) {
        string row = "";
        for (x = cx - rx; x <= cx + rx; x++) {
            if (!on_map(x, y)) {
                row += " ";
                continue;
            }
            t = query_terrain(x, y);
            if (x == cx && y == cy)
                row += "@";
            else if (member(places, x + "_" + y)) {
                string kind = places[x + "_" + y][1];
                row += place_kinds[kind] ? place_kinds[kind][0] : "*";
            } else
                row += kinds_of_ground[t] ? kinds_of_ground[t][2] : "?";
        }
        out += row + "\n";
    }
    return out;
}

// the compass words for a step from a square
string compass(int dx, int dy) {
    return "/daemon/direction_d"->toward(dx, dy);
}

// named places within two squares, as "Millstead lies a day's walk to the east."
string near_places(int x, int y) {
    string out = "";
    int dx, dy;
    for (dy = -2; dy <= 2; dy++)
        for (dx = -2; dx <= 2; dx++) {
            mixed *p;
            int dist = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
            if (dist == 0)
                continue;
            p = places[(x + dx) + "_" + (y + dy)];
            if (!p || dist > (place_kinds[p[1]] ? place_kinds[p[1]][2] : 1))
                continue;
            out += "/daemon/message_d"->text("map_lies_to_the", ({ p[0], (dist == 1 ? "/daemon/message_d"->text("map_a_day_s_walk", ({ })) : "/daemon/message_d"->text("map_two_days_walk", ({ }))), compass(dx < 0 ? -1 : dx > 0 ? 1 : 0, dy < 0 ? -1 : dy > 0 ? 1 : 0) }));
        }
    return out;
}

string legend() {
    string *parts = ({ });
    foreach (string part in legend_order)
        parts += ({ part });
    return "/daemon/message_d"->text("map_legend", ({ implode(parts, "   ") }));
}
