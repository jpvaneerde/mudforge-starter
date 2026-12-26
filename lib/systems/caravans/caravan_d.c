// The caravans: roaming bands of traders. Each band holds two squares of the overland map: a wagon of wares (a shop)
// and a mending fire next to it. Once a real day it packs up and moves a day's travel (a walk of about 6 to 14
// squares) to a new square that is no city, village or site, and never on ground with the tag nocamp (ground.txt). Where it stands is saved,
// so a restart does not move it. The squares of the map ask here who is camped on them (see /std/overland).

#define DAY 86400
#define LOW 6
#define HIGH 14

// band id : ([ "name": , "x": , "y": , "x2": , "y2": , "day": , "seed": ])  (x,y is the wares, x2,y2 the mending fire)
mapping bands = ([ ]);
nosave mapping fresh = ([ ]);   // id : ([ "name", "seed" ]), from /systems/caravans/caravans.txt

private void save() { save_object("/data/caravans"); }

string *query_wares() {
    if (!"/daemon/config_d"->feature("caravans"))
        return ({ });
    return "/daemon/config_d"->get_list("caravan_wares");
}

private int today() { return time() / DAY; }

// a square a band could camp on
private int ok_square(int x, int y, string *taken) {
    string t;
    if (!"/daemon/map_d"->on_map(x, y) || !"/daemon/map_d"->passable(x, y) || "/daemon/map_d"->query_place(x, y))
        return 0;
    t = "/daemon/map_d"->query_terrain(x, y);
    if ("/daemon/map_d"->ground_is(t, "nocamp"))
        return 0;
    return member(taken, x + "_" + y) < 0;
}

// the squares taken by the other bands
private string *taken_by(string id) {
    string *out = ({ });
    foreach (string other in keys(bands))
        if (other != id)
            out += ({ bands[other]["x"] + "_" + bands[other]["y"], bands[other]["x2"] + "_" + bands[other]["y2"] });
    return out;
}

// a pair of neighbouring squares that lie between lo and hi steps of walking from (fx, fy), or 0
private int *pick(int fx, int fy, int lo, int hi, string *taken) {
    int *dx = ({ 1, -1, 0, 0 });
    int *dy = ({ 0, 0, 1, -1 });
    mapping dist = ([ ]);
    string *queue = ({ fx + "_" + fy });
    string *cands = ({ });
    int head, i, j, x, y, nx, ny, d, at, tries, start;
    string k, nk;
    dist[fx + "_" + fy] = 0;
    while (head < sizeof(queue)) {
        k = queue[head++];
        sscanf(k, "%d_%d", x, y);
        d = dist[k];
        if (d >= lo && ok_square(x, y, taken))
            cands += ({ k });
        if (d >= hi)
            continue;
        for (i = 0; i < 4; i++) {
            nx = x + dx[i];
            ny = y + dy[i];
            nk = nx + "_" + ny;
            if (member(dist, nk) || !"/daemon/map_d"->on_map(nx, ny) || !"/daemon/map_d"->passable(nx, ny))
                continue;
            dist[nk] = d + 1;
            queue += ({ nk });
        }
    }
    while (sizeof(cands) && tries++ < 60) {
        at = random(sizeof(cands));
        k = cands[at];
        cands = cands[0..at - 1] + cands[at + 1..];
        sscanf(k, "%d_%d", x, y);
        start = random(4);
        for (j = 0; j < 4; j++) {
            i = (start + j) % 4;
            if (ok_square(x + dx[i], y + dy[i], taken + ({ k })))
                return ({ x, y, x + dx[i], y + dy[i] });
        }
    }
    return 0;
}

// the squares a band stands on, so each can be told to look again
private string *squares_of(string id) {
    return ({ "/world/" + bands[id]["x"] + "_" + bands[id]["y"], "/world/" + bands[id]["x2"] + "_" + bands[id]["y2"] });
}

void camp(object room, int announce);

private void refresh(string *paths, int announce) {
    foreach (string path in paths) {
        object room = find_object(path);
        if (room)
            camp(room, announce);
    }
}

// breaks camp and sets up again somewhere new
private int move_band(string id, int announce) {
    int *to;
    int sx, sy;
    string *old = ({ });
    string *taken = taken_by(id);
    if (bands[id]["x"] != 0 || bands[id]["y"] != 0) {
        old = squares_of(id);
        to = pick(bands[id]["x"], bands[id]["y"], LOW, HIGH, taken) || pick(bands[id]["x"], bands[id]["y"], 2, 24, taken);
    } else {
        sscanf(bands[id]["seed"], "%d_%d", sx, sy);
        to = pick(sx, sy, 8, 14, taken) || pick(sx, sy, 2, 24, taken);
    }
    if (!to) {
        if (bands[id]["x"] == 0 && bands[id]["y"] == 0)
            "/daemon/data_d"->wrong("/systems/caravans/caravans.txt", id, id + ": no camp can be made from square '" + bands[id]["seed"] + "'");
        bands[id]["day"] = today();
        save();
        return 0;
    }
    bands[id]["x"] = to[0];
    bands[id]["y"] = to[1];
    bands[id]["x2"] = to[2];
    bands[id]["y2"] = to[3];
    bands[id]["day"] = today();
    save();
    refresh(old, announce);
    refresh(squares_of(id), announce);
    return 1;
}

