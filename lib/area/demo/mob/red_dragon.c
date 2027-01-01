inherit "std/foe";

void create() {
    ::create();
    setup("a red dragon", "dragon", 25);
    train("mage");
    hp = hp * 2 / 3;    // casters hit hard but fall sooner
    max_hp = hp;
    set_resist("fire", 75);
    set_resist("cold", -50);
    set_tactics("caster,grudge");
}
