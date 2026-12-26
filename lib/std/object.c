// Base of everything that can be seen and named.
string short_desc = "a thing";
string long_desc = "Nothing special.\n";
string *ids = ({ });

// Named values on anything: quest flags, timed buffs, room rules. Saved with the object.
mapping props = ([ ]);
void set_prop(string name, mixed value) { props[name] = value; }
mixed query_prop(string name) { return props[name]; }
int has_prop(string name) { return member(props, name); }
void remove_prop(string name) { map_delete(props, name); }
mapping query_props() {
    mapping all = ([ ]);
    foreach (string name in keys(props))
        all[name] = props[name];
    return all;
}

// things that can be mounted in a house; a placed thing cannot be taken, only unplaced
nosave int placed_here;
nosave string placed_path;
void set_placed(string path) { placed_here = 1; placed_path = path; }
string query_placed_path() { return placed_path; }
int is_fixed() { return placed_here; }
int query_trophy() { return 0; }

void set_short(string s) { short_desc = s; }
void set_long(string s) { long_desc = s + "\n"; }
void set_ids(string *a) { ids = map(a, (: simplify($1) :)); }
string short() { return short_desc; }
nosave mixed *use;           // ({ ({ words }), effect or "@function", charges, does it stay, wait })
// what a shop charges; 0 means it cannot be traded
nosave int value;
int query_value() { return value * query_left() / 100; }
// what is left of it, in percent: a wand with half its charges is worth half
int query_left() { return use && use[2] > 0 ? query_charges() * 100 / use[2] : 100; }

nosave int unique;          // one in the world: never saved, never stored
nosave int rent;            // what the inn charges to lock it away
nosave string belongs;      // the room this was placed in; it never rots there
void set_unique() { unique = 1; }
int query_unique() { return unique; }
void set_rent(int gold) { rent = gold; }
int query_rent() { return rent ? rent : max(value * "/obj/rules"->tune("locker_rent_percent", 10) / 100, "/obj/rules"->tune("locker_rent_least", 5)); }
void set_belongs(string room) { belongs = room; }
string query_belongs() { return belongs; }

// ----- something to use -----
// Any thing can do something when it is used, a weapon, a ring or a lever on the wall as well; it is carried, or fixed in the room:
//   set_use("read", "fire_scroll");      "read scroll at rat" does what fire_scroll in /etc/item_effects.txt says. More words: "wave,point"
//   set_use("pull", "@pulled");          calls string pulled(object who, object target, string words): the text to show; 0 when nothing came of it
//   set_charges(3);                      after three times it is gone; set_charges(3, 1): it stays, and is empty until recharge()
//   set_use_wait(60);                    seconds before the same player can use one again
private mixed *use_parts() { return use = use || ({ ({ "use" }), 0, 0, 0, 0 }); }
void set_use(string words, string what) {
    use_parts();
    use[0] = map(explode(lower_case(words), ",") - ({ "" }), (: simplify($1) :));
    use[1] = what;
}
varargs void set_charges(int n, int stays) { use_parts(); use[2] = n; use[3] = stays; }
void set_use_wait(int seconds) { use_parts(); use[4] = seconds; }
mixed *query_use() { return use && use[1] && use[1] != "" ? use + ({ }) : 0; }
// how many times it still works, or -1 for always
int query_charges() { return use && use[2] > 0 ? max(use[2] - props["times_used"], 0) : -1; }
void recharge() { if (trusted()) map_delete(props, "times_used"); }
void used_once() { if (trusted() && use && use[2] > 0) props["times_used"] = props["times_used"] + 1; }

void stop_rot() { remove_call_out("rot"); }

// left lying about: gone after a while unless someone picks it up
void lie(int seconds) {
    object holder = environment();
    stop_rot();
    if (!holder || belongs == file_name(holder))
        return;
    // (a wizard's thing may not tell a room of the game to wait for it: there it is a toy, and goes when the room does)
    if (holder->is_room())
        catch(holder->keep_for(seconds + 5));
    call_out("rot", seconds);
}

private void scrap(object ob) {
    foreach (object inside in all_inventory(ob))
        scrap(inside);
    destruct(ob);
}

void rot() {
    for (object holder = environment(); holder; holder = environment(holder))
        if (holder->is_player())
            return;
    if (environment() && environment()->is_room())
        "/daemon/message_d"->send_room(environment(), "object_crumbles_to_dust", ({ capitalize(short()) }));
    scrap(this_object());
}
string long() { return long_desc; }
// Saved with a player's inventory. Only a player may put the state back.
mapping query_save() { return save_variables(); }
void load_save(mapping data) {
    if (previous_object() && strsrch(file_name(previous_object()), "/obj/player#") == 0)
        restore_variables(data);
}

// a weapon's or armour's number, for whoever has it (see scale_stat_for in /obj/rules); on its own, for someone of the top level
int scaled(int base) {
    object who = environment();
    return who && living(who) ? "/obj/rules"->scale_stat_for(base, who->query_level()) : "/obj/rules"->scale_stat(base);
}
// is this what a player calls it? Capitals, spaces and "the" or "a" do not count (engine_articles in messages.txt)
int id(string s) {
    if (!stringp(s) || (s = simplify(s)) == "")
        return 0;
    return member(ids, s) >= 0 || short_desc && s == simplify(short_desc);
}
// is this the thing a player means, among those beside it? Also "dagger 2"
int is_meant(string s) { return stringp(s) && (id(s) || environment() && present(s, environment()) == this_object()); }
