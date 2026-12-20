// The overland map: a grid of squares, one room each, read from /map/. A square's room is made when someone
// first walks there, by /std/overland.
//   terrain.txt   one letter per square (~ sea, . plain, f forest, ^ hills, M mountains, r river, # ford or bridge,
//                 = road, d desert, B and X poisoned ground, S closed ground)
//   zonemap.txt   the zone letter of each square         zones.txt  zone | name | lo | hi | where | country | fauna
//   places.csv    name | x | y | kind | zone             entries.txt  x | y | room: the room a place leads into
//   ships.txt     x | y | room: a ship square          givers.txt   quest-givers placed on squares
//   fauna.txt     the wild things                       terrain_text.txt  how each kind of ground reads

#define PLACES_FILE "/map/places.csv"

string *terrain = ({ });
string *zonemap = ({ });
mapping zones = ([ ]);       // letter : ({ name, lo, hi, where, country, fauna })
mapping places = ([ ]);      // "x_y" : ({ name, kind })
mapping place_at = ([ ]);    // name : ({ x, y })
mapping givers = ([ ]);      // "x_y" : ({ title, word, description, quest ids, level })
mapping fauna = ([ ]);       // key : ({ title, word, description, aggressive })
mapping ground = ([ ]);      // letter : ({ short, text, text, ... })
int width, height;

// hand-written areas that open off a square: "x_y" : room you reach with "in"
mapping entries = ([ ]);     // "x_y" : room path, from /map/entries.txt (x|y|room)


private string *lines_of(string file) {
    string text = read_file(file);
    string *out = ({ });
    if (!text)
        return out;
    foreach (string line in explode(text, "\n"))
        if (line != "")
            out += ({ line });
    return out;
}

void create() {
    terrain = lines_of("/map/terrain.txt");
    zonemap = lines_of("/map/zonemap.txt");
    height = sizeof(terrain);
    width = height ? strlen(terrain[0]) : 0;
    foreach (string line in lines_of("/map/zones.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 7)
            zones[f[0]] = ({ f[1], to_int(f[2]), to_int(f[3]), f[4], f[5], explode(f[6], ",") });
    }
    foreach (string line in lines_of("/map/places.csv")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 5) {
            places[f[1] + "_" + f[2]] = ({ f[0], f[3] });
            place_at[f[0]] = ({ to_int(f[1]), to_int(f[2]) });
        }
    }
    foreach (string line in lines_of("/map/givers.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 7)
            givers[f[0] + "_" + f[1]] = ({ f[2], f[3], f[4], explode(f[5], ","), to_int(f[6]) });
    }
    foreach (string line in lines_of("/map/fauna.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 5)
            fauna[f[0]] = ({ f[1], f[2], f[3], to_int(f[4]) });
    }
    foreach (string line in lines_of("/map/entries.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 3 && f[0][0] != '#')
            entries[f[0] + "_" + f[1]] = f[2];
    }
    foreach (string line in lines_of("/map/ships.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) >= 3 && f[0][0] != '#')
            ships[f[0] + "_" + f[1]] = ({ "ship", f[2] });
    }
    foreach (string line in lines_of("/map/terrain_text.txt")) {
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
    if (!on_map(x, y))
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
    return t != "~" && t != "S" && t != "M" && t != "r";
}

// seconds a step onto this ground takes
int step_delay(int x, int y) {
    string t = query_terrain(x, y);
    // step_road, step_plain, step_forest and step_other in /etc/rules.txt
    if (t == "=" || t == "#")
        return "/obj/rules"->tune("step_road", 1);
    if (t == ".")
        return "/obj/rules"->tune("step_plain", 2);
    if (t == "f")
        return "/obj/rules"->tune("step_forest", 3);
    return "/obj/rules"->tune("step_other", 3);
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
                row += kind == "city" ? "C" : kind == "start" ? "S" : kind == "village" ? "o" : "*";
            } else
                row += t == "~" ? "~" : t == "S" ? " " : t == "M" ? "M" : t == "r" ? "r" : t == "=" ? "=" : t == "#" ? "=" :
                       t == "." ? "." : t == "f" ? "f" : t == "^" ? "^" : t == "B" ? "b" : t == "X" ? "x" : t == "d" ? ":" : t == "t" ? ":" : "?";
        }
        out += row + "\n";
    }
    return out;
}

// the compass words for a step from a square
string compass(int dx, int dy) {
    string s = (dy < 0 ? "north" : dy > 0 ? "south" : "") + (dx > 0 ? "east" : dx < 0 ? "west" : "");
    return s;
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
            if (!p || p[1] == "site" && dist > 1)
                continue;
            out += " " + p[0] + " lies " + (dist == 1 ? "a day's walk" : "two days' walk") + " to the " + compass(dx < 0 ? -1 : dx > 0 ? 1 : 0, dy < 0 ? -1 : dy > 0 ? 1 : 0) + ".";
        }
    return out;
}
