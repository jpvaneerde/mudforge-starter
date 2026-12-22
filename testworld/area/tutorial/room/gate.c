inherit "std/tutorial_room";

void create() {
    ::create();
    set_short("The Village Gate");
    set_long("A tall gate of weathered oak stands open between two stone posts, each carved with a worn circle " +
             "that no one in the village can explain. The road beyond runs north to the village square, and " +
             "you can hear its bustle on the wind: carts, voices, a smith's hammer. Behind you the farm is quiet.");
    add_detail("posts", "Each carries a circle cut into the stone, so old and worn that rain has softened it to a shadow. " +
             "Folk touch it for luck as they pass.");
    set_lesson("Before you go: '{cmd:races}' and '{cmd:race} <name>' tell you about the peoples of this world. " +
               "Go 'north' and the road takes you to the village square. " +
               "It has an inn for resting, a shop, and easy beasts nearby for your first real fights. Good luck!");
    add_exit("south", "/area/tutorial/room/voices");
    add_exit("north", "/area/testworld/room/village_square");
    set_prop("one_way", ({ "north" }));      // the tutorial is left for good
}

void init() {
    ::init();
    add_action("through", "north");
    add_action("through", "n");
}

// walking out finishes the tutorial
int through(string arg) {
    this_player()->tutorial_done(1);
    return 1;
}
