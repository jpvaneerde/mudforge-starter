inherit "std/potion";

void create() {
    set_short("a greater healing potion");
    set_ids(({ "greater healing potion", "greater healing" }));
    set_potion(60, 0);
    value = "/obj/rules"->days_pm(9);
}
