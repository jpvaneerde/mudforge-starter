inherit "std/potion";

void create() {
    set_short("a healing potion");
    set_ids(({ "potion", "healing potion" }));
    set_potion(25, 0);
    value = "/obj/rules"->days_pm(3);
}
