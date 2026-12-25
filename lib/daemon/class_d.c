// The classes, peoples (races) and skills of this game, read from /etc/classes.txt,
// /etc/races.txt and /etc/skills.txt when the server starts. Change those files to change the game's
// classes; what a skill does when it is used is still written in /std/skills (see its "perform").
//
//   query_professions()   id : ({ health, per level, mana, per level, description, name shown })
//   query_races()         id : ({ health %, mana %, description, resistances, classes allowed, name shown })
//   query_skills()        skill : ({ classes, level, mana, cooldown, description })   (a fresh copy each time)
//   query_attr_class(), query_attr_race()   id : ([ attribute : bonus ])
//   query_threat(id), has_tag(id, tag), query_race_start(race), resolve(text)
//   perk_value(race, class, key)   the sum of the perks a people and a class give for a key; query_skill_tags(skill)
//
// Perks ("perks" column of classes.txt and races.txt) are "key=number" pairs. A key is a kind, and for a skill a colon and
// the skill or one of its tags (the last column of skills.txt): cost:water=-20 makes every skill tagged water 20% cheaper,
// cooldown:flee=100 doubles the wait for flee, power:sneak=10 adds 10 to the strength a skill passes to boost(), and xp=5 gives
// 5% more experience. /std/skills reads them through perk().

mapping professions = ([ ]);
mapping races = ([ ]);
mapping skills = ([ ]);          // skill : ({ classes, level, mana, cooldown, description })
mapping attr_class = ([ ]);
mapping attr_race = ([ ]);
mapping threat = ([ ]);
mapping tags = ([ ]);            // id : ({ tag, ... })
mapping aliases = ([ ]);         // another name : id
mapping race_perks = ([ ]);       // people : ([ key : number ])
mapping class_perks = ([ ]);
mapping skill_tags = ([ ]);       // skill : ({ tag, ... })
mapping disciplines = ([ ]);     // id : ({ name, what it does }), from /etc/disciplines.txt
mapping discipline_perks = ([ ]);
string *discipline_order = ({ });
mapping effects = ([ ]);         // skill : ({ target, steps, conditions needed, conditions for a monster, limit }), from /etc/skill_effects.txt
mapping item_effects = ([ ]);    // the same for what a thing does, from /etc/item_effects.txt
mapping natural = ([ ]);         // monster kind : ([ damage type : percent ]), from /etc/resistances.txt
mapping damage_words = ([ ]);    // skill or word : damage type, from /etc/damage_types.txt
mapping starts = ([ ]);          // people : start room
string *order = ({ });           // the classes in the order the file lists them
string *race_order = ({ });
string *type_order = ({ });      // damage types, in file order
mapping armoured = ([ ]);        // type : armour stops it (and it can be slipped aside)

private string trim_text(string s) {
    while (strlen(s) && s[0] == ' ')
        s = s[1..];
    while (strlen(s) && s[<1] == ' ')
        s = s[0..<2];
    return s;
}

private string *lines_of(string file) {
    string text = read_file(file);
    string *out = ({ });
    if (!text)
        return out;
    foreach (string line in explode(text, "\n"))
        if (line != "" && line[0] != '#')
            out += ({ line });
    return out;
}

private string *list_of(string text) {
    return text && text != "" ? explode(text, ",") : ({ });
}

// the same with another separator, and no stray spaces
private string *split_on(string text, string sep) {
    string *out = ({ });
    foreach (string part in explode(text, sep))
        if (trim_text(part) != "")
            out += ({ trim_text(part) });
    return out;
}

// "might=2,vigor=1" as ([ "might": 2, "vigor": 1 ])
private mapping pairs(string text) {
    mapping m = ([ ]);
    foreach (string part in list_of(text)) {
        string *kv = explode(part, "=");
        if (sizeof(kv) == 2)
            m[kv[0]] = to_int(kv[1]);
    }
    return m;
}

