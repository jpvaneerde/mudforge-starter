inherit "std/room";

void create() {
    set_short("Cellar");
    set_long("Cold and damp.");
    add_exit("up", "/area/demo/room/village_square");
    add_item("/area/demo/item/talking_sword");
    add_item("/area/demo/item/round_bomb");
}
