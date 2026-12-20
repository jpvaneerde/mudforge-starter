// Anything that can act: players, monsters, talking swords.
inherit "std/object";

int hp = 30;
int max_hp = 30;
int mana = 20;
int max_mana = 20;
int level = 1;
nosave object weapon;
nosave object attacker;
nosave mapping worn = ([ ]);
// everyone who has hurt us in this fight, so experience can be shared
nosave object *hurt_by = ({ });
// name : ({ beats left, strength, who caused it })
nosave mapping effects = ([ ]);
nosave int beats;
// damage type : percent taken off (negative: a weakness). Armour adds its own.
nosave mapping resists = ([ ]);
// standing, resting or sleeping
nosave string position = "standing";
// players: flee on their own when health falls below this percent (0 = never)
int wimpy;

// ---------- damage types ----------
// physical blows are stopped by armour; the rest by resistance alone.
string *query_damage_types() { return ({ "physical", "fire", "cold", "lightning", "poison", "shadow", "holy" }); }

// what kind of damage a skill, effect or weapon does
string damage_kind(string how) {
    switch (how) {
    case "fireball": case "burn": case "fire": case "inferno": case "sunburst": return "fire";
    case "frost": case "cold": case "ice": case "shatter": return "cold";
    case "lightning": case "rend": case "storm": return "lightning";
    case "poison": case "thorn": return "poison";
    case "shadow": case "requiem": return "shadow";
    case "smite": case "holy": case "radiance": return "holy";
    }
    return "physical";
}

void set_resist(string type, int percent) { resists[type] = percent; }

int query_resist(string type) {
    int r = resists[type];
    if (type != "physical" && effects["warding"])
        r += effects["warding"][1];
    foreach (string slot in keys(worn))
        if (objectp(worn[slot]) && environment(worn[slot]) == this_object())
            r += worn[slot]->query_resist(type);
    return r > 75 ? 75 : r < -100 ? -100 : r;
}

// Out in the open the weather matters: rain and storm damp fire, and a storm makes lightning cut deeper.
int weather_shift(string type) {
    object here = environment();
    string w;
    if (!here || !here->query_prop("outdoors"))
        return 0;
    w = "/daemon/time_d"->query_weather();
    if (type == "fire" && (w == "rain" || w == "storm"))
        return 25;
    if (type == "lightning" && w == "storm")
        return -25;
    return 0;
}

// what a damage type does after resistance; tells the attacker when it mattered
private int resisted(int damage, string type, object from) {
    int r = query_resist(type) + weather_shift(type);
    r = r > 75 ? 75 : r < -100 ? -100 : r;
    if (!r)
        return damage;
    if (from && from != this_object() && type != "physical")
        tell_object(from, capitalize(short()) + (r > 0 ? " resists " : " is weak to ") + type + ".\n");
    damage = damage * (100 - r) / 100;
    return damage < 0 ? 0 : damage;
}

// ---------- positions ----------
string query_position() { return position; }
// the creature itself changes it (its commands), or the game's code
void set_position(string p) {
    if (previous_object() != this_object() && !trusted())
        return;
    if (member(({ "standing", "resting", "sleeping" }), p) >= 0)
        position = p;
}
private int regen_factor() {
    if (position == "sleeping")
        return environment() && (environment()->query_prop("inn") || environment()->is_home()) ? 4 : 3;
    return position == "resting" ? 2 : 1;
}
// being hit gets anyone up
private void roused() {
    if (position == "standing")
        return;
    tell_object(this_object(), style(position == "sleeping" ? "You wake with a start and leap to your feet!" : "You leap to your feet!", "bold red") + "\n");
    position = "standing";
}
int query_wimpy() { return wimpy; }

void create() { enable_commands(); }
int query_hp() { return hp; }
int query_max_hp() { return max_hp; }
int query_level() { return level; }
// players override this (see std/skills); everything else has the middle value
int query_attr(string what) { return 10; }
int query_mana() { return mana; }
int query_max_mana() { return max_mana; }
object query_weapon() { return weapon; }
object query_attacker() { return attacker; }
void set_weapon(object ob) { weapon = ob; }

int query_effect(string what) { return effects[what] ? effects[what][1] : 0; }

