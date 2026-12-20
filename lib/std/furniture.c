// Something to decorate a house with. Carry it home and 'house place <thing>'.
inherit "std/object";

int is_furniture() { return 1; }

// the price is a share of a play day (see /obj/rules), so it follows the economy settings
nosave int price_pm;
void set_price_pm(int pm) { price_pm = pm; }
int query_value() { return "/obj/rules"->days_pm(price_pm); }
