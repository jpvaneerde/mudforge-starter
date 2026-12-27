// Set the fields below in create() to shape a monster; call living::create() first.
inherit "std/skills";

string kind = "monster";    // what quests count
int xp_value = 5;
int gold_value;
int aggressive;             // attacks players on sight
void set_aggressive(int a) { aggressive = a; }
int flee_below;             // runs away at this much health
int wander_every;           // seconds between moves
string *roam = ({ });       // rooms it may wander to
string pack;                // monsters of one pack help each other
mapping loot = ([ ]);       // item path : percent chance
int gear_drop = 30;         // percent chance that each thing it wears or wields is left behind
nosave object lost;         // weapon knocked out of its hands
string aggro;               // 0 follows /obj/rules; see there for the choices, or "off"
int switch_margin;          // 0 follows /obj/rules
nosave mapping threat = ([ ]);  // player name : points
nosave int forced;          // rounds left of being taunted
nosave mapping mods = ([ ]);    // field : whole number, or a formula in a string; see set_mod
nosave mapping base;        // what the monster was before its modifiers
nosave int damage_pct = 100;
nosave int engaged;
nosave object home;

// ----- states -----
// A monster is always in one state. Built in: "idle" (the old behaviour), "sleep" (ignores
// everyone until hurt, or woken by chance when a player arrives), "guard" (stays put and steps in
// when a player attacks anyone), "patrol" (walks the rooms of its route, one per wander_every
// seconds) and "flee". Add your own with functions enter_<state>(), do_<state>() (every few seconds while it lasts),
// leave_<state>() and, for conditions, cond_<name>(value). A state or a condition that any monster may use goes in
// /etc/behaviours.txt instead ("follow", "hunt" and "beg" are there). Move between states with set_state() or add_transition().
string state = "idle";
nosave string resume;       // where to go back to after fleeing
int wake_chance = 25;       // percent chance a player arriving wakes a sleeper
string wake_state = "idle";
string *route = ({ });
nosave int route_at;
nosave mixed *rules = ({ });
nosave int thinking;

string query_state() { return state; }
void set_route(string *rooms) { route = rooms; }

void set_state(string next) {
    string was = state;
    if (next == was)
        return;
    if (function_exists("leave_" + was))
        call_other(this_object(), "leave_" + was);
    state = next;
    if (next == "sleep") {
        attacker = 0;
        if (environment())
            "/daemon/message_d"->send_room(environment(), "monster_falls_asleep", ({ capitalize(short()) }), this_object());
    }
    if (was == "sleep" && environment())
        "/daemon/message_d"->send_room(environment(), "monster_wakes_up", ({ capitalize(short()) }), this_object());
    if (function_exists("enter_" + next))
        call_other(this_object(), "enter_" + next);
    // a state with something to do while it lasts needs the clock
    if (!thinking && (function_exists("do_" + next) || "/daemon/behaviour_d"->has("state", next))) {
        thinking = 1;
        call_out("think", 5);
    }
}

private void walk(string path, string leaves, string arrives);

private int test(string condition, int value) {
    int percent = max_hp ? hp * 100 / max_hp : 100;
    int players;
    if (condition == "hurt")
        return percent < value;
    if (condition == "rested")
        return percent >= value;
    if (condition == "enemy")
        return attacker && environment(attacker) == environment();
    if (condition == "calm")
        return !attacker || environment(attacker) != environment();
    if ("/daemon/time_d"->is_phase(condition))
        return "/daemon/time_d"->query_phase() == condition;
    if (condition == "player_near" || condition == "alone") {
        foreach (object ob in all_inventory(environment()))
            if (ob->is_player())
                players++;
        return condition == "player_near" ? players > 0 : players == 0;
    }
    if (function_exists("cond_" + condition))
        return call_other(this_object(), "cond_" + condition, value);
    return "/daemon/behaviour_d"->run("condition", condition, this_object(), value);
}

