inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_prop("gather", ([ "moss": ({ "/area/demo/item/moss" }) ]));
    set_short("Quiet Stream");
    set_long("Cold water over flat stones.");
    add_exit("north", "/area/demo/room/sunny_meadow");
    add_exit("south", "/area/demo/room/ambush_road");
    add_spawn("/area/demo/mob/old_monk", 1);
}
