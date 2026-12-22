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
    tell_object(this_object(), "/daemon/message_d"->text("player_your_gear_lies_where_you", ({  })) + "\n");
    tell_room(room, "/daemon/message_d"->text("death_s_gear_spills_to", ({ capitalize(name) })) + "\n", this_object());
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
    tell_object(this_object(), "/daemon/message_d"->text("player_gold_spills_from_your_purse", ({ n })) + "\n");
}

void die(object killer) {
    if (fell_at || hp > 0)
        return;
    "/daemon/message_d"->send(this_object(), "player_you_fall", ({ "/daemon/message_d"->text("player_release_hint", ({  })) }));
    if ("/obj/rules"->tune_text("death_drop", "all") == "all")
        hint("fall", "/daemon/message_d"->text("death_your_gear_stays_where", ({ })));
    tell_room(environment(), "/daemon/message_d"->text("death_falls", ({ capitalize(name) })) + "\n", this_object());
    attacker = 0;
    hurt_by = ({ });
    effects = ([ ]);
    hp = 0;
    fell_at = file_name(environment());
    "/daemon/event_d"->emit("death", environment(), this_object(), killer, 0);
    leave_gear();
    drop_gold();
    lose_experience();
    hp = 0;
    move_object("/daemon/config_d"->get("limbo_room") || "/room/limbo");
    call_out("wake", 30);
    // saved at once, so that what dropped is not still in the save
    save_soon();
}

private void get_up(string where, int health) {
    remove_call_out("wake");
    fell_at = 0;
    hp = health;
    move_object(where);
    say("/daemon/message_d"->text("death_gets_up", ({ capitalize(name) })) + "\n");
    set_heart_beat(1);
}

// permadeath: the name lives on, the character does not. What is in the bank stays with the account.
private void start_over() {
    foreach (object ob in all_inventory(this_object()))
        scrap(ob);
    locker = ({ });
    quests = ([ ]);
    done = ({ });
    trained = ([ ]);
    gold = 0;
    xp = 0;
    level = 1;
    forget_self();
    set_stats();
    tell_object(this_object(), "/daemon/message_d"->text("player_you_begin_again", ({  })) + "\n");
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
    tell_object(this_object(), "/daemon/message_d"->text(where == "start" ? "player_you_wake_up_at_home" : "player_you_wake_up", ({  })) + "\n");
    get_up(where == "start" ? "/obj/rules"->query_race_start(query_race()) : "/obj/rules"->usable_room(where == "here" ? fell_at : where), max_hp / 2);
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
    tell_object(this_object(), "/daemon/message_d"->text("player_revives_you", ({ capitalize(previous_object()->query_name()) })) + "\n");
    get_up(fell_at, max_hp / 3);
}
