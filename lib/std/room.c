inherit "std/object";

mapping exits = ([ ]);
nosave mapping spawns = ([ ]);      // monster path : how many
nosave mapping spawned = ([ ]);     // monster path : the living ones
nosave int respawn_after = 60;
nosave int keep_until;              // dropped gear is waiting here

void keep_for(int seconds) {
    if (time() + seconds > keep_until)
        keep_until = time() + seconds;
}

// things the room itself puts out belong here
object add_item(string path) {
    object item = clone_object(path);
    move_object(item, this_object());
    item->set_belongs(file_name(this_object()));
    return item;
}

// puts out the one copy of a unique thing, if it is nowhere else
void add_unique(string path) {
    object item = "/obj/unique"->spawn(path);
    if (!item)
        return;
    move_object(item, this_object());
    item->set_belongs(file_name(this_object()));
}

// what wizards have added with addmob and additem, put out when the room loads
nosave mapping placed = ([ ]);
void build_stock() {
    mixed *list = "/obj/builder"->stock_for(file_name(this_object()));
    foreach (mixed entry in list) {
        string kind = entry[0], path = entry[1];
        if (placed[path])
            continue;
        if (catch(load_object(path)))
            continue;
        placed[path] = 1;
        if (kind == "mob")
            add_spawn(path, 1);
        else
            add_item(path);
    }
}
// a builder has taken it out with unstock: what still lies or stands here goes too, unless it is in a fight
void unbuild_stock(string path) {
    object *living_ones = spawned[path] || ({ });
    m_delete(placed, path);
    m_delete(spawns, path);
    m_delete(spawned, path);
    foreach (object ob in all_inventory(this_object()))
        if (explode(file_name(ob), "#")[0] == path && !ob->query_attacker()
            && (member(living_ones, ob) >= 0 || ob->query_belongs() == file_name(this_object())))
            destruct(ob);
}
// what a builder has set with redit: flags, details, doors and ambient lines
nosave string *ambient_lines = ({ });
nosave int ambient_every;
void add_ambient(int every, string text) {
    ambient_lines += ({ text });
    if (!ambient_every || every < ambient_every)
        ambient_every = every;
    if (find_call_out("ambient_tick") < 0)
        call_out("ambient_tick", ambient_every / 2 + random(ambient_every));
}
void ambient_tick() {
    object ob;
    int anyone;
    foreach (ob in all_inventory(this_object()))
        if (ob->is_player())
            anyone = 1;
    if (anyone && sizeof(ambient_lines))
        tell_room(this_object(), ambient_lines[random(sizeof(ambient_lines))] + "\n");
    call_out("ambient_tick", ambient_every / 2 + random(ambient_every));
}
void remove_ambient(string text) { ambient_lines -= ({ text }); }
void apply_built() {
    mapping b = "/obj/builder"->behaviour_of(file_name(this_object()));
    if (!b)
        return;
    foreach (string flag in ({ "dark", "no_combat", "no_magic" }))
        if (b[flag])
            set_prop(flag, 1);
    foreach (string word in keys(b["details"]))
        add_detail(word, b["details"][word]);
    foreach (string dir in keys(b["doors"]))
        add_door(dir, b["doors"][dir][0], b["doors"][dir][1]);
    foreach (string way in keys(b["hidden"] || ([ ])))
        hide_exit(way, b["hidden"][way]);
    if (!sizeof(ambient_lines))
        foreach (mixed line in b["ambient"])
            add_ambient(line[0], line[1]);
}
void after_create() { build_stock(); apply_built(); }

// a shop a builder opened with shedit
int is_shop() { return "/obj/builder"->is_shop(file_name(this_object())); }
string *query_stock() { return "/obj/builder"->shop_stock(file_name(this_object())); }

string short() {
    string title = "/obj/builder"->title_for(file_name(this_object()));
    return title ? title : short_desc;
}

void add_exit(string dir, string path) { exits[dir] = path; }
// a boat that leaves, a bridge that falls. (A way that was made with "dig" goes with "undig".)
void remove_exit(string dir) { m_delete(exits, dir); }
int is_room() { return 1; }

// before a changed room is loaded afresh: it takes away what it put out, the new copy brings its own
void clear_own() {
    if (!called_by_driver())
        return;
    foreach (string path in keys(spawned))
        foreach (object ob in spawned[path])
            if (objectp(ob))
                destruct(ob);
    foreach (object ob in all_inventory(this_object()))
        if (ob->query_belongs() == file_name(this_object()))
            destruct(ob);
    "/daemon/message_d"->send_room(this_object(), "room_the_world_shimmers_and", ({ }));
}

