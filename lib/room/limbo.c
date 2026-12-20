inherit "std/room";

void create() {
    set_short("Darkness");
    set_long("You lie senseless. Someone may revive you, or type 'release' to wake in the square.");
}

// nothing else may be listed here, so no exits
mapping query_exits() { return ([ ]); }
