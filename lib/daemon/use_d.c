// Using things: "read scroll", "wave wand at rat", "pull lever". Any thing can have it, see set_use in /std/object; what it does is a row of
// /etc/item_effects.txt or a function of its own. The player object asks here before the commands get
// their turn, so a scroll can have "read", which is also a word for look.

// the thing that is meant, carried or fixed in the room, when this word is for it
private object meant(object who, string verb, string words) {
    foreach (object where in ({ who, environment(who) }))
        foreach (object ob in all_inventory(where)) {
            mixed *use = ob->query_use();
            if (use && member(use[0], verb) >= 0 && (where == who || ob->is_fixed()) && ob->is_meant(words))
                return ob;
        }
    return 0;
}

private void fail(object who, string text) { tell_object(who, text); }

// 1: it was for a thing here, and whatever there is to say has been said
// (first: before any command had a look at it)
int use(object who, string verb, string arg, int first) {
    object thing, target;
    string words = arg, at, no, answer, wait_name;
    mixed *use;
    if (!trusted() || !objectp(who) || !environment(who) || !arg)
        return 0;
    thing = meant(who, verb, arg);
    // "wand at rat", "potion on bob"
    foreach (string between in ({ "word_at", "word_on", "word_to" }))
        if (!thing) {
            string *two = "/daemon/message_d"->split(arg, between);
            if (two && (thing = meant(who, verb, two[0]))) {
                words = two[0];
                at = two[1];
            }
        }
    if (!thing)
        return 0;
    use = thing->query_use();
    // asleep, stunned or down: whatever the thing does
    no = who->query_hp() <= 0 ? "skill_you_can_t_do" : who->query_position() == "sleeping" ? "skill_you_are_asleep_wake" : who->has_effect_kind("skip") ? "skill_you_are_stunned" : 0;
    if (no) {
        fail(who, "/daemon/message_d"->text(no, ({ })) + "\n");
        return 1;
    }
    if (who->is_toy(thing)) {
        if (first)
            return 0;
        fail(who, "/daemon/message_d"->text("toy_only", ({ })) + "\n");
        return 1;
    }
    if (!thing->query_charges()) {
        fail(who, "/daemon/message_d"->text("use_empty", ({ capitalize(thing->short()) })) + "\n");
        return 1;
    }
    wait_name = "use " + (use[1][0] == '@' ? explode(file_name(thing), "#")[0] : use[1]);
    if (use[4] > 0 && who->potion_wait(wait_name)) {
        fail(who, "/daemon/message_d"->text("use_wait", ({ who->potion_wait(wait_name) })) + "\n");
        return 1;
    }
    if ((no = "/daemon/event_d"->may("use", who, thing))) {
        fail(who, no);
        return 1;
    }
    target = at ? present(lower_case(at), environment(who)) : 0;
    if (use[1][0] == '@') {
        // a function of its own, which runs as its maker's code
        string err = catch(answer = call_other(thing, use[1][1..], who, target, at));
        if (err)
            "/daemon/admin_d"->caught("events.log", use[1][1..] + " in " + file_name(thing) + ": " + err);
        if (!stringp(answer)) {
            fail(who, "/daemon/message_d"->text("item_nothing_happens", ({ })) + "\n");
            return 1;
        }
        tell_object(who, answer + (answer == "" || answer[<1] == '\n' ? "" : "\n"));
    } else {
        no = who->work_thing(thing, use[1], at);
        if (no) {
            fail(who, no);
            return 1;
        }
        // an effect without a word of its own
        if (!"/daemon/class_d"->item_effect_tells(use[1]))
            "/daemon/message_d"->send(who, "use_you", ({ verb, objectp(thing) ? thing->short() : words }));
        if (environment(who))
            "/daemon/message_d"->say_of(who, "use_seen", ({ capitalize(who->short()), objectp(thing) ? thing->short() : words }));
    }
    if (!objectp(who))
        return 1;
    if (use[4] > 0)
        who->potion_used(wait_name, use[4]);
    if (objectp(thing)) {
        thing->used_once();
        "/daemon/event_d"->emit("use", environment(who), who, thing, target);
    }
    if (objectp(thing) && !thing->query_charges() && !use[3]) {
        "/daemon/message_d"->send(who, "use_spent", ({ capitalize(thing->short()) }));
        destruct(thing);
    }
    who->take_turn(1);
    return 1;
}
