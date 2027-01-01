// Classes, races and fighting skills, shared by players and monsters.
inherit "std/living";

string profession;              // one of the classes in /etc/classes.txt
string race;                    // one of the peoples in /etc/races.txt (empty: human, and still free to choose)
string *also = ({ });           // further classes, where game.txt allows more than one (max_classes)
mapping ranks = ([ ]);          // skill : 0..100, where game.txt has skill_ranks|on: skills get better with use
string discipline;              // a class with the "discipline" tag picks one once (see /etc/disciplines.txt)
// ---------- attributes ----------
// Might (blows), Agility (slipping aside), Vigor (health), Intellect (mana), Spirit (healing and recovery).
// Everyone starts at 10, plus what their people and class give; each level after the first earns one point to
// put into any of them with "train <attribute>".
mapping trained = ([ ]);
string *query_attributes() { return "/daemon/body_d"->query_attributes(); }
int query_attr(string what) {
    int n = "/obj/rules"->tune("attr_base", 10);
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
    int earned = (level - 1) * "/obj/rules"->tune("attr_points_per_level", 1);
    return earned > spent ? earned - spent : 0;
}
nosave mapping ready = ([ ]);   // skill : when it can be used again
nosave mapping table;
nosave int scaled;

string query_profession() { return profession; }

// ----- what kind of character model this game has (see "The character" in docs/making-your-game.md) -----
int has_classes() { return "/daemon/config_d"->feature("classes"); }
int has_races() { return "/daemon/config_d"->feature("races"); }
int has_levels() { return "/daemon/config_d"->feature("levels"); }
// every class of this character, the first chosen first
string *query_classes() { return profession ? ({ profession }) + (also || ({ })) : ({ }); }
// may this character use a skill meant for these classes?
int may_use(string *meant) {
    if (this_object()->is_player() && !has_classes())
        return 1;
    foreach (string id in query_classes())
        if (member(meant, id) >= 0)
            return 1;
    return 0;
}
int query_rank(string skill) { return ranks ? ranks[skill] : 0; }
// the name of this character's people, or "" in a game without any
string race_name() {
    mixed folk = query_races()[query_race()];
    return folk ? folk[5] : "";
}
private void practise(string skill) {
    if (!this_object()->is_player() || "/daemon/config_d"->get("skill_ranks") != "on" || ranks[skill] >= 100)
        return;
    if ("/obj/rules"->one_in("skill_practice_one_in", 3) && random(100) >= ranks[skill]) {
        ranks[skill] = ranks[skill] + 1;
        "/daemon/message_d"->send(this_object(), "skill_rank_up", ({ skill, ranks[skill] }));
    }
}
// a character starts over (permadeath)
void forget_self() {
    if (previous_object() != this_object() && !trusted())
        return;
    profession = 0;
    also = ({ });
    race = 0;
    discipline = 0;
    ranks = ([ ]);
    trained = ([ ]);
    ready = ([ ]);
    effects = ([ ]);
}
string query_race() { return race ? race : "/daemon/class_d"->query_default_race(); }

int born_resist(string type) {
    mixed folk;
    if (!this_object()->is_player())
        return 0;
    folk = query_races()[query_race()];
    return folk && folk[3] ? folk[3][type] : 0;
}

// the classes a people may take (all of them when there are no peoples)
private int may_take(string id) {
    mixed folk = query_races()[query_race()];
    return !folk || member(folk[4], id) >= 0;
}

// lower case, letters only: "Battle-mage" and "battlemage" are the same word; an alias in
// /etc/classes.txt (an old name for a class) gives its class.
string class_id(string text) {
    return "/daemon/class_d"->resolve(text);
}

// id : ({ base health, per level, base mana, per level, description, name shown }), from /etc/classes.txt
mapping query_professions() { return "/daemon/class_d"->query_professions(); }

// "a Guardian", "an Elf" (a or an, by the first letter of the name)
string a_class(string id) {
    string name = class_name(id);
    return "/daemon/message_d"->text(member(({ 'A', 'E', 'I', 'O', 'U' }), name[0]) >= 0 ? "skills_an" : "skills_a", ({ })) + name;
}

