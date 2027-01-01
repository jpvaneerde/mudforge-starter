// A monster that uses its head: set_tactics("pack,grudge") gives it styles of /etc/tactics.txt. /daemon/tactics_d weighs what it may do; here is
// what one monster has to remember for that (who hurt it, the way back to its own place), and how it goes on an errand.
inherit "std/skills";

string tactics = "";                // its styles, with a comma between
string kin = "";                    // who counts as its kind: set_kin, or else its pack, or else its kind
nosave mixed *own_tactics = ({ });  // rows that its own code added
nosave mapping tactic_ready = ([ ]);    // a move : when it may be made again
nosave mapping grudges = ([ ]);     // player : when they last hurt it
nosave int fought;                  // rounds of this fight
nosave int fought_at;
nosave object home;
nosave int housed;                  // a room put it out (and that room may be gone by now)
nosave string *trail = ({ });       // the rooms back to its own place, the nearest last
nosave int lies_low;                // it does not go home before this
nosave mapping errand;              // ([ "way": rooms still to go, "foe": a name, "back": the way back, when it is there to fetch others, "most": so many ])

string query_tactics() { return tactics; }
mixed *query_own_tactics() { return own_tactics; }
string query_kin() { return kin != "" ? kin : this_object()->query_pack() || this_object()->query_kind(); }
int query_away() { return sizeof(trail); }
int query_rounds() { return fought; }
int on_errand() { return errand != 0; }
int ready_in(string move) { return max(tactic_ready[move] - time(), 0); }

void set_kin(string word) { kin = word || ""; }
void set_tactics(string styles) { tactics = styles && styles != "off" ? implode(explode(lower_case(styles), " "), "") : ""; }
// a row of its own, as in /etc/tactics.txt: add_tactic("fight", "flee", "if(hp < 30, 80, 0)", 20)
void add_tactic(string when, string move, string score, int wait) {
    mixed *row = "/daemon/tactics_d"->row(when, move, score, wait);
    if (row && sizeof(own_tactics) < 30)
        own_tactics += ({ row });
}
int thinks() { return (tactics != "" || sizeof(own_tactics) > 0) && "/obj/rules"->tune_text("tactics", "on") != "off"; }

// What changes a monster from outside is for the game's code, and in the wizards' own rooms for a wizard's monster.
private int may_act() { return trusted() || "/daemon/behaviour_d"->at_home(this_object()); }

void made_move(string move, int wait) { if (may_act() && wait > 0) tactic_ready[move] = time() + wait; }

// ---------- who hurt it ----------
private void hold_grudge(object who) {
    if (!thinks() || !who->is_player())
        return;
    if (sizeof(grudges) >= 50 && !member(grudges, who->query_name()))
        grudges = ([ ]);
    grudges[who->query_name()] = time();
}
int query_grudge(object who) {
    return member(grudges, who->query_name()) && time() - grudges[who->query_name()] < 60 * "/obj/rules"->tune("tactics_grudge_minutes", 30);
}
// who has fallen has paid for it
void on_death(object victim, object killer, mixed fighters) {
    if (objectp(victim) && victim->is_player())
        m_delete(grudges, victim->query_name());
}

// ---------- walking ----------
private void walk(string path, string leaves, string arrives) {
    object from = environment();
    load_object(path);      // a room that does not work says so here: nobody sees it leave and stay
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    tell_room(environment(), capitalize(short()) + " " + leaves + ".\n", this_object());
    move_object(path);
    tell_room(environment(), capitalize(short()) + " " + arrives + ".\n", this_object());
    "/daemon/event_d"->emit("enter", environment(), this_object(), from);
}

private void soon() {
    if (find_call_out("tactic_step") < 0)
        call_out("tactic_step", "/obj/rules"->tune("tactics_step_seconds", 3));
}

// one that leaves its place by a move of its own knows the way back
private void strayed(string from, string to) {
    int at = member(trail, to);
    if (!thinks() || from == to)
        return;
    trail = at >= 0 ? trail[0..at - 1] : trail + ({ from });
    soon();
}

// to the next room, if a monster may go there; 1 when it did. The two keys are of messages.txt
int step_to(string path, string leaves, string arrives) {
    string from;
    if (!may_act() || !environment() || hp <= 0 || has_effect_kind("skip") || !trusted() && strsrch(path, "/wizards/") != 0
        || !"/daemon/tactics_d"->way_to(this_object(), path))
        return 0;
    from = file_name(environment());
    attacker = 0;
    walk(path, "/daemon/message_d"->text(leaves, ({ })), "/daemon/message_d"->text(arrives, ({ })));
    if (this_object())
        strayed(from, path);
    return 1;
}

