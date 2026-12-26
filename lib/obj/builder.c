// Remembers what wizards have dug and described. The admin may build anywhere,
// other wizards only from rooms in their own directory.
mapping links = ([ ]);
mapping texts = ([ ]);
mapping stock = ([ ]);      // room path : ({ ({ "mob" or "item", path }) })
mapping titles = ([ ]);     // room path : its new name
mapping shops = ([ ]);      // room path : ({ item paths }): rooms a wizard made into shops
mapping behaviours = ([ ]); // room path : ([ "dark": 0|1, "no_combat": ..., "no_magic": ..., "details": ([ word : text ]), "doors": ([ dir : ({ state, key }) ]), "hidden": ([ dir : words that show it ]), "ambient": ({ ({ seconds, text }) }) ])

void create() { restore_object("/data/built"); }

mapping links_from(string path) { return links[path] ? links[path] : ([ ]); }
string text_for(string path) { return texts[path]; }
string title_for(string path) { return titles[path]; }
int is_shop(string path) { return member(shops, path); }
string *shop_stock(string path) { return shops[path] ? shops[path] + ({ }) : ({ }); }
mapping behaviour_of(string path) { return behaviours[path]; }
mixed *stock_for(string path) { return stock[path] ? stock[path] + ({ }) : ({ }); }

// the caller's name if it is a player allowed to change its room, else 0
private string builder_of(object who) {
    string name, here;
    if (!objectp(who) || strsrch(file_name(who), "/obj/player#") != 0 || !who->is_wizard())
        return 0;
    name = who->query_name();
    here = file_name(environment(who));
    if (strsrch(here, "#") >= 0)
        return 0;
    if (name != query_admin() && strsrch(here, "/wizards/" + name + "/") != 0)
        return 0;
    return name;
}

private void link(string from, string dir, string to) {
    if (!links[from])
        links[from] = ([ ]);
    links[from][dir] = to;
}

// a way with a name of its own: small letters, in one or a few words
private int is_way(string s) { return sizeof(regexp(({ s }), "^[^ 0-9\"{}|=/%<>]+( [^ 0-9\"{}|=/%<>]+){0,3}$")) && "/daemon/text_d"->is_name(s, 2, 24); }

// dig("north", "Hall"): the way back is the opposite of directions.txt. dig("old mine", "Shaft", "daylight"): with names of their own.
varargs string dig(string dir, string title, string home) {
    mapping back = "/daemon/direction_d"->query_opposites();     // the ways of directions.txt
    object who = previous_object();
    string name = builder_of(who);
    string here, folder, path;
    if (!name)
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    dir = "/daemon/direction_d"->full(lower_case(dir || ""));
    if (home) {
        home = "/daemon/direction_d"->full(lower_case(trim(home)));
        if (!back[dir] && !is_way(dir) || !back[home] && !is_way(home))
            return "/daemon/message_d"->text("builder_own_way", ({ })) + "\n";
    } else if (!back[dir])
        return "/daemon/message_d"->text("builder_dig_which_way", ({ implode("/daemon/direction_d"->query_names(), ", ") })) + "\n";
    if (!"/daemon/text_d"->is_name(title, 1, 40))
        return "/daemon/message_d"->text("builder_give_the_room_a_name", ({  })) + "\n";
    if (environment(who)->query_exit(dir))
        return "/daemon/message_d"->text("builder_there_is_already_an_exit", ({  })) + "\n";
    here = file_name(environment(who));
    folder = name == query_admin() ? ("/daemon/config_d"->get("built_dir") || "/area/built") + "/room" : "/wizards/" + name + "/rooms";
    path = "";
    foreach (string part in explode(folder, "/") - ({ "" })) {
        path += "/" + part;
        catch(mkdir(path));
    }
    path = folder + "/" + "/daemon/text_d"->file_name_for(title);
    if (read_file(path + ".c"))
        return "/daemon/message_d"->text("builder_a_room_with_that_name", ({  })) + "\n";
    write_file(path + ".c", sprintf("inherit \"std/room\";\n\nvoid create() {\n    set_short(\"%s\");\n    set_long(\"A newly dug room.\");\n}\n", title), 1);
    link(here, dir, path);
    link(path, home || back[dir], here);
    save_object("/data/built");
    return "/daemon/message_d"->text(back[dir] ? "builder_you_dig_and_make" : "builder_you_dig_and_make_by", ({ dir, title, home || back[dir] })) + "\n"
        + (!back[dir] && member("/daemon/command_d"->verbs(), dir) >= 0 ? "/daemon/message_d"->text("builder_way_is_command", ({ dir })) + "\n" : "");
}

