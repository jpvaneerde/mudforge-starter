// A key. set_key_id("brass key") must match the id the door was given with add_door.
inherit "std/object";

nosave string key_id;

void set_key_id(string id) { key_id = id; set_ids(({ id, "key" })); }
string query_key_id() { return key_id; }
