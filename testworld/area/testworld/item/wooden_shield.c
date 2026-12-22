inherit "std/armour";

void create() {
    set_short("a wooden shield");
    set_ids(({ "shield", "wooden shield" }));
    slot = "shield";
    points = 1;
    value = "/obj/rules"->days_pm(14);
}
