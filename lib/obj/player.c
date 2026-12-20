inherit "std/skills";
inherit "std/container";
inherit "std/wizard";

string name;
string password_hash;
mixed *carried = ({ });
mixed *locker = ({ });         // what the inn keeps for you
int xp;
int gold;
int query_xp() { return xp; }
mapping quests = ([ ]);     // accepted, not yet finished
string *done = ({ });
string fell_at;                  // where you lie fallen, or 0

// things whose file no longer loads are kept in the save, not thrown away
nosave mixed *broken = ({ });

void load_save(mapping data) { }

void create() {
    ::create();
    hp = 50;
    max_hp = 50;
}

// Only the login object may touch the password or identity.
private int from_login() {
    return previous_object() && strsrch(file_name(previous_object()), "/obj/login#") == 0;
}
void set_password(string hash) {
    if (from_login())
        password_hash = hash;
}
nosave object asking;
nosave object following;
nosave string new_email;          // waiting for the password before changing it
int chat_off;
string *channels_off = ({ });   // newbie, trade, ooc that this player has turned off
int colour_off;
int tutorial;                // 0 never offered, 1 in it, 2 done or skipped
int reader_mode;             // screen reader: no colour, no drawings, everything said in words
int reader_set;              // the player chose it themselves (otherwise the client's MTTS flag decides)
nosave int chatted;              // when you last used the world channel

void verify(string password) {
    if (!from_login())
        return;
    asking = previous_object();
    // after an admin reset only the temporary password works
    string temporary = "/obj/accounts"->temporary_of(name);
    check_password(password, temporary ? temporary : password_hash, "verified");
}

// called by the driver with the answer
void verified(int ok) {
    if (!called_by_driver())
        return;
    if (new_email) {
        confirm_email(ok);
        return;
    }
    if (asking)
        asking->password_result(ok);
}

// the people and class chosen when a character is made (login only)
void set_start(string people, string path) {
    if (!from_login() || !query_races()[people] || member(query_races()[people][4], path) < 0)
        return;
    race = people;
    profession = path;
    set_stats();
}

string query_name() { return name; }
string query_fell() { return fell_at; }
void command_look() { look(0); }

int load(string who) {
    if (!from_login())
        return 0;
    name = who;
    set_short(who);
    set_ids(({ who }));
    return restore_object("/data/players/" + who);
}

// What is carried is saved with its state, including what is inside containers.
private mapping record(object ob, int depth) {
    string path = file_name(ob);
    string id;
    mapping entry;
    mixed *inside = ({ });
    mixed data;
    sscanf(path, "%s#%s", path, id);
    // a faulty item must not stop the player from being saved
    catch(data = ob->query_save());
    if (depth < 5)
        foreach (object item in all_inventory(ob))
            inside += ({ record(item, depth + 1) });
    entry = ([ "path": path, "data": data, "inside": inside ]);
    // a wizard's item stays a wizard's item through saves
    if (query_maker(ob) != "root")
        entry["maker"] = query_maker(ob);
    if (ob == weapon)
        entry["wielded"] = 1;
    else if (is_equipped(ob))
        entry["worn"] = 1;
    return entry;
}

private int rebuild(mapping entry, object where) {
    object item;
    mixed err;
    err = catch {
        item = clone_object(entry["path"]);
        if (stringp(entry["maker"]))
            set_maker(item, entry["maker"]);
        if (mapp(entry["data"]))
            item->load_save(entry["data"]);
        move_object(item, where);
    };
    if (err || !item)
        return 0;
    // an old save may hold something that has since become unique
    if (item->query_unique()) {
        destruct(item);
        return 1;
    }
    if (entry["wielded"])
        weapon = item;
    if (entry["worn"])
        worn[item->query_slot()] = item;
    foreach (mapping inner in entry["inside"])
        if (!rebuild(inner, item))
            broken += ({ inner });
    return 1;
}

void save_me() {
    if (!trusted())
        return;
    if (!name || !password_hash)
        return;
    carried = broken + ({ });
    foreach (object ob in all_inventory(this_object()))
        if (!ob->query_unique())
            carried += ({ record(ob, 0) });
    save_object("/data/players/" + name);
    "/daemon/achievement_d"->note(this_object());
}

void enter_game() {
    if (!from_login())
        return;
    set_living_name(name);
    set_short(name);
    set_ids(({ name }));
    broken = ({ });
    foreach (mapping entry in carried)
        if (!rebuild(entry, this_object()))
            broken += ({ entry });
    if (hp <= 0)
        hp = max_hp;
    fell_at = 0;
    set_colour(!colour_off);
    call_out("client_ready", 2);
    commands();
    if (prompt_on)
        custom_prompt(1);
    set_heart_beat(1);
    save_me();
    // a new character starts in the tutorial; 'skip' there goes to the village
    if (!tutorial && level == 1 && xp == 0 && !sizeof(carried) && "/obj/rules"->query_tutorial_room()) {
        tutorial = 1;
        move_object("/obj/rules"->query_tutorial_room());
    } else {
        if (!tutorial)
            tutorial = 2;      // a character from before the tutorial
        move_object("/obj/rules"->query_race_start(query_race()));
    }
    say(capitalize(name) + " arrives.\n");
    write("/daemon/message_d"->text("player_type_help_for_commands", ({  })) + "\n");
    look(0);
    "/daemon/housing_d"->login(this_object());
    "/daemon/mail_d"->login(this_object());
    hint("welcome", "Walk with n, s, e, w. 'look' shows the room, 'help basics' the rest. Before a fight, 'assess <thing>' tells you the odds.");
}

void commands() {
    add_action("look", "look");
    add_action("look", "l");
    foreach (string dir in ({ "north", "south", "east", "west", "up", "down", "in", "out", "ship", "ashore", "dock", "n", "s", "e", "w", "u", "d" }))
        add_action("go", dir);
    foreach (string door in ({ "open", "close", "lock", "unlock" }))
        add_action("door_cmd", door);
    add_action("get", "get");
    add_action("get", "take");
    add_action("drop", "drop");
    add_action("put", "put");
    add_action("store", "store");
    add_action("retrieve", "retrieve");
    add_action("locker_cmd", "locker");
    add_action("inventory", "inventory");
    add_action("inventory", "i");
    add_action("kill", "kill");
    add_action("pvp", "pvp");
    add_action("ask", "ask");
    add_action("gather", "gather");
    add_action("hints", "hints");
    add_action("house", "house");
    add_action("home", "home");
    add_action("home", "hall");
    add_action("guest", "visit");
    add_action("guest", "allow");
    add_action("guest", "disallow");
    add_action("guest", "guests");
    add_action("clan", "clan");
    add_action("cc", "cc");
    add_action("pet", "pet");
    add_action("vanity", "vanity");
    add_action("trade", "trade");
    add_action("mail", "mail");
    add_action("auction", "auction");
    add_action("ascend", "ascend");
    add_action("client_cmd", "client");
    add_action("commands_cmd", "commands");
    add_action("bank_cmd", "balance");
    add_action("bank_cmd", "deposit");
    add_action("bank_cmd", "withdraw");
    add_action("bank_cmd", "transfer");
    add_action("channel_cmd", "newbie");
    add_action("channel_cmd", "market");
    add_action("channel_cmd", "ooc");
    add_action("channels_cmd", "channels");
    add_action("emote_cmd", "emote");
    add_action("emote_cmd", "me");
    add_action("socials_cmd", "socials");
    add_action("ignore_cmd", "ignore");
    add_action("finger_cmd", "finger");
    add_action("finger_cmd", "last");
    add_action("finger_cmd", "seen");
    add_action("reply_cmd", "reply");
    add_action("reply_cmd", "r");

    add_action("rest_cmd", "rest");
    add_action("rest_cmd", "sleep");
    add_action("rest_cmd", "stand");
    add_action("rest_cmd", "wake");
    add_action("wimpy_cmd", "wimpy");
    add_action("assess", "consider");
    add_action("assess", "con");
    add_action("screenreader_cmd", "screenreader");
    add_action("professions", "professions");
    add_action("qol", "map");
    add_action("where_cmd", "where");
    add_action("where_cmd", "whereis");
    add_action("qol", "scan");
    add_action("qol", "recall");
    add_action("brief_cmd", "brief");
    add_action("prompt_cmd", "prompt");
    add_action("report_cmd", "report");
    add_action("afk_cmd", "afk");
    add_action("smith", "repair");
    add_action("smith", "enchant");
    add_action("reputation", "reputation");
    add_action("achievements", "achievements");
    add_action("top", "top");
    add_action("craft", "craft");
    add_action("recipes", "recipes");
    add_action("assess", "assess");
    add_action("unwield_cmd", "unwield");
    add_action("give_cmd", "give");
    add_action("time_cmd", "time");
    skill_commands();
    add_action("release", "release");
    foreach (string verb in ({ "invite", "join", "kick", "party", "follow" }))
        add_action(verb + "_cmd", verb);
    add_action("party_leave", "leave");
    foreach (string verb in ({ "account", "link", "unlink", "email", "verify" }))
        add_action(verb + "_cmd", verb);
    add_action("colour_cmd", "colour");
    add_action("colour_cmd", "color");
    add_action("chat_cmd", "chat");
    add_action("history_cmd", "history");
    add_action("party_say", "psay");
    add_action("party_say", "p");
    foreach (string verb in ({ "score", "wear", "list", "buy", "sell", "quests", "accept", "abandon" }))
        add_action(verb + "_cmd", verb);
    add_action("remove_cmd", "remove");
    add_action("say_cmd", "say");
    add_action("tell_cmd", "tell");
    add_action("who", "who");
    add_action("memory", "memory");
    add_action("help", "help");
    add_action("quit", "quit");
    wizard_commands();
}

int brief;                  // 'brief': moving shows only the room name
int prompt_on;              // 'prompt on': a status prompt before each input

