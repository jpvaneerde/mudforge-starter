// Houses, clan halls and pets. A home is a private room made for its owner: reached with 'home' from town,
// left by the south door. Rent is a gold sink: taken from the owner's gold when they log in (and at the
// hourly check while they are online), or from the clan treasury for a hall. Rent that stays unpaid for
// the grace period ends in eviction: the placed things wait in a claim box for a while.
//
//   house | house buy | house place <thing> | house unplace <thing> | house claim | house give up
//   home            go to your house          hall      go to your clan's hall
//   pet | pet buy <kind> <name> | pet call | pet dismiss

mapping homes = ([ ]);      // "p:name" or "c:clan" : ([ "kind", "owner", "due", "items", "since" ])
mapping claims = ([ ]);     // player : ([ "items": ({ paths }), "until": time ])
mapping notices = ([ ]);    // player : ({ text }) shown at the next login
mapping pet_of = ([ ]);     // player : ([ "kind", "name" ])
nosave mapping rooms = ([ ]);

int DAY = 86400;   // seconds in a day

private void save() {
    store_sync("housing.homes", homes);
    store_sync("housing.claims", claims);
    store_sync("housing.notices", notices);
    store_sync("housing.pets", pet_of);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    homes = store_load("housing.homes");
    found += sizeof(homes);
    claims = store_load("housing.claims");
    found += sizeof(claims);
    notices = store_load("housing.notices");
    found += sizeof(notices);
    pet_of = store_load("housing.pets");
    found += sizeof(pet_of);
    if (found)
        return;
    old = load_data("housing");
    if (!mapp(old))
        return;
    homes = mapp(old["homes"]) ? old["homes"] : ([ ]);
    claims = mapp(old["claims"]) ? old["claims"] : ([ ]);
    notices = mapp(old["notices"]) ? old["notices"] : ([ ]);
    pet_of = mapp(old["pets"]) ? old["pets"] : ([ ]);
    save();
}

void create() {
    load_all();
    call_out("hourly", 600);
}

// ---------- rooms ----------

object room_of(string key) {
    object room;
    if (!homes[key])
        return 0;
    if (objectp(rooms[key]))
        return rooms[key];
    room = clone_object("/systems/housing/house");
    room->setup(key, homes[key]["kind"], homes[key]["owner"]);
    rooms[key] = room;
    return room;
}

// ---------- guests ----------
// An invitation lasts two hours and is kept in memory only. A clan's members may always enter their hall.

nosave mapping invited = ([ ]);     // home key : ([ guest : expiry ])

private int may_enter(string key, string who) {
    if (!homes[key])
        return 0;
    if (homes[key]["kind"] == "house" && homes[key]["owner"] == who)
        return 1;
    if (homes[key]["kind"] == "hall" && "/daemon/system_d"->ask("clan_d", "clan_of", ({ who })) == homes[key]["owner"])
        return 1;
    return invited[key] && invited[key][who] > time();
}

// the home you stand in, if you may invite there: its owner, or any member of the clan for a hall
private string host_key(object who) {
    object room = environment(who);
    string key = room ? room->query_key() : 0;
    string name = who->query_name();
    if (!key || !homes[key])
        return 0;
    if (key == "p:" + name || (homes[key]["kind"] == "hall" && "/daemon/system_d"->ask("clan_d", "clan_of", ({ name })) == homes[key]["owner"]))
        return key;
    return 0;
}

