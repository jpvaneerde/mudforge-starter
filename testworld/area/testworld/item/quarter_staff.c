inherit "std/weapon";

void create() {
    set_short("a quarter staff");
    set_ids(({ "staff", "quarter staff" }));
    set_damage(7);
    set_hands(2);
    value = "/obj/rules"->days_pm(8);
}
