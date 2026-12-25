// A light you carry: a torch or a lantern. set_fuel(seconds) in create(); "light" and "douse" work it.
// It lights the room for everyone in it. When the fuel is gone it is used up.
inherit "std/object";

nosave int fuel = 600;    // seconds that a full one burns
nosave int lit;
nosave int started;
int burnt;                // seconds of it that are used up. It is saved, so that a locker or signing out does not fill it (keep_fuel in rules.txt)

// how full: also for filling up a lantern, lit or not
void set_fuel(int seconds) {
    fuel = seconds;
    burnt = 0;
    if (lit) {
        started = time();
        remove_call_out("burn_out");
        call_out("burn_out", query_fuel());
    }
}
// the seconds that are left (a last flicker at the least)
int query_fuel() {
    int left = fuel - burnt - (lit ? time() - started : 0);
    return left < 5 ? 5 : left;
}
int query_left() { return fuel > 0 ? query_fuel() * 100 / fuel : 100; }     // a stump is worth less
int is_lit() { return lit; }

mapping query_save() {
    int was = burnt;
    mapping all;
    burnt = "/obj/rules"->tune_text("keep_fuel", "on") == "off" ? 0 : fuel - query_fuel();
    all = ::query_save();
    burnt = was;
    return all;
}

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
        "/daemon/message_d"->send(holder, "torch_your_sputters_and_goes", ({ capitalize(short_desc) }));
    else if (holder)
        "/daemon/message_d"->send_room(holder, "torch_a_sputters_and_goes", ({ capitalize(short_desc) }));
    destruct(this_object());
}

int light_it(string arg) {
    if (!arg || !is_meant(arg))
        return notify_fail_mild("/daemon/message_d"->text("torch_light_what", ({  })) + "\n");
    if (lit)
        return notify_fail("/daemon/message_d"->text("torch_it_is_already_lit", ({  })) + "\n");
    string no = "/daemon/event_d"->may("light", this_player(), this_object());
    if (no)
        return notify_fail(no);
    lit = 1;
    started = time();
    call_out("burn_out", query_fuel());
    write("/daemon/message_d"->text("torch_you_light_the", ({ short_desc })) + "\n");
    "/daemon/message_d"->say("torch_lights_a", ({ capitalize(this_player()->query_name()), short_desc }));
    "/daemon/event_d"->emit("light", environment(this_player()), this_player(), this_object());
    return 1;
}

int douse_it(string arg) {
    if (!arg || !is_meant(arg))
        return notify_fail_mild("/daemon/message_d"->text("torch_douse_what", ({  })) + "\n");
    if (!lit)
        return notify_fail("/daemon/message_d"->text("torch_it_is_not_lit", ({  })) + "\n");
    burnt = fuel - query_fuel();
    lit = 0;
    remove_call_out("burn_out");
    write("/daemon/message_d"->text("torch_you_put_out_the", ({ short_desc })) + "\n");
    "/daemon/event_d"->emit("douse", environment(this_player()), this_player(), this_object());
    return 1;
}