string class_name(string id) {
    mixed info = query_professions()[id];
    return info ? info[5] : (id ? id : "/daemon/message_d"->text("word_adventurer", ({ })));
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

// the skills of this one's classes
string *own_skills() { return filter(keys(skill_table()), (: may_use(skill_table()[$1][0]) :)); }

void skill_commands() {
    foreach (string verb in keys(skill_table()))
        add_action("use_skill", verb);
    add_action("discipline_cmd", "/obj/rules"->tune_text("discipline_word", "discipline"));
}

// health and mana that go with the class, race and level
void set_stats() {
    mixed stats, folk;
    if (profession)
        profession = class_id(profession);
    stats = query_professions()[profession];
    folk = query_races()[query_race()];
    max_hp = "/daemon/pool_d"->base_max(this_object(), "health", stats ? stats[0] + (level - 1) * stats[1] : 50 + (level - 1) * 10);
    max_mana = "/daemon/pool_d"->base_max(this_object(), "mana", stats ? stats[2] + (level - 1) * stats[3] : 20 + (level - 1) * 5);
    // what the attributes add to health and mana is in rules.txt (attr_hp_percent, attr_mana_percent)
    max_hp = max_hp * "/daemon/body_d"->figure(this_object(), "attr_hp_percent", "100") / 100;
    max_mana = max_mana * "/daemon/body_d"->figure(this_object(), "attr_mana_percent", "100") / 100;
    if (folk) {
        max_hp = max_hp * (100 + folk[0]) / 100;
        max_mana = max_mana * (100 + folk[1]) / 100;
    }
    // (whatever the formulas say, someone has a little health, and no less than no mana)
    max_hp = max("/daemon/event_d"->adjust("max_health", max_hp, this_object()), 1);
    max_mana = max("/daemon/event_d"->adjust("max_mana", max_mana, this_object()), 0);
    hp = max_hp;
    mana = max_mana;
    fill_pools();
}

// "55/55 hp 22/22 mp" for the prompt, or "health 55/55, mana 22/22" in words
string pool_text(int short_form) {
    string *parts = ({ });
    foreach (string id in "/daemon/pool_d"->query_ids()) {
        if (!query_max_pool(id))
            continue;
        if (short_form)
            parts += ({ query_pool(id) + "/" + query_max_pool(id) + " " + "/daemon/pool_d"->query_short(id) });
        else
            parts += ({ "/daemon/pool_d"->query_name(id) + " " + query_pool(id) + "/" + query_max_pool(id) });
    }
    return implode(parts, short_form ? " " : ", ");
}

private int class_cmd(string arg) {
    mapping all = query_professions();
    string id = class_id(arg);
    if (query_verb() == "classes" || !arg) {
        write(profession && all[profession] ? "/daemon/message_d"->text("skills_you_are", ({ a_class(profession) })) + "\n" : "/daemon/message_d"->text("skills_choose_with_class_name", ({ })) + "\n");
        foreach (string each in keys(all))
            write(sprintf("  %-12s %s%s\n", all[each][5], all[each][4], !may_take(each) ? "/daemon/message_d"->text("skills_not_for_your_people", ({ })) : ""));
        return 1;
    }
    // (whoever has a class that the game does not have any more may choose again)
    if (profession && all[profession] && (sizeof(query_classes()) >= "/daemon/config_d"->get_int("max_classes", 1) || member(query_classes(), id) >= 0))
        return notify_fail("/daemon/message_d"->text("skill_you_are_already", ({ a_class(profession) })) + "\n");
    if (!all[id] || hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_there_is_no_such", ({  })) + "\n");
    if (!may_take(id))
        return notify_fail("/daemon/message_d"->text("skills_the_do_not_follow", ({ query_races()[query_race()][5] })) + "\n");
    if (profession && all[profession])
        also = (also || ({ })) + ({ id });     // health and mana stay those of the first class
    else
        profession = id;
    set_stats();
    write("/daemon/message_d"->text("skills_you_are_now_type", ({ a_class(id) })) + "\n");
    return 1;
}

private int race_cmd(string arg) {
    mapping all = query_races();
    string id = class_id(arg);
    string *names = ({ });
    if (!arg || query_verb() == "races") {
        write(race && all[race] ? "/daemon/message_d"->text("skills_you_are", ({ race_name() })) + "\n" : "/daemon/message_d"->text("skills_choose_with_race_name", ({ (all[query_race()] ? "/daemon/message_d"->text("skills_until_then_you_count", ({ all[query_race()][5] })) : "") })) + "\n");
        foreach (string each in sort_array(keys(all), 1)) {
            names = ({ });
            foreach (string c in all[each][4])
                names += ({ class_name(c) });
            write("/daemon/message_d"->text("skills_classes", ({ all[each][5], all[each][2], implode(names, ", ") })) + "\n");
        }
        return 1;
    }
    if (race && all[race])
        return notify_fail("/daemon/message_d"->text("skill_you_are_already", ({ all[race][5] })) + "\n");
    if (!all[id])
        return notify_fail("/daemon/message_d"->text("skill_there_is_no_such2", ({  })) + "\n");
    if (profession && query_professions()[profession] && member(all[id][4], profession) < 0)
        return notify_fail("/daemon/message_d"->text("skills_the_do_not_follow2", ({ all[id][5], class_name(profession) })) + "\n");
    race = id;
    set_stats();
    write("/daemon/message_d"->text("skills_you_are_now", ({ all[id][5], all[id][2] })) + "\n");
    return 1;
}

// a discipline, chosen once by a class with the "discipline" tag; they are listed in /etc/disciplines.txt
private int discipline_cmd(string arg) {
    string *all = "/daemon/class_d"->query_disciplines();
    int need = "/obj/rules"->tune("discipline_level", 10);
    string list = "";
    string word = "/obj/rules"->tune_text("discipline_word", "discipline");
    if (!"/daemon/class_d"->has_tag(profession, "discipline"))
        return notify_fail("/daemon/message_d"->text("skill_your_class_does_not", ({  })) + "\n");
    foreach (string id in all)
        list += (list == "" ? "" : "\n") + "  " + id + ": " + "/daemon/class_d"->query_discipline_text(id);
    if (!arg) {
        write(discipline ? "/daemon/message_d"->text("skills_you_follow_the", ({ discipline, word })) + "\n" : "/daemon/message_d"->text("skills_choose_with_name_from", ({ word, need, list })) + "\n");
        return 1;
    }
    if (discipline)
        return notify_fail("/daemon/message_d"->text("skill_you_already_follow_the", ({ discipline })) + "\n");
    if (level < need)
        return notify_fail("/daemon/message_d"->text("skill_you_need_level_to", ({ need })) + "\n");
    arg = lower_case(arg);
    if (member(all, arg) < 0)
        return notify_fail(word + " " + implode(all, "|") + "\n");
    discipline = arg;
    write("/daemon/message_d"->text("skills_you_take_the", ({ arg, word })) + "\n");
    return 1;
}

// attributes, and train <attribute> to spend a point
private int attr_cmd(string arg) {
    string a;
    if (query_verb() == "train") {
        if (!arg || member(query_attributes(), a = lower_case(arg)) < 0)
            return notify_fail("/daemon/message_d"->text("skills_train_which", ({ implode(query_attributes(), ", ") })) + "\n");
        if (!attr_points_left())
            return notify_fail("/daemon/message_d"->text("skill_you_have_no_points", ({  })) + "\n");
        if (trained[a] >= "/obj/rules"->tune("attr_train_max", 10))
            return notify_fail("/daemon/message_d"->text("skill_you_can_t_train", ({ a })) + "\n");
        trained[a] += 1;
        set_stats();
        write("/daemon/message_d"->text("skills_your_rises_to", ({ a, query_attr(a) })) + "\n");
        return 1;
    }
    foreach (a in query_attributes())
        write(sprintf("  %-10s %2d%s\n", capitalize(a), query_attr(a), trained[a] ? "/daemon/message_d"->text("skills_trained", ({ trained[a] })) : ""));
    write(attr_points_left() ? "/daemon/message_d"->text("skills_you_have_point_s", ({ attr_points_left() })) + "\n" : "/daemon/message_d"->text("skills_no_points_to_spend", ({ })) + "\n");
    return 1;
}

private int skills_cmd(string arg) {
    mapping all = skill_table();
    string *order = ({ });
    if (has_classes() && !profession)
        return notify_fail("/daemon/message_d"->text("skill_choose_a_class_first", ({  })) + "\n");
    foreach (string id in own_skills())
        order += ({ sprintf("%09d %s", all[id][1], id) });
    // by level, and by name within one
    foreach (string row in sort_array(order, 1)) {
        string id = row[10..];
        int need = all[id][1];
        if (need <= "/obj/rules"->query_max_level())
            write(sprintf("%s %s (%s%s%s): %s\n", !has_levels() || level >= need ? "*" : " ", id, has_levels() ? "/daemon/message_d"->text("skills_level", ({ need })) : "",
                              cost_of(id) ? cost_of(id) + " " + "/daemon/pool_d"->query_name(all[id][5]) : "/daemon/message_d"->text("skills_free", ({ })), query_rank(id) ? "/daemon/message_d"->text("skills_rank", ({ query_rank(id) })) : "", all[id][4]));
    }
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
    // a game without mana (see /etc/pools.txt): what would cost it is free
    if (skill_table()[skill][5] == "mana" && !"/daemon/pool_d"->is_pool("mana"))
        return 0;
    int base = skill_table()[skill][2], percent = 100 + perk("cost", skill);
    return base < 1 || percent < 1 ? 0 : max(base * percent / 100, 1);
}

// skills are stronger with a chosen discipline: perks of kind "amount" (percent), see /etc/disciplines.txt
private int path_bonus(string skill, int amount) {
    int pct = perk("amount", skill);   // peoples and classes may give amount perks too
    foreach (string tag in ({ skill }) + "/daemon/class_d"->query_skill_tags(skill))
        pct += "/daemon/class_d"->discipline_perk(discipline, "amount:" + tag);
    if (this_object()->is_player() && query_rank(skill))
        pct += "/obj/rules"->formula("skill_rank_percent", ([ "rank": query_rank(skill), "level": level ]), query_rank(skill) / 2);
    return amount * (100 + pct) / 100;
}

// ----- finding targets -----

int same_side(object ob) {
    return living(ob) && ob->query_side() == query_side();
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

nosave private object at_work;       // the thing whose effect this is, when it is no skill
private void hit(object target, int damage, string how) {
    if (!is_foe(target))
        return;
    if (!this_object()->is_player())
        damage = damage * "/obj/rules"->tune("npc_skill_damage_percent", 60) / 100;
    damage = "/daemon/effect_d"->percent(this_object(), "dealt", damage);
    damage = max("/daemon/effect_d"->own_damage(this_object(), "dealt", damage, target), 0);
    damage = path_bonus(how, damage);
    if (at_work)
        me("/daemon/message_d"->text("item_hit", ({ capitalize(at_work->short()), target->short(), damage })) + "\n");
    else
        me("/daemon/message_d"->text("skill_hit", ({ how, target->short(), damage })) + "\n");
    target->take_hit(damage, this_object(), damage_kind(how));
}

private void afflict(object target, string what, int duration, int strength) {
    if (!is_foe(target))
        return;
    target->add_effect(what, duration, strength, this_object());
    target->credit(this_object());
    me("/daemon/message_d"->text("skill_afflict", ({ capitalize(target->short()), what })) + "\n");
}

private void helped(object who, int amount) {
    foreach (object ob in all_inventory(environment())) {
        if (!is_foe(ob) || !ob->query_kind())
            continue;
        if (ob->query_attacker() == who || who->query_attacker() == ob)
            ob->supported(this_object(), amount);
    }
}

private int is_magic(string skill) { return member("/daemon/class_d"->query_skill_tags(skill), "magic") >= 0; }   // the "magic" tag in /etc/skills.txt

// a room can forbid magic with set_prop("no_magic", 1)
private int magic_allowed() {
    object here = environment();
    return !here || !here->query_prop("no_magic");
}

// ----- using a skill -----

private string current_skill;
nosave private string way_ready;     // for "flee": the way that was found open
nosave private int let_go;           // for "recall": the room was asked and did not mind
private string goes_ahead(mixed fx);
private int was_hidden;      // were you unseen when this skill began? (it ends the moment you strike)
private int last_got;        // the health the last heal gave, for %a in a text
private void calm_down(object target);
private void flee_away();
private int perform(string skill, mixed target);
private void carry_out(string id, mixed fx, mixed target);
private int has_step(mixed steps, string word);

// the numbers a formula in /etc/skill_effects.txt may use, for this skill on this subject
private int figure(string text, object subject) {
    mapping vars = ([ "level": level, "rank": query_rank(current_skill), "hp": hp, "max_hp": max_hp, "mana": mana, "max_mana": max_mana, "hidden": was_hidden ]);
    if (strsrch(text, "strike") >= 0)
        vars["strike"] = strike_damage();
    foreach (string a in query_attributes())
        vars[a] = query_attr(a);
    foreach (string id in "/daemon/pool_d"->query_others()) {
        vars[id] = query_pool(id);
        vars["max_" + id] = query_max_pool(id);
    }
    if (subject && living(subject)) {
        vars["t_hp"] = subject->query_hp();
        vars["t_max_hp"] = subject->query_max_hp();
        vars["t_level"] = subject->query_level();
    }
    if (strsrch(text, "me_") >= 0 || strsrch(text, "t_") >= 0)
        foreach (string fx in "/daemon/effect_d"->query_names()) {
            if (strsrch(text, "me_" + fx) >= 0)
                vars["me_" + fx] = query_effect(fx);
            if (strsrch(text, "t_" + fx) >= 0)
                vars["t_" + fx] = subject && living(subject) ? subject->query_effect(fx) : 0;
        }
    return "/daemon/formula_d"->calc(text, vars);
}

// for the words of /etc/skill_words.txt: a formula worked out for this skill
int work_out(string text, object subject) { return figure(text, subject); }

// what the target of this kind of skill is: ({ object, 0 }) or ({ 0, message key, parts })
private mixed pick(string kind, string arg, string skill) {
    object target;
    switch (kind) {
    case "foe":
        if (peaceful())
            return ({ 0, "skill_fighting_is_not_allowed", ({ }) });
        target = foe(arg);
        return target ? ({ target, 0 }) : ({ 0, "skill_use_on_what", ({ skill }) });
    case "area":
        if (peaceful())
            return ({ 0, "skill_fighting_is_not_allowed", ({ }) });
        if (!sizeof(foes_here()))
            return ({ 0, "skill_there_is_nothing_here", ({ }) });
        return ({ 0, 0 });
    case "ally":
        target = ally(arg);
        return target ? ({ target, 0 }) : ({ 0, "skill_there_is_no_such3", ({ }) });
    case "other":
        target = arg ? ally(arg) : 0;
        return target && target != this_object() ? ({ target, 0 }) : ({ 0, "skill_guard_whom_guard_ally", ({ }) });
    case "fallen":
        if (arg)
            target = find_player(lower_case(arg));
        return target && target->query_fell() == file_name(environment()) ? ({ target, 0 }) : ({ 0, "skill_nobody_by_that_name", ({ }) });
    case "self":
        return ({ this_object(), 0 });
    case "party":
        return ({ 0, 0 });
    }
    // one of the game's own: a word of /etc/skill_words.txt
    mixed f = "/daemon/class_d"->query_skill_word("target", kind);
    mixed found = f ? call_other(f[0], f[1], this_object(), arg, skill) : 0;
    if (pointerp(found) && sizeof(found) && stringp(found[0]))
        return ({ 0, found[0], sizeof(found) > 1 ? found[1] : ({ }) });
    if (pointerp(found))
        found = filter(found, (: objectp($1) && living($1) :));
    return found && (!pointerp(found) || sizeof(found)) ? ({ found, 0 }) : ({ 0, "skill_nobody_to_use_it_on", ({ skill }) });
}

// the conditions in the "needs" column; the message key of the first one not met, or 0
private string unmet(string *needs, object target) {
    foreach (string need in needs) {
        string word = need, number = 0;
        sscanf(need, "%s:%s", word, number);
        switch (word) {
        case "shield":
            if (!worn["shield"] || environment(worn["shield"]) != this_object())
                return "skill_you_need_to_wear";
            break;
        case "weapon":
            if (!weapon || environment(weapon) != this_object())
                return "skill_you_need_to_wield";
            break;
        case "exits":
            if (!sizeof(environment()->ways_open(this_object())))
                return "skill_there_is_nowhere_to";
            break;
        case "hurt":
            if (target && target->query_hp() * 100 > target->query_max_hp() * to_int(number))
                return "skill_it_isn_t_hurt";
            break;
        case "fresh":
            if (attacker && environment(attacker) == environment())
                return "skill_you_are_already_fighting";
            break;
        case "unseen":
            if (!has_effect_kind("hidden") && target && target->query_attacker() == this_object())
                return "skill_it_is_watching_you";
            break;
        case "hidden":
            if (!has_effect_kind("hidden"))
                return "skill_you_must_strike_from";
            break;
        default: {
                mixed f = "/daemon/class_d"->query_skill_word("need", word);
                string no = f ? call_other(f[0], f[1], this_object(), target, number) : 0;
                if (no)
                    return no;
            }
        }
    }
    return 0;
}

private int use_skill(string arg) {
    string skill = query_verb();
    mixed info = skill_table()[skill];
    mixed fx = "/daemon/class_d"->query_effect_steps(skill);
    mixed found;
    string problem;
    mixed target;       // an object, or several of them for a target word of the game's own
    if (hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (has_classes() && !profession)
        return notify_fail("/daemon/message_d"->text("skill_choose_a_class_first", ({  })) + "\n");
    if (!may_use(info[0]))
        return notify_fail("/daemon/message_d"->text("skill_a_can_t", ({ profession, skill })) + "\n");
    if (has_levels() && level < info[1])
        return notify_fail("/daemon/message_d"->text("skill_you_need_level_for", ({ info[1], skill })) + "\n");
    if (is_magic(skill) && !magic_allowed())
        return notify_fail("/daemon/message_d"->text("skill_magic_does_not_work", ({  })) + "\n");
    if (ready[skill] > time())
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_use", ({ skill })) + "\n");
    if (query_pool(info[5]) < cost_of(skill))
        return notify_fail("/daemon/message_d"->text(info[5] == "mana" ? "skill_not_enough_mana" : "skill_not_enough_pool", ({ "/daemon/pool_d"->query_name(info[5]) })) + "\n");
    if (has_effect_kind("skip"))
        return notify_fail("/daemon/message_d"->text("skill_you_are_stunned", ({  })) + "\n");
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("skill_you_are_asleep_wake", ({  })) + "\n");
    if (position == "resting")
        position = "standing";
    if (has_effect_kind("no_magic") && is_magic(skill))
        return notify_fail("/daemon/message_d"->text("skill_you_are_silenced", ({  })) + "\n");
    if (!fx)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");

    // check the target and the conditions before anything is spent
    found = pick(fx[0], arg, skill);
    if (found[1])
        return notify_fail("/daemon/message_d"->text(found[1], found[2]) + "\n");
    target = found[0];
    problem = "/daemon/event_d"->may("skill", this_object(), skill, objectp(target) ? target : 0);
    if (problem)
        return notify_fail(problem);
    problem = unmet(fx[2], objectp(target) ? target : 0);
    if (problem)
        return notify_fail("/daemon/message_d"->text(problem, ({ })) + "\n");
    problem = goes_ahead(fx);
    if (problem)
        return notify_fail(problem);
    if (!perform(skill, target))
        return 0;
    if (this_object()->is_player())
        take_turn(1);
    if (this_object()->is_player())
        "/daemon/event_d"->emit("skill", environment(), this_object(), skill, objectp(target) ? target : 0);
    return 1;
}

// the last thing that is asked, before it costs anything: a way to flee, and whether the room lets go of us. 0: go ahead
private string goes_ahead(mixed fx) {
    way_ready = 0;
    let_go = 0;
    if (has_step(fx[1], "recall")) {
        string no = "/daemon/event_d"->may("recall", this_object(), "/obj/rules"->query_race_start(query_race()));
        if (no)
            return no;
        let_go = 1;
    }
    if (has_step(fx[1], "flee")) {
        way_ready = environment()->way_out(this_object());
        if (!way_ready)
            return "/daemon/message_d"->text("skill_there_is_nowhere_to", ({ })) + "\n";
    }
    return 0;
}

// ----- a thing at work: a scroll, a wand, a strong drink -----
// What it does is a row of /etc/item_effects.txt, written like a skill's but without a class, a level or a cost. Gives 0 when it is done,
// or the text that says why not.
string work_thing(object thing, string id, string arg) {
    mixed fx, found;
    string problem;
    if (!id)
        return 0;
    if (!trusted() || !objectp(thing) || !environment())
        return "";
    // what a wizard made is not the game's own yet: else a workshop would hand out blessings
    if ("/daemon/event_d"->is_wizards(thing))
        return "/daemon/message_d"->text("item_wizards_effect", ({ })) + "\n";
    fx = "/daemon/class_d"->query_item_effect(id);
    if (!fx)
        return "/daemon/message_d"->text("item_nothing_happens", ({ })) + "\n";
    if (hp <= 0)
        return "/daemon/message_d"->text("skill_you_can_t_do", ({ })) + "\n";
    if (has_effect_kind("skip"))
        return "/daemon/message_d"->text("skill_you_are_stunned", ({ })) + "\n";
    if (position == "sleeping")
        return "/daemon/message_d"->text("skill_you_are_asleep_wake", ({ })) + "\n";
    found = pick(fx[0], arg, thing->short());
    if (found[1])
        return "/daemon/message_d"->text(found[1], found[2]) + "\n";
    problem = unmet(fx[2], objectp(found[0]) ? found[0] : 0);
    if (problem)
        return "/daemon/message_d"->text(problem, ({ })) + "\n";
    problem = goes_ahead(fx);
    if (problem)
        return problem;
    if (position == "resting")
        position = "standing";
    set_heart_beat(1);
    at_work = thing;
    carry_out(id, fx, found[0]);
    at_work = 0;
    return 0;
}

private int has_step(mixed steps, string word) {
    foreach (string *st in steps)
        if (st[0] == word)
            return 1;
    return 0;
}

private string say_words(string *words, object who) {
    string text = implode(words, " ");
    text = implode(explode(text, "%t"), who == this_object() ? "/daemon/message_d"->text("word_you", ({ })) : who->short());
    text = implode(explode(text, "%r"), who == this_object() ? "/daemon/message_d"->text("word_yourself", ({ })) : who->short());
    text = implode(explode(text, "%a"), "" + last_got);
    return implode(explode(text, "%c"), capitalize(short()));
}

// the rest of a step after its first word, as one formula
private string formula_of(string *st, int from) { return implode(st[from..], " "); }

// the steps of a skill (see /etc/skill_effects.txt) on one subject: the target, an ally, each foe, each friend
private void run_steps(mixed steps, object who) {
    int mine = who == this_object();
    foreach (string *st in steps) {
        string w = st[0];
        if (w == "hit") {
            int amount = to_int(st[1]) + to_int(st[2]) * level;
            if (to_int(st[3]) > 0)
                amount += random(to_int(st[3]));
            if (sizeof(st) > 5 && who->query_effect(st[5]))
                amount = amount * to_int(st[4][1..]);
            hit(who, amount, current_skill);
        } else if (w == "dmg")
            hit(who, figure(formula_of(st, 1), who), current_skill);
        else if (w == "hits") {
            for (int n = to_int(st[1]); n > 0; n -= 1)
                hit(who, figure(formula_of(st, 2), who), current_skill);
        } else if (w == "splash") {
            int left = to_int(st[1]);
            foreach (object other in foes_here())
                if (other != who && left > 0) {
                    hit(other, figure(formula_of(st, 2), other), current_skill);
                    left -= 1;
                }
        } else if (w == "afflict")
            afflict(who, st[1], to_int(st[2]) + perk("power", current_skill), to_int(st[3]) + (to_int(st[4]) ? level / to_int(st[4]) : 0));
        else if (w == "calm")
            calm_down(who);
        else if (w == "restore") {
            last_got = who->query_hp();
            who->restore_health("/daemon/event_d"->adjust("heal", path_bonus(current_skill, to_int(st[1]) + to_int(st[2]) * level), who));
            last_got = who->query_hp() - last_got;
        } else if (w == "heal") {
            last_got = who->query_hp();
            who->restore_health("/daemon/event_d"->adjust("heal", path_bonus(current_skill, figure(formula_of(st, 1), who)), who));
            last_got = who->query_hp() - last_got;
        } else if (w == "pool")
            who->change_pool(st[1], figure(formula_of(st, 2), who));
        else if (w == "buff")
            who->add_effect(st[1], to_int(st[2]), path_bonus(current_skill, to_int(st[3]) + to_int(st[4]) * level), this_object());
        else if (w == "buffdiv")
            who->add_effect(st[1], to_int(st[2]), path_bonus(current_skill, to_int(st[3]) + level / to_int(st[4])), this_object());
        else if (w == "give")
            who->add_effect(st[1], to_int(st[2]) + perk("power", current_skill), figure(formula_of(st, 3), who), this_object());
        else if (w == "self")
            add_effect(st[1], to_int(st[2]) + perk("power", current_skill), figure(formula_of(st, 3), who), this_object());
        else if (w == "cleanse") {
            foreach (string bad in explode("/obj/rules"->tune_text("cleansed_effects", "poison,bleed,burn,slow,silence"), ","))
                who->remove_effect(bad);
        } else if (w == "taunt")
            who->taunted(this_object());
        else if (w == "disarm")
            who->disarmed();
        else if (w == "revive")
            who->revive();
        else if (w == "flee")
            flee_away();
        else if (w == "unfight")
            attacker = 0;
        else if (w == "recall")
            whisked("/obj/rules"->query_race_start(query_race()));
        else if (w == "scan")
            me("/daemon/qol_d"->scan(this_object()) || "/daemon/message_d"->text("skills_you_sense_nothing", ({ })) + "\n");
        else if (w == "note")
            me("/daemon/message_d"->text(st[1], ({ who->short(), capitalize(short()), last_got, current_skill })) + "\n");
        else if (w == "msg") {
            if (!mine || !has_step(steps, "msgself"))
                me(say_words(st[1..], who) + "\n");
        } else if (w == "msgself") {
            if (mine)
                me(say_words(st[1..], who) + "\n");
        } else if (w == "tell")
            tell_object(who, say_words(st[1..], who) + "\n");
        else if (w == "telloth") {
            if (!mine)
                tell_object(who, say_words(st[1..], who) + "\n");
        } else if (w == "helped")
            helped(who, st[1] == "actual" ? last_got : to_int(st[1]) + to_int(st[2]) * level);
        else {
            // not built in: a word of /etc/skill_words.txt
            mixed f = "/daemon/class_d"->query_skill_word("step", w);
            if (f)
                call_other(f[0], f[1], this_object(), who, st[1..], current_skill);
        }
    }
}

private int perform(string skill, mixed target) {
    mixed info = skill_table()[skill];
    if (!this_object()->is_player())
        "/daemon/message_d"->send_room(environment(), "skill_monster_uses", ({ capitalize(short()), skill }), this_object());
    current_skill = skill;
    practise(skill);
    change_pool(info[5], -cost_of(skill));
    ready[skill] = time() + info[3] * (100 + perk("cooldown", skill)) / 100;   // perks of kind "cooldown", in percent
    set_heart_beat(1);
    carry_out(skill, "/daemon/class_d"->query_effect_steps(skill), target);
    return 1;
}

// the steps of a skill or a thing, on whoever it is for
private void carry_out(string id, mixed fx, mixed target) {
    object *others;
    current_skill = id;
    last_got = 0;
    was_hidden = 0;

    // an attack gives your position away
    if (fx[0] == "foe" || fx[0] == "area") {
        was_hidden = has_effect_kind("hidden") ? 1 : 0;
        "/daemon/effect_d"->broken_by_attack(this_object());
    }
    if (fx[0] == "party") {
        foreach (object who in all_inventory(environment()))
            if (same_side(who) && who->query_hp() > 0)
                run_steps(fx[1], who);
    } else if (fx[0] == "area") {
        others = foes_here();
        if (fx[4] && sizeof(others) > fx[4])
            others = others[0..fx[4] - 1];
        foreach (object other in others)
            run_steps(fx[1], other);
    } else if (pointerp(target)) {
        foreach (object other in target)
            if (objectp(other))
                run_steps(fx[1], other);
    } else {
        if (fx[0] == "foe")
            attack(target);
        run_steps(fx[1], target);
    }
    way_ready = 0;
    let_go = 0;
}

// a calmed or sleeping foe forgets you until you strike it again
private void calm_down(object target) {
    attacker = 0;
    if (!target->is_player())
        target->calmed(this_object());
}

private void whisked(string home);
private void flee_away() {
    object from = environment();
    string way = way_ready || from->way_out(this_object()), path;
    way_ready = 0;
    if (!way) {
        me("/daemon/message_d"->text("skill_there_is_nowhere_to", ({ })) + "\n");
        return;
    }
    path = from->query_exit(way);
    attacker = 0;
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    "/daemon/message_d"->say_of(this_object(), "/daemon/direction_d"->opposite(way) ? "skills_flees" : "skills_flees_by", ({ capitalize(query_name()), way }));
    move_object(path);
    me("/daemon/message_d"->text("skills_you_flee_to", ({ way, environment()->short() })) + "\n");
    this_object()->see_room();
    "/daemon/event_d"->emit("enter", environment(), this_object(), from);
}

// back home by a skill, unless the place holds on to us
private void whisked(string home) {
    string no = let_go ? 0 : "/daemon/event_d"->may("recall", this_object(), home);
    let_go = 0;
    if (no)
        me(no);
    else
        this_object()->recall_to(home);
}

// wimpy: the living object asks this when health falls too low
void wimpy_flee() {
    if (!trusted() && previous_object() != this_object() || hp <= 0 || ready["flee"] > time() || !environment())
        return;
    if (peaceful())
        return;
    way_ready = environment()->way_out(this_object());
    if (!way_ready)
        return;
    ready["flee"] = time() + skill_table()["flee"][3];
    me("/daemon/message_d"->text("skill_panic_run", ({ })) + "\n");
    flee_away();
}

// the conditions in the "npc" column that say when a monster should use a skill; 1 if they all hold
private int npc_wants(string *conditions, object foe) {
    foreach (string condition in conditions) {
        string word = condition, what = 0;
        sscanf(condition, "%s:%s", word, what);
        switch (word) {
        case "never": return 0;
        case "hurt": if (hp * 2 >= max_hp) return 0; break;
        case "no": if (query_effect(what)) return 0; break;
        case "foe_no": if (foe->query_effect(what)) return 0; break;
        case "shield": if (!objectp(worn["shield"])) return 0; break;
        case "weapon": if (!objectp(weapon)) return 0; break;
        case "foe_weapon": if (!objectp(foe->query_weapon())) return 0; break;
        case "foe_hurt": if (foe->query_hp() * 10 > foe->query_max_hp() * 3) return 0; break;
        case "foe_caster": if (!"/daemon/class_d"->has_tag(foe->query_profession(), "caster")) return 0; break;
        default: {
                mixed f = "/daemon/class_d"->query_skill_word("npc", word);
                if (f && !call_other(f[0], f[1], this_object(), foe, what))
                    return 0;
            }
        }
    }
    return 1;
}

// can it be used now? (the wait, the cost, and whether magic works here)
private int npc_can(string id) {
    mixed info = skill_table()[id];
    return ready[id] <= time() && query_pool(info[5]) >= info[2] && !(is_magic(id) && (has_effect_kind("no_magic") || !magic_allowed()));
}

// A monster uses this skill now, whatever class it has ("use" in /etc/tactics.txt): on a foe, itself or a friend. 1 when it did
int npc_use(string id, object on) {
    mixed fx = skill_table()[id] ? "/daemon/class_d"->query_effect_steps(id) : 0;
    if (this_object()->is_player() || !trusted() && !"/daemon/behaviour_d"->at_home(this_object()))
        return 0;
    if (!fx || member(fx[3], "never") >= 0 || !npc_can(id) || !objectp(on) || environment(on) != environment() || on->query_hp() <= 0)
        return 0;
    if (fx[0] == "foe" ? !is_foe(on) : fx[0] == "area" ? !sizeof(foes_here()) : !same_side(on))
        return 0;
    return perform(id, on);
}

// A monster's turn: maybe use a skill instead of an ordinary blow. Returns 1 if it did.
int npc_turn() {
    mapping all = skill_table();
    string *choices = ({ });
    int most = "/obj/rules"->tune("npc_skill_level_most", 10);
    object target = attacker;
    mixed fx;
    if (this_object()->is_player() || !profession || !is_foe(target) || random(100) >= "/obj/rules"->tune("npc_skill_percent", 50))
        return 0;
    foreach (string id in keys(all)) {
        if (member(all[id][0], profession) < 0 || level < all[id][1] || most && all[id][1] > most || !npc_can(id))
            continue;
        fx = "/daemon/class_d"->query_effect_steps(id);
        if (!fx || !npc_wants(fx[3], attacker))
            continue;
        if (member(fx[3], "hurt") >= 0)      // a monster that is hurt heals at once
            return perform(id, this_object());
        choices += ({ id });
    }
    if (!sizeof(choices))
        return 0;
    string choice = choices[random(sizeof(choices))];
    fx = "/daemon/class_d"->query_effect_steps(choice);
    if ("/daemon/class_d"->query_skill_word("target", fx[0])) {
        mixed found = pick(fx[0], 0, choice);
        return found[1] ? 0 : perform(choice, found[0]);
    }
    target = member(({ "ally", "self", "party" }), fx[0]) >= 0 ? this_object() : attacker;
    return perform(choice, target);
}
