// Anything that can act: players, monsters, talking swords.
inherit "std/object";

int hp = 30;
int max_hp = 30;
int mana = 20;
int max_mana = 20;
int level = 1;
nosave object weapon;
nosave object second;         // a weapon in the other hand (dual_wield in rules.txt)
nosave object attacker;
nosave mapping worn = ([ ]);
// everyone who has hurt us in this fight, so experience can be shared
nosave object *hurt_by = ({ });
// name : ({ beats left, strength, who caused it })
nosave mapping effects = ([ ]);
nosave int beats;
// damage type : percent taken off (negative: a weakness). Armour adds its own.
nosave mapping resists = ([ ]);
nosave string natural_type;      // what its own blows do, without a weapon (monsters)
// standing, resting or sleeping
nosave string position = "standing";
// players: flee on their own when health falls below this percent (0 = never)
int wimpy;
// what is left in the pools beyond health and mana (see /etc/pools.txt)
mapping pool = ([ ]);

// ---------- damage types ----------
// physical blows are stopped by armour; the rest by resistance alone.
string *query_damage_types() { return "/daemon/class_d"->query_damage_types(); }   // /etc/damage_types.txt

// what kind of damage a skill, effect or weapon does
string damage_kind(string how) { return "/daemon/class_d"->query_damage_kind(how); }   // /etc/damage_types.txt

int armoured(string type) { return "/daemon/class_d"->is_armoured(type); }
void set_damage_type(string type) { if (trusted() || !this_object()->is_player()) natural_type = type; }
// what this creature's ordinary blow does
string strike_type() {
    string type = weapon && environment(weapon) == this_object() && !has_effect_kind("no_weapon") && !this_object()->is_toy(weapon) ? weapon->query_damage_type() : natural_type;
    return type || "/obj/rules"->tune_text("normal_damage", "physical");
}

void set_resist(string type, int percent) { if (trusted() || !this_object()->is_player()) resists[type] = percent; }

// what you are born with (players: their people, see std/skills)
int born_resist(string type) { return 0; }

private int capped(int r) {
    int top = "/obj/rules"->tune("resist_max", 75), low = "/obj/rules"->tune("resist_min", -100);
    return r > top ? top : r < low ? low : r;
}

int query_resist(string type) {
    int r = resists[type] + born_resist(type);
    if (!armoured(type))
        r += "/daemon/effect_d"->total(this_object(), "resist");
    foreach (string slot in keys(worn))
        if (objectp(worn[slot]) && environment(worn[slot]) == this_object() && !this_object()->is_toy(worn[slot]))
            r += worn[slot]->query_resist(type);
    return capped(r);
}

// Out in the open the weather matters: rain damps fire, a storm makes lightning cut deeper (the resistances in /etc/weather.txt).
int weather_shift(string type) {
    object here = environment();
    return here && here->query_prop("outdoors") ? "/daemon/time_d"->weather_resist(type) : 0;
}

// what a damage type does after resistance; tells the attacker when it mattered
private int resisted(int damage, string type, object from) {
    int r = query_resist(type) + weather_shift(type);
    r = capped(r);
    if (!r)
        return damage;
    if (from && from != this_object() && !armoured(type))
        "/daemon/message_d"->send(from, r > 0 ? "living_resists" : "living_is_weak_to", ({ capitalize(short()), type }));
    damage = damage * (100 - r) / 100;
    return damage < 0 ? 0 : damage;
}

// ---------- positions ----------
string query_position() { return position; }
int regen_factor() {
    if (position == "sleeping")
        return environment() && (environment()->query_prop("inn") || environment()->is_home()) ? "/obj/rules"->tune("sleep_speed_inn", 4) : "/obj/rules"->tune("sleep_speed", 3);
    return position == "resting" ? "/obj/rules"->tune("rest_speed", 2) : 1;
}
// being hit gets anyone up
private void roused() {
    if (position == "standing")
        return;
    "/daemon/message_d"->send(this_object(), position == "sleeping" ? "living_wake_leap" : "living_leap", ({ }));
    position = "standing";
}
int query_wimpy() { return wimpy; }

