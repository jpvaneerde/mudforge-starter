inherit "std/object";

int query_trophy() { return 1; }

void create() {
    set_short("a wolf pelt");
    set_ids(({ "pelt", "wolf pelt" }));
    value = 40;
}
