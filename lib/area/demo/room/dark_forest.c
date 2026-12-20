inherit "std/room";

void create() {
    set_short("Dark Forest");
    set_long("Branches close overhead. " + style("Something howls to the north.", "italic"));
    add_exit("south", "/area/demo/room/village_square");
    add_exit("north", "/area/demo/room/wolf_den");
    add_spawn("/area/demo/mob/goblin", 3);
}
