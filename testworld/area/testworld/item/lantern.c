inherit "std/torch";

void create() {
    set_short("an oil lantern");
    set_ids(({ "lantern", "oil lantern" }));
    set_fuel(3600);
    value = "/obj/rules"->days_pm(4);
}
