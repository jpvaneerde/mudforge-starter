inherit "std/room";

void create() {
    set_short("Dark Forest");
    set_long("/daemon/message_d"->paint("Branches close overhead. {italic}Something howls to the north.{/}"));
    add_exit("south", "/area/demo/room/village_square");
    add_exit("north", "/area/demo/room/wolf_den");
    add_spawn("/area/demo/mob/goblin", 3);
}
