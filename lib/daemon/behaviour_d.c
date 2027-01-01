// What monsters can do and notice (/etc/behaviours.txt), and what their conversations ask and give (see add_choice in /std/monster).
// The ones here are written the way a game would add its own.
mapping known = ([ ]);      // "state hunt" : ({ object, function })

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/behaviours.txt"))
        known[f[0] + " " + f[1]] = ({ f[2], f[3] });
}
string *query_names(string kind) { return map(filter(keys(known), (: strsrch($1, $2 + " ") == 0 :), kind), (: $1[strlen($2) + 1..] :), kind); }
int has(string kind, string name) { return member(known, kind + " " + name); }
// (a wizard's monster does all this in the wizards' own rooms; what that may touch, the engine guards)
int at_home(object monster);
varargs int run(string kind, string name, object monster, mixed value, string rest) {
    mixed f = known[kind + " " + name];
    return f && (trusted() || at_home(monster)) ? call_other(f[0], f[1], monster, value, rest) : 0;
}
int at_home(object monster) { return "/daemon/event_d"->is_wizards(monster) && "/daemon/event_d"->is_wizards(environment(monster)); }

private object *players_in(object room) { return filter(all_inventory(room), (: $1->is_player() && interactive($1) && !$1->query_invisible() :)); }

// the way to the nearest player within some rooms, as the path of the next room; 0 if there is none, "" if one is here
private string toward(object room, int far) {
    string *queue = ({ file_name(room) }), *seen = ({ file_name(room) });
    mapping first = ([ ]), depth = ([ file_name(room): 0 ]);
    int head = 0;
    if (sizeof(players_in(room)))
        return "";
    while (head < sizeof(queue) && head < 40) {
        string at = queue[head];
        object here = find_object(at);
        head += 1;
        if (!here)
            continue;
        if (at != queue[0] && sizeof(players_in(here)))
            return first[at];
        if (depth[at] >= far)
            continue;
        foreach (string dir in keys(here->query_exits())) {
            string next = here->query_exit(dir);
            if (!next || member(seen, next) >= 0 || here->door_shut(dir))
                continue;
            seen += ({ next });
            queue += ({ next });
            depth[next] = depth[at] + 1;
            first[next] = first[at] || next;
        }
    }
    return 0;
}

void follow(object monster) {
    string next = toward(environment(monster), 2);
    if (next && next != "")
        monster->go_to(next);
}

void hunt(object monster) {
    string next = toward(environment(monster), 5);
    if (next == "")
        monster->pounce(players_in(environment(monster))[0]);
    else if (next)
        monster->go_to(next);
}

void beg(object monster) {
    if (sizeof(players_in(environment(monster))) && random(4) == 0)
        "/daemon/message_d"->send_room(environment(monster), "behaviour_begs", ({ capitalize(monster->short()) }));
}

int outnumbered(object monster, int value) { return sizeof(players_in(environment(monster))) >= value; }
int bad_weather(object monster, int value) { return "/daemon/time_d"->weather_slow() > 0; }

// ----- conversations -----
int talk_needs(object monster, object who, string needs) {
    foreach (string need in explode(needs, ";")) {
        string *w = explode(trim(need), " ") - ({ "" });
        int ok = 1;
        if (!sizeof(w))
            continue;
        if (w[0][0] == '@')
            ok = call_other(monster, w[0][1..], who);
        else
            switch (w[0]) {
            case "level": ok = who->query_level() >= to_int(w[1]); break;
            case "gold": ok = who->query_gold() >= to_int(w[1]); break;
            case "item": ok = present(w[1], who) != 0; break;
            case "prop": ok = who->query_prop(w[1]) ? 1 : 0; break;
            case "quest": ok = ("/daemon/system_d"->first("query_state", ({ who, w[1] })) || "none") == w[2]; break;
            default: ok = 0;
            }
        if (!ok)
            return 0;
    }
    return 1;
}

void talk_does(object monster, object who, string acts) {
    if (!trusted() || query_maker(monster) != "root")
        return;
    foreach (string act in explode(acts, ";")) {
        string *w = explode(trim(act), " ") - ({ "" });
        object item;
        if (!sizeof(w))
            continue;
        if (w[0][0] == '@') {
            call_other(monster, w[0][1..], who);
            continue;
        }
        switch (w[0]) {
        case "quest": "/daemon/system_d"->first("start", ({ who, w[1] })); break;
        case "step": "/daemon/system_d"->collect("advance", ({ who, w[1] })); break;
        case "give": who->receive(clone_object(w[1])); break;
        case "pay": who->pay(to_int(w[1])); break;
        case "prop": who->set_prop(w[1], 1); break;
        case "take":
            item = present(w[1], who);
            if (item && !item->query_unique()) {
                who->unequip(item);
                destruct(item);
            }
        }
    }
}
