inherit "std/room";

void create() {
    set_short("Black Fen");
    set_long("Creatures of about level 7 prowl here.");
    add_exit("west", "/area/testworld/room/ambush_road");
    add_exit("east", "/area/testworld/room/broken_keep");
    add_spawn("/area/testworld/mob/bog_troll", 4);
}
