// Safe trading between two players standing in the same room. Nothing changes hands until both accept
// the same offer, and a change to the offer withdraws both acceptances.
//
//   trade <player>      ask, or agree to a request     trade add <thing>   trade remove <thing>
//   trade gold <n>      trade show                      trade accept        trade cancel

nosave mapping asks = ([ ]);        // asker : ([ "to": name, "at": time ])
nosave mapping deals = ([ ]);       // each of the two names : the shared deal
#define WAIT "/obj/rules"->tune("trade_wait", 300)

private string other(mapping d, string name);
private void drop(mapping d, string why);

private mapping deal_of(string name) {
    mapping d = deals[name];
    if (d && d["at"] + WAIT < time()) {
        drop(d, "/daemon/message_d"->text("trade_the_trade_timed_out", ({ })));
        return 0;
    }
    // the other one is not here any more, whatever way they went
    if (d && !find_player(other(d, name))) {
        drop(d, "/daemon/message_d"->text("trade_calls_the_trade_off", ({ capitalize(other(d, name)) })));
        return 0;
    }
    return d;
}
void on_quit(object who) {
    if (trusted() && objectp(who) && deals[who->query_name()])
        drop(deals[who->query_name()], "/daemon/message_d"->text("trade_calls_the_trade_off", ({ capitalize(who->query_name()) })));
}

private string other(mapping d, string name) { return d["a"] == name ? d["b"] : d["a"]; }

private void drop(mapping d, string why) {
    foreach (string who in ({ d["a"], d["b"] })) {
        map_delete(deals, who);
        if (find_player(who))
            tell_object(find_player(who), why + "\n");
    }
}

// what both sides see
private string show(mapping d, string me) {
    string out = "/daemon/message_d"->text("trade_trade_between_and", ({ capitalize(d["a"]), capitalize(d["b"]) })) + "\n";
    foreach (string who in ({ d["a"], d["b"] })) {
        string *names = ({ });
        foreach (object ob in d["items"][who])
            if (objectp(ob))
                names += ({ ob->short() });
        out += "/daemon/message_d"->text("trade_offers", ({ capitalize(who), sizeof(names) ? implode(names, ", ") : "/daemon/message_d"->text("trade_no_things", ({ })), d["gold"][who] ? "/daemon/message_d"->text("trade_and", ({ "/daemon/money_d"->text(d["gold"][who]) })) : "", d["ok"][who] ? "/daemon/message_d"->text("trade_accepted", ({ })) : "" })) + "\n";
    }
    return out;
}

private void changed(mapping d) {
    d["ok"] = ([ d["a"]: 0, d["b"]: 0 ]);
    d["at"] = time();
}

private int carried(object who, object ob) {
    return objectp(ob) && (environment(ob) == who || environment(environment(ob)) == who && environment(ob)->query_capacity() > 0);
}

private string finish(mapping d) {
    object pa = find_player(d["a"]);
    object pb = find_player(d["b"]);
    object *sides;
    mapping boxes = ([ ]);
    if (!pa || !pb || environment(pa) != environment(pb))
        return "/daemon/message_d"->text("trade_you_are_no_longer", ({ }));
    // everything must still be there and fit
    foreach (string who in ({ d["a"], d["b"] })) {
        object p = find_player(who);
        foreach (object ob in d["items"][who])
            if (!carried(p, ob))
                return "/daemon/message_d"->text("trade_no_longer_has_everything", ({ capitalize(who) }));
        if (d["gold"][who] > p->query_gold())
            return "/daemon/message_d"->text("trade_no_longer_has_the", ({ capitalize(who), "/daemon/money_d"->word() }));
    }
    if (sizeof(d["items"][d["a"]]) > pb->free_places() + sizeof(d["items"][d["b"]]) ||
        sizeof(d["items"][d["b"]]) > pa->free_places() + sizeof(d["items"][d["a"]]))
        return "/daemon/message_d"->text("trade_one_of_you_has", ({ }));
    // everything must be tradeable before anything is packed, so a refusal can't strand one side's things
    foreach (string who in ({ d["a"], d["b"] }))
        foreach (object ob in d["items"][who])
            if (!find_player(who)->can_pack(ob))
                return "/daemon/message_d"->text("trade_something_in_the_offer", ({ }));
    // pack both sides first, then hand over
    foreach (string who in ({ d["a"], d["b"] })) {
        mixed *packed = ({ });
        foreach (object ob in d["items"][who]) {
            mapping e = find_player(who)->pack_item(ob);
            if (!e)
                return "/daemon/message_d"->text("trade_something_in_the_offer", ({ }));
            packed += ({ e });
        }
        boxes[who] = packed;
    }
    foreach (string who in ({ d["a"], d["b"] })) {
        object to = find_player(other(d, who));
        foreach (mapping e in boxes[who])
            if (!to->unpack_item(e))
                // no room after all: it goes back to its owner, who has just made the space
                find_player(who)->unpack_item(e);
        if (d["gold"][who] && find_player(who)->pay(d["gold"][who]) && !to->receive_gold(d["gold"][who]))
            find_player(who)->receive_gold(d["gold"][who]);     // it could not arrive: it goes back
    }
    // both sides are saved at once, so a crash can't undo one half of the swap
    pa->save_me();
    pb->save_me();
    return 0;
}