string guest_command(object who, string verb, string arg) {
    string key, name, who_name;
    object guest, room;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    if (verb == "visit") {
        string target = arg ? lower_case(arg) : "";
        string home_key;
        if (target == "")
            return "/daemon/message_d"->text("housing_visit_whom_visit_player_for", ({  })) + "\n";
        home_key = homes["p:" + target] ? "p:" + target : homes["c:" + target] ? "c:" + target : 0;
        if (!home_key || !may_enter(home_key, name))
            return "/daemon/message_d"->text("housing_you_have_not_been_invited", ({  })) + "\n";
        if (!environment(who) || !environment(who)->query_prop("town"))
            return "/daemon/message_d"->text("housing_you_can_only_visit_from", ({  })) + "\n";
        if (who->query_attacker() || who->query_hp() <= 0)
            return "/daemon/message_d"->text("housing_not_now", ({ })) + "\n";
        room = room_of(home_key);
        if (!room)
            return "/daemon/message_d"->text("housing_you_have_not_been_invited", ({  })) + "\n";
        who->enter_home(room, homes[home_key]["kind"] == "hall" ? "/daemon/message_d"->text("housing_hall", ({ clans_name(homes[home_key]["owner"]) })) : "/daemon/message_d"->text("housing_s_house", ({ capitalize(homes[home_key]["owner"]) })));
        return 0;
    }
    key = host_key(who);
    if (!key)
        return "/daemon/message_d"->text("housing_do_that_standing_in_your", ({  })) + "\n";
    if (verb == "guests") {
        string out = "";
        if (invited[key])
            foreach (string g in keys(invited[key]))
                if (invited[key][g] > time())
                    out += "/daemon/message_d"->text("housing_min", ({ (out == "" ? "" : ", ") + capitalize(g), (invited[key][g] - time()) / 60 }));
        return out == "" ? "/daemon/message_d"->text("housing_no_invitations_are_open", ({ })) + "\n" : "/daemon/message_d"->text("housing_invited", ({ out })) + "\n";
    }
    who_name = arg ? lower_case(arg) : "";
    if (who_name == "" || who_name == name)
        return "/daemon/message_d"->text("housing_name_someone_else", ({  })) + "\n";
    if (verb == "allow") {
        if (!invited[key])
            invited[key] = ([ ]);
        if (sizeof(keys(invited[key])) >= 20)
            return "/daemon/message_d"->text("housing_that_is_enough_invitations_for", ({  })) + "\n";
        guest = find_player(who_name);
        if (!guest)
            return "/daemon/message_d"->text("housing_no_one_by_that_name", ({  })) + "\n";
        invited[key][who_name] = time() + 7200;
        tell_object(guest, "/daemon/message_d"->text("housing_invites_you_to_visit_from", ({ capitalize(name), (homes[key]["kind"] == "hall" ? "/daemon/message_d"->text("housing_their_clan_hall", ({ })) : "/daemon/message_d"->text("housing_their_house", ({ }))), (homes[key]["kind"] == "hall" ? homes[key]["owner"] : name) })) + "\n");
        return "/daemon/message_d"->text("housing_you_invite_for_two_hours", ({ capitalize(who_name) })) + "\n";
    }
    // disallow: and anyone not allowed who is inside goes out
    if (!invited[key] || !invited[key][who_name])
        return "/daemon/message_d"->text("housing_that_person_is_not_invited", ({  })) + "\n";
    map_delete(invited[key], who_name);
    guest = find_player(who_name);
    if (guest && environment(guest) == environment(who) && !may_enter(key, who_name)) {
        tell_object(guest, "/daemon/message_d"->text("housing_you_are_shown_out", ({  })) + "\n");
        guest->recall_to("/obj/rules"->query_race_start(guest->query_race()));
    }
    return "/daemon/message_d"->text("housing_invitation_withdrawn", ({  })) + "\n";
}

private string clans_name(string id) { return "/daemon/system_d"->ask("clan_d", "clan_title", ({ id })) || id; }

mixed *items_of(string key) { return homes[key] ? homes[key]["items"] + ({ }) : ({ }); }

private int slots(string key) {
    return homes[key]["kind"] == "hall" ? "/obj/rules"->query_hall_slots() : "/obj/rules"->query_house_slots();
}

// the key of the home the player may arrange things in: their house, or their clan's hall if they lead it
private string key_here(object who) {
    object room = environment(who);
    string key = room ? room->query_key() : 0;
    string name = who->query_name();
    if (!key || !homes[key])
        return 0;
    if (key == "p:" + name)
        return key;
    if (key == "c:" + "/daemon/system_d"->ask("clan_d", "clan_of", ({ name })) && "/daemon/system_d"->ask("clan_d", "leader_of", ({ "/daemon/system_d"->ask("clan_d", "clan_of", ({ name })) })) == name)
        return key;
    return 0;
}

private string blueprint(object ob) {
    string path = explode(file_name(ob), "#")[0];
    return strsrch(path, "/area/") == 0 ? path : 0;
}

private int due_text_days(string key) { return (homes[key]["due"] - time()) / DAY; }

// ---------- renting ----------

private int rent_for(string key) {
    return homes[key]["kind"] == "hall" ? "/obj/rules"->query_hall_rent() : "/obj/rules"->query_house_rent();
}

private int pay_rent(string key) {
    string owner = homes[key]["owner"];
    object who;
    if (homes[key]["kind"] == "hall")
        return "/daemon/system_d"->ask("clan_d", "charge", ({ owner, rent_for(key) }));
    who = find_player(owner);
    return who && who->pay(rent_for(key));
}

