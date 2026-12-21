inherit "std/room";

void create() {
    set_prop("outdoors", 1);
    set_prop("town", 1);
    set_short("Village Square");
    set_long("/daemon/message_d"->paint("A worn {bold}well{/} stands in the middle of a muddy square."));
    add_exit("north", "/area/demo/room/dark_forest");
    add_exit("down", "/area/demo/room/village_cellar");
    add_exit("east", "/area/demo/room/market_stall");
    add_exit("west", "/area/demo/room/sunny_meadow");
    add_exit("up", "/area/demo/room/inn");
    add_exit("south", "/area/demo/room/estate_office");
    add_exit("out", "/world/8_11");   // onto the overland map (see /map/entries.txt)
    load_object("/obj/builder");
    add_item("/area/demo/item/notice_board");
    add_item("/area/demo/item/wooden_chest");
    add_item("/area/demo/item/guestbook");
    add_item("/area/demo/item/crooked_wand");
    add_item("/area/demo/item/gold_coin");
}

// the one crackling staff comes back here once it is lost
void init() {
    add_unique("/area/demo/item/crackling_staff");
}