void create() { enable_commands(); }
int query_hp() { return hp; }
int query_max_hp() { return max_hp; }
int query_level() { return level; }
// players override this (see std/skills); everything else has the middle value
int query_attr(string what) { return "/obj/rules"->tune("attr_base", 10); }
int query_mana() { return mana; }
int query_max_mana() { return max_mana; }
object query_weapon() { return weapon; }
object query_attacker() { return attacker; }
object query_second() { return second && environment(second) == this_object() ? second : 0; }
void set_weapon(object ob) {
    // with dual_wield on, a one-handed weapon taken up beside another goes in the other hand
    if (weapon && weapon != ob && environment(weapon) == this_object() && "/obj/rules"->tune_text("dual_wield", "off") == "on"
        && weapon->query_hands() == 1 && ob->query_hands() == 1 && "/daemon/body_d"->query_hands() > 1) {
        second = ob;
        return;
    }
    if (ob == second)
        second = 0;
    weapon = ob;
    if (ob->query_hands() > 1)
        second = 0;
}

// ----- what wizards' code may do to a player -----
// In a wizard's own rooms: strengthen, heal and arm them as it likes. Outside, none of it counts: no effect, no healing, and what a
// wizard made is no better than bare hands. So nobody carries a wizard's gifts into the game that everyone plays.
private int in_workshop() { return environment() && strsrch(file_name(environment()), "/wizards/") == 0; }
private int meddled() { return !trusted() && this_object()->is_player() && !in_workshop(); }
// a thing that a wizard made, in a place where it is only a toy
int is_toy(object ob) {
    return this_object()->is_player() && objectp(ob) && !in_workshop() && (query_maker(ob) != "root" || strsrch(file_name(ob), "/wizards/") == 0);
}
nosave mapping lent = ([ ]);    // the effects that a wizard's code gave: they stay behind in the wizard's rooms

int query_effect(string what) { return effects[what] ? effects[what][1] : 0; }
mapping query_effect_list() { return effects + ([ ]); }
// is something on this creature that does this (hidden, skip, slow, no_magic...)? See /etc/effects.txt
int has_effect_kind(string kind) { return "/daemon/effect_d"->has(this_object(), kind); }

// a shield wears down as it soaks damage (called by the effect daemon)
void weaken_effect(string what, int amount) {
    if (file_name(previous_object()) != "/daemon/effect_d" || !effects[what])
        return;
    effects[what][1] = effects[what][1] - amount;
    if (effects[what][1] <= 0)
        remove_effect(what);
}

void add_effect(string what, int duration, int strength, object source) {
    if (meddled() || "/daemon/effect_d"->immune(this_object(), what))
        return;
    if (!trusted() && this_object()->is_player())
        lent[what] = 1;
    else
        m_delete(lent, what);
    int fresh = !effects[what];
    effects[what] = ({ duration, strength, source });
    set_heart_beat(1);
    if (fresh)
        "/daemon/effect_d"->own_change(this_object(), what, "start", strength, source);
}

void remove_effect(string what) {
    mixed *was = effects[what];
    if (meddled())
        return;
    m_delete(effects, what);
    m_delete(lent, what);
    if (was)
        "/daemon/effect_d"->own_change(this_object(), what, "end", was[1], was[2]);
}

// someone who helped in this fight shares the experience
void credit(object who) {
    if (who && who->query_master())
        who = who->query_master();      // a summoned helper's blows are its master's
    if (who && who != this_object() && member(hurt_by, who) < 0)
        hurt_by += ({ who });
}

// armour and weapons only count while you still carry them
int query_armour() {
    int total = "/daemon/effect_d"->total(this_object(), "armour");
    foreach (string slot in keys(worn))
        if (objectp(worn[slot]) && environment(worn[slot]) == this_object() && !this_object()->is_toy(worn[slot]))
            total += worn[slot]->query_armour_points();
    return total;
}

int is_equipped(object ob) {
    foreach (string slot in keys(worn))
        if (worn[slot] == ob)
            return 1;
    return ob == weapon || ob == second;
}

void unequip(object ob) {
    if (ob == second)
        second = 0;
    if (ob == weapon) {
        // the other hand's weapon takes its place
        weapon = query_second();
        second = 0;
    }
    foreach (string slot in keys(worn))
        if (worn[slot] == ob)
            m_delete(worn, slot);
}

