inherit "std/skills";
inherit "std/container";
inherit "std/wizard";
inherit "std/player/party";
inherit "std/player/shopping";
inherit "std/player/account";
inherit "std/player/resting";
inherit "std/player/movement";
inherit "std/player/inventory";
inherit "std/player/lockers";
inherit "std/player/death";

string name;
string password_hash;
mixed *carried = ({ });
mixed *locker = ({ });         // what the inn keeps for you
int xp;
int gold;
int query_xp() { return xp; }
string fell_at;                  // where you lie fallen, or 0

// things whose file no longer loads are kept in the save, not thrown away
nosave mixed *broken = ({ });

void load_save(mapping data) { }

void create() {
    ::create();
    hp = 50;
    max_hp = 50;
}

// Only the login object may touch the password or identity.
private int from_login() {
    return previous_object() && strsrch(file_name(previous_object()), "/obj/login#") == 0;
}
void set_password(string hash) {
    if (from_login())
        password_hash = hash;
}
nosave object asking;
int colour_off;
int tutorial;                // 0 never offered, 1 in it, 2 done or skipped
int reader_mode;             // screen reader: no colour, no drawings, everything said in words
int reader_set;              // the player chose it themselves (otherwise the client's MTTS flag decides)

void verify(string password) {
    if (!from_login())
        return;
    asking = previous_object();
    // after an admin reset only the temporary password works
    string temporary = "/obj/accounts"->temporary_of(name);
    check_password(password, temporary ? temporary : password_hash, "verified");
}

// called by the driver with the answer
void verified(int ok) {
    if (!called_by_driver())
        return;
    if (new_email) {
        confirm_email(ok);
        return;
    }
    if (asking)
        asking->password_result(ok);
}

// the people and class chosen when a character is made (login only)
void set_start(string people, string path) {
    if (!from_login() || has_races() && !query_races()[people] || has_classes() && !query_professions()[path]
        || has_races() && has_classes() && member(query_races()[people][4], path) < 0)
        return;
    race = has_races() ? people : 0;
    profession = has_classes() ? path : 0;
    set_stats();
}

string query_name() { return name; }
string query_fell() { return fell_at; }

int load(string who) {
    if (!from_login())
        return 0;
    name = who;
    set_short(who);
    set_ids(({ who }));
    return restore_object("/data/players/" + who);
}

// What is carried is saved with its state, including what is inside containers.
private mapping record(object ob, int depth) {
    string path = file_name(ob);
    string id;
    mapping entry;
    mixed *inside = ({ });
    mixed data;
    sscanf(path, "%s#%s", path, id);
    // a faulty item must not stop the player from being saved
    catch(data = ob->query_save());
    if (depth < 5)
        foreach (object item in all_inventory(ob))
            inside += ({ record(item, depth + 1) });
    entry = ([ "path": path, "data": data, "inside": inside ]);
    // a wizard's item stays a wizard's item through saves
    if (query_maker(ob) != "root")
        entry["maker"] = query_maker(ob);
    if (ob == second)
        entry["second"] = 1;
    if (ob == weapon)
        entry["wielded"] = 1;
    else if (is_equipped(ob))
        entry["worn"] = 1;
    return entry;
}

private int rebuild(mapping entry, object where) {
    object item;
    mixed err;
    err = catch {
        item = clone_object(entry["path"]);
        if (stringp(entry["maker"]))
            set_maker(item, entry["maker"]);
        if (mapp(entry["data"]))
            item->load_save(entry["data"]);
        move_object(item, where);
    };
    if (err || !item)
        return 0;
    // an old save may hold something that has since become unique
    if (item->query_unique()) {
        destruct(item);
        return 1;
    }
    if (entry["wielded"])
        weapon = item;
    if (entry["second"])
        second = item;
    if (entry["worn"] && item->query_slot())
        worn[item->query_slot()] = item;
    foreach (mapping inner in entry["inside"])
        if (!rebuild(inner, item))
            broken += ({ inner });
    return 1;
}

