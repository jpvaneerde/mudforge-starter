// A pile of gold dropped when someone falls. Picking it up puts the gold in your purse.
// Only the game's own code makes these (wizard code may not copy /std/ programs).
inherit "std/object";

int amount;

void create() {
    set_short("some " + "/daemon/money_d"->word());
    set_ids(({ "/daemon/money_d"->word(), "gold", "coins", "coin", "money", "pile" }));
}

// the game sets the amount once, as the pile is made
void set_amount(int n) {
    if (!trusted() || amount)
        return;
    amount = n;
    set_short("a pile of " + "/daemon/money_d"->text(n));
}
int query_money() { return amount; }
int query_value() { return 0; }
