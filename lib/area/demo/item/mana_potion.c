inherit "std/potion";

void create() {
    set_short("a mana potion");
    set_ids(({ "mana potion", "mana" }));
    set_potion(0, 25);
    value = "/obj/rules"->days_pm(4);
}
