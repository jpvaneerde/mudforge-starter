// Shadows whatever it is told to.
int cover(object ob) { return objectp(shadow(ob)); }
string greet() { return "shadowed " + query_shadowing(this_object())->greet(); }
void off() { unshadow(); }
