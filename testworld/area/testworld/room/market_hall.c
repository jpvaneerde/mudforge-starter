inherit "std/room";

void create() {
    set_prop("town", 1);
    set_prop("auction", 1);
    set_prop("no_combat", 1);
    set_short("Market Hall");
    set_long("A long hall where sellers leave their goods with the clerk. 'auction' lists what is for sale, " +
             "'auction sell <thing> <price>' puts something up (5% fee, a week), 'auction buy <id>', 'auction collect' " +
             "for gold from sales. Two players who stand together can also swap things safely: 'trade <name>'.");
    add_exit("west", "/area/testworld/room/market_stall");
    add_exit("east", "/area/testworld/room/smithy");
    add_exit("north", "/area/testworld/room/bank");
}
