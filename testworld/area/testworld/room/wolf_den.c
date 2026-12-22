inherit "std/room";

void create() {
    set_short("Wolf Den");
    set_long("Bones litter the ground.");
    add_exit("south", "/area/testworld/room/dark_forest");
    add_exit("east", "/area/testworld/room/thorn_thicket");
    add_spawn("/area/testworld/mob/grey_wolf", 2);
}
