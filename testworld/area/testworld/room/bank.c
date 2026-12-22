inherit "std/room";

void create() {
    set_prop("town", 1);
    set_prop("bank", 1);
    set_prop("no_combat", 1);
    set_short("The Bank");
    set_long("Marble counters and a heavy iron vault. Gold in the bank is safe; gold in your purse is not, " +
             "for a fall leaves a tenth of it where you lie. 'balance', 'deposit <amount|all>', 'withdraw <amount|all>', " +
             "and 'transfer <amount> to <player>' to send gold to someone's account.");
    add_exit("south", "/area/testworld/room/market_hall");
}
