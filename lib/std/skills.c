// Classes, races and fighting skills, shared by players and monsters.
inherit "std/living";

string profession;              // one of the classes in /etc/professions.txt
string race;                    // one of the peoples in /etc/races.txt (empty: human, and still free to choose)
string discipline;              // a class with the "discipline" tag picks one once (see /etc/disciplines.txt)
// ---------- attributes ----------
// Might (blows), Agility (slipping aside), Vigor (health), Intellect (mana), Spirit (healing and recovery).
// Everyone starts at 10, plus what their people and class give; each level after the first earns one point to
// put into any of them with "train <attribute>".
mapping trained = ([ ]);
string *query_attributes() { return ({ "might", "agility", "vigor", "intellect", "spirit" }); }
int query_attr(string what) {
    int n = 10;
    if (this_object()->is_player()) {
        mapping a = "/daemon/class_d"->query_attr_race()[query_race()], b = "/daemon/class_d"->query_attr_class()[profession];
        if (a)
            n += a[what];
        if (b)
            n += b[what];
        n += trained[what];
    }
    return n;
}
int attr_points_left() {
    int spent = 0;
    foreach (string a in keys(trained))
        spent += trained[a];
    return level - 1 - spent > 0 ? level - 1 - spent : 0;
}
nosave mapping ready = ([ ]);   // skill : when it can be used again
nosave mapping table;
nosave int scaled;

string query_profession() { return profession; }
string query_race() { return race ? race : "human"; }
string query_discipline() { return discipline; }

// lower case, letters only: "Battle-mage" and "battlemage" are the same word; an alias in
// /etc/professions.txt (an old name for a class) gives its class.
string class_id(string text) {
    return "/daemon/class_d"->resolve(text);
}

// id : ({ base health, per level, base mana, per level, description, name shown }), from /etc/professions.txt
mapping query_professions() { return "/daemon/class_d"->query_professions(); }

// "a Guardian", "an Elf" (a or an, by the first letter of the name)
string a_class(string id) {
    string name = class_name(id);
    return (member(({ 'A', 'E', 'I', 'O', 'U' }), name[0]) >= 0 ? "an " : "a ") + name;
}

string class_name(string id) {
    mixed info = query_professions()[id];
    return info ? info[5] : (id ? id : "adventurer");
}

// id : ({ health %, mana %, description, resistances, classes allowed, name shown }), from /etc/races.txt
mapping query_races() { return "/daemon/class_d"->query_races(); }

private mapping skill_table() {
    if (!table)
        table = "/daemon/class_d"->query_skills();   // name : ({ classes, level, mana, cooldown, what it does }), from /etc/skills.txt
    // the levels above are written for a cap of 25; a different cap stretches or squeezes them to fit
    if (!scaled)
        foreach (string skill in keys(table))
            table[skill][1] = "/obj/rules"->scale_skill_level(table[skill][1]);
    scaled = 1;
    return table;
}

// for the help daemon: every skill, ({ classes, level, mana, wait, what it does })
mapping query_skill_table() { return skill_table() + ([ ]); }

void skill_commands() {
    foreach (string verb in keys(skill_table()))
        add_action("use_skill", verb);
    add_action("skills_cmd", "skills");
    add_action("attr_cmd", "attributes");
    add_action("attr_cmd", "attr");
    add_action("attr_cmd", "train");
    add_action("class_cmd", "class");
    add_action("class_cmd", "classes");
    add_action("race_cmd", "race");
    add_action("race_cmd", "races");
    add_action("discipline_cmd", "discipline");
}

