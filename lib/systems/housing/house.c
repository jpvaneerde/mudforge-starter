// A private home, made for one owner by /systems/housing/housing_d. One door, to where the owner's people begin; which way it faces is house_door in rules.txt.
inherit "std/room";

string key;
string kind;
string owner;
nosave object *things = ({ });

string query_key() { return key; }
int is_home() { return 1; }

void setup(string k, string what, string who) {
    object who_is;
    if (!trusted())
        return;
    key = k;
    kind = what;
    owner = who;
    set_prop("no_combat", 1);
    set_prop("no_magic", 1);
    // the way out leads to the owner's own people
    who_is = find_player(who);
    add_exit("/obj/rules"->tune_text("house_door", "south"), "/obj/rules"->query_race_start(who_is ? who_is->query_race() : ""));
    refresh();
}

string short() {
    return kind == "hall" ? capitalize("/daemon/system_d"->first("group_hall", ({ owner })) || "/daemon/message_d"->text("house_hall", ({ "/daemon/system_d"->first("group_title", ({ owner })) || capitalize(owner) }))) : "/daemon/message_d"->text("house_s_house", ({ capitalize(owner) }));
}

string long() {
    string text = kind == "hall"
        ? "/daemon/message_d"->text("house_a_long_hall_with", ({ "/daemon/system_d"->ask("housing_d", "kind_of", ({ owner })) }))
        : "/daemon/message_d"->text("house_a_small_private_house", ({ }));
    string *names = ({ });
    foreach (object ob in things)
        if (objectp(ob))
            names += ({ ob->short() });
    return "/daemon/message_d"->text("house_exits", ({ text, (sizeof(names) ? "/daemon/message_d"->text("house_placed_here", ({ implode(names, ", ") })) + "\n" : "/daemon/message_d"->text("house_it_is_bare_place", ({ })) + "\n"), exit_list() })) + "\n";
}

// puts out whatever the daemon says is placed; used when the home is made or changed
void refresh() {
    foreach (object ob in things)
        if (objectp(ob))
            destruct(ob);
    things = ({ });
    foreach (string path in "/daemon/system_d"->ask("housing_d", "items_of", ({ key }))) {
        object item;
        if (catch(item = clone_object(path)) || !item)
            continue;
        item->set_placed(path);
        move_object(item, this_object());
        things += ({ item });
    }
}

// a home with someone in it stays; an empty one goes, and is made again when needed
void clean_up() {
    foreach (object ob in all_inventory(this_object()))
        if (ob->is_player())
            return;
    foreach (object ob in things)
        if (objectp(ob))
            destruct(ob);
    destruct(this_object());
}
