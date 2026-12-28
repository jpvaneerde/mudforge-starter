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
inherit "std/player/personal";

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

// What is kept on a player is the game's (quests, settings, what they have seen). A wizard's code may keep things there too, under
// names that begin with the wizard's own: set_prop("wanda_found_key", 1) for Wanda.
private int is_plugin(object ob) {
    string file = objectp(ob) && query_maker(ob) == "root" ? file_name(ob) : "";
    return (strsrch(file, "/systems/") == 0 || strsrch(file, "/game/systems/") == 0) && strsrch(file, "#") < 0;
}
private int may_keep(string prop) {
    foreach (string who in authors())
        if (strsrch(prop, who + "_") == 0)
            return 1;
    // a plugin's daemon looks for itself at what a wizard's code asks of it (a wizard's quest is kept with the others)
    return trusted() || is_plugin(previous_object());
}
// it is all kept in the player's save
private int is_small(string prop, mixed value) {
    int n;
    string mine = explode(prop, "_")[0] + "_";
    foreach (string name in keys(query_props()))
        if (name != prop && strsrch(name, mine) == 0)
            n += 1;
    return n < 50 && strlen(prop) <= 60 && strlen(to_string(value)) <= 1000;
}
void set_prop(string prop, mixed value) {
    if (!may_keep(prop))
        error("a wizard's code may only keep things on a player under a name of its own, such as " + authors()[0] + "_" + prop);
    if (sizeof(authors()) && !is_plugin(previous_object()) && !is_small(prop, value))
        error("a wizard's code may keep 50 things on a player, each of at most 1000 letters");
    ::set_prop(prop, value);
}
void remove_prop(string prop) {
    if (may_keep(prop))
        ::remove_prop(prop);
}

void load_save(mapping data) { }

// ----- who a player is -----
// A player is a thing in the world as well, but the name, the looks and the save are no business of a wizard's code, wherever it runs
private int is_mine() {
    if (!trusted())
        error("a wizard's code cannot change who a player is");
    return 1;
}
void set_short(string s) { if (is_mine()) ::set_short(s); }
void set_long(string s) { if (is_mine()) ::set_long(s); }
void set_ids(string *a) { if (is_mine()) ::set_ids(a); }
void set_placed(string path) { is_mine(); }
void set_unique() { is_mine(); }
void set_belongs(string room) { is_mine(); }
void set_rent(int n) { is_mine(); }
void set_use(string words, string what) { is_mine(); }
void lie(int seconds) { is_mine(); }
void rot() { is_mine(); }
// all that is kept about a player, the password's hash included
mapping query_save() { return trusted() ? ::query_save() : ([ ]); }

// staff who go unseen: is this one hidden from who?
int unseen_by(object who) { return this_object()->query_invisible() && who != this_object() && !"/daemon/message_d"->sees_unseen(who); }
// so nobody can look at them, fight, follow or bow to them by name either
int id(string s) { return this_player() && this_player()->is_player() && unseen_by(this_player()) ? 0 : ::id(s); }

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
string wrap_own;             // long lines: "on", "off", a width, or 0 for what the game does (wrap_text in rules.txt)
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

private void follow_names();
int load(string who) {
    if (!from_login())
        return 0;
    name = who;
    set_short(who);
    set_ids(({ who }));
    int found;
    if (catch(found = restore_object("/data/players/" + who))) {
        previous_object()->save_damaged(who);
        error("the save of " + who + " is damaged");
    }
    if (found)
        follow_names();
    return found;
}

// a name that this game has changed (see /daemon/renamed_d): the save takes the new one
private void follow_names() {
    object by = load_object("/daemon/renamed_d");
    profession = by->now("class", profession);
    race = by->now("race", race);
    discipline = by->now("discipline", discipline);
    also = by->listed("class", also);
    by->keyed("skill", ranks);
    by->keyed("skill", kept_waits);
    foreach (string room in keys(found_ways))
        if (by->place(room) != room) {
            found_ways[by->place(room)] = found_ways[room];
            m_delete(found_ways, room);
        }
    if (left_at)
        left_at = by->place(left_at);
    by->keyed("attribute", trained);
    by->keyed("pool", pool);
    by->keyed("quest", props["story"]);
    foreach (mixed *kept in ({ carried, locker }))
        foreach (mapping entry in kept)
            by->thing(entry);
}