private void think() {
    call_out("think", 5);
    if (!environment() || hp <= 0)
        return;
    foreach (mixed *rule in rules)
        if ((rule[0] == "*" || rule[0] == state) && test(rule[2], rule[3])) {
            set_state(rule[1]);
            return;
        }
    if (function_exists("do_" + state))
        call_other(this_object(), "do_" + state);
    else
        "/daemon/behaviour_d"->run("state", state, this_object(), 0);
}

// for the states of /etc/behaviours.txt: walk to a neighbouring room, with the words for it
void go_to(string path) {
    if (environment() && !attacker && (trusted() || "/daemon/behaviour_d"->at_home(this_object()) && strsrch(path, "/wizards/") == 0))
        walk(path, "/daemon/message_d"->text("monster_wanders_off", ({ })), "/daemon/message_d"->text("monster_wanders_in", ({ })));
}

// add_transition("idle", "sleep", "night"): from state ("*" for any), to state, condition, number
void add_transition(string from, string to, string condition, int value) {
    rules += ({ ({ from, to, condition, value }) });
    if (!thinking) {
        thinking = 1;
        call_out("think", 5);
    }
}

string query_pack() { return pack; }
string query_kind() { return kind; }

// ----- modifiers: this monster, stronger or weaker than the game's scale makes it -----
// Call these at the end of create(), after setup() and any hand-set values.
//   set_mod("level", 2)          two levels above its scaled level (health, pay and skills follow)
//   set_mod("hp", 120)           120 percent of the health its level gives (100 is normal)
//   set_mod("damage", 80)        hits for 80 percent (0: it never strikes back)
//   set_mod("xp", 150)           pays 150 percent experience
//   set_mod("gold", 50)          pays half the gold
// A value may also be a formula, worked out when a player first fights it, from who that is:
//   set_mod("hp", "100 + plevel * 2")        set_mod("level", "(plevel - level) / 2")
// Names: level (its own, before modifiers), plevel (the player's level), pxp (the player's total experience),
// players (players in the room), maxlevel. Functions: min, max, abs, floor, sqrt. See /daemon/formula_d.
void retune(object who);
void set_mod(string field, mixed value) {
    if (member(({ "level", "hp", "damage", "xp", "gold" }), field) < 0)
        return;
    if (!intp(value) && !stringp(value))
        return;
    mods[field] = value;
    retune(0);
}
mapping query_mods() { return mods + ([ ]); }
int query_damage_pct() { return damage_pct; }

private int worked(mixed value, mapping vars, int neutral, int low, int high) {
    int n = neutral;
    if (intp(value))
        n = value;
    else if (vars)
        n = "/daemon/formula_d"->calc(value, vars);
    return n < low ? low : n > high ? high : n;
}

// work the modifiers out again, for this player (or for nobody: formulas then stay neutral)
void retune(object who) {
    mapping vars = 0;
    int newlevel, fraction, here;
    int rank = "/obj/rules"->query_max_level();
    int top = max(99, rank + "/obj/rules"->tune("build_mob_level_over", 5));
    if (!sizeof(mods))
        return;
    if (!base)
        base = ([ "level": level, "hp": max_hp, "xp": xp_value, "gold": gold_value ]);
    if (who) {
        foreach (object ob in all_inventory(environment()))
            if (living(ob) && ob->is_player())
                here++;
        vars = ([ "level": base["level"], "plevel": who->query_level(), "pxp": who->query_xp(), "players": here, "maxlevel": rank ]);
    }
    fraction = max_hp ? hp * 1000 / max_hp : 1000;
    newlevel = base["level"] + worked(mods["level"], vars, 0, -max(50, rank), max(50, rank));
    newlevel = newlevel < 1 ? 1 : newlevel > top ? top : newlevel;
    level = newlevel;
    max_hp = base["hp"] * "/obj/rules"->monster_health(newlevel) / "/obj/rules"->monster_health(base["level"]) * worked(mods["hp"], vars, 100, 10, 1000) / 100;
    max_hp = max_hp < 1 ? 1 : max_hp;
    hp = max_hp * fraction / 1000;
    hp = hp < 1 ? 1 : hp;
    xp_value = base["xp"] * "/obj/rules"->xp_per_kill(newlevel) / "/obj/rules"->xp_per_kill(base["level"]) * worked(mods["xp"], vars, 100, 0, 500) / 100;
    gold_value = base["gold"] * newlevel / base["level"] * worked(mods["gold"], vars, 100, 0, 500) / 100;
    damage_pct = worked(mods["damage"], vars, 100, 0, 1000);
}

