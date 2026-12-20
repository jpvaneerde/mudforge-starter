inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_prop("gather", ([ "herb": ({ "/area/demo/item/herb" }) ]));
    set_short("Sunny Meadow");
    set_long("Long grass rustles.");
    add_exit("east", "/area/demo/room/village_square");
    add_exit("south", "/area/demo/room/quiet_stream");
    add_spawn("/area/demo/mob/brown_rat", 2);
}