nosave mapping potion_until = ([ ]);

// seconds until another potion of this kind ("health" or "mana") may be drunk
int potion_wait(string kind) {
    int left = potion_until[kind] - time();
    return left > 0 ? left : 0;
}

void potion_used(string kind, int seconds) { if (!meddled()) potion_until[kind] = time() + seconds; }

// ---------- resource pools ----------
int query_max_pool(string id) {
    return id == "health" ? max_hp : id == "mana" ? max_mana : "/daemon/pool_d"->max_of(this_object(), id);
}
int query_pool(string id) {
    int max;
    if (id == "health")
        return hp;
    if (id == "mana")
        return mana;
    max = query_max_pool(id);
    if (member(keys(pool), id) < 0)
        return "/daemon/pool_d"->starts_full(id) ? max : 0;
    return pool[id] > max ? max : pool[id];
}
void change_pool(string id, int amount) {
    int max = query_max_pool(id), now = query_pool(id) + amount;
    if (meddled())
        return;
    now = now > max ? max : now < 0 ? 0 : now;
    if (id == "mana")
        mana = now;
    else if (id == "health")
        hp = now;
    else
        pool[id] = now;
    if (amount)
        set_heart_beat(1);
}
// every pool back to how a character starts out
void fill_pools() {
    if (meddled())
        return;
    pool = ([ ]);
}
// a blow landed: struck = 0 for the one who dealt it, 1 for the one who took it
void pool_gain(int damage, int struck) {
    foreach (string id in "/daemon/pool_d"->query_others()) {
        int n = "/daemon/pool_d"->gain(this_object(), id, damage, struck);
        if (n)
            change_pool(id, n);
    }
}

// one beat of recovery; 1 while something is still filling or draining
private int recover_pools(int fighting) {
    int busy;
    foreach (string id in "/daemon/pool_d"->query_others()) {
        int max = query_max_pool(id), now = query_pool(id), n;
        if (!max)
            continue;
        n = "/daemon/pool_d"->recovery(this_object(), id, max, fighting);
        if (n > 0 && now < max)
            change_pool(id, fighting ? n : n * regen_factor() * "/daemon/body_d"->figure(this_object(), "attr_regen_percent", "100") / 100);
        else if (n < 0 && now > 0)
            change_pool(id, n);
        else
            continue;
        busy = 1;
    }
    return busy;
}

void restore_mana(int amount) {
    if (meddled())
        return;
    mana += amount;
    if (mana > max_mana)
        mana = max_mana;
}

// who fights beside whom: players on one side, monsters on the other
int query_side() { return this_object()->is_player() ? 1 : 0; }
void set_health_percent(int n) {
    if (!trusted())
        return;
    hp = max_hp * n / 100;
    hp = hp < 1 ? 1 : hp;
}
void restore_health(int amount) {
    if (meddled())
        return;
    hp += amount;
    if (hp > max_hp)
        hp = max_hp;
}

// a room with set_prop("no_combat", 1) allows no fighting
int peaceful() {
    object here = environment();
    return here && here->query_prop("no_combat");
}

// players fight each other only when both have switched pvp on, and never in a peaceful room
nosave int pvp_until;
int pvp_with(object other) {
    return objectp(other) && this_object()->is_player() && other->is_player() && query_prop("pvp") && other->query_prop("pvp")
        && !peaceful() && !other->peaceful();
}
int query_pvp_until() { return pvp_until; }
void pvp_touched() { pvp_until = time() + "/obj/rules"->tune("pvp_seconds", 60); }

void attack(object target) {
    // nobody fights themselves, and nobody fights in a peaceful room
    if (target == this_object() || peaceful())
        return;
    if (target->is_player() && this_object()->is_player()) {
        if (!pvp_with(target))
            return;
        pvp_until = time() + "/obj/rules"->tune("pvp_seconds", 60);
        target->pvp_touched();
    }
    attacker = target;
    set_heart_beat(1);
}

// knocked out of your grip; players keep it and must wield it again
void disarmed() {
    if (!weapon)
        return;
    weapon = 0;
    "/daemon/message_d"->send(this_object(), "living_disarmed", ({  }));
}