// damage the monster's blows do, after its modifier
int strike_damage() {
    int damage = ::strike_damage();
    return damage_pct == 100 ? damage : damage_pct < 1 ? 0 : max(damage * damage_pct / 100, 1);
}
int query_xp_value() { return xp_value; }
int query_gold_value() { return gold_value; }

// Use these in create(), after setting level.
void train(string id) {
    mixed stats;
    id = class_id(id);
    stats = query_professions()[id];
    if (!stats)
        return;
    profession = id;
    max_mana = stats[2] + (level - 1) * stats[3];
    mana = max_mana;
}

void arm(string path) {
    object item = clone_object(path);
    move_object(item, this_object());
    weapon = item;
}

void dress(string path) {
    object item = clone_object(path);
    move_object(item, this_object());
    worn[item->query_slot()] = item;
}

string long() {
    string text = long_desc;
    if (profession)
        text += "/daemon/message_d"->text("monster_it_fights_like_a", ({ class_name(profession) })) + "\n";
    if (weapon && environment(weapon) == this_object())
        text += "/daemon/message_d"->text("monster_it_wields", ({ weapon->short() })) + "\n";
    foreach (string slot in keys(worn))
        if (objectp(worn[slot]))
            text += "/daemon/message_d"->text("monster_it_wears", ({ worn[slot]->short() })) + "\n";
    return text;
}

void disarmed() {
    if (!weapon || environment(weapon) != this_object())
        return;
    lost = weapon;
    weapon = 0;
    move_object(lost, environment());
    "/daemon/message_d"->send_room(environment(), "monster_loses_which_clatters_to", ({ capitalize(short()), lost->short() }));
}

// picks its weapon up again if nobody has taken it
void heart_beat() {
    if (lost && !has_effect_kind("no_weapon") && hp > 0 && environment(lost) == environment()) {
        move_object(lost, this_object());
        weapon = lost;
        lost = 0;
        "/daemon/message_d"->send_room(environment(), "monster_snatches_up", ({ capitalize(short()), weapon->short() }));
    }
    if (hp > 0 && environment())
        choose_target();
    ::heart_beat();
    if (state == "flee" && hp * 100 >= max_hp * "/obj/rules"->tune("flee_back_percent", 60))
        set_state(resume ? resume : "idle");
    // a rested monster lets bygones be bygones
    if (this_object() && !attacker && hp >= max_hp) {
        threat = ([ ]);
        engaged = 0;
    }
}
void set_home(object room) {
    home = room;
    if (wander_every)
        call_out("wander", wander_every);
}

// ---------- talk ----------
// add_topic("work|job", "I mend roofs.")        several words may lead to one answer
// add_topic("favour", "@favour_talk")            "@name" calls that function with the asker
// set_topic_default("He shrugs.")                 for what no topic matches
nosave mapping topics = ([ ]);
nosave string topic_default;

void add_topic(string words, string reply) {
    foreach (string word in explode(lower_case(words), "|"))
        topics[word] = reply;
}
void set_topic_default(string reply) { topic_default = reply; }

// a monster that gives a quest when asked about work (set_quest("quest_id"); see /systems/quests/quest_d)
nosave string quest_id;
void set_quest(string id) {
    quest_id = id;
    add_topic("work|job|jobs|quest|quests|help|task|trouble", "@quest_talk");
}
// the quests it gives
string *query_work() { return quest_id ? ({ quest_id }) : ({ }); }
string quest_talk(object who) {
    string state = "/daemon/system_d"->first("query_state", ({ who, quest_id }));
    if (state == "active")
        return "/daemon/message_d"->text("monster_finish_what_i_asked", ({ }));
    if (state == "done")
        return "/daemon/message_d"->text("monster_you_have_done_all", ({ }));
    if (!"/daemon/system_d"->first("start", ({ who, quest_id })))
        return "/daemon/message_d"->text("monster_i_have_work_but", ({ }));
    return "/daemon/message_d"->text("monster_since_you_ask_yes", ({ }));
}

