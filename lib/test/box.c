int number;
nosave int secret = 5;
mapping stuff = ([ ]);
void set(int n) { number = n; secret = 99; stuff["k"] = ({ n, "x" }); }
int query() { return number; }
int query_secret() { return secret; }
mixed *query_stuff() { return stuff["k"]; }
void save() { save_object("/data/box"); }
int load() { return restore_object("/data/box"); }
mapping query_save() { return save_variables(); }
string greet() { return "box"; }
private string hidden() { return "hidden"; }
string peek() { return hidden(); }
void vanish() { destruct(this_object()); }
