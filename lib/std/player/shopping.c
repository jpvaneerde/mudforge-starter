// Shops and quests, as the player uses them. Inherited by the player.

string name;
mapping quests = ([ ]);
string *done = ({ });

// ---------- shops ----------

// what the shop asks (standing with a faction changes it, for one: see adjust() in /daemon/event_d)
private int shop_price(object item) {
    int price = "/daemon/event_d"->adjust("price", item->query_value(), this_object(), item);
    return price < 1 ? 1 : price;
}

private int list_cmd(string arg) {
    string no;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("trade", this_object(), environment())))
        return notify_fail(no);
    foreach (string path in environment()->query_stock()) {
        object item = load_object(path);
        "/daemon/message_d"->send(this_object(), "player_shop_line", ({ shop_price(item), item->short() }));
    }
    return 1;
}

private int buy_cmd(string arg) {
    object where;
    string no;
    int price;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    foreach (string path in environment()->query_stock()) {
        object item = load_object(path);
        if (!arg || !item->id(arg))
            continue;
        no = "/daemon/event_d"->may("trade", this_object(), environment()) || "/daemon/event_d"->may("buy", this_object(), item);
        if (no)
            return notify_fail(no);
        price = shop_price(item);
        if (gold < price) {
            write("/daemon/message_d"->text("player_you_can_t_afford", ({  })) + "\n");
            return 1;
        }
        where = room_for(item);
        if (!where) {
            write(is_bag(item) ? "/daemon/message_d"->text("shopping_you_already_carry_a", ({ })) + "\n" : "/daemon/message_d"->text("shopping_your_hands_are_full", ({ })) + "\n");
            return 1;
        }
        gold -= price;
        item = clone_object(path);
        move_object(item, where);
        "/daemon/event_d"->emit("buy", environment(), this_object(), item, price);
        write("/daemon/message_d"->text("shopping_you_buy", ({ item->short(), (where != this_object() ? "/daemon/message_d"->text("shopping_and_put_it_in", ({ })) : "") })) + "\n");
        hint("buy", "/daemon/message_d"->text("shopping_drink_potions_with_drink", ({ })));
        save_me();
        return 1;
    }
    return notify_fail("/daemon/message_d"->text("player_that_isn_t_for", ({  })) + "\n");
}

private int sell_cmd(string arg) {
    object ob;
    int price;
    string no;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    if (arg)
        ob = find_mine(arg);
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_sell_what", ({  })) + "\n");
    price = ob->query_value() * "/obj/rules"->tune("sell_percent", 50) / 100;
    if ((no = "/daemon/event_d"->may("sell", this_object(), ob)))
        return notify_fail(no);
    price = "/daemon/event_d"->adjust("sale", price, this_object(), ob);
    // the trader pays at most what the dearest thing in the game is worth
    if (price > "/obj/rules"->days(30))
        price = "/obj/rules"->days(30);
    if (made_by_wizard(ob)) {
        write("/daemon/message_d"->text("player_the_trader_won_t", ({  })) + "\n");
        return 1;
    }
    if (price <= 0 || sizeof(all_inventory(ob))) {
        write("/daemon/message_d"->text("player_the_trader_won_t2", ({  })) + "\n");
        return 1;
    }
    if (is_equipped(ob)) {
        write("/daemon/message_d"->text("player_remove_it_or_wield", ({  })) + "\n");
        return 1;
    }
    gold += price;
    write("/daemon/message_d"->text("player_you_sell_for_gold", ({ ob->short(), price })) + "\n");
    "/daemon/event_d"->emit("sell", environment(), this_object(), ob, price);
    destruct(ob);
    save_me();
    return 1;
}

// ---------- quests ----------

private object board() {
    foreach (object ob in all_inventory(environment()))
        if (ob->is_board())
            return ob;
    return 0;
}

private int quests_cmd(string arg) {
    object notices = board();
    string story;
    foreach (string id in keys(quests))
        "/daemon/message_d"->send(this_object(), "player_quest_active", ({ id, quests[id]["have"], quests[id]["need"] }));
    if (notices) {
        mapping offers = notices->offers();
        foreach (string id in keys(offers))
            if (!quests[id] && member(done, id) < 0)
                "/daemon/message_d"->send(this_object(), "player_quest_offered", ({ id, offers[id]["title"], offers[id]["xp"], offers[id]["gold"] }));
    }
    story = "/daemon/system_d"->text("quest_lines", ({ this_object() }));
    if (story != "")
        write("/daemon/message_d"->text("shopping_stories", ({ story })));
    if (sizeof(done))
        write("/daemon/message_d"->text("shopping_finished", ({ implode(done, ", ") })) + "\n");
    else if (!notices && !sizeof(keys(quests)) && story == "")
        write("/daemon/message_d"->text("player_no_quests_look_for", ({  })) + "\n");
    return 1;
}

private int accept_cmd(string id) {
    object notices = board();
    mapping offer;
    if (notices && id)
        offer = notices->offers()[id];
    if (!offer || quests[id] || member(done, id) >= 0)
        return notify_fail("/daemon/message_d"->text("player_there_is_no_such", ({  })) + "\n");
    offer["have"] = 0;
    quests[id] = offer;
    write("/daemon/message_d"->text("shopping_accepted", ({ offer["title"] })) + "\n");
    return 1;
}

private int abandon_cmd(string id) {
    if (!id || !quests[id])
        return notify_fail("/daemon/message_d"->text("player_abandon_which_quest", ({  })) + "\n");
    m_delete(quests, id);
    write("/daemon/message_d"->text("player_abandoned", ({  })) + "\n");
    return 1;
}