// health and mana that go with the class, race and level
void set_stats() {
    mixed stats, folk;
    if (profession)
        profession = class_id(profession);
    stats = query_professions()[profession];
    folk = query_races()[query_race()];
    max_hp = stats ? stats[0] + (level - 1) * stats[1] : 50 + (level - 1) * 10;
    max_mana = stats ? stats[2] + (level - 1) * stats[3] : 20 + (level - 1) * 5;
    // Vigor adds 2 in 100 health for every point over 10, Intellect the same for mana
    max_hp = max_hp * (100 + 2 * (query_attr("vigor") - 10)) / 100;
    max_mana = max_mana * (100 + 2 * (query_attr("intellect") - 10)) / 100;
    if (folk) {
        max_hp = max_hp * (100 + folk[0]) / 100;
        max_mana = max_mana * (100 + folk[1]) / 100;
    }
    if (this_object()->is_player()) {
        int rank = "/daemon/legacy_d"->rank_of(query_name());
        max_hp = max_hp * (100 + 4 * rank) / 100;
        max_mana = max_mana * (100 + 4 * rank) / 100;
        resists = ([ ]);
        if (folk)
            foreach (string type in keys(folk[3]))
                resists[type] = folk[3][type];
    }
    hp = max_hp;
    mana = max_mana;
}

private int class_cmd(string arg) {
    mapping all = query_professions();
    string id = class_id(arg);
    if (query_verb() == "classes" || !arg) {
        write(profession ? "You are " + a_class(profession) + ".\n" : "Choose with: class <name>. The choice is permanent.\n");
        foreach (string each in keys(all))
            write(sprintf("  %-12s %s%s\n", all[each][5], all[each][4], member(query_races()[query_race()][4], each) < 0 ? "  (not for your people)" : ""));
        return 1;
    }
    if (profession)
        return notify_fail("You are already " + a_class(profession) + ".\n");
    if (!all[id] || hp <= 0)
        return notify_fail("There is no such class.\n");
    if (member(query_races()[query_race()][4], id) < 0)
        return notify_fail("The " + query_races()[query_race()][5] + " do not follow that path. 'classes' shows yours.\n");
    profession = id;
    set_stats();
    write("You are now " + a_class(id) + ". Type 'skills' to see what you can learn.\n");
    return 1;
}

private int race_cmd(string arg) {
    mapping all = query_races();
    string id = class_id(arg);
    string *names = ({ });
    if (!arg || query_verb() == "races") {
        write(race ? "You are " + all[race][5] + ".\n" : "Choose with: race <name>. The choice is permanent. Until then you count as human.\n");
        foreach (string each in sort_array(keys(all), 1)) {
            names = ({ });
            foreach (string c in all[each][4])
                names += ({ class_name(c) });
            write(sprintf("  %-9s %s\n            Classes: %s\n", all[each][5], all[each][2], implode(names, ", ")));
        }
        return 1;
    }
    if (race)
        return notify_fail("You are already " + all[race][5] + ".\n");
    if (!all[id])
        return notify_fail("There is no such people. 'races' lists them.\n");
    if (profession && member(all[id][4], profession) < 0)
        return notify_fail("The " + all[id][5] + " do not follow the path of the " + class_name(profession) + ".\n");
    race = id;
    set_stats();
    write("You are now " + all[id][5] + ": " + all[id][2] + ".\n");
    return 1;
}

// a discipline, chosen once by a class with the "discipline" tag; they are listed in /etc/disciplines.txt
private int discipline_cmd(string arg) {
    string *all = "/daemon/class_d"->query_disciplines();
    int need = "/obj/rules"->tune("discipline_level", 10);
    string list = "";
    if (!"/daemon/class_d"->has_tag(profession, "discipline"))
        return notify_fail("Your class does not follow a discipline.\n");
    foreach (string id in all)
        list += (list == "" ? "" : "\n") + "  " + id + ": " + "/daemon/class_d"->query_discipline_text(id);
    if (!arg) {
        write(discipline ? "You follow the " + discipline + " discipline.\n" : "Choose with: discipline <name> (from level " + need + ", permanent):\n" + list + "\n");
        return 1;
    }
    if (discipline)
        return notify_fail("You already follow the " + discipline + " discipline.\n");
    if (level < need)
        return notify_fail("You need level " + need + " to choose a discipline.\n");
    arg = lower_case(arg);
    if (member(all, arg) < 0)
        return notify_fail("discipline " + implode(all, "|") + "\n");
    discipline = arg;
    write("You take the " + arg + " discipline.\n");
    return 1;
}

