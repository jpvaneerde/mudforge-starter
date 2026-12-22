inherit "std/room";

void create() {
    set_short("Ogre Camp");
    set_long("Creatures of about level 16 prowl here.");
    add_exit("west", "/area/testworld/room/sulphur_caves");
    add_exit("east", "/area/testworld/room/drowned_chapel");
    add_spawn("/area/testworld/mob/ogre", 4);
}
