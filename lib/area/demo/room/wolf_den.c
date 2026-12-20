inherit "std/room";

void create() {
    set_short("Wolf Den");
    set_long("Bones litter the ground.");
    add_exit("south", "/area/demo/room/dark_forest");
    add_exit("east", "/area/demo/room/thorn_thicket");
    add_spawn("/area/demo/mob/grey_wolf", 2);
}