string describe(string text) {
    if (!builder_of(previous_object()))
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    texts[file_name(environment(previous_object()))] = text;
    save_object("/data/built");
    return "/daemon/message_d"->text("builder_done", ({ })) + "\n";
}

// what a builder may put in a room: the admin anything in the folders of content_dirs or /wizards, others their own directory
// (and a name alone is what they made with medit or oedit)
private string stock_path(string name, string path, string kind) {
    if (path)
        path = lower_case(path);
    if (path && sizeof(regexp(({ path }), "^[a-z][a-z0-9_]{0,30}$")))
        path = (name == query_admin() ? "/daemon/config_d"->get("built_dir") || "/area/built" : "/wizards/" + name) + "/" + kind + "/" + path;
    if (!path || !sizeof(regexp(({ path }), "^/[a-z0-9_/]{1,80}$")) || strsrch(path, "//") >= 0
        || !"/daemon/config_d"->is_content(path) && strsrch(path, "/wizards/") != 0)
        return 0;
    if (name != query_admin() && strsrch(path, "/wizards/" + name + "/") != 0)
        return 0;
    return path;
}

string add_stock(string kind, string path) {
    object who = previous_object();
    string name = builder_of(who);
    string here = name ? file_name(environment(who)) : 0;
    object sample;
    if (!name)
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    path = stock_path(name, path, kind);
    if (!path)
        return "/daemon/message_d"->text("builder_give_a_path_of_your", ({ name })) + "\n";
    if (catch(sample = load_object(path)) || !sample)
        return "/daemon/message_d"->text("builder_that_file_doesn_t_load", ({ path })) + "\n";
    if (kind == "mob" && !sample->query_kind() && !living(sample))
        return "/daemon/message_d"->text("builder_that_isn_t_a_monster", ({  })) + "\n";
    if (!stock[here])
        stock[here] = ({ });
    foreach (mixed entry in stock[here])
        if (entry[1] == path)
            return "/daemon/message_d"->text("builder_it_is_already_there", ({  })) + "\n";
    if (sizeof(stock[here]) >= "/obj/rules"->tune("build_room_stock", 10))
        return "/daemon/message_d"->text("builder_a_room_holds_at_most", ({  })) + "\n";
    stock[here] += ({ ({ kind, path }) });
    save_object("/data/built");
    environment(who)->build_stock();
    return "/daemon/message_d"->text("builder_added_it_is_put_out", ({  })) + "\n";
}

string remove_stock(string path) {
    object who = previous_object();
    string name = builder_of(who);
    string here;
    mixed *left = ({ });
    if (!name)
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    here = file_name(environment(who));
    foreach (mixed entry in stock[here] || ({ }))
        if (entry[1] != stock_path(name, path, entry[0]))
            left += ({ entry });
    if (sizeof(left) == sizeof(stock[here] || ({ })))
        return "/daemon/message_d"->text("builder_that_isn_t_stocked_here", ({  })) + "\n";
    foreach (mixed entry in stock[here] - left)
        environment(who)->unbuild_stock(entry[1]);
    stock[here] = left;
    save_object("/data/built");
    return "/daemon/message_d"->text("builder_removed_it_goes_away_the", ({  })) + "\n";
}

string unlink_exit(string dir) {
    object who = previous_object();
    string name = builder_of(who);
    string here;
    if (!name)
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    here = file_name(environment(who));
    dir = dir ? "/daemon/direction_d"->full(lower_case(dir)) : "";
    dir = environment(who)->way_called(dir) || dir;
    if (!links[here] || !links[here][dir])
        return "/daemon/message_d"->text("builder_that_is_not_a_dug", ({  })) + "\n";
    map_delete(links[here], dir);
    save_object("/data/built");
    return "/daemon/message_d"->text("builder_the_way_is_closed", ({ dir })) + "\n";
}

string set_title(string text) {
    object who = previous_object();
    if (!builder_of(who))
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    if (!"/daemon/text_d"->is_name(text, 1, 40))
        return "/daemon/message_d"->text("builder_give_a_name_of_letters", ({  })) + "\n";
    titles[file_name(environment(who))] = text;
    save_object("/data/built");
    return "/daemon/message_d"->text("builder_the_room_is_now_called", ({ text })) + "\n";
}

