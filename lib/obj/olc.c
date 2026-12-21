// Online editors for monsters (medit) and items (oedit).
//
// A wizard's work goes to /wizards/<name>/mob/<id>.c and /wizards/<name>/item/<id>.c; the administrator's
// to /area/built/mob and /area/built/item, which are the game's own. Each edit writes the whole file again
// from what the editor knows and reloads it, so 'addmob' and 'additem' can stock a room with it at once.
// The description of each thing is kept in the record store; text is cleaned before it goes into a file,
// so nothing typed can become code. A file changed by hand is no longer the editor's: copy it first.

mapping specs = ([ ]);      // file path : ([ field : value ])

void create() { specs = store_load("olc.specs"); }

// the damage types and armour slots are the game's own (damage_types.txt, body.txt)
private string *types() { return "/daemon/class_d"->query_damage_types(); }
private string *slots() { return "/daemon/body_d"->query_slots(); }

// the caller, when it is a wizard's own player object
private string editor() {
    object who = previous_object();
    if (!objectp(who) || strsrch(file_name(who), "/obj/player#") != 0 || !who->is_wizard())
        return 0;
    return who->query_name();
}

private string folder(string name, string kind) {
    return name == query_admin() ? ("/daemon/config_d"->get("built_dir") || "/area/built") + "/" + kind : "/wizards/" + name + "/" + kind;
}

// text safe to put between quotes in LPC: printable, no quotes or backslashes, at most `most` long
private string clean(string text, int most) {
    string out = "";
    int i;
    if (!text)
        return "";
    for (i = 0; i < strlen(text) && strlen(out) < most; i++) {
        int c = text[i];
        if (c == 34)        // a double quote
            out += "'";
        else if (c >= 32 && c != 92 && c < 127)     // printable, not a backslash
            out += text[i..i];
    }
    return out;
}

private int good_id(string id) { return stringp(id) && sizeof(regexp(({ id }), "^[a-z][a-z0-9_]{0,30}$")); }
private int good_path(string p) { return stringp(p) && sizeof(regexp(({ p }), "^/(area|wizards)/[a-z0-9_/]{1,80}$")) && strsrch(p, "//") < 0; }
private string q(string s) { return "\"" + s + "\""; }
private string a_or_an(string id) {
    string words = replace_string(id, "_", " ");
    return (member(({ 'a', 'e', 'i', 'o', 'u' }), words[0]) >= 0 ? "an " : "a ") + words;
}

// ---------- writing the files ----------

private string mob_file(mapping s) {
    string out = "// Made with medit. medit writes this whole file again on every change.\ninherit \"std/foe\";\n\nvoid create() {\n    ::create();\n";
    out += sprintf("    setup(%s, %s, %d);\n", q(s["short"]), q(s["ids"][0]), s["level"]);
    out += "    set_ids(({ " + implode(map_array(s["ids"], (: q($1) :)), ", ") + " }));\n";
    if (s["long"] != "")
        out += "    set_long(" + q(s["long"]) + ");\n";
    if (s["class"] != "")
        out += "    train(" + q(s["class"]) + ");\n";
    if (s["aggressive"])
        out += "    aggressive = 1;\n";
    if (s["flee"])
        out += sprintf("    flee_below = %d;\n", s["flee"]);
    if (s["wander"]) {
        out += sprintf("    wander_every = %d;\n", s["wander"]);
        out += "    roam = ({ " + implode(map_array(s["roam"], (: q($1) :)), ", ") + " });\n";
    }
    if (s["pack"] != "")
        out += "    pack = " + q(s["pack"]) + ";\n";
    if (s["xp"])
        out += sprintf("    xp_value = %d;\n", s["xp"]);
    if (s["gold"] >= 0)
        out += sprintf("    gold_value = %d;\n", s["gold"]);
    if (sizeof(s["loot"])) {
        string *parts = ({ });
        foreach (string path in sort_array(keys(s["loot"]), 1))
            parts += ({ q(path) + ": " + s["loot"][path] });
        out += "    loot = ([ " + implode(parts, ", ") + " ]);\n";
    }
    if (s["weapon"] != "")
        out += "    arm(" + q(s["weapon"]) + ");\n";
    foreach (string t in sort_array(keys(s["resist"]), 1))
        out += sprintf("    set_resist(%s, %d);\n", q(t), s["resist"][t]);
    if (mapp(s["mods"]))
        foreach (string field in sort_array(keys(s["mods"]), 1))
            out += "    set_mod(" + q(field) + ", " + (stringp(s["mods"][field]) ? q(s["mods"][field]) : "" + s["mods"][field]) + ");\n";
    if (s["quest"])
        out += "    set_quest(" + q(s["quest"]) + ");\n";
    foreach (string words in sort_array(keys(s["topics"]), 1))
        out += "    add_topic(" + q(words) + ", " + q(s["topics"][words]) + ");\n";
    return out + "}\n";
}

