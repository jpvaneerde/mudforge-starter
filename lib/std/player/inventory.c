// What a player carries: hands and bags, picking up, giving, wearing and gathering. Inherited by the player.

string name;
int gold;
string fell_at;
nosave int gathered_at;

private int is_bag(object ob) { return ob->query_capacity() > 0; }

private object my_bag() {
    foreach (object ob in all_inventory(this_object()))
        if (is_bag(ob))
            return ob;
    return 0;
}

private int loose_things(object not_counted) {
    int n;
    foreach (object ob in all_inventory(this_object()))
        if (ob != not_counted && !is_bag(ob) && !is_equipped(ob))
            n++;
    return n;
}

private int hands_in_use() {
    return (weapon && environment(weapon) == this_object() ? weapon->query_hands() : 0) + (query_second() ? 1 : 0);
}

private int hands_free() { return "/daemon/body_d"->query_hands() - hands_in_use() - loose_things(0); }

// looks in your hands first, then in your bag
private object find_mine(string arg) {
    object ob = present(arg, this_object());
    object bag;
    if (!ob && (bag = my_bag()))
        ob = present(arg, bag);
    return ob;
}

// where something new can go: your hands, or failing that your bag; 0 if neither has room
private object room_for(object sample) {
    object bag;
    if (is_bag(sample))
        return my_bag() ? 0 : this_object();
    if (hands_free() > 0)
        return this_object();
    bag = my_bag();
    if (bag && sizeof(all_inventory(bag)) < bag->query_capacity())
        return bag;
    return 0;
}

// the game hands a finished thing over: hands, then bag, then the floor
void receive(object item) {
    object where;
    if (!trusted() || !objectp(item))
        return;
    where = room_for(item);
    if (where) {
        move_object(item, where);
        return;
    }
    move_object(item, environment());
    write("/daemon/message_d"->text("player_you_have_no_room", ({  })) + "\n");
}

// gold from the game's own code. 1 if it arrived; callers keep the gold when it did not.
int receive_gold(int amount) {
    if (!trusted() || amount < 1 || amount > 1000000000 || gold > 4000000000000 - amount)
        return 0;
    gold += amount;
    return 1;
}

// something the player carries, packed for storing elsewhere. The item is gone from the player.
// made by a wizard's code (or holding something that was): never sold, traded or auctioned
private int made_by_wizard(object ob) {
    if (query_maker(ob) != "root" || strsrch(file_name(ob), "/wizards/") == 0)
        return 1;
    foreach (object inside in all_inventory(ob))
        if (made_by_wizard(inside))
            return 1;
    return 0;
}

// whether pack_item would take it: lets a trade check everything before anything changes hands
int can_pack(object ob) {
    if (!trusted() || !objectp(ob) || !present(ob, this_object()) && !(my_bag() && present(ob, my_bag())))
        return 0;
    return !has_unique(ob) && !is_bag(ob) && !made_by_wizard(ob);
}

mapping pack_item(object ob) {
    mapping entry;
    if (!can_pack(ob))
        return 0;
    unequip(ob);
    entry = record(ob, 0);
    entry["name"] = ob->short();
    scrap(ob);
    return entry;
}

// an item from pack_item, back into hands or bag; 0 if there is no room
int unpack_item(mapping entry) {
    object where;
    if (!trusted() || !mapp(entry) || !stringp(entry["path"]))
        return 0;
    where = room_for(load_object(entry["path"]));
    if (!where)
        return 0;
    return rebuild(entry, where);
}

// a thing in your hands or bag, for the housing daemon
object find_item(string arg) {
    return trusted() ? find_mine(arg) : 0;
}

// how many more things your hands and bag can take
int free_places() {
    object bag = my_bag();
    int n = hands_free() > 0 ? hands_free() : 0;
    if (bag)
        n += bag->query_capacity() - sizeof(all_inventory(bag));
    return n;
}

// takes gold for a service; the game's own code only
int pay(int amount) {
    if (!trusted() || amount < 0 || amount > gold)
        return 0;
    gold -= amount;
    return 1;
}

