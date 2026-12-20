inherit "std/foe";

void create() {
    ::create();
    setup("a skeleton knight", "knight", 10);
    train("guardian");
    arm("/area/demo/item/quarter_staff");
    gear_drop = 5;
    set_resist("poison", 100);
    set_resist("holy", -50);
    set_resist("cold", 25);
}