// somewhere else, whatever way is open; 1 when there was one. It stays away for a while
int slip_off(string leaves, string arrives) {
    string way = may_act() && environment() ? environment()->way_out(this_object()) : 0;
    string from, path;
    if (!way || thinks() && sizeof(trail) >= "/obj/rules"->tune("tactics_rooms_most", 8))
        return 0;
    from = file_name(environment());
    path = environment()->query_exit(way);
    if (!trusted() && strsrch(path, "/wizards/") != 0)
        return 0;
    attacker = 0;
    walk(path, "/daemon/message_d"->text(leaves, ({ })), "/daemon/message_d"->text(arrives, ({ })));
    if (!this_object())
        return 1;
    lies_low = time() + "/obj/rules"->tune("tactics_hide_seconds", 30);
    strayed(from, path);
    return 1;
}

// ---------- errands ----------
// Off to a fight elsewhere (or, with the way back, to fetch others for one). way: the rooms, the first one first
varargs void send_to(string *way, string foe, string *back, int most) {
    if (!may_act() || !environment() || hp <= 0)
        return;
    errand = ([ "way": way, "foe": foe, "back": back, "most": most ]);
    set_heart_beat(1);
    if (sizeof(way))
        soon();
    else
        run_errand();
}

private int can_see(object who) {
    return objectp(who) && environment(who) == environment() && who->query_hp() > 0 && !who->has_effect_kind("hidden") && !who->query_invisible();
}

// it has found whom it was after (beside: it stood there all the time)
varargs void come_upon(object who, int beside) {
    if (!may_act() || !can_see(who) || in_fight() || peaceful())
        return;
    "/daemon/message_d"->send_room(environment(), beside ? "monster_joins_the_fight" : "tactic_comes_after", ({ capitalize(short()), capitalize(who->short()) }));
    attack(who);
}

private void run_errand() {
    object foe = find_player(errand["foe"]);
    string *way = errand["way"], *back = errand["back"];
    int most = errand["most"];
    if (!foe || foe->query_hp() <= 0 || sizeof(way) && !step_to(way[0], "tactic_hurries_off", "tactic_hurries_in")) {
        errand = 0;
        return;
    }
    if (!this_object() || !errand)
        return;
    if (sizeof(way))
        errand["way"] = way[1..];
    if (!back && can_see(foe)) {
        errand = 0;
        come_upon(foe, !sizeof(way));
    } else if (!sizeof(errand["way"])) {
        errand = 0;
        if (back)
            "/daemon/tactics_d"->bring_back(this_object(), back, foe, most);
    }
}

private int anyone_in(object room) {
    foreach (object ob in room ? all_inventory(room) : ({ }))
        if (ob->is_player())
            return 1;
    return 0;
}

// every few seconds while it is away from its place: on with the errand, or a room closer to home
private void tactic_step() {
    string state = this_object()->query_state(), next;
    if (!environment() || hp <= 0)
        return;
    // the room it belongs to is gone, and has others in its place when it comes back: this one goes when nobody looks
    if (housed && !home && !anyone_in(environment())) {
        destruct(this_object());
        return;
    }
    if (!errand && !sizeof(trail))
        return;
    soon();
    if (in_fight())
        return;
    if (errand) {
        run_errand();
        return;
    }
    if (state == "flee" || state == "sleep" || time() < lies_low || find_call_out("foe_gone") >= 0)
        return;
    next = trail[<1];
    if (step_to(next, "tactic_goes_back", "tactic_comes_back") || anyone_in(environment()) || anyone_in(find_object(next)))
        return;
    // the way is shut: unseen, it finds another
    trail = "/obj/rules"->room_loads(next) ? trail[0..<2] : ({ });
    if (file_name(environment()) != next && "/obj/rules"->room_loads(next))
        move_object(next);
}

// ---------- who comes and goes ----------
// the one it fights walks out
void on_leave(object who, mixed to) {
    if (thinks() && objectp(who) && who == attacker && stringp(to))
        keep_after(who);
}
void keep_after(object who) {
    if (may_act() && find_call_out("foe_gone") < 0)
        call_out("foe_gone", "/obj/rules"->tune("tactics_step_seconds", 3), who);
}
private int at_ease() {
    string state = this_object()->query_state();
    return environment() && hp > 0 && !in_fight() && !errand && state != "sleep" && state != "flee";
}
private void foe_gone(object who) {
    if (!objectp(who) || who->query_hp() <= 0 || !at_ease())
        return;
    if (can_see(who))
        come_upon(who);
    else
        "/daemon/tactics_d"->turn(this_object(), "gone", who);
}

// someone came in, a moment ago
private void spot(object who) {
    if (can_see(who) && at_ease() && !peaceful())
        "/daemon/tactics_d"->turn(this_object(), "sight", who);
}
void init() {
    if (thinks() && this_player()->is_player() && !this_player()->query_invisible() && "/daemon/tactics_d"->has_moment(this_object(), "sight"))
        call_out("spot", 2, this_player());
}

// ---------- its round in a fight ----------
// 1 when it did something else than strike
private int think_first() {
    if (!thinks())
        return 0;
    fought = time() - fought_at > 20 ? 1 : fought + 1;
    fought_at = time();
    return "/daemon/tactics_d"->turn(this_object(), "fight", attacker);
}
