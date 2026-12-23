// What status effects do. The kinds are described in /etc/effects.txt; the living objects ask here at each step of a blow, and
// every round. Only the effects the creature has right now count, in the order of that file.
mapping defs = ([ ]);        // name : ({ ({ hook, text, text2, text3 }) ... })
string *order = ({ });       // the names, in file order
mapping own = ([ ]);         // a word of the game's own : ({ when, object, function }), from /etc/effect_words.txt

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/effect_words.txt"))
        own[f[0]] = ({ f[1], f[2], f[3] });
    foreach (string *f in "/daemon/data_d"->table("/etc/effects.txt")) {
        mixed *clauses = ({ });
        foreach (string part in explode(f[1], ";")) {
            string word, rest, *bits;
            part = trim(part);
            if (part == "")
                continue;
            if (sscanf(part, "%s %s", word, rest) != 2) {
                word = part;
                rest = "";
            }
            bits = explode(rest, "=>");
            for (int i = 0; i < sizeof(bits); i += 1)
                bits[i] = trim(bits[i]);
            clauses += ({ ({ word }) + bits });
        }
        defs[f[0]] = clauses;
        order += ({ f[0] });
    }
}

mapping query_defs() { return defs + ([ ]); }
int is_effect(string name) { return member(order, name) >= 0; }
string *query_names() { return order + ({ }); }

// the effects this creature has that do something, in file order: ({ name, strength, source, clauses })
private mixed *active(object who) {
    mapping have = who->query_effect_list();
    mixed *found = ({ });
    mixed *at = ({ });
    if (!sizeof(have))
        return found;
    foreach (string name in keys(have)) {
        int pos;
        if (!defs[name])
            continue;
        pos = member(order, name);
        int i = sizeof(at);
        while (i > 0 && at[i - 1] > pos)
            i -= 1;
        at = at[0..i - 1] + ({ pos }) + at[i..];
        found = found[0..i - 1] + ({ ({ name, have[name][1], have[name][2], defs[name] }) }) + found[i..];
    }
    return found;
}

private int figure(string text, object who, int strength, int dmg) {
    mapping vars = ([ "s": strength, "level": who->query_level(), "dmg": dmg ]);
    if (strsrch(text, "strike") >= 0)
        vars["strike"] = who->strike_damage();
    return "/daemon/formula_d"->calc(text, vars);
}

// does anything on this creature do this?
int has(object who, string hook) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == hook)
                return 1;
    return 0;
}

// the sum of a hook over all effects: armour, resist, strike_add
int total(object who, string hook) {
    int sum;
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == hook)
                sum += figure(c[1], who, e[1], 0);
    return sum;
}

// damage changed by every percent hook of this name ("taken", "dealt", "strike_pct")
int percent(object who, string hook, int damage) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == hook)
                damage = damage * (100 + figure(c[1], who, e[1], damage)) / 100;
    return damage;
}

// 1 if the blow does not land: a dodge, a warning, a parry that strikes back
int avoided(object who, object from) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3]) {
            if (c[0] == "avoid" || (c[0] == "counter" && from && living(from))) {
                if (random(100) >= figure(c[1], who, e[1], 0))
                    continue;
                "/daemon/message_d"->send(who, c[0] == "avoid" ? c[2] : c[3], ({ }));
                if (c[0] == "counter")
                    from->take_hit(figure(c[2], who, e[1], 0), who);
                foreach (mixed *d in e[3])
                    if (d[0] == "consume")
                        who->remove_effect(e[0]);
                return 1;
            }
        }
    return 0;
}

// what is left of the damage after shields soak it
int absorb(object who, int damage) {
    mapping have = who->query_effect_list();
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == "absorb" && damage > 0) {
                int taken = e[1] < damage ? e[1] : damage;
                who->weaken_effect(e[0], taken);
                damage -= taken;
                "/daemon/message_d"->send(who, "living_shield_absorbs", ({ taken }));
            }
    return damage;
}

// who takes a share of the blows meant for this creature, or 0
object guardian(object who) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == "share" && objectp(e[2]) && e[2] != who && e[2]->query_hp() > 0 && environment(e[2]) == environment(who))
                return e[2];
    return 0;
}

int share_percent(object who) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == "share")
                return to_int(c[1]);
    return 0;
}

// can this effect be put on this creature?
int immune(object who, string name) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == "immune" && c[1] == name)
                return 1;
    return 0;
}

void own_moment(object who, string when);

// the damage and healing that come with each round
void ticks(object who, int fighting_allowed) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3]) {
            if (!who || who->query_hp() <= 0)
                return;
            if (c[0] == "tick_hurt" && fighting_allowed)
                who->suffer(figure(c[1], who, e[1], 0), e[2], e[0]);
            else if (c[0] == "tick_heal" && who->query_hp() < who->query_max_hp())
                who->restore_health(figure(c[1], who, e[1], 0));
        }
    if (who && who->query_hp() > 0)
        own_moment(who, "round");
}

// effects that end when the bearer attacks (hiding)
void broken_by_attack(object who) {
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (c[0] == "hidden")
                who->remove_effect(e[0]);
    own_moment(who, "attack");
}

// ---------- the game's own words (see /etc/effect_words.txt) ----------

private mixed *own_now(object who, string when) {
    mixed *found = ({ });
    if (!sizeof(own))
        return found;
    foreach (mixed *e in active(who))
        foreach (mixed *c in e[3])
            if (own[c[0]] && own[c[0]][0] == when)
                found += ({ ({ own[c[0]], e, sizeof(c) > 1 ? implode(c[1..], " => ") : "" }) });
    return found;
}

// a blow on its way in ("taken") or out ("dealt"): the damage after everyone's say; below nought when it does not land
int own_damage(object who, string when, int damage, object other) {
    foreach (mixed *o in own_now(who, when))
        if (damage >= 0 && who)
            damage = call_other(o[0][1], o[0][2], damage, who, other, o[1][1], o[2]);
    return damage;
}

// every round, or when the bearer attacks
void own_moment(object who, string when) {
    foreach (mixed *o in own_now(who, when))
        if (who && who->query_hp() > 0)
            call_other(o[0][1], o[0][2], who, o[1][1], o[1][2], o[2]);
}

// an effect has just begun, or is about to end
void own_change(object who, string name, string when, int strength, object source) {
    foreach (mixed *c in defs[name] || ({ }))
        if (own[c[0]] && own[c[0]][0] == when)
            call_other(own[c[0]][1], own[c[0]][2], who, strength, source, sizeof(c) > 1 ? implode(c[1..], " => ") : "");
}
