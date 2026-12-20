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
int query_armour_points() { return durability <= 0 ? 0 : "/obj/rules"->scale_stat(points) + plus; }
int query_plus() { return plus; }
int query_durability() { return durability; }

string short() {
    return short_desc + (plus ? " +" + plus : "") + (durability <= 0 ? " (broken)" : durability < 25 ? " (worn)" : "");
}
int query_value() { return value * durability / 100; }

void wear_out() {
    if (durability > 0 && random(6) == 0) {
        durability--;
        if (durability == 0 && environment())
            tell_object(environment(), style("Your " + short_desc + " falls apart!", "bold red") + " A smithy can mend it.\n");
    }
}
void mend() { if (trusted()) durability = 100; }
void enchant() { if (trusted() && plus < 5) plus++; }