// what this character has or is that is not in the game any more: the staff hears of it, and so does the player
private void tell_missing() {
    string *lost = map(broken, (: ($1["data"] || ([ ]))["short_desc"] || $1["path"] :));
    foreach (mapping entry in broken)
        "/daemon/renamed_d"->missing(name, entry["path"]);
    if (sizeof(lost))
        "/daemon/message_d"->send(this_object(), "player_things_missing", ({ implode(lost, ", ") }));
    if (profession && has_classes() && !query_professions()[profession]) {
        "/daemon/renamed_d"->missing(name, "the class " + profession);
        "/daemon/message_d"->send(this_object(), "player_class_missing", ({ }));
    }
    if (race && has_races() && !query_races()[race]) {
        "/daemon/renamed_d"->missing(name, "the race " + race);
        "/daemon/message_d"->send(this_object(), "player_race_missing", ({ }));
    }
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
        else if (query_maker(item) != "root")
            set_maker(item, "root");      // unpacked in a wizard's room, but not made there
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

// ----- what goes on after signing out, so that it is no way to be rid of it (keep_waits and keep_effects in rules.txt) -----
mapping kept_waits = ([ ]);      // skill : when it can be used again
mapping kept_potions = ([ ]);    // kind of potion : when the next may be drunk
mapping kept_effects = ([ ]);    // effect : ({ rounds left, strength })
string left_at;                  // the room we were in

private mapping not_over(mapping times) {
    mapping out = ([ ]);
    foreach (string what in keys(times))
        if (intp(times[what]) && times[what] > time())
            out[what] = times[what];
    return out;
}

// the room we signed out in, when it does not let go of us (asked now, not at every save)
private string held_in(string path) {
    if (!path || !"/obj/rules"->room_loads(path))
        return 0;
    return "/daemon/event_d"->may_in(load_object(path), "recall", this_object(), "/obj/rules"->query_race_start(query_race())) ? path : 0;
}

private void note_what_lasts() {
    if (!environment())
        return;
    left_at = fell_at || hp <= 0 || strsrch(file_name(environment()), "#") >= 0 ? 0 : file_name(environment());
    kept_waits = not_over(ready);
    kept_potions = not_over(potion_until);
    kept_effects = ([ ]);
    foreach (string what in keys(effects))
        if (!lent[what])
            kept_effects[what] = ({ effects[what][0], effects[what][1] });
}

private void take_up_what_lasts() {
    if ("/obj/rules"->tune_text("keep_waits", "on") != "off") {
        ready = not_over(kept_waits);
        potion_until = not_over(kept_potions);
    }
    // an effect goes on where it was: it does not begin again. Where the rule is off it ends here, as it should (see effect_words.txt)
    foreach (string what in keys(kept_effects))
        if ("/daemon/effect_d"->is_effect(what))
            effects[what] = kept_effects[what] + ({ 0 });
    if ("/obj/rules"->tune_text("keep_effects", "on") == "off")
        foreach (string gone in keys(effects))
            remove_effect(gone);
}

void save_me() {
    if (!trusted())
        return;
    if (!name || !password_hash)
        return;
    note_what_lasts();
    carried = broken + ({ });
    foreach (object ob in all_inventory(this_object()))
        if (!ob->query_unique())
            carried += ({ record(ob, 0) });
    save_object("/data/players/" + name);
    "/daemon/system_d"->collect("player_saved", ({ this_object() }));
}

// the same, and it is on the disk when this comes back (an error when that does not work)
void save_surely() {
    if (!trusted() || !name || !password_hash)
        return;
    save_me();
    save_now("/data/players/" + name);
}

void enter_game() {
    if (!from_login())
        return;
    string held = left_at;
    set_living_name(name);
    set_short(capitalize(name));
    set_ids(({ name }));
    broken = ({ });
    foreach (mapping entry in carried)
        if (!rebuild(entry, this_object()))
            broken += ({ entry });
    if (hp <= 0)
        hp = max_hp;
    fell_at = 0;
    take_up_what_lasts();
    use_colours();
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
        // a prison, a maze: whoever may not recall from a room comes back in it
        move_object(held_in(held) || "/obj/rules"->query_race_start(query_race()));
    }
    "/daemon/message_d"->say("player_arrives", ({ capitalize(name) }));
    write("/daemon/message_d"->text("player_type_help_for_commands", ({  })) + "\n");
    look(0);
    tell_missing();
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
// (a phone begins a line with a capital: it does not count)
string command_word(string typed) { typed = lower_case(typed); return "/daemon/message_d"->command_in(query_language(), typed) || "/daemon/command_d"->canonical(typed); }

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

// something has gone from one player to another, or to the floor where another may take it: whoever gave and whoever
// got it are saved together when the command is over, so a crash can't leave it with both
void passed_on() {
    if (trusted())
        save_soon();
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
        case 's': args += ({ arg ? low_first(arg) : 0 }); break;
        case 'l': args += ({ arg ? low_first(lower_case(arg)) : 0 }); break;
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
    string who, topic, *two;
    object npc;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_ask_whom_try_ask", ({  })) + "\n");
    two = "/daemon/message_d"->split(arg, "word_about") || ({ arg, 0 });
    who = two[0];
    topic = two[1];
    npc = present(who, environment());
    if (!npc || !living(npc) || npc->is_player() || !npc->query_topics())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_one", ({  })) + "\n");
    if (!topic) {
        string *list = npc->query_topics();
        write(capitalize(npc->short()) + (sizeof(list) ? "/daemon/message_d"->text("player_might_talk_about", ({ implode(list, ", ") })) + "\n" : "/daemon/message_d"->text("player_has_little_to_say", ({ })) + "\n"));
        return 1;
    }
    "/daemon/message_d"->say("player_talks_quietly_with", ({ capitalize(name), npc->short() }));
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
    arg = "/daemon/message_d"->after(arg, "word_to") || arg;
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
    "/daemon/message_d"->say("player_talks_quietly_with", ({ capitalize(name), npc->short() }));
    write(npc->talk(this_object()) || "/daemon/message_d"->text("monster_talk_over", ({ })) + "\n");
    return 1;
}

// pvp on / pvp off: whether other players who have it on may fight you
private int pvp(string arg) {
    if (arg == "on") {
        ::set_prop("pvp", 1);
        write("/daemon/message_d"->text("player_pvp_is_on_other", ({  })) + "\n");
    } else if (arg == "off") {
        if (query_pvp_until() > time())
            return notify_fail("/daemon/message_d"->text("player_you_are_in_a", ({  })) + "\n");
        ::remove_prop("pvp");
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
    string no = "/daemon/event_d"->may("say", this_object(), arg);
    if (no)
        return notify_fail(no);
    write("/daemon/message_d"->text("player_you_say", ({ arg })) + "\n");
    "/daemon/message_d"->say("player_says", ({ capitalize(name), arg }));
    "/daemon/event_d"->emit("say", environment(), this_object(), arg);
    return 1;
}

nosave private int answering;
private int tell_cmd(string arg) {
    string who, text;
    object target;
    if (hushed())
        return 1;
    if (arg && sscanf(arg, "%s %s", who, text) == 2)
        target = find_player(lower_case(who));
    // (an answer reaches staff who spoke to us, seen or not)
    if (target && target->unseen_by(this_object()) && !answering)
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
        ::set_prop("tutorial_reward", 1);
        // tutorial_reward in rules.txt
        if (receive_gold("/obj/rules"->tune("tutorial_reward", 20)))
            write("/daemon/message_d"->text("player_the_gatekeeper_tosses_you", ({ "/obj/rules"->tune("tutorial_reward", 20) })) + "\n");
        "/obj/chat"->announce("newbie", "/daemon/message_d"->text("world_arrived", ({ capitalize(name) })));
    }
    "/daemon/message_d"->say("world_leaves", ({ capitalize(name) }));
    move_object("/obj/rules"->query_race_start(query_race()));
    "/daemon/message_d"->say("player_arrives_from_the_gate", ({ capitalize(name) }));
    look(0);
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

// a short hint, once, for newer characters. 'hints off' silences them.
private void hint(string key, string text) {
    mapping seen = query_prop("hints_seen") || ([ ]);
    if (level > 6 || query_prop("hints") == "off" || seen[key])
        return;
    seen[key] = 1;
    ::set_prop("hints_seen", seen);
    "/daemon/message_d"->send(this_object(), "player_hint", ({ text }));
}

private int hints(string arg) {
    if (arg == "off" || arg == "on") {
        ::set_prop("hints", arg);
        write("/daemon/message_d"->text("player_hints_are", ({ arg })) + "\n");
    } else
        write("/daemon/message_d"->text("player_hints_are_use_hints_on", ({ (query_prop("hints") == "off" ? "off" : "on") })) + "\n");
    return 1;
}

// the class as its name is shown
string class_shown() { return class_name(query_profession()); }

// What quitting leaves behind: quit_drop in rules.txt is all, carried (what is worn or wielded stays yours) or none.
// Unique things always stay in the world.
private object *left_behind() {
    string rule = "/obj/rules"->tune_text("quit_drop", "all");
    object *out = ({ });
    foreach (object ob in all_inventory(this_object()))
        if (ob->query_unique() || rule != "none" && (rule != "carried" || !is_equipped(ob)))
            out += ({ ob });
    return out;
}

int leaves_things() { return sizeof(left_behind()) > 0; }

// "keep" is for a session being taken over by a new login, which carries on with the same things.
nosave private int at_any_cost;
private void log_out(int keep) {
    object *behind = keep ? filter_array(all_inventory(this_object()), (: $1->query_unique() :)) : left_behind();
    "/obj/party"->leave_party();
    "/daemon/message_d"->say("player_leaves", ({ capitalize(name) }));
    "/daemon/event_d"->emit("quit", environment(), this_object());
    foreach (object ob in behind)
        set_down(ob, "/obj/rules"->query_litter_minutes());
    // "quit anyway" goes also when it cannot be saved
    if (at_any_cost) {
        string err = catch(save_surely());
        if (err)
            "/daemon/admin_d"->caught("data.log", name + " left without being saved: " + err);
    } else
        save_surely();
    foreach (object ob in all_inventory(this_object()))
        scrap(ob);
    destruct(this_object());
}

// logging someone out is for the game itself, never for a wizard's code
void leave() { if (trusted()) log_out(0); }
void hand_over() { if (trusted()) log_out(1); }

nosave int warned_at;       // when 'quit' last said what would be left behind

private int quit(string arg) {
    object *behind = left_behind();
    string no;
    if (arg)
        arg = lower_case(arg);
    // a full disk, say: better to stay than to lose it
    if (catch(save_surely()) && arg != "anyway") {
        write("/daemon/message_d"->text("player_quit_not_saved", ({ })) + "\n");
        return 1;
    }
    if (in_fight() && "/obj/rules"->tune_text("quit_in_fight", "off") != "on") {
        write("/daemon/message_d"->text("player_quit_fighting", ({ })) + "\n");
        return 1;
    }
    if ((no = "/daemon/event_d"->may("quit", this_object()))) {
        write(no);
        return 1;
    }
    // first say what it costs (quit_warning in rules.txt); the second time they mean it
    if (sizeof(behind) && arg != "anyway" && time() - warned_at > 60 && "/obj/rules"->tune_text("quit_warning", "on") != "off") {
        string *names = map(behind, (: $1->short() :));
        if (sizeof(names) > 5)
            names = names[0..4] + ({ "/daemon/message_d"->text("player_quit_and_more", ({ sizeof(behind) - 5 })) });
        warned_at = time();
        write("/daemon/message_d"->text("player_quit_leaves", ({ implode(names, ", "), "/obj/rules"->query_litter_minutes(), "/daemon/config_d"->feature("lockers") ? "/daemon/message_d"->text("player_quit_store", ({ })) : "" })) + "\n");
        return 1;
    }
    write("/daemon/message_d"->text("player_goodbye", ({  })) + "\n");
    at_any_cost = arg == "anyway";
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
        "level": level, "xp": xp, "gold": gold, "purse": "/daemon/money_d"->text(gold), "pools": pool_report() ]));
    gmcp("Char.Status", ([ "state": fell_at ? "down" : attacker ? "fighting" : "ready", "pvp": query_prop("pvp") ? 1 : 0,
        "target": attacker && environment(attacker) == room ? attacker->short() : "",
        "target_pct": attacker && environment(attacker) == room && attacker->query_max_hp() > 0 ? attacker->query_hp() * 100 / attacker->query_max_hp() : 0,
        "cooldown_health": potion_wait("health"), "cooldown_mana": potion_wait("mana") ]));
    if (fell_at)
        return;
    out = room->exits_for(this_object());
    if (!out)
        return;
    foreach (string dir in keys(out))
        exits[dir] = room_id(out[dir]);
    area = "/daemon/config_d"->area_of(file_name(room)) || "world";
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
    "/daemon/message_d"->say("player_has_lost_their_connection", ({ capitalize(name) }));
    call_out("link_expired", 60 * minutes);
    "/daemon/event_d"->emit("link_lost", environment(), this_object());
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
    use_colours();
    "/daemon/message_d"->say("player_is_back", ({ capitalize(name) }));
    write("/daemon/message_d"->text("player_you_pick_up_where", ({  })) + "\n");
    "/daemon/event_d"->emit("link_back", environment(), this_object());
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
            "/daemon/message_d"->send(this_object(), "player_you_have_attribute_point_s", ({ attr_points_left() }));
        hint("level", "/daemon/message_d"->text("player_score_shows_your_strength", ({ })));
    }
}

