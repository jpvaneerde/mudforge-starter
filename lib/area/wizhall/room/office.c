inherit "std/room";

private int admin_here(object who) { return who && who->query_name() == query_admin(); }

void create() {
    set_short("The Administrator's Office");
    set_long("A quiet room under the roof, panelled in walnut. A broad desk faces a round window that looks out " +
             "over the whole of the Westlands, every road and river small and clear as if drawn in ink. Shelves " +
             "hold ledgers of rooms, accounts and quests. A brass lamp throws a warm circle on the desk, and the " +
             "stair down to the Hall of Wizards creaks a little under your feet.");
    add_detail("desk", "Oak, scarred and tidy. A blotter, a pen, and a ledger left open at today's page.");
    add_detail("window", "Past the glass the map lies spread out like a morning: the village in its green, the hills pale to the west, the sea to the east.");
    add_detail("ledgers", "Row on row, spines labelled in a small, neat hand: Rooms, Accounts, Quests, Bans.");
    add_detail("lamp", "Brass, heavy, always lit.");
    add_exit("down", "/area/wizhall/room/hall");
}

// nobody else is here: anyone who arrives by other means is sent back down
void init() {
    if (this_player() && !admin_here(this_player())) {
        tell_object(this_player(), "A cold hand seems to turn you about, and you find yourself back in the hall.\n");
        this_player()->move_object("/area/wizhall/room/hall");
    }
}
