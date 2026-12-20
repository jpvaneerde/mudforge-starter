inherit "std/room";

void create() {
    set_short("Dragon's Shelf");
    set_long("Creatures of about level 25 prowl here.");
    add_exit("west", "/area/demo/room/giants_stair");
    add_spawn("/area/demo/mob/red_dragon", 4);
}
