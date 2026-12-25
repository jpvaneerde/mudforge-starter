inherit "std/object";

int damage = 4;
int hands = 1;              // 2 for a weapon that needs both hands
int durability = 100;       // wears down in use; at 0 it is broken until repaired at a smithy
int plus;                   // enchantment, added at a smithy
string damage_type;         // what its blows do (see /etc/damage_types.txt); empty: normal_damage in rules.txt

void set_damage(int n) { damage = n; }
// written for the standard 25 levels; scales with the game's top level (see /obj/rules)
int query_damage() { return durability <= 0 ? 1 : scaled(damage) + plus; }
void set_damage_type(string type) { damage_type = type; }
string query_damage_type() { return damage_type; }
void set_hands(int n) { hands = n; }
int query_hands() { return hands; }
int query_plus() { return plus; }
int query_durability() { return durability; }

string short() {
    return short_desc + (plus ? " +" + plus : "") + (durability <= 0 ? "/daemon/message_d"->text("weapon_broken", ({ })) : durability < 25 ? "/daemon/message_d"->text("weapon_worn", ({ })) : "");
}
int query_value() { return value * durability / 100 * query_left() / 100; }

// the owner swung: now and then it wears
void wear_out() {
    if (durability > 0 && "/obj/rules"->one_in("weapon_wear_one_in", 4)) {
        durability--;
        if (durability == 0 && environment())
            "/daemon/message_d"->send(environment(), "weapon_breaks", ({ capitalize(short_desc) }));
    }
}
// the game's smithy only
void mend() { if (trusted()) durability = 100; }
void enchant() { if (trusted() && plus < "/obj/rules"->tune("enchant_most", 5)) plus++; }

void init() {
    add_action("wield", "wield");
}

int wield(string arg) {
    if (!arg || !is_meant(arg))
        return notify_fail_mild("/daemon/message_d"->text("weapon_wield_what", ({  })) + "\n");
    if (environment() != this_player())
        return notify_fail("/daemon/message_d"->text("weapon_you_need_to_pick", ({  })) + "\n");
    if (!this_player()->can_wield(this_object()))
        return 0;
    this_player()->set_weapon(this_object());
    write("/daemon/message_d"->text("weapon_you_wield", ({ short() })) + "\n");
    if (this_player()->is_toy(this_object()))
        write("/daemon/message_d"->text("toy_only", ({ })) + "\n");
    "/daemon/event_d"->emit("wield", environment(this_player()), this_player(), this_object());
    return 1;
}
