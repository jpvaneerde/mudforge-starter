inherit "std/shop";

int is_inn() { return 1; }

void create() {
    set_prop("inn", 1);
    set_short("Village Inn");
    set_long("A warm room above the square, lined with lockers. Anything you carry when you leave\n" +
             "the game is left on the floor, so lock it away first: store <thing>, retrieve <thing>,\n" +
             "locker. Each player has " + "/obj/rules"->query_locker_slots() + " free places, the same locker at every inn,\n" +
             "and things are kept for good. The innkeeper sells potions and bags: list, buy. The back table is an alchemy station: recipes, craft. No fighting and\n" +
             "no magic in here.");
    set_prop("no_magic", 1);
    set_prop("town", 1);
    set_prop("no_combat", 1);
    set_prop("crafting", ({ "alchemy" }));
    add_exit("down", "/area/testworld/room/village_square");
    foreach (string item in ({ "healing_potion", "greater_healing_potion", "mana_potion", "greater_mana_potion", "leather_bag" }))
        add_stock("/area/testworld/item/" + item);
}
