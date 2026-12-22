inherit "std/weapon";

void create() {
    set_short("a sharp dagger");
    set_ids(({ "dagger", "sharp dagger" }));
    set_damage(6);
    value = "/obj/rules"->days_pm(8);
}