void add_effect(string what, int duration, int strength, object source) {
    // a guardian holding firm cannot be stunned
    if (what == "stun" && effects["firm"])
        return;
    effects[what] = ({ duration, strength, source });
    set_heart_beat(1);
}

void remove_effect(string what) { m_delete(effects, what); }

// someone who helped in this fight shares the experience
void credit(object who) {
    if (who && who != this_object() && member(hurt_by, who) < 0)
        hurt_by += ({ who });
}

// armour and weapons only count while you still carry them
int query_armour() {
    int total = query_effect("wall");
    foreach (string slot in keys(worn))
        if (objectp(worn[slot]) && environment(worn[slot]) == this_object())
            total += worn[slot]->query_armour_points();
    return total;
}

int is_equipped(object ob) {
    foreach (string slot in keys(worn))
        if (worn[slot] == ob)
            return 1;
    return ob == weapon;
}

void unequip(object ob) {
    if (ob == weapon)
        weapon = 0;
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

void potion_used(string kind, int seconds) { potion_until[kind] = time() + seconds; }

void restore_mana(int amount) {
    mana += amount;
    if (mana > max_mana)
        mana = max_mana;
}

void restore_health(int amount) {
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
void pvp_touched() { pvp_until = time() + 60; }

void attack(object target) {
    // nobody fights themselves, and nobody fights in a peaceful room
    if (target == this_object() || peaceful())
        return;
    if (target->is_player() && this_object()->is_player()) {
        if (!pvp_with(target))
            return;
        pvp_until = time() + 60;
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
    tell_object(this_object(), style("Your weapon is knocked from your grip!", "red") + " Wield it again.\n");
}

private string with_weapon(object from) {
    object held;
    if (!living(from))
        return "";
    held = from->query_weapon();
    return held && environment(held) == from ? " with " + held->short() : "";
}

// told of damage taken and who did it
void noticed(object from, int damage) { }

void die(object killer) { }
// called after surviving a hit
void hurt(object from) { }

int strike_damage() {
    int damage;
    if (weapon && environment(weapon) == this_object() && !query_effect("disarm")) {
        damage = 1 + random(weapon->query_damage());
        if (this_object()->is_player())
            weapon->wear_out();
    } else
        damage = 1 + random(3);
    damage += level - 1 + query_effect("bless");
    if (query_effect("pack"))
        damage += 2 + level / 4;
    if (query_effect("disarm"))
        damage = (damage + 1) / 2;
    if (query_effect("hex"))
        damage = damage * (100 - query_effect("hex")) / 100;
    // Might adds 1 in 100 for every point over 10
    damage = damage * (100 + query_attr("might") - 10) / 100;
    if (this_object()->is_player())
        damage = damage * (100 + 2 * "/daemon/legacy_d"->rank_of(query_name())) / 100;
    return damage;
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
    tell_object(this_object(), style(sprintf("You suffer %d %s damage.", damage, what), "red") + sprintf(" (%d/%d)\n", hp, max_hp));
    if (from && from != this_object())
        tell_object(from, style(sprintf("Your %s does %d to %s.", what, damage, short()), "green") + "\n");
    if (hp <= 0)
        die(from);
}

varargs void take_hit(int damage, object from, string type) {
    int absorbed;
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
        pvp_until = time() + 60;
    }
    if (query_effect("foresee")) {
        remove_effect("foresee");
        tell_object(this_object(), "You foresee the blow and step aside.\n");
        return;
    }
    // Agility: a point over 10 is one chance in a hundred of slipping aside
    if (query_attr("agility") > 10 && random(100) < query_attr("agility") - 10 && type == "physical") {
        tell_object(this_object(), "You slip aside from the blow.\n");
        return;
    }
    if (query_effect("dodge") && random(100) < 50) {
        tell_object(this_object(), "You dodge the attack.\n");
        return;
    }
    if (query_effect("parry") && from && living(from) && random(100) < 25 + 15 * query_effect("parry")) {
        tell_object(this_object(), "You parry and counter!\n");
        from->take_hit(strike_damage() * query_effect("parry"), this_object());
        return;
    }
    // a guardian steps in and takes half of it
    if (effects["guarded"] && objectp(effects["guarded"][2]) && effects["guarded"][2] != this_object()
        && effects["guarded"][2]->query_hp() > 0 && environment(effects["guarded"][2]) == environment()) {
        object guardian = effects["guarded"][2];
        tell_object(this_object(), capitalize(guardian->short()) + " takes half of the blow.\n");
        damage = damage - damage / 2;
        guardian->take_hit(damage, from, type);
    }
    // a sleeper is caught off guard
    if (position == "sleeping")
        damage = damage * 3 / 2;
    roused();
    if (type == "physical")
        damage -= query_armour();
    damage = resisted(damage, type, from);
    if (query_effect("block"))
        damage = damage / 2;
    if (query_effect("firm"))
        damage = damage * (100 - query_effect("firm")) / 100;
    if (query_effect("pack"))
        damage = damage * 3 / 4;
    if (query_effect("exposed"))
        damage = damage * (100 + query_effect("exposed")) / 100;
    if (damage < 1)
        damage = 1;
    if (query_effect("ward")) {
        absorbed = query_effect("ward") < damage ? query_effect("ward") : damage;
        effects["ward"][1] = effects["ward"][1] - absorbed;
        if (effects["ward"][1] <= 0)
            remove_effect("ward");
        damage -= absorbed;
        tell_object(this_object(), sprintf("Your shield absorbs %d.\n", absorbed));
    }
    hp -= damage;
    if (hp <= 0 && query_effect("undying"))
        hp = 1;
    if (from && living(from)) {
        credit(from);
        noticed(from, damage);
    }
    if (damage)
        tell_object(this_object(), style(sprintf("%s hits you%s for %d.", capitalize(from->short()), with_weapon(from), damage), "red") + sprintf(" (%d/%d)\n", hp, max_hp));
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

// one round of fighting
void swing() {
    int damage = strike_damage();
    // swinging blind in the dark misses a good deal
    if (this_object()->is_player() && environment() && environment()->dark_for(this_object()) && random(100) < 40) {
        tell_object(this_object(), "You swing wildly in the dark and miss.\n");
        return;
    }
    if (random(10) == 0) {
        damage = damage * 2;
        tell_object(this_object(), style("Critical hit!", "bold green") + "\n");
    }
    tell_object(this_object(), style(sprintf("You hit %s for %d.", attacker->short(), damage), "green") + "\n");
    object target = attacker;
    attacker->take_hit(damage, this_object());
    // some weapons do something extra
    if (objectp(target) && target->query_hp() > 0 && environment(target) == environment()
        && weapon && environment(weapon) == this_object() && !query_effect("disarm"))
        weapon->on_hit(this_object(), target);
}

private void wear_off() {
    foreach (string what in keys(effects)) {
        effects[what][0] = effects[what][0] - 1;
        if (effects[what][0] <= 0) {
            remove_effect(what);
            tell_object(this_object(), style("The " + what + " wears off.", "italic") + "\n");
        }
    }
}

void heart_beat() {
    int fighting;
    if (hp <= 0) {
        set_heart_beat(0);
        return;
    }
    beats += 1;
    if (attacker && peaceful())
        attacker = 0;
    foreach (string what in ({ "poison", "bleed", "burn" }))
        if (effects[what] && hp > 0 && !peaceful())
            suffer(effects[what][1], effects[what][2], what);
    // dying may have destructed us or knocked us down
    if (!this_object() || hp <= 0)
        return;
    if (effects["regen"] && hp < max_hp)
        restore_health(effects["regen"][1]);
    if (mana < max_mana) {
        mana += (1 + max_mana / 50) * (attacker ? 1 : regen_factor()) * (100 + 3 * (query_attr("spirit") - 10)) / 100;
        if (mana > max_mana)
            mana = max_mana;
    }
    if (attacker && environment(attacker) == environment()) {
        fighting = 1;
        if (query_effect("stun"))
            tell_object(this_object(), style("You are stunned.", "italic red") + "\n");
        else if (!query_effect("slow") || beats % 2 == 0)
            swing();
    }
    if (!this_object() || hp <= 0)
        return;
    wear_off();
    if (fighting)
        return;
    attacker = 0;
    if (hp < max_hp)
        restore_health((1 + max_hp / 50) * regen_factor() * (100 + 3 * (query_attr("spirit") - 10)) / 100);
    else if (mana >= max_mana && !sizeof(keys(effects))) {
        hurt_by = ({ });
        set_heart_beat(0);
    }
}