// takes what is due, and evicts when it has been unpaid too long
void process(string key) {
    int n;
    if (!trusted() || !homes[key])
        return;
    // an old debt ends the lease before anything is taken: nobody pays for a home already lost
    if (homes[key]["due"] <= time() && time() - homes[key]["due"] > "/obj/rules"->query_grace_days() * DAY) {
        evict(key, "/daemon/message_d"->text("housing_the_rent_was_not", ({ })));
        return;
    }
    while (homes[key]["due"] <= time() && n < 4) {
        if (!pay_rent(key))
            break;
        homes[key]["due"] += "/obj/rules"->query_rent_days() * DAY;
        n++;
    }
    if (n)
        save();
    if (homes[key]["due"] <= time() && time() - homes[key]["due"] > "/obj/rules"->query_grace_days() * DAY)
        evict(key, "/daemon/message_d"->text("housing_the_rent_was_not", ({ })));
}

void hourly() {
    if (!trusted())
        return;
    call_out("hourly", 3600);
    foreach (string key in keys(homes))
        process(key);
    foreach (string who in keys(claims))
        if (claims[who]["until"] < time())
            map_delete(claims, who);
    save();
}

private void notice(string who, string text) {
    if (find_player(who))
        tell_object(find_player(who), "/daemon/message_d"->tint(text, "reward") + "\n");
    else if (!"/daemon/system_d"->ask("mail_d", "post", ({ who, "/daemon/message_d"->text("housing_estate_office", ({ })), text }))) {
        if (!notices[who])
            notices[who] = ({ });
        notices[who] += ({ text });
    }
}

void evict(string key, string why) {
    object room = rooms[key];
    string owner, who;
    if (!trusted() || !homes[key])
        return;
    // a clan hall's things go to the leader's claim box
    owner = homes[key]["owner"];
    who = homes[key]["kind"] == "hall" ? "/daemon/system_d"->ask("clan_d", "leader_of", ({ owner })) : owner;
    if (!who)
        who = owner;
    if (sizeof(homes[key]["items"])) {
        if (!claims[who])
            claims[who] = ([ "items": ({ }), "until": 0 ]);
        claims[who]["items"] += homes[key]["items"];
        claims[who]["until"] = time() + "/obj/rules"->query_claim_days() * DAY;
    }
    if (objectp(room)) {
        foreach (object ob in all_inventory(room))
            if (ob->is_player()) {
                tell_object(ob, "/daemon/message_d"->text("housing_you_are_shown_out", ({  })) + "\n");
                move_object(ob, "/obj/rules"->query_race_start(ob->query_race()));
            }
        destruct(room);
    }
    map_delete(rooms, key);
    map_delete(homes, key);
    save();
    notice(who, "/daemon/message_d"->text("housing_evicted_your_placed_things", ({ why, "/obj/rules"->query_claim_days() })));
    if (strsrch(key, "c:") == 0)
        "/daemon/system_d"->ask("clan_d", "notify", ({ owner, "/daemon/message_d"->text("housing_the_clan_hall_is", ({ why })) }));
}

// for the administrator
string overview() {
    string out = "";
    if (!trusted())
        return 0;
    foreach (string key in sort_array(keys(homes), 1))
        out += "/daemon/message_d"->text("housing_owner_rent_due_in", ({ key, homes[key]["kind"], homes[key]["owner"], due_text_days(key), sizeof(homes[key]["items"]) })) + "\n";
    return out == "" ? "/daemon/message_d"->text("housing_no_houses_or_halls", ({ })) + "\n" : out;
}
int has_key(string key) { return trusted() && homes[key] ? 1 : 0; }
int home_count() { return sizeof(keys(homes)); }
string home_summary(string who) {
    string key = "p:" + who;
    if (!trusted() || !homes[key])
        return 0;
    return "/daemon/message_d"->text("housing_house_rent_due_in", ({ due_text_days(key), sizeof(homes[key]["items"]) }));
}

void close_hall(string clan, string why) { if (trusted() && homes["c:" + clan]) evict("c:" + clan, why); }

// at login: rent, news, and the pet
void on_login(object who) {
    string name;
    if (!trusted() || !objectp(who))
        return;
    name = who->query_name();
    if (homes["p:" + name])
        process("p:" + name);
    foreach (string text in notices[name] || ({ }))
        tell_object(who, "/daemon/message_d"->tint(text, "reward") + "\n");
    if (notices[name]) {
        map_delete(notices, name);
        save();
    }
    if (homes["p:" + name] && homes["p:" + name]["due"] <= time())
        "/daemon/message_d"->send(who, "housing_overdue", ({ (("/obj/rules"->query_grace_days() * DAY - (time() - homes["p:" + name]["due"])) / DAY + 1) }));
    if (pet_of[name])
        call_pet(who);
}