// ----- conversations with choices ('talk <who>', then 'talk <number>') -----
// add_talk("start", "What brings you here?");                  what is said at a point of the conversation; it begins at "start"
// add_choice("start", "I look for work.", "work", 0, 0);      from there: what the player may say, where that leads ("end": it is over),
//                                                               what it needs, and what it does
// needs (all of them, ; between):  level 5   item coin   quest <id> none|active|done   prop <name>   gold 20   @function (1 if so)
// does (; between):  quest <id> (start it)   step <id> (finish its manual step)   give <item path>   take <word>   pay 20   prop <name>   @function
// Functions are called in this monster with the player. The same may be written in a file and read with load_talk(path):
//   [start] What brings you here?
//   - I look for work. -> work | level 2 | prop met_guard
nosave mapping talk_text = ([ ]);
nosave mapping talk_choices = ([ ]);
nosave mapping talking = ([ ]);     // player : where they are in it

void add_talk(string node, string text) { talk_text[node] = text; }
varargs void add_choice(string node, string words, string next, string need, string act) {
    talk_choices[node] = (talk_choices[node] || ({ })) + ({ ({ words, next, need || "", act || "" }) });
}
void load_talk(string path) {
    string node = "start";
    foreach (string line in explode(read_file(path) || "", "\n")) {
        string a, b;
        if (sscanf(line, "[%s] %s", a, b) == 2) {
            node = a;
            add_talk(node, b);
        } else if (sscanf(line, "- %s -> %s", a, b) == 2) {
            string *bits = explode(b, "|");
            add_choice(node, a, trim(bits[0]), sizeof(bits) > 1 ? trim(bits[1]) : "", sizeof(bits) > 2 ? trim(bits[2]) : "");
        }
    }
}
int can_talk() { return sizeof(talk_text) > 0; }

private mixed *open_choices(object who, string node) {
    mixed *out = ({ });
    foreach (mixed *c in talk_choices[node] || ({ }))
        if ("/daemon/behaviour_d"->talk_needs(this_object(), who, c[2]))
            out += ({ c });
    return out;
}

private string talk_page(object who, string node) {
    string out = "/daemon/message_d"->text("monster_says", ({ capitalize(short()), talk_text[node] })) + "\n";
    mixed *open = open_choices(who, node);
    int n = 0;
    foreach (mixed *c in open) {
        n += 1;
        out += "/daemon/message_d"->text("monster_choice", ({ n, c[0] })) + "\n";
    }
    if (sizeof(open))
        talking[who->query_name()] = node;
    else
        map_delete(talking, who->query_name());
    return out;
}

// a wizard's monster talks too; what its lines would do (give, pay, quests) is not done (behaviour_d)
private int may_talk() { return trusted() || "/daemon/event_d"->is_wizards(this_object()); }
string talk(object who) { return may_talk() && talk_text["start"] ? talk_page(who, "start") : 0; }

// the player picks a line of the page before; 0 when they are not talking
string talk_choose(object who, int n) {
    string node = may_talk() ? talking[who->query_name()] : 0;
    mixed *open;
    if (!node)
        return 0;
    open = open_choices(who, node);
    if (n < 1 || n > sizeof(open))
        return talk_page(who, node);
    "/daemon/behaviour_d"->talk_does(this_object(), who, open[n - 1][3]);
    "/daemon/event_d"->emit("ask", environment(), who, this_object(), open[n - 1][1]);
    if (!this_object() || !talk_text[open[n - 1][1]]) {
        map_delete(talking, who->query_name());
        return "/daemon/message_d"->text("monster_talk_over", ({ })) + "\n";
    }
    return talk_page(who, open[n - 1][1]);
}
int query_talking(object who) { return member(talking, who->query_name()); }

