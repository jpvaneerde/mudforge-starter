inherit "std/armour";

void create() {
    set_short("a leather cap");
    set_ids(({ "cap", "leather cap" }));
    slot = "head";
    points = 1;
    value = "/obj/rules"->days_pm(5);
}
