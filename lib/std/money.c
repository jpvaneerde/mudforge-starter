// A pile of gold dropped when someone falls. Picking it up puts the gold in your purse.
// Only the game's own code makes these (wizard code may not copy /std/ programs).
inherit "std/object";

int amount;

void create() {
    set_short("/daemon/message_d"->text("money_some", ({ "/daemon/money_d"->word() })));
    set_ids(({ "/daemon/money_d"->word(), "gold", "coins", "coin", "money", "pile" }));
}

// the game sets the amount once, as the pile is made
void set_amount(int n) {
    if (!trusted() || amount)
        return;
    amount = n;
    // "100 gold coins" for a game with one coin, else "a pile of 3 crowns 2 marks"
    if ("/daemon/money_d"->bare(n) == "" + n)
        set_short(n == 1 ? "/daemon/message_d"->text("money_a_coin", ({ "/daemon/money_d"->word() })) : "/daemon/message_d"->text("money_coins", ({ n, "/daemon/money_d"->word() })));
    else
        set_short("/daemon/message_d"->text("money_a_pile_of", ({ "/daemon/money_d"->text(n) })));
}
int query_money() { return amount; }
int query_value() { return 0; }
