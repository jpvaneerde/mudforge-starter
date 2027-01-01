inherit "std/foe";

void create() {
    ::create();
    setup("a wraith", "wraith", 19);
    train("mage");
    hp = hp * 2 / 3;    // casters hit hard but fall sooner
    max_hp = hp;
    set_resist("physical", 30);
    set_resist("shadow", 75);
    set_resist("holy", -50);
    set_resist("poison", 100);
    set_tactics("caster");
}
