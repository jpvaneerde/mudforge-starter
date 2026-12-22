inherit "std/object";

int lit;

void create() {
    set_short("a round bomb");
    set_ids(({ "bomb", "round bomb" }));
}

void init() {
    add_action("light", "light");
}

int light(string arg) {
    if (!arg || !id(arg))
        return notify_fail("Light what?\n");
    if (lit) {
        write("It is already hissing.\n");
        return 1;
    }
    lit = 1;
    write("You light the fuse. Five seconds!\n");
    call_out("explode", 5);
    return 1;
}

void explode() {
    object where = environment();
    while (where && !where->is_room())
        where = environment(where);
    if (where) {
        tell_room(where, "BOOM! The bomb explodes.\n");
        foreach (object ob in all_inventory(where))
            if (ob && living(ob))
                ob->take_hit(10, this_object());
    }
    destruct(this_object());
}
