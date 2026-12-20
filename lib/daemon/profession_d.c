// Gathering and crafting skill. Each use adds a point; levels come at 0, 10, 30, 70 and 150 points.
//   gathering 3+: a chance of a second find     gathering 5: always a good chance of two
//   crafting: higher recipes need a higher level   (see 'skills' for yours: 'professions')

mapping points = ([ ]);     // player : ([ "gathering": n, "crafting": n ])

private void save() {
    store_sync("professions.points", points);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    points = store_load("professions.points");
    found += sizeof(points);
    if (found)
        return;
    old = load_data("professions");
    if (!mapp(old))
        return;
    points = mapp(old["points"]) ? old["points"] : ([ ]);
    save();
}

void create() {
    load_all();
    call_out("flush", 300);
}
void flush() { call_out("flush", 300); save(); }
void sync() { if (trusted()) save(); }

int level_of(string who, string kind) {
    int n = points[who] ? points[who][kind] : 0;
    return n >= 150 ? 5 : n >= 70 ? 4 : n >= 30 ? 3 : n >= 10 ? 2 : 1;
}

void add(string who, string kind, int n) {
    int before;
    object p;
    if (!trusted() || !stringp(who) || n < 1 || n > 5 || (kind != "gathering" && kind != "crafting"))
        return;
    if (!points[who])
        points[who] = ([ ]);
    before = level_of(who, kind);
    points[who][kind] += n;
    if (level_of(who, kind) > before && (p = find_player(who)))
        tell_object(p, style("Your " + kind + " reaches level " + level_of(who, kind) + ".", "bold yellow") + "\n");
}

// extra things found: the caller adds this many more
int bonus_finds(string who) {
    int lvl = level_of(who, "gathering");
    return lvl >= 5 ? random(100) < 50 : lvl >= 3 ? random(100) < 25 : 0;
}

string command(object who) {
    string n = who->query_name();
    return sprintf("Gathering level %d (%d uses), crafting level %d (%d uses).\n"
        "Gathering level 3 and up sometimes finds a second item; crafting level 2, 3 unlock the bag and the greater potions.\n",
        level_of(n, "gathering"), points[n] ? points[n]["gathering"] : 0, level_of(n, "crafting"), points[n] ? points[n]["crafting"] : 0);
}
