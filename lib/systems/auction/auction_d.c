// The auction house at the Market Hall. A listing costs a fee, which is not given back, and runs a week.
// A sale pays the seller the price less a cut; both are gold sinks. Gold from sales waits until collected.
//
//   auction [list]    auction sell <thing> <price>    auction buy <id>    auction cancel <id>
//   auction mine      auction collect

mapping listings = ([ ]);   // id : ([ "seller", "entry", "price", "until" ])
mapping proceeds = ([ ]);   // seller : gold
mapping returned = ([ ]);   // seller : ({ entries that came back unsold })
int next_id = 1;
#define FEE_PERCENT "/obj/rules"->tune("auction_fee_percent", 5)
#define CUT_PERCENT "/obj/rules"->tune("auction_cut_percent", 10)
#define DAYS "/obj/rules"->tune("auction_days", 7)
#define MAX_LISTINGS "/obj/rules"->tune("auction_listings", 5)

private void save() {
    store_sync("auction.listings", listings);
    store_sync("auction.proceeds", proceeds);
    store_sync("auction.returned", returned);
    store_sync("auction.meta", ([ "next": next_id ]));
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    listings = store_load("auction.listings");
    found += sizeof(listings);
    proceeds = store_load("auction.proceeds");
    found += sizeof(proceeds);
    returned = store_load("auction.returned");
    found += sizeof(returned);
    meta = store_load("auction.meta");
    found += sizeof(meta);
    next_id = meta["next"] || 1;
    if (found)
        return;
    old = load_data("auction");
    if (!mapp(old))
        return;
    listings = mapp(old["listings"]) ? old["listings"] : ([ ]);
    proceeds = mapp(old["proceeds"]) ? old["proceeds"] : ([ ]);
    returned = mapp(old["returned"]) ? old["returned"] : ([ ]);
    next_id = old["next"] || 1;
    save();
}

void create() {
    load_all();
    call_out("sweep", 300);
}

// for the administrator
string admin_list() {
    string out = "";
    if (!trusted())
        return 0;
    foreach (int id in sort_array(keys(listings), 1))
        out += line(id);
    return out == "" ? "/daemon/message_d"->text("auction_no_listings", ({ })) + "\n" : out;
}
string admin_cancel(int id) {
    string seller;
    if (!trusted() || !listings[id])
        return 0;
    seller = listings[id]["seller"];
    if (!returned[seller])
        returned[seller] = ({ });
    returned[seller] += ({ listings[id]["entry"] });
    map_delete(listings, id);
    save();
    "/daemon/system_d"->ask("mail_d", "post", ({ seller, "/daemon/message_d"->text("auction_the_market", ({ })), "/daemon/message_d"->text("auction_your_auction_listing_was", ({ id })) }));
    return "/daemon/message_d"->text("auction_listing_withdrawn_the_item_waits", ({ id, seller })) + "\n";
}
// the gold waiting in the auction house, and the listings
mapping totals() {
    int pay, count;
    if (!trusted())
        return ([ ]);
    foreach (string who in keys(proceeds))
        pay += proceeds[who];
    return ([ "proceeds": pay, "listings": sizeof(keys(listings)) ]);
}

int count_of(string who) {
    int n;
    foreach (int id in keys(listings))
        if (listings[id]["seller"] == who)
            n++;
    return n;
}

// what has stood its time goes back: every hour, and whenever someone looks
private void clear_old() {
    int any;
    foreach (int id in keys(listings))
        if (listings[id]["until"] <= time()) {
            string who = listings[id]["seller"];
            if (!returned[who])
                returned[who] = ({ });
            returned[who] += ({ listings[id]["entry"] });
            "/daemon/system_d"->ask("mail_d", "post", ({ who, "/daemon/message_d"->text("auction_auction_house", ({ })), "/daemon/message_d"->text("auction_your_did_not_sell", ({ capitalize(listings[id]["entry"]["name"]) })) }));
            map_delete(listings, id);
            any = 1;
        }
    if (any)
        save();
}

void sweep() {
    if (!trusted())
        return;
    call_out("sweep", 3600);
    clear_old();
}

