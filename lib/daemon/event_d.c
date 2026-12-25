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
//   on_quest_done(who, quest_id)       on_start_over(who)  (permadeath: the character begins again)
//   on_get(who, item)   on_drop(who, item)   on_wear(who, item)   on_wield(who, item)
//   on_buy(who, item, price)        on_sell(who, item, price)
//   on_gather(who, material)        on_craft(who, item)
//   on_login(who)       on_quit(who)        on_link_lost(who)   on_link_back(who)    the connection dropped, and came back
//   on_party_join(who, leader)      on_party_leave(who, leader)     (a name, for the leader)
//   on_chat(who, channel, text)     on_mail(name, from, text)       (names)
//   on_world_event(name, begins)    one of /etc/world_events.txt began (1) or ended (0)
//
// The daemons of the systems hear every event, without signing up.
//
// Two more kinds of function can change what happens. Both are asked of the room, what is in it, what the one who acts carries,
// whoever listens for the event, and every system's daemons; only the game's own code is asked, never a wizard's.
//
//   may_<what>(who, a, b)            0 to let it happen, or the text to tell them (just 1 for a refusal without a word):
//     may_move(who, direction, path)   may_get(who, item)     may_drop(who, item)       may_give(who, item, to)
//     may_wear(who, item)              may_wield(who, item)   may_attack(who, target)   may_skill(who, skill, target)
//     may_trade(who, room)             may_buy(who, item)     may_sell(who, item)       may_gather(who, material)
//     may_craft(who, recipe, path)     may_party(who, leader)  may_chat(who, channel, text)
//     may_recall(who, path)            may_rest(who)           may_sleep(who)            may_store(who, item)   may_quit(who)
//   may_move is asked too of the ways that one who flees could take; there who can also be a monster.
//   may_recall is for every way to be whisked off: the command, and skills with recall or teleport. Who may not recall from a room comes
//   back in that room after signing out, so a room that refuses may_move and may_recall holds on to people: a prison, a maze.
//   adjust_<what>(number, who, a, b)   the new number:
//     adjust_damage(n, victim, attacker, type)   adjust_strike(n, who)         what a blow of theirs is worth
//     adjust_heal(n, who)                        adjust_max_health(n, who)     adjust_max_mana(n, who)
//     adjust_xp(n, who)                          adjust_gold(n, who)           what a kill or a quest pays
//     adjust_price(n, who, item)                 adjust_sale(n, who, item)     what a shop asks and pays
//     adjust_step(seconds, who, path)            adjust_finds(n, who, material)   how many things one 'gather' gives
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

// everyone with a say in something that who does, the systems first
private object *asked(string fn, string event, object who) {
    object *out = ({ }), *all = ({ });
    object where = objectp(who) ? environment(who) : 0;
    foreach (string path in "/daemon/system_d"->with(fn))
        out += ({ load_object(path) });
    if (objectp(who))
        all += ({ who }) + all_inventory(who);
    if (where)
        all += ({ where }) + (all_inventory(where) - ({ who }));
    if (listeners[event])
        all += listeners[event];
    foreach (object ob in all)
        if (objectp(ob) && function_exists(fn, ob) && member(out, ob) < 0
            && query_maker(ob) == "root" && strsrch(file_name(ob), "/wizards/") != 0)
            out += ({ ob });
    return out;
}

// did a wizard's code make this? (what comes of it is for that wizard's rooms, and does not count for the game's quests or standing)
int is_wizards(object ob) { return maker_of(ob) != 0; }
// that wizard's name, 0 for what is the game's own. A system that turns one thing into another (a workshop, a house) asks this of what
// goes in: refuse it, or make what comes out that wizard's too, with set_maker(). Else a wizard's toy comes out as a real thing.
string maker_of(object ob) {
    string who, rest;
    if (!objectp(ob))
        return 0;
    if (query_maker(ob) != "root")
        return query_maker(ob);
    return sscanf(file_name(ob), "/wizards/%s/%s", who, rest) == 2 ? who : 0;
}

// may this happen? 0: yes. Otherwise the text to show (which may be empty).
varargs string may(string event, object who, mixed a, mixed b) {
    string fn = "may_" + event;
    foreach (object ob in asked(fn, event, who)) {
        mixed no = 0;
        string err = catch(no = call_other(ob, fn, who, a, b));
        if (err)
            "/daemon/admin_d"->caught("events.log", fn + " in " + file_name(ob) + ": " + err);
        if (no)
            return stringp(no) ? no + "\n" : "";
    }
    return 0;
}

// a number, after everyone with an interest has had a hand in it
varargs int adjust(string event, int value, object who, mixed a, mixed b) {
    string fn = "adjust_" + event;
    int now_on = "/daemon/world_event_d"->percent(event);
    if (now_on != 100)
        value = value * now_on / 100;
    foreach (object ob in asked(fn, event, who)) {
        mixed now = value;
        string err = catch(now = call_other(ob, fn, value, who, a, b));
        if (err)
            "/daemon/admin_d"->caught("events.log", fn + " in " + file_name(ob) + ": " + err);
        else if (intp(now))
            value = now;
    }
    return value;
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
    foreach (string path in "/daemon/system_d"->with(fn))
        if (member(targets, load_object(path)) < 0)
            targets += ({ load_object(path) });
    depth++;
    foreach (object ob in targets) {
        if (!objectp(ob) || !function_exists(fn, ob))
            continue;
        err = catch(call_other(ob, fn, a, b, c));
        if (err)
            "/daemon/admin_d"->caught("events.log", fn + " in " + file_name(ob) + ": " + err);
    }
    depth--;
}