// a row of skill_effects.txt or item_effects.txt
private mixed worked_out(string *f) {
    mixed steps = ({ });
    string kind = f[1];
    int limit = 0;
    foreach (string step in explode(f[2], ";"))
        steps += ({ explode(trim_text(step), " ") - ({ "" }) });
    sscanf(f[1], "%s:%d", kind, limit);
    return ({ kind, steps, sizeof(f) > 3 ? split_on(f[3], ";") : ({ }), sizeof(f) > 4 ? split_on(f[4], ";") : ({ }), limit });
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/resistances.txt")) {
        natural[f[0]] = pairs(f[1]);
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/damage_types.txt")) {
        type_order += ({ f[0] });
        armoured[f[0]] = sizeof(f) > 2 && f[2] == "armour";
        foreach (string word in explode(f[1], ","))
            damage_words[word] = f[0];
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/skill_words.txt"))
        skill_words[f[0] + " " + f[1]] = ({ f[2], f[3] });
    foreach (string *f in "/daemon/data_d"->table("/etc/skill_effects.txt"))
        effects[f[0]] = worked_out(f);
    foreach (string *f in "/daemon/data_d"->table("/etc/item_effects.txt"))
        item_effects[f[0]] = worked_out(f);
    foreach (string *f in "/daemon/data_d"->table("/etc/disciplines.txt")) {
        disciplines[f[0]] = ({ f[1], f[2] });
        discipline_perks[f[0]] = pairs(f[3]);
        discipline_order += ({ f[0] });
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/classes.txt")) {
        professions[f[0]] = ({ to_int(f[2]), to_int(f[3]), to_int(f[4]), to_int(f[5]), f[11], f[1] });
        class_perks[f[0]] = pairs(f[10]);
        threat[f[0]] = to_int(f[6]);
        attr_class[f[0]] = pairs(f[7]);
        tags[f[0]] = list_of(f[8]);
        foreach (string a in list_of(f[9]))
            aliases[a] = f[0];
        order += ({ f[0] });
    }
    foreach (string *f in "/daemon/config_d"->feature("races") ? "/daemon/data_d"->table("/etc/races.txt") : ({ })) {
        race_order += ({ f[0] });
        race_perks[f[0]] = pairs(f[8]);
        races[f[0]] = ({ to_int(f[2]), to_int(f[3]), f[9], pairs(f[4]), list_of(f[5]), f[1] });
        attr_race[f[0]] = pairs(f[6]);
        if (f[7] != "")
            starts[f[0]] = f[7];
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/skills.txt")) {
        string *price = explode(f[3], " ");
        skills[f[0]] = ({ f[1] == "*" ? order : list_of(f[1]), to_int(f[2]), to_int(price[0]), to_int(f[4]), f[5], sizeof(price) > 1 ? price[1] : "mana" });
        skill_tags[f[0]] = sizeof(f) > 6 ? list_of(f[6]) : ({ });
    }
}

// whoever has not chosen a people counts as this one: default_race in game.txt, else "human", else the first in races.txt
string query_default_race() {
    string set = "/daemon/config_d"->get("default_race");
    if (set && races[set])
        return set;
    return races["human"] || !sizeof(race_order) ? "human" : race_order[0];
}

// physical, then every type named in /etc/damage_types.txt
string *query_damage_types() { return ({ "physical" }) + (type_order - ({ "physical" })); }

mapping query_professions() { return professions + ([ ]); }
mapping query_races() { return races + ([ ]); }
mapping query_attr_class() { return attr_class + ([ ]); }
mapping query_attr_race() { return attr_race + ([ ]); }
string *query_class_ids() { return order + ({ }); }

// a word for skill_effects.txt that is not built in: ({ object, function }), or 0
nosave mapping skill_words = ([ ]);     // "step summon" : ({ object, function })
mixed query_skill_word(string kind, string word) { return skill_words[kind + " " + word]; }

// a fresh copy, so a caller may change the levels (see /std/skills)
mapping query_skills() {
    mapping out = ([ ]);
    foreach (string name in keys(skills))
        out[name] = ({ skills[name][0] + ({ }), skills[name][1], skills[name][2], skills[name][3], skills[name][4], skills[name][5] });
    return out;
}

// what a skill does, or 0: ({ target, ({ ({ "hit", "5", ... }), ... }), needs, when a monster uses it, number of foes it reaches (0: all) })
mixed query_effect_steps(string skill) { return effects[skill]; }
mixed query_item_effect(string id) { return item_effects[id]; }
// does whoever uses it read anything of it?
int item_effect_tells(string id) {
    foreach (string *st in item_effects[id] ? item_effects[id][1] : ({ }))
        if (member(({ "msg", "msgself", "note", "tell", "hit", "dmg", "hits", "splash", "afflict", "flee", "recall", "scan" }), st[0]) >= 0)
            return 1;
    return 0;
}
string *query_item_effects() { return sort_array(keys(item_effects), 1); }

// stopped by armour? physical is, unless damage_types.txt lists it without "armour"
int is_armoured(string type) { return member(keys(armoured), type) >= 0 ? armoured[type] : type == "physical"; }

mapping query_natural_resists(string kind) { return natural[kind] ? natural[kind] + ([ ]) : ([ ]); }
string query_damage_kind(string word) { return damage_words[word] || "physical"; }

string *query_skill_tags(string skill) { return skill_tags[skill] ? skill_tags[skill] + ({ }) : ({ }); }

string *query_disciplines() { return discipline_order + ({ }); }
string query_discipline_text(string id) { return disciplines[id] ? disciplines[id][1] : 0; }
int discipline_perk(string id, string key) { return id && discipline_perks[id] ? discipline_perks[id][key] : 0; }

int perk_value(string race, string class, string key) {
    int total;
    if (race_perks[race])
        total += race_perks[race][key];
    if (class_perks[class])
        total += class_perks[class][key];
    return total;
}

int query_threat(string id) { return id && threat[id] ? threat[id] : 100; }
int has_tag(string id, string tag) { return id && tags[id] && member(tags[id], tag) >= 0; }
string query_race_start(string race) { return starts[race]; }

// a class named in any way people write it ("Mage", "mage", an old alias) as its id, or the cleaned text
string resolve(string text) {
    string clean = "";
    if (!text)
        return 0;
    text = lower_case(text);
    for (int i = 0; i < strlen(text); i += 1)
        if (text[i] >= 'a' && text[i] <= 'z')
            clean += text[i..i];
    return aliases[clean] || clean;
}
