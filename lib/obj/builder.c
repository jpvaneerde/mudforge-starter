// Remembers what wizards have dug and described. The admin may build anywhere,
// other wizards only from rooms in their own directory.
mapping links = ([ ]);
mapping texts = ([ ]);
mapping stock = ([ ]);      // room path : ({ ({ "mob" or "item", path }) })
mapping titles = ([ ]);     // room path : its new name
mapping shops = ([ ]);      // room path : ({ item paths }): rooms a wizard made into shops
mapping behaviours = ([ ]); // room path : ([ "dark": 0|1, "no_combat": ..., "no_magic": ..., "details": ([ word : text ]), "doors": ([ dir : ({ state, key }) ]), "ambient": ({ ({ seconds, text }) }) ])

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

string dig(string dir, string title) {
    mapping back = ([ "north": "south", "south": "north", "east": "west", "west": "east", "up": "down", "down": "up" ]);
    object who = previous_object();
    string name = builder_of(who);
    string here, folder, path;
    if (!name)
        return "You can't build here.\n";
    if (!back[dir])
        return "Dig north, south, east, west, up or down.\n";
    if (!title || !sizeof(regexp(({ title }), "^[A-Za-z][A-Za-z '-]{0,39}$")))
        return "Give the room a name of letters and spaces, at most 40.\n";
    if (environment(who)->query_exit(dir))
        return "There is already an exit that way.\n";
    here = file_name(environment(who));
    folder = name == query_admin() ? "/room/built" : "/wizards/" + name + "/rooms";
    catch(mkdir(folder));
    path = folder + "/" + lower_case(replace_string(replace_string(title, " ", "_"), "'", ""));
    if (read_file(path + ".c"))
        return "A room with that name already exists.\n";
    write_file(path + ".c", sprintf("inherit \"std/room\";\n\nvoid create() {\n    set_short(\"%s\");\n    set_long(\"A newly dug room.\");\n}\n", title), 1);
    link(here, dir, path);
    link(path, back[dir], here);
    save_object("/data/built");
    return "You dig " + dir + " and make " + title + ".\n";
}

string describe(string text) {
    if (!builder_of(previous_object()))
        return "You can't build here.\n";
    texts[file_name(environment(previous_object()))] = text;
    save_object("/data/built");
    return "Done.\n";
}

// what a builder may put in a room: the admin anything under /area or /wizards, others their own directory
private string stock_path(string name, string path) {
    if (!path || !sizeof(regexp(({ path }), "^/(area|wizards)/[a-z0-9_/]{1,80}$")) || strsrch(path, "//") >= 0)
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
        return "You can't build here.\n";
    path = stock_path(name, path);
    if (!path)
        return "Give a path of your own, such as /wizards/" + name + "/mob/rat\n";
    if (catch(sample = load_object(path)) || !sample)
        return "That file doesn't load. Check it with 'update " + path + "'.\n";
    if (kind == "mob" && !sample->query_kind() && !living(sample))
        return "That isn't a monster.\n";
    if (!stock[here])
        stock[here] = ({ });
    foreach (mixed entry in stock[here])
        if (entry[1] == path)
            return "It is already there.\n";
    if (sizeof(stock[here]) >= 10)
        return "A room holds at most 10 of these.\n";
    stock[here] += ({ ({ kind, path }) });
    save_object("/data/built");
    environment(who)->build_stock();
    return "Added. It is put out whenever the room loads.\n";
}

string remove_stock(string path) {
    object who = previous_object();
    string name = builder_of(who);
    string here;
    mixed *left = ({ });
    if (!name)
        return "You can't build here.\n";
    here = file_name(environment(who));
    foreach (mixed entry in stock[here] || ({ }))
        if (entry[1] != path)
            left += ({ entry });
    if (sizeof(left) == sizeof(stock[here] || ({ })))
        return "That isn't stocked here.\n";
    stock[here] = left;
    save_object("/data/built");
    return "Removed. It goes away the next time the room loads.\n";
}

string unlink_exit(string dir) {
    object who = previous_object();
    string name = builder_of(who);
    string here;
    if (!name)
        return "You can't build here.\n";
    here = file_name(environment(who));
    if (!links[here] || !links[here][dir])
        return "That is not a dug exit. Only exits made with 'dig' can be removed.\n";
    map_delete(links[here], dir);
    save_object("/data/built");
    return "The way " + dir + " is closed.\n";
}

string set_title(string text) {
    object who = previous_object();
    if (!builder_of(who))
        return "You can't build here.\n";
    if (!text || !sizeof(regexp(({ text }), "^[A-Za-z][A-Za-z '-]{0,39}$")))
        return "Give a name of letters and spaces, at most 40.\n";
    titles[file_name(environment(who))] = text;
    save_object("/data/built");
    return "The room is now called " + text + ".\n";
}

