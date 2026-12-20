inherit "std/weapon";

void create() {
    set_short("a knotted club");
    set_ids(({ "club", "knotted club" }));
    set_damage(4);
    value = "/obj/rules"->days_pm(4);
}
