inherit "std/container";

void create() {
    set_short("a wooden chest");
    set_ids(({ "chest", "wooden chest" }));
}

// cannot be picked up
int is_fixed() { return 1; }
