inherit "std/foe";

void create() {
    ::create();
    setup("a bandit", "bandit", 4);
    arm("/area/testworld/item/quarter_staff");
    gear_drop = 5;
}