private string line(int id) {
    mapping l = listings[id];
    return "/daemon/message_d"->text("auction_days_left", ({ id, l["entry"]["name"], "/daemon/money_d"->text(l["price"]), capitalize(l["seller"]), (l["until"] - time() + 86399) / 86400 })) + "\n";
}

string command(object who, string arg) {
    string name, verb, rest, out, word;
    string asked;
    string *words;
    int n, id, price, fee;
    object ob;
    mapping entry;
    mixed *back;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    if (!environment(who)->query_prop("auction"))
        return "/daemon/message_d"->text("auction_the_auction_house_is_the", ({  })) + "\n";
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    clear_old();
    switch (verb) {
    case "":
    case "list":
        out = "";
        foreach (int i in sort_array(keys(listings), 1))
            if (!rest || strsrch(lower_case(listings[i]["entry"]["name"]), lower_case(rest)) >= 0)
                out += line(i);
        return out == "" ? "/daemon/message_d"->text("auction_nothing_is_listed", ({ (rest ? "/daemon/message_d"->text("auction_for_that", ({ })) : "") })) + "\n" : "/daemon/message_d"->text("auction_id_item_price_seller", ({ out }));
    case "mine":
        out = "";
        foreach (int i in sort_array(keys(listings), 1))
            if (listings[i]["seller"] == name)
                out += line(i);
        return "/daemon/message_d"->text("auction_waiting_for_you_gold_returned", ({ (out == "" ? "/daemon/message_d"->text("auction_you_have_nothing_listed", ({ })) + "\n" : out), (proceeds[name] || 0), sizeof(returned[name] || ({ })) })) + "\n";
    case "sell":
        // "healing potion 10": the price is what is left when it reads as money
        words = rest ? explode(rest, " ") - ({ "" }) : ({ });
        for (int i = 1; i < sizeof(words) && price < 1; i += 1) {
            word = implode(words[0..i - 1], " ");
            asked = implode(words[i..], " ");
            // (the 2 of "dagger 2 10" says which dagger)
            if (i < sizeof(words) - 1 && sizeof(regexp(words[i..i + 1], "^[0-9]+$")) == 2)
                continue;
            price = asked[0] >= '0' && asked[0] <= '9' ? "/daemon/money_d"->parse(asked) : 0;
        }
        if (price < 1 || price > 1000000000)
            return "/daemon/message_d"->text("auction_usage_auction_sell_thing_price", ({  })) + "\n";
        if (count_of(name) >= MAX_LISTINGS)
            return "/daemon/message_d"->text("auction_you_may_have_listings_at", ({ MAX_LISTINGS })) + "\n";
        ob = who->find_item(word);
        if (!ob)
            return "/daemon/message_d"->text("auction_you_aren_t_carrying_that", ({  })) + "\n";
        // a listing is a name and a price: nobody would know of what is still in it
        if (sizeof(all_inventory(ob)))
            return "/daemon/message_d"->text("auction_empty_it_first", ({ capitalize(ob->short()) })) + "\n";
        fee = price * FEE_PERCENT / 100;
        if (fee < 1 && FEE_PERCENT > 0)
            fee = 1;
        if (who->query_gold() < fee)
            return "/daemon/message_d"->text("auction_the_listing_fee_is", ({ "/daemon/money_d"->text(fee), FEE_PERCENT })) + "\n";
        entry = who->pack_item(ob);
        if (!entry)
            return "/daemon/message_d"->text("auction_that_can_t_be_sold", ({  })) + "\n";
        who->pay(fee);
        id = next_id++;
        listings[id] = ([ "seller": name, "entry": entry, "price": price, "until": time() + DAYS * 86400 ]);
        save();
        return "/daemon/message_d"->text("auction_listed_for_gold_fee_it", ({ entry["name"], price, fee, DAYS })) + "\n";
    case "buy":
        if (!rest || sscanf(rest, "%d", id) != 1 || !listings[id])
            return "/daemon/message_d"->text("auction_buy_which_listing_give_its", ({  })) + "\n";
        if (listings[id]["seller"] == name)
            return "/daemon/message_d"->text("auction_that_is_your_own_listing", ({ id })) + "\n";
        if (who->free_places() < 1)
            return "/daemon/message_d"->text("auction_you_have_no_hand_or", ({  })) + "\n";
        price = listings[id]["price"];
        if (!who->pay(price))
            return "/daemon/message_d"->text("auction_it_costs_gold", ({ price })) + "\n";
        entry = listings[id]["entry"];
        if (!who->unpack_item(entry)) {
            if (!who->receive_gold(price))
                proceeds[name] += price;    // collected later with 'auction collect'
            return "/daemon/message_d"->text("auction_you_can_t_carry_that", ({  })) + "\n";
        }
        proceeds[listings[id]["seller"]] += price - price * CUT_PERCENT / 100;
        "/daemon/system_d"->ask("mail_d", "post", ({ listings[id]["seller"], "/daemon/message_d"->text("auction_auction_house", ({ })), "/daemon/message_d"->text("auction_sold_for_you_receive", ({ entry["name"], "/daemon/money_d"->text(price), (price - price * CUT_PERCENT / 100) })) }));
        "/daemon/system_d"->ask("achievement_d", "count", ({ who->query_name(), "trades", 1 }));
        "/daemon/system_d"->ask("achievement_d", "count", ({ listings[id]["seller"], "trades", 1 }));
        map_delete(listings, id);
        save();
        return "/daemon/message_d"->text("auction_you_buy_for_gold", ({ entry["name"], price })) + "\n";
    case "cancel":
        if (!rest || sscanf(rest, "%d", id) != 1 || !listings[id] || listings[id]["seller"] != name)
            return "/daemon/message_d"->text("auction_cancel_which_of_your_listings", ({  })) + "\n";
        if (!returned[name])
            returned[name] = ({ });
        returned[name] += ({ listings[id]["entry"] });
        map_delete(listings, id);
        save();
        return "/daemon/message_d"->text("auction_withdrawn_the_fee_is_not", ({  })) + "\n";
    case "collect":
        out = "";
        if (proceeds[name]) {
            if (who->receive_gold(proceeds[name])) {
                out += "/daemon/message_d"->text("auction_you_collect", ({ "/daemon/money_d"->text(proceeds[name]) })) + "\n";
                map_delete(proceeds, name);
            } else
                out += "/daemon/message_d"->text("auction_your_purse_can_t", ({ "/daemon/money_d"->text(proceeds[name]) })) + "\n";
        }
        back = returned[name] || ({ });
        returned[name] = ({ });
        foreach (mapping e in back) {
            if (who->unpack_item(e))
                out += "/daemon/message_d"->text("auction_you_take_back", ({ e["name"] })) + "\n";
            else
                returned[name] += ({ e });
        }
        save();
        return out == "" && !sizeof(returned[name]) ? "/daemon/message_d"->text("auction_nothing_is_waiting_for", ({ })) + "\n" : out + (sizeof(returned[name]) ? "/daemon/message_d"->text("auction_some_things_stay_until", ({ })) + "\n" : "");
    }
    return "/daemon/message_d"->text("auction_auction_list_word_sell", ({ FEE_PERCENT, CUT_PERCENT })) + "\n";
}

// for the administrator
string auctionadmin(object who, string arg) {
    string verb;
    int id;
    string out;
    if (!"/daemon/admin_d"->is_admin(who))
        return 0;
    if (!arg || arg == "list")
        return admin_list();
    if (sscanf(arg, "%s %d", verb, id) != 2 || verb != "cancel")
        return "/daemon/message_d"->text("admin_auctionadmin_list_cancel_id", ({ })) + "\n";
    out = admin_cancel(id);
    if (out)
        "/daemon/mod_d"->audit(who->query_name(), "auctionadmin cancel", "" + id);
    return out || "/daemon/message_d"->text("admin_no_such_listing", ({ })) + "\n";
}

string economy_lines() { return "/daemon/message_d"->text("admin_auction", ({ totals()["proceeds"], totals()["listings"] })) + "\n"; }

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    foreach (int id in keys(listings))
        if (listings[id]["seller"] == name)
            m_delete(listings, id);
    m_delete(proceeds, name);
    m_delete(returned, name);
    save();
}
