// Something to eat: a little health at once and a short spell of faster healing. Nobody starves in this game; a
// meal is a comfort and a small boost. set_food(health, regen, seconds) in create(), and set_effect("strength") for more than that.
inherit "std/object";

nosave int heal;
nosave int regen;
nosave int lasts;
nosave string effect;      // a row of /etc/item_effects.txt that works as well
void set_effect(string id) { effect = id; }

void set_food(int health, int per_beat, int seconds) { heal = health; regen = per_beat; lasts = seconds; }

void init() {
    if (environment() == this_player()) {
        add_action("eat", "eat");
        add_action("eat", "drink");
    }
}

int eat(string arg) {
    object me = this_player();
    string no;
    if (!arg || !is_meant(arg))
        return notify_fail_mild("/daemon/message_d"->text("food_what", ({ capitalize(query_verb()) })) + "\n");
    if (me->is_toy(this_object()))
        return notify_fail("/daemon/message_d"->text("toy_only", ({ })) + "\n");
    if (query_verb() == "drink" && !query_prop("drink"))
        return notify_fail("/daemon/message_d"->text("food_you_can_t_drink", ({  })) + "\n");
    if (query_verb() == "eat" && query_prop("drink"))
        return notify_fail("/daemon/message_d"->text("food_you_can_t_eat", ({  })) + "\n");
    if (me->query_effect("fed"))
        return notify_fail("/daemon/message_d"->text("food_you_are_still_full", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may(query_verb(), me, this_object())) || (no = me->work_thing(this_object(), effect, 0)))
        return notify_fail(no);
    if (heal)
        me->restore_health(heal);
    if (lasts > 0) {
        me->add_effect("fed", lasts, 1, 0);
        if (regen)
            me->add_effect("regen", lasts, regen, 0);
    }
    write("/daemon/message_d"->text("food_you_you_feel_better", ({ query_verb(), short_desc })) + "\n");
    "/daemon/message_d"->say(query_verb() == "drink" ? "food_drinks" : "food_eats", ({ capitalize(me->query_name()), short_desc }));
    "/daemon/event_d"->emit(query_verb(), environment(me), me, this_object());
    // (it may be gone already: its own on_eat)
    if (this_object())
        destruct(this_object());
    return 1;
}
