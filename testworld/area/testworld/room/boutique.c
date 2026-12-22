inherit "std/shop";

void create() {
    set_prop("town", 1);
    set_prop("boutique", 1);
    set_prop("no_combat", 1);
    set_short("Boutique");
    set_long("Furniture, trophies stands and finery. 'list' shows the furniture for sale; 'vanity list' titles and name colours; " +
             "'pet buy <cat|dog|fox|owl|rabbit> <name>' finds you a companion. Furniture is carried home and placed with 'house place'.");
    add_exit("west", "/area/testworld/room/estate_office");
    foreach (string item in ({ "chair", "table", "bed", "rug", "lantern", "bookshelf", "banner", "fireplace", "chandelier", "statue" }))
        add_stock("/area/testworld/item/furn_" + item);
}