// exits written in the file, plus those added with "dig"
mapping query_exits() {
    mapping all = ([ ]);
    mapping dug = "/obj/builder"->links_from(file_name(this_object()));
    foreach (string dir in keys(exits))
        all[dir] = exits[dir];
    foreach (string dir in keys(dug))
        all[dir] = dug[dir];
    return all;
}
// the way out that a player means: as it is written, or with other capitals ("big hole" is "Big Hole"); 0 when there is none
varargs string way_called(string word, object who) {
    mapping all = who ? exits_for(who) : query_exits();
    if (!stringp(word) || all[word])
        return stringp(word) ? word : 0;
    word = lower_case(word);
    foreach (string way in keys(all))
        if (lower_case(way) == word)
            return way;
    return 0;
}
string query_exit(string dir) { return query_exits()[dir]; }

// ---------- secret ways ----------
// hide_exit("crack", "panel|wall"): a way that each player has to find for themselves, here by looking at the panel or the wall. Without the
// words your own code shows it: reveal_exit(who, "crack"). Who found it keeps it. Monsters know every way, and the staff see them all.
nosave mapping secret = ([ ]);     // direction : ({ words })
varargs void hide_exit(string dir, string words) { secret[dir] = words ? map(explode(words, "|"), (: lower_case(trim($1)) :)) : ({ }); }
void show_exit(string dir) { m_delete(secret, dir); }      // from now on for everyone
private string own_path() { return explode(file_name(this_object()), "#")[0]; }
int is_hidden_from(string dir, object who) {
    return secret[dir] && objectp(who) && who->is_player() && !"/daemon/message_d"->sees_unseen(who) && !who->knows_way(own_path(), dir);
}
// the ways that this one knows of
mapping exits_for(object who) {
    mapping all = query_exits();
    foreach (string dir in keys(secret))
        if (is_hidden_from(dir, who))
            m_delete(all, dir);
    return all;
}
// 1 when it is news to them
int reveal_exit(object who, string dir) {
    if (!query_exits()[dir] || !is_hidden_from(dir, who))
        return 0;
    who->learn_way(own_path(), dir);
    "/daemon/message_d"->send(who, "room_found_way", ({ dir }));
    return 1;
}
// a player looked at something here
void looked_at(object who, string words) {
    foreach (string dir in keys(secret))
        if (member(secret[dir], lower_case(words)) >= 0)
            reveal_exit(who, dir);
}
// the way, unless a shut door is in it
string query_open_exit(string dir) { return door_shut(dir) ? 0 : query_exits()[dir]; }
// the ways that are open to this one, for whoever runs away: not through a shut door or a gate that keeps them out
string *ways_open(object who) {
    int through = "/obj/rules"->tune_text("flee_through_doors", "off") == "on";
    // a monster has no standing with anybody: a gate stops it
    return filter(keys(exits_for(who)), (: (!door_shut($1) || $3) && !($2->is_player() ? gate_block($1, $2) : gates[$1] ? "shut" : 0) :), who, through);
}
// one of them, any, that no may_move() refuses (who may be a monster); 0 when there is none. Whoever asks takes that way: a may_move that
// lets them through has been paid its toll
string way_out(object who) {
    mapping all = query_exits();
    string *ways = ways_open(who);
    while (sizeof(ways)) {
        string way = ways[random(sizeof(ways))];
        ways -= ({ way });
        if ("/obj/rules"->room_loads(all[way]) && !"/daemon/event_d"->may("move", who, way, all[way]))
            return way;
    }
    return 0;
}

// ---------- doors ----------
// add_door("north", "closed") or add_door("north", "locked", "brass key"): a door on the exit, which the room on
// the other side shares if it has a door back. A door's state lasts until the room is unloaded.
nosave mapping doors = ([ ]);      // direction : ({ state ("open", "closed", "locked"), key id })
void add_door(string dir, string state, string key) { doors[dir] = ({ state, key }); }
void remove_door(string dir) { m_delete(doors, dir); }
string query_door(string dir) { return doors[dir] ? doors[dir][0] : 0; }
string query_door_key(string dir) { return doors[dir] ? doors[dir][1] : 0; }
int door_shut(string dir) { return doors[dir] && doors[dir][0] != "open"; }