// ---------- shops ----------
// shedit open | close | add <item path> | remove <item path> | list: the room you stand in
string shop(string arg) {
    object who = previous_object();
    string name = builder_of(who);
    string here, path, out;
    object sample;
    if (!name)
        return "You can't build here.\n";
    here = file_name(environment(who));
    if (!arg || arg == "list") {
        if (!member(shops, here))
            return "This room is not a shop. 'shedit open' makes it one.\n";
        out = "Shop stock:\n";
        foreach (string item in shops[here])
            out += "  " + item + "\n";
        return sizeof(shops[here]) ? out : "The shop is open but has nothing to sell. 'shedit add <item path>'\n";
    }
    if (arg == "open") {
        if (member(shops, here))
            return "It is already a shop.\n";
        shops[here] = ({ });
        save_object("/data/built");
        return "This room is now a shop. 'shedit add <item path>' stocks it; players use 'list' and 'buy'.\n";
    }
    if (arg == "close") {
        if (!member(shops, here))
            return "It is not a shop.\n";
        map_delete(shops, here);
        save_object("/data/built");
        return "The shop is closed.\n";
    }
    if (sscanf(arg, "add %s", path) == 1) {
        if (!member(shops, here))
            return "Open the shop first: shedit open\n";
        path = stock_path(name, path);
        if (!path)
            return "Give the path of an item of yours, such as /wizards/" + name + "/item/sword\n";
        if (catch(sample = load_object(path)) || !sample || !sample->query_value())
            return "That doesn't load, or it has no value so it can't be sold.\n";
        if (member(shops[here], path) >= 0)
            return "It is already for sale.\n";
        if (sizeof(shops[here]) >= 20)
            return "A shop holds at most 20 kinds of goods.\n";
        shops[here] += ({ path });
        save_object("/data/built");
        return "For sale at " + (sample->query_value()) + " gold (the village's standing may change that).\n";
    }
    if (sscanf(arg, "remove %s", path) == 1) {
        if (!member(shops, here) || member(shops[here], path) < 0)
            return "That isn't for sale here.\n";
        shops[here] -= ({ path });
        save_object("/data/built");
        return "Removed.\n";
    }
    return "shedit open | close | list | add <item path> | remove <item path>\n";
}

// ---------- room behaviours ----------
// redit dark on|off | nocombat on|off | nomagic on|off | detail <word> = <text> | detail remove <word> |
// door <dir> open|closed|locked [key id] | door <dir> remove | ambient <seconds> <text> | ambient clear | info
private string clean_text(string text, int most) {
    string out = "";
    int i;
    for (i = 0; i < strlen(text) && strlen(out) < most; i++)
        if (text[i] >= 32 && text[i] < 127 && text[i] != 92)
            out += text[i..i];
    return out;
}

string behaviour(string arg) {
    object who = previous_object();
    string name = builder_of(who);
    string here, what, word, text, state, key, dir;
    int n, on;
    mapping b;
    if (!name)
        return "You can't build here.\n";
    here = file_name(environment(who));
    if (!behaviours[here])
        behaviours[here] = ([ "details": ([ ]), "doors": ([ ]), "ambient": ({ }) ]);
    b = behaviours[here];
    if (!arg || arg == "info") {
        string out = "Behaviour of " + here + ":\n";
        foreach (string flag in ({ "dark", "no_combat", "no_magic" }))
            out += "  " + flag + ": " + (b[flag] ? "on" : "off") + "\n";
        foreach (string w in sort_array(keys(b["details"]), 1))
            out += "  detail " + w + ": " + b["details"][w] + "\n";
        foreach (string d in sort_array(keys(b["doors"]), 1))
            out += "  door " + d + ": " + b["doors"][d][0] + (b["doors"][d][1] ? " (key '" + b["doors"][d][1] + "')" : "") + "\n";
        foreach (mixed line in b["ambient"])
            out += "  every ~" + line[0] + "s: " + line[1] + "\n";
        return out;
    }
    if (sscanf(arg, "%s %s", what, text) != 2)
        what = arg;
    switch (what) {
    case "dark": case "nocombat": case "nomagic":
        if (text != "on" && text != "off")
            return "redit " + what + " on|off\n";
        b[what == "nocombat" ? "no_combat" : what == "nomagic" ? "no_magic" : "dark"] = text == "on";
        break;
    case "detail":
        if (sscanf(text, "remove %s", word) == 1) {
            map_delete(b["details"], lower_case(word));
            break;
        }
        if (sscanf(text, "%s = %s", word, text) != 2 || word == "" || text == "")
            return "detail <word> = <what you see>\n";
        if (sizeof(b["details"]) >= 12)
            return "At most 12 details in a room.\n";
        b["details"][lower_case(clean_text(word, 24))] = clean_text(text, 300);
        break;
    case "door":
        if (sscanf(text, "%s remove", dir) == 1) {
            map_delete(b["doors"], dir);
            break;
        }
        if (sscanf(text, "%s %s %s", dir, state, key) != 3) {
            if (sscanf(text, "%s %s", dir, state) != 2)
                return "door <direction> open|closed|locked [key id] | door <direction> remove\n";
            key = 0;
        }
        if (member(({ "open", "closed", "locked" }), state) < 0 || !environment(who)->query_exit(dir))
            return "That needs an exit that way and a state of open, closed or locked.\n";
        if (state == "locked" && !key)
            return "A locked door needs a key id: door " + dir + " locked iron key\n";
        b["doors"][dir] = ({ state, key ? clean_text(key, 24) : 0 });
        break;
    case "ambient":
        if (text == "clear") {
            b["ambient"] = ({ });
            break;
        }
        if (sscanf(text, "%d %s", n, text) != 2 || n < 30 || n > 3600)
            return "ambient <seconds 30-3600> <what happens>   (it happens now and then, about that often)\n";
        if (sizeof(b["ambient"]) >= 6)
            return "At most 6 ambient lines in a room.\n";
        b["ambient"] += ({ ({ n, clean_text(text, 200) }) });
        break;
    default:
        return "redit dark|nocombat|nomagic on|off | detail | door | ambient | info\n";
    }
    save_object("/data/built");
    environment(who)->apply_built();
    return "Done. Anything you switched off shows once the room reloads ('update' it).\n";
}
