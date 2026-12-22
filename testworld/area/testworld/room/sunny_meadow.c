inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_prop("gather", ([ "herb": ({ "/area/testworld/item/herb" }) ]));
    set_short("Sunny Meadow");
    set_long("Long grass rustles.");
    add_exit("east", "/area/testworld/room/village_square");
    add_exit("south", "/area/testworld/room/quiet_stream");
    add_spawn("/area/testworld/mob/brown_rat", 2);
}
