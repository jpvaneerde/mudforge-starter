inherit "std/foe";

void create() {
    ::create();
    setup("a grey wolf", "wolf", 3);
    set_long("Lean, hungry and not alone.");
    set_ids(({ "wolf", "grey wolf" }));
    aggressive = 1;
    flee_below = 8;
    pack = "wolves";
    set_tactics("pack");        // how it fights: /etc/tactics.txt
    loot = ([ "/area/demo/item/wolf_pelt": 100 ]);
}