// ---------- shops ----------
// shedit open | close | add <item path> | remove <item path> | list: the room you stand in
string shop(string arg) {
    object who = previous_object();
    string name = builder_of(who);
    string here, path, out;
    object sample;
    if (!name)
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    here = file_name(environment(who));
    arg = arg ? lower_case(arg) : 0;
    if (!arg || arg == "list") {
        if (!member(shops, here))
            return "/daemon/message_d"->text("builder_this_room_is_not_a", ({  })) + "\n";
        out = "/daemon/message_d"->text("builder_shop_stock", ({ })) + "\n";
        foreach (string item in shops[here])
            out += "  " + item + "\n";
        return sizeof(shops[here]) ? out : "/daemon/message_d"->text("builder_the_shop_is_open", ({ })) + "\n";
    }
    if (arg == "open") {
        if (member(shops, here))
            return "/daemon/message_d"->text("builder_it_is_already_a_shop", ({  })) + "\n";
        shops[here] = ({ });
        save_object("/data/built");
        return "/daemon/message_d"->text("builder_this_room_is_now_a", ({  })) + "\n";
    }
    if (arg == "close") {
        if (!member(shops, here))
            return "/daemon/message_d"->text("builder_it_is_not_a_shop", ({  })) + "\n";
        map_delete(shops, here);
        save_object("/data/built");
        return "/daemon/message_d"->text("builder_the_shop_is_closed", ({  })) + "\n";
    }
    if (sscanf(arg, "add %s", path) == 1) {
        if (!member(shops, here))
            return "/daemon/message_d"->text("builder_open_the_shop_first_shedit", ({  })) + "\n";
        path = stock_path(name, path, "item");
        if (!path)
            return "/daemon/message_d"->text("builder_give_the_path_of_an", ({ name })) + "\n";
        if (catch(sample = load_object(path)) || !sample || !sample->query_value())
            return "/daemon/message_d"->text("builder_that_doesn_t_load_or", ({  })) + "\n";
        if (member(shops[here], path) >= 0)
            return "/daemon/message_d"->text("builder_it_is_already_for_sale", ({  })) + "\n";
        if (sizeof(shops[here]) >= "/obj/rules"->tune("build_shop_goods", 20))
            return "/daemon/message_d"->text("builder_a_shop_holds_at_most", ({  })) + "\n";
        shops[here] += ({ path });
        save_object("/data/built");
        return "/daemon/message_d"->text("builder_for_sale_at_gold_the", ({ (sample->query_value()) })) + "\n";
    }
    if (sscanf(arg, "remove %s", path) == 1) {
        path = stock_path(name, path, "item");
        if (!member(shops, here) || member(shops[here], path) < 0)
            return "/daemon/message_d"->text("builder_that_isn_t_for_sale", ({  })) + "\n";
        shops[here] -= ({ path });
        save_object("/data/built");
        return "/daemon/message_d"->text("builder_removed", ({ })) + "\n";
    }
    return "/daemon/message_d"->text("builder_shedit_open_close_list", ({ })) + "\n";
}

// ---------- room behaviours ----------
// redit dark on|off | nocombat on|off | nomagic on|off | detail <word> = <text> | detail remove <word> |
// door <dir> open|closed|locked [key id] | door <dir> remove | hide <dir> = <word> | hide <dir> remove | ambient <seconds> <text> | ambient clear | info
private string clean_text(string text, int most) { return "/daemon/text_d"->safe(text, most); }

