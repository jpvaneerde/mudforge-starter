inherit "std/armour";

void create() {
    set_short("a leather jerkin");
    set_ids(({ "jerkin", "leather jerkin" }));
    slot = "body";
    points = 2;
    set_resist("cold", 10);
    value = "/obj/rules"->days_pm(20);
}
