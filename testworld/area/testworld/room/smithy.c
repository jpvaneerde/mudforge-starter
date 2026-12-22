inherit "std/room";

void create() {
    set_prop("town", 1);
    set_prop("smith", 1);
    set_prop("no_combat", 1);
    set_short("The Smithy");
    set_long("A hot, loud forge. The smith will 'repair <thing>' or 'repair all' for what you wear and carry, " +
             "and 'enchant <thing>' for up to five levels of improvement, each costing three times the last. " +
             "'repair' alone shows what everything costs.");
    add_exit("west", "/area/testworld/room/market_hall");
}
