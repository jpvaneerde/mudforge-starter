// Ascension: a player at the top level can start again from level 1 and keep a permanent bonus.
// Each rank adds 4% health and mana and 2% damage, and the cost rises with every rank. Up to 10 ranks.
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

private int cost(int rank) { return "/obj/rules"->days(20 + rank * 10); }

string command(object who, string arg) {
    string name = who->query_name();
    int rank = rank_of(name);
    if (!trusted())
        return 0;
    if (arg != "yes")
        return sprintf("Ascension: start again from level 1 and keep a lasting gift (rank %d now, +%d%% health and mana, +%d%% damage).\n"
            "It needs level %d and %s%s. You keep your things, classes and housing. Type 'ascend yes' to do it.\n",
            rank, rank * 4, rank * 2, "/obj/rules"->query_max_level(), "/daemon/money_d"->text(cost(rank)), rank >= 10 ? "/daemon/message_d"->text("legacy_you_are_at_the", ({ })) : "");
    if (rank >= 10)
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