void save_me() {
    if (!trusted())
        return;
    if (!name || !password_hash)
        return;
    carried = broken + ({ });
    foreach (object ob in all_inventory(this_object()))
        if (!ob->query_unique())
            carried += ({ record(ob, 0) });
    save_object("/data/players/" + name);
    "/daemon/system_d"->collect("player_saved", ({ this_object() }));
}

void enter_game() {
    if (!from_login())
        return;
    set_living_name(name);
    set_short(name);
    set_ids(({ name }));
    broken = ({ });
    foreach (mapping entry in carried)
        if (!rebuild(entry, this_object()))
            broken += ({ entry });
    if (hp <= 0)
        hp = max_hp;
    fell_at = 0;
    set_colour(!colour_off);
    call_out("client_ready", 2);
    commands();
    if (prompt_on)
        custom_prompt(1);
    set_heart_beat(1);
    save_me();
    // a new character starts in the tutorial; 'skip' there goes to the village
    if (!tutorial && level == 1 && xp == 0 && !sizeof(carried) && "/obj/rules"->room_loads("/obj/rules"->query_tutorial_room())) {
        tutorial = 1;
        move_object("/obj/rules"->query_tutorial_room());
    } else {
        if (!tutorial)
            tutorial = 2;      // a character from before the tutorial
        move_object("/obj/rules"->query_race_start(query_race()));
    }
    say("/daemon/message_d"->text("player_arrives", ({ capitalize(name) })) + "\n");
    write("/daemon/message_d"->text("player_type_help_for_commands", ({  })) + "\n");
    look(0);
    "/daemon/event_d"->emit("login", environment(), this_object());
    hint("welcome", "/daemon/message_d"->text("player_walk_with_n_s", ({ })));
}

// every command comes from /etc/commands.txt; directions and skills have their own tables
void commands() {
    foreach (string dir in "/daemon/direction_d"->query_verbs())
        add_action("go", dir);
    skill_commands();
    foreach (string verb in "/daemon/command_d"->verbs()) {
        mixed *row = "/daemon/command_d"->row(verb);
        if (row[0] == "object" || row[3] != "" && !"/daemon/config_d"->feature(row[3]))
            continue;
        add_action(row[0] == "self" ? row[1] : "system_cmd", verb);
    }
}

// the driver asks this before it looks for a command: what a player types becomes the command's name
string command_word(string typed) { return "/daemon/command_d"->canonical(typed); }

int prompt_on;              // 'prompt on': a status prompt before each input

string query_prompt() {
    return "[" + pool_text(1) + "] ";
}

private int prompt_cmd(string arg) {
    prompt_on = arg == "on" ? 1 : arg == "off" ? 0 : !prompt_on;
    custom_prompt(prompt_on);
    write(prompt_on ? "/daemon/message_d"->text("player_your_prompt_now_shows", ({ })) + "\n" : "/daemon/message_d"->text("player_plain_prompt", ({ })) + "\n");
    return 1;
}

private int report_cmd(string arg) { write("/daemon/mod_d"->report(this_object(), arg)); return 1; }
private int afk_cmd(string arg) { write("/daemon/mod_d"->afk(this_object(), arg)); return 1; }

// ----- hands and bags -----
// Two hands. A weapon uses one or two of them, and anything else you carry loose uses one each.
// A bag is carried on your back: it takes no hand, you can carry one, and it holds things for you.

// ----- helpers for the game's own daemons (trading, auctions, mail); never callable from a wizard's code -----

// A daemon has just stored its side of an exchange (gold, an item, a home): the player's side is
// saved at once, so a crash can't leave a thing in both places or in neither.
private void settle() {
    save_me();
}

