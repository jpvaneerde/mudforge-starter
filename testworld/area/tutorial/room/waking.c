inherit "std/tutorial_room";

void create() {
    ::create();
    set_short("A Farmhouse Loft");
    set_long("You wake under a heap of wool blankets in a farmhouse loft, the rafters hung with drying onions " +
             "and bundles of sage. Wind worries the shutters, and the smell of woodsmoke and baking bread rises " +
             "through the floorboards. A worn board nailed beside the door to the north carries a message.");
    add_detail("board", "Burned into the wood in a careful hand: 'Well met, stranger. The Ages turn, and a thread has " +
             "brought you here. Five rooms lie ahead and each will teach you one thing. Say 'skip' at any time " +
             "to go straight down to the village.'");
    add_detail("sign", "Burned into the wood in a careful hand: 'Well met, stranger. The Ages turn, and a thread has " +
             "brought you here. Five rooms lie ahead and each will teach you one thing. Say 'skip' at any time " +
             "to go straight down to the village.'");
    add_detail("onions", "Braided strings of them, and sage tied in grey-green bundles. Someone has kept this house well.");
    set_lesson("Type '{cmd:look}' to see where you are, and '{cmd:look} board' to read the board. Then walk 'north' (or just 'n').");
    add_exit("north", "/area/tutorial/room/armoury");
}