// attributes, and train <attribute> to spend a point
private int attr_cmd(string arg) {
    string a;
    if (query_verb() == "train") {
        if (!arg || member(query_attributes(), a = lower_case(arg)) < 0)
            return notify_fail("Train which? " + implode(query_attributes(), ", ") + ".\n");
        if (!attr_points_left())
            return notify_fail("You have no points to spend. You earn one at each new level.\n");
        if (trained[a] >= 10)
            return notify_fail("You can't train " + a + " any further.\n");
        trained[a] += 1;
        set_stats();
        write("Your " + a + " rises to " + query_attr(a) + ".\n");
        return 1;
    }
    foreach (a in query_attributes())
        write(sprintf("  %-10s %2d%s\n", capitalize(a), query_attr(a), trained[a] ? sprintf("  (%d trained)", trained[a]) : ""));
    write(attr_points_left() ? "You have " + attr_points_left() + " point(s) to spend: train <attribute>\n" : "No points to spend; you earn one each level. 'help attributes' says what each does.\n");
    return 1;
}

private int skills_cmd(string arg) {
    mapping all = skill_table();
    if (!profession)
        return notify_fail("Choose a class first: class <name>\n");
    for (int need = 1; need <= "/obj/rules"->query_max_level(); need += 1)
        foreach (string id in sort_array(keys(all), 1))
            if (all[id][1] == need && member(all[id][0], profession) >= 0)
                write(sprintf("%s %s (level %d, %d mana): %s\n", level >= need ? "*" : " ", id, need, cost_of(id), all[id][4]));
    return 1;
}

// What this person's people and class give for a skill, summed: perks named "<kind>:<skill>" or "<kind>:<tag of the skill>"
// (see /daemon/class_d). A kind with no skill, such as "xp", is asked with perk_plain().
int perk(string kind, string skill) {
    int total = "/daemon/class_d"->perk_value(query_race(), profession, kind + ":" + skill);
    foreach (string tag in "/daemon/class_d"->query_skill_tags(skill))
        total += "/daemon/class_d"->perk_value(query_race(), profession, kind + ":" + tag);
    return total;
}

int perk_plain(string key) { return "/daemon/class_d"->perk_value(query_race(), profession, key); }

// the strength a skill passes to its effect, plus the perks of kind "power" for it
int boost(string skill, int base) { return base + perk("power", skill); }

// mana a skill costs this person (perks of kind "cost", in percent)
private int cost_of(string skill) {
    int cost = skill_table()[skill][2] * (100 + perk("cost", skill)) / 100;
    return cost < 1 ? 1 : cost;
}

// skills are stronger with a chosen discipline: perks of kind "amount" (percent), see /etc/disciplines.txt
private int path_bonus(string skill, int amount) {
    int pct = perk("amount", skill);   // peoples and classes may give amount perks too
    foreach (string tag in ({ skill }) + "/daemon/class_d"->query_skill_tags(skill))
        pct += "/daemon/class_d"->discipline_perk(discipline, "amount:" + tag);
    return amount * (100 + pct) / 100;
}

// ----- finding targets -----

private int same_side(object ob) {
    return living(ob) && ob->is_player() == this_object()->is_player();
}

private int is_foe(object ob) {
    return objectp(ob) && ob != this_object() && living(ob) && (!same_side(ob) || this_object()->pvp_with(ob)) && environment(ob) == environment()
        && ob->query_hp() > 0;
}

private object foe(string arg) {
    object target = arg ? present(arg, environment()) : attacker;
    return is_foe(target) ? target : 0;
}

private object ally(string arg) {
    object target = arg ? present(arg, environment()) : this_object();
    return target && target->is_player() && target->query_hp() > 0 ? target : 0;
}

// players hit every monster; monsters hit every player
private object *foes_here() {
    object *found = ({ });
    foreach (object ob in all_inventory(environment()))
        if (is_foe(ob) && (ob->is_player() || ob->query_kind()))
            found += ({ ob });
    return found;
}

// what the user of a skill is told; monsters simply ignore it
private void me(string text) { tell_object(this_object(), text); }

private void hit(object target, int damage, string how) {
    if (!is_foe(target))
        return;
    if (!this_object()->is_player())
        damage = damage * 6 / 10;
    if (query_effect("hex"))
        damage = damage * (100 - query_effect("hex")) / 100;
    damage = path_bonus(how, damage);
    me(sprintf("Your %s hits %s for %d.\n", how, target->short(), damage));
    target->take_hit(damage, this_object(), damage_kind(how));
}