// ---------- buying ----------

string buy_house(object who) {
    string key = "p:" + who->query_name();
    if (!trusted())
        return 0;
    if (homes[key])
        return "/daemon/message_d"->text("housing_you_already_have_a_house", ({  })) + "\n";
    if (!who->pay("/obj/rules"->query_house_price()))
        return "/daemon/message_d"->text("housing_a_house_costs", ({ "/daemon/money_d"->text("/obj/rules"->query_house_price()) })) + "\n";
    "/daemon/system_d"->ask("achievement_d", "mark", ({ who->query_name(), "house" }));
    homes[key] = ([ "kind": "house", "owner": who->query_name(), "due": time() + "/obj/rules"->query_rent_days() * DAY, "items": ({ }), "since": time() ]);
    save();
    return "/daemon/message_d"->text("housing_the_agent_hands_you", ({ "/daemon/money_d"->text("/obj/rules"->query_house_rent()), "/obj/rules"->query_rent_days() })) + "\n";
}

string buy_hall(object who, string clan) {
    string key = "c:" + clan;
    if (!trusted())
        return 0;
    if (homes[key])
        return "/daemon/message_d"->text("housing_the_clan_already_has_a", ({  })) + "\n";
    if (!"/daemon/system_d"->ask("clan_d", "charge", ({ clan, "/obj/rules"->query_hall_price() })))
        return "/daemon/message_d"->text("housing_a_clan_hall_costs", ({ "/daemon/money_d"->text("/obj/rules"->query_hall_price()), "/daemon/money_d"->text("/daemon/system_d"->ask("clan_d", "treasury_of", ({ clan }))) })) + "\n";
    homes[key] = ([ "kind": "hall", "owner": clan, "due": time() + "/obj/rules"->query_rent_days() * DAY, "items": ({ }), "since": time() ]);
    save();
    "/daemon/system_d"->ask("clan_d", "notify", ({ clan, "/daemon/message_d"->text("housing_the_clan_rents_a", ({ "/daemon/money_d"->text("/obj/rules"->query_hall_rent()), "/obj/rules"->query_rent_days() })) }));
    return 0;
}

string hall_info(string clan) {
    string key = "c:" + clan;
    if (!homes[key])
        return "/daemon/message_d"->text("housing_the_clan_has_no", ({ "/daemon/money_d"->text("/obj/rules"->query_hall_price()) })) + "\n";
    return "/daemon/message_d"->text("housing_the_clan_hall_holds", ({ sizeof(homes[key]["items"]), slots(key), "/daemon/money_d"->text(rent_for(key)), due_text_days(key), "/daemon/money_d"->text("/daemon/system_d"->ask("clan_d", "treasury_of", ({ clan }))) })) + "\n";
}

// ---------- commands ----------

private string go_home(object who, string key) {
    object room = room_of(key);
    if (!room)
        return "/daemon/message_d"->text("housing_you_have_no_such_home", ({  })) + "\n";
    if (!environment(who) || !environment(who)->query_prop("town"))
        return "/daemon/message_d"->text("housing_you_can_only_go_home", ({  })) + "\n";
    if (who->query_attacker() || who->query_hp() <= 0)
        return "/daemon/message_d"->text("housing_not_now", ({ })) + "\n";
    who->enter_home(room);
    return 0;
}

private object find_thing(object who, string arg) {
    return arg ? who->find_item(arg) : 0;
}

