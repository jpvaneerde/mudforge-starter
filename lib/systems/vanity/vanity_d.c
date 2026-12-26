// Titles and name colours, bought once and kept. Ownership is kept here, not in player properties.
//
//   vanity               what you own and wear
//   vanity list          what the boutique sells
//   vanity buy <thing>   (at the boutique)
//   vanity set <thing>   wear a title or colour you own      vanity off   wear nothing

mapping owned = ([ ]);      // player : ([ "titles": ({ }), "colours": ({ }), "title": "", "colour": "" ])

// title : price in play days (see /obj/rules): from a week of play to years of saving
mapping titles = ([ ]);     // title : price in play days, from /systems/vanity/vanity.txt
mapping colours = ([ ]);    // colour name : style, from /systems/vanity/vanity.txt
// colours: plain ones cost the base price, gold costs ten times as much
mapping colour_days = ([ ]);   // colour name : price in play days (the others cost the base price)

private void save() {
    store_sync("vanity.owned", owned);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    owned = store_load("vanity.owned");
    found += sizeof(owned);
    if (found)
        return;
    old = load_data("vanity");
    if (!mapp(old))
        return;
    owned = mapp(old["owned"]) ? old["owned"] : ([ ]);
    save();
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/systems/vanity/vanity.txt")) {
        string price = f[0] == "title" ? f[2] : "";
        // a price that is no number would come to nearly nothing
        if (f[0] == "title" && (price != "" + to_int(price) || to_int(price) < 0))
            "/daemon/data_d"->wrong("/systems/vanity/vanity.txt", "title|" + f[1], f[1] + ": the price '" + price + "' is not a whole number; it is not for sale");
        else if (f[0] == "title")
            titles[f[1]] = to_int(price);
        else if (f[0] == "colour") {
            colours[f[1]] = f[2];
            if (sizeof(f) > 3 && f[3] != "")
                colour_days[f[1]] = to_int(f[3]);
        }
    }
    load_all();
    foreach (string who in keys(owned)) {
        object by = load_object("/daemon/renamed_d");
        owned[who]["titles"] = by->listed("title", owned[who]["titles"]);
        owned[who]["title"] = by->now("title", owned[who]["title"]);
        owned[who]["colours"] = by->listed("colour", owned[who]["colours"]);
        owned[who]["colour"] = by->now("colour", owned[who]["colour"]);
    }
}

private mapping mine(string who) {
    if (!owned[who])
        owned[who] = ([ "titles": ({ }), "colours": ({ }), "title": "", "colour": "" ]);
    return owned[who];
}

// how a player is shown in the who list
string display(object who) {
    string name = who->query_name();
    mapping v = owned[name];
    string out = capitalize(who->short());
    string clan = "/daemon/system_d"->ask("clan_d", "clan_of", ({ name }));
    if (v && v["colour"] != "" && colours[v["colour"]])
        out = style(out, colours[v["colour"]]);
    if (v && v["title"] != "")
        out += ", " + v["title"];
    if (clan)
        out += " [" + "/daemon/system_d"->ask("clan_d", "clan_title", ({ clan })) + "]";
    return out;
}

private int price(string kind, string what) {
    if (kind == "title")
        return "/obj/rules"->days(titles[what]);
    return colour_days[what] ? "/obj/rules"->days(colour_days[what]) : "/obj/rules"->price("colour_days", 4);
}

// a title earned by an achievement: free, and kept with the others
void grant(string who, string title) {
    mapping v;
    if (!trusted() || !stringp(who) || !stringp(title))
        return;
    v = mine(who);
    if (member_array(title, v["titles"]) < 0) {
        v["titles"] += ({ title });
        save();
    }
}

string command(object who, string arg) {
    string name, verb, rest, out, *list;
    mapping v;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    v = mine(name);
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    switch (verb) {
    case "":
        return "/daemon/message_d"->text("vanity_you_wear_the_title", ({ v["title"] == "" ? "none" : v["title"], v["colour"] == "" ? "none" : v["colour"], sizeof(v["titles"]) ? implode(v["titles"], ", ") : "none", sizeof(v["colours"]) ? implode(v["colours"], ", ") : "none" })) + "\n";
    case "list":
        out = "/daemon/message_d"->text("vanity_titles", ({ })) + "\n";
        foreach (string t in sort_array(keys(titles), 1))
            out += sprintf("  %-14s %10s\n", t, "/daemon/money_d"->text(price("title", t)));
        out += "/daemon/message_d"->text("vanity_name_colours", ({ })) + "\n";
        foreach (string c in sort_array(keys(colours), 1))
            out += sprintf("  %-14s %10s\n", c, "/daemon/money_d"->text(price("colour", c)));
        return "/daemon/message_d"->text("vanity_buy_at_the_boutique_vanity", ({ out })) + "\n";
    case "buy":
        if (!environment(who)->query_prop("boutique"))
            return "/daemon/message_d"->text("vanity_vanity_is_sold_at_the", ({  })) + "\n";
        if (!rest)
            return "/daemon/message_d"->text("vanity_buy_which_type_vanity_list", ({  })) + "\n";
        foreach (string t in keys(titles))
            if (lower_case(t) == lower_case(rest)) {
                if (member_array(t, v["titles"]) >= 0)
                    return "/daemon/message_d"->text("vanity_you_own_that_already", ({  })) + "\n";
                if (!who->pay(price("title", t)))
                    return "/daemon/message_d"->text("vanity_that_costs_gold", ({ price("title", t) })) + "\n";
                v["titles"] += ({ t });
                save();
                return "/daemon/message_d"->text("vanity_you_earn_the_right_to", ({ t, t })) + "\n";
            }
        if (colours[lower_case(rest)]) {
            rest = lower_case(rest);
            if (member_array(rest, v["colours"]) >= 0)
                return "/daemon/message_d"->text("vanity_you_own_that_already", ({  })) + "\n";
            if (!who->pay(price("colour", rest)))
                return "/daemon/message_d"->text("vanity_that_costs_gold2", ({ price("colour", rest) })) + "\n";
            v["colours"] += ({ rest });
            save();
            return "/daemon/message_d"->text("vanity_you_may_now_wear_vanity", ({ rest, rest })) + "\n";
        }
        return "/daemon/message_d"->text("vanity_the_boutique_has_no_such", ({  })) + "\n";
    case "set":
        if (!rest)
            return "/daemon/message_d"->text("vanity_wear_which", ({  })) + "\n";
        foreach (string t in v["titles"])
            if (lower_case(t) == lower_case(rest)) {
                v["title"] = t;
                save();
                return "/daemon/message_d"->text("vanity_you_are_now_known_as", ({ capitalize(name), t })) + "\n";
            }
        if (member_array(lower_case(rest), v["colours"]) >= 0) {
            v["colour"] = lower_case(rest);
            save();
            return "/daemon/message_d"->text("vanity_your_name_shows", ({ lower_case(rest) })) + "\n";
        }
        return "/daemon/message_d"->text("vanity_you_don_t_own_that", ({  })) + "\n";
    case "off":
        v["title"] = "";
        v["colour"] = "";
        save();
        return "/daemon/message_d"->text("vanity_you_go_plain", ({  })) + "\n";
    }
    return "/daemon/message_d"->text("vanity_vanity_list_buy_thing_set", ({  })) + "\n";
}

string name_shown(object who) { return display(who); }

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(owned, name);
    save();
}
