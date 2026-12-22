inherit "std/food";

void create() {
    set_short("a bowl of stew");
    set_ids(({ "stew", "bowl", "bowl of stew" }));
    set_food(30, 2, 60);
    value = "/obj/rules"->days_pm(1) / 2 + 1;
}
