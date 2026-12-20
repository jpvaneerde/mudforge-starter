// The inn of a village or city on the overland map: "/world/inn_<x>_<y>". Lockers (the same everywhere) and potions.
inherit "std/shop";

int is_inn() { return 1; }

void create() {
    mixed *place;
    int x, y;
    sscanf(file_name(this_object()), "/world/inn_%d_%d", x, y);
    place = "/daemon/map_d"->query_place(x, y);
    set_short((place ? place[0] : "The") + " Inn");
    set_long("A low room smelling of woodsmoke, stew and wet wool, with a bench by the hearth and a row of lockers along " +
             "the back wall. Anything you carry when you leave the game is left on the floor, so lock it away first: store <thing>, " +
             "retrieve <thing>, locker. The locker is free and the same at every inn. The host sells potions, bags, torches, lanterns and food: list, buy, eat. " +
             "No fighting and no magic in here.");
    set_prop("inn", 1);
    set_prop("no_magic", 1);
    set_prop("no_combat", 1);
    set_prop("town", 1);
    add_exit("out", "/world/" + x + "_" + y);
    foreach (string item in ({ "healing_potion", "greater_healing_potion", "mana_potion", "greater_mana_potion", "leather_bag", "torch", "lantern", "bread", "stew", "ale" }))
        add_stock("/area/demo/item/" + item);
}
