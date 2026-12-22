inherit "std/container";

void create() {
    set_short("a leather bag");
    set_long("A sturdy bag with room for ten things. Put things in it with: put <thing> in bag.");
    set_ids(({ "bag", "leather bag" }));
    set_capacity(10);
    value = "/obj/rules"->days_pm(10);
}