string *query_topics() {
    string *shown = ({ });
    foreach (string word in sort_array(keys(topics), 1))
        shown += ({ word });
    return shown;
}

// what the monster says to someone who asks about a thing
string answer(object who, string topic) {
    string reply;
    int busy;
    topic = topic ? simplify(topic) : "";
    reply = topics[topic];
    if (!reply)
        foreach (string word in keys(topics))
            if (!reply && strlen(topic) >= 3 && strsrch(word, topic) >= 0)
                reply = topics[word];
    // a person who talks will point the way to a place (not wild beasts, which have no topics)
    if (!reply && sizeof(topics) && strlen(topic) >= 3) {
        reply = "/daemon/qol_d"->directions_from(environment(), topic);
        if (reply)
            return "/daemon/message_d"->text("monster_says", ({ capitalize(short()), reply }));
    }
    if (!reply)
        reply = topic_default;
    if (!reply)
        return "/daemon/message_d"->text("monster_has_nothing_to_say", ({ capitalize(short()) }));
    // someone who comes back about work: that may be the last step of it, and then the answer is another one
    foreach (string id in query_work())
        if ("/daemon/system_d"->first("query_state", ({ who, id })) == "active")
            busy = 1;
    if (busy)
        "/daemon/event_d"->emit("ask", environment(), who, this_object(), topic);
    if (reply[0] == '@')
        reply = call_other(this_object(), reply[1..], who);
    if (!busy)
        "/daemon/event_d"->emit("ask", environment(), who, this_object(), topic);
    return reply;
}

void init() {
    if (aggressive && this_player()->is_player() && !this_player()->query_invisible())
        call_out("pounce", 2, this_player());
}

void pounce(object who) {
    if (state == "sleep")
        return;
    if (objectp(who) && who->is_player() && "/daemon/system_d"->first("spares", ({ who, kind }))) {
        "/daemon/message_d"->send(who, "monster_knows_you_for_a", ({ capitalize(short()) }));
        return;
    }
    // in fog, outdoors, a creature often loses sight of you before it strikes
    if (objectp(who) && environment() && environment()->query_prop("outdoors") && "/daemon/time_d"->weather_is("hides") && random(100) < "/obj/rules"->tune("weather_hides_percent", 40))
        return;
    if (objectp(who) && !peaceful() && environment(who) == environment() && !attacker && !who->has_effect_kind("hidden") && who->query_hp() > 0) {
        "/daemon/message_d"->send(who, "monster_attacks_you", ({ capitalize(short()) }));
        attack(who);
    }
}

private void walk(string path, string leaves, string arrives) {
    object from = environment();
    load_object(path);      // a room that does not work says so here: nobody sees it leave and stay
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    tell_room(environment(), capitalize(short()) + " " + leaves + ".\n", this_object());
    move_object(path);
    tell_room(environment(), capitalize(short()) + " " + arrives + ".\n", this_object());
    "/daemon/event_d"->emit("enter", environment(), this_object(), from);
}

// heard from the event bus: someone arrived in this room
void on_enter(object who, object from) {
    if (who != this_object() && state == "sleep" && who->is_player() && random(100) < wake_chance)
        set_state(wake_state);
}

// a guard breaks up fights
void on_hit(object who, object target, int damage) {
    if (state == "guard" && who && who != this_object() && who->is_player() && target != this_object() &&
        !attacker && hp > 0 && environment(who) == environment()) {
        "/daemon/message_d"->send_room(environment(), "monster_steps_in", ({ capitalize(short()) }), this_object());
        attack(who);
    }
}

