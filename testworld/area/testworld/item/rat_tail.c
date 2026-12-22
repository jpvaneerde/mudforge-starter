inherit "std/object";

int query_trophy() { return 1; }

void create() {
    set_short("a rat tail");
    set_ids(({ "tail", "rat tail" }));
    value = 6;
}