private string with_weapon(object from) {
    object held;
    if (!living(from))
        return "";
    held = from->query_weapon();
    return held && environment(held) == from ? "/daemon/message_d"->text("living_with", ({ held->short() })) : "";
}

// told of damage taken and who did it
void noticed(object from, int damage) { }

void die(object killer) { }
// called after surviving a hit
void hurt(object from) { }

// "base_damage" in rules.txt: from weapon (its damage number), level and the attributes
private int base_damage(int held) {
    return "/daemon/body_d"->combat(this_object(), "base_damage", ([ "weapon": held ]), 1 + random(held) + level - 1);
}

int strike_damage() {
    int damage;
    if (weapon && environment(weapon) == this_object() && !has_effect_kind("no_weapon") && !is_toy(weapon)) {
        damage = base_damage(weapon->query_damage());
        if (this_object()->is_player())
            weapon->wear_out();
    } else
        damage = base_damage("/obj/rules"->tune("unarmed_damage", 3));
    damage += "/daemon/effect_d"->total(this_object(), "strike_add");
    damage = "/daemon/effect_d"->percent(this_object(), "strike_pct", damage);
    damage = "/daemon/effect_d"->percent(this_object(), "dealt", damage);
    damage = max("/daemon/effect_d"->own_damage(this_object(), "dealt", damage, attacker), 0);
    // what Might and the others do to a blow is in rules.txt (attr_strike_percent)
    damage = damage * "/daemon/body_d"->figure(this_object(), "attr_strike_percent", "100") / 100;
    return "/daemon/event_d"->adjust("strike", damage, this_object());
}

// damage that armour and defences cannot stop, such as poison
void suffer(int damage, object from, string what) {
    if (hp <= 0)
        return;
    if (what != "bleed")
        damage = resisted(damage, damage_kind(what), from);
    roused();
    hp -= damage;
    credit(from);
    noticed(from, damage);
    "/daemon/message_d"->send(this_object(), "living_you_suffer", ({ damage, what, max(hp, 0), max_hp }));
    if (from && from != this_object())
        "/daemon/message_d"->send(from, "living_your_blow", ({ what, damage, short() }));
    if (hp <= 0)
        die(from);
}

// the part of a blow that someone who stands guard takes: nobody takes a part of that again (two may guard each other)
nosave private int bearing;
void take_share(int damage, object from, string type) {
    bearing = 1;
    take_hit(damage, from, type);
}

