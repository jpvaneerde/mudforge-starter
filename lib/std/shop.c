inherit "std/room";

string *stock = ({ });

int is_shop() { return 1; }
string *query_stock() { return stock + "/obj/builder"->shop_stock(file_name(this_object())); }
void add_stock(string path) { stock += ({ path }); }
