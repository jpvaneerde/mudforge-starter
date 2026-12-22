inherit "std/food";

void create() {
    set_short("a mug of ale");
    set_ids(({ "ale", "mug", "mug of ale" }));
    set_prop("drink", 1);
    set_food(5, 1, 30);
    value = "/obj/rules"->days_pm(1) / 4 + 1;
}
