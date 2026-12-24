// A smithy mends worn gear and adds enchantments (up to enchant_most of rules.txt). Costs are in play days, so they follow the economy.
//   repair <thing>|all      enchant <thing>      (in a room marked "smith")

private int repair_cost(object ob, object who) {
    int cost = "/obj/rules"->days_pm("/obj/rules"->tune("smith_mend_pm", 10)) * (100 - ob->query_durability()) / 100;
    object here = environment(who);
    // a travelling mender's fire is dearer than a smithy
    if (here && here->query_prop("mender") && !here->query_prop("smith"))
        cost = (cost * "/obj/rules"->tune("mender_percent", 120) + 99) / 100;
    return cost;
}
private int enchant_cost(int plus) {
    int days = 1;
    int i;
    for (i = 0; i < plus && days < 1000000; i++)
        days *= 3;
    return "/obj/rules"->days("/obj/rules"->formula("enchant_days", ([ "plus": plus ]), days));
}
private int gear(object ob) { return ob->query_durability() > 0 || ob->query_durability() == 0; }

private object *wearable(object who) {
    object *list = ({ });
    foreach (object ob in all_inventory(who))
        if (function_exists("query_durability", ob))
            list += ({ ob });
    return list;
}

string command(object who, string verb, string arg) {
    object *list;
    string out = "";
    if (!trusted())
        return 0;
    // a smithy mends and enchants; a travelling mender's fire only mends, and charges a fifth more
    if (!environment(who) || !environment(who)->query_prop("smith") && !environment(who)->query_prop("mender"))
        return "/daemon/message_d"->text("smith_there_is_no_smithy_here", ({  })) + "\n";
    if (verb == "enchant" && !environment(who)->query_prop("smith"))
        return "/daemon/message_d"->text("smith_a_mender_only_mends", ({  })) + "\n";
    list = wearable(who);
    if (!arg || arg == "" || arg == "list") {
        if (!sizeof(list))
            return "/daemon/message_d"->text("smith_the_smith_eyes_your_empty", ({  })) + "\n";
        foreach (object ob in list)
            out += "/daemon/message_d"->text("smith_wear_repair", ({ ob->short(), 100 - ob->query_durability(), "/daemon/money_d"->text(repair_cost(ob, who)), ob->query_plus() < "/obj/rules"->tune("enchant_most", 5) ? "/daemon/message_d"->text("smith_next_enchant", ({ "/daemon/money_d"->text(enchant_cost(ob->query_plus())) })) : "/daemon/message_d"->text("smith_fully_enchanted", ({ })) })) + "\n";
        return out;
    }
    if (verb == "repair") {
        int total;
        foreach (object ob in list) {
            int cost;
            if (!"/daemon/message_d"->is_word(arg, "word_all") && !ob->id(arg))
                continue;
            if (ob->query_durability() >= 100)
                continue;
            cost = repair_cost(ob, who);
            if (!who->pay(cost)) {
                out += "/daemon/message_d"->text("smith_you_cannot_afford_the", ({ "/daemon/money_d"->text(cost), ob->short() })) + "\n";
                continue;
            }
            out += "/daemon/message_d"->text("smith_the_smith_mends_for", ({ ob->short(), "/daemon/money_d"->text(cost) })) + "\n";
            ob->mend();
            total += cost;
        }
        return out == "" ? "/daemon/message_d"->text("smith_nothing_to_mend", ({ })) + "\n" : out;
    }
    foreach (object ob in list) {
        int cost;
        if (!ob->id(arg))
            continue;
        if (ob->query_plus() >= "/obj/rules"->tune("enchant_most", 5))
            return "/daemon/message_d"->text("smith_that_cannot_be_improved_further", ({  })) + "\n";
        cost = enchant_cost(ob->query_plus());
        if (!who->pay(cost))
            return "/daemon/message_d"->text("smith_the_smith_wants_gold_to", ({ cost, ob->short() })) + "\n";
        ob->enchant();
        return "/daemon/message_d"->text("smith_the_smith_works_for_a", ({ ob->short() })) + "\n";
    }
    return "/daemon/message_d"->text("smith_you_have_no_the_smith", ({ arg })) + "\n";
}
