// Something that fights at a player's side for a while (see "summon" in /etc/skill_words.txt). A file of your own sets its looks:
//   inherit "std/ally";
//   void create() { ::create(); setup("a grey wolf", "wolf", 1); set_long("..."); }
// Its level, and when it goes, come from the skill.
inherit "std/foe";

nosave object master;

object query_master() { return master; }
int query_side() { return 1; }          // the players' side

void serve(object who, int rank, int seconds) {
    if (!trusted())
        return;
    master = who;
    level = rank < 1 ? 1 : rank;
    max_hp = "/obj/rules"->monster_health(level);
    hp = max_hp;
    xp_value = 0;
    gold_value = 0;
    set_aggro("off");
    call_out("leave", seconds < 1 ? 1 : seconds);
}

void leave() {
    if (environment())
        tell_room(environment(), "/daemon/message_d"->text("step_fades", ({ capitalize(short()) })) + "\n");
    destruct(this_object());
}

// it goes where its master goes, and turns on whatever its master fights
void heart_beat() {
    object foe = master ? master->query_attacker() : 0;
    if (foe && environment(foe) == environment() && !attacker)
        attack(foe);
    ::heart_beat();
}
void on_attack(object who, object target) { if (who == master && target != this_object()) attack(target); }
void on_leave(object who, mixed to) { if (who == master && stringp(to)) call_out("follow", 0, to); }
void follow(string to) { if (master && environment(master) && environment(master) != environment()) move_object(environment(master)); }
