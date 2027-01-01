inherit "std/foe";

void create() {
    ::create();
    setup("a bog troll", "troll", 7);
    set_resist("fire", -50);
    set_resist("poison", 50);
    set_tactics("grudge");
}
