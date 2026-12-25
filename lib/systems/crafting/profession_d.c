// What players get better at by doing it: the rows of professions.txt. Each use adds points, and enough points are a level.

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

private void read_kinds();

void create() {
    read_kinds();
    load_all();
    foreach (string who in keys(points))
        "/daemon/renamed_d"->keyed("profession", points[who]);
}
// at every autosave, and when the game stops
void sync() { if (trusted()) save(); }

mapping kinds = ([ ]);      // id : ({ name, points for each level after the first, ({ level, percent, ... }) for a second find, what practises it })
string *order = ({ });

private void read_kinds() {
    foreach (string *f in "/daemon/data_d"->table("/systems/crafting/professions.txt")) {
        mixed *finds = ({ });
        foreach (string pair in explode(sizeof(f) > 3 ? f[3] : "", ",")) {
            int lvl, percent;
            if (sscanf(pair, "%d=%d", lvl, percent) == 2)
                finds += ({ lvl, percent });
        }
        kinds[f[0]] = ({ f[1], map(explode(f[2], ",") - ({ "" }), (: to_int($1) :)), finds, explode(sizeof(f) > 4 ? f[4] : "", ",") });
        order += ({ f[0] });
    }
}

string *query_kinds() { return order + ({ }); }
string query_name(string kind) { return kinds[kind] ? "/daemon/message_d"->text(kinds[kind][0], ({ })) : kind; }
// the first profession that this practises ("craft", "gather"), for a recipe that names none
string practised_by(string how) {
    foreach (string kind in order)
        if (member(kinds[kind][3], how) >= 0)
            return kind;
    return 0;
}

int level_of(string who, string kind) {
    int n = points[who] ? points[who][kind] : 0, level = 1;
    if (kinds[kind])
        foreach (int needed in kinds[kind][1])
            if (n >= needed)
                level += 1;
    return level;
}

void add(string who, string kind, int n) {
    int before;
    object p;
    if (!trusted() || !stringp(who) || n < 1 || !kinds[kind])
        return;
    if (!points[who])
        points[who] = ([ ]);
    before = level_of(who, kind);
    points[who][kind] += n;
    if (level_of(who, kind) > before && (p = find_player(who)))
        "/daemon/message_d"->send(p, "profession_level", ({ "/daemon/message_d"->later(kinds[kind][0], ({ })), level_of(who, kind) }));
}

string command(object who) {
    string n = who->query_name(), *out = ({ });
    foreach (string kind in order)
        out += ({ "/daemon/message_d"->text("profession_line", ({ query_name(kind), level_of(n, kind), points[n] ? points[n][kind] : 0 })) });
    return capitalize(implode(out, ", ")) + ".\n" + "/daemon/message_d"->text("profession_hint", ({ })) + "\n";
}

private int practises(string kind, string material) { return member(kinds[kind][3], "gather") >= 0 || member(kinds[kind][3], "gather:" + material) >= 0; }

// every find is practice, and a practised hand finds more
void on_gather(object who, string material) {
    if ("/daemon/event_d"->is_wizards(environment(who)))
        return;
    foreach (string kind in order)
        if (practises(kind, material))
            add(who->query_name(), kind, 1);
}
int adjust_finds(int n, object who, string material) {
    foreach (string kind in order) {
        int chance = 0, level = level_of(who->query_name(), kind);
        mixed *finds = kinds[kind][2];
        for (int i = 0; i + 1 < sizeof(finds); i += 2)
            if (level >= finds[i])
                chance = finds[i + 1];
        if (chance && practises(kind, material) && random(100) < chance)
            n += 1;
    }
    return n;
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(points, name);
    save();
}
