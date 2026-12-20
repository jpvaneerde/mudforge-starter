// Something to eat: a little health at once and a short spell of faster healing. Nobody starves in this game; a
// meal is a comfort and a small boost. set_food(health, regen, seconds) in create().
inherit "std/object";

nosave int heal;
nosave int regen;
nosave int lasts;

void set_food(int health, int per_beat, int seconds) { heal = health; regen = per_beat; lasts = seconds; }

void init() {
    if (environment() == this_player()) {
        add_action("eat", "eat");
        add_action("eat", "drink");
    }
}

int eat(string arg) {
    object me = this_player();
    if (!arg || !id(arg))
        return notify_fail(capitalize(query_verb()) + " what?\n");
    if (query_verb() == "drink" && !query_prop("drink"))
        return notify_fail("You can't drink that.\n");
    if (query_verb() == "eat" && query_prop("drink"))
        return notify_fail("You can't eat that.\n");
    if (me->query_effect("fed"))
        return notify_fail("You are still full from your last meal.\n");
    if (heal)
        me->restore_health(heal);
    me->add_effect("fed", lasts, 1, 0);
    me->add_effect("regen", lasts, regen, 0);
    write("You " + query_verb() + " " + short_desc + ". You feel better for it.\n");
    say(capitalize(me->query_name()) + " " + query_verb() + "s " + short_desc + ".\n");
    destruct(this_object());
    return 1;
}