string command(object who, string arg) {
    string name, verb, rest, key, path;
    object ob, room;
    mixed *left;
    int fee, got, at;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    key = "p:" + name;
    switch (verb) {
    case "":
        if (!homes[key])
            return "/daemon/message_d"->text("housing_you_have_no_house", ({ "/daemon/money_d"->text("/obj/rules"->query_house_price()), "/daemon/money_d"->text("/obj/rules"->query_house_rent()), "/obj/rules"->query_rent_days(), (claims[name] ? "/daemon/message_d"->text("housing_things_of_yours_wait", ({ })) + "\n" : "") }));
        return "/daemon/message_d"->text("housing_your_house_holds_of", ({ sizeof(homes[key]["items"]), slots(key), "/daemon/money_d"->text(rent_for(key)), "/obj/rules"->query_rent_days(), due_text_days(key), (claims[name] ? "/daemon/message_d"->text("housing_things_of_yours_wait", ({ })) + "\n" : "") }));
    case "buy":
        if (!environment(who)->query_prop("estate"))
            return "/daemon/message_d"->text("housing_houses_are_sold_at_the", ({  })) + "\n";
        return buy_house(who);
    case "claim":
        if (!environment(who)->query_prop("estate"))
            return "/daemon/message_d"->text("housing_claim_your_things_at_the", ({  })) + "\n";
        if (!claims[name] || !sizeof(claims[name]["items"]))
            return "/daemon/message_d"->text("housing_nothing_of_yours_is_waiting", ({  })) + "\n";
        fee = "/obj/rules"->query_claim_fee();
        got = 0;
        left = ({ });
        foreach (string p in claims[name]["items"]) {
            if (got < who->free_places() && who->pay(fee)) {
                ob = clone_object(p);
                who->receive(ob);
                got++;
            } else
                left += ({ p });
        }
        claims[name]["items"] = left;
        if (!sizeof(left))
            map_delete(claims, name);
        save();
        return "/daemon/message_d"->text(sizeof(left) ? "housing_claimed_more" : "housing_claimed", ({ got, fee, sizeof(left) })) + "\n";
    case "give":
        if (rest != "up" || !homes[key])
            return "/daemon/message_d"->text("housing_to_end_your_lease_house", ({  })) + "\n";
        evict(key, "/daemon/message_d"->text("housing_you_gave_the_house", ({ })));
        return 0;
    case "place":
        key = key_here(who);
        if (!key)
            return "/daemon/message_d"->text("housing_you_can_only_decorate_your", ({  })) + "\n";
        ob = find_thing(who, rest);
        if (!ob || !(ob->is_furniture() || ob->query_trophy()))
            return "/daemon/message_d"->text("housing_place_what_furniture_and_trophies", ({  })) + "\n";
        path = blueprint(ob);
        if (!path)
            return "/daemon/message_d"->text("housing_that_can_t_be_placed", ({  })) + "\n";
        if (sizeof(homes[key]["items"]) >= slots(key))
            return "/daemon/message_d"->text("housing_there_is_no_room_for", ({ slots(key) })) + "\n";
        homes[key]["items"] += ({ path });
        destruct(ob);
        save();
        environment(who)->refresh();
        return "/daemon/message_d"->text("housing_you_place_it", ({  })) + "\n";
    case "unplace":
        key = key_here(who);
        if (!key)
            return "/daemon/message_d"->text("housing_you_can_only_do_that", ({  })) + "\n";
        room = environment(who);
        ob = rest ? present(rest, room) : 0;
        if (!ob || !ob->is_fixed() || !ob->query_placed_path())
            return "/daemon/message_d"->text("housing_there_is_no_such_placed", ({  })) + "\n";
        if (who->free_places() < 1)
            return "/daemon/message_d"->text("housing_you_have_no_hand_or", ({  })) + "\n";
        path = ob->query_placed_path();
        left = ({ });
        at = 0;
        foreach (string held in homes[key]["items"]) {
            if (!at && held == path) {
                at = 1;
                continue;
            }
            left += ({ held });
        }
        homes[key]["items"] = left;
        destruct(ob);
        save();
        ob = clone_object(path);
        who->receive(ob);
        return "/daemon/message_d"->text("housing_you_take_down", ({ ob->short() })) + "\n";
    }
    return "/daemon/message_d"->text("housing_house_commands_house_house_buy", ({  })) + "\n";
}

string home_command(object who, string kind) {
    string key;
    if (!trusted() || !objectp(who))
        return 0;
    if (kind == "hall") {
        string clan = "/daemon/system_d"->ask("clan_d", "clan_of", ({ who->query_name() }));
        if (!clan || !homes["c:" + clan])
            return "/daemon/message_d"->text("housing_your_clan_has_no_hall", ({  })) + "\n";
        key = "c:" + clan;
    } else {
        key = "p:" + who->query_name();
        if (!homes[key])
            return "/daemon/message_d"->text("housing_you_have_no_house_buy", ({  })) + "\n";
    }
    return go_home(who, key);
}

// ---------- pets ----------

nosave mapping kinds = ([ ]);    // the pets on sale, from pet_kinds in /etc/game.txt