private void afflict(object target, string what, int duration, int strength) {
    if (!is_foe(target))
        return;
    target->add_effect(what, duration, strength, this_object());
    target->credit(this_object());
    me(sprintf("%s: %s.\n", capitalize(target->short()), what));
}

private void helped(object who, int amount) {
    foreach (object ob in all_inventory(environment())) {
        if (!is_foe(ob) || !ob->query_kind())
            continue;
        if (ob->query_attacker() == who || who->query_attacker() == ob)
            ob->supported(this_object(), amount);
    }
}

private int is_magic(string skill) {
    return member(({ "fireball", "frost", "silence", "burn", "lightning", "heal", "shield", "bless", "smite", "stun",
                     "aegis", "inferno", "shatter", "rend", "sunburst", "cleanse", "renew", "radiance", "lifeweave",
                     "foresee", "thorn", "hex", "calm", "mend", "gale", "warding", "dreamwalk", "storm" }), skill) >= 0;
}

// a room can forbid magic with set_prop("no_magic", 1)
private int magic_allowed() {
    object here = environment();
    return !here || !here->query_prop("no_magic");
}

// ----- using a skill -----

private int use_skill(string arg) {
    string skill = query_verb();
    mixed info = skill_table()[skill];
    object target;
    if (hp <= 0)
        return notify_fail("You can't do that now.\n");
    if (!profession)
        return notify_fail("Choose a class first: class <name>\n");
    if (member(info[0], profession) < 0)
        return notify_fail("A " + profession + " can't " + skill + ".\n");
    if (level < info[1])
        return notify_fail("You need level " + info[1] + " for " + skill + ".\n");
    if (is_magic(skill) && !magic_allowed())
        return notify_fail("Magic does not work here.\n");
    if (ready[skill] > time())
        return notify_fail("You can't use " + skill + " again yet.\n");
    if (mana < cost_of(skill))
        return notify_fail("Not enough mana.\n");
    if (query_effect("stun"))
        return notify_fail("You are stunned.\n");
    if (position == "sleeping")
        return notify_fail("You are asleep. 'wake' first.\n");
    if (position == "resting")
        position = "standing";
    if (query_effect("silence") && is_magic(skill))
        return notify_fail("You are silenced.\n");

    // check the target before anything is spent
    switch (skill) {
    case "heal": case "shield": case "bless": case "foresee": case "mend": case "warding": case "cleanse":
        target = ally(arg);
        if (!target)
            return notify_fail("There is no such ally here.\n");
        break;
    case "guard":
        target = arg ? ally(arg) : 0;
        if (!target || target == this_object())
            return notify_fail("Guard whom? guard <ally>\n");
        break;
    case "revive":
        if (arg)
            target = find_player(lower_case(arg));
        if (!target || target->query_fell() != file_name(environment()))
            return notify_fail("Nobody by that name has fallen here.\n");
        break;
    case "block":
        if (!worn["shield"] || environment(worn["shield"]) != this_object())
            return notify_fail("You need to wear a shield.\n");
        break;
    case "parry": case "riposte":
        if (!weapon || environment(weapon) != this_object())
            return notify_fail("You need to wield a weapon.\n");
        break;
    case "flee": case "vanish":
        if (!sizeof(keys(environment()->query_exits())))
            return notify_fail("There is nowhere to run.\n");
        break;
    case "whirlwind": case "cleave": case "inferno": case "sunburst": case "storm": case "requiem":
    case "radiance": case "discord": case "dazzle": case "howl": case "volley":
        if (peaceful())
            return notify_fail("Fighting is not allowed here.\n");
        if (!sizeof(foes_here()))
            return notify_fail("There is nothing here to hit.\n");
        break;
    case "dodge": case "sneak": case "wall": case "aegis": case "steadfast": case "unbreakable": case "rally":
    case "focus": case "bond": case "herblore": case "dreamwalk": case "courage": case "soothe": case "ballad":
    case "march": case "anthem": case "renew": case "lifeweave": case "track":
        break;
    default:
        if (peaceful())
            return notify_fail("Fighting is not allowed here.\n");
        target = foe(arg);
        if (!target)
            return notify_fail("Use " + skill + " on what?\n");
        if (skill == "execute" && target->query_hp() * 10 > target->query_max_hp() * 3)
            return notify_fail("It isn't hurt enough to finish off.\n");
        if (skill == "charge" && attacker && environment(attacker) == environment())
            return notify_fail("You are already fighting.\n");
        if (skill == "backstab" && !query_effect("sneak") && target->query_attacker() == this_object())
            return notify_fail("It is watching you too closely.\n");
        if (skill == "assassinate" && !query_effect("sneak"))
            return notify_fail("You must strike from hiding.\n");
        if (skill == "shieldbash" && (!worn["shield"] || environment(worn["shield"]) != this_object()))
            return notify_fail("You need to wear a shield.\n");
    }

    return perform(skill, target);
}

