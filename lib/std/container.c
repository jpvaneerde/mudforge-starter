// Something that holds things: a bag on your back, a chest on the floor (is_fixed() returning 1: nobody takes it along).
inherit "std/object";

nosave int capacity;        // 0 means no limit

int is_container() { return 1; }
void set_capacity(int n) { capacity = n; }
int query_capacity() { return capacity; }

// ---------- a lid ----------
// set_lid("closed") or set_lid("locked", "brass key"): players open, close, lock and unlock it as they do a door. While it is shut nobody sees
// what is in it, takes it out or puts something in. What has a lid is carried in a hand, not on the back as a bag.
string lid;                 // open, closed or locked; 0: it has none
string lid_key;
varargs void set_lid(string state, string key) { lid = state; lid_key = key || lid_key; }
string query_lid() { return lid; }
string query_lid_key() { return lid_key; }
int is_shut() { return lid && lid != "open"; }