varargs void take_hit(int damage, object from, string type) {
    object guardian;
    int for_another = bearing;
    bearing = 0;
    if (!type)
        type = "physical";
    if (hp <= 0)
        return;
    if (from && living(from) && peaceful())
        return;
    // armour wears when its wearer is hit
    if (this_object()->is_player() && sizeof(worn)) {
        string *slots = keys(worn);
        object piece = worn[slots[random(sizeof(slots))]];
        if (objectp(piece) && environment(piece) == this_object())
            piece->wear_out();
    }
    if (from && from->is_player() && this_object()->is_player()) {
        if (!pvp_with(from))
            return;
        pvp_until = time() + "/obj/rules"->tune("pvp_seconds", 60);
    }
    // what stands between a blow and its victim, in the order of /etc/blow.txt
    foreach (mixed *step in "/daemon/combat_d"->query_blow()) {
        switch (step[0]) {
        case "avoid":
            if ("/daemon/effect_d"->avoided(this_object(), from))
                return;
            break;
        case "slip":
            // Agility: the chance of slipping aside is attr_slip_percent in rules.txt
            if (armoured(type) && random(100) < "/daemon/body_d"->figure(this_object(), "attr_slip_percent", "0")) {
                "/daemon/message_d"->send(this_object(), "living_slip", ({ }));
                return;
            }
            break;
        case "guard":
            // whoever stands guard takes a share of it
            guardian = for_another ? 0 : "/daemon/effect_d"->guardian(this_object());
            if (guardian) {
                int share = "/daemon/effect_d"->share_percent(this_object());
                "/daemon/message_d"->send(this_object(), "living_guard_takes", ({ capitalize(guardian->short()) }));
                guardian->take_share(damage * share / 100, from, type);
                damage = damage - damage * share / 100;
            }
            break;
        case "asleep":
            if (position == "sleeping")
                damage = damage * "/obj/rules"->tune("sleep_damage_percent", 150) / 100;
            break;
        case "armour":
            if (armoured(type))
                damage = "/obj/rules"->formula("armour_damage", ([ "damage": damage, "armour": query_armour(), "level": level ]), damage - query_armour());
            break;
        case "resist":
            damage = resisted(damage, type, from);
            break;
        case "taken":
            damage = "/daemon/effect_d"->percent(this_object(), "taken", damage);
            damage = "/daemon/effect_d"->own_damage(this_object(), "taken", damage, from);
            if (damage < 0 || !this_object())
                return;
            break;
        case "adjust":
            damage = "/daemon/event_d"->adjust("damage", damage, this_object(), from, type);
            break;
        case "least":
            if (damage < 1)
                damage = 1;
            break;
        case "absorb":
            damage = "/daemon/effect_d"->absorb(this_object(), damage);
            break;
        default:
            // one of the game's own: the new damage, or below nought when the blow does not land
            damage = call_other(step[1], step[2], damage, this_object(), from, type);
            if (damage < 0 || !this_object())
                return;
        }
    }
    roused();
    hp -= damage;
    if (hp <= 0 && has_effect_kind("survive"))
        hp = 1;
    if (from && living(from)) {
        credit(from);
        noticed(from, damage);
        if (from != this_object())
            catch(from->pool_gain(damage, 0));     // refused when a wizard's monster is hit outside its rooms
    }
    pool_gain(damage, 1);
    if (damage)
        "/daemon/message_d"->send(this_object(), "living_hits_you", ({ capitalize(from->short()), with_weapon(from), damage, max(hp, 0), max_hp }));
    if (hp <= 0) {
        die(from);
        return;
    }
    set_heart_beat(1);
    // wimpy: run before it is too late
    if (wimpy && hp * 100 < wimpy * max_hp && this_object()->is_player())
        this_object()->wimpy_flee();
    if (!attacker && from && living(from))
        attack(from);
    "/daemon/event_d"->emit("hit", environment(), from, this_object(), damage);
    if (hp > 0 && this_object())
        hurt(from);
}

// a blow with the weapon in the other hand, at second_hand_percent of its strength
private void second_swing() {
    object first = weapon;
    int damage;
    if (!query_second() || !attacker || environment(attacker) != environment() || attacker->query_hp() <= 0 || has_effect_kind("no_weapon"))
        return;
    weapon = second;
    damage = strike_damage() * "/obj/rules"->tune("second_hand_percent", 50) / 100;
    damage = damage < 1 ? 1 : damage;
    "/daemon/message_d"->send(this_object(), "living_second_hand", ({ attacker->short(), damage, second->short() }));
    attacker->take_hit(damage, this_object(), strike_type());
    weapon = first;
}

// ----- taking turns (combat_mode|turns in rules.txt) -----
// In a fight nobody acts by themselves: a player's command is their turn, and then each foe that fights them has one. A player who
// waits longer than turn_seconds loses the turn.
nosave int acting;
nosave int skipping;            // this turn was a skill or a potion, not a blow
int turns_on() { return "/obj/rules"->tune_text("combat_mode", "rounds") == "turns"; }
int in_fight() { return attacker && environment() && environment(attacker) == environment() && attacker->query_hp() > 0 && hp > 0; }

// one round of its life, now
void act_now(int no_blow) {
    if (!trusted())
        return;
    acting = 1;
    skipping = no_blow;
    catch(this_object()->heart_beat());
    if (this_object()) {
        acting = 0;
        skipping = 0;
    }
}

void turn_waits();

// a player did something that takes a turn: with a blow, or (no_blow) instead of one
void take_turn(int no_blow) {
    object room = environment();
    if (!trusted() || !turns_on() || !in_fight())
        return;
    while (find_call_out("too_slow") >= 0)
        remove_call_out("too_slow");
    act_now(no_blow);
    foreach (object ob in all_inventory(room))
        if (this_object() && hp > 0 && objectp(ob) && ob != this_object() && living(ob) && !ob->is_player() && ob->query_attacker() == this_object())
            ob->act_now(0);
    if (this_object())
        turn_waits();
}
// the game waits for a player's move
void turn_waits() {
    if (!in_fight())
        return;
    while (find_call_out("too_slow") >= 0)
        remove_call_out("too_slow");
    "/daemon/message_d"->send(this_object(), "living_your_turn", ({ }));
    call_out("too_slow", "/obj/rules"->tune("turn_seconds", 30));
}
void too_slow() {
    if (!in_fight())
        return;
    "/daemon/message_d"->send(this_object(), "living_too_slow", ({ }));
    take_turn(1);
}