private string item_file(mapping s) {
    string base = ([ "weapon": "std/weapon", "armour": "std/armour", "potion": "std/potion", "container": "std/container", "item": "std/object" ])[s["type"]];
    string out = "// Made with oedit. oedit writes this whole file again on every change.\ninherit " + q(base) + ";\n\nvoid create() {\n";
    out += "    set_short(" + q(s["short"]) + ");\n";
    out += "    set_ids(({ " + implode(map_array(s["ids"], (: q($1) :)), ", ") + " }));\n";
    if (s["long"] != "")
        out += "    set_long(" + q(s["long"]) + ");\n";
    out += sprintf("    value = %d;\n", s["value"]);
    switch (s["type"]) {
    case "weapon":
        out += sprintf("    set_damage(%d);\n    set_hands(%d);\n", s["damage"], s["hands"]);
        if (s["damage_type"])
            out += sprintf("    set_damage_type(%s);\n", q(s["damage_type"]));
        break;
    case "armour":
        out += sprintf("    slot = %s;\n    points = %d;\n", q(s["slot"]), s["armour"]);
        foreach (string t in sort_array(keys(s["resist"]), 1))
            out += sprintf("    set_resist(%s, %d);\n", q(t), s["resist"][t]);
        break;
    case "potion":
        out += sprintf("    set_potion(%d, %d);\n", s["heal"], s["mana"]);
        break;
    case "container":
        out += sprintf("    set_capacity(%d);\n", s["capacity"]);
        break;
    }
    return out + "}\n";
}

// writes the file again and reloads it; an error message, or 0
private string rewrite(string path) {
    mapping s = specs[path];
    mixed err;
    string *parts = explode(path, "/") - ({ "" });
    string dir = "";
    int i;
    // every folder on the way, for a wizard whose folder has never been made
    for (i = 0; i < sizeof(parts) - 1; i++) {
        dir += "/" + parts[i];
        catch(mkdir(dir));
    }
    write_file(path + ".c", s["kind"] == "mob" ? mob_file(s) : item_file(s), 1);
    store_sync("olc.specs", specs, ({ path }));
    // compiled again from the new file (a plain reload would reuse the old program)
    err = catch(update(path));
    return err ? "The file was written but does not load: " + err + "\n" : 0;
}

// ---------- showing ----------

private string show(string path) {
    mapping s = specs[path];
    string out = path + "  (" + (s["kind"] == "mob" ? "monster" : s["type"]) + ")\n";
    foreach (string k in sort_array(keys(s), 1)) {
        mixed v = s[k];
        if (k == "kind")
            continue;
        if (mapp(v)) {
            string *parts = ({ });
            foreach (mixed key in sort_array(keys(v), 1))
                parts += ({ key + " " + v[key] });
            v = sizeof(parts) ? implode(parts, ", ") : "-";
        }
        else if (pointerp(v))
            v = sizeof(v) ? implode(v, ", ") : "-";
        out += sprintf("  %-11s %s\n", k, v == "" ? "-" : "" + v);
    }
    return out;
}

private string list(string name, string kind) {
    string mine = folder(name, kind) + "/";
    string out = "";
    foreach (string path in sort_array(keys(specs), 1))
        if (strsrch(path, mine) == 0)
            out += "  " + path[strlen(mine)..] + "  " + specs[path]["short"] + "\n";
    return out == "" ? "Nothing made yet. Start with: " + (kind == "mob" ? "medit new <id>" : "oedit new <id> weapon|armour|potion|container|item") + "\n" : out;
}

// ---------- the editors ----------

