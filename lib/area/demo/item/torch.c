inherit "std/torch";

void create() {
    set_short("a pitch torch");
    set_ids(({ "torch", "pitch torch" }));
    set_fuel(600);
    value = "/obj/rules"->days_pm(1) / 2 + 1;
}
