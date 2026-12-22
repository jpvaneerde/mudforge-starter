inherit "std/foe";

void create() {
    ::create();
    setup("a hill giant", "giant", 22);
    train("guardian");
    arm("/area/testworld/item/quarter_staff");
    gear_drop = 5;
    set_resist("cold", 25);
    set_resist("lightning", -25);
}
