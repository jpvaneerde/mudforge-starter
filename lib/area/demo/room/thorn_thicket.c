inherit "std/room";

void create() {
    set_short("Thorn Thicket");
    set_long("Thorns tug at your clothes.");
    add_exit("west", "/area/demo/room/wolf_den");
    add_spawn("/area/demo/mob/goblin_shaman", 1);
}
