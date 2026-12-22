inherit "std/room";
// dark: bring a torch

void create() {
    set_short("Sulphur Caves");
    set_long("Creatures of about level 13 prowl here.");
    set_prop("dark", 1);
    add_exit("west", "/area/testworld/room/broken_keep");
    add_exit("east", "/area/testworld/room/ogre_camp");
    add_spawn("/area/testworld/mob/cave_drake", 4);
}
