// Ascension: a player at the top level can start again from level 1 and keep a permanent bonus.
// What each rank adds, what it costs and how many there are: rules.txt in this folder.
//   ascend

mapping ranks = ([ ]);   // player : rank

private void save() {
    store_sync("legacy.ranks", ranks);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    ranks = store_load("legacy.ranks");
    found += sizeof(ranks);
    if (found)
        return;
    old = load_data("legacy");
    if (!mapp(old))
        return;
    ranks = mapp(old["ranks"]) ? old["ranks"] : ([ ]);
    save();
}

void create() {
    load_all();
}

int rank_of(string who) { return ranks[who]; }

private int rule(string key, int usual) { return "/obj/rules"->tune(key, usual); }
// what a rank is worth: see adjust() in /daemon/event_d
private int more(int n, object who, int percent) { return who->is_player() ? n * (100 + percent * ranks[who->query_name()]) / 100 : n; }
int adjust_strike(int n, object who) { return more(n, who, rule("ascend_strike", 2)); }
int adjust_max_health(int n, object who) { return more(n, who, rule("ascend_health", 4)); }
int adjust_max_mana(int n, object who) { return more(n, who, rule("ascend_mana", 4)); }
string finger_lines(string name) { return ranks[name] ? "/daemon/message_d"->text("social_ascended_times", ({ ranks[name] })) + "\n" : 0; }
string stat_lines(string name) { return ranks[name] ? "/daemon/message_d"->text("admin_ascension_rank", ({ ranks[name] })) + "\n" : 0; }

private int cost(int rank) { return "/obj/rules"->days("/obj/rules"->formula("ascend_days", ([ "rank": rank ]), 20 + rank * 10)); }

string command(object who, string arg) {
    string name = who->query_name();
    int rank = rank_of(name);
    if (!trusted())
        return 0;
    if (arg != "yes")
        return "/daemon/message_d"->text("legacy_start_again", ({ rank, rank * rule("ascend_health", 4), rank * rule("ascend_strike", 2), "/obj/rules"->query_max_level(), "/daemon/money_d"->text(cost(rank)), rank >= rule("ascend_most", 10) ? "/daemon/message_d"->text("legacy_you_are_at_the", ({ })) : "" })) + "\n";
    if (rank >= rule("ascend_most", 10))
        return "/daemon/message_d"->text("legacy_you_can_rise_no_further", ({  })) + "\n";
    if (who->query_level() < "/obj/rules"->query_max_level())
        return "/daemon/message_d"->text("legacy_you_must_reach_level", ({ "/obj/rules"->query_max_level() })) + "\n";
    if (!who->pay(cost(rank)))
        return "/daemon/message_d"->text("legacy_you_need_gold", ({ cost(rank) })) + "\n";
    ranks[name] = rank + 1;
    save();
    who->restart_level();
    "/daemon/system_d"->ask("achievement_d", "mark", ({ name, "ascended" }));
    foreach (object p in users())
        "/daemon/message_d"->send(p, "legacy_ascends", ({ capitalize(name), rank + 1 }));
    return "/daemon/message_d"->text("legacy_made_new", ({ rank + 1 })) + "\n";
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(ranks, name);
    save();
}
