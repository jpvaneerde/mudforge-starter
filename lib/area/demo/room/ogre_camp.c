inherit "std/room";

void create() {
    set_short("Ogre Camp");
    set_long("Creatures of about level 16 prowl here.");
    add_exit("west", "/area/demo/room/sulphur_caves");
    add_exit("east", "/area/demo/room/drowned_chapel");
    add_spawn("/area/demo/mob/ogre", 4);
}
