// Making things from gathered materials. A recipe needs materials, a little gold for the
// workshop's fee, and a room with the right station (a room prop "crafting" holding station names).
// The fee is a gold sink: nothing here makes gold, and a potion costs more to make than the
// herbs are worth.

// fees are thousandths of a play day, so they follow the economy
int fee_of(mapping r) { return "/obj/rules"->days_pm(r["fee"]); }

mapping recipes = ([ ]);    // name : ([ "lvl", "needs", "fee", "at", "makes" ]), from /systems/crafting/recipes.txt

void create() {
    foreach (string *f in "/daemon/data_d"->table("/systems/crafting/recipes.txt")) {
        mapping needs = ([ ]);
        foreach (string part in explode(f[2], ",")) {
            string *kv = explode(part, "=");
            if (sizeof(kv) == 2)
                needs[kv[0]] = to_int(kv[1]);
        }
        if (sizeof(f) > 6 && f[6] != "" && member("/systems/crafting/profession_d"->query_kinds(), f[6]) < 0)
            "/daemon/data_d"->wrong("/systems/crafting/recipes.txt", f[0], f[0] + ": '" + f[6] + "' is not a profession of professions.txt");
        recipes[f[0]] = ([ "lvl": to_int(f[1]), "needs": needs, "fee": to_int(f[3]), "at": f[4], "makes": f[5],
            "profession": sizeof(f) > 6 && f[6] != "" ? f[6] : "/systems/crafting/profession_d"->practised_by("craft") ]);
    }
}

mapping query_recipes() { return recipes; }

// everything the player carries, loose or in a bag
private object *everything(object who) {
    object *all = ({ });
    foreach (object ob in all_inventory(who)) {
        all += ({ ob });
        if (ob->query_capacity() > 0)
            all += all_inventory(ob);
    }
    return all;
}

private object *with_id(object who, string id, int n) {
    object *found = ({ });
    foreach (object ob in everything(who))
        if (sizeof(found) < n && ob->id(id) && !sizeof(all_inventory(ob)))
            found += ({ ob });
    return found;
}

private string needs_text(mapping needs) {
    string *parts = ({ });
    foreach (string id in sort_array(keys(needs), 1))
        parts += ({ needs[id] + " " + id });
    return implode(parts, ", ");
}

string list_for(object who) {
    string out = "/daemon/message_d"->text("craft_recipes_a_room_with", ({ })) + "\n";
    object room = environment(who);
    foreach (string name in sort_array(keys(recipes), 1)) {
        mapping r = recipes[name];
        out += "/daemon/message_d"->text("craft_level", ({ name, needs_text(r["needs"]), "/daemon/money_d"->text(fee_of(r)), r["at"], r["lvl"], room && member_array(r["at"], room->query_prop("crafting") || ({ })) >= 0 ? "/daemon/message_d"->text("craft_here", ({ })) : "" })) + "\n";
    }
    return "/daemon/message_d"->text("craft_gather_herbs_in_the_meadow", ({ out })) + "\n";
}

// returns what to tell the player
string craft(object who, string name) {
    mapping r;
    object *used = ({ });
    object item;
    string maker;
    object room = environment(who);
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    if (!name)
        return "/daemon/message_d"->text("craft_usage", ({ })) + "\n";
    name = lower_case(name);
    if (!recipes[name]) {
        // a prefix is good enough: "craft mana"
        foreach (string known in keys(recipes))
            if (!r && strlen(name) >= 3 && strsrch(known, name) == 0) {
                r = recipes[known];
                name = known;
            }
        if (!r)
            return "/daemon/message_d"->text("craft_you_don_t_know_that", ({  })) + "\n";
    } else
        r = recipes[name];
    if (r["profession"] && "/systems/crafting/profession_d"->level_of(who->query_name(), r["profession"]) < r["lvl"])
        return "/daemon/message_d"->text("craft_that_needs_crafting_level", ({ r["lvl"], "/systems/crafting/profession_d"->level_of(who->query_name(), r["profession"]),
            "/systems/crafting/profession_d"->query_name(r["profession"]) })) + "\n";
    if (!room || member_array(r["at"], room->query_prop("crafting") || ({ })) < 0)
        return "/daemon/message_d"->text("craft_you_need_a_station_for", ({ r["at"] })) + "\n";
    if (who->query_gold() < fee_of(r))
        return "/daemon/message_d"->text("craft_the_workshop_wants_gold", ({ fee_of(r) })) + "\n";
    foreach (string id in keys(r["needs"])) {
        object *got = with_id(who, id, r["needs"][id]);
        if (sizeof(got) < r["needs"][id])
            return "/daemon/message_d"->text("craft_you_need", ({ needs_text(r["needs"]) })) + "\n";
        used += got;
    }
    string no = "/daemon/event_d"->may("craft", who, name, r["makes"]);
    if (no)
        return no;
    load_object(r["makes"]);        // one that does not load says so here, before anything is used up
    who->pay(fee_of(r));
    foreach (object ob in used) {
        maker = maker || "/daemon/event_d"->maker_of(ob);
        destruct(ob);
    }
    item = clone_object(r["makes"]);
    // from what a wizard made comes something of that wizard's, and nobody learns from it
    if (maker) {
        set_maker(item, maker);
        who->receive(item);
        return "/daemon/message_d"->text("craft_you_make", ({ item->short() })) + "\n" + "/daemon/message_d"->text("toy_only", ({ })) + "\n";
    }
    who->receive(item);
    "/daemon/system_d"->ask("achievement_d", "count", ({ who->query_name(), "crafted", 1 }));
    if (r["profession"])
        "/systems/crafting/profession_d"->add(who->query_name(), r["profession"], r["lvl"]);
    "/daemon/event_d"->emit("craft", environment(who), who, item);
    return "/daemon/message_d"->text("craft_you_make", ({ item->short() })) + "\n";
}
