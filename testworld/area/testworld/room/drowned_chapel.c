inherit "std/room";

void create() {
    set_short("Drowned Chapel");
    set_long("Creatures of about level 19 prowl here.");
    add_exit("west", "/area/testworld/room/ogre_camp");
    add_exit("east", "/area/testworld/room/giants_stair");
    add_spawn("/area/testworld/mob/wraith", 4);
}
