inherit "std/foe";

void create() {
    ::create();
    setup("an ogre", "ogre", 16);
    train("guardian");
    arm("/area/testworld/item/quarter_staff");
    gear_drop = 5;
    set_resist("physical", 10);
}
