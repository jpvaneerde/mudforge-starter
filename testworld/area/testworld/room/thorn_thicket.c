inherit "std/room";

void create() {
    set_short("Thorn Thicket");
    set_long("Thorns tug at your clothes.");
    add_exit("west", "/area/testworld/room/wolf_den");
    add_spawn("/area/testworld/mob/goblin_shaman", 1);
}
