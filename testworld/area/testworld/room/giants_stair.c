inherit "std/room";

void create() {
    set_short("Giant's Stair");
    set_long("Creatures of about level 22 prowl here.");
    add_exit("west", "/area/testworld/room/drowned_chapel");
    add_exit("east", "/area/testworld/room/dragons_shelf");
    add_spawn("/area/testworld/mob/hill_giant", 4);
}
