inherit "std/foe";

void create() {
    ::create();
    setup("a goblin shaman", "shaman", 2);
    set_long("It mutters and sparks jump between its fingers.");
    set_ids(({ "shaman", "goblin shaman" }));
    hp = hp * 2 / 3;    // casters hit hard but fall sooner
    max_hp = hp;
    train("mage");
    arm("/area/demo/item/quarter_staff");
    loot = ([ "/area/demo/item/healing_potion": 60 ]);
    set_resist("lightning", 25);
    set_kin("goblins");
    set_tactics("caster");
}
