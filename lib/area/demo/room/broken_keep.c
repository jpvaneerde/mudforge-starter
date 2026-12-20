inherit "std/room";

void create() {
    set_short("Broken Keep");
    set_long("Creatures of about level 10 prowl here.");
    add_exit("west", "/area/demo/room/black_fen");
    add_exit("east", "/area/demo/room/sulphur_caves");
    add_spawn("/area/demo/mob/skeleton_knight", 4);
}