private int perform(string skill, object target) {
    mixed info = skill_table()[skill];
    object *others;
    int count;
    if (!this_object()->is_player())
        tell_room(environment(), sprintf("%s uses %s!\n", capitalize(short()), skill), this_object());
    mana -= cost_of(skill);
    ready[skill] = time() + info[3] * (100 + perk("cooldown", skill)) / 100;   // perks of kind "cooldown", in percent
    set_heart_beat(1);

    switch (skill) {
    case "heal":
        count = target->query_hp();
        target->restore_health(path_bonus("heal", 12 + level * 2));
        count = target->query_hp() - count;
        me(sprintf("You heal %s.\n", target == this_object() ? "yourself" : target->short()));
        if (target != this_object())
            tell_object(target, capitalize(short()) + " heals you.\n");
        helped(target, count);
        return 1;
    case "shield":
        target->add_effect("ward", 15, path_bonus("shield", 10 + level * 3), this_object());
        me("A shimmering shield surrounds " + (target == this_object() ? "you" : target->short()) + ".\n");
        helped(target, 10 + level * 3);
        return 1;
    case "bless":
        target->add_effect("bless", 15, 2 + level / 2, this_object());
        me("Strength flows into " + (target == this_object() ? "you" : target->short()) + ".\n");
        helped(target, 10 + level * 3);
        return 1;
    case "revive":
        target->revive();
        me("You revive " + target->short() + ".\n");
        return 1;
    case "block": case "parry": case "dodge":
        add_effect(skill, 5, 1, this_object());
        me("You are ready to " + skill + ".\n");
        return 1;
    case "wall":
        foreach (object who in all_inventory(environment()))
            if (same_side(who)) {
                who->add_effect("wall", 10, 3, this_object());
                tell_object(who, "A shield wall forms around you.\n");
                helped(who, 10);
            }
        return 1;
    case "sneak":
        attacker = 0;
        add_effect("sneak", boost("sneak", 15), 1, this_object());
        me("You slip into the shadows.\n");
        return 1;
    case "riposte":
        add_effect("parry", 5, 2, this_object());
        me("You are ready to riposte.\n");
        return 1;
    case "foresee":
        target->add_effect("foresee", 20, 1, this_object());
        me(target == this_object() ? "You feel the next blow before it falls.\n" : "You warn " + target->short() + " of the next blow.\n");
        if (target != this_object())
            tell_object(target, "A feeling of warning settles on you.\n");
        helped(target, 10 + level * 2);
        return 1;
    case "mend":
        target->add_effect("regen", 8, 2 + level / 2, this_object());
        me(target == this_object() ? "A slow warmth begins to mend you.\n" : "You begin to mend " + target->short() + ".\n");
        helped(target, 10 + level * 2);
        return 1;
    case "warding":
        target->add_effect("warding", 15, 40, this_object());
        me("A ward settles over " + (target == this_object() ? "you" : target->short()) + ".\n");
        helped(target, 10 + level * 2);
        return 1;
    case "cleanse":
        foreach (string bad in ({ "poison", "bleed", "burn", "slow", "silence" }))
            target->remove_effect(bad);
        me("You wash the hurts from " + (target == this_object() ? "yourself" : target->short()) + ".\n");
        helped(target, 10 + level * 2);
        return 1;
    case "guard":
        target->add_effect("guarded", 10, 1, this_object());
        me("You step in front of " + target->short() + ".\n");
        tell_object(target, capitalize(short()) + " steps in front of you.\n");
        helped(target, 10 + level * 2);
        return 1;
    case "aegis":
        add_effect("ward", 15, 12 + level * 3, this_object());
        me("A shield of air gathers around you.\n");
        return 1;
    case "rally":
        count = hp;
        restore_health(10 + max_hp / 5);
        me("You draw on your reserves and recover " + (hp - count) + " health.\n");
        return 1;
    case "steadfast":
        add_effect("firm", 6, 40, this_object());
        me("You plant your feet. Nothing will move you.\n");
        return 1;
    case "unbreakable":
        add_effect("undying", 4, 1, this_object());
        me(style("You refuse to fall.", "bold") + "\n");
        return 1;
    case "focus":
        add_effect("bless", 12, 3 + level / 3, this_object());
        me("Your mind clears. Your blows grow sure.\n");
        return 1;
    case "bond":
        add_effect("pack", 40, 1, this_object());
        me("The wolves come out of the dark and run at your side.\n");
        return 1;
    case "herblore":
        me("Herb-lore is passive: your potions heal you more.\n");
        return 1;
    case "vanish":
        add_effect("sneak", 8, 1, this_object());
        flee_away();
        return 1;
    case "dreamwalk":
        this_object()->recall_to("/obj/rules"->query_race_start(query_race()));
        return 1;
    case "track":
        me("/daemon/qol_d"->scan(this_object()) || "You sense nothing.\n");
        return 1;
    case "courage": case "soothe": case "ballad": case "march": case "anthem": case "renew": case "lifeweave":
        foreach (object who in all_inventory(environment())) {
            if (!same_side(who) || who->query_hp() <= 0)
                continue;
            switch (skill) {
            case "courage": who->add_effect("bless", 15, 2 + level / 3, this_object()); break;
            case "soothe":  who->add_effect("regen", 10, 3 + level / 2, this_object()); break;
            case "ballad":  who->add_effect("ward", 15, 8 + level * 2, this_object()); break;
            case "march":   who->add_effect("wall", 10, 2 + level / 5, this_object()); who->add_effect("bless", 12, 2 + level / 4, this_object()); break;
            case "anthem":
                who->restore_health(20 + level * 3);
                who->add_effect("ward", 15, 10 + level * 2, this_object());
                who->add_effect("bless", 15, 2 + level / 3, this_object());
                break;
            case "renew":   who->restore_health(path_bonus(skill, 10 + level * 2)); break;
            case "lifeweave":
                who->restore_health(path_bonus(skill, 20 + level * 4));
                foreach (string bad in ({ "poison", "bleed", "burn", "slow", "silence" }))
                    who->remove_effect(bad);
                break;
            }
            tell_object(who, capitalize(short()) + (skill == "renew" || skill == "lifeweave" ? " restores you.\n" : " lifts you with " + (skill == "anthem" ? "an anthem" : "a song") + ".\n"));
            helped(who, 10 + level * 2);
        }
        return 1;
    case "flee":
        flee_away();
        return 1;
    }

    // everything below is an attack, which gives your position away
    count = query_effect("sneak");
    remove_effect("sneak");
    if (skill == "taunt") {
        target->taunted(this_object());
        me("You taunt " + target->short() + ".\n");
        attack(target);
        return 1;
    }
    if (skill == "whirlwind") {
        others = foes_here();
        foreach (object other in others)
            hit(other, strike_damage() + level, skill);
        return 1;
    }
    others = foes_here();
    switch (skill) {
    case "cleave":
        count = 0;
        foreach (object other in others)
            if (count < 3) {
                hit(other, strike_damage() + level + 2, skill);
                count += 1;
            }
        return 1;
    case "inferno":  foreach (object other in others) hit(other, 8 + level * 2 + random(4), skill); return 1;
    case "sunburst": foreach (object other in others) hit(other, 20 + level * 5, skill); return 1;
    case "storm":    foreach (object other in others) hit(other, 12 + level * 4, skill); return 1;
    case "requiem":  foreach (object other in others) hit(other, 8 + level * 3, skill); return 1;
    case "radiance": foreach (object other in others) hit(other, 8 + level * 3, skill); return 1;
    case "volley":   foreach (object other in others) hit(other, 5 + level * 2, skill); return 1;
    case "discord":
        foreach (object other in others) {
            afflict(other, "silence", 6, 1);
            hit(other, 2 + level, skill);
        }
        return 1;
    case "dazzle":
        foreach (object other in others)
            afflict(other, "slow", 6, 1);
        return 1;
    case "howl":
        foreach (object other in others) {
            afflict(other, "slow", 4, 1);
            afflict(other, "stun", 1, 1);
        }
        return 1;
    }
    attack(target);
    switch (skill) {
    case "bash":      hit(target, 4 + level * 2 + random(4), skill); break;
    case "backstab":  hit(target, (count ? 10 : 5) + level * 3 + random(4), skill); break;
    case "execute":   hit(target, 15 + level * 5, skill); break;
    case "charge":    afflict(target, "stun", 1, 1); hit(target, 5 + level * 2, skill); break;
    case "fireball":  hit(target, 10 + level * 3 + random(8), skill); break;
    case "smite":     hit(target, 8 + level * 3 + random(6), skill); break;
    case "frost":     afflict(target, "slow", 6, 1); hit(target, 5 + level * 2, skill); break;
    case "trip":      afflict(target, "stun", 1, 1); hit(target, 2 + level, skill); break;
    case "stun":      afflict(target, "stun", 2, 1); break;
    case "disarm":    afflict(target, "disarm", 8, 1); target->disarmed(); break;
    case "silence":   afflict(target, "silence", 6, 1); break;
    case "poison":    afflict(target, "poison", 6, 2 + level / 2); break;
    case "bleed":     afflict(target, "bleed", 4, 3 + level / 2); hit(target, 2 + level, skill); break;
    case "burn":      afflict(target, "burn", 3, 4 + level / 2); break;
    case "flurry":
        for (count = 0; count < 3; count += 1)
            hit(target, 1 + strike_damage() / 2, skill);
        break;
    case "lunge":
        count = (target->query_effect("stun") || target->query_effect("slow")) ? 150 : 100;
        hit(target, (6 + level * 3 + random(4)) * count / 100, skill);
        break;
    case "feint":      afflict(target, "exposed", 4, 40); break;
    case "bladedance":
        for (count = 0; count < 4; count += 1)
            hit(target, 1 + strike_damage() / 2, skill);
        add_effect("dodge", 3, 1, this_object());
        break;
    case "perfectcut": hit(target, 20 + level * 8 + random(6), skill); break;
    case "cheapshot":  afflict(target, "stun", 1, 1); hit(target, 2 + level * 2, skill); break;
    case "assassinate": hit(target, 15 + level * 6 + random(6), skill); break;
    case "shieldbash": afflict(target, "stun", 1, 1); hit(target, 5 + level * 2, skill); break;
    case "shoot":      hit(target, 3 + level * 3 + random(3), skill); break;
    case "snare":      afflict(target, "slow", 6, 1); hit(target, 2 + level, skill); break;
    case "mark":       afflict(target, "exposed", 10, 25); break;
    case "aimedshot":  hit(target, 8 + level * 3 + random(5), skill); break;
    case "killshot":
        count = target->query_hp() * 100 < 35 * target->query_max_hp() ? 2 : 1;
        hit(target, (20 + level * 6) * count, skill);
        break;
    case "jeer":       hit(target, 2 + level * 3 + random(3), skill); break;
    case "lullaby":
        afflict(target, "stun", 3, 1);
        calm_down(target);
        break;
    case "thorn":      afflict(target, "poison", 8, 3 + level / 2); break;
    case "hex":        afflict(target, "hex", 15, 25); break;
    case "calm":
        afflict(target, "stun", boost("calm", 2), 1);
        calm_down(target);
        break;
    case "gale":       afflict(target, "stun", 1, 1); hit(target, 6 + level * 2 + random(4), skill); break;
    case "shatter":
        count = target->query_effect("slow") ? 2 : 1;
        hit(target, (10 + level * 4 + random(6)) * count, skill);
        break;
    case "rend":       hit(target, 25 + level * 5 + random(10), skill); break;
    case "lightning":
        others = foes_here();
        hit(target, 10 + level * 3, skill);
        count = 0;
        foreach (object other in others)
            if (other != target && count < 2) {
                hit(other, 5 + level * 2, skill);
                count += 1;
            }
        break;
    }
    return 1;
}

