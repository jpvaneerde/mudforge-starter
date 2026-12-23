// The body of a character, from /etc/body.txt: the attributes, the places armour is worn, the hands; and what each attribute
// does, from the formulas in /etc/rules.txt.
string *attrs = ({ });
string *places = ({ });
mapping notes = ([ ]);
int hands = 2;

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/body.txt")) {
        if (f[0] == "attribute") {
            attrs += ({ f[1] });
            notes[f[1]] = sizeof(f) > 2 ? f[2] : "";
        } else if (f[0] == "slot")
            places += ({ f[1] });
        else if (f[0] == "hands")
            hands = to_int(f[1]);
    }
}

string *query_attributes() { return attrs + ({ }); }
string *query_slots() { return places + ({ }); }
int is_slot(string name) { return member(places, name) >= 0; }
int is_attribute(string name) { return member(attrs, name) >= 0; }
string note(string name) { return notes[name]; }
int query_hands() { return hands; }

// a combat formula from rules.txt, if there is one, for this creature: the given numbers, its level and attributes
int combat(object who, string key, mapping vars, int built_in) {
    string text = "/obj/rules"->tune_text(key, "");
    if (text == "")
        return built_in;
    vars["level"] = who->query_level();
    foreach (string a in attrs)
        if (strsrch(text, a) >= 0)
            vars[a] = who->query_attr(a);
    return "/daemon/formula_d"->calc(text, vars);
}

// a rules.txt formula for this creature: its attributes and level are the numbers
int figure(object who, string key, string fallback) {
    // a game without attributes: what they would do is left out
    string text = sizeof(attrs) ? "/obj/rules"->tune_text(key, fallback) : fallback;
    mapping vars = ([ "level": who->query_level() ]);
    foreach (string a in attrs)
        if (strsrch(text, a) >= 0)
            vars[a] = who->query_attr(a);
    return "/daemon/formula_d"->calc(text, vars);
}