private string opposite(string dir) {
    return "/daemon/direction_d"->opposite(dir);
}

// anything may swing a door, but a locked one wants its key; the room beyond is kept in step
void set_door(string dir, string state) {
    string far = query_exits()[dir], way = opposite(dir);
    object there;
    if (!doors[dir])
        return;
    doors[dir][0] = state;
    // (a way with a name of its own: the other side of it is the one that leads back here)
    if (far && !way && (there = load_object(far)))
        foreach (string back in keys(there->query_exits()))
            if (there->query_exit(back) == file_name(this_object()))
                way = back;
    if (far && way && (there = load_object(far)) && there->query_door(way))
        there->set_door_quietly(way, state);
}
void set_door_quietly(string dir, string state) {
    if (doors[dir])
        doors[dir][0] = state;
}

// ---------- gates of standing ----------
// add_gate("north", "bandits", 150, "The guards know your face and shake their heads."): only those with at least
// that standing with the faction (see /systems/factions/faction_d) may go that way (-149 keeps out only the Unfriendly and
// worse). Wizards pass.
nosave mapping gates = ([ ]);
void add_gate(string dir, string faction, int points, string why) { gates[dir] = ({ faction, points, why }); }
void remove_gate(string dir) { m_delete(gates, dir); }
string gate_block(string dir, object who) {
    mixed g = gates[dir];
    if (!g || !who->is_player() || who->is_wizard())
        return 0;
    return "/daemon/system_d"->first("gate_shut", ({ who, g[0], g[1] })) ? g[2] : 0;
}

// ---------- light ----------
// set_prop("dark", 1) makes a room dark: nobody sees in it without a light (a lit torch or lantern carried
// or lying here, or a light spell).
int is_dark() { return query_prop("dark") ? 1 : 0; }
int lit_up() {
    object ob;
    foreach (ob in all_inventory(this_object())) {
        if (ob->is_lit())
            return 1;
        if (living(ob)) {
            object held;
            if (ob->has_effect_kind("light"))
                return 1;
            foreach (held in all_inventory(ob))
                if (held->is_lit())
                    return 1;
        }
    }
    return 0;
}
int dark_for(object who) { return is_dark() && !lit_up(); }

string exit_list() {
    mapping all = exits_for("/daemon/message_d"->query_reader() || this_player());
    string *out = ({ });
    foreach (string dir in keys(all))
        out += ({ doors[dir] && doors[dir][0] != "open" ? "/daemon/message_d"->text("room_door", ({ dir, doors[dir][0] })) : dir });
    return implode(out, ", ");
}

// what there is to see, without the exits (a room of your own may add to it)
string view() {
    string text = "/obj/builder"->text_for(file_name(this_object()));
    return text ? text + "\n" : "/daemon/message_d"->command_words(long_desc);
}
string long() { return "/daemon/message_d"->text("room_exits", ({ view(), exit_list() })) + "\n"; }

void set_respawn(int seconds) { respawn_after = seconds; }

void restock() {
    foreach (string path in keys(spawns)) {
        object *here = ({ });
        if (spawned[path])
            foreach (object ob in spawned[path])
                if (objectp(ob))
                    here += ({ ob });
        while (sizeof(here) < spawns[path]) {
            object monster = clone_object(path);
            here += ({ monster });
            move_object(monster, this_object());
            monster->set_home(this_object());
        }
        spawned[path] = here;
    }
}

// scenery to look at that is no object: add_detail("sign", "It reads..."), or with several words for it: "sign|board"
nosave mapping details = ([ ]);
void add_detail(string words, string text) {
    foreach (string word in explode(words, "|"))
        details[lower_case(trim(word))] = text;
}
void remove_detail(string words) {
    foreach (string word in explode(words, "|"))
        m_delete(details, lower_case(trim(word)));
}
string query_detail(string word) { return "/daemon/message_d"->command_words(details[word]); }

void add_spawn(string path, int count) {
    spawns[path] = count;
    restock();
}

void respawn_later() {
    if (find_call_out("restock") < 0)
        call_out("restock", respawn_after);
}

// Unused rooms are unloaded. Rooms with a player in them stay.
void clean_up() {
    if (time() < keep_until)
        return;
    foreach (object ob in all_inventory(this_object()))
        if (ob->is_player())
            return;
    destruct(this_object());
}