// every command listed in /etc/commands.txt: call the system's daemon with the arguments the row asks for and show what it returns
private int system_cmd(string arg) {
    string verb = query_verb();
    mixed *row = "/daemon/command_d"->row(verb);
    mixed out;
    mixed *args = ({ });
    if (!row)
        return 0;
    for (int i = 0; i < strlen(row[2]); i += 1)
        switch (row[2][i]) {
        case 'w': args += ({ this_object() }); break;
        case 'v': args += ({ verb }); break;
        case 'a': args += ({ arg }); break;
        case 'h': args += ({ verb == "hall" ? "hall" : "house" }); break;
        }
    switch (sizeof(args)) {
    case 1: out = call_other(row[0], row[1], args[0]); break;
    case 2: out = call_other(row[0], row[1], args[0], args[1]); break;
    default: out = call_other(row[0], row[1], args[0], args[1], args[2]);
    }
    if (row[4] == "staff" && !stringp(out))
        return 0;       // not for you: the word means nothing
    if (stringp(out))
        write(out);
    if (row[4] == "settle")
        settle();
    return 1;
}

// ----- the lockers at the inn -----

// "Health 55/55. Mana 22/22"
private string pool_words() {
    string *parts = ({ });
    foreach (string part in explode(pool_text(0), ", "))
        parts += ({ capitalize(part) });
    return implode(parts, ". ");
}

private int kill(string arg) {
    object target;
    string no;
    if (arg)
        target = present(arg, environment());
    if (!target || !living(target) || target == this_object())
        return notify_fail("/daemon/message_d"->text("player_kill_what", ({  })) + "\n");
    if (target->is_player() && !pvp_with(target))
        return notify_fail(peaceful() ? "/daemon/message_d"->text("player_fighting_is_not_allowed", ({ })) + "\n" : "/daemon/message_d"->text("player_fighting_another_player_needs", ({ })) + "\n");
    if (hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (peaceful())
        return notify_fail("/daemon/message_d"->text("skill_fighting_is_not_allowed", ({  })) + "\n");
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("skill_you_are_asleep_wake", ({  })) + "\n");
    if ((no = "/daemon/event_d"->may("attack", this_object(), target)))
        return notify_fail(no);
    // taking turns: one more blow at whoever you fight already
    if (target == attacker && in_fight() && turns_on()) {
        take_turn(0);
        return 1;
    }
    position = "standing";
    "/daemon/effect_d"->broken_by_attack(this_object());
    hint("fight", "/daemon/message_d"->text("player_skills_lists_what_your", ({ })));
    write("/daemon/message_d"->text("player_you_attack", ({ target->short() })) + "\n");
    "/daemon/event_d"->emit("attack", environment(), this_object(), target);
    attack(target);
    take_turn(0);
    return 1;
}

// with combat_mode|turns: let your turn go by
private int pass_cmd(string arg) {
    if (!turns_on() || !in_fight())
        return notify_fail("/daemon/message_d"->text("player_nothing_to_wait_for", ({ })) + "\n");
    write("/daemon/message_d"->text("player_pass", ({ })) + "\n");
    take_turn(1);
    return 1;
}

// ask <who> about <thing>, or just ask <who> to hear what they might talk about
private int ask(string arg) {
    string who, topic;
    object npc;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_ask_whom_try_ask", ({  })) + "\n");
    if (sscanf(arg, "%s about %s", who, topic) != 2)
        who = arg;
    npc = present(who, environment());
    if (!npc || !living(npc) || npc->is_player() || !npc->query_topics())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_one", ({  })) + "\n");
    if (!topic) {
        string *list = npc->query_topics();
        write(capitalize(npc->short()) + (sizeof(list) ? "/daemon/message_d"->text("player_might_talk_about", ({ implode(list, ", ") })) + "\n" : "/daemon/message_d"->text("player_has_little_to_say", ({ })) + "\n"));
        return 1;
    }
    say("/daemon/message_d"->text("player_talks_quietly_with", ({ capitalize(name), npc->short() })) + "\n");
    "/daemon/message_d"->send(this_object(), "player_you_ask", ({ npc->short(), topic }));
    write(npc->answer(this_object(), topic) + "\n");
    return 1;
}

