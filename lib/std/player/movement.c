// Looking about and moving: look, doors, walking, travelling, following and being moved. Inherited by the player.

string name;
int brief;                  // 'brief': moving shows only the room name
mapping found_ways = ([ ]); // room : ({ secret ways that we found there })
int knows_way(string room, string dir) { return found_ways[room] && member(found_ways[room], dir) >= 0; }
void learn_way(string room, string dir) {
    if (!trusted() || knows_way(room, dir))
        return;
    found_ways[room] = (found_ways[room] || ({ })) + ({ dir });
}
nosave int next_step;      // time of the next step across open country

void command_look() { look(0); }

// recall: the town daemon moves us when allowed
void recall_to(string path) {
    if (!trusted())
        return;
    "/daemon/event_d"->emit("leave", environment(), this_object(), path);
    "/daemon/message_d"->say_of(this_object(), "movement_vanishes_in_a_flash", ({ capitalize(name) }));
    attacker = 0;
    move_object(path);
    "/daemon/message_d"->say_of(this_object(), "movement_appears_in_a_flash", ({ capitalize(name) }));
    see_room();
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

// an administrator calls us to a room
void summoned_to(object room, string by) {
    if (!trusted() || !objectp(room))
        return;
    "/daemon/message_d"->send(this_object(), "player_calls_you", ({ by }));
    "/daemon/event_d"->emit("leave", environment(), this_object(), file_name(room));
    "/daemon/message_d"->say_of(this_object(), "movement_vanishes_in_a_flash", ({ capitalize(name) }));
    attacker = 0;
    move_object(room);
    "/daemon/message_d"->say_of(this_object(), "movement_appears_in_a_flash", ({ capitalize(name) }));
    see_room();
    "/daemon/event_d"->emit("enter", environment(), this_object(), 0);
}

private int brief_cmd(string arg) {
    brief = !brief;
    write(brief ? "/daemon/message_d"->text("movement_room_descriptions_are_shortened", ({ })) + "\n" : "/daemon/message_d"->text("movement_full_room_descriptions_again", ({ })) + "\n");
    return 1;
}

// which way a city, village or other named place lies, and how far
private int where_cmd(string arg) {
    string text;
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_where_is_what_try", ({  })) + "\n");
    arg = lower_case(arg);
    arg = "/daemon/message_d"->after(arg, "word_is") || arg;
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

private void show_room(object room, int full);
private int look(string arg) {
    object room = environment();
    object ob;
    string rest;
    if (position == "sleeping" && (query_verb() == "look" || query_verb() == "l")) {
        write("/daemon/message_d"->text("player_you_are_asleep_dreaming", ({  })) + "\n");
        return 1;
    }
    if (arg) {
        arg = "/daemon/message_d"->after(arg, "word_in") || "/daemon/message_d"->after(arg, "word_at") || arg;
        ob = present(arg, this_object());
        if (!ob)
            ob = present(arg, room);
        // in the dark there is only what you carry
        if (room->dark_for(this_object()) && !(ob && environment(ob) == this_object())) {
            "/daemon/message_d"->send(this_object(), "player_darkness", ({  }));
            return 1;
        }
        // scenery the room describes but that is no object: a sign, a well
        rest = room->query_detail(lower_case(arg)) || room->query_detail(simplify(arg));
        if (!ob && rest) {
            write(rest + "\n");
            room->looked_at(this_object(), arg);
            "/daemon/event_d"->emit("look", room, this_object(), 0, arg);
            return 1;
        }
        if (!ob)
            return notify_fail("/daemon/message_d"->text("player_you_don_t_see", ({  })) + "\n");
        write(ob->long());
        if (environment(ob) == room)
            room->looked_at(this_object(), arg);
        if (ob->is_shut())
            write("/daemon/message_d"->text("lid_shut", ({ })) + "\n");
        else if (ob->is_container())
            foreach (object item in all_inventory(ob))
                write("  " + item->short() + "\n");
        "/daemon/event_d"->emit("look", room, this_object(), ob, arg);
        return 1;
    }
    show_room(room, !brief || query_verb() == "look" || query_verb() == "l");
    return 1;
}

private void show_room(object room, int full) {
    if (room->dark_for(this_object())) {
        "/daemon/message_d"->send(this_object(), "player_darkness", ({  }));
        return;
    }
    tell_object(this_object(), "/daemon/message_d"->tint(room->short(), "notice") + "\n" + (full ? room->long() : ""));
    foreach (object ob in all_inventory(room))
        if (ob != this_object() && ob->short() && !ob->has_effect_kind("hidden") && !(ob->query_invisible() && !is_wizard() && !"/daemon/mod_d"->is_staff(name)))
            tell_object(this_object(), "  " + "/daemon/message_d"->tint(capitalize(ob->short()), ob->query_kind() ? "monster" : ob->query_name() ? "person" : "thing") + "\n");
}

// the room we have just come into, whoever's doing it was: a leader's, a spell's, the staff's. The text is made for us, not for them
void see_room() {
    object before;
    mixed err;
    if (!environment())
        return;
    before = "/daemon/message_d"->reading(this_object());
    err = catch(show_room(environment(), !brief));
    "/daemon/message_d"->reading(before);
    if (err)
        error(err);
}

// a key for this door: something carried whose key id matches
private int has_key(string id) {
    foreach (object ob in all_inventory(this_object()))
        if (ob->query_key_id() == id)
            return 1;
    return 0;
}

// "the north door", but "the door (up)" and "the door (old mine)": the second words for a door are in the message with _by behind its name
private string door_words(string key, string dir) { return "/daemon/direction_d"->query_steps()[dir] ? key : key + "_by"; }
// "leaves north", but "leaves (old mine)"
private string way_words(string key, string dir) { return "/daemon/direction_d"->opposite(dir) ? key : key + "_by"; }

// open, close, lock and unlock <direction>
// what is done to a door and what it is then, in the words of messages.txt
private string door_word(string what) { return "/daemon/message_d"->text("door_" + what, ({ })); }

private int door_cmd(string arg) {
    string verb = query_verb(), dir, state, key, was, no;
    object room = environment(), box;
    dir = arg;
    foreach (string word in "/daemon/message_d"->words_for("word_door"))
        if (arg)
            sscanf(lower_case(arg), "%s " + word, dir);
    if (!dir)
        return notify_fail("/daemon/message_d"->text("player_which_way_north", ({ capitalize(verb), verb })) + "\n");
    dir = lower_case(dir);
    dir = "/daemon/direction_d"->full(dir);
    dir = room->way_called(dir, this_object()) || dir;
    state = room->is_hidden_from(dir, this_object()) ? 0 : room->query_door(dir);
    // no door: a chest or a box with a lid (set_lid in /std/container)?
    if (!state) {
        box = present(arg, this_object());
        if (!box || !box->query_lid())
            box = present(arg, room);
        if (!box || !box->query_lid())
            return notify_fail("/daemon/message_d"->text("player_there_is_no_door", ({ dir })) + "\n");
        state = box->query_lid();
    }
    key = box ? box->query_lid_key() : room->query_door_key(dir);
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
            return notify_fail("/daemon/message_d"->text(box ? "lid_no_lock" : "player_this_door_has_no", ({  })) + "\n");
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
    if ((no = "/daemon/event_d"->may(verb, this_object(), box || dir)))
        return notify_fail(no);
    if (box) {
        box->set_lid(state, key);
        write("/daemon/message_d"->text("lid_you", ({ door_word(verb), box->short() })) + "\n");
        "/daemon/message_d"->say("lid_they", ({ capitalize(name), door_word(verb), box->short(), door_word(verb + "s") }));
        "/daemon/event_d"->emit(verb, room, this_object(), box);
        return 1;
    }
    room->set_door(dir, state);
    write("/daemon/message_d"->text(door_words("player_you_the_door", dir), ({ door_word(verb), dir })) + "\n");
    "/daemon/message_d"->say(door_words("movement_s_the_door", dir), ({ capitalize(name), door_word(verb), dir, door_word(verb + "s") }));
    "/daemon/event_d"->emit(verb, room, this_object(), dir);
    return 1;
}

// "go north" is north: expand_line sees to that. This is for a way that is none.
// Or a way with a name of its own, "mill" or "through the hole", that is no word of directions.txt.
private int go_way(string dir);
private int go_cmd(string arg) {
    string dir = arg && environment() ? environment()->way_called("/daemon/direction_d"->full(this_object()->command_word(lower_case(arg))), this_object()) : 0;
    if (dir)
        return go_way(dir);
    return notify_fail("/daemon/message_d"->text(arg ? "player_you_can_t_go" : "player_go_where", ({ })) + "\n");
}
int walk_way(string dir) { return trusted() ? go_way(dir) : 0; }

private int go(string arg) { return go_way(query_verb()); }

private int go_way(string dir) {
    string path, no;
    if (position == "sleeping")
        return notify_fail("/daemon/message_d"->text("skill_you_are_asleep_wake", ({  })) + "\n");
    if (position == "resting") {
        position = "standing";
        write("/daemon/message_d"->text("player_you_get_up", ({  })) + "\n");
    }
    dir = "/daemon/direction_d"->full(dir);
    path = environment()->is_hidden_from(dir, this_object()) ? 0 : environment()->query_exit(dir);
    if (!path)
        return notify_fail("/daemon/message_d"->text("player_you_can_t_go", ({  })) + "\n");
    if (environment()->gate_block(dir, this_object()))
        return notify_fail(environment()->gate_block(dir, this_object()) + "\n");
    if (environment()->door_shut(dir))
        return notify_fail("/daemon/message_d"->text(door_words("player_the_door_is", dir), ({ dir, door_word(environment()->query_door(dir)) })) + "\n");
    // (someone just revived always gets away)
    if (attacker && environment(attacker) == environment() && !query_effect("risen")
        && ("/obj/rules"->one_in("escape_fails_one_in", 3) || random(100) < "/daemon/effect_d"->total(this_object(), "hold"))) {
        write("/daemon/message_d"->text("player_you_fail_to_get", ({  })) + "\n");
        take_turn(1);
        return 1;
    }
    // open country takes time to cross: the ground you step onto sets the pace
    if (time() < next_step) {
        write("/daemon/message_d"->text("player_you_are_still_on", ({  })) + "\n");
        return 1;
    }
    // a room with a mistake in it: the error comes now, before anyone hears that they left
    load_object(path);
    // asked last, when nothing else is in the way: a toll is taken once, and only from who goes through
    if ((no = "/daemon/event_d"->may("move", this_object(), dir, path)))
        return notify_fail(no);
    attacker = 0;
    travel(dir, path);
    next_step = time() + step_pause(path);
    return 1;
}

// seconds before the next step onto this ground (0 in towns and buildings)
private int step_pause(string path) {
    object room = find_object(path);
    return "/daemon/event_d"->adjust("step", room ? room->query_travel_delay() : 0, this_object(), path);
}

private void travel(string dir, string path) {
    object *group = all_inventory(environment());
    object from = environment();
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    if (!has_effect_kind("hidden") && !query_invisible())
        "/daemon/message_d"->say(way_words("movement_leaves", dir), ({ capitalize(name), dir }));
    move_object(path);
    if (!has_effect_kind("hidden") && !query_invisible())
        "/daemon/message_d"->say("movement_arrives", ({ capitalize(name) }));
    see_room();
    "/daemon/event_d"->emit("enter", environment(), this_object(), from);
    foreach (object ob in group)
        if (objectp(ob) && ob != this_object() && interactive(ob) && ob->query_following() == this_object())
            ob->follow_move(dir, path);
}

private void follow_along(string dir, string path);

object query_following() { return following; }

// what is put together below is for this player, though it is the leader's command
private void travel_as_follower(string dir, string path) {
    object before = "/daemon/message_d"->reading(this_object());
    catch(follow_along(dir, path));
    "/daemon/message_d"->reading(before);
}
private void follow_along(string dir, string path) {
    object *group = all_inventory(environment());
    object room;
    object from = environment();
    "/daemon/event_d"->emit("leave", from, this_object(), path);
    if (!has_effect_kind("hidden") && !query_invisible())
        "/daemon/message_d"->send_room(environment(), way_words("movement_leaves", dir), ({ capitalize(name), dir }), this_object());
    move_object(path);
    room = environment();
    if (!has_effect_kind("hidden") && !query_invisible())
        "/daemon/message_d"->send_room(room, "movement_arrives", ({ capitalize(name) }), this_object());
    see_room();
    "/daemon/event_d"->emit("enter", room, this_object(), from);
    foreach (object ob in group)
        if (objectp(ob) && ob != this_object() && interactive(ob) && ob->query_following() == this_object())
            ob->follow_move(dir, path);
}

// only the player being followed can lead you, and only within a party
void follow_move(string dir, string path) {
    object lead = previous_object();
    string no;
    if (!lead || lead != following || hp <= 0)
        return;
    if ("/obj/party"->query_leader(name) == 0 || "/obj/party"->query_leader(name) != "/obj/party"->query_leader(lead->query_name())) {
        following = 0;
        return;
    }
    if (attacker && environment(attacker) == environment()) {
        "/daemon/message_d"->send(this_object(), "player_you_are_too_busy_fighting", ({ }));
        return;
    }
    if (position == "sleeping") {
        "/daemon/message_d"->send(this_object(), "follow_asleep", ({ capitalize(lead->query_name()) }));
        return;
    }
    // a guard who lets the leader through has not said so of the others
    if ((no = environment()->gate_block(dir, this_object()))) {
        tell_object(this_object(), no + "\n");
        return;
    }
    no = "/daemon/event_d"->may("move", this_object(), dir, path);
    if (no) {
        tell_object(this_object(), no);
        return;
    }
    if (position == "resting") {
        position = "standing";
        "/daemon/message_d"->send(this_object(), "player_you_get_up", ({ }));
    }
    "/daemon/message_d"->send(this_object(), way_words("player_you_follow", dir), ({ capitalize(lead->query_name()), dir }));
    // a secret way that a friend shows
    environment()->reveal_exit(this_object(), dir);
    travel_as_follower(dir, path);
}
