inherit "std/shop";

void create() {
    set_short("Market Stall");
    set_long("A patient trader guards her wares. You can list, buy and sell. She also sews: recipes, craft.");
    set_prop("crafting", ({ "tailoring" }));
    set_prop("town", 1);
    add_exit("west", "/area/testworld/room/village_square");
    add_exit("east", "/area/testworld/room/market_hall");
    foreach (string item in ({ "sharp_dagger", "leather_cap", "leather_jerkin", "wooden_shield", "healing_potion" }))
        add_stock("/area/testworld/item/" + item);
}