// called when something you helped to kill dies
void reward(int experience, int money, string kind) {
    int above;
    int most;
    int raid;
    int worth;
    // only the game's own monsters pay: never wizard code, nor a copy a wizard's code made
    if (!trusted() || !previous_object() || !living(previous_object()) || query_maker(previous_object()) != "root"
        || strsrch(file_name(previous_object()), "/wizards/") == 0)
        return;
    // weak monsters teach little, and nobody is carried up by a stronger friend
    worth = experience;
    above = level - previous_object()->query_level() - 3;
    above = above > 0 ? max(100 - above * 18, 10) : 100;
    experience = experience * max("/obj/rules"->formula("weak_xp_percent", ([ "level": level, "t_level": previous_object()->query_level() ]), above), 0) / 100;
    most = "/obj/rules"->tune("kill_xp_most", 2) * "/obj/rules"->xp_per_kill(level);
    // the raid boss is the one thing worth far more than the usual cap
    raid = "/daemon/world_event_d"->is_boss(previous_object());
    if (experience > most && !raid)
        experience = most;
    experience = experience * (100 + perk_plain("xp")) / 100;   // perks of kind "xp", in percent
    experience = "/daemon/event_d"->adjust("xp", experience, this_object());
    // little is still something, but what is worth nothing teaches nothing
    if (experience < 1)
        experience = worth > 0 ? 1 : 0;
    if (experience > xp_cap() - xp)
        experience = xp < xp_cap() ? xp_cap() - xp : 0;
    // no monster is worth more than this, whatever it claims
    if (!raid && money > "/obj/rules"->tune("kill_gold_most", 50) * "/obj/rules"->xp_per_kill(previous_object()->query_level()))
        money = "/obj/rules"->tune("kill_gold_most", 50) * "/obj/rules"->xp_per_kill(previous_object()->query_level());
    money = "/daemon/event_d"->adjust("gold", money, this_object());
    if (money < 0)
        money = 0;
    if (!has_levels())
        experience = 0;
    xp += experience;
    gold += money;
    if (experience)
        "/daemon/message_d"->send(this_object(), money ? "player_gain_both" : "player_gain_xp", ({ experience, money }));
    else if (money)
        "/daemon/message_d"->send(this_object(), "player_gain_gold", ({ money }));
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
    // straight there: one step, not one for each level on the way
    level = n - 1;
    xp = max(xp, "/obj/rules"->xp_for(n));
    level_up();
}

