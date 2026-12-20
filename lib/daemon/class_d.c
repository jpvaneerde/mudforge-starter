// The classes (professions), peoples (races) and skills of this game, read from /etc/professions.txt,
// /etc/races.txt and /etc/skills.txt when the server starts. Change those files to change the game's
// classes; what a skill does when it is used is still written in /std/skills (see its "perform").
//
//   query_professions()   id : ({ health, per level, mana, per level, description, name shown })
//   query_races()         id : ({ health %, mana %, description, resistances, classes allowed, name shown })
//   query_skills()        skill : ({ classes, level, mana, cooldown, description })   (a fresh copy each time)
//   query_attr_class(), query_attr_race()   id : ([ attribute : bonus ])
//   query_threat(id), has_tag(id, tag), query_race_start(race), resolve(text)

mapping professions = ([ ]);
mapping races = ([ ]);
mapping skills = ([ ]);          // skill : ({ classes, level, mana, cooldown, description })
mapping attr_class = ([ ]);
mapping attr_race = ([ ]);
mapping threat = ([ ]);
mapping tags = ([ ]);            // id : ({ tag, ... })
mapping aliases = ([ ]);         // another name : id
mapping starts = ([ ]);          // people : start room
string *order = ({ });           // the classes in the order the file lists them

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

void create() {
    foreach (string line in lines_of("/etc/professions.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) < 11)
            continue;
        professions[f[0]] = ({ to_int(f[2]), to_int(f[3]), to_int(f[4]), to_int(f[5]), f[10], f[1] });
        threat[f[0]] = to_int(f[6]);
        attr_class[f[0]] = pairs(f[7]);
        tags[f[0]] = list_of(f[8]);
        foreach (string a in list_of(f[9]))
            aliases[a] = f[0];
        order += ({ f[0] });
    }
    foreach (string line in lines_of("/etc/races.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) < 9)
            continue;
        races[f[0]] = ({ to_int(f[2]), to_int(f[3]), f[8], pairs(f[4]), list_of(f[5]), f[1] });
        attr_race[f[0]] = pairs(f[6]);
        if (f[7] != "")
            starts[f[0]] = f[7];
    }
    foreach (string line in lines_of("/etc/skills.txt")) {
        string *f = explode(line, "|");
        if (sizeof(f) < 6)
            continue;
        skills[f[0]] = ({ f[1] == "*" ? order : list_of(f[1]), to_int(f[2]), to_int(f[3]), to_int(f[4]), f[5] });
    }
}

mapping query_professions() { return professions + ([ ]); }
mapping query_races() { return races + ([ ]); }
mapping query_attr_class() { return attr_class + ([ ]); }
mapping query_attr_race() { return attr_race + ([ ]); }
string *query_class_ids() { return order + ({ }); }

// a fresh copy, so a caller may change the levels (see /std/skills)
mapping query_skills() {
    mapping out = ([ ]);
    foreach (string name in keys(skills))
        out[name] = ({ skills[name][0] + ({ }), skills[name][1], skills[name][2], skills[name][3], skills[name][4] });
    return out;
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
