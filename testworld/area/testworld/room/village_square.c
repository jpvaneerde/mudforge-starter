inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_prop("town", 1);
    set_short("Village Square");
    set_long("/daemon/message_d"->paint("A worn {bold}well{/} stands in the middle of a muddy square."));
    add_exit("north", "/area/testworld/room/dark_forest");
    add_exit("down", "/area/testworld/room/village_cellar");
    add_exit("east", "/area/testworld/room/market_stall");
    add_exit("west", "/area/testworld/room/sunny_meadow");
    add_exit("up", "/area/testworld/room/inn");
    add_exit("south", "/area/testworld/room/estate_office");
    add_exit("out", "/world/8_11");   // onto the overland map (see /map/entries.txt)
    load_object("/obj/builder");
    add_item("/area/testworld/item/notice_board");
    add_item("/area/testworld/item/wooden_chest");
    add_item("/area/testworld/item/guestbook");
    add_item("/area/testworld/item/crooked_wand");
    add_item("/area/testworld/item/gold_coin");
}

// the one crackling staff comes back here once it is lost
void init() {
    add_unique("/area/testworld/item/crackling_staff");
}