// talk <who>: a conversation with choices; talk <number>: say that line
private int talk_cmd(string arg) {
    string text;
    int n;
    object npc;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_talk_to_whom", ({ })) + "\n");
    sscanf(arg, "to %s", arg);
    if (sscanf(arg, "%d", n) == 1) {
        foreach (object ob in all_inventory(environment()))
            if (!text && living(ob) && !ob->is_player() && ob->query_talking(this_object()))
                text = ob->talk_choose(this_object(), n);
        if (!text)
            return notify_fail("/daemon/message_d"->text("player_talk_to_whom", ({ })) + "\n");
        write(text);
        return 1;
    }
    npc = present(arg, environment());
    if (!npc || !living(npc) || npc->is_player())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_one", ({ })) + "\n");
    // someone without a conversation may still have topics: the same as 'ask <who>'
    if (!npc->can_talk())
        return ask(arg);
    say("/daemon/message_d"->text("player_talks_quietly_with", ({ capitalize(name), npc->short() })) + "\n");
    write(npc->talk(this_object()));
    return 1;
}

// pvp on / pvp off: whether other players who have it on may fight you
private int pvp(string arg) {
    if (arg == "on") {
        set_prop("pvp", 1);
        write("/daemon/message_d"->text("player_pvp_is_on_other", ({  })) + "\n");
    } else if (arg == "off") {
        if (query_pvp_until() > time())
            return notify_fail("/daemon/message_d"->text("player_you_are_in_a", ({  })) + "\n");
        remove_prop("pvp");
        write("/daemon/message_d"->text("player_pvp_is_off", ({  })) + "\n");
    } else
        write("/daemon/message_d"->text("player_pvp_is_use_pvp_on", ({ (query_prop("pvp") ? "on" : "off") })) + "\n");
    return 1;
}

// A guess at how a fight with something here would go: a few dozen pretend rounds with
// your health, gear and level against its. Skills, potions and friends are not counted.
private int assess(string arg) {
    object target;
    int wins, dead, round, mine, theirs, damage, runs, my_hp, their_hp, my_armour, their_armour, odds;
    string verdict;
    int *mine_hits, *their_hits;
    if (arg)
        target = present(arg, environment());
    if (!target || !living(target) || target == this_object())
        return notify_fail("/daemon/message_d"->text("player_assess_what", ({  })) + "\n");
    if (target->query_hp() <= 0)
        return notify_fail("/daemon/message_d"->text("player_it_is_not_much", ({  })) + "\n");
    my_armour = query_armour();
    their_armour = target->query_armour();
    runs = 40;
    // a handful of sample blows for each side; the rounds below draw from them (cheap, and the weapon does not wear)
    mine_hits = ({ });
    their_hits = ({ });
    for (int i = 0; i < 8; i++) {
        mine_hits += ({ strike_damage() });
        their_hits += ({ target->strike_damage() });
    }
    for (int run = 0; run < runs; run++) {
        my_hp = hp;
        their_hp = target->query_hp();
        for (round = 0; round < 60 && my_hp > 0 && their_hp > 0; round++) {
            damage = mine_hits[random(8)];
            if (random("/obj/rules"->tune("critical_one_in", 10)) == 0)
                damage = damage * 2;
            damage -= their_armour;
            their_hp -= damage < 1 ? 1 : damage;
            if (their_hp > 0) {
                damage = their_hits[random(8)];
                if (random("/obj/rules"->tune("critical_one_in", 10)) == 0)
                    damage = damage * 2;
                damage -= my_armour;
                my_hp -= damage < 1 ? 1 : damage;
            }
        }
        if (my_hp <= 0)
            dead++;
        else if (their_hp <= 0)
            wins++;
    }
    odds = dead * 100 / runs;
    if (odds == 0)
        verdict = "/daemon/message_d"->text("player_you_should_win_easily", ({ }));
    else if (odds < 10)
        verdict = "/daemon/message_d"->text("player_you_will_very_likely", ({ }));
    else if (odds < 30)
        verdict = "/daemon/message_d"->text("player_you_will_probably_win", ({ }));
    else if (odds < 60)
        verdict = "/daemon/message_d"->text("player_it_could_go_either", ({ }));
    else if (odds < 90)
        verdict = "/daemon/message_d"->text("player_you_will_probably_lose", ({ }));
    else
        verdict = "/daemon/message_d"->text("player_you_would_almost_certainly", ({ }));
    mine = level;
    theirs = target->query_level();
    write("/daemon/message_d"->text("player_is_level_health", ({ capitalize(target->short()), (theirs > mine ? "/daemon/message_d"->text("player_tougher_than_you", ({ })) : theirs < mine ? "/daemon/message_d"->text("player_weaker_than_you", ({ })) : "/daemon/message_d"->text("player_about_your_level", ({ }))), theirs, target->query_hp(), target->query_max_hp() })) + "\n");
    "/daemon/message_d"->send(this_object(), "player_assess_odds", ({ verdict, odds }));
    // what it shrugs off and what hurts it
    foreach (string type in target->query_damage_types()) {
        int r = target->query_resist(type);
        if (r >= 50)
            write("/daemon/message_d"->text("player_it_barely_feels", ({ type })) + "\n");
        else if (r > 0)
            write("/daemon/message_d"->text("player_it_resists", ({ type })) + "\n");
        else if (r < 0)
            write("/daemon/message_d"->text("player_it_is_weak_to", ({ type })) + "\n");
    }
    return 1;
}