// gather: a room with prop "gather" ([ "herb": ({ path, name }) ]) gives something now and then
private int gather(string arg) {
    mapping here = environment()->query_prop("gather");
    string what, *names, no;
    object where, item;
    int found;
    if (!here || !sizeof(keys(here)))
        return notify_fail("/daemon/message_d"->text("player_there_is_nothing_to", ({  })) + "\n");
    if (fell_at || hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (attacker)
        return notify_fail("/daemon/message_d"->text("player_not_in_the_middle", ({  })) + "\n");
    if (gathered_at + "/obj/rules"->tune("gather_seconds", 20) > time())
        return notify_fail("/daemon/message_d"->text("player_you_have_only_just", ({  })) + "\n");
    names = keys(here);
    what = arg && member_array(arg, names) >= 0 ? arg : names[0];
    if ((no = "/daemon/event_d"->may("gather", this_object(), what)))
        return notify_fail(no);
    where = room_for(load_object(here[what][0]));
    if (!where)
        return notify_fail("/daemon/message_d"->text("player_you_have_no_room2", ({  })) + "\n");
    gathered_at = time();
    if (random(100) >= "/obj/rules"->tune("gather_find_percent", 65)) {
        write("/daemon/message_d"->text("player_you_search_for_a", ({  })) + "\n");
        return 1;
    }
    // usually one, more for a practised hand
    for (int n = "/daemon/event_d"->adjust("finds", 1, this_object(), what); n > 0 && where; n -= 1) {
        item = clone_object(here[what][0]);
        move_object(item, where);
        if (!found)
            write("/daemon/message_d"->text("player_you_gather", ({ item->short(), (where != this_object() ? "/daemon/message_d"->text("inventory_and_put_it_in", ({ })) : "") })) + "\n");
        else
            write("/daemon/message_d"->text("player_a_keen_eye_finds", ({ item->short() })) + "\n");
        found += 1;
        where = room_for(load_object(here[what][0]));
    }
    "/daemon/message_d"->say("inventory_searches_the_ground_for", ({ capitalize(name) }));
    "/daemon/event_d"->emit("gather", environment(), this_object(), what);
    return 1;
}

// asked by a weapon that is about to be wielded
int can_wield(object ob) {
    int others = loose_things(ob);
    string no = "/daemon/event_d"->may("wield", this_object(), ob);
    if (no) {
        notify_fail(no);
        return 0;
    }
    if (weapon && weapon != ob && environment(weapon) == this_object())
        others++;
    if (query_second() && second != ob)
        others++;
    if (others > "/daemon/body_d"->query_hands() - ob->query_hands()) {
        notify_fail(ob->query_hands() == 2 ? "/daemon/message_d"->text("inventory_you_need_both_hands", ({ })) + "\n"
                                           : "/daemon/message_d"->text("inventory_you_need_a_free", ({ })) + "\n");
        return 0;
    }
    return 1;
}

int take_from(object ob, string what) {
    int n;
    string no;
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_there_is_no_here", ({ what })) + "\n");
    if (ob->is_fixed() || living(ob) && ob->query_hp() > 0 && !ob->query_damage())
        return notify_fail("/daemon/message_d"->text("player_you_can_t_take", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("get", this_object(), ob)))
        return notify_fail(no);
    // gold goes straight into the purse
    if (ob->query_money() && file_name(ob)[0..10] == "/std/money#" && query_maker(ob) == "root") {
        n = ob->query_money();
        if (!receive_gold(n))
            return notify_fail("/daemon/message_d"->text("player_your_purse_can_t", ({  })) + "\n");
        destruct(ob);
        write("/daemon/message_d"->text("player_you_pick_up_gold", ({ n })) + "\n");
        "/daemon/message_d"->say("inventory_picks_up_some", ({ capitalize(name), "/daemon/money_d"->word() }));
        return 1;
    }
    if (is_bag(ob) && my_bag())
        return notify_fail("/daemon/message_d"->text("player_you_already_carry_a", ({  })) + "\n");
    if (!is_bag(ob) && hands_free() < 1)
        return notify_fail("/daemon/message_d"->text("inventory_your_hands_are_full", ({ (my_bag() ? "/daemon/message_d"->text("inventory_put_it_straight_in", ({ what })) + "\n" : "\n") })));
    move_object(ob, this_object());
    ob->stop_rot();
    hint("hands", "/daemon/message_d"->text("inventory_your_hands_hold_only", ({ })));
    write("/daemon/message_d"->text("player_you_take", ({ ob->short() })) + "\n");
    "/daemon/message_d"->say("inventory_takes", ({ capitalize(name), ob->short() }));
    "/daemon/event_d"->emit("get", environment(), this_object(), ob);
    return 1;
}

// "get coin" or "get coin from chest"
private int get(string arg) {
    string what, where;
    object box;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_get_what", ({  })) + "\n");
    if (sscanf(arg, "%s from %s", what, where) == 2) {
        box = present(where, this_object());
        if (!box)
            box = present(where, environment());
        if (!box || !box->is_container() || living(box) && !box->query_damage())
            return notify_fail("/daemon/message_d"->text("player_you_can_t_get", ({  })) + "\n");
        return take_from(present(what, box), what);
    }
    return take_from(present(arg, environment()), arg);
}

// put something on the floor, where it will not last for ever
private void set_down(object ob, int minutes) {
    if (ob->query_unique())
        minutes = "/obj/rules"->query_litter_minutes();
    unequip(ob);
    move_object(ob, environment());
    ob->lie(60 * minutes);
}

private int drop(string arg) {
    object ob;
    string no;
    if (arg)
        ob = find_mine(arg);
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_drop_what", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("drop", this_object(), ob)))
        return notify_fail(no);
    set_down(ob, "/obj/rules"->query_litter_minutes());
    write("/daemon/message_d"->text("player_you_drop", ({ ob->short() })) + "\n");
    "/daemon/event_d"->emit("drop", environment(), this_object(), ob);
    return 1;
}

private int put(string arg) {
    string what, where;
    object ob, box;
    int from_floor;
    if (!arg || sscanf(arg, "%s in %s", what, where) != 2)
        return notify_fail("/daemon/message_d"->text("player_put_what_in_what", ({  })) + "\n");
    ob = find_mine(what);
    box = present(where, this_object());
    if (!box)
        box = present(where, environment());
    // with full hands, something lying here can still go straight into the bag you carry
    if (!ob && box && environment(box) == this_object() && is_bag(box)) {
        ob = present(what, environment());
        if (ob && (ob->is_fixed() || living(ob) || is_bag(ob)))
            ob = 0;
        from_floor = ob != 0;
    }
    if (!ob || !box || ob == box || !box->is_container() || living(box) && !box->query_damage())
        return notify_fail("/daemon/message_d"->text("player_you_can_t_do", ({  })) + "\n");
    if (ob->query_unique())
        return notify_fail("/daemon/message_d"->text("player_that_refuses_to_be", ({  })) + "\n");
    if (box->query_capacity() && sizeof(all_inventory(box)) >= box->query_capacity())
        return notify_fail("/daemon/message_d"->text("player_is_full", ({ capitalize(box->short()) })) + "\n");
    if (box->query_capacity() && ob->is_container())
        return notify_fail("/daemon/message_d"->text("player_that_won_t_fit", ({ box->short() })) + "\n");
    unequip(ob);
    move_object(ob, box);
    ob->stop_rot();
    // a box that isn't yours is no safer than the floor
    if (environment(box) != this_object())
        ob->lie(60 * "/obj/rules"->query_litter_minutes());
    write("/daemon/message_d"->text("player_you_put_in", ({ ob->short(), box->short() })) + "\n");
    return 1;
}

private int inventory(string arg) {
    "/daemon/message_d"->send(this_object(), "player_inventory_head", ({ pool_words(), "/daemon/money_d"->bare(gold) }));
    foreach (object ob in all_inventory(this_object())) {
        write("  " + ob->short() + (ob == weapon ? "/daemon/message_d"->text("inventory_wielded", ({ })) : ob == second ? "/daemon/message_d"->text("inventory_wielded", ({ })) + "/daemon/message_d"->text("inventory_second", ({ })) : is_equipped(ob) ? "/daemon/message_d"->text("inventory_worn", ({ })) : "") +
              (is_bag(ob) ? "/daemon/message_d"->text("inventory_of_places_used", ({ sizeof(all_inventory(ob)), ob->query_capacity() })) : "") + "\n");
        if (is_bag(ob))
            foreach (object inside in all_inventory(ob))
                write("      " + inside->short() + "\n");
    }
    "/daemon/message_d"->send(this_object(), "player_hands_free", ({ hands_free() > 0 ? hands_free() : 0, "/daemon/body_d"->query_hands() }));
    return 1;
}

private int wear_cmd(string arg) {
    object ob;
    string no;
    if (arg)
        ob = present(arg, this_object());
    // armour lying here can be put on without picking it up, so full hands don't matter
    if (!ob && arg) {
        ob = present(arg, environment());
        if (ob && (ob->is_fixed() || living(ob) || !ob->query_slot()))
            ob = 0;
        if (ob) {
            move_object(ob, this_object());
            ob->stop_rot();
        }
    }
    if (!ob || !ob->query_slot() || !"/daemon/body_d"->is_slot(ob->query_slot()))
        return notify_fail("/daemon/message_d"->text("player_wear_what", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("wear", this_object(), ob)))
        return notify_fail(no);
    worn[ob->query_slot()] = ob;
    write("/daemon/message_d"->text("player_you_wear", ({ ob->short() })) + "\n");
    "/daemon/event_d"->emit("wear", environment(), this_object(), ob);
    return 1;
}

private int remove_cmd(string arg) {
    object ob;
    if (arg)
        ob = present(arg, this_object());
    if (!ob || !is_equipped(ob))
        return notify_fail("/daemon/message_d"->text("player_remove_what", ({  })) + "\n");
    unequip(ob);
    write("/daemon/message_d"->text("player_you_remove", ({ ob->short() })) + "\n");
    return 1;
}

private int give_cmd(string arg) {
    string what, who, no;
    object ob, target, where;
    if (!arg || sscanf(arg, "%s to %s", what, who) != 2)
        return notify_fail("/daemon/message_d"->text("player_give_what_to_whom", ({  })) + "\n");
    ob = find_mine(what);
    target = present(who, environment());
    if (!ob || !target || target == this_object() || !living(target))
        return notify_fail("/daemon/message_d"->text("player_you_can_t_do", ({  })) + "\n");
    if (ob->query_unique() && !target->is_player())
        return notify_fail("/daemon/message_d"->text("player_they_don_t_want", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("give", this_object(), ob, target)))
        return notify_fail(no);
    if (target->is_player()) {
        where = target->hold_place(ob);
        if (!where)
            return notify_fail("/daemon/message_d"->text("player_has_no_room_for", ({ capitalize(target->query_name()) })) + "\n");
    } else
        where = target;
    unequip(ob);
    move_object(ob, where);
    ob->stop_rot();
    write("/daemon/message_d"->text("player_you_give_to", ({ ob->short(), target->short() })) + "\n");
    "/daemon/message_d"->send(target, "player_gives_you", ({ capitalize(name), ob->short() }));
    "/daemon/event_d"->emit("give", environment(), this_object(), target, ob);
    return 1;
}

// where something handed to this player can go: hands first, then the bag; 0 if neither has room
object hold_place(object ob) {
    return room_for(ob);
}

// stop wielding: a two-handed weapon then takes one hand instead of both
private int unwield_cmd(string arg) {
    object ob = arg && query_second() && second->id(arg) && !(weapon && weapon->id(arg)) ? second : weapon;
    if (!ob || environment(ob) != this_object() || arg && !ob->id(arg))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_wielding", ({  })) + "\n");
    unequip(ob);
    "/daemon/message_d"->send(this_object(), hands_free() > 0 ? "player_stop_wield_free" : "player_stop_wield", ({ ob->short(), hands_free(), "/daemon/body_d"->query_hands() }));
    return 1;
}
