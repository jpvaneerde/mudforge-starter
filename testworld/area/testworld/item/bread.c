inherit "std/food";

void create() {
    set_short("a loaf of bread");
    set_ids(({ "bread", "loaf", "loaf of bread" }));
    set_food(10, 1, 30);
    value = "/obj/rules"->days_pm(1) / 4 + 1;
}
