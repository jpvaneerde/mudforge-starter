// What a monster does next: the styles of /etc/tactics.txt. turn() works out what each move of a monster's styles is worth now, and makes the
// best one that is worth more than an ordinary round. The moves and the numbers are rows of /etc/behaviours.txt; those of the starter are below.
// What a monster has to remember between its rounds is in /std/tactics.c.
mapping styles = ([ ]);     // style : ([ when : ({ row ... }) ])
string *order = ({ });
// a row: ({ when, move with what stands behind it, its first word, the rest, the formula, wait, the numbers that the formula asks for })

mixed *row(string when, string move, string score, int wait) {
    string *asked = ({ });
    string word, rest;
    if (sscanf(move, "%s %s", word, rest) != 2) {
        word = move;
        rest = "";
    }
    foreach (string number in "/daemon/behaviour_d"->query_names("number"))
        if (sizeof(regexp(({ score }), "(^|[^a-z_])" + number + "($|[^a-z_])")))
            asked += ({ number });
    return ({ when, move, word, trim(rest), score, wait, asked });
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/tactics.txt")) {
        if (!styles[f[0]]) {
            styles[f[0]] = ([ ]);
            order += ({ f[0] });
        }
        styles[f[0]][f[1]] = (styles[f[0]][f[1]] || ({ })) + ({ row(f[1], f[2], f[3], to_int(f[4])) });
    }
}

string *query_styles() { return order + ({ }); }

// what this monster may do at such a moment
private mixed *rows_for(object monster, string when) {
    mixed *out = filter(monster->query_own_tactics() || ({ }), (: $1[0] == $2 :), when);
    foreach (string style in explode(monster->query_tactics() || "", ","))
        if (styles[style] && styles[style][when])
            out += styles[style][when];
    return out;
}
int has_moment(object monster, string when) { return sizeof(rows_for(monster, when)) > 0; }

// what a move is worth now. known: the numbers that were asked for before, so that each is counted once
private int worth(mixed *row, object monster, object foe, mapping known) {
    foreach (string number in row[6])
        if (!member(known, number))
            known[number] = "/daemon/behaviour_d"->run("number", number, monster, foe);
    return "/daemon/formula_d"->calc(row[4], known);
}

// 1: that was its round. 0: it does what it always does
int turn(object monster, string when, object foe) {
    mapping known = ([ ]);
    mixed *good = ({ });
    int least = "/obj/rules"->tune("tactics_ordinary", 50);
    if (!objectp(monster) || !environment(monster) || !monster->thinks()
        || !trusted() && !"/daemon/behaviour_d"->at_home(monster))
        return 0;
    foreach (mixed *row in rows_for(monster, when))
        if (!monster->ready_in(when + " " + row[1])) {
            int score = worth(row, monster, foe, known);
            if (score > least)
                good += ({ ({ score, row }) });
        }
    foreach (mixed *each in sort_array(good, (: $1[0] < $2[0] ? 1 : 0 :))) {
        mixed *row = each[1];
        int did = function_exists("move_" + row[2], monster) ? call_other(monster, "move_" + row[2], foe, row[3])
            : "/daemon/behaviour_d"->run("move", row[2], monster, foe, row[3]);
        if (!objectp(monster))
            return 1;
        if (did)
            monster->made_move(when + " " + row[1], row[5]);
        if (did == 1)
            return 1;
        // it may have turned on someone else
        if (when == "fight" && !objectp(foe = monster->query_attacker()))
            return 1;
    }
    return 0;
}

// for 'tactics <monster>': ({ when, move, what it is worth, the formula, seconds to wait })
mixed *weigh(object monster, object foe) {
    mapping known = ([ ]);
    mixed *out = ({ });
    foreach (string when in ({ "fight", "sight", "gone" }))
        foreach (mixed *row in rows_for(monster, when))
            out += ({ ({ when, row[1], worth(row, monster, foe, known), row[4], monster->ready_in(when + " " + row[1]) }) });
    return out;
}

// ---------- the country around ----------

// the direction of a room next to the monster's, if it may go there: no shut door or gate, no place where nobody fights
string way_to(object monster, string path) {
    object here = environment(monster);
    mapping exits = here->query_exits();
    foreach (string dir in here->ways_open(monster))
        if (exits[dir] == path && "/obj/rules"->room_loads(path) && !path->query_prop("no_combat") && !"/daemon/event_d"->may("move", monster, dir, path))
            return dir;
    return 0;
}

