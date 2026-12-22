inherit "std/foe";

void create() {
    ::create();
    setup("a brown rat", "rat", 1);
    set_ids(({ "rat", "brown rat" }));
    // vermin: weaker than a rank 1 foe, so a bare-handed level 1 can still win the first fight
    hp = 8;
    max_hp = 8;
    xp_value = 6;
    wander_every = 8;
    roam = ({ "/area/testworld/room/sunny_meadow", "/area/testworld/room/quiet_stream" });
    loot = ([ "/area/testworld/item/rat_tail": 60 ]);
}
