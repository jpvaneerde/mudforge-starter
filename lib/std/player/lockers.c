// The inn's lockers, and coming home. Inherited by the player.

string name;
mixed *locker;
int gold;

// the game moves you into a home
void enter_home(object room, string visiting) {
    object from = environment();
    if (!trusted() || !objectp(room))
        return;
    "/daemon/event_d"->emit("leave", from, this_object(), file_name(room));
    if (visiting)
        "/daemon/message_d"->say("lockers_goes_to_visit", ({ capitalize(name), visiting }));
    else
        "/daemon/message_d"->say("lockers_goes_home", ({ capitalize(name) }));
    move_object(room);
    "/daemon/message_d"->say("lockers_arrives", ({ capitalize(name) }));
    look(0);
    "/daemon/event_d"->emit("enter", room, this_object(), from);
}

private int no_inn() {
    if (environment()->is_inn())
        return 0;
    notify_fail("/daemon/message_d"->text("player_the_lockers_are_at", ({  })) + "\n");
    return 1;
}

private int has_unique(object ob) {
    if (ob->query_unique())
        return 1;
    foreach (object inside in all_inventory(ob))
        if (has_unique(inside))
            return 1;
    return 0;
}

// every thing pays, including what is inside a container
private int rent_for(object ob) {
    int total = ob->query_rent();
    foreach (object inside in all_inventory(ob))
        total += rent_for(inside);
    return total;
}

private void scrap(object ob) {
    foreach (object inside in all_inventory(ob))
        scrap(inside);
    destruct(ob);
}

private int store(string arg) {
    object ob;
    mapping entry;
    int fee;
    if (no_inn())
        return 0;
    if (arg)
        ob = find_mine(arg);
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_store_what", ({  })) + "\n");
    if (has_unique(ob))
        return notify_fail("/daemon/message_d"->text("player_the_innkeeper_won_t", ({  })) + "\n");
    if (sizeof(locker) >= "/obj/rules"->query_locker_slots())
        return notify_fail("/daemon/message_d"->text("player_your_locker_is_full", ({ sizeof(locker) })) + "\n");
    fee = 0;       // lockers are free
    unequip(ob);
    entry = record(ob, 0);
    entry["name"] = ob->short();
    locker += ({ entry });
    gold -= fee;
    write("/daemon/message_d"->text("player_you_lock_away", ({ ob->short() })) + "\n");
    scrap(ob);
    save_me();
    return 1;
}

private int retrieve(string arg) {
    mixed *rest = ({ });
    mapping found;
    object where;
    if (no_inn())
        return 0;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_retrieve_what", ({  })) + "\n");
    foreach (mapping entry in locker)
        if (!found && strsrch(entry["name"], arg) >= 0)
            found = entry;
        else
            rest += ({ entry });
    if (!found)
        return notify_fail("/daemon/message_d"->text("player_that_isn_t_in", ({  })) + "\n");
    if (!"/obj/rules"->room_loads(found["path"]))
        return notify_fail("/daemon/message_d"->text("lockers_not_there_any_more", ({ found["name"] })) + "\n");
    where = room_for(load_object(found["path"]));
    if (!where)
        return notify_fail(is_bag(load_object(found["path"])) ? "/daemon/message_d"->text("lockers_you_already_carry_a", ({ })) + "\n" : "/daemon/message_d"->text("lockers_your_hands_are_full", ({ })) + "\n");
    if (!rebuild(found, where))
        return notify_fail("/daemon/message_d"->text("player_the_lock_is_stuck", ({  })) + "\n");
    locker = rest;
    save_me();
    write("/daemon/message_d"->text("player_you_take_from_your_locker", ({ found["name"] })) + "\n");
    return 1;
}

// you can look at your locker from anywhere; storing and taking out is done at the inn
private int locker_cmd(string arg) {
    write(sizeof(locker) ? "/daemon/message_d"->text("lockers_in_your_locker", ({ })) + "\n" : "/daemon/message_d"->text("lockers_your_locker_is_empty", ({ })) + "\n");
    foreach (mapping entry in locker)
        write("  " + entry["name"] + "\n");
    "/daemon/message_d"->send(this_object(), "player_locker_used", ({ sizeof(locker), "/obj/rules"->query_locker_slots() }));
    return 1;
}

// what is in a locker, for the admin's lockerof command
string *query_locker_names() {
    string *names = ({ });
    if (previous_object() != find_player(query_admin()))
        return ({ });
    foreach (mapping entry in locker)
        names += ({ entry["name"] });
    return names;
}
