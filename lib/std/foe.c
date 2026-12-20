// A monster whose strength follows from its level.
inherit "std/monster";

// what each wild kind shrugs off or fears
nosave mapping natural_resists = ([
    "viper": ([ "poison": 75 ]), "adder": ([ "poison": 75 ]), "scorpion": ([ "poison": 75, "physical": 10 ]),
    "lizard": ([ "physical": 15, "cold": -25 ]), "crab": ([ "physical": 20, "lightning": -25 ]),
    "bear": ([ "cold": 25, "physical": 10 ]), "wolf": ([ "cold": 15 ]), "boar": ([ "physical": 10 ]),
    "shade": ([ "shadow": 75, "physical": 40, "holy": -50 ]), "lurker": ([ "shadow": 25, "cold": 25, "holy": -25 ]),
    "hound": ([ "poison": 25, "fire": -10 ]), "stalker": ([ "poison": 50, "fire": -25 ]),
    "brute": ([ "physical": 15, "fire": -10 ]), "skulker": ([ "shadow": 25, "holy": -25 ]),
    "zealot": ([ "holy": 25, "shadow": -25 ]), "gull": ([ "lightning": -15 ]),
]);

void setup(string title, string word, int rank) {
    set_short(title);
    set_ids(({ word }));
    kind = word;
    foreach (string type in keys(natural_resists[word] || ([ ])))
        set_resist(type, natural_resists[word][type]);
    // written for the standard 25 levels; follows the game's top level (see /obj/rules)
    level = "/obj/rules"->scale_level(rank);
    hp = 12 + 9 * level;
    max_hp = hp;
    xp_value = "/obj/rules"->xp_per_kill(level);
    gold_value = "/obj/rules"->query_gold_per_kill(level);
}