// a calmed or sleeping foe forgets you until you strike it again
private void calm_down(object target) {
    attacker = 0;
    if (!target->is_player())
        target->calmed(this_object());
}

private void flee_away() {
    mapping exits = environment()->query_exits();
    string *ways = keys(exits);
    string way = ways[random(sizeof(ways))];
    attacker = 0;
    say(capitalize(query_name()) + " flees " + way + ".\n");
    move_object(exits[way]);
    me("You flee " + way + " to " + environment()->short() + ".\n");
}

// wimpy: the living object asks this when health falls too low
void wimpy_flee() {
    if (!trusted() && previous_object() != this_object() || hp <= 0 || ready["flee"] > time() || !environment())
        return;
    if (!sizeof(keys(environment()->query_exits())) || peaceful())
        return;
    ready["flee"] = time() + skill_table()["flee"][3];
    me(style("You panic and run!", "bold yellow") + "\n");
    flee_away();
}

// A monster's turn: maybe use a skill instead of an ordinary blow. Returns 1 if it did.
int npc_turn() {
    mapping all = skill_table();
    string *choices = ({ });
    object target = attacker;
    int buff;
    if (this_object()->is_player() || !profession || !is_foe(target) || random(2))
        return 0;
    foreach (string id in keys(all)) {
        if (member(all[id][0], profession) < 0 || level < all[id][1] || all[id][1] > 10 || ready[id] > time() || mana < all[id][2])
            continue;
        if (is_magic(id) && (query_effect("silence") || !magic_allowed()))
            continue;
        switch (id) {
        case "taunt": case "charge": case "sneak": case "backstab": case "revive": case "flee": case "guard": case "track":
        case "dreamwalk": case "herblore": case "vanish": case "cleanse": case "courage": case "soothe": case "ballad":
        case "calm": case "lullaby": case "mend": case "warding": case "foresee":
            continue;
        case "heal": case "rally":
            if (hp * 2 >= max_hp)
                continue;
            return perform(id, this_object());
        case "shield": buff = !query_effect("ward"); target = this_object(); break;
        case "aegis": buff = !query_effect("ward"); break;
        case "bless": buff = !query_effect("bless"); target = this_object(); break;
        case "focus": buff = !query_effect("bless"); break;
        case "block": buff = !query_effect(id) && objectp(worn["shield"]); break;
        case "parry": buff = !query_effect(id) && objectp(weapon); break;
        case "riposte": buff = !query_effect("parry") && objectp(weapon); break;
        case "dodge": case "wall": buff = !query_effect(id); break;
        case "steadfast": buff = !query_effect("firm"); break;
        case "bond": buff = !query_effect("pack"); break;
        case "execute": buff = attacker->query_hp() * 10 <= attacker->query_max_hp() * 3; break;
        case "disarm": buff = objectp(attacker->query_weapon()); break;
        case "silence": buff = "/daemon/class_d"->has_tag(attacker->query_profession(), "caster"); break;
        case "frost": case "snare": case "dazzle": buff = !attacker->query_effect("slow"); break;
        case "stun": case "trip": buff = !attacker->query_effect("stun"); break;
        case "poison": case "bleed": case "burn": buff = !attacker->query_effect(id); break;
        case "thorn": buff = !attacker->query_effect("poison"); break;
        case "hex": buff = !attacker->query_effect("hex"); break;
        case "feint": case "mark": buff = !attacker->query_effect("exposed"); break;
        case "shieldbash": buff = objectp(worn["shield"]); break;
        default: buff = 1;
        }
        if (buff)
            choices += ({ id });
    }
    if (!sizeof(choices))
        return 0;
    target = attacker;
    string choice = choices[random(sizeof(choices))];
    if (choice == "shield" || choice == "bless" || choice == "heal")
        target = this_object();
    return perform(choice, target);
}