void wander() {
    mapping exits;
    string *open = ({ });
    call_out("wander", wander_every);
    if (!environment() || attacker && environment(attacker) == environment())
        return;
    if (state == "sleep" || state == "guard" || state == "flee" || "/daemon/behaviour_d"->has("state", state))
        return;
    if (state == "patrol") {
        if (sizeof(route)) {
            route_at = (route_at + 1) % sizeof(route);
            walk(route[route_at], "/daemon/message_d"->text("monster_walks_off", ({ })), "/daemon/message_d"->text("monster_walks_in", ({ })));
        }
        return;
    }
    exits = environment()->query_exits();
    foreach (string dir in keys(exits))
        if (member(roam, exits[dir]) >= 0 && !environment()->door_shut(dir))
            open += ({ exits[dir] });
    if (sizeof(open))
        walk(open[random(sizeof(open))], "/daemon/message_d"->text("monster_wanders_off", ({ })), "/daemon/message_d"->text("monster_wanders_in", ({ })));
}

void hurt(object from) {
    string way;
    if (!environment() || !from || !living(from))
        return;
    if (state == "sleep")
        set_state(wake_state);
    if (pack)
        foreach (object friend in all_inventory(environment()))
            if (friend != this_object() && friend->query_pack() == pack && !friend->query_attacker()) {
                "/daemon/message_d"->send_room(environment(), "monster_joins_the_fight", ({ capitalize(friend->short()) }));
                friend->attack(from);
            }
    if (flee_below && hp <= flee_below) {
        way = environment()->way_out(this_object());
        if (way) {
            if (state != "flee") {
                resume = state;
                set_state("flee");
            }
            attacker = 0;
            walk(environment()->query_exit(way), "/daemon/message_d"->text("monster_flees", ({ })), "/daemon/message_d"->text("monster_limps_in", ({ })));
        }
    }
}

string query_aggro() { return aggro ? aggro : "/obj/rules"->query_aggro(); }
mapping query_threat() { return threat; }
int query_margin() { return switch_margin ? switch_margin : "/obj/rules"->query_switch_margin(); }

// change one living monster; "default" goes back to the rules
void set_aggro(string mode) {
    if (mode == "default")
        aggro = 0;
    else if (member(({ "threat", "first", "weakest", "random", "off" }), mode) >= 0)
        aggro = mode;
    else
        return;
    forced = 0;
    if (mode == "off")
        threat = ([ ]);
}

private void add_threat(object who, int points) {
    string id;
    if (!who || !who->is_player() || query_aggro() == "off")
        return;
    id = who->query_name();
    points = points * "/obj/rules"->query_class_threat(who->query_profession()) / 100;
    threat[id] = threat[id] + (points > 0 ? points : 1);
}

void attack(object target) {
    // modifiers that depend on the player are worked out once, when a fight starts
    if (!engaged && target && target->is_player() && sizeof(mods)) {
        engaged = 1;
        retune(target);
    }
    ::attack(target);
    // where fights go by turns, whoever starts one has the first
    if (turns_on() && target && target->is_player() && !target->in_fight() && find_call_out("opening") < 0)
        call_out("opening", 0);
    if (target && target->is_player() && query_aggro() != "off" && !threat[target->query_name()])
        threat[target->query_name()] = 1;
}

void opening() {
    object foe = attacker;
    if (!in_fight() || foe->in_fight())
        return;
    act_now(0);
    if (objectp(foe))
        foe->turn_waits();
}

void noticed(object from, int damage) {
    add_threat(from, damage * "/obj/rules"->query_damage_threat() / 100);
}

// someone healed or protected a player we are fighting
void supported(object by, int amount) {
    credit(by);
    add_threat(by, amount * "/obj/rules"->query_heal_threat() / 100);
}

private void turn_on(object who) {
    if (who == attacker)
        return;
    if (attacker && environment(attacker) == environment())
        "/daemon/message_d"->send_room(environment(), "monster_turns_on", ({ capitalize(short()), capitalize(who->query_name()) }), this_object());
    attacker = who;
}

// calmed or sent to sleep: forgets whoever did it until they strike again
void calmed(object by) {
    if (!by)
        return;
    threat[by->query_name()] = 0;
    if (attacker == by)
        attacker = 0;
}