string command(object who, string arg) {
    string name, verb, rest, with;
    mapping d;
    object ob, target;
    int n;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    d = deal_of(name);
    // "trade credits 5", where the money is called that
    if (verb == lower_case("/daemon/money_d"->word()))
        verb = "gold";
    switch (verb) {
    case "":
        return d ? show(d, name) : "/daemon/message_d"->text("trade_trade_with_whom_trade", ({ })) + "\n";
    case "show":
        return d ? show(d, name) : "/daemon/message_d"->text("trade_you_are_not_trading2", ({ })) + "\n";
    case "cancel":
        if (!d)
            return "/daemon/message_d"->text("trade_you_are_not_trading", ({  })) + "\n";
        drop(d, "/daemon/message_d"->text("trade_calls_the_trade_off", ({ capitalize(name) })));
        return 0;
    case "add":
        if (!d)
            return "/daemon/message_d"->text("trade_you_are_not_trading", ({  })) + "\n";
        ob = rest ? who->find_item(rest) : 0;
        if (!ob)
            return "/daemon/message_d"->text("trade_add_what_it_must_be", ({  })) + "\n";
        if (ob->query_unique() || ob->query_capacity() > 0 && !ob->query_lid())
            return "/daemon/message_d"->text("trade_that_can_t_be_traded", ({  })) + "\n";
        // the other one sees a name: not what is still in it
        if (sizeof(all_inventory(ob)))
            return "/daemon/message_d"->text("trade_empty_it_first", ({ capitalize(ob->short()) })) + "\n";
        if (member_array(ob, d["items"][name]) >= 0)
            return "/daemon/message_d"->text("trade_it_is_already_in_the", ({  })) + "\n";
        if (sizeof(d["items"][name]) >= 6)
            return "/daemon/message_d"->text("trade_up_to_six_things_at", ({  })) + "\n";
        d["items"][name] += ({ ob });
        changed(d);
        tell_object(find_player(other(d, name)), show(d, other(d, name)));
        return show(d, name);
    case "remove":
        if (!d)
            return "/daemon/message_d"->text("trade_you_are_not_trading", ({  })) + "\n";
        ob = rest ? present(rest, who) || (who->find_item(rest)) : 0;
        if (!ob || member_array(ob, d["items"][name]) < 0)
            return "/daemon/message_d"->text("trade_that_is_not_in_your", ({  })) + "\n";
        d["items"][name] -= ({ ob });
        changed(d);
        tell_object(find_player(other(d, name)), show(d, other(d, name)));
        return show(d, name);
    case "gold": case "money": case "coins":
        if (!d)
            return "/daemon/message_d"->text("trade_you_are_not_trading", ({  })) + "\n";
        if (!rest || (n = "/daemon/money_d"->parse(rest)) < 1 && rest != "0" || n > who->query_gold())
            return "/daemon/message_d"->text("trade_offer_how_much_gold_you", ({ who->query_gold() })) + "\n";
        d["gold"][name] = n;
        changed(d);
        tell_object(find_player(other(d, name)), show(d, other(d, name)));
        return show(d, name);
    case "accept":
        if (!d)
            return "/daemon/message_d"->text("trade_you_are_not_trading", ({  })) + "\n";
        d["ok"][name] = 1;
        d["at"] = time();
        if (!d["ok"][other(d, name)]) {
            "/daemon/message_d"->send(find_player(other(d, name)), "trade_accepts_the_offer_trade", ({ capitalize(name) }));
            return "/daemon/message_d"->text("trade_you_accept_waiting_for", ({ capitalize(other(d, name)) })) + "\n";
        }
        with = finish(d);
        if (with) {
            changed(d);
            tell_object(find_player(other(d, name)), with + "\n");
            return with + "\n";
        }
        with = "/daemon/message_d"->text("trade_and_complete_a_trade", ({ capitalize(d["a"]), capitalize(d["b"]) }));
        "/daemon/system_d"->ask("achievement_d", "count", ({ d["a"], "trades", 1 }));
        "/daemon/system_d"->ask("achievement_d", "count", ({ d["b"], "trades", 1 }));
        drop(d, with);
        return 0;
    }
    // trade <player>
    if (d)
        return "/daemon/message_d"->text("trade_you_are_already_trading_trade", ({  })) + "\n";
    target = find_player(lower_case(verb));
    if (!target || target == who || environment(target) != environment(who) || target->unseen_by(who))
        return "/daemon/message_d"->text("trade_there_is_no_one_like", ({  })) + "\n";
    if (deal_of(target->query_name()))
        return "/daemon/message_d"->text("trade_is_already_in_a_trade", ({ capitalize(target->query_name()) })) + "\n";
    if (asks[target->query_name()] && asks[target->query_name()]["to"] == name && asks[target->query_name()]["at"] + WAIT > time()) {
        map_delete(asks, target->query_name());
        d = ([ "a": target->query_name(), "b": name, "items": ([ target->query_name(): ({ }), name: ({ }) ]),
               "gold": ([ target->query_name(): 0, name: 0 ]), "ok": ([ target->query_name(): 0, name: 0 ]), "at": time() ]);
        deals[name] = d;
        deals[target->query_name()] = d;
        "/daemon/message_d"->send(target, "trade_agrees_to_trade_trade", ({ capitalize(name) }));
        return "/daemon/message_d"->text("trade_you_start_trading_with_trade", ({ capitalize(target->query_name()) })) + "\n";
    }
    asks[name] = ([ "to": target->query_name(), "at": time() ]);
    "/daemon/message_d"->send(target, "trade_asks_to_trade_type", ({ capitalize(name), name }));
    return "/daemon/message_d"->text("trade_you_ask_to_trade", ({ capitalize(target->query_name()) })) + "\n";
}
