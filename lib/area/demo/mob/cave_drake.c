inherit "std/foe";

void create() {
    ::create();
    setup("a cave drake", "drake", 13);
    train("mage");
    hp = hp * 2 / 3;    // casters hit hard but fall sooner
    max_hp = hp;
    set_resist("fire", 50);
    set_resist("cold", -25);
    set_tactics("caster");
}