string medit(string arg) {
    string name = editor();
    string id, field, value, path, err;
    mapping s;
    int n;
    if (!name)
        return 0;
    if (!arg || arg == "" || arg == "list")
        return list(name, "mob") + "medit new <id> | medit <id> | medit <id> <field> <value> | medit delete <id>\n" +
            "Fields: short, long, ids, level, class, quest <id>, aggressive, flee, wander, roam here|clear, pack, xp, gold, loot <path> <percent>,\n" +
            "        loot remove <path>, weapon <path>|none, resist <type> <percent>, topic <words> = <reply>, topic remove <words>,\n" +
            "        mod level|hp|damage|xp|gold <number or formula>|none   (formula names: level plevel pxp players maxlevel; see 'help modifiers')\n";
    if (sscanf(arg, "new %s", id) == 1 || sscanf(arg, "delete %s", id) == 1) {
        if (!good_id(id))
            return "/daemon/message_d"->text("olc_an_id_is_lower_case", ({  })) + "\n";
        path = folder(name, "mob") + "/" + id;
        if (strsrch(arg, "delete") == 0) {
            if (!specs[path])
                return "/daemon/message_d"->text("olc_there_is_no", ({ id })) + "\n";
            m_delete(specs, path);
            store_sync("olc.specs", specs, ({ path }));
            "/daemon/mod_d"->audit(name, "medit delete", path);
            return "/daemon/message_d"->text("olc_forgotten_the_file_c_stays", ({ path })) + "\n";
        }
        if (specs[path] || read_file(path + ".c"))
            return "/daemon/message_d"->text("olc_that_already_exists_medit", ({ id })) + "\n";
        specs[path] = ([ "kind": "mob", "short": a_or_an(id), "ids": ({ replace_string(id, "_", " "), explode(id, "_")[<1] }),
            "long": "", "level": 1, "class": "", "aggressive": 0, "flee": 0, "wander": 0, "roam": ({ }), "pack": "", "xp": 0, "gold": -1,
            "loot": ([ ]), "weapon": "", "resist": ([ ]), "mods": ([ ]), "topics": ([ ]) ]);
        err = rewrite(path);
        return (err || "Made " + path + ". 'addmob " + path + "' puts one in this room.\n") + show(path);
    }
    if (sscanf(arg, "%s %s %s", id, field, value) != 3) {
        if (sscanf(arg, "%s %s", id, field) == 2)
            value = "";
        else
            id = arg;
    }
    path = folder(name, "mob") + "/" + id;
    s = good_id(id) ? specs[path] : 0;
    if (!s)
        return "/daemon/message_d"->text("olc_there_is_no_monster_medit", ({ id })) + "\n";
    if (!field)
        return show(path);
    switch (field) {
    case "short": case "long": case "pack":
        s[field] = clean(value, field == "long" ? 600 : 60);
        break;
    case "ids":
        s["ids"] = filter_array(map_array(explode(value, ","), (: lower_case(clean(trim($1), 30)) :)), (: $1 != "" :));
        if (!sizeof(s["ids"]))
            return "/daemon/message_d"->text("olc_give_one_or_more_words", ({  })) + "\n";
        break;
    case "level": case "flee": case "wander": case "xp": case "gold":
        if (sscanf(value, "%d", n) != 1)
            return "/daemon/message_d"->text("olc_that_needs_a_number", ({  })) + "\n";
        if (field == "level" && (n < 1 || n > 30) || field == "flee" && (n < 0 || n > 90)
            || field == "wander" && n != 0 && (n < 10 || n > 3600) || (field == "xp" || field == "gold") && (n < 0 || n > 100000))
            return "/daemon/message_d"->text("olc_that_number_is_out_of", ({  })) + "\n";
        s[field] = n;
        break;
    case "class":
        value = value == "none" ? value : "/std/skills"->class_id(value);
        if (member("/daemon/class_d"->query_class_ids() + ({ "none" }), value) < 0)
            return "class guardian|duelist|rogue|mage|healer|seer|ranger|bard|none\n";
        s["class"] = value == "none" ? "" : value;
        break;
    case "quest":
        if (value == "none")
            s["quest"] = "";
        else if (good_id(value))
            s["quest"] = value;
        else
            return "quest <quest id> | quest none (the quest comes from 'qedit')\n";
        break;
    case "aggressive":
        s["aggressive"] = value == "on" || value == "1" || value == "yes";
        break;
    case "roam":
        if (value == "clear")
            s["roam"] = ({ });
        else if (value == "here") {
            string here = file_name(environment(previous_object()));
            if (strsrch(here, "#") >= 0 || member(s["roam"], here) >= 0 || sizeof(s["roam"]) >= 20)
                return "/daemon/message_d"->text("olc_this_room_can_t_be", ({  })) + "\n";
            s["roam"] += ({ here });
        } else
            return "roam here | roam clear\n";
        break;
    case "loot": {
        string lp;
        if (sscanf(value, "remove %s", lp) == 1) {
            m_delete(s["loot"], lp);
            break;
        }
        if (sscanf(value, "%s %d", lp, n) != 2 || !good_path(lp) || n < 1 || n > 100)
            return "/daemon/message_d"->text("olc_loot_item_path_percent_or", ({  })) + "\n";
        if (name != query_admin() && strsrch(lp, "/wizards/" + name + "/") != 0 && strsrch(lp, "/area/") != 0)
            return "/daemon/message_d"->text("olc_that_item_path_isn_t", ({  })) + "\n";
        if (sizeof(s["loot"]) >= 8)
            return "/daemon/message_d"->text("olc_at_most_kinds_of_loot", ({  })) + "\n";
        s["loot"][lp] = n;
        break;
    }
    case "weapon":
        if (value == "none")
            s["weapon"] = "";
        else if (good_path(value))
            s["weapon"] = value;
        else
            return "weapon <item path> | weapon none\n";
        break;
    case "resist": {
        string t;
        if (sscanf(value, "%s %d", t, n) != 2 || member(types(), t) < 0 || n < -100 || n > 100)
            return "/daemon/message_d"->text("olc_resist_to", ({ implode(types(), "|") })) + "\n";
        if (n)
            s["resist"][t] = n;
        else
            m_delete(s["resist"], t);
        break;
    }
    case "mod": {
        string what, how, problem;
        if (sscanf(value, "%s %s", what, how) != 2 || member(({ "level", "hp", "damage", "xp", "gold" }), what) < 0)
            return "mod level|hp|damage|xp|gold <number, formula or none>\n";
        if (!mapp(s["mods"]))
            s["mods"] = ([ ]);
        if (how == "none") {
            m_delete(s["mods"], what);
            break;
        }
        if (sscanf(how, "%d", n) == 1 && "" + n == how) {
            if (what == "level" ? (n < -50 || n > 50) : (n < 0 || n > 1000))
                return "/daemon/message_d"->text("olc_that_number_is_out_of2", ({  })) + "\n";
            s["mods"][what] = n;
            break;
        }
        how = clean(how, 160);
        problem = "/daemon/formula_d"->check(how, ({ "level", "plevel", "pxp", "players", "maxlevel" }));
        if (problem != "")
            return "/daemon/message_d"->text("olc_that_formula_does_not_work", ({ problem })) + "\n";
        s["mods"][what] = how;
        break;
    }
    case "topic": {
        string words, reply;
        if (sscanf(value, "remove %s", words) == 1) {
            m_delete(s["topics"], words);
            break;
        }
        if (sscanf(value, "%s = %s", words, reply) != 2 || words == "" || reply == "")
            return "/daemon/message_d"->text("olc_topic_words_what_it_says", ({  })) + "\n";
        if (sizeof(s["topics"]) >= 20)
            return "/daemon/message_d"->text("olc_at_most_topics", ({  })) + "\n";
        s["topics"][lower_case(clean(words, 40))] = clean(reply, 300);
        break;
    }
    default:
        return "/daemon/message_d"->text("olc_no_such_field_medit_lists", ({  })) + "\n";
    }
    err = rewrite(path);
    "/daemon/mod_d"->audit(name, "medit", path + " " + field);
    return err || "Done.\n";
}

