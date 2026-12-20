inherit "std/room";
// dark: bring a torch

void create() {
    set_short("Sulphur Caves");
    set_long("Creatures of about level 13 prowl here.");
    set_prop("dark", 1);
    add_exit("west", "/area/demo/room/broken_keep");
    add_exit("east", "/area/demo/room/ogre_camp");
    add_spawn("/area/demo/mob/cave_drake", 4);
}
