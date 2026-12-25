// Pets: a companion that follows its owner and does small things. Which there are, and what they do: kinds.txt.
//   pet | pet buy <kind> <name> | pet call | pet dismiss | pet release      (bought in a room with set_prop("pets", 1) or "boutique")

mapping pet_of = ([ ]);         // player : ([ "kind", "name" ])
mapping kinds = ([ ]);          // kind : ({ what it does now and then, its price in play days or 0 }), from kinds.txt
string *order = ({ });

private void save() { store_sync("pets.pets", pet_of); }

// Pets were part of housing once: the first start takes over what that kept.
private void load_all() {
    mapping old;
    pet_of = store_load("pets.pets");
    if (sizeof(store_load("pets.moved")))
        return;
    if (!sizeof(pet_of))
        pet_of = store_load("housing.pets");
    if (!sizeof(pet_of) && mapp(old = load_data("housing")) && mapp(old["pets"]))
        pet_of = old["pets"];
    save();
    store_sync("pets.moved", ([ "housing": 1 ]));
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/systems/pets/kinds.txt")) {
        kinds[f[0]] = ({ explode(sizeof(f) > 1 ? f[1] : "", ",") - ({ "" }), sizeof(f) > 2 ? to_int(f[2]) : 0 });
        order += ({ f[0] });
    }
    load_all();
    foreach (string who in keys(pet_of))
        pet_of[who]["kind"] = "/daemon/renamed_d"->now("pet", pet_of[who]["kind"]);
}
void sync() { if (trusted()) save(); }

private string pet_list() { return implode(order, "|"); }
private int price(string kind) { return kinds[kind] && kinds[kind][1] ? "/obj/rules"->days(kinds[kind][1]) : "/obj/rules"->price("pet_days", 30); }
// what a pet of this kind does now and then: message keys, or the words themselves
string *query_acts(string kind) { return kinds[kind] && sizeof(kinds[kind][0]) ? kinds[kind][0] : ({ "pet_looks_around" }); }

void call_pet(object who) {
    object pet;
    mapping rec = pet_of[who->query_name()];
    if (!trusted() || !rec || !environment(who))
        return;
    foreach (object ob in all_inventory(environment(who)))
        if (ob->is_pet() && ob->query_owner() == who->query_name())
            return;
    pet = clone_object("/systems/pets/pet");
    pet->setup(who->query_name(), rec["kind"], rec["name"]);
    move_object(pet, environment(who));
}

private void dismiss(object who) {
    foreach (object ob in all_inventory(environment(who)))
        if (ob->is_pet() && ob->query_owner() == who->query_name())
            destruct(ob);
}

string command(object who, string arg) {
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
        return pet_of[name] ? "/daemon/message_d"->text("pet_yours", ({ pet_of[name]["name"], pet_of[name]["kind"] })) + "\n"
            : "/daemon/message_d"->text("pet_none_yet", ({ pet_list(), "/daemon/money_d"->text(price(0)) })) + "\n";
    case "buy":
        if (!environment(who)->query_prop("pets") && !environment(who)->query_prop("boutique"))
            return "/daemon/message_d"->text("pet_sold_at", ({  })) + "\n";
        if (pet_of[name])
            return "/daemon/message_d"->text("pet_already", ({  })) + "\n";
        if (!rest || sscanf(rest, "%s %s", kind, called) != 2 || !kinds[kind = lower_case(kind)] || strsrch(called, " ") >= 0 || !"/daemon/text_d"->is_name(called, 2, 12))
            return "/daemon/message_d"->text("pet_usage_buy", ({ pet_list() })) + "\n";
        if (!who->pay(price(kind)))
            return "/daemon/message_d"->text("pet_costs", ({ "/daemon/money_d"->text(price(kind)) })) + "\n";
        pet_of[name] = ([ "kind": kind, "name": capitalize(called) ]);
        save();
        call_pet(who);
        return "/daemon/message_d"->text("pet_taken_home", ({ capitalize(called), kind })) + "\n";
    case "call":
        if (!pet_of[name])
            return "/daemon/message_d"->text("pet_none", ({  })) + "\n";
        call_pet(who);
        return "/daemon/message_d"->text("pet_whistle", ({  })) + "\n";
    case "dismiss":
        dismiss(who);
        return "/daemon/message_d"->text("pet_wanders_off", ({  })) + "\n";
    case "release":
        if (!pet_of[name])
            return "/daemon/message_d"->text("pet_none", ({  })) + "\n";
        dismiss(who);
        map_delete(pet_of, name);
        save();
        return "/daemon/message_d"->text("pet_let_go", ({  })) + "\n";
    }
    return "/daemon/message_d"->text("pet_usage", ({  })) + "\n";
}

void on_login(object who) {
    if (trusted() && objectp(who) && pet_of[who->query_name()])
        call_pet(who);
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(pet_of, name);
    save();
}
