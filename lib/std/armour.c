inherit "std/object";

string slot = "body";
int points = 1;
int durability = 100;       // wears down when its wearer is hit; at 0 it protects nothing
int plus;                   // enchantment, added at a smithy
mapping resist = ([ ]);     // damage type : percent it takes off for its wearer

void set_resist(string type, int percent) { resist[type] = percent; }
int query_resist(string type) { return durability <= 0 ? 0 : resist[type]; }
mapping query_resists() { return resist + ([ ]); }

string query_slot() { return slot; }
int query_armour_points() { return durability <= 0 ? 0 : scaled(points) + plus; }
int query_plus() { return plus; }
int query_durability() { return durability; }

string short() {
    return short_desc + (plus ? " +" + plus : "") + (durability <= 0 ? "/daemon/message_d"->text("armour_broken", ({ })) : durability < 25 ? "/daemon/message_d"->text("armour_worn", ({ })) : "");
}
int query_value() { return value * durability / 100 * query_left() / 100; }

void wear_out() {
    if (durability > 0 && "/obj/rules"->one_in("armour_wear_one_in", 6)) {
        durability--;
        if (durability == 0 && environment())
            "/daemon/message_d"->send(environment(), "armour_falls_apart", ({ capitalize(short_desc) }));
    }
}
void mend() { if (trusted()) durability = 100; }
void enchant() { if (trusted() && plus < "/obj/rules"->tune("enchant_most", 5)) plus++; }