// one band at a time: planning a move is real work, and a run of LPC may only do so much
void tick() {
    string due = 0;
    foreach (string id in sort_array(keys(bands), 1))
        if (!due && bands[id]["day"] != today())
            due = id;
    if (due) {
        move_band(due, 1);
        call_out("tick", 2);
        return;
    }
    call_out("tick", 300);
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/systems/caravans/caravans.txt"))
        fresh[f[0]] = ([ "name": f[1], "seed": f[2] ]);
    restore_object("/data/caravans");
    if (!mapp(bands))
        bands = ([ ]);
    // a new band is placed on the first tick, one at a time
    foreach (string id in keys(fresh))
        if (!member(bands, id))
            bands[id] = ([ "name": fresh[id]["name"], "seed": fresh[id]["seed"], "x": 0, "y": 0, "x2": 0, "y2": 0, "day": 0 ]);
    if ("/daemon/config_d"->feature("caravans"))
        call_out("tick", 1);
}

// who is camped on a square: ({ band name, "wares" or "mending" }), or 0
mixed *query_at(int x, int y) {
    if (!"/daemon/config_d"->feature("caravans"))
        return 0;
    foreach (string id in keys(bands)) {
        if (bands[id]["x"] == x && bands[id]["y"] == y)
            return ({ bands[id]["name"], "wares" });
        if (bands[id]["x2"] == x && bands[id]["y2"] == y)
            return ({ bands[id]["name"], "mending" });
    }
    return 0;
}

// the other half of a band's camp, as a compass word seen from the square
string other_half(int x, int y) {
    if (!"/daemon/config_d"->feature("caravans"))
        return 0;
    foreach (string id in keys(bands)) {
        if (bands[id]["x"] == x && bands[id]["y"] == y)
            return "/daemon/map_d"->compass(bands[id]["x2"] - x, bands[id]["y2"] - y);
        if (bands[id]["x2"] == x && bands[id]["y2"] == y)
            return "/daemon/map_d"->compass(bands[id]["x"] - x, bands[id]["y"] - y);
    }
    return 0;
}

// smoke on the horizon: a camp within three squares
string smoke_near(int x, int y) {
    if (!"/daemon/config_d"->feature("caravans"))
        return "";
    string out = "";
    foreach (string id in keys(bands)) {
        int dx = bands[id]["x"] - x, dy = bands[id]["y"] - y;
        int dist = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        if (dist == 0 || dist > 3 || query_at(x, y))
            continue;
        out += "/daemon/message_d"->text("caravan_smoke", ({ "/daemon/map_d"->compass(dx < 0 ? -1 : dx > 0 ? 1 : 0, dy < 0 ? -1 : dy > 0 ? 1 : 0) }));
    }
    return out;
}

// for the staff: where each band stands
string report() {
    string out = "";
    foreach (string id in sort_array(keys(bands), 1))
        out += "/daemon/message_d"->text("caravan_report", ({ bands[id]["name"], bands[id]["x"], bands[id]["y"], bands[id]["x2"], bands[id]["y2"], bands[id]["day"] })) + "\n";
    return out;
}

// for the administrator: move every band now
int move_all() {
    if (!trusted())
        return 0;
    // each band moves in a turn of its own, in the next few seconds
    foreach (string id in keys(bands))
        bands[id]["day"] = 0;
    save();
    while (find_call_out("tick") >= 0)
        remove_call_out("tick");
    call_out("tick", 1);
    return 1;
}

// puts the band's camp on a square of the map, or takes it away (see set_camp in /std/overland)
void camp(object room, int announce) {
    int *at;
    mixed *here;
    string half;
    object npc;
    if (!trusted() || !objectp(room))
        return;
    at = room->query_square();
    here = query_at(at[0], at[1]);
    if (!here) {
        room->set_camp(({ }), "", ({ }), ([ ]), announce ? "/daemon/message_d"->text("caravan_leaves", ({ })) : 0);
        return;
    }
    half = other_half(at[0], at[1]);
    npc = clone_object("/systems/caravans/trader");
    npc->configure(here[0], here[1]);
    room->set_camp(({ npc }),
        here[1] == "wares" ? "/daemon/message_d"->text("caravan_camp_wares", ({ here[0], half }))
                           : "/daemon/message_d"->text("caravan_camp_mending", ({ half })),
        here[1] == "wares" ? query_wares() : ({ }),
        ([ "no_combat": 1, "mender": here[1] == "mending" ]),
        announce ? "/daemon/message_d"->text("caravan_arrives", ({ })) : 0);
}

// a square of the map was made: is there a camp on it?
void square_made(object square) {
    int *at = square->query_square();
    // the bands walk the main map
    if (square->query_map() == find_object("/daemon/map_d") && query_at(at[0], at[1]))
        camp(square, 0);
}
string horizon(int x, int y, object grid) { return grid == find_object("/daemon/map_d") ? smoke_near(x, y) : 0; }

// where the bands are camped; the administrator can send them on
string caravans(object who, string arg) {
    if (!who->is_wizard())
        return 0;
    if (arg == "move") {
        if (!"/daemon/admin_d"->is_admin(who))
            return "/daemon/message_d"->text("wizard_only_the_administrator_can", ({ })) + "\n";
        "/daemon/mod_d"->audit(who->query_name(), "caravans", "move");
        move_all();
    }
    return report();
}