// the rooms within some steps, the nearest first: ({ ({ room, ({ the paths to it }) }) ... }). Only those that are awake, and no more than 40
private mixed *around(object room, int far) {
    string *seen = ({ file_name(room) });
    mixed *out = ({ ({ room, ({ }) }) });
    for (int i = 0; i < sizeof(out) && sizeof(out) < 40; i += 1) {
        mapping exits;
        if (sizeof(out[i][1]) >= far)
            break;
        exits = out[i][0]->query_exits();
        foreach (string dir in keys(exits)) {
            object next = find_object(exits[dir]);
            if (!next || member(seen, exits[dir]) >= 0 || out[i][0]->door_shut(dir))
                continue;
            seen += ({ exits[dir] });
            out += ({ ({ next, out[i][1] + ({ exits[dir] }) }) });
        }
    }
    return out;
}

// the way back along these rooms
private string *back_along(string start, string *way) {
    string *out = ({ });
    string *all = ({ start }) + way;
    for (int i = sizeof(all) - 2; i >= 0; i -= 1)
        out += ({ all[i] });
    return out;
}

// ---------- who is there ----------

private int percent(object who) { return who->query_hp() * 100 / max(who->query_max_hp(), 1); }

// others of its kind in this room; idle: those with nothing to do, else those who fight
private object *kind_in(object room, object monster, int idle) {
    string kin = monster->query_kin(), maker = "/daemon/event_d"->maker_of(monster);
    object *out = ({ });
    foreach (object ob in all_inventory(room)) {
        object foe;
        if (ob == monster || !living(ob) || ob->is_player() || !ob->query_kind() || ob->query_hp() <= 0 || ob->query_kin() != kin
            || ob->query_side() != monster->query_side() || "/daemon/event_d"->maker_of(ob) != maker)
            continue;
        foe = ob->query_attacker();
        if (idle ? !foe && !ob->on_errand() && member(({ "sleep", "guard", "flee" }), ob->query_state()) < 0 && percent(ob) >= 50
            : foe && environment(foe) == room)
            out += ({ ob });
    }
    return out;
}

private object *foes_of(object monster) {
    object *out = ({ });
    foreach (string id in keys(monster->query_threat())) {
        object who = find_player(id);
        if (who && environment(who) == environment(monster) && who->query_hp() > 0 && !who->has_effect_kind("hidden"))
            out += ({ who });
    }
    return out;
}

private object weakest(object *all) {
    object found = 0;
    foreach (object who in all)
        if (!found || percent(who) < percent(found))
            found = who;
    return found;
}

// ---------- numbers: int f(monster, foe) ----------

int number_hp(object monster, object foe) { return percent(monster); }
int number_mana(object monster, object foe) { return monster->query_mana() * 100 / max(monster->query_max_mana(), 1); }
int number_level(object monster, object foe) { return monster->query_level(); }
int number_rounds(object monster, object foe) { return monster->query_rounds(); }
int number_friends(object monster, object foe) { return sizeof(kind_in(environment(monster), monster, 0)); }
int number_weak_friend(object monster, object foe) {
    object who = weakest(kind_in(environment(monster), monster, 0));
    return who ? percent(who) : 100;
}
int number_foes(object monster, object foe) { return sizeof(foes_of(monster)); }
int number_weak_foe(object monster, object foe) {
    object who = weakest(foes_of(monster));
    return who ? percent(who) : 100;
}
int number_t_hp(object monster, object foe) { return foe ? percent(foe) : 100; }
int number_t_level(object monster, object foe) { return foe ? foe->query_level() : 0; }
int number_t_caster(object monster, object foe) { return foe && "/daemon/class_d"->has_tag(foe->query_profession(), "caster") ? 1 : 0; }
int number_grudge(object monster, object foe) { return foe && monster->query_grudge(foe) ? 1 : 0; }
int number_away(object monster, object foe) { return monster->query_away(); }
int number_slowed(object monster, object foe) { return monster->has_effect_kind("slow"); }

// ---------- moves: int f(monster, foe, what stands behind the word) ----------

int move_flee(object monster, object foe, string rest) { return monster->run_off(); }
int move_slip_away(object monster, object foe, string rest) { return monster->slip_off("tactic_slips_off", "tactic_hurries_in"); }

int move_attack(object monster, object foe, string rest) {
    monster->pounce(foe);
    return 1;
}

private int count_in(string rest) { return min(max(to_int(rest), 1), 10); }

// every one of them comes by the way that leads back to the foe
private int send_all(object *ready, string *way, object foe, int most) {
    int sent = 0;
    foreach (object ob in ready)
        if (sent < most) {
            ob->send_to(way, foe->query_name());
            sent += 1;
        }
    return sent;
}

