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
        "/daemon/message_d"->say_of(this_object(), "lockers_goes_to_visit", ({ capitalize(name), visiting }));
    else
        "/daemon/message_d"->say_of(this_object(), "lockers_goes_home", ({ capitalize(name) }));
    move_object(room);
    "/daemon/message_d"->say_of(this_object(), "lockers_arrives", ({ capitalize(name) }));
    see_room();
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

private int store_one(object ob) {
    mapping entry;
    int fee;
    string no;
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_store_what", ({  })) + "\n");
    if (has_unique(ob))
        return notify_fail("/daemon/message_d"->text("player_the_innkeeper_won_t", ({  })) + "\n");
    if (sizeof(locker) >= "/obj/rules"->query_locker_slots())
        return notify_fail("/daemon/message_d"->text("player_your_locker_is_full", ({ sizeof(locker) })) + "\n");
    if ((no = "/daemon/event_d"->may("store", this_object(), ob)))
        return notify_fail(no);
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

private int store(string arg) {
    object *many = arg ? all_of(arg, loose()) : 0;
    int n;
    if (no_inn())
        return 0;
    if (!many || !sizeof(many))
        return store_one(arg && !many ? find_mine(arg) : 0);
    foreach (object ob in many)
        n += objectp(ob) && store_one(ob);
    return n > 0;
}

private int retrieve_one(mapping found) {
    object where;
    if (!found)
        return notify_fail("/daemon/message_d"->text("player_that_isn_t_in", ({  })) + "\n");
    if (!"/obj/rules"->room_loads(found["path"]))
        return notify_fail("/daemon/message_d"->text("lockers_not_there_any_more", ({ found["name"] })) + "\n");
    where = room_for(load_object(found["path"]));
    if (!where)
        return notify_fail(is_bag(load_object(found["path"])) ? "/daemon/message_d"->text("lockers_you_already_carry_a", ({ })) + "\n" : "/daemon/message_d"->text("lockers_your_hands_are_full", ({ })) + "\n");
    if (!rebuild(found, where))
        return notify_fail("/daemon/message_d"->text("player_the_lock_is_stuck", ({  })) + "\n");
    locker -= ({ found });
    save_me();
    write("/daemon/message_d"->text("player_you_take_from_your_locker", ({ found["name"] })) + "\n");
    return 1;
}

private int retrieve(string arg) {
    mapping *kept = locker + ({ });
    string what;
    int n;
    if (no_inn())
        return 0;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_retrieve_what", ({  })) + "\n");
    arg = simplify(arg);
    foreach (string word in "/daemon/message_d"->words_for("word_all"))
        if (arg == word || sscanf(arg, word + " %s", what) == 1) {
            foreach (mapping entry in kept)
                if (!what || strsrch(lower_case(entry["name"]), what) >= 0)
                    n += retrieve_one(entry);
            return n ? 1 : sizeof(kept) && !what ? 0 : retrieve_one(0);
        }
    foreach (mapping entry in kept)
        if (strsrch(lower_case(entry["name"]), arg) >= 0)
            return retrieve_one(entry);
    return retrieve_one(0);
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
