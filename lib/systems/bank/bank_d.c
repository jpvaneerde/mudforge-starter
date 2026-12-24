// The bank: gold kept here is safe when you fall (a fall drops a tenth of the purse where you lie).
//   balance   deposit <gold|all>   withdraw <gold|all>   transfer <gold> to <player>     (at a bank)
// Each account is one record in the record store, and every change is in the bank's own ledger.

mapping accounts = ([ ]);   // player : gold

void create() { accounts = store_load("bank.accounts"); }

private void save(string who) { store_sync("bank.accounts", accounts, ({ who })); }

int balance(string who) { return accounts[who]; }

// the game itself takes gold for something that was agreed, such as rent, also from someone who is away: 1 when it was there
int charge(string who, int n, string why) {
    if (!trusted() || n < 0 || accounts[who] < n)
        return 0;
    accounts[who] -= n;
    if (!accounts[who])
        m_delete(accounts, who);
    save(who);
    log_file("bank.log", sprintf("%d %s charged %d for %s\n", time(), who, n, why));
    return 1;
}

private int amount(object who, string arg, int most) {
    int n;
    if (arg && "/daemon/message_d"->is_word(arg, "word_all"))
        return most;
    n = "/daemon/money_d"->parse(arg);
    if (n < 1)
        return 0;
    return n;
}

string command(object who, string verb, string arg) {
    string *two;
    string name, to;
    int n;
    object other;
    if (!trusted() || !objectp(who))
        return 0;
    name = who->query_name();
    if (!environment(who) || !environment(who)->query_prop("bank"))
        return "/daemon/message_d"->text("bank_there_is_no_bank_here", ({  })) + "\n";
    switch (verb) {
    case "balance":
        return "/daemon/message_d"->text("bank_you_have_gold_in_the", ({ accounts[name], who->query_gold() })) + "\n";
    case "deposit":
        n = amount(who, arg, who->query_gold());
        if (n < 1)
            return "/daemon/message_d"->text("bank_deposit_how_much_deposit_gold", ({  })) + "\n";
        if (!who->pay(n))
            return "/daemon/message_d"->text("bank_you_don_t_have_that", ({  })) + "\n";
        accounts[name] += n;
        save(name);
        log_file("bank.log", sprintf("%d %s deposit %d\n", time(), name, n));
        who->save_me();
        return "/daemon/message_d"->text("bank_you_deposit_gold_your_balance", ({ n, accounts[name] })) + "\n";
    case "withdraw":
        n = amount(who, arg, accounts[name]);
        if (n < 1)
            return "/daemon/message_d"->text("bank_withdraw_how_much_withdraw_gold", ({  })) + "\n";
        if (n > accounts[name])
            return "/daemon/message_d"->text("bank_you_only_have_gold_in", ({ accounts[name] })) + "\n";
        if (!who->receive_gold(n))
            return "/daemon/message_d"->text("bank_your_purse_can_t_hold", ({  })) + "\n";
        accounts[name] -= n;
        if (!accounts[name])
            m_delete(accounts, name);
        save(name);
        log_file("bank.log", sprintf("%d %s withdraw %d\n", time(), name, n));
        who->save_me();
        return "/daemon/message_d"->text("bank_you_withdraw_gold_your_balance", ({ n, accounts[name] })) + "\n";
    case "transfer":
        two = arg ? "/daemon/message_d"->split(arg, "word_to") : 0;
        if (!two || (n = "/daemon/money_d"->parse(two[0])) < 1)
            return "/daemon/message_d"->text("bank_transfer_gold_to_player", ({  })) + "\n";
        to = lower_case(two[1]);
        if (to == name || !"/daemon/social_d"->exists(to))
            return "/daemon/message_d"->text("bank_there_is_no_such_player", ({  })) + "\n";
        if (n > accounts[name])
            return "/daemon/message_d"->text("bank_you_only_have_gold_in2", ({ accounts[name] })) + "\n";
        accounts[name] -= n;
        if (!accounts[name])
            m_delete(accounts, name);
        accounts[to] += n;
        store_sync("bank.accounts", accounts, ({ name, to }));
        log_file("bank.log", sprintf("%d %s transfer %d to %s\n", time(), name, n, to));
        "/daemon/system_d"->ask("mail_d", "post", ({ to, "/daemon/message_d"->text("bank_the_bank", ({ })), "/daemon/message_d"->text("bank_transferred_into_your_account", ({ capitalize(name), "/daemon/money_d"->text(n) })) }));
        return "/daemon/message_d"->text("bank_you_transfer_gold_to", ({ n, capitalize(to) })) + "\n";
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

string economy_lines() { return "/daemon/message_d"->text("admin_bank_total", ({ total() })) + "\n"; }

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(accounts, name);
    save(name);
}
