inherit "std/room";

void create() {
    set_prop("town", 1);
    set_prop("estate", 1);
    set_prop("no_combat", 1);
    set_short("Estate Office");
    set_long("A clerk sits behind a high desk with keys on little hooks. Houses and clan halls are let here. " +
             "'house' shows your lease, 'house buy' takes one (" + "/daemon/money_d"->text("/obj/rules"->price("house_days", 90)) + ", then rent), " +
             "'clan create <name>' founds a clan (" + "/daemon/money_d"->text("/obj/rules"->price("clan_days", 6)) + "), and 'house claim' returns " +
             "things from a lost home. Type 'home' or 'hall' to go to yours.");
    add_exit("north", "/area/testworld/room/village_square");
    add_exit("east", "/area/testworld/room/boutique");
}
