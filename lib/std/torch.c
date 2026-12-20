// A light you carry: a torch or a lantern. set_fuel(seconds) in create(); "light" and "douse" work it.
// It lights the room for everyone in it. When the fuel is gone it is used up.
inherit "std/object";

nosave int fuel = 600;
nosave int lit;
nosave int started;

void set_fuel(int seconds) { fuel = seconds; }
int query_fuel() { return fuel; }
int is_lit() { return lit; }

void init() {
    if (environment() == this_player()) {
        add_action("light_it", "light");
        add_action("douse_it", "douse");
        add_action("douse_it", "extinguish");
    }
}

string short() { return short_desc + (lit ? " (lit)" : ""); }

void burn_out() {
    object holder = environment();
    lit = 0;
    if (holder && living(holder))
        tell_object(holder, "Your " + short_desc + " sputters and goes out for good.\n");
    else if (holder)
        tell_room(holder, "A " + short_desc + " sputters and goes out for good.\n");
    destruct(this_object());
}

int light_it(string arg) {
    if (!arg || !id(arg))
        return notify_fail("Light what?\n");
    if (lit)
        return notify_fail("It is already lit.\n");
    lit = 1;
    started = time();
    call_out("burn_out", fuel);
    write("You light the " + short_desc + ".\n");
    say(capitalize(this_player()->query_name()) + " lights a " + short_desc + ".\n");
    return 1;
}

int douse_it(string arg) {
    if (!arg || !id(arg))
        return notify_fail("Douse what?\n");
    if (!lit)
        return notify_fail("It is not lit.\n");
    lit = 0;
    remove_call_out("burn_out");
    fuel -= time() - started;
    if (fuel < 5)
        fuel = 5;
    write("You put out the " + short_desc + ".\n");
    return 1;
}
