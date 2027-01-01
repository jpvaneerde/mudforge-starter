inherit "std/foe";

void create() {
    ::create();
    setup("the Bog King", "king", 25);
    set_ids(({ "king", "bog king", "boss" }));
    hp = 2500;
    max_hp = 2500;
    xp_value = 1500;
    gold_value = 6000;
    train("guardian");
    gear_drop = 0;
    set_resist("poison", 50);
    set_resist("fire", -25);
    set_tactics("cunning");
}