// taunted into attacking someone else
void taunted(object by) {
    int top;
    credit(by);
    if (query_aggro() == "off") {
        // still joins the fight if idle, but cannot be pulled off a target
        if (!attacker || environment(attacker) != environment())
            attack(by);
        else
            "/daemon/message_d"->send_room(environment(), "monster_ignores_the_taunt", ({ capitalize(short()) }), this_object());
        return;
    }
    foreach (string id in keys(threat))
        if (threat[id] > top)
            top = threat[id];
    threat[by->query_name()] = top + top * "/obj/rules"->query_taunt_bonus() / 100 + 1;
    forced = "/obj/rules"->query_taunt_rounds();
    turn_on(by);
    set_heart_beat(1);
}

private void choose_target() {
    string mode = query_aggro();
    object *fighters = ({ });
    object best;
    if (mode == "off")
        return;
    if (forced > 0 && attacker && environment(attacker) == environment()) {
        forced -= 1;
        return;
    }
    if (mode == "first" && attacker && environment(attacker) == environment())
        return;
    foreach (string id in keys(threat)) {
        object who = find_player(id);
        // the fallen are forgotten
        if (!who || who->query_hp() <= 0)
            m_delete(threat, id);
        else if (environment(who) == environment() && !who->has_effect_kind("hidden"))
            fighters += ({ who });
    }
    if (!sizeof(fighters))
        return;
    best = fighters[0];
    if (mode == "random")
        best = fighters[random(sizeof(fighters))];
    else if (mode == "weakest") {
        foreach (object who in fighters)
            if (who->query_hp() < best->query_hp())
                best = who;
    } else if (mode == "threat") {
        foreach (object who in fighters)
            if (threat[who->query_name()] > threat[best->query_name()])
                best = who;
        if (member(fighters, attacker) >= 0 &&
            threat[best->query_name()] * 100 < threat[attacker->query_name()] * query_margin())
            return;
    }
    turn_on(best);
}

void swing() {
    // one that does no damage does not strike at all (its skills are its own affair)
    if (!npc_turn() && damage_pct > 0)
        ::swing();
}

void die(object killer) {
    object room = environment();
    object *fighters = ({ });
    int count;
    string slip;
    "/daemon/message_d"->send_room(room, "monster_dies", ({ capitalize(short()) }));
    // a wizard's monster outside its maker's rooms leaves nothing and pays nothing
    if ("/daemon/event_d"->is_wizards(this_object()) && !"/daemon/event_d"->is_wizards(room)) {
        if (home)
            home->respawn_later();
        foreach (object item in all_inventory(this_object()))
            destruct(item);
        destruct(this_object());
        return;
    }
    foreach (object who in hurt_by)
        if (objectp(who) && who->is_player() && environment(who) == room)
            fighters += ({ who });
    foreach (object who in fighters)
        foreach (object friend in "/obj/party"->members_of(who->query_name()))
            if (environment(friend) == room && friend->query_hp() > 0 && member(fighters, friend) < 0)
                fighters += ({ friend });
    count = sizeof(fighters);
    "/daemon/event_d"->emit("death", room, this_object(), killer, fighters);
    foreach (object who in fighters)
        who->reward((xp_value + count - 1) / count, (gold_value + count - 1) / count, kind);
    foreach (object item in all_inventory(this_object())) {
        if (!is_equipped(item) || random(100) < gear_drop) {
            move_object(item, room);
            item->lie(60 * "/obj/rules"->query_litter_minutes());
        } else {
            destruct(item);
        }
    }
    foreach (string path in keys(loot))
        if (random(100) < loot[path]) {
            object item;
            // something that does not load is told of when the monster is gone: it must not stay behind half dead
            if ((slip = catch(item = clone_object(path)) || slip) && !item)
                continue;
            move_object(item, room);
            item->lie(60 * "/obj/rules"->query_litter_minutes());
            "/daemon/message_d"->send_room(room, "monster_drops", ({ capitalize(short()), item->short() }));
        }
    if (home)
        home->respawn_later();
    destruct(this_object());
    if (slip)
        error(slip);
}