private int say_cmd(string arg) {
    if (hushed())
        return 1;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_say_what", ({  })) + "\n");
    write("/daemon/message_d"->text("player_you_say", ({ arg })) + "\n");
    say("/daemon/message_d"->text("player_says", ({ capitalize(name), arg })) + "\n");
    return 1;
}

private int tell_cmd(string arg) {
    string who, text;
    object target;
    if (hushed())
        return 1;
    if (arg && sscanf(arg, "%s %s", who, text) == 2)
        target = find_player(lower_case(who));
    if (target && target->query_invisible() && !is_wizard() && !"/daemon/mod_d"->is_staff(name))
        target = 0;
    if (!target)
        return notify_fail("/daemon/message_d"->text("player_tell_which_player_what", ({  })) + "\n");
    if (!interactive(target))
        return notify_fail("/daemon/message_d"->text("player_they_have_lost_their", ({  })) + "\n");
    if (target->ignores(name))
        return notify_fail("/daemon/message_d"->text("player_is_not_listening_to", ({ capitalize(target->query_name()) })) + "\n");
    "/daemon/message_d"->send(target, "player_tells_you", ({ capitalize(name), text }));
    target->set_reply_to(name);
    write("/daemon/message_d"->text("player_sent", ({  })) + "\n");
    return 1;
}

private int memory(string arg) {
    if (name != query_admin())
        return 0;
    write(memory_report());
    return 1;
}

private int who(string arg) {
    foreach (object ob in users())
        if (ob->short() && (!ob->query_invisible() || is_wizard() || "/daemon/mod_d"->is_staff(name)))
            write("  " + ("/daemon/system_d"->first("name_shown", ({ ob })) || capitalize(ob->query_name())) + (ob->query_invisible() ? "/daemon/message_d"->text("player_invisible", ({ })) : "") + "\n");
    return 1;
}

private int help(string arg) {
    write("/daemon/help_d"->help(this_object(), arg));
    return 1;
}

private int commands_cmd(string arg) {
    write("/daemon/help_d"->list_commands(this_object()));
    return 1;
}

