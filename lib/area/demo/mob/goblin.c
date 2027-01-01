// One blueprint, many clones, each with its own hit points.
inherit "std/foe";

void create() {
    ::create();
    setup("a goblin", "goblin", 1);
    set_long("Small, green and annoyed.");
    set_ids(({ "goblin", "a goblin" }));
    loot = ([ "/area/demo/item/healing_potion": 25, "/area/demo/item/sharp_dagger": 10 ]);
    arm("/area/demo/item/knotted_club");
    set_kin("goblins");          // the shaman is one of them
    set_tactics("coward");
}

void init() {
    ::init();
    if (interactive(this_player()))
        call_out("taunt", 1);
}

void taunt() {
    if (environment())
        tell_room(environment(), "A goblin snarls.\n", this_object());
}
