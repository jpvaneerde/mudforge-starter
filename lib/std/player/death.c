// Falling, losing what the game says is lost, and getting up again. Inherited by the player.

string name;
mixed *locker;
int xp;
int gold;
string fell_at;

// no more experience once the top level is reached
private int xp_cap() { return "/obj/rules"->xp_for("/obj/rules"->query_max_level()); }

// Death costs half of what the current level took to reach, and can lose you the level.
private void lose_experience() {
    int loss;
    if (xp > xp_cap())
        xp = xp_cap();
    if (level < 2)
        return;
    loss = ("/obj/rules"->xp_for(level) - "/obj/rules"->xp_for(level - 1)) * "/obj/rules"->tune("death_xp_loss_percent", 50) / 100;
    if (loss > xp)
        loss = xp;
    xp -= loss;
    "/daemon/message_d"->send(this_object(), "player_xp_lost", ({ loss }));
    if (xp < "/obj/rules"->xp_for(level)) {
        while (level > 1 && xp < "/obj/rules"->xp_for(level))
            level -= 1;
        set_stats();
        "/daemon/message_d"->send(this_object(), "player_level_lost", ({ level }));
    }
}

// everything carried, worn or wielded stays where you fell
private void leave_gear() {
    object room = environment();
    string lost = "/obj/rules"->tune_text("death_drop", "all");     // all, carried (what you wear and wield stays with you), none
    object *gear = lost == "none" ? ({ }) : all_inventory(this_object());
    if (lost == "carried")
        gear = filter_array(gear, (: !is_equipped($1) :));
    if (!sizeof(gear))
        return;
    foreach (object ob in gear)
        set_down(ob, "/obj/rules"->query_death_minutes());
    "/daemon/message_d"->send(this_object(), "player_your_gear_lies_where_you", ({ }));
    "/daemon/message_d"->send_room(room, "death_s_gear_spills_to", ({ capitalize(name) }), this_object());
}

// a fall leaves a share of the purse (fall_gold_percent in /etc/rules.txt) where you lie (at most a play day's worth); the bank keeps the rest safe
private void drop_gold() {
    int n = gold * "/obj/rules"->tune("fall_gold_percent", 10) / 100;
    object pile;
    if (n > "/obj/rules"->days(1))
        n = "/obj/rules"->days(1);
    if (n < 1 || !environment() || environment()->query_prop("no_combat"))
        return;
    gold -= n;
    pile = clone_object("/std/money");
    pile->set_amount(n);
    move_object(pile, environment());
    pile->lie(1800);
    "/daemon/message_d"->send(this_object(), "player_gold_spills_from_your_purse", ({ n }));
}

void die(object killer);

// A fall by the hand of a wizard's code (a monster in its rooms) is finished by the player's own next heartbeat: that is the game's
// code, which may bring someone to limbo and save them.
nosave object felled_by;
int finish_fall() {
    if (fell_at || hp > 0 || !trusted())
        return 0;
    die(felled_by);
    return 1;
}

void die(object killer) {
    int counts;
    if (fell_at || hp > 0)
        return;
    if (!trusted()) {
        felled_by = killer;
        set_heart_beat(1);
        return;
    }
    felled_by = 0;
    // in a wizard's rooms nothing is won, and nothing lost
    counts = !"/daemon/event_d"->is_wizards(environment());
    "/daemon/message_d"->send(this_object(), "player_you_fall", ({ "/daemon/message_d"->later("player_release_hint", ({ })) }));
    if ("/obj/rules"->tune_text("death_drop", "all") == "all" && counts)
        hint("fall", "/daemon/message_d"->text("death_your_gear_stays_where", ({ })));
    "/daemon/message_d"->send_room(environment(), "death_falls", ({ capitalize(name) }), this_object());
    attacker = 0;
    hurt_by = ({ });
    effects = ([ ]);
    hp = 0;
    fell_at = file_name(environment());
    "/daemon/event_d"->emit("death", environment(), this_object(), killer, 0);
    if (counts) {
        leave_gear();
        drop_gold();
        lose_experience();
    }
    hp = 0;
    move_object("/daemon/config_d"->get("limbo_room") || "/room/limbo");
    call_out("wake", "/obj/rules"->tune("fallen_seconds", 30));
    // saved at once, so that what dropped is not still in the save
    save_soon();
}

private void get_up(string where, int health) {
    remove_call_out("wake");
    fell_at = 0;
    hp = health;
    move_object(where);
    "/daemon/message_d"->say_of(this_object(), "death_gets_up", ({ capitalize(name) }));
    set_heart_beat(1);
}

// permadeath: the name lives on, the character does not. What is in the bank stays with the account.
private void start_over() {
    foreach (object ob in all_inventory(this_object()))
        scrap(ob);
    locker = ({ });
    "/daemon/event_d"->emit("start_over", 0, this_object());
    trained = ([ ]);
    gold = 0;
    xp = 0;
    level = 1;
    forget_self();
    set_stats();
    "/daemon/message_d"->send(this_object(), "player_you_begin_again", ({ }));
    get_up("/obj/rules"->query_race_start(query_race()), max_hp);
    save_me();
}

void wake() {
    if (!fell_at)
        return;
    if ("/obj/rules"->tune_text("permadeath", "off") == "on") {
        start_over();
        return;
    }
    // death_wake in rules.txt: start (the game's start room), here (where you fell) or the path of a room
    string where = "/obj/rules"->tune_text("death_wake", "start");
    "/daemon/message_d"->send(this_object(), where == "start" ? "player_you_wake_up_at_home" : "player_you_wake_up", ({ }));
    get_up(where == "start" ? "/obj/rules"->query_race_start(query_race()) : "/obj/rules"->usable_room(where == "here" ? fell_at : where), max(max_hp * "/obj/rules"->tune("wake_health_percent", 50) / 100, 1));
}

private int release(string arg) {
    if (!fell_at)
        return 0;
    wake();
    command_look();
    return 1;
}

// only another player's revive skill may call this
void revive() {
    if (!fell_at || !previous_object() || !interactive(previous_object()))
        return;
    "/daemon/message_d"->send(this_object(), "player_revives_you", ({ capitalize(previous_object()->query_name()) }));
    get_up(fell_at, max(max_hp * "/obj/rules"->tune("revive_health_percent", 33) / 100, 1));
    // a moment to get away from whatever stands there (revive_rounds in rules.txt)
    if ("/obj/rules"->tune("revive_rounds", 3) > 0 && hp > 0)
        add_effect("risen", "/obj/rules"->tune("revive_rounds", 3), 1, this_object());
}