string behaviour(string arg) {
    object who = previous_object();
    string name = builder_of(who);
    string here, what, word, text, state, key, dir;
    int n, on;
    mapping b;
    if (!name)
        return "/daemon/message_d"->text("builder_you_can_t_build_here", ({  })) + "\n";
    here = file_name(environment(who));
    if (!behaviours[here])
        behaviours[here] = ([ "details": ([ ]), "doors": ([ ]), "ambient": ({ }) ]);
    b = behaviours[here];
    if (!arg || lower_case(arg) == "info") {
        string out = "/daemon/message_d"->text("builder_behaviour_of", ({ here })) + "\n";
        foreach (string flag in ({ "dark", "no_combat", "no_magic" }))
            out += "  " + flag + ": " + (b[flag] ? "on" : "off") + "\n";
        foreach (string w in sort_array(keys(b["details"]), 1))
            out += "/daemon/message_d"->text("builder_detail", ({ w, b["details"][w] })) + "\n";
        foreach (string d in sort_array(keys(b["doors"]), 1))
            out += "/daemon/message_d"->text("builder_door", ({ d, b["doors"][d][0], (b["doors"][d][1] ? "/daemon/message_d"->text("builder_key", ({ b["doors"][d][1] })) : "") })) + "\n";
        foreach (string hid in sort_array(keys(b["hidden"] || ([ ])), 1))
            out += "/daemon/message_d"->text("builder_hidden", ({ hid, b["hidden"][hid] })) + "\n";
        foreach (mixed line in b["ambient"])
            out += "/daemon/message_d"->text("builder_every_s", ({ line[0], line[1] })) + "\n";
        return out;
    }
    if (sscanf(arg, "%s %s", what, text) != 2)
        what = arg;
    what = lower_case(what);
    if (text && member(({ "dark", "nocombat", "nomagic", "door" }), what) >= 0)
        text = lower_case(text);
    switch (what) {
    case "dark": case "nocombat": case "nomagic":
        if (text != "on" && text != "off")
            return "/daemon/message_d"->text("builder_redit_on_off", ({ what })) + "\n";
        what = what == "nocombat" ? "no_combat" : what == "nomagic" ? "no_magic" : "dark";
        b[what] = text == "on";
        environment(who)->set_prop(what, b[what]);
        break;
    case "detail":
        if (text && sscanf(lower_case(text), "remove %s", word) == 1) {
            map_delete(b["details"], lower_case(word));
            environment(who)->remove_detail(word);
            break;
        }
        if (sscanf(text, "%s = %s", word, text) != 2 || word == "" || text == "")
            return "/daemon/message_d"->text("builder_detail_word_what_you_see", ({  })) + "\n";
        if (sizeof(b["details"]) >= "/obj/rules"->tune("build_room_details", 12))
            return "/daemon/message_d"->text("builder_at_most_details_in_a", ({  })) + "\n";
        b["details"][lower_case(clean_text(word, 24))] = clean_text(text, 300);
        break;
    case "door":
        // (a way may have more words than one)
        foreach (string way in keys(environment(who)->query_exits()))
            if (strsrch(text || "", lower_case(way) + " ") == 0 && strlen(way) > strlen(dir || ""))
                dir = way;
        if (dir) {
            text = text[strlen(dir) + 1..];
            if (text == "remove") {
                map_delete(b["doors"], dir);
                environment(who)->remove_door(dir);
                break;
            }
            if (sscanf(text, "%s %s", state, key) != 2) {
                state = text;
                key = 0;
            }
        } else if (sscanf(text, "%s remove", dir) == 1) {
            map_delete(b["doors"], dir);
            environment(who)->remove_door(dir);
            break;
        } else if (sscanf(text, "%s %s %s", dir, state, key) != 3) {
            if (sscanf(text, "%s %s", dir, state) != 2)
                return "/daemon/message_d"->text("builder_door_direction_open_closed", ({ })) + "\n";
            key = 0;
        }
        if (member(({ "open", "closed", "locked" }), state) < 0 || !environment(who)->query_exit(dir))
            return "/daemon/message_d"->text("builder_that_needs_an_exit_that", ({  })) + "\n";
        if (state == "locked" && !key)
            return "/daemon/message_d"->text("builder_a_locked_door_needs_a", ({ dir })) + "\n";
        b["doors"][dir] = ({ state, key ? clean_text(key, 24) : 0 });
        break;
    case "hide": {
        // "crack = panel": looking at the panel shows it; the word may be left out, then a wizard's code has to
        string way = text || "", words = 0;
        sscanf(text || "", "%s = %s", way, words);
        if (sscanf(way, "%s remove", way) == 1) {
            way = environment(who)->way_called(way) || way;
            if (b["hidden"])
                m_delete(b["hidden"], way);
            environment(who)->show_exit(way);
            break;
        }
        way = environment(who)->way_called(way);
        if (!way || !words)
            return "/daemon/message_d"->text("builder_hide", ({ })) + "\n";
        if (!b["hidden"])
            b["hidden"] = ([ ]);
        b["hidden"][way] = clean_text(words, 60);
        break;
    }
    case "ambient":
        if (text && lower_case(text) == "clear") {
            foreach (mixed line in b["ambient"])
                environment(who)->remove_ambient(line[1]);
            b["ambient"] = ({ });
            break;
        }
        if (sscanf(text, "%d %s", n, text) != 2 || n < 30 || n > 3600)
            return "/daemon/message_d"->text("builder_ambient_seconds_what_happens_it", ({  })) + "\n";
        if (sizeof(b["ambient"]) >= "/obj/rules"->tune("build_room_ambient", 6))
            return "/daemon/message_d"->text("builder_at_most_ambient_lines_in", ({  })) + "\n";
        b["ambient"] += ({ ({ n, clean_text(text, 200) }) });
        environment(who)->add_ambient(n, clean_text(text, 200));
        break;
    default:
        return "/daemon/message_d"->text("builder_redit_dark_nocombat_nomagic", ({ })) + "\n";
    }
    save_object("/data/built");
    environment(who)->apply_built();
    return "/daemon/message_d"->text("builder_done_anything_you_switched_off", ({  })) + "\n";
}
