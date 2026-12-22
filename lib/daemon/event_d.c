// The event bus. Anything that happens in the world is announced here with emit(), and any
// object can react by defining an on_<event>() function:
//
//   on_enter(who, from)      someone arrived in the room this object is in (or is)
//   on_leave(who, to)        someone is about to leave it
//   on_death(victim, killer, fighters)
//   on_hit(attacker, victim, damage)
//   on_give(giver, taker, item)
//   on_attack(attacker, victim)     a player starts a fight
//   on_skill(who, skill, target)    a player used a skill (target may be 0)
//   on_level(who, level)            a player reached a new level
//   on_quest_done(who, quest_id)
//   on_get(who, item)   on_drop(who, item)   on_wear(who, item)   on_wield(who, item)
//   on_buy(who, item, price)        on_sell(who, item, price)
//   on_gather(who, material)        on_craft(who, item)
//   on_login(who)       on_quit(who)
//
// The room and everything in it hear room events. An object can also listen("event", this_object())
// to hear an event wherever it happens; "phase" and "weather" (from /daemon/time_d) have no room.
// A handler that fails is logged to events.log and nothing else is disturbed.

mapping listeners = ([ ]);
nosave int depth;

// an object signs itself up (or the game signs something up); nobody signs up or removes another
void listen(string event, object ob) {
    if (!objectp(ob) || !trusted() && previous_object() != ob)
        return;
    if (!listeners[event])
        listeners[event] = ({ });
    if (member(listeners[event], ob) < 0)
        listeners[event] += ({ ob });
}

void unlisten(string event, object ob) {
    if (!trusted() && previous_object() != ob)
        return;
    if (listeners[event])
        listeners[event] -= ({ ob });
}

varargs void emit(string event, object where, mixed a, mixed b, mixed c) {
    string fn = "on_" + event;
    string err;
    object *targets = ({ });
    // a handler that causes events that cause handlers... stops somewhere
    if (depth >= 4)
        return;
    if (objectp(where))
        targets = ({ where }) + all_inventory(where);
    if (listeners[event]) {
        listeners[event] = filter(listeners[event], (: objectp($1) :));
        foreach (object ob in listeners[event])
            if (member(targets, ob) < 0)
                targets += ({ ob });
    }
    depth++;
    foreach (object ob in targets) {
        if (!objectp(ob) || !function_exists(fn, ob))
            continue;
        err = catch(call_other(ob, fn, a, b, c));
        if (err)
            log_file("events.log", fn + " in " + file_name(ob) + ": " + err);
    }
    depth--;
}
