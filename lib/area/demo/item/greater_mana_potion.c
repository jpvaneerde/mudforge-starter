inherit "std/potion";

void create() {
    set_short("a greater mana potion");
    set_ids(({ "greater mana potion", "greater mana" }));
    set_potion(0, 60);
    value = "/obj/rules"->days_pm(11);
}