// parts of the score (see /etc/score.txt)
string next_level_text() {
    return level < "/obj/rules"->query_max_level()
        ? "/daemon/message_d"->text("player_next_level_at", ({ "/obj/rules"->xp_for(level + 1) })) : "/daemon/message_d"->text("player_highest_level", ({ }));
}
string people_and_class() {
    string *who = ({ });
    if (has_races())
        who += ({ race_name() });
    foreach (string id in query_classes())
        who += ({ class_name(id) });
    if (has_classes() && !profession)
        who += ({ "/daemon/message_d"->text("word_adventurer", ({ })) });
    return implode(who - ({ "" }), " ");
}
string score_title() {
    string title = people_and_class();
    if (has_levels())
        return "/daemon/message_d"->text("player_level_experience", ({ level, (title == "" ? "" : " " + title), xp, next_level_text() }));
    return title == "" ? capitalize(name) : title;
}

// what someone sees who looks at a player: their own words, if they have written any
string long() { return query_description() ? query_description() + "\n" : long_desc; }

// the administrator can change anyone's class, their own included
int set_profession(string id) {
    object boss = find_player(query_admin());
    if (previous_object() != boss && !(called_by_driver() && this_object() == boss))
        return 0;
    id = class_id(id);
    if (!query_professions()[id])
        return 0;
    profession = id;
    ready = ([ ]);
    effects = ([ ]);
    set_stats();
    "/daemon/message_d"->send(this_object(), "player_you_are_now", ({ a_class(id) }));
    return 1;
}
// and their people
int set_people(string id) {
    object boss = find_player(query_admin());
    if (previous_object() != boss && !(called_by_driver() && this_object() == boss))
        return 0;
    id = class_id(id);
    if (!query_races()[id])
        return 0;
    race = id;
    set_stats();
    "/daemon/message_d"->send(this_object(), "player_your_people_are", ({ race_name() }));
    return 1;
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