// one round of fighting
void swing() {
    int damage = strike_damage();
    // swinging blind in the dark misses a good deal
    if (this_object()->is_player() && environment() && environment()->dark_for(this_object()) && random(100) < "/obj/rules"->tune("dark_miss_percent", 40)) {
        "/daemon/message_d"->send(this_object(), "living_you_swing_wildly_in_the", ({ }));
        return;
    }
    // "hit_percent" in rules.txt: from level, t_level and the attributes (without it every blow lands, unless avoided)
    if (random(100) >= "/daemon/body_d"->combat(this_object(), "hit_percent", ([ "t_level": attacker->query_level() ]), 100)) {
        "/daemon/message_d"->send(this_object(), "living_you_miss", ({ attacker->short() }));
        return;
    }
    if ("/obj/rules"->tune("critical_one_in", 10) > 0 && random("/obj/rules"->tune("critical_one_in", 10)) == 0) {
        damage = damage * "/obj/rules"->tune("critical_percent", 200) / 100;
        "/daemon/message_d"->send(this_object(), "living_critical", ({  }));
    }
    "/daemon/message_d"->send(this_object(), "living_you_hit", ({ attacker->short(), damage }));
    object target = attacker;
    attacker->take_hit(damage, this_object(), strike_type());
    // some weapons do something extra; then the other hand
    if (objectp(target) && target->query_hp() > 0 && environment(target) == environment()
        && weapon && environment(weapon) == this_object() && !has_effect_kind("no_weapon") && !is_toy(weapon))
        weapon->on_hit(this_object(), target);
    second_swing();
}

private void wear_off() {
    foreach (string what in keys(effects)) {
        effects[what][0] = effects[what][0] - 1;
        if (effects[what][0] <= 0) {
            remove_effect(what);
            "/daemon/message_d"->send(this_object(), "living_wears_off", ({ what }));
        }
    }
}

void heart_beat() {
    int fighting, busy;
    if (hp <= 0 && this_object()->finish_fall())
        return;
    if (sizeof(lent) && !in_workshop())
        foreach (string gift in keys(lent))
            remove_effect(gift);
    if (!acting && in_fight() && turns_on())
        return;
    if (hp <= 0) {
        set_heart_beat(0);
        return;
    }
    beats += 1;
    if (attacker && peaceful())
        attacker = 0;
    "/daemon/effect_d"->ticks(this_object(), !peaceful());
    // dying may have destructed us or knocked us down
    if (!this_object() || hp <= 0)
        return;
    if (mana < max_mana) {
        mana += "/daemon/pool_d"->recovery(this_object(), "mana", max_mana, attacker ? 1 : 0) * (attacker ? 1 : regen_factor()) * "/daemon/body_d"->figure(this_object(), "attr_regen_percent", "100") / 100;
        if (mana > max_mana)
            mana = max_mana;
    }
    if (attacker && environment(attacker) == environment()) {
        fighting = 1;
        if (has_effect_kind("skip"))
            "/daemon/message_d"->send(this_object(), "living_stunned", ({  }));
        else if (!skipping && (!has_effect_kind("slow") || beats % 2 == 0))
            swing();
    }
    if (!this_object() || hp <= 0)
        return;
    wear_off();
    busy = recover_pools(fighting);
    if (fighting)
        return;
    attacker = 0;
    if (hp < max_hp)
        restore_health("/daemon/pool_d"->recovery(this_object(), "health", max_hp, 0) * regen_factor() * "/daemon/body_d"->figure(this_object(), "attr_regen_percent", "100") / 100);
    else if (mana >= max_mana && !busy && !sizeof(keys(effects))) {
        hurt_by = ({ });
        set_heart_beat(0);
    }
}
