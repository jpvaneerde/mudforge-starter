// Shops, as the player uses them. Inherited by the player.

string name;

// quests taken from a notice board by an older version, kept in the save until the quest system has taken them over
mapping quests = ([ ]);      // id : ([ "kind", "need", "have", "xp", "gold" ])
string *done = ({ });
mixed *take_old_quests() {
    mixed *old = ({ quests, done });
    if (!"/daemon/system_d"->is_system(previous_object()))
        return ({ ([ ]), ({ }) });
    quests = ([ ]);
    done = ({ });
    return old;
}

// ---------- shops ----------

// what the shop asks (standing with a faction changes it, for one: see adjust() in /daemon/event_d)
private int shop_price(object item) {
    int price = "/daemon/event_d"->adjust("price", item->query_value(), this_object(), item);
    return price < 0 ? 0 : price;
}

private int list_cmd(string arg) {
    string no, slip, last;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("trade", this_object(), environment())))
        return notify_fail(no);
    foreach (string path in environment()->query_stock()) {
        object item;
        int price;
        // one that does not load leaves the rest for sale, and is told of at the end
        if ((slip = catch(item = load_object(path))) || !item) {
            last = slip || last;
            continue;
        }
        price = shop_price(item);
        "/daemon/message_d"->send(this_object(), price ? "player_shop_line" : "player_shop_free", ({ price, item->short() }));
    }
    if (last)
        "/daemon/admin_d"->caught("shops.log", file_name(environment()) + " has something in stock that does not work: " + last);
    return 1;
}

private int buy_cmd(string arg) {
    object where;
    string no;
    int price;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    foreach (string path in environment()->query_stock()) {
        object item;
        if (catch(item = load_object(path)) || !item || !arg || !item->id(arg))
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

private int sell_one(object ob) {
    int price;
    string no;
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

private int sell_cmd(string arg) {
    object *many = arg ? all_of(arg, loose()) : 0;
    int n;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    if (!many || !sizeof(many))
        return sell_one(arg && !many ? find_mine(arg) : 0);
    foreach (object ob in many)
        n += objectp(ob) && sell_one(ob);
    return n > 0;
}
