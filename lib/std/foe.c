// A monster whose strength follows from its level.
inherit "std/monster";

void setup(string title, string word, int rank) {
    mapping own;
    set_short(title);
    set_ids(({ word }));
    kind = word;
    own = "/daemon/class_d"->query_natural_resists(word);   // from /etc/resistances.txt
    foreach (string type in keys(own))
        set_resist(type, own[type]);
    // written for the standard 25 levels; follows the game's top level (see /obj/rules)
    level = "/obj/rules"->scale_level(rank);
    hp = "/obj/rules"->monster_health(level);
    max_hp = hp;
    xp_value = "/obj/rules"->xp_per_kill(level);
    gold_value = "/obj/rules"->query_gold_per_kill(level);
}