// recall: the town daemon moves us when allowed
void recall_to(string path) {
    if (!trusted())
        return;
    say(capitalize(name) + " vanishes in a flash of light.\n");
    attacker = 0;
    move_object(path);
    say(capitalize(name) + " appears in a flash of light.\n");
    look(0);
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

// an administrator calls us to a room
void summoned_to(object room, string by) {
    if (!trusted() || !objectp(room))
        return;
    tell_object(this_object(), style(by + " calls you.", "bold magenta") + "\n");
    say(capitalize(name) + " vanishes in a flash of light.\n");
    attacker = 0;
    move_object(room);
    say(capitalize(name) + " appears in a flash of light.\n");
    look(0);
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

string query_prompt() {
    return sprintf("[%d/%d hp %d/%d mp] ", hp, max_hp, mana, max_mana);
}

private int brief_cmd(string arg) {
    brief = !brief;
    write(brief ? "Room descriptions are shortened when you move. 'look' still shows them in full.\n" : "Full room descriptions again.\n");
    return 1;
}

private int prompt_cmd(string arg) {
    prompt_on = arg == "on" ? 1 : arg == "off" ? 0 : !prompt_on;
    custom_prompt(prompt_on);
    write(prompt_on ? "Your prompt now shows health and mana.\n" : "Plain prompt.\n");
    return 1;
}

// which way a city, village or other named place lies, and how far
private int where_cmd(string arg) {
    string text;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_where_is_what_try", ({  })) + "\n");
    arg = lower_case(arg);
    sscanf(arg, "is %s", arg);
    text = "/daemon/qol_d"->directions_from(environment(), arg);
    if (!text)
        return notify_fail("/daemon/message_d"->text("player_you_have_not_heard", ({  })) + "\n");
    write(text + "\n");
    return 1;
}

private int qol(string arg) {
    string verb = query_verb();
    string text = verb == "map" ? "/daemon/qol_d"->map(this_object()) : verb == "scan" ? "/daemon/qol_d"->scan(this_object()) : "/daemon/qol_d"->recall(this_object());
    write(text);
    return 1;
}

private int report_cmd(string arg) { write("/daemon/mod_d"->report(this_object(), arg)); return 1; }
private int afk_cmd(string arg) { write("/daemon/mod_d"->afk(this_object(), arg)); return 1; }

private int look(string arg) {
    object room = environment();
    object ob;
    string rest;
    if (position == "sleeping" && (query_verb() == "look" || query_verb() == "l")) {
        write("/daemon/message_d"->text("player_you_are_asleep_dreaming", ({  })) + "\n");
        return 1;
    }
    if (arg) {
        if (sscanf(arg, "in %s", rest) == 1)
            arg = rest;
        ob = present(arg, this_object());
        if (!ob)
            ob = present(arg, room);
        // scenery the room describes but that is no object: a sign, a well
        if (!ob && room->query_detail(lower_case(arg))) {
            write(room->query_detail(lower_case(arg)) + "\n");
            return 1;
        }
        if (!ob)
            return notify_fail("/daemon/message_d"->text("player_you_don_t_see", ({  })) + "\n");
        write(ob->long());
        if (ob->is_container())
            foreach (object item in all_inventory(ob))
                write("  " + item->short() + "\n");
        return 1;
    }
    if (room->dark_for(this_object())) {
        write(style("Darkness", "bold cyan") + "\nIt is pitch dark. You can't see a thing. A lit torch or lantern would help.\n");
        return 1;
    }
    write(style(room->short(), "bold cyan") + "\n" + (brief && query_verb() != "look" && query_verb() != "l" ? "" : room->long()));
    foreach (ob in all_inventory(room))
        if (ob != this_object() && ob->short() && !ob->query_effect("sneak") && !(ob->query_invisible() && !is_wizard() && !"/daemon/mod_d"->is_staff(name)))
            write("  " + style(capitalize(ob->short()), ob->query_kind() ? "red" : ob->query_name() ? "bold" : "yellow") + "\n");
    return 1;
}

// a key for this door: something carried whose key id matches
private int has_key(string id) {
    foreach (object ob in all_inventory(this_object()))
        if (ob->query_key_id() == id)
            return 1;
    return 0;
}

// open, close, lock and unlock <direction>
private int door_cmd(string arg) {
    mapping full = ([ "n": "north", "s": "south", "e": "east", "w": "west", "u": "up", "d": "down" ]);
    string verb = query_verb(), dir, state, key, was;
    object room = environment();
    if (!arg || sscanf(arg, "%s door", dir) < 1)
        dir = arg;
    if (!dir)
        return notify_fail("/daemon/message_d"->text("player_which_way_north", ({ capitalize(verb), verb })) + "\n");
    dir = lower_case(dir);
    if (full[dir])
        dir = full[dir];
    state = room->query_door(dir);
    if (!state)
        return notify_fail("/daemon/message_d"->text("player_there_is_no_door", ({ dir })) + "\n");
    key = room->query_door_key(dir);
    was = state;
    switch (verb) {
    case "open":
        if (state == "locked")
            return notify_fail("/daemon/message_d"->text("player_it_is_locked", ({  })) + "\n");
        if (state == "open")
            return notify_fail("/daemon/message_d"->text("player_it_is_already_open", ({  })) + "\n");
        state = "open";
        break;
    case "close":
        if (state != "open")
            return notify_fail("/daemon/message_d"->text("player_it_is_already_shut", ({  })) + "\n");
        state = "closed";
        break;
    case "lock":
        if (!key)
            return notify_fail("/daemon/message_d"->text("player_this_door_has_no", ({  })) + "\n");
        if (state == "open")
            return notify_fail("/daemon/message_d"->text("player_close_it_first", ({  })) + "\n");
        if (state == "locked")
            return notify_fail("/daemon/message_d"->text("player_it_is_already_locked", ({  })) + "\n");
        if (!has_key(key))
            return notify_fail("/daemon/message_d"->text("player_you_have_no_key", ({  })) + "\n");
        state = "locked";
        break;
    default:
        if (state != "locked")
            return notify_fail("/daemon/message_d"->text("player_it_is_not_locked", ({  })) + "\n");
        if (!has_key(key))
            return notify_fail("/daemon/message_d"->text("player_you_have_no_key", ({  })) + "\n");
        state = "closed";
    }
    room->set_door(dir, state);
    write("/daemon/message_d"->text("player_you_the_door", ({ verb, dir })) + "\n");
    say(capitalize(name) + " " + verb + "s the " + dir + " door.\n");
    return 1;
}

private int go(string arg) {
    mapping full = ([ "n": "north", "s": "south", "e": "east", "w": "west", "u": "up", "d": "down" ]);
    string dir = query_verb();
    string path;
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("skill_you_are_asleep_wake", ({  })) + "\n");
    if (position == "resting") {
        position = "standing";
        write("/daemon/message_d"->text("player_you_get_up", ({  })) + "\n");
    }
    if (full[dir])
        dir = full[dir];
    path = environment()->query_exit(dir);
    if (!path)
        return notify_fail("/daemon/message_d"->text("player_you_can_t_go", ({  })) + "\n");
    if (environment()->gate_block(dir, this_object()))
        return notify_fail(environment()->gate_block(dir, this_object()) + "\n");
    if (environment()->door_shut(dir))
        return notify_fail("/daemon/message_d"->text("player_the_door_is", ({ dir, environment()->query_door(dir) })) + "\n");
    if (attacker && environment(attacker) == environment() && random(3) == 0) {
        write("/daemon/message_d"->text("player_you_fail_to_get", ({  })) + "\n");
        return 1;
    }
    // open country takes time to cross: the ground you step onto sets the pace
    if (time() < next_step) {
        write("/daemon/message_d"->text("player_you_are_still_on", ({  })) + "\n");
        return 1;
    }
    attacker = 0;
    travel(dir, path);
    next_step = time() + step_pause(path);
    return 1;
}

// seconds before the next step onto this ground (0 in towns and buildings)
private int step_pause(string path) {
    object room = find_object(path);
    return room ? room->query_travel_delay() : 0;
}

private void travel(string dir, string path) {
    object *group = all_inventory(environment());
    object from = environment();
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    if (!query_effect("sneak") && !query_invisible())
        say(capitalize(name) + " leaves " + dir + ".\n");
    move_object(path);
    if (!query_effect("sneak") && !query_invisible())
        say(capitalize(name) + " arrives.\n");
    look(0);
    "/daemon/event_d"->emit("enter", environment(), this_object(), from);
    foreach (object ob in group)
        if (objectp(ob) && ob != this_object() && interactive(ob) && ob->query_following() == this_object())
            ob->follow_move(dir, path);
}

nosave int next_step;      // time of the next step across open country
object query_following() { return following; }

private void travel_as_follower(string dir, string path) {
    object *group = all_inventory(environment());
    object room;
    object from = environment();
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    if (!query_effect("sneak"))
        tell_room(environment(), capitalize(name) + " leaves " + dir + ".\n", this_object());
    move_object(path);
    room = environment();
    if (!query_effect("sneak"))
        tell_room(room, capitalize(name) + " arrives.\n", this_object());
    tell_object(this_object(), room->short() + "\n" + room->long());
    foreach (object ob in all_inventory(room))
        if (ob != this_object() && ob->short() && !ob->query_effect("sneak"))
            tell_object(this_object(), "  " + capitalize(ob->short()) + "\n");
    "/daemon/event_d"->emit("enter", room, this_object(), from);
    foreach (object ob in group)
        if (objectp(ob) && ob != this_object() && interactive(ob) && ob->query_following() == this_object())
            ob->follow_move(dir, path);
}

// only the player being followed can lead you, and only within a party
void follow_move(string dir, string path) {
    object lead = previous_object();
    if (!lead || lead != following || hp <= 0)
        return;
    if ("/obj/party"->query_leader(name) == 0 || "/obj/party"->query_leader(name) != "/obj/party"->query_leader(lead->query_name())) {
        following = 0;
        return;
    }
    if (attacker && environment(attacker) == environment()) {
        tell_object(this_object(), "You are too busy fighting to follow.\n");
        return;
    }
    tell_object(this_object(), "You follow " + capitalize(lead->query_name()) + " " + dir + ".\n");
    travel_as_follower(dir, path);
}

// ----- hands and bags -----
// Two hands. A weapon uses one or two of them, and anything else you carry loose uses one each.
// A bag is carried on your back: it takes no hand, you can carry one, and it holds things for you.

private int is_bag(object ob) { return ob->query_capacity() > 0; }

private object my_bag() {
    foreach (object ob in all_inventory(this_object()))
        if (is_bag(ob))
            return ob;
    return 0;
}

private int loose_things(object not_counted) {
    int n;
    foreach (object ob in all_inventory(this_object()))
        if (ob != not_counted && !is_bag(ob) && !is_equipped(ob))
            n++;
    return n;
}

private int hands_in_use() {
    return weapon && environment(weapon) == this_object() ? weapon->query_hands() : 0;
}

private int hands_free() { return 2 - hands_in_use() - loose_things(0); }

// looks in your hands first, then in your bag
private object find_mine(string arg) {
    object ob = present(arg, this_object());
    object bag;
    if (!ob && (bag = my_bag()))
        ob = present(arg, bag);
    return ob;
}

// where something new can go: your hands, or failing that your bag; 0 if neither has room
private object room_for(object sample) {
    object bag;
    if (is_bag(sample))
        return my_bag() ? 0 : this_object();
    if (hands_free() > 0)
        return this_object();
    bag = my_bag();
    if (bag && sizeof(all_inventory(bag)) < bag->query_capacity())
        return bag;
    return 0;
}

// the game hands a finished thing over: hands, then bag, then the floor
void receive(object item) {
    object where;
    if (!trusted() || !objectp(item))
        return;
    where = room_for(item);
    if (where) {
        move_object(item, where);
        return;
    }
    move_object(item, environment());
    write("/daemon/message_d"->text("player_you_have_no_room", ({  })) + "\n");
}

// ----- helpers for the game's own daemons (trading, auctions, mail); never callable from a wizard's code -----

// gold from the game's own code. 1 if it arrived; callers keep the gold when it did not.
int receive_gold(int amount) {
    if (!trusted() || amount < 1 || amount > 1000000000 || gold > 4000000000000 - amount)
        return 0;
    gold += amount;
    return 1;
}

// something the player carries, packed for storing elsewhere. The item is gone from the player.
// made by a wizard's code (or holding something that was): never sold, traded or auctioned
private int made_by_wizard(object ob) {
    if (query_maker(ob) != "root" || strsrch(file_name(ob), "/wizards/") == 0)
        return 1;
    foreach (object inside in all_inventory(ob))
        if (made_by_wizard(inside))
            return 1;
    return 0;
}

// whether pack_item would take it: lets a trade check everything before anything changes hands
int can_pack(object ob) {
    if (!trusted() || !objectp(ob) || !present(ob, this_object()) && !(my_bag() && present(ob, my_bag())))
        return 0;
    return !has_unique(ob) && !is_bag(ob) && !made_by_wizard(ob);
}

mapping pack_item(object ob) {
    mapping entry;
    if (!can_pack(ob))
        return 0;
    unequip(ob);
    entry = record(ob, 0);
    entry["name"] = ob->short();
    scrap(ob);
    return entry;
}

// an item from pack_item, back into hands or bag; 0 if there is no room
int unpack_item(mapping entry) {
    object where;
    if (!trusted() || !mapp(entry) || !stringp(entry["path"]))
        return 0;
    where = room_for(load_object(entry["path"]));
    if (!where)
        return 0;
    return rebuild(entry, where);
}

// the game moves you into a home
void enter_home(object room, string visiting) {
    object from = environment();
    if (!trusted() || !objectp(room))
        return;
    "/daemon/event_d"->emit("leave", from, this_object(), file_name(room));
    say(capitalize(name) + (visiting ? " goes to visit " + visiting + ".\n" : " goes home.\n"));
    move_object(room);
    say(capitalize(name) + " arrives.\n");
    look(0);
    "/daemon/event_d"->emit("enter", room, this_object(), from);
}

// a thing in your hands or bag, for the housing daemon
object find_item(string arg) {
    return trusted() ? find_mine(arg) : 0;
}

// how many more things your hands and bag can take
int free_places() {
    object bag = my_bag();
    int n = hands_free() > 0 ? hands_free() : 0;
    if (bag)
        n += bag->query_capacity() - sizeof(all_inventory(bag));
    return n;
}

// A daemon has just stored its side of an exchange (gold, an item, a home): the player's side is
// saved at once, so a crash can't leave a thing in both places or in neither.
private void settle() {
    save_me();
}

private int house(string arg) {
    string text = "/daemon/housing_d"->command(this_object(), arg);
    if (text)
        write(text);
    settle();
    return 1;
}

private int guest(string arg) {
    string text;
    text = "/daemon/housing_d"->guest_command(this_object(), query_verb(), arg);
    if (text)
        write(text);
    return 1;
}

private int home(string arg) {
    string text = "/daemon/housing_d"->home_command(this_object(), query_verb() == "hall" ? "hall" : "house");
    if (text)
        write(text);
    settle();
    return 1;
}

private int clan(string arg) {
    string text = "/daemon/clan_d"->command(this_object(), arg);
    if (text)
        write(text);
    settle();
    return 1;
}

private int cc(string arg) {
    "/daemon/clan_d"->speak(this_object(), arg);
    return 1;
}

private int pet(string arg) {
    string text = "/daemon/housing_d"->pet_command(this_object(), arg);
    if (text)
        write(text);
    settle();
    return 1;
}

private int professions(string arg) { write("/daemon/profession_d"->command(this_object())); return 1; }

private int ascend(string arg) { write("/daemon/legacy_d"->command(this_object(), arg)); settle(); return 1; }

private int smith(string arg) {
    write("/daemon/smith_d"->command(this_object(), query_verb(), arg));
    settle();
    return 1;
}

private int reputation(string arg) { write("/daemon/faction_d"->command(this_object())); return 1; }
private int achievements(string arg) { write("/daemon/achievement_d"->command(this_object(), arg)); return 1; }
private int top(string arg) { write("/daemon/achievement_d"->top(arg)); return 1; }

private int trade(string arg) {
    string text = "/daemon/trade_d"->command(this_object(), arg);
    if (text)
        write(text);
    settle();
    return 1;
}

private int mail(string arg) {
    string text = "/daemon/mail_d"->command(this_object(), arg);
    if (text)
        write(text);
    return 1;
}

private int auction(string arg) {
    string text = "/daemon/auction_d"->command(this_object(), arg);
    if (text)
        write(text);
    settle();
    return 1;
}

private int vanity(string arg) {
    string text = "/daemon/vanity_d"->command(this_object(), arg);
    if (text)
        write(text);
    settle();
    return 1;
}

// takes gold for a service; the game's own code only
int pay(int amount) {
    if (!trusted() || amount < 0 || amount > gold)
        return 0;
    gold -= amount;
    return 1;
}

nosave int gathered_at;

// gather: a room with prop "gather" ([ "herb": ({ path, name }) ]) gives something now and then
private int gather(string arg) {
    mapping here = environment()->query_prop("gather");
    string what, *names;
    object where, item;
    if (!here || !sizeof(keys(here)))
        return notify_fail("/daemon/message_d"->text("player_there_is_nothing_to", ({  })) + "\n");
    if (fell_at || hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (attacker)
        return notify_fail("/daemon/message_d"->text("player_not_in_the_middle", ({  })) + "\n");
    if (gathered_at + 20 > time())
        return notify_fail("/daemon/message_d"->text("player_you_have_only_just", ({  })) + "\n");
    names = keys(here);
    what = arg && member_array(arg, names) >= 0 ? arg : names[0];
    where = room_for(load_object(here[what][0]));
    if (!where)
        return notify_fail("/daemon/message_d"->text("player_you_have_no_room2", ({  })) + "\n");
    gathered_at = time();
    if (random(100) < 35) {
        write("/daemon/message_d"->text("player_you_search_for_a", ({  })) + "\n");
        return 1;
    }
    item = clone_object(here[what][0]);
    move_object(item, where);
    write("You gather " + item->short() + (where != this_object() ? " and put it in your bag" : "") + ".\n");
    "/daemon/profession_d"->add(name, "gathering", 1);
    if ("/daemon/profession_d"->bonus_finds(name) && (where = room_for(load_object(here[what][0])))) {
        item = clone_object(here[what][0]);
        move_object(item, where);
        write("/daemon/message_d"->text("player_a_keen_eye_finds", ({ item->short() })) + "\n");
    }
    say(capitalize(name) + " searches the ground for something.\n");
    return 1;
}

private int craft(string arg) {
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_craft_what_type_recipes", ({  })) + "\n");
    write("/daemon/craft_d"->craft(this_object(), arg));
    return 1;
}

private int recipes(string arg) {
    write("/daemon/craft_d"->list_for(this_object()));
    return 1;
}

// asked by a weapon that is about to be wielded
int can_wield(object ob) {
    int others = loose_things(ob);
    if (weapon && weapon != ob && environment(weapon) == this_object())
        others++;
    if (others > 2 - ob->query_hands()) {
        notify_fail(ob->query_hands() == 2 ? "You need both hands free for that. Put what you carry in your bag first.\n"
                                           : "You need a free hand for that. Put what you carry in your bag first.\n");
        return 0;
    }
    return 1;
}

int take_from(object ob, string what) {
    int n;
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_there_is_no_here", ({ what })) + "\n");
    if (ob->is_fixed() || living(ob) && ob->query_hp() > 0 && !ob->query_damage())
        return notify_fail("/daemon/message_d"->text("player_you_can_t_take", ({  })) + "\n");
    // gold goes straight into the purse
    if (ob->query_money() && file_name(ob)[0..10] == "/std/money#" && query_maker(ob) == "root") {
        n = ob->query_money();
        if (!receive_gold(n))
            return notify_fail("/daemon/message_d"->text("player_your_purse_can_t", ({  })) + "\n");
        destruct(ob);
        write("/daemon/message_d"->text("player_you_pick_up_gold", ({ n })) + "\n");
        say(capitalize(name) + " picks up some gold.\n");
        return 1;
    }
    if (is_bag(ob) && my_bag())
        return notify_fail("/daemon/message_d"->text("player_you_already_carry_a", ({  })) + "\n");
    if (!is_bag(ob) && hands_free() < 1)
        return notify_fail("Your hands are full." + (my_bag() ? " Put it straight in your bag: put " + what + " in bag.\n" : "\n"));
    move_object(ob, this_object());
    ob->stop_rot();
    hint("hands", "You have two hands. A bag takes none: buy one at the inn, then 'put X in bag'. See 'help items'.");
    write("/daemon/message_d"->text("player_you_take", ({ ob->short() })) + "\n");
    say(capitalize(name) + " takes " + ob->short() + ".\n");
    return 1;
}

// "get coin" or "get coin from chest"
private int get(string arg) {
    string what, where;
    object box;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_get_what", ({  })) + "\n");
    if (sscanf(arg, "%s from %s", what, where) == 2) {
        box = present(where, this_object());
        if (!box)
            box = present(where, environment());
        if (!box || !box->is_container() || living(box) && !box->query_damage())
            return notify_fail("/daemon/message_d"->text("player_you_can_t_get", ({  })) + "\n");
        return take_from(present(what, box), what);
    }
    return take_from(present(arg, environment()), arg);
}

// put something on the floor, where it will not last for ever
private void set_down(object ob, int minutes) {
    if (ob->query_unique())
        minutes = "/obj/rules"->query_litter_minutes();
    unequip(ob);
    move_object(ob, environment());
    ob->lie(60 * minutes);
}

private int drop(string arg) {
    object ob;
    if (arg)
        ob = find_mine(arg);
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_drop_what", ({  })) + "\n");
    set_down(ob, "/obj/rules"->query_litter_minutes());
    write("/daemon/message_d"->text("player_you_drop", ({ ob->short() })) + "\n");
    return 1;
}

private int put(string arg) {
    string what, where;
    object ob, box;
    int from_floor;
    if (!arg || sscanf(arg, "%s in %s", what, where) != 2)
        return notify_fail("/daemon/message_d"->text("player_put_what_in_what", ({  })) + "\n");
    ob = find_mine(what);
    box = present(where, this_object());
    if (!box)
        box = present(where, environment());
    // with full hands, something lying here can still go straight into the bag you carry
    if (!ob && box && environment(box) == this_object() && is_bag(box)) {
        ob = present(what, environment());
        if (ob && (ob->is_fixed() || living(ob) || is_bag(ob)))
            ob = 0;
        from_floor = ob != 0;
    }
    if (!ob || !box || ob == box || !box->is_container() || living(box) && !box->query_damage())
        return notify_fail("/daemon/message_d"->text("player_you_can_t_do", ({  })) + "\n");
    if (ob->query_unique())
        return notify_fail("/daemon/message_d"->text("player_that_refuses_to_be", ({  })) + "\n");
    if (box->query_capacity() && sizeof(all_inventory(box)) >= box->query_capacity())
        return notify_fail("/daemon/message_d"->text("player_is_full", ({ capitalize(box->short()) })) + "\n");
    if (box->query_capacity() && ob->is_container())
        return notify_fail("/daemon/message_d"->text("player_that_won_t_fit", ({ box->short() })) + "\n");
    unequip(ob);
    move_object(ob, box);
    ob->stop_rot();
    // a box that isn't yours is no safer than the floor
    if (environment(box) != this_object())
        ob->lie(60 * "/obj/rules"->query_litter_minutes());
    write("/daemon/message_d"->text("player_you_put_in", ({ ob->short(), box->short() })) + "\n");
    return 1;
}

// ----- the lockers at the inn -----

private int no_inn() {
    if (environment()->is_inn())
        return 0;
    notify_fail("/daemon/message_d"->text("player_the_lockers_are_at", ({  })) + "\n");
    return 1;
}

private int has_unique(object ob) {
    if (ob->query_unique())
        return 1;
    foreach (object inside in all_inventory(ob))
        if (has_unique(inside))
            return 1;
    return 0;
}

// every thing pays, including what is inside a container
private int rent_for(object ob) {
    int total = ob->query_rent();
    foreach (object inside in all_inventory(ob))
        total += rent_for(inside);
    return total;
}

private void scrap(object ob) {
    foreach (object inside in all_inventory(ob))
        scrap(inside);
    destruct(ob);
}

private int store(string arg) {
    object ob;
    mapping entry;
    int fee;
    if (no_inn())
        return 0;
    if (arg)
        ob = find_mine(arg);
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_store_what", ({  })) + "\n");
    if (has_unique(ob))
        return notify_fail("/daemon/message_d"->text("player_the_innkeeper_won_t", ({  })) + "\n");
    if (sizeof(locker) >= "/obj/rules"->query_locker_slots())
        return notify_fail("/daemon/message_d"->text("player_your_locker_is_full", ({ sizeof(locker) })) + "\n");
    fee = 0;       // lockers are free
    unequip(ob);
    entry = record(ob, 0);
    entry["name"] = ob->short();
    locker += ({ entry });
    gold -= fee;
    write("/daemon/message_d"->text("player_you_lock_away", ({ ob->short() })) + "\n");
    scrap(ob);
    save_me();
    return 1;
}

private int retrieve(string arg) {
    mixed *rest = ({ });
    mapping found;
    object where;
    if (no_inn())
        return 0;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_retrieve_what", ({  })) + "\n");
    foreach (mapping entry in locker)
        if (!found && strsrch(entry["name"], arg) >= 0)
            found = entry;
        else
            rest += ({ entry });
    if (!found)
        return notify_fail("/daemon/message_d"->text("player_that_isn_t_in", ({  })) + "\n");
    where = room_for(load_object(found["path"]));
    if (!where)
        return notify_fail(is_bag(load_object(found["path"])) ? "You already carry a bag.\n" : "Your hands are full and there is no room in a bag.\n");
    if (!rebuild(found, where))
        return notify_fail("/daemon/message_d"->text("player_the_lock_is_stuck", ({  })) + "\n");
    locker = rest;
    save_me();
    write("You take " + found["name"] + " from your locker.\n");
    return 1;
}

// you can look at your locker from anywhere; storing and taking out is done at the inn
private int locker_cmd(string arg) {
    write(sizeof(locker) ? "In your locker:\n" : "Your locker is empty.\n");
    foreach (mapping entry in locker)
        write("  " + entry["name"] + "\n");
    write(sprintf("(%d of %d places used)\n", sizeof(locker), "/obj/rules"->query_locker_slots()));
    return 1;
}

// what is in a locker, for the admin's lockerof command
string *query_locker_names() {
    string *names = ({ });
    if (previous_object() != find_player(query_admin()))
        return ({ });
    foreach (mapping entry in locker)
        names += ({ entry["name"] });
    return names;
}

private int inventory(string arg) {
    write(sprintf("Health %d/%d. Mana %d/%d. Gold %d. You carry:\n", hp, max_hp, mana, max_mana, gold));
    foreach (object ob in all_inventory(this_object())) {
        write("  " + ob->short() + (ob == weapon ? " (wielded)" : is_equipped(ob) ? " (worn)" : "") +
              (is_bag(ob) ? sprintf(" (%d of %d places used)", sizeof(all_inventory(ob)), ob->query_capacity()) : "") + "\n");
        if (is_bag(ob))
            foreach (object inside in all_inventory(ob))
                write("      " + inside->short() + "\n");
    }
    write(sprintf("Hands free: %d of 2.\n", hands_free() > 0 ? hands_free() : 0));
    return 1;
}

private int kill(string arg) {
    object target;
    if (arg)
        target = present(arg, environment());
    if (!target || !living(target) || target == this_object())
        return notify_fail("/daemon/message_d"->text("player_kill_what", ({  })) + "\n");
    if (target->is_player() && !pvp_with(target))
        return notify_fail(peaceful() ? "Fighting is not allowed here.\n" : "Fighting another player needs 'pvp on' from both of you.\n");
    if (hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (peaceful())
        return notify_fail("/daemon/message_d"->text("skill_fighting_is_not_allowed", ({  })) + "\n");
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("skill_you_are_asleep_wake", ({  })) + "\n");
    position = "standing";
    remove_effect("sneak");
    hint("fight", "'skills' lists what your class can do in a fight, and 'flee' (if you have it) gets you out. Potions: 'help potions'.");
    write("/daemon/message_d"->text("player_you_attack", ({ target->short() })) + "\n");
    attack(target);
    return 1;
}

// ask <who> about <thing>, or just ask <who> to hear what they might talk about
private int ask(string arg) {
    string who, topic;
    object npc;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_ask_whom_try_ask", ({  })) + "\n");
    if (sscanf(arg, "%s about %s", who, topic) != 2)
        who = arg;
    npc = present(who, environment());
    if (!npc || !living(npc) || npc->is_player() || !npc->query_topics())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_one", ({  })) + "\n");
    if (!topic) {
        string *list = npc->query_topics();
        write(capitalize(npc->short()) + (sizeof(list) ? " might talk about: " + implode(list, ", ") + ".\n" : " has little to say.\n"));
        return 1;
    }
    say(capitalize(name) + " talks quietly with " + npc->short() + ".\n");
    write(style("You ask " + npc->short() + " about " + topic + ".", "grey") + "\n");
    write(npc->answer(this_object(), topic) + "\n");
    return 1;
}

// pvp on / pvp off: whether other players who have it on may fight you
private int pvp(string arg) {
    if (arg == "on") {
        set_prop("pvp", 1);
        write("/daemon/message_d"->text("player_pvp_is_on_other", ({  })) + "\n");
    } else if (arg == "off") {
        if (query_pvp_until() > time())
            return notify_fail("/daemon/message_d"->text("player_you_are_in_a", ({  })) + "\n");
        remove_prop("pvp");
        write("/daemon/message_d"->text("player_pvp_is_off", ({  })) + "\n");
    } else
        write("PvP is " + (query_prop("pvp") ? "on" : "off") + ". Use 'pvp on' or 'pvp off'.\n");
    return 1;
}

// A guess at how a fight with something here would go: a few dozen pretend rounds with
// your health, gear and level against its. Skills, potions and friends are not counted.
private int assess(string arg) {
    object target;
    int wins, dead, round, mine, theirs, damage, runs, my_hp, their_hp, my_armour, their_armour, odds;
    string verdict;
    if (arg)
        target = present(arg, environment());
    if (!target || !living(target) || target == this_object())
        return notify_fail("/daemon/message_d"->text("player_assess_what", ({  })) + "\n");
    if (target->query_hp() <= 0)
        return notify_fail("/daemon/message_d"->text("player_it_is_not_much", ({  })) + "\n");
    my_armour = query_armour();
    their_armour = target->query_armour();
    runs = 40;
    for (int run = 0; run < runs; run++) {
        my_hp = hp;
        their_hp = target->query_hp();
        for (round = 0; round < 60 && my_hp > 0 && their_hp > 0; round++) {
            damage = strike_damage();
            if (random(10) == 0)
                damage = damage * 2;
            damage -= their_armour;
            their_hp -= damage < 1 ? 1 : damage;
            if (their_hp > 0) {
                damage = target->strike_damage();
                if (random(10) == 0)
                    damage = damage * 2;
                damage -= my_armour;
                my_hp -= damage < 1 ? 1 : damage;
            }
        }
        if (my_hp <= 0)
            dead++;
        else if (their_hp <= 0)
            wins++;
    }
    odds = dead * 100 / runs;
    if (odds == 0)
        verdict = "You should win easily.";
    else if (odds < 10)
        verdict = "You will very likely win.";
    else if (odds < 30)
        verdict = "You will probably win, but it could go wrong.";
    else if (odds < 60)
        verdict = "It could go either way.";
    else if (odds < 90)
        verdict = "You will probably lose.";
    else
        verdict = "You would almost certainly die.";
    mine = level;
    theirs = target->query_level();
    write(capitalize(target->short()) + " is " + (theirs > mine ? "tougher than you" : theirs < mine ? "weaker than you" : "about your level") +
          " (level " + theirs + ", " + target->query_hp() + "/" + target->query_max_hp() + " health).\n");
    write(verdict + sprintf(" (about %d%% chance of dying)\n", odds));
    // what it shrugs off and what hurts it
    foreach (string type in target->query_damage_types()) {
        int r = target->query_resist(type);
        if (r >= 50)
            write("/daemon/message_d"->text("player_it_barely_feels", ({ type })) + "\n");
        else if (r > 0)
            write("/daemon/message_d"->text("player_it_resists", ({ type })) + "\n");
        else if (r < 0)
            write("/daemon/message_d"->text("player_it_is_weak_to", ({ type })) + "\n");
    }
    return 1;
}

// no more experience once the top level is reached
private int xp_cap() { return "/obj/rules"->xp_for("/obj/rules"->query_max_level()); }

// Death costs half of what the current level took to reach, and can lose you the level.
private void lose_experience() {
    int loss;
    if (xp > xp_cap())
        xp = xp_cap();
    if (level < 2)
        return;
    loss = ("/obj/rules"->xp_for(level) - "/obj/rules"->xp_for(level - 1)) * "/obj/rules"->tune("death_xp_loss_percent", 50) / 100;
    if (loss > xp)
        loss = xp;
    xp -= loss;
    tell_object(this_object(), style("You lose " + loss + " experience.", "red") + "\n");
    if (xp < "/obj/rules"->xp_for(level)) {
        while (level > 1 && xp < "/obj/rules"->xp_for(level))
            level -= 1;
        set_stats();
        tell_object(this_object(), style("You drop to level " + level + ".", "bold red") + "\n");
    }
}

// everything carried, worn or wielded stays where you fell
private void leave_gear() {
    object room = environment();
    object *gear = all_inventory(this_object());
    if (!sizeof(gear))
        return;
    foreach (object ob in gear)
        set_down(ob, "/obj/rules"->query_death_minutes());
    tell_object(this_object(), "Your gear lies where you fell.\n");
    tell_room(room, capitalize(name) + "'s gear spills to the ground.\n", this_object());
}

// a fall leaves a tenth of the purse where you lie (at most a play day's worth); the bank keeps the rest safe
private void drop_gold() {
    int n = gold / 10;
    object pile;
    if (n > "/obj/rules"->days(1))
        n = "/obj/rules"->days(1);
    if (n < 1 || !environment() || environment()->query_prop("no_combat"))
        return;
    gold -= n;
    pile = clone_object("/std/money");
    pile->set_amount(n);
    move_object(pile, environment());
    pile->lie(1800);
    tell_object(this_object(), n + " gold spills from your purse.\n");
}

void die(object killer) {
    if (fell_at || hp > 0)
        return;
    tell_object(this_object(), style("You fall, senseless.", "bold red") + " Type 'release' to wake in your home village.\n");
    hint("fall", "Your gear stays where you fell. Walk back and 'get' it. 'assess' before you fight to avoid this.");
    tell_room(environment(), capitalize(name) + " falls!\n", this_object());
    attacker = 0;
    hurt_by = ({ });
    effects = ([ ]);
    hp = 0;
    fell_at = file_name(environment());
    "/daemon/event_d"->emit("death", environment(), this_object(), killer, 0);
    leave_gear();
    drop_gold();
    lose_experience();
    hp = 0;
    move_object("/room/limbo");
    call_out("wake", 30);
    // saved at once, so that what dropped is not still in the save
    save_soon();
}

private void get_up(string where, int health) {
    remove_call_out("wake");
    fell_at = 0;
    hp = health;
    move_object(where);
    say(capitalize(name) + " gets up.\n");
    set_heart_beat(1);
}

void wake() {
    if (!fell_at)
        return;
    tell_object(this_object(), "You wake up at home.\n");
    get_up("/obj/rules"->query_race_start(query_race()), max_hp / 2);
}

private int release(string arg) {
    if (!fell_at)
        return 0;
    wake();
    command_look();
    return 1;
}

// only another player's revive skill may call this
void revive() {
    if (!fell_at || !previous_object() || !interactive(previous_object()))
        return;
    tell_object(this_object(), capitalize(previous_object()->query_name()) + " revives you.\n");
    get_up(fell_at, max_hp / 3);
}

private int say_cmd(string arg) {
    if (hushed())
        return 1;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_say_what", ({  })) + "\n");
    write("/daemon/message_d"->text("player_you_say", ({ arg })) + "\n");
    say(capitalize(name) + " says: " + arg + "\n");
    return 1;
}

private int tell_cmd(string arg) {
    string who, text;
    object target;
    if (hushed())
        return 1;
    if (arg && sscanf(arg, "%s %s", who, text) == 2)
        target = find_player(lower_case(who));
    if (target && target->query_invisible() && !is_wizard() && !"/daemon/mod_d"->is_staff(name))
        target = 0;
    if (!target)
        return notify_fail("/daemon/message_d"->text("player_tell_which_player_what", ({  })) + "\n");
    if (!interactive(target))
        return notify_fail("/daemon/message_d"->text("player_they_have_lost_their", ({  })) + "\n");
    if (target->ignores(name))
        return notify_fail("/daemon/message_d"->text("player_is_not_listening_to", ({ capitalize(target->query_name()) })) + "\n");
    tell_object(target, style(capitalize(name) + " tells you:", "bold yellow") + " " + text + "\n");
    target->set_reply_to(name);
    write("/daemon/message_d"->text("player_sent", ({  })) + "\n");
    return 1;
}

private int memory(string arg) {
    if (name != query_admin())
        return 0;
    write(memory_report());
    return 1;
}

private int who(string arg) {
    foreach (object ob in users())
        if (ob->short() && (!ob->query_invisible() || is_wizard() || "/daemon/mod_d"->is_staff(name)))
            write("  " + "/daemon/vanity_d"->display(ob) + (ob->query_invisible() ? " (invisible)" : "") + "\n");
    return 1;
}

private int help(string arg) {
    write("/daemon/help_d"->help(this_object(), arg));
    return 1;
}

private int commands_cmd(string arg) {
    write("/daemon/help_d"->list_commands(this_object()));
    return 1;
}

private string *help_topics() {
    return ({ "basics", "combat", "magic", "potions", "items", "shops", "lockers", "crafting", "quests", "parties", "pvp", "housing", "market", "progress", "comfort", "account" });
}

// the tutorial's last gate (finished) or its 'skip' (not)
void tutorial_done(int finished) {
    object from = previous_object();
    if (!from || !from->query_prop("tutorial") || environment() != from)
        return;
    tutorial = 2;
    if (finished && !query_prop("tutorial_reward")) {
        set_prop("tutorial_reward", 1);
        receive_gold(20);
        write("/daemon/message_d"->text("player_the_gatekeeper_tosses_you", ({  })) + "\n");
        "/obj/chat"->announce("newbie", capitalize(name) + " has just arrived in the village. Say hello!");
    }
    say(capitalize(name) + " leaves for the village.\n");
    move_object("/obj/rules"->query_race_start(query_race()));
    say(capitalize(name) + " arrives from the gate.\n");
    look(0);
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

// a short hint, once, for newer characters. 'hints off' silences them.
private void hint(string key, string text) {
    mapping seen = query_prop("hints_seen") || ([ ]);
    if (level > 6 || query_prop("hints") == "off" || seen[key])
        return;
    seen[key] = 1;
    set_prop("hints_seen", seen);
    write(style("Hint: " + text, "cyan") + "\n");
}

private int hints(string arg) {
    if (arg == "off" || arg == "on") {
        set_prop("hints", arg);
        write("/daemon/message_d"->text("player_hints_are", ({ arg })) + "\n");
    } else
        write("Hints are " + (query_prop("hints") == "off" ? "off" : "on") + ". Use 'hints on' or 'hints off'.\n");
    return 1;
}

// Logging out leaves everything on the floor. "keep" is for a session being taken over by a new
// login, which carries on with the same things.
private void log_out(int keep) {
    "/obj/party"->leave_party();
    say(capitalize(name) + " leaves.\n");
    foreach (object ob in all_inventory(this_object()))
        if (!keep || ob->query_unique())
            set_down(ob, "/obj/rules"->query_litter_minutes());
    save_me();
    foreach (object ob in all_inventory(this_object()))
        scrap(ob);
    destruct(this_object());
}

// logging someone out is for the game itself, never for a wizard's code
void leave() { if (trusted()) log_out(0); }
void hand_over() { if (trusted()) log_out(1); }

private int quit(string arg) {
    write("/daemon/message_d"->text("player_goodbye", ({  })) + "\n");
    leave();
    return 1;
}

// A player, connected or not. Monsters and skills go by this, so losing the line is no escape.
int is_player() { return 1; }
int query_gold() { return gold; }

// health, mana and the room, for clients that draw bars and maps (Mudlet, see client/)
void gmcp_report() {
    object room = environment();
    string area;
    mapping exits = ([ ]);
    mapping out, info;
    mixed sq;
    if (!called_by_driver() || !room)
        return;
    gmcp("Char.Vitals", ([ "hp": hp < 0 ? 0 : hp, "maxhp": max_hp, "mana": mana, "maxmana": max_mana,
        "level": level, "xp": xp, "gold": gold ]));
    gmcp("Char.Status", ([ "state": fell_at ? "down" : attacker ? "fighting" : "ready", "pvp": query_prop("pvp") ? 1 : 0,
        "target": attacker && environment(attacker) == room ? attacker->short() : "",
        "target_pct": attacker && environment(attacker) == room && attacker->query_max_hp() > 0 ? attacker->query_hp() * 100 / attacker->query_max_hp() : 0,
        "cooldown_health": potion_wait("health"), "cooldown_mana": potion_wait("mana") ]));
    if (fell_at)
        return;
    out = room->query_exits();
    if (!out)
        return;
    foreach (string dir in keys(out))
        exits[dir] = room_id(out[dir]);
    if (sscanf(file_name(room), "/area/%s/%*s", area) < 1)
        area = "world";
    info = ([ "num": room_id(file_name(room)), "name": room->short(), "area": area, "exits": exits ]);
    sq = room->query_square();
    if (sq) {
        info["x"] = sq[0];
        info["y"] = sq[1];
        info["zone"] = room->query_prop("zone");
    }
    gmcp("Room.Info", info);
}

// a chat line, for clients that keep channels apart (Mudlet: Comm.Channel.Text)
void gmcp_channel(string channel, string from, string text) {
    if (previous_object() != find_object("/obj/chat"))
        return;
    gmcp("Comm.Channel.Text", ([ "channel": channel, "talker": from, "text": text, "at": time() ]));
}

// the connection dropped: stay in the world for a while
void net_dead() {
    int minutes = "/obj/rules"->query_link_dead_minutes();
    save_me();
    say(capitalize(name) + " has lost their connection.\n");
    call_out("link_expired", 60 * minutes);
}

void link_expired() {
    if (!interactive(this_object()))
        log_out(0);
}

// the login object has given this character a new connection
void reconnect() {
    if (!from_login())
        return;
    remove_call_out("link_expired");
    set_colour(!colour_off);
    say(capitalize(name) + " is back.\n");
    write("/daemon/message_d"->text("player_you_pick_up_where", ({  })) + "\n");
    look(0);
}

// ---------- levels and skills ----------

private void level_up() {
    while (level < "/obj/rules"->query_max_level() && xp >= "/obj/rules"->xp_for(level + 1)) {
        level += 1;
        set_stats();
        tell_object(this_object(), style("You reach level " + level + "!", "bold yellow") + "\n");
        if (attr_points_left())
            tell_object(this_object(), "You have " + attr_points_left() + " attribute point(s) to spend: 'attributes', 'train <name>'.\n");
        hint("level", "'score' shows your strength. 'classes' lists paths you can pick, and 'help crafting' shows how to make your own potions.");
    }
}

// called when something you helped to kill dies
void reward(int experience, int money, string kind) {
    int above;
    int most;
    int raid;
    // only the game's own monsters pay: never wizard code, nor a copy a wizard's code made
    if (!trusted() || !previous_object() || !living(previous_object()) || query_maker(previous_object()) != "root"
        || strsrch(file_name(previous_object()), "/wizards/") == 0)
        return;
    // weak monsters teach little, and nobody is carried up by a stronger friend
    above = level - previous_object()->query_level() - 3;
    if (above > 0)
        experience = experience * (above >= 5 ? 10 : 100 - above * 18) / 100;
    most = 2 * (10 + 5 * level);
    // the raid boss is the one thing worth far more than the usual cap
    raid = previous_object() == "/daemon/world_event_d"->query_boss();
    if (experience > most && !raid)
        experience = most;
    experience = experience * "/daemon/world_event_d"->festival_percent() / 100;
    experience = experience * (100 + perk_plain("xp")) / 100;   // perks of kind "xp", in percent
    if (experience < 1)
        experience = 1;
    if (experience > xp_cap() - xp)
        experience = xp < xp_cap() ? xp_cap() - xp : 0;
    // no monster is worth more than this, whatever it claims
    if (!raid && money > 50 * (10 + 5 * previous_object()->query_level()))
        money = 50 * (10 + 5 * previous_object()->query_level());
    if (money < 0)
        money = 0;
    xp += experience;
    gold += money;
    if (experience)
        tell_object(this_object(), sprintf("You gain %d experience and %d gold.\n", experience, money));
    else
        tell_object(this_object(), sprintf("You gain %d gold.\n", money));
    foreach (string id in keys(quests)) {
        mapping q = quests[id];
        if (q["kind"] != kind)
            continue;
        q["have"] = q["have"] + 1;
        if (q["have"] < q["need"]) {
            tell_object(this_object(), sprintf("Quest '%s': %d of %d.\n", id, q["have"], q["need"]));
            continue;
        }
        xp += q["xp"];
        if (xp > xp_cap())
            xp = xp_cap();
        gold += q["gold"];
        done += ({ id });
        m_delete(quests, id);
        tell_object(this_object(), sprintf("Quest '%s' complete! %d experience and %d gold.\n", id, q["xp"], q["gold"]));
    }
    level_up();
    set_heart_beat(1);
}

// ascension: the legacy daemon starts the player over
void restart_level() {
    if (!trusted())
        return;
    level = 1;
    xp = 0;
    set_stats();
}

// the administrator's "advance" command
void set_level(int n) {
    object boss = find_player(query_admin());
    // the administrator may also advance their own character
    if (previous_object() != boss && !(called_by_driver() && this_object() == boss))
        return;
    if (n <= level || n > "/obj/rules"->query_max_level())
        return;
    xp = "/obj/rules"->xp_for(n);
    level_up();
}

private int score_cmd(string arg) {
    string next = level < "/obj/rules"->query_max_level()
        ? sprintf("next level at %d", "/obj/rules"->xp_for(level + 1)) : "highest level";
    write(sprintf("Level %d %s %s, %d experience (%s).\nHealth %d/%d, mana %d/%d, armour %d, gold %d.\n",
                  level, query_races()[query_race()][5], class_name(profession), xp, next, hp, max_hp, mana, max_mana,
                  query_armour(), gold));
    return 1;
}

// the administrator can change anyone's class, their own included
void set_profession(string id) {
    object boss = find_player(query_admin());
    if (previous_object() != boss && !(called_by_driver() && this_object() == boss))
        return;
    id = class_id(id);
    if (!query_professions()[id])
        return;
    profession = id;
    ready = ([ ]);
    effects = ([ ]);
    set_stats();
    tell_object(this_object(), "You are now " + a_class(id) + ".\n");
}

// ---------- armour ----------

private int wear_cmd(string arg) {
    object ob;
    if (arg)
        ob = present(arg, this_object());
    // armour lying here can be put on without picking it up, so full hands don't matter
    if (!ob && arg) {
        ob = present(arg, environment());
        if (ob && (ob->is_fixed() || living(ob) || !ob->query_slot()))
            ob = 0;
        if (ob) {
            move_object(ob, this_object());
            ob->stop_rot();
        }
    }
    if (!ob || !ob->query_slot())
        return notify_fail("/daemon/message_d"->text("player_wear_what", ({  })) + "\n");
    worn[ob->query_slot()] = ob;
    write("/daemon/message_d"->text("player_you_wear", ({ ob->short() })) + "\n");
    return 1;
}

private int remove_cmd(string arg) {
    object ob;
    if (arg)
        ob = present(arg, this_object());
    if (!ob || !is_equipped(ob))
        return notify_fail("/daemon/message_d"->text("player_remove_what", ({  })) + "\n");
    unequip(ob);
    write("/daemon/message_d"->text("player_you_remove", ({ ob->short() })) + "\n");
    return 1;
}

// a reward from a quest; only the quest daemon may hand these out
void grant(int experience, int money) {
    if (previous_object() != find_object("/daemon/quest_d") || !trusted())
        return;
    if (experience > 500)
        experience = 500;
    if (money > 1000)
        money = 1000;
    if (experience > 0 && xp_cap() > xp)
        xp += experience > xp_cap() - xp ? xp_cap() - xp : experience;
    if (money > 0)
        gold += money;
    level_up();
}

private int give_cmd(string arg) {
    string what, who;
    object ob, target, where;
    if (!arg || sscanf(arg, "%s to %s", what, who) != 2)
        return notify_fail("/daemon/message_d"->text("player_give_what_to_whom", ({  })) + "\n");
    ob = find_mine(what);
    target = present(who, environment());
    if (!ob || !target || target == this_object() || !living(target))
        return notify_fail("/daemon/message_d"->text("player_you_can_t_do", ({  })) + "\n");
    if (ob->query_unique() && !target->is_player())
        return notify_fail("/daemon/message_d"->text("player_they_don_t_want", ({  })) + "\n");
    if (target->is_player()) {
        where = target->hold_place(ob);
        if (!where)
            return notify_fail("/daemon/message_d"->text("player_has_no_room_for", ({ capitalize(target->query_name()) })) + "\n");
    } else
        where = target;
    unequip(ob);
    move_object(ob, where);
    ob->stop_rot();
    write("/daemon/message_d"->text("player_you_give_to", ({ ob->short(), target->short() })) + "\n");
    tell_object(target, "/daemon/message_d"->text("player_gives_you", ({ capitalize(name), ob->short() })) + "\n");
    "/daemon/event_d"->emit("give", environment(), this_object(), target, ob);
    return 1;
}

// where something handed to this player can go: hands first, then the bag; 0 if neither has room
object hold_place(object ob) {
    return room_for(ob);
}

private int time_cmd(string arg) {
    write("It is " + "/daemon/time_d"->clock() + ".\n");
    return 1;
}

// stop wielding: a two-handed weapon then takes one hand instead of both
private int unwield_cmd(string arg) {
    object ob = weapon;
    if (!ob || environment(ob) != this_object() || arg && !ob->id(arg))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_wielding", ({  })) + "\n");
    unequip(ob);
    write("You stop wielding " + ob->short() + ". " + (hands_free() > 0 ? sprintf("You have %d of 2 hands free.\n", hands_free()) : "\n"));
    return 1;
}

// ---------- shops ----------

// village shops charge by standing with the villagers
private int shop_price(object item) {
    int price = item->query_value() * "/daemon/faction_d"->shop_percent(name) / 100;
    return price < 1 ? 1 : price;
}

private int list_cmd(string arg) {
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    if ("/daemon/faction_d"->points(name, "village") <= -600)
        return notify_fail("/daemon/message_d"->text("player_the_shopkeeper_turns_their", ({  })) + "\n");
    foreach (string path in environment()->query_stock()) {
        object item = load_object(path);
        write(sprintf("%d gold: %s\n", shop_price(item), item->short()));
    }
    return 1;
}

private int buy_cmd(string arg) {
    object where;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    foreach (string path in environment()->query_stock()) {
        object item = load_object(path);
        if (!arg || !item->id(arg))
            continue;
        if (gold < shop_price(item)) {
            write("/daemon/message_d"->text("player_you_can_t_afford", ({  })) + "\n");
            return 1;
        }
        where = room_for(item);
        if (!where) {
            write(is_bag(item) ? "You already carry a bag.\n" : "Your hands are full and there is no room in a bag.\n");
            return 1;
        }
        gold -= shop_price(item);
        item = clone_object(path);
        move_object(item, where);
        write("You buy " + item->short() + (where != this_object() ? " and put it in your bag" : "") + ".\n");
        hint("buy", "Drink potions with 'drink healing potion' (from your hands, not the bag). Each kind has a cooldown.");
        save_me();
        return 1;
    }
    return notify_fail("/daemon/message_d"->text("player_that_isn_t_for", ({  })) + "\n");
}

private int sell_cmd(string arg) {
    object ob;
    int price;
    if (!environment()->is_shop())
        return notify_fail("/daemon/message_d"->text("player_there_is_no_shop", ({  })) + "\n");
    if (arg)
        ob = find_mine(arg);
    if (!ob)
        return notify_fail("/daemon/message_d"->text("player_sell_what", ({  })) + "\n");
    price = ob->query_value() * "/obj/rules"->tune("sell_percent", 50) / 100;
    // the trader pays at most what the dearest thing in the game is worth
    if (price > "/obj/rules"->days(30))
        price = "/obj/rules"->days(30);
    if (made_by_wizard(ob)) {
        write("/daemon/message_d"->text("player_the_trader_won_t", ({  })) + "\n");
        return 1;
    }
    if (price <= 0 || sizeof(all_inventory(ob))) {
        write("/daemon/message_d"->text("player_the_trader_won_t2", ({  })) + "\n");
        return 1;
    }
    if (is_equipped(ob)) {
        write("/daemon/message_d"->text("player_remove_it_or_wield", ({  })) + "\n");
        return 1;
    }
    gold += price;
    write("/daemon/message_d"->text("player_you_sell_for_gold", ({ ob->short(), price })) + "\n");
    destruct(ob);
    save_me();
    return 1;
}

// ---------- quests ----------

private object board() {
    foreach (object ob in all_inventory(environment()))
        if (ob->is_board())
            return ob;
    return 0;
}

private int quests_cmd(string arg) {
    object notices = board();
    string story;
    foreach (string id in keys(quests))
        write(sprintf("Active: %s (%d of %d)\n", id, quests[id]["have"], quests[id]["need"]));
    if (notices) {
        mapping offers = notices->offers();
        foreach (string id in keys(offers))
            if (!quests[id] && member(done, id) < 0)
                write(sprintf("Offered: %s - %s (%d xp, %d gold)\n", id, offers[id]["title"], offers[id]["xp"], offers[id]["gold"]));
    }
    story = "/daemon/quest_d"->summary(this_object());
    if (story != "")
        write("Stories:\n" + story);
    if (sizeof(done))
        write("Finished: " + implode(done, ", ") + "\n");
    else if (!notices && !sizeof(keys(quests)) && story == "")
        write("/daemon/message_d"->text("player_no_quests_look_for", ({  })) + "\n");
    return 1;
}

private int accept_cmd(string id) {
    object notices = board();
    mapping offer;
    if (notices && id)
        offer = notices->offers()[id];
    if (!offer || quests[id] || member(done, id) >= 0)
        return notify_fail("/daemon/message_d"->text("player_there_is_no_such", ({  })) + "\n");
    offer["have"] = 0;
    quests[id] = offer;
    write("Accepted: " + offer["title"] + ".\n");
    return 1;
}

private int abandon_cmd(string id) {
    if (!id || !quests[id])
        return notify_fail("/daemon/message_d"->text("player_abandon_which_quest", ({  })) + "\n");
    m_delete(quests, id);
    write("/daemon/message_d"->text("player_abandoned", ({  })) + "\n");
    return 1;
}

// ---------- parties ----------

private int invite_cmd(string who) {
    if (!who)
        return notify_fail("/daemon/message_d"->text("player_invite_whom", ({  })) + "\n");
    write("/obj/party"->invite(lower_case(who)));
    return 1;
}

private int join_cmd(string who) {
    if (!who)
        return notify_fail("/daemon/message_d"->text("player_join_whom", ({  })) + "\n");
    write("/obj/party"->join(lower_case(who)));
    return 1;
}

private int kick_cmd(string who) {
    if (!who)
        return notify_fail("/daemon/message_d"->text("player_kick_whom", ({  })) + "\n");
    write("/obj/party"->kick(lower_case(who)));
    return 1;
}

private int party_leave(string arg) {
    if (!"/obj/party"->query_leader(name))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_in", ({  })) + "\n");
    following = 0;
    "/obj/party"->leave_party();
    write("/daemon/message_d"->text("player_you_leave_the_party", ({  })) + "\n");
    return 1;
}

private int party_cmd(string arg) {
    object *group = "/obj/party"->members_of(name);
    if (!sizeof(group))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_in2", ({  })) + "\n");
    foreach (object who in group) {
        string mark = "/obj/party"->query_leader(name) == who->query_name() ? " (leader)" : "";
        string where = who->query_hp() > 0 ? environment(who)->short() : "fallen";
        write(sprintf("  %s%s: level %d %s, health %d/%d, mana %d/%d, %s\n", capitalize(who->query_name()), mark,
                      who->query_level(), who->class_name(who->query_profession()),
                      who->query_hp(), who->query_max_hp(), who->query_mana(), who->query_max_mana(), where));
    }
    return 1;
}

private int party_say(string text) {
    object *group = "/obj/party"->members_of(name);
    if (hushed())
        return 1;
    if (!sizeof(group))
        return notify_fail("/daemon/message_d"->text("player_you_are_not_in", ({  })) + "\n");
    if (!text)
        return notify_fail("/daemon/message_d"->text("player_say_what", ({  })) + "\n");
    foreach (object who in group)
        tell_object(who, style("[party]", "bold green") + " " + capitalize(name) + ": " + text + "\n");
    return 1;
}

private int follow_cmd(string who) {
    object target;
    if (!who) {
        following = 0;
        write("/daemon/message_d"->text("player_you_stop_following", ({  })) + "\n");
        return 1;
    }
    target = present(lower_case(who), environment());
    if (!target || target == this_object() || !interactive(target))
        return notify_fail("/daemon/message_d"->text("player_they_are_not_here", ({  })) + "\n");
    if (member("/obj/party"->members_of(name), target) < 0)
        return notify_fail("/daemon/message_d"->text("player_you_can_only_follow", ({  })) + "\n");
    following = target;
    write("/daemon/message_d"->text("player_you_now_follow", ({ capitalize(target->query_name()) })) + "\n");
    tell_object(target, "/daemon/message_d"->text("player_starts_following_you", ({ capitalize(name) })) + "\n");
    return 1;
}

// ---------- world chat ----------

varargs int query_listening(string channel) {
    if (!name)
        return 0;
    if (!channel || channel == "chat")
        return !chat_off;
    return member(channels_off || ({ }), channel) < 0;
}

int ignores(string from) { return "/daemon/social_d"->ignores(name, from); }

private string left(int seconds) {
    int minutes = (seconds + 59) / 60;
    return (minutes / 60) + " h " + (minutes % 60) + " min";
}

// says so and returns 1 if you may not speak
private int hushed() {
    int seconds = "/obj/chat"->muted_for(name);
    if (!seconds)
        return 0;
    write("/daemon/message_d"->text("player_you_are_muted_for", ({ left(seconds) })) + "\n");
    return 1;
}

private int chat_cmd(string text) {
    if (text == "off" || text == "on") {
        chat_off = text == "off";
        write("/daemon/message_d"->text("player_world_chat_is", ({ text })) + "\n");
        save_me();
        return 1;
    }
    if (!text)
        return notify_fail("/daemon/message_d"->text("player_chat_what_type_chat", ({  })) + "\n");
    if (chat_off)
        return notify_fail("/daemon/message_d"->text("player_world_chat_is_off", ({  })) + "\n");
    if (hushed())
        return 1;
    if (time() - chatted < 2)
        return notify_fail("/daemon/message_d"->text("player_slow_down_a_moment", ({  })) + "\n");
    chatted = time();
    "/obj/chat"->post(text);
    return 1;
}

private string ago(int seconds) {
    if (seconds < 60)
        return "just now";
    if (seconds < 3600)
        return (seconds / 60) + " min ago";
    if (seconds < 86400)
        return (seconds / 3600) + " h ago";
    return (seconds / 86400) + " days ago";
}

private int history_cmd(string arg) {
    int n = 15;
    string channel = "chat";
    mixed *found;
    if (arg && member("/obj/chat"->query_channels(), explode(arg, " ")[0]) >= 0) {
        channel = explode(arg, " ")[0];
        arg = sizeof(explode(arg, " ")) > 1 ? explode(arg, " ")[1] : 0;
    }
    if (arg && sscanf(arg, "%d", n) != 1)
        n = 0;
    if (n < 1)
        return notify_fail("/daemon/message_d"->text("player_usage_history_chat_newbie", ({  })) + "\n");
    found = "/obj/chat"->query_lines(n, channel);
    if (!sizeof(found))
        write("/daemon/message_d"->text("player_nothing_has_been_said", ({  })) + "\n");
    foreach (mixed *line in found)
        write(sprintf("  %s - %s: %s\n", ago(time() - line[0]), capitalize(line[1]), line[2]));
    return 1;
}

// ---------- account ----------

// who sign-ins and the email address belong to: the account, or this character if it has none
private string acct_key() {
    string owner = "/daemon/acct_d"->account_of(name);
    return owner ? owner : name;
}

string query_account() { return "/daemon/acct_d"->account_of(name); }

private int account_cmd(string arg) {
    string owner = "/daemon/acct_d"->account_of(name);
    string email = "/obj/accounts"->email_of(acct_key());
    string *linked = "/obj/accounts"->providers_of(acct_key());
    if (arg && sscanf(arg, "convert %s", arg) == 1) {
        if (owner)
            return notify_fail("/daemon/message_d"->text("player_this_character_is_already", ({ capitalize(owner) })) + "\n");
        arg = lower_case(arg);
        if (!"/daemon/acct_d"->convert(name, arg, password_hash))
            return notify_fail("/daemon/message_d"->text("player_that_account_name_can", ({  })) + "\n");
        write("/daemon/message_d"->text("player_done_next_time_log", ({ capitalize(arg), capitalize(name) })) + "\n");
        return 1;
    }
    write("Character: " + capitalize(name) + (owner ? " (account " + capitalize(owner) + ")" : "") + "\n");
    if (!owner)
        write("/daemon/message_d"->text("player_to_put_this_character", ({  })) + "\n");
    write("Email: " + (email ? email + ("/obj/accounts"->is_verified(acct_key()) ? " (verified)" : " (not verified)") : "none") + "\n");
    write("Linked: " + (sizeof(linked) ? implode(linked, ", ") : "nothing") + "\n");
    return 1;
}

// "link google", then "link <code from the web page>"
private int link_cmd(string arg) {
    mixed result;
    string url;
    if (!arg)
        return notify_fail("Link what? " + implode(auth_providers(), " or ") + "\n");
    if (member(auth_providers(), lower_case(arg)) >= 0) {
        url = auth_start(lower_case(arg));
        write(url ? "Open this link in your browser:\n  " + url + "\nThen type: link <code>\n" : "Sign-in is busy. Try again shortly.\n");
        return 1;
    }
    result = auth_confirm(arg);
    if (!mapp(result)) {
        write(result == 0 ? "That isn't the code.\n" : "Nothing to confirm. Start with: link <provider>\n");
        return 1;
    }
    if (!"/obj/accounts"->link(acct_key(), result["key"])) {
        write("That " + result["provider"] + " account is already used by another character.\n");
        return 1;
    }
    write("Your " + result["provider"] + " sign-in is now linked.\n");
    if (result["verified"]) {
        string current = "/obj/accounts"->email_of(acct_key());
        if (!current || current == result["email"])
            "/obj/accounts"->set_email(acct_key(), result["email"], 1);
    }
    return 1;
}

private int unlink_cmd(string provider) {
    if (!provider || !"/obj/accounts"->unlink(acct_key(), lower_case(provider)))
        return notify_fail("/daemon/message_d"->text("player_that_isn_t_linked", ({  })) + "\n");
    write("/daemon/message_d"->text("player_unlinked_you_can_still", ({  })) + "\n");
    return 1;
}

// changing the address needs the password, so a left-open session can't take over
private int email_cmd(string address) {
    address = "/obj/accounts"->clean_email(address);
    if (!address)
        return notify_fail("/daemon/message_d"->text("login_usage_email_address", ({  })) + "\n");
    new_email = address;
    write("Your password: ");
    input_to("email_password", 1);
    return 1;
}

private void email_password(string password) {
    check_password(password, password_hash, "verified");
}

private void confirm_email(int ok) {
    if (!ok)
        tell_object(this_object(), "Wrong password.\n");
    else if (mail_enabled() && "/obj/accounts"->can_claim(acct_key(), new_email)) {
        // a confirmed address stays until the new one is confirmed too
        if (!"/obj/accounts"->is_verified(acct_key()))
            "/obj/accounts"->set_email(acct_key(), new_email, 0);
        send_code(new_email);
    } else if (!mail_enabled() && "/obj/accounts"->set_email(acct_key(), new_email, 0))
        tell_object(this_object(), "Email set to " + new_email + ".\n");
    else
        tell_object(this_object(), "That address can't be used.\n");
    new_email = 0;
}

private void send_code(string address) {
    if (mail_code("confirm", acct_key(), address))
        tell_object(this_object(), "A code has been sent to " + address + ". Confirm it with: verify <code>\n");
    else
        tell_object(this_object(), "No mail was sent. Wait a few minutes and try again.\n");
}

// "verify" sends a code to your address, "verify <code>" confirms it
private int verify_cmd(string code) {
    mixed address;
    if (!mail_enabled())
        return notify_fail("/daemon/message_d"->text("login_this_game_doesn_t", ({  })) + "\n");
    if (code) {
        address = mail_check("confirm", acct_key(), code);
        if (address == 0)
            write("/daemon/message_d"->text("login_that_isn_t_the", ({  })) + "\n");
        else if (address == -1)
            write("/daemon/message_d"->text("login_no_code_is_waiting", ({  })) + "\n");
        else if ("/obj/accounts"->set_email(acct_key(), address, 1))
            write("/daemon/message_d"->text("login_is_confirmed", ({ address })) + "\n");
        else
            write("/daemon/message_d"->text("login_that_address_can_t", ({  })) + "\n");
        return 1;
    }
    address = "/obj/accounts"->email_of(acct_key());
    if (!address)
        return notify_fail("/daemon/message_d"->text("login_set_an_address_first", ({  })) + "\n");
    if ("/obj/accounts"->is_verified(acct_key()))
        write("/daemon/message_d"->text("login_is_already_confirmed", ({ address })) + "\n");
    else
        send_code(address);
    return 1;
}

// "colour off" for clients that show odd characters instead
// A couple of seconds in, the client has said what it is: a screen reader turns its mode on.
void client_ready() {
    mapping c = query_client(this_object());
    if (!trusted())
        return;
    if (!reader_set && c["screen_reader"] && !reader_mode) {
        reader_mode = 1;
        set_colour(0);
        write("/daemon/message_d"->text("player_your_client_reports_a", ({  })) + "\n");
    }
}

int query_reader_mode() { return reader_mode; }

// ---------- resting and sleeping ----------
private int rest_cmd(string arg) {
    string verb = query_verb();
    if (hp <= 0)
        return notify_fail("/daemon/message_d"->text("skill_you_can_t_do", ({  })) + "\n");
    if (verb == "stand" || verb == "wake") {
        if (position == "standing")
            return notify_fail("/daemon/message_d"->text("player_you_are_already_up", ({  })) + "\n");
        write(position == "sleeping" ? "You wake and get up.\n" : "You get up.\n");
        say(capitalize(name) + " gets up.\n");
        position = "standing";
        return 1;
    }
    if (attacker && environment(attacker) == environment())
        return notify_fail("/daemon/message_d"->text("player_not_while_you_are", ({  })) + "\n");
    if (verb == "rest") {
        if (position == "resting")
            return notify_fail("/daemon/message_d"->text("player_you_are_already_resting", ({  })) + "\n");
        position = "resting";
        write("/daemon/message_d"->text("player_you_sit_down_and", ({  })) + "\n");
        say(capitalize(name) + " sits down to rest.\n");
        return 1;
    }
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("player_you_are_already_asleep", ({  })) + "\n");
    position = "sleeping";
    write("You lie down and fall asleep. You recover " + (environment()->query_prop("inn") || environment()->is_home() ? "four" : "three") +
        " times as fast, but anything that finds you catches you off guard. 'wake' gets you up.\n");
    say(capitalize(name) + " lies down and falls asleep.\n");
    set_heart_beat(1);
    return 1;
}

private int wimpy_cmd(string arg) {
    int n;
    if (!arg) {
        write(wimpy ? "You flee on your own below " + wimpy + "% of your health.\n" : "Wimpy is off: you fight to the end. 'wimpy <percent>' (up to 50) changes it.\n");
        return 1;
    }
    if (arg == "off")
        n = 0;
    else if (sscanf(arg, "%d", n) != 1 || n < 0 || n > 50)
        return notify_fail("/daemon/message_d"->text("player_usage_wimpy_or_wimpy", ({  })) + "\n");
    wimpy = n;
    write(n ? "You will flee on your own below " + n + "% of your health (once every 10 seconds).\n" : "Wimpy off.\n");
    return 1;
}

// ---------- channels, socials, ignore, finger, reply ----------
nosave string reply_to;
void set_reply_to(string who) { if (trusted()) reply_to = who; }

private int reply_cmd(string arg) {
    if (!reply_to)
        return notify_fail("/daemon/message_d"->text("player_nobody_has_told_you", ({  })) + "\n");
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_reply_what", ({  })) + "\n");
    return tell_cmd(reply_to + " " + arg);
}

private int channel_cmd(string text) {
    string channel = query_verb();
    if (text == "off" || text == "on") {
        channels_off = (channels_off || ({ })) - ({ channel });
        if (text == "off")
            channels_off += ({ channel });
        write("/daemon/message_d"->text("player_the_channel_is", ({ channel, text })) + "\n");
        return 1;
    }
    if (!text)
        return notify_fail("/daemon/message_d"->text("player_what_type_message_or", ({ capitalize(channel), channel, channel })) + "\n");
    if (!query_listening(channel))
        return notify_fail("/daemon/message_d"->text("player_the_channel_is_off", ({ channel, channel })) + "\n");
    if (hushed())
        return 1;
    if (time() - chatted < 2)
        return notify_fail("/daemon/message_d"->text("player_slow_down_a_moment", ({  })) + "\n");
    chatted = time();
    "/obj/chat"->post(text, channel);
    return 1;
}

private int channels_cmd(string arg) {
    string out = "Channels (type the name and a message to talk, or the name and on/off):\n";
    foreach (string c in "/obj/chat"->query_channels())
        out += sprintf("  %-8s %s\n", c, query_listening(c) ? "on" : "off");
    write("/daemon/message_d"->text("player_history_channel_shows_what", ({ out })) + "\n");
    return 1;
}

// the engine asks here when no command took what was typed
int unknown_command(string verb, string arg) {
    string text;
    if (!trusted() || !"/daemon/social_d"->is_social(verb))
        return 0;
    text = "/daemon/social_d"->perform(this_object(), verb, arg);
    if (!text)
        return 0;
    if (position == "sleeping") {
        write("/daemon/message_d"->text("player_you_are_asleep", ({  })) + "\n");
        return 1;
    }
    write(text);
    return 1;
}

private int emote_cmd(string arg) {
    if (hushed())
        return 1;
    write("/daemon/social_d"->emote(this_object(), arg));
    return 1;
}

private int socials_cmd(string arg) { write("/daemon/social_d"->list()); return 1; }
private int ignore_cmd(string arg) { write("/daemon/social_d"->ignore(this_object(), arg)); return 1; }

private int finger_cmd(string arg) {
    string who = arg ? lower_case(arg) : 0;
    object p;
    mapping b;
    string clan, out;
    if (!who || !"/daemon/mail_d"->exists(who))
        return notify_fail("/daemon/message_d"->text("player_finger_whom_there_is", ({  })) + "\n");
    p = find_player(who);
    b = "/daemon/achievement_d"->board_of(who);
    out = capitalize(who);
    if (p && interactive(p))
        out += " is online now" + ("/daemon/mod_d"->away_note(who) ? " (away: " + "/daemon/mod_d"->away_note(who) + ")" : "") + ".\n";
    else if (p)
        out += " has lost their connection.\n";
    else if (b)
        out += " was last seen " + ago(time() - b["at"]) + ".\n";
    else
        out += " has not been seen for a long time.\n";
    if (p)
        out += "Level " + p->query_level() + " " + p->class_name(p->query_profession()) + ".\n";
    else if (b)
        out += "Level " + b["level"] + " " + (b["class"] && b["class"] != "" ? b["class"] : "adventurer") + ".\n";
    if (b && b["legacy"])
        out += "Ascended " + b["legacy"] + " times.\n";
    clan = "/daemon/clan_d"->clan_of(who);
    if (clan)
        out += "Member of " + "/daemon/clan_d"->clan_title(clan) + ".\n";
    if ("/daemon/mod_d"->is_staff(who))
        out += who == query_admin() ? "The administrator.\n" : "A helper on the staff.\n";
    write(out);
    return 1;
}

private int bank_cmd(string arg) {
    write("/daemon/bank_d"->command(this_object(), query_verb(), arg));
    return 1;
}

private int client_cmd(string arg) {
    mapping c = query_client(this_object());
    string out = "";
    if (!sizeof(c)) {
        write("/daemon/message_d"->text("player_your_client_has_told", ({  })) + "\n");
        return 1;
    }
    foreach (string k in sort_array(keys(c), 1))
        out += sprintf("  %-14s %O\n", k, c[k]);
    write("What your client reports:\n" + out + "Screen reader mode is " + (reader_mode ? "on" : "off") + ", colour " + (colour_off || reader_mode ? "off" : "on") + ".\n");
    return 1;
}

private int screenreader_cmd(string arg) {
    if (arg != "on" && arg != "off")
        return notify_fail("Usage: screenreader on|off (now " + (reader_mode ? "on" : "off") + ")\n");
    reader_mode = arg == "on";
    reader_set = 1;
    set_colour(!colour_off && !reader_mode);
    write(reader_mode ? "Screen reader mode on: no colour, no drawings, maps in words.\n" : "Screen reader mode off.\n");
    return 1;
}

private int colour_cmd(string arg) {
    if (arg != "on" && arg != "off")
        return notify_fail("Usage: colour on|off (now " + (colour_off ? "off" : "on") + ")\n");
    colour_off = arg == "off";
    set_colour(!colour_off);
    write(style("Colour", "bold cyan") + " is " + arg + ".\n");
    return 1;
}
