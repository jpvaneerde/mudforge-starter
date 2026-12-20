// The bank: gold kept here is safe when you fall (a fall drops a tenth of the purse where you lie).
//   balance   deposit <gold|all>   withdraw <gold|all>   transfer <gold> to <player>     (at a bank)
// Each account is one record in the record store, and every change is in the bank's own ledger.

mapping accounts = ([ ]);   // player : gold

void create() { accounts = store_load("bank.accounts"); }

private void save(string who) { store_sync("bank.accounts", accounts, ({ who })); }

int balance(string who) { return accounts[who]; }

private int amount(object who, string arg, int most) {
    int n;
    if (arg == "all")
        return most;
    if (!arg || sscanf(arg, "%d", n) != 1 || n < 1)
        return 0;
    return n;
}

string command(object who, string verb, string arg) {
    string name, to;
    int n;
    object other;
    if (!trusted() || !objectp(who))
        return 0;
    name = who->query_name();
    if (!environment(who) || !environment(who)->query_prop("bank"))
        return "There is no bank here. The bank is north of the Market Hall.\n";
    switch (verb) {
    case "balance":
        return "You have " + accounts[name] + " gold in the bank and " + who->query_gold() + " in your purse.\n";
    case "deposit":
        n = amount(who, arg, who->query_gold());
        if (n < 1)
            return "Deposit how much? deposit <gold> or deposit all\n";
        if (!who->pay(n))
            return "You don't have that much.\n";
        accounts[name] += n;
        save(name);
        log_file("bank.log", sprintf("%d %s deposit %d\n", time(), name, n));
        who->save_me();
        return "You deposit " + n + " gold. Your balance is " + accounts[name] + ".\n";
    case "withdraw":
        n = amount(who, arg, accounts[name]);
        if (n < 1)
            return "Withdraw how much? withdraw <gold> or withdraw all\n";
        if (n > accounts[name])
            return "You only have " + accounts[name] + " gold in the bank.\n";
        if (!who->receive_gold(n))
            return "Your purse can't hold that much at once.\n";
        accounts[name] -= n;
        if (!accounts[name])
            m_delete(accounts, name);
        save(name);
        log_file("bank.log", sprintf("%d %s withdraw %d\n", time(), name, n));
        who->save_me();
        return "You withdraw " + n + " gold. Your balance is " + accounts[name] + ".\n";
    case "transfer":
        if (!arg || sscanf(arg, "%d to %s", n, to) != 2 || n < 1)
            return "transfer <gold> to <player>\n";
        to = lower_case(to);
        if (to == name || !"/daemon/mail_d"->exists(to))
            return "There is no such player.\n";
        if (n > accounts[name])
            return "You only have " + accounts[name] + " gold in the bank.\n";
        accounts[name] -= n;
        if (!accounts[name])
            m_delete(accounts, name);
        accounts[to] += n;
        store_sync("bank.accounts", accounts, ({ name, to }));
        log_file("bank.log", sprintf("%d %s transfer %d to %s\n", time(), name, n, to));
        "/daemon/mail_d"->post(to, "the bank", capitalize(name) + " transferred " + n + " gold into your account.");
        return "You transfer " + n + " gold to " + capitalize(to) + ".\n";
    }
    return 0;
}

// for the administrator's economy view
int total() {
    int sum;
    if (!trusted())
        return 0;
    foreach (string who in keys(accounts))
        sum += accounts[who];
    return sum;
}
