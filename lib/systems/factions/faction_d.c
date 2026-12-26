// How the world's groups feel about a player. Fighting a group's enemies raises standing with it,
// fighting its friends lowers it. Standing changes what the shops charge.
//
//   reputation

// the monster kind : ({ faction, change, ... }) for each group it matters to
mapping kinds = ([ ]);     // from /systems/factions/factions.txt
mapping names = ([ ]);     // from /systems/factions/factions.txt
mixed *ranks = ({ });       // from /systems/factions/ranks.txt, high to low
mapping standing = ([ ]);   // player : ([ faction : points ])

private void save() {
    store_sync("factions.standing", standing);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    standing = store_load("factions.standing");
    found += sizeof(standing);
    if (found)
        return;
    old = load_data("factions");
    if (!mapp(old))
        return;
    standing = mapp(old["standing"]) ? old["standing"] : ([ ]);
    save();
}

// /systems/factions/factions.txt: "group|id|name" and "kind|monster kind|group|change|group|change..."
private void read_config() {
    foreach (string *f in "/daemon/data_d"->table("/systems/factions/factions.txt")) {
        if (f[0] == "group")
            names[f[1]] = f[2];
        else if (f[0] == "kind") {
            mixed list = ({ });
            for (int i = 2; i + 1 < sizeof(f); i += 2) {
                list += ({ f[i], to_int(f[i + 1]) });
                if (f[i + 1] != "" + to_int(f[i + 1]))
                    "/daemon/data_d"->wrong("/systems/factions/factions.txt", "kind|" + f[1], f[1] + ": the change '" + f[i + 1] + "' is not a whole number");
            }
            kinds[f[1]] = list;
        }
    }
    foreach (string *f in "/daemon/data_d"->table("/systems/factions/ranks.txt"))
        ranks += ({ ({ to_int(f[1]), f[0], to_int(f[2]), sizeof(f) > 3 && f[3] == "yes" }) });
    ranks = sort_array(ranks, (: $1[0] < $2[0] :));
}

void create() {
    read_config();
    load_all();
    foreach (string who in keys(standing))
        "/daemon/renamed_d"->keyed("faction", standing[who]);
    "/daemon/event_d"->listen("death", this_object());
}

// at every autosave, and when the game stops
void sync() { if (trusted()) save(); }

int points(string who, string faction);
private mixed *rank(int p);

// does this player's standing keep a monster of this kind from attacking? Only those of a group that holds
// them dear (the last column of ranks.txt) are spared by that group's own.
int friendly(string who, string kind) {
    mixed list = kinds[kind];
    if (!pointerp(list))
        return 0;
    for (int i = 0; i + 1 < sizeof(list); i += 2)
        if (list[i + 1] < 0 && rank(points(who, list[i]))[3])
            return 1;
    return 0;
}

string query_name(string id) { return names[id] || id; }

int points(string who, string faction) { return standing[who] ? standing[who][faction] : 0; }

// the row of ranks.txt for this many points: ({ from, name, shop percent, spares })
private mixed *rank(int p) {
    foreach (mixed *r in ranks)
        if (p >= r[0])
            return r;
    return sizeof(ranks) ? ranks[<1] : ({ 0, "faction_neutral", 100, 0 });
}
string level_name(int p) { return "/daemon/message_d"->text(rank(p)[1], ({ })); }

// the faction whose standing sets the shop prices (shop_faction in /etc/rules.txt; "none" for no such link)
string shop_faction() { return "/obj/rules"->tune_text("shop_faction", "none"); }

// shopkeepers refuse to serve someone this far down with that faction (shop_refuse_points)
int shop_refuses(string who) {
    if (!"/daemon/config_d"->feature("factions") || shop_faction() == "none")
        return 0;
    return points(who, shop_faction()) <= "/obj/rules"->tune("shop_refuse_points", -600);
}

// what the shops charge someone, in percent: the third column of ranks.txt
int shop_percent(string who) {
    if (!"/daemon/config_d"->feature("factions") || shop_faction() == "none")
        return 100;
    return rank(points(who, shop_faction()))[2];
}

void on_death(object victim, object killer, mixed fighters) {
    object *who = pointerp(fighters) ? fighters : ({ killer });
    mixed *effect;
    int most = "/obj/rules"->tune("faction_most", 2000);
    if (!trusted() || !objectp(victim) || "/daemon/event_d"->is_wizards(victim) || victim->is_player())
        return;
    effect = kinds[victim->query_kind()];
    if (!effect)
        return;
    foreach (object p in who) {
        int i;
        string name;
        if (!objectp(p) || !p->is_player())
            continue;
        name = p->query_name();
        if (!standing[name])
            standing[name] = ([ ]);
        for (i = 0; i < sizeof(effect); i += 2) {
            int before = points(name, effect[i]);
            standing[name][effect[i]] = before + effect[i + 1];
            if (standing[name][effect[i]] > most)
                standing[name][effect[i]] = most;
            if (standing[name][effect[i]] < -most)
                standing[name][effect[i]] = -most;
            if (level_name(before) != level_name(standing[name][effect[i]]))
                "/daemon/message_d"->send(p, "faction_see_you", ({ names[effect[i]], level_name(standing[name][effect[i]]) }));
        }
    }
}

string command(object who) {
    string name = who->query_name();
    string out = "/daemon/message_d"->text("faction_reputation", ({ })) + "\n";
    foreach (string f in sort_array(keys(names), 1))
        out += sprintf("  %-20s %-11s (%d)\n", names[f], level_name(points(name, f)), points(name, f));
    return out + "/daemon/message_d"->text("faction_shop_line", ({ shop_percent(name) })) + "\n";
}

// ----- where the rest of the game asks (see /daemon/system_d and may() and adjust() in /daemon/event_d) -----
string may_trade(object who, object room) {
    return shop_refuses(who->query_name()) ? "/daemon/message_d"->text("player_the_shopkeeper_turns_their", ({ })) : 0;
}
int adjust_price(int price, object who, object item) { return price * shop_percent(who->query_name()) / 100; }

// a gate that wants a standing (add_gate in /std/room), and a monster that spares its friends
int gate_shut(object who, string faction, int need) { return points(who->query_name(), faction) < need; }
int spares(object who, string kind) { return friendly(who->query_name(), kind); }

string stat_lines(string name) {
    string f = shop_faction();
    return f == "none" ? 0 : "/daemon/message_d"->text("admin_standing_with", ({ query_name(f), points(name, f), level_name(points(name, f)) })) + "\n";
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(standing, name);
    save();
}
