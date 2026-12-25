// Something to drink that restores health, mana or both. Set the amounts in create().
// set_effect("strength") makes it do what that row of /etc/item_effects.txt says, with them or instead of them.
inherit "std/object";

nosave int heal;
nosave int refresh;

nosave mapping extra = ([ ]);   // other pools: id : amount

nosave string effect;
void set_effect(string id) { effect = id; }
void set_potion(int health, int mana) { heal = health; refresh = mana; }
void set_restore(string pool, int amount) { extra[pool] = amount; }

void init() {
    if (environment() == this_player())
        add_action("drink", "drink");
}

int drink(string arg) {
    object me = this_player();
    int worth_it = effect ? 1 : 0;
    string no;
    if (!arg || !is_meant(arg))
        return notify_fail_mild("/daemon/message_d"->text("potion_drink_what", ({  })) + "\n");
    if (me->is_toy(this_object()))
        return notify_fail("/daemon/message_d"->text("toy_only", ({ })) + "\n");
    if (heal && me->query_hp() < me->query_max_hp())
        worth_it = 1;
    if (refresh && me->query_mana() < me->query_max_mana())
        worth_it = 1;
    foreach (string id in keys(extra))
        if (me->query_pool(id) < me->query_max_pool(id))
            worth_it = 1;
    if (!worth_it)
        return notify_fail("/daemon/message_d"->text("potion_you_don_t_need", ({  })) + "\n");
    foreach (string kind in ({ "health", "mana" }))
        if ((kind == "health" ? heal : refresh) && me->potion_wait(kind))
            return notify_fail("/daemon/message_d"->text("potion_you_can_t_drink", ({ kind, me->potion_wait(kind) })) + "\n");
    if (effect && me->potion_wait(effect))
        return notify_fail("/daemon/message_d"->text("potion_you_can_t_drink", ({ replace_string(effect, "_", " "), me->potion_wait(effect) })) + "\n");
    if ((no = "/daemon/event_d"->may("drink", me, this_object())) || (no = me->work_thing(this_object(), effect, 0)))
        return notify_fail(no);
    if (effect)
        me->potion_used(effect, "/obj/rules"->query_potion_cooldown());
    if (heal)
        me->potion_used("health", "/obj/rules"->query_potion_cooldown());
    if (refresh)
        me->potion_used("mana", "/obj/rules"->query_potion_cooldown());
    if (heal)
        me->restore_health("/daemon/class_d"->has_tag(me->query_profession(), "potion_bonus") ? heal * "/obj/rules"->tune("potion_bonus_percent", 130) / 100 : heal);
    if (refresh)
        me->restore_mana(refresh);
    foreach (string id in keys(extra))
        me->change_pool(id, extra[id]);
    if (heal || refresh || sizeof(extra))
        write(refresh && !heal ? "/daemon/message_d"->text("potion_a_cool_tingle_fills", ({ })) + "\n" : "/daemon/message_d"->text("potion_warmth_spreads_through_you", ({ })) + "\n");
    else if (!"/daemon/class_d"->item_effect_tells(effect))
        "/daemon/message_d"->send(me, "use_you", ({ query_verb(), short() }));
    "/daemon/event_d"->emit("drink", environment(me), me, this_object());
    me->take_turn(1);
    // (it may be gone already: its own on_drink)
    if (this_object())
        destruct(this_object());
    return 1;
}