int move_call(object monster, object foe, string rest) {
    object room = environment(monster);
    int most = count_in(rest), sent = 0;
    if (!foe || !foe->is_player())
        return 0;
    foreach (mixed *place in around(room, "/obj/rules"->tune("tactics_rooms", 3))) {
        object *ready = sent < most ? kind_in(place[0], monster, 1) : ({ });
        if (!sizeof(ready))
            continue;
        if (!sent)
            "/daemon/message_d"->send_room(room, "tactic_calls", ({ capitalize(monster->short()) }));
        sent += send_all(ready, back_along(file_name(room), place[1]), foe, most - sent);
    }
    return sent > 0;
}

int move_fetch(object monster, object foe, string rest) {
    object room = environment(monster);
    if (!foe || !foe->is_player())
        return 0;
    foreach (mixed *place in around(room, "/obj/rules"->tune("tactics_rooms", 3))) {
        if (!sizeof(place[1]) || !sizeof(kind_in(place[0], monster, 1)) || !way_to(monster, place[1][0]))
            continue;
        "/daemon/message_d"->send_room(room, "tactic_runs_for_help", ({ capitalize(monster->short()) }));
        monster->step_to(place[1][0], "tactic_hurries_off", "tactic_hurries_in");
        if (monster)
            monster->send_to(place[1][1..], foe->query_name(), back_along(file_name(room), place[1]), count_in(rest));
        return 1;
    }
    return 0;
}

// it has found them (or nobody, any more): they all go back
void bring_back(object monster, string *way, object foe, int most) {
    object *ready;
    if (!trusted() && !"/daemon/behaviour_d"->at_home(monster))
        return;
    ready = kind_in(environment(monster), monster, 1);
    if (!sizeof(ready))
        return;
    "/daemon/message_d"->send_room(environment(monster), "tactic_brings_help", ({ capitalize(monster->short()) }));
    send_all(ready, way, foe, most);
    monster->send_to(way, foe->query_name());
}

int move_chase(object monster, object foe, string rest) {
    if (!foe || !foe->is_player() || !environment(foe) || foe->has_effect_kind("hidden") || monster->has_effect_kind("slow")
        || monster->query_away() >= "/obj/rules"->tune("tactics_rooms_most", 8))
        return 0;
    foreach (mixed *place in around(environment(monster), 3)) {
        if (place[0] != environment(foe) || !sizeof(place[1]))
            continue;
        if (!monster->step_to(place[1][0], "tactic_hurries_off", "tactic_hurries_in"))
            return 0;
        if (monster && environment(monster) == environment(foe))
            monster->come_upon(foe);
        else if (monster)
            monster->keep_after(foe);
        return 1;
    }
    return 0;
}

int move_target(object monster, object foe, string rest) {
    object *all = foes_of(monster);
    object who;
    if (rest != "weakest")
        all = filter(all, (: "/daemon/class_d"->has_tag($1->query_profession(), $2) :), rest);
    who = weakest(all);
    return who && monster->go_for(who) ? 2 : 0;
}

// foe, self or friend (the worst hurt one)
private object whom(string word, object monster, object foe) {
    return word == "foe" ? foe : word == "self" ? monster : word == "friend" ? weakest(kind_in(environment(monster), monster, 0)) : 0;
}

int move_effect(object monster, object foe, string rest) {
    string *w = explode(rest, " ") - ({ "" });
    object who = sizeof(w) > 3 ? whom(w[0], monster, foe) : 0;
    int strength;
    if (!who || !"/daemon/effect_d"->is_effect(w[1]) || who->query_effect_list()[w[1]])
        return 0;
    strength = to_int(w[3]) || "/daemon/behaviour_d"->run("number", w[3], monster, foe);
    who->add_effect(w[1], to_int(w[2]), max(strength, 1), monster);
    if (!who->query_effect_list()[w[1]])
        return 0;       // it does not take on this one
    if (sizeof(w) > 4 && w[4] != "-")
        "/daemon/message_d"->send_room(environment(monster), w[4], ({ capitalize(monster->short()), who->short() }));
    return 1;
}

int move_use(object monster, object foe, string rest) {
    string *w = explode(rest, " ") - ({ "" });
    return sizeof(w) ? monster->npc_use(w[0], whom(sizeof(w) > 1 ? w[1] : "foe", monster, foe)) : 0;
}

int move_say(object monster, object foe, string rest) {
    "/daemon/message_d"->send_room(environment(monster), rest, ({ capitalize(monster->short()), foe ? capitalize(foe->short()) : "" }));
    return 2;
}
