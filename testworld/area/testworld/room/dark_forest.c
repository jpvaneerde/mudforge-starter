inherit "std/room";

void create() {
    set_short("Dark Forest");
    set_long("/daemon/message_d"->paint("Branches close overhead. {italic}Something howls to the north.{/}"));
    add_exit("south", "/area/testworld/room/village_square");
    add_exit("north", "/area/testworld/room/wolf_den");
    add_spawn("/area/testworld/mob/goblin", 3);
}
