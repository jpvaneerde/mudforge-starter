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

string short() { return short_desc + (lit ? "/daemon/message_d"->text("torch_lit", ({ })) : ""); }

void burn_out() {
    object holder = environment();
    lit = 0;
    if (holder && living(holder))
        tell_object(holder, "/daemon/message_d"->text("torch_your_sputters_and_goes", ({ short_desc })) + "\n");
    else if (holder)
        tell_room(holder, "/daemon/message_d"->text("torch_a_sputters_and_goes", ({ short_desc })) + "\n");
    destruct(this_object());
}

int light_it(string arg) {
    if (!arg || !id(arg))
        return notify_fail("/daemon/message_d"->text("torch_light_what", ({  })) + "\n");
    if (lit)
        return notify_fail("/daemon/message_d"->text("torch_it_is_already_lit", ({  })) + "\n");
    lit = 1;
    started = time();
    call_out("burn_out", fuel);
    write("/daemon/message_d"->text("torch_you_light_the", ({ short_desc })) + "\n");
    say("/daemon/message_d"->text("torch_lights_a", ({ capitalize(this_player()->query_name()), short_desc })) + "\n");
    return 1;
}

int douse_it(string arg) {
    if (!arg || !id(arg))
        return notify_fail("/daemon/message_d"->text("torch_douse_what", ({  })) + "\n");
    if (!lit)
        return notify_fail("/daemon/message_d"->text("torch_it_is_not_lit", ({  })) + "\n");
    lit = 0;
    remove_call_out("burn_out");
    fuel -= time() - started;
    if (fuel < 5)
        fuel = 5;
    write("/daemon/message_d"->text("torch_you_put_out_the", ({ short_desc })) + "\n");
    return 1;
}
