inherit "std/room";

void create() {
    set_short("Cellar");
    set_long("Cold and damp.");
    add_exit("up", "/area/testworld/room/village_square");
    add_item("/area/testworld/item/talking_sword");
    add_item("/area/testworld/item/round_bomb");
}
