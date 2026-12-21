// The resource pools of /etc/pools.txt. Health and mana live in the creature (hp, mana); this answers for their rules and for
// every other pool.
string *order = ({ });
mapping pools = ([ ]);     // id : ({ name, short, start, max, recovery, on hit, on struck, classes })
string *others = ({ });    // the pools beyond health and mana

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/pools.txt")) {
        string *row = f + ({ "", "", "", "", "", "", "", "", "" });
        order += ({ row[0] });
        pools[row[0]] = ({ row[1], row[2], row[3], row[4], row[5], row[6], row[7], row[8] == "" ? ({ }) : explode(row[8], ",") });
    }
    others = order - ({ "health", "mana" });
}

string *query_ids() { return order + ({ }); }
string *query_others() { return others + ({ }); }
int is_pool(string id) { return member(order, id) >= 0; }
string query_name(string id) { return pools[id] ? pools[id][0] : id; }
string query_short(string id) { return pools[id] ? pools[id][1] : id; }
int starts_full(string id) { return !pools[id] || pools[id][2] != "empty"; }
// has this creature the pool at all?
int applies(object who, string id) {
    return pools[id] && (!sizeof(pools[id][7]) || sizeof(filter_array(who->query_classes(), (: member(pools[$2][7], $1) >= 0 :), id)));
}

private int calc(object who, string text, mapping vars, int built_in) {
    if (!text || text == "")
        return built_in;
    vars["level"] = who->query_level();
    foreach (string a in "/daemon/body_d"->query_attributes())
        if (strsrch(text, a) >= 0)
            vars[a] = who->query_attr(a);
    return "/daemon/formula_d"->calc(text, vars);
}

// health and mana: the class's figure, unless the pool says otherwise
int base_max(object who, string id, int from_class) {
    return pools[id] ? calc(who, pools[id][3], ([ "base": from_class ]), from_class) : 0;
}
int max_of(object who, string id) {
    int n = applies(who, id) ? calc(who, pools[id][3], ([ "base": 0 ]), 0) : 0;
    return n < 0 ? 0 : n;
}
int recovery(object who, string id, int max, int fighting) {
    return pools[id] ? calc(who, pools[id][4], ([ "max": max, "fighting": fighting ]), 0) : 0;
}
// what a blow of this size brings: struck = 0 for the one who hit, 1 for the one hit
int gain(object who, string id, int damage, int struck) {
    int max = who->query_max_pool(id);
    return pools[id] ? calc(who, pools[id][struck ? 6 : 5], ([ "max": max, "damage": damage ]), 0) : 0;
}
