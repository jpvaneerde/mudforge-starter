// How the world's groups feel about a player. Fighting a group's enemies raises standing with it,
// fighting its friends lowers it. Standing changes what the village shops charge.
//
//   reputation

// the monster kind : ({ faction, change, ... }) for each group it matters to
mapping kinds = ([ ]);     // from /systems/factions/factions.txt
mapping names = ([ ]);     // from /systems/factions/factions.txt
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
            for (int i = 2; i + 1 < sizeof(f); i += 2)
                list += ({ f[i], to_int(f[i + 1]) });
            kinds[f[1]] = list;
        }
    }
}

void create() {
    read_config();
    load_all();
    "/daemon/event_d"->listen("death", this_object());
    call_out("flush", 300);
}

void flush() { call_out("flush", 300); save(); }
void sync() { if (trusted()) save(); }

int points(string who, string faction);

// does this player's standing keep a monster of this kind from attacking? Only those of a group that holds
// them dear (Friendly or better) are spared by that group's own.
int friendly(string who, string kind) {
    mixed list = kinds[kind];
    if (!pointerp(list))
        return 0;
    for (int i = 0; i + 1 < sizeof(list); i += 2)
        if (list[i + 1] < 0 && points(who, list[i]) >= 150)
            return 1;
    return 0;
}

string query_name(string id) { return names[id] || id; }

int points(string who, string faction) { return standing[who] ? standing[who][faction] : 0; }

string level_name(int p) {
    if (p >= 1500) return "Revered";
    if (p >= 600) return "Honoured";
    if (p >= 150) return "Friendly";
    if (p > -150) return "Neutral";
    if (p > -600) return "Unfriendly";
    return "Hated";
}

// the faction whose standing sets the shop prices (shop_faction in /etc/rules.txt; "none" for no such link)
string shop_faction() { return "/obj/rules"->tune_text("shop_faction", "village"); }

// shopkeepers refuse to serve someone this far down with that faction (shop_refuse_points)
int shop_refuses(string who) {
    if (!"/daemon/config_d"->feature("factions") || shop_faction() == "none")
        return 0;
    return points(who, shop_faction()) <= "/obj/rules"->tune("shop_refuse_points", -600);
}

// what the shops charge: friends pay up to 15% less, those the faction dislikes up to 25% more
int shop_percent(string who) {
    int p;
    if (!"/daemon/config_d"->feature("factions") || shop_faction() == "none")
        return 100;
    p = points(who, shop_faction());
    if (p >= 1500) return 85;
    if (p >= 600) return 92;
    if (p >= 150) return 97;
    if (p > -150) return 100;
    if (p > -600) return 110;
    return 125;
}

void on_death(object victim, object killer, mixed fighters) {
    object *who = pointerp(fighters) ? fighters : ({ killer });
    mixed *effect;
    if (!trusted() || !objectp(victim) || victim->is_player())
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
            if (standing[name][effect[i]] > 2000)
                standing[name][effect[i]] = 2000;
            if (standing[name][effect[i]] < -2000)
                standing[name][effect[i]] = -2000;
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