private string pet_list() {
    if (!sizeof(kinds))
        foreach (string k in "/daemon/config_d"->get_list("pet_kinds"))
            kinds[k] = 1;
    return implode(sort_array(keys(kinds), 1), "|");
}

void call_pet(object who) {
    object pet;
    mapping rec = pet_of[who->query_name()];
    if (!trusted() || !rec || !environment(who))
        return;
    foreach (object ob in all_inventory(environment(who)))
        if (ob->is_pet() && ob->query_owner() == who->query_name())
            return;
    pet = clone_object("/std/pet");
    pet->setup(who->query_name(), rec["kind"], rec["name"]);
    move_object(pet, environment(who));
}

private void dismiss(object who) {
    foreach (object ob in all_inventory(environment(who)))
        if (ob->is_pet() && ob->query_owner() == who->query_name())
            destruct(ob);
}

string pet_command(object who, string arg) {
    string name, verb, rest, kind, called;
    if (!trusted() || !objectp(who))
        return 0;
    name = who->query_name();
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    switch (verb) {
    case "":
        return pet_of[name] ? "/daemon/message_d"->text("housing_your_pet_is_the", ({ pet_of[name]["name"], pet_of[name]["kind"] })) + "\n"
            : "/daemon/message_d"->text("housing_you_have_no_pet2", ({ pet_list(), "/daemon/money_d"->text("/obj/rules"->query_pet_price()) })) + "\n";
    case "buy":
        if (!environment(who)->query_prop("boutique"))
            return "/daemon/message_d"->text("housing_pets_are_sold_at_the", ({  })) + "\n";
        if (pet_of[name])
            return "/daemon/message_d"->text("housing_you_already_have_a_pet", ({  })) + "\n";
        if (!rest || sscanf(rest, "%s %s", kind, called) != 2 || !pet_list() || !kinds[kind] || !sizeof(regexp(({ called }), "^[A-Za-z]{2,12}$")))
            return "/daemon/message_d"->text("housing_usage_pet_buy_name_of", ({ pet_list() })) + "\n";
        if (!who->pay("/obj/rules"->query_pet_price()))
            return "/daemon/message_d"->text("housing_a_pet_costs", ({ "/daemon/money_d"->text("/obj/rules"->query_pet_price()) })) + "\n";
        pet_of[name] = ([ "kind": kind, "name": capitalize(called) ]);
        save();
        call_pet(who);
        return "/daemon/message_d"->text("housing_you_take_home_the", ({ capitalize(called), kind })) + "\n";
    case "call":
        if (!pet_of[name])
            return "/daemon/message_d"->text("housing_you_have_no_pet", ({  })) + "\n";
        call_pet(who);
        return "/daemon/message_d"->text("housing_you_whistle", ({  })) + "\n";
    case "dismiss":
        dismiss(who);
        return "/daemon/message_d"->text("housing_your_pet_wanders_off_for", ({  })) + "\n";
    case "release":
        if (!pet_of[name])
            return "/daemon/message_d"->text("housing_you_have_no_pet", ({  })) + "\n";
        dismiss(who);
        map_delete(pet_of, name);
        save();
        return "/daemon/message_d"->text("housing_you_let_your_pet_go", ({  })) + "\n";
    }
    return "/daemon/message_d"->text("housing_pet_commands_pet_pet_buy", ({  })) + "\n";
}

// for the administrator
string evicthouse(object who, string arg) {
    string t = "/daemon/admin_d"->a_name(arg);
    string key;
    if (!"/daemon/admin_d"->is_admin(who))
        return 0;
    if (!t)
        return "/daemon/message_d"->text("admin_evicthouse_player_clan_name", ({ })) + "\n";
    key = has_key("p:" + t) ? "p:" + t : has_key("c:" + t) ? "c:" + t : 0;
    if (!key)
        return "/daemon/message_d"->text("admin_no_such_house_or_hall", ({  })) + "\n";
    "/daemon/mod_d"->audit(who->query_name(), "evicthouse", key);
    evict(key, "/daemon/message_d"->text("admin_an_administrator_closed_it", ({ })));
    return "/daemon/message_d"->text("admin_evicted_the_placed_things_wait", ({ key })) + "\n";
}

string houses(object who) { return "/daemon/admin_d"->is_admin(who) ? overview() : 0; }
string stat_lines(string name) {
    string home = home_summary(name);
    return home ? "/daemon/message_d"->text("admin_home", ({ home })) + "\n" : 0;
}
string economy_lines() { return "/daemon/message_d"->text("admin_homes", ({ home_count() })) + "\n"; }
