inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_prop("gather", ([ "moss": ({ "/area/testworld/item/moss" }) ]));
    set_short("Quiet Stream");
    set_long("Cold water over flat stones.");
    add_exit("north", "/area/testworld/room/sunny_meadow");
    add_exit("south", "/area/testworld/room/ambush_road");
    add_spawn("/area/testworld/mob/old_monk", 1);
}