string oedit(string arg) {
    string name = editor();
    string id, field, value, path, type, err;
    mapping s;
    int n;
    if (!name)
        return 0;
    if (!arg || arg == "" || arg == "list")
        return list(name, "item") + "oedit new <id> weapon|armour|potion|container|item | oedit <id> | oedit <id> <field> <value> | oedit delete <id>\n" +
            "Fields: short, long, ids, value; weapon: damage, hands, damage_type; armour: slot, armour, resist <type> <percent>;\n" +
            "        potion: heal, mana; container: capacity\n";
    if (sscanf(arg, "new %s %s", id, type) == 2 || sscanf(arg, "delete %s", id) == 1) {
        if (!good_id(id))
            return "/daemon/message_d"->text("olc_an_id_is_lower_case2", ({  })) + "\n";
        path = folder(name, "item") + "/" + id;
        if (strsrch(arg, "delete") == 0) {
            if (!specs[path])
                return "/daemon/message_d"->text("olc_there_is_no2", ({ id })) + "\n";
            m_delete(specs, path);
            store_sync("olc.specs", specs, ({ path }));
            "/daemon/mod_d"->audit(name, "oedit delete", path);
            return "/daemon/message_d"->text("olc_forgotten_the_file_c_stays2", ({ path })) + "\n";
        }
        if (member(({ "weapon", "armour", "potion", "container", "item" }), type) < 0)
            return "oedit new <id> weapon|armour|potion|container|item\n";
        if (specs[path] || read_file(path + ".c"))
            return "/daemon/message_d"->text("olc_that_already_exists_oedit", ({ id })) + "\n";
        specs[path] = ([ "kind": "item", "type": type, "short": a_or_an(id),
            "ids": ({ replace_string(id, "_", " "), explode(id, "_")[<1] }), "long": "", "value": 10 ]);
        switch (type) {
        case "weapon": specs[path] += ([ "damage": 4, "hands": 1 ]); break;
        case "armour": specs[path] += ([ "slot": member(slots(), "body") >= 0 ? "body" : slots()[0], "armour": 1, "resist": ([ ]) ]); break;
        case "potion": specs[path] += ([ "heal": 20, "mana": 0 ]); break;
        case "container": specs[path] += ([ "capacity": 5 ]); break;
        }
        err = rewrite(path);
        return (err || "Made " + path + ". 'additem " + path + "' puts one in this room.\n") + show(path);
    }
    if (sscanf(arg, "%s %s %s", id, field, value) != 3) {
        if (sscanf(arg, "%s %s", id, field) == 2)
            value = "";
        else
            id = arg;
    }
    path = folder(name, "item") + "/" + id;
    s = good_id(id) ? specs[path] : 0;
    if (!s)
        return "/daemon/message_d"->text("olc_there_is_no_item_oedit", ({ id })) + "\n";
    if (!field)
        return show(path);
    if (field != "damage_type" && (member(keys(s), field) < 0 || field == "kind" || field == "type"))
        return "/daemon/message_d"->text("olc_a_has_no_oedit_shows", ({ s["type"], field, id })) + "\n";
    switch (field) {
    case "short": case "long":
        s[field] = clean(value, field == "long" ? 600 : 60);
        break;
    case "ids":
        s["ids"] = filter_array(map_array(explode(value, ","), (: lower_case(clean(trim($1), 30)) :)), (: $1 != "" :));
        if (!sizeof(s["ids"]))
            return "/daemon/message_d"->text("olc_give_one_or_more_words", ({  })) + "\n";
        break;
    case "damage_type":
        if (s["type"] != "weapon" || member(types(), value) < 0)
            return "weapons only: damage_type " + implode(types(), "|") + "\n";
        s["damage_type"] = value;
        break;
    case "slot":
        if (member(slots(), value) < 0)
            return "slot " + implode(slots(), "|") + "\n";
        s["slot"] = value;
        break;
    case "resist": {
        string t;
        if (s["type"] != "armour")
            return "/daemon/message_d"->text("olc_only_armour_resists", ({  })) + "\n";
        if (sscanf(value, "%s %d", t, n) != 2 || member(types(), t) < 0 || n < -50 || n > 50)
            return "/daemon/message_d"->text("olc_resist_to2", ({ implode(types(), "|") })) + "\n";
        if (n)
            s["resist"][t] = n;
        else
            m_delete(s["resist"], t);
        break;
    }
    default:
        if (sscanf(value, "%d", n) != 1)
            return "/daemon/message_d"->text("olc_that_needs_a_number", ({  })) + "\n";
        if (field == "value" && (n < 0 || n > "/obj/rules"->days(30)) || field == "damage" && (n < 1 || n > 60)
            || field == "hands" && (n < 1 || n > "/daemon/body_d"->query_hands()) || field == "armour" && (n < 0 || n > 20)
            || (field == "heal" || field == "mana") && (n < 0 || n > 500) || field == "capacity" && (n < 1 || n > 20))
            return "/daemon/message_d"->text("olc_that_number_is_out_of", ({  })) + "\n";
        s[field] = n;
    }
    err = rewrite(path);
    "/daemon/mod_d"->audit(name, "oedit", path + " " + field);
    return err || "Done.\n";
}