// the tutorial's last gate (finished) or its 'skip' (not)
void tutorial_done(int finished) {
    object from = previous_object();
    if (!from || !from->query_prop("tutorial") || environment() != from)
        return;
    tutorial = 2;
    if (finished && !query_prop("tutorial_reward")) {
        set_prop("tutorial_reward", 1);
        // tutorial_reward in rules.txt
        if (receive_gold("/obj/rules"->tune("tutorial_reward", 20)))
            write("/daemon/message_d"->text("player_the_gatekeeper_tosses_you", ({ "/obj/rules"->tune("tutorial_reward", 20) })) + "\n");
        "/obj/chat"->announce("newbie", "/daemon/message_d"->text("world_arrived", ({ capitalize(name) })));
    }
    say("/daemon/message_d"->text("world_leaves", ({ capitalize(name) })) + "\n");
    move_object("/obj/rules"->query_race_start(query_race()));
    say("/daemon/message_d"->text("player_arrives_from_the_gate", ({ capitalize(name) })) + "\n");
    look(0);
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

// a short hint, once, for newer characters. 'hints off' silences them.
private void hint(string key, string text) {
    mapping seen = query_prop("hints_seen") || ([ ]);
    if (level > 6 || query_prop("hints") == "off" || seen[key])
        return;
    seen[key] = 1;
    set_prop("hints_seen", seen);
    "/daemon/message_d"->send(this_object(), "player_hint", ({ text }));
}

private int hints(string arg) {
    if (arg == "off" || arg == "on") {
        set_prop("hints", arg);
        write("/daemon/message_d"->text("player_hints_are", ({ arg })) + "\n");
    } else
        write("/daemon/message_d"->text("player_hints_are_use_hints_on", ({ (query_prop("hints") == "off" ? "off" : "on") })) + "\n");
    return 1;
}

// Logging out leaves everything on the floor. "keep" is for a session being taken over by a new
// login, which carries on with the same things.
private void log_out(int keep) {
    "/obj/party"->leave_party();
    say("/daemon/message_d"->text("player_leaves", ({ capitalize(name) })) + "\n");
    "/daemon/event_d"->emit("quit", environment(), this_object());
    foreach (object ob in all_inventory(this_object()))
        if (!keep || ob->query_unique())
            set_down(ob, "/obj/rules"->query_litter_minutes());
    save_me();
    foreach (object ob in all_inventory(this_object()))
        scrap(ob);
    destruct(this_object());
}

// logging someone out is for the game itself, never for a wizard's code
void leave() { if (trusted()) log_out(0); }
void hand_over() { if (trusted()) log_out(1); }

private int quit(string arg) {
    write("/daemon/message_d"->text("player_goodbye", ({  })) + "\n");
    leave();
    return 1;
}

// A player, connected or not. Monsters and skills go by this, so losing the line is no escape.
int is_player() { return 1; }
int query_gold() { return gold; }

private mapping pool_report() {
    mapping out = ([ ]);
    foreach (string id in "/daemon/pool_d"->query_others())
        out[id] = ([ "now": query_pool(id), "max": query_max_pool(id) ]);
    return out;
}

// health, mana and the room, for clients that draw bars and maps (Mudlet, see client/)
void gmcp_report() {
    object room = environment();
    string area;
    mapping exits = ([ ]);
    mapping out, info;
    mixed sq;
    if (!called_by_driver() || !room)
        return;
    gmcp("Char.Vitals", ([ "hp": hp < 0 ? 0 : hp, "maxhp": max_hp, "mana": mana, "maxmana": max_mana,
        "level": level, "xp": xp, "gold": gold, "pools": pool_report() ]));
    gmcp("Char.Status", ([ "state": fell_at ? "down" : attacker ? "fighting" : "ready", "pvp": query_prop("pvp") ? 1 : 0,
        "target": attacker && environment(attacker) == room ? attacker->short() : "",
        "target_pct": attacker && environment(attacker) == room && attacker->query_max_hp() > 0 ? attacker->query_hp() * 100 / attacker->query_max_hp() : 0,
        "cooldown_health": potion_wait("health"), "cooldown_mana": potion_wait("mana") ]));
    if (fell_at)
        return;
    out = room->query_exits();
    if (!out)
        return;
    foreach (string dir in keys(out))
        exits[dir] = room_id(out[dir]);
    if (sscanf(file_name(room), "/area/%s/%*s", area) < 1)
        area = "world";
    info = ([ "num": room_id(file_name(room)), "name": room->short(), "area": area, "exits": exits ]);
    sq = room->query_square();
    if (sq) {
        info["x"] = sq[0];
        info["y"] = sq[1];
        info["zone"] = room->query_prop("zone");
    }
    gmcp("Room.Info", info);
}

// a chat line, for clients that keep channels apart (Mudlet: Comm.Channel.Text)
void gmcp_channel(string channel, string from, string text) {
    if (previous_object() != find_object("/obj/chat"))
        return;
    gmcp("Comm.Channel.Text", ([ "channel": channel, "talker": from, "text": text, "at": time() ]));
}

// the connection dropped: stay in the world for a while
void net_dead() {
    int minutes = "/obj/rules"->query_link_dead_minutes();
    save_me();
    say("/daemon/message_d"->text("player_has_lost_their_connection", ({ capitalize(name) })) + "\n");
    call_out("link_expired", 60 * minutes);
}

void link_expired() {
    if (!interactive(this_object()))
        log_out(0);
}

// the login object has given this character a new connection
void reconnect() {
    if (!from_login())
        return;
    remove_call_out("link_expired");
    set_colour(!colour_off);
    say("/daemon/message_d"->text("player_is_back", ({ capitalize(name) })) + "\n");
    write("/daemon/message_d"->text("player_you_pick_up_where", ({  })) + "\n");
    look(0);
}

// ---------- levels and skills ----------

private void level_up() {
    while (has_levels() && level < "/obj/rules"->query_max_level() && xp >= "/obj/rules"->xp_for(level + 1)) {
        level += 1;
        set_stats();
        "/daemon/message_d"->send(this_object(), "player_level_up", ({ level }));
        "/daemon/event_d"->emit("level", environment(), this_object(), level);
        if (attr_points_left())
            tell_object(this_object(), "/daemon/message_d"->text("player_you_have_attribute_point_s", ({ attr_points_left() })) + "\n");
        hint("level", "/daemon/message_d"->text("player_score_shows_your_strength", ({ })));
    }
}

// called when something you helped to kill dies
void reward(int experience, int money, string kind) {
    int above;
    int most;
    int raid;
    // only the game's own monsters pay: never wizard code, nor a copy a wizard's code made
    if (!trusted() || !previous_object() || !living(previous_object()) || query_maker(previous_object()) != "root"
        || strsrch(file_name(previous_object()), "/wizards/") == 0)
        return;
    // weak monsters teach little, and nobody is carried up by a stronger friend
    above = level - previous_object()->query_level() - 3;
    if (above > 0)
        experience = experience * (above >= 5 ? 10 : 100 - above * 18) / 100;
    most = 2 * "/obj/rules"->xp_per_kill(level);
    // the raid boss is the one thing worth far more than the usual cap
    raid = "/daemon/world_event_d"->is_boss(previous_object());
    if (experience > most && !raid)
        experience = most;
    experience = experience * (100 + perk_plain("xp")) / 100;   // perks of kind "xp", in percent
    experience = "/daemon/event_d"->adjust("xp", experience, this_object());
    if (experience < 1)
        experience = 1;
    if (experience > xp_cap() - xp)
        experience = xp < xp_cap() ? xp_cap() - xp : 0;
    // no monster is worth more than this, whatever it claims
    if (!raid && money > 50 * "/obj/rules"->xp_per_kill(previous_object()->query_level()))
        money = 50 * "/obj/rules"->xp_per_kill(previous_object()->query_level());
    money = "/daemon/event_d"->adjust("gold", money, this_object());
    if (money < 0)
        money = 0;
    if (!has_levels())
        experience = 0;
    xp += experience;
    gold += money;
    if (experience)
        "/daemon/message_d"->send(this_object(), "player_gain_both", ({ experience, money }));
    else if (money)
        "/daemon/message_d"->send(this_object(), "player_gain_gold", ({ money }));
    foreach (string id in keys(quests)) {
        mapping q = quests[id];
        if (q["kind"] != kind)
            continue;
        q["have"] = q["have"] + 1;
        if (q["have"] < q["need"]) {
            "/daemon/message_d"->send(this_object(), "player_quest_progress", ({ id, q["have"], q["need"] }));
            continue;
        }
        xp += q["xp"];
        if (xp > xp_cap())
            xp = xp_cap();
        gold += q["gold"];
        done += ({ id });
        m_delete(quests, id);
        "/daemon/message_d"->send(this_object(), "player_quest_complete", ({ id, q["xp"], q["gold"] }));
        "/daemon/event_d"->emit("quest_done", environment(), this_object(), id);
    }
    level_up();
    set_heart_beat(1);
}

// ascension: the legacy daemon starts the player over
void restart_level() {
    if (!trusted())
        return;
    level = 1;
    xp = 0;
    set_stats();
}

// the administrator's "advance" command
void set_level(int n) {
    object boss = find_player(query_admin());
    // the administrator may also advance their own character
    if (previous_object() != boss && !(called_by_driver() && this_object() == boss))
        return;
    if (n <= level || n > "/obj/rules"->query_max_level())
        return;
    xp = "/obj/rules"->xp_for(n);
    level_up();
}

private int score_cmd(string arg) {
    string next = level < "/obj/rules"->query_max_level()
        ? "/daemon/message_d"->text("player_next_level_at", ({ "/obj/rules"->xp_for(level + 1) })) : "/daemon/message_d"->text("player_highest_level", ({ }));
    string *who = ({ });
    string title;
    if (has_races())
        who += ({ race_name() });
    foreach (string id in query_classes())
        who += ({ class_name(id) });
    if (has_classes() && !profession)
        who += ({ "adventurer" });
    title = implode(who, " ");
    if (has_levels())
        title = "/daemon/message_d"->text("player_level_experience", ({ level, (title == "" ? "" : " " + title), xp, next }));
    write("/daemon/message_d"->text("player_armour", ({ title == "" ? capitalize(name) : title, capitalize(pool_text(0)), query_armour(), "/daemon/money_d"->word(), "/daemon/money_d"->bare(gold) })) + "\n" + "/daemon/system_d"->text("score_lines", ({ this_object() })));
    return 1;
}

// the administrator can change anyone's class, their own included
void set_profession(string id) {
    object boss = find_player(query_admin());
    if (previous_object() != boss && !(called_by_driver() && this_object() == boss))
        return;
    id = class_id(id);
    if (!query_professions()[id])
        return;
    profession = id;
    ready = ([ ]);
    effects = ([ ]);
    set_stats();
    tell_object(this_object(), "/daemon/message_d"->text("player_you_are_now", ({ a_class(id) })) + "\n");
}

// ---------- armour ----------

// a reward, from a quest for instance; only the systems' own daemons may hand these out
void grant(int experience, int money) {
    if (!"/daemon/system_d"->is_system(previous_object()) || !trusted())
        return;
    // the most one reward may be: quest_xp_most and quest_gold_most in rules.txt
    if (experience > "/obj/rules"->tune("quest_xp_most", 500))
        experience = "/obj/rules"->tune("quest_xp_most", 500);
    if (money > "/obj/rules"->tune("quest_gold_most", 1000))
        money = "/obj/rules"->tune("quest_gold_most", 1000);
    experience = "/daemon/event_d"->adjust("xp", experience, this_object());
    money = "/daemon/event_d"->adjust("gold", money, this_object());
    if (experience > 0 && xp_cap() > xp)
        xp += experience > xp_cap() - xp ? xp_cap() - xp : experience;
    if (money > 0)
        gold += money;
    level_up();
}

private int time_cmd(string arg) {
    write("/daemon/message_d"->text("player_it_is", ({ "/daemon/time_d"->clock() })) + "\n");
    return 1;
}

