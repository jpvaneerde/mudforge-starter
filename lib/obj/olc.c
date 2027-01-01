// Online editors for monsters (medit) and items (oedit).
//
// A wizard's work goes to /wizards/<name>/mob/<id>.c and /wizards/<name>/item/<id>.c; the administrator's
// to /area/built/mob and /area/built/item, which are the game's own. Each edit writes the whole file again
// from what the editor knows and reloads it, so 'addmob' and 'additem' can stock a room with it at once.
// The description of each thing is kept in the record store; text is cleaned before it goes into a file,
// so nothing typed can become code. A file changed by hand is no longer the editor's: copy it first.

mapping specs = ([ ]);      // file path : ([ field : value ])

// what oedit can make, from /etc/item_kinds.txt and /etc/item_fields.txt
nosave mapping kinds = ([ ]);       // kind : the file it inherits
nosave string *kind_order = ({ });
nosave mapping fields = ([ ]);      // kind : ({ ({ field, type, start, least, most, line }) ... })

void create() {
    specs = store_load("olc.specs");
    foreach (string *f in "/daemon/data_d"->table("/etc/item_kinds.txt")) {
        kinds[f[0]] = f[1];
        kind_order += ({ f[0] });
        fields[f[0]] = ({ });
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/item_fields.txt"))
        if (fields[f[0]])
            fields[f[0]] += ({ ({ f[1], f[2], sizeof(f) > 3 ? f[3] : "", sizeof(f) > 4 ? to_int(f[4]) : 0, sizeof(f) > 5 ? f[5] : "", sizeof(f) > 6 ? f[6] : "" }) });
}

private mixed *field_of(string kind, string name) {
    foreach (mixed *f in fields[kind] || ({ }))
        if (f[0] == name)
            return f;
    return 0;
}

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
private string clean(string text, int most) { return "/daemon/text_d"->safe(text, most); }

private int good_id(string id) { return stringp(id) && sizeof(regexp(({ id }), "^[a-z][a-z0-9_]{0,30}$")); }
private int good_path(string p) { return stringp(p) && sizeof(regexp(({ p }), "^/[a-z0-9_/]{1,80}$")) && ("/daemon/config_d"->is_content(p) || strsrch(p, "/wizards/") == 0) && strsrch(p, "//") < 0; }
private string q(string s) { return "\"" + s + "\""; }
private string a_or_an(string id) { return "/daemon/message_d"->with_article(replace_string(id, "_", " ")); }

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
    if (s["tactics"] && s["tactics"] != "")
        out += "    set_tactics(" + q(s["tactics"]) + ");\n";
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

// {field} becomes its value. In one pass: a value with "{other}" in it stays the text that it is.
private string filled(string line, mapping values) {
    string *parts = explode(line, "{");
    string out = parts[0], name, rest;
    foreach (string part in parts[1..])
        if (sscanf(part, "%s}%s", name, rest) == 2 && member(values, name))
            out += values[name] + rest;
        else
            out += "{" + part;
    return out;
}

private string item_file(mapping s) {
    string out = "// Made with oedit. oedit writes this whole file again on every change.\ninherit " + q(kinds[s["type"]] || "std/object") + ";\n\nvoid create() {\n";
    out += "    set_short(" + q(s["short"]) + ");\n";
    out += "    set_ids(({ " + implode(map_array(s["ids"], (: q($1) :)), ", ") + " }));\n";
    if (s["long"] != "")
        out += "    set_long(" + q(s["long"]) + ");\n";
    out += sprintf("    value = %d;\n", s["value"]);
    foreach (mixed *f in fields[s["type"]] || ({ })) {
        mixed now = s[f[0]];
        if (f[5] == "" || !now && f[1] != "number" || stringp(now) && now == "")
            continue;
        if (f[1] == "resists") {
            foreach (string t in sort_array(keys(now), 1))
                out += "    " + filled(f[5], ([ "type": q(t), "amount": "" + now[t] ])) + "\n";
            continue;
        }
        mapping each_value = ([ ]);
        foreach (mixed *each in fields[s["type"]])
            if (each[1] != "resists")
                each_value[each[0]] = each[1] == "number" ? "" + to_int(s[each[0]]) : q("" + (s[each[0]] || ""));
        out += "    " + filled(f[5], each_value) + "\n";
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
    return err ? "/daemon/message_d"->text("olc_the_file_was_written", ({ err })) + "\n" : 0;
}

// ---------- showing ----------

private string show(string path) {
    mapping s = specs[path];
    string out = path + "  (" + (s["kind"] == "mob" ? "/daemon/message_d"->text("word_monster", ({ })) : s["type"]) + ")\n";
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

// "weapon: damage, hands, damage_type; armour: ..."
private string field_list() {
    string *out = ({ });
    foreach (string kind in kind_order)
        if (sizeof(fields[kind]))
            out += ({ kind + ": " + implode(map(fields[kind], (: $1[0] :)), ", ") });
    return implode(out, "; ");
}

private string list(string name, string kind) {
    string mine = folder(name, kind) + "/";
    string out = "";
    foreach (string path in sort_array(keys(specs), 1))
        if (strsrch(path, mine) == 0)
            out += "  " + path[strlen(mine)..] + "  " + specs[path]["short"] + "\n";
    return out == "" ? "/daemon/message_d"->text("olc_nothing_made_yet_start", ({ (kind == "mob" ? "/daemon/message_d"->text("olc_medit_new_id", ({ })) : "/daemon/message_d"->text("olc_oedit_new_kinds", ({ implode(kind_order, "|") }))) })) + "\n" : out;
}

// ---------- the editors ----------

// "Medit New Miller", "medit Miller Short A Dusty Man", "medit miller Aggressive On": only what is written about a thing keeps its capitals
private string words_of(string arg) {
    string *w;
    if (!arg)
        return 0;
    w = explode(lower_case(arg), " ") - ({ "" });
    if (sizeof(w) && member(({ "new", "delete", "list" }), w[0]) >= 0
        || sizeof(w) > 2 && member(({ "ids", "aggressive", "roam", "quest", "loot", "class", "tactics", "slot", "damage_type" }), w[1]) >= 0)
        return lower_case(arg);
    return "/daemon/text_d"->low_words(arg, 2);
}

string medit(string arg) {
    string name = editor();
    string id, field, value, path, err;
    mapping s;
    int n;
    if (!name)
        return 0;
    arg = words_of(arg);
    if (!arg || arg == "" || arg == "list")
        return "/daemon/message_d"->text("olc_medit_new_id_medit", ({ list(name, "mob") })) + "\n";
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
            "long": "", "level": 1, "class": "", "aggressive": 0, "flee": 0, "wander": 0, "roam": ({ }), "pack": "", "tactics": "", "xp": 0, "gold": -1,
            "loot": ([ ]), "weapon": "", "resist": ([ ]), "mods": ([ ]), "topics": ([ ]) ]);
        err = rewrite(path);
        return (err || "/daemon/message_d"->text("olc_made_addmob_puts_one", ({ path, path })) + "\n") + show(path);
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
        if (field == "level" && (n < 1 || n > "/obj/rules"->query_max_level() + "/obj/rules"->tune("build_mob_level_over", 5)) || field == "flee" && (n < 0 || n > 90)
            || field == "wander" && n != 0 && (n < 10 || n > 3600) || (field == "xp" || field == "gold") && (n < 0 || n > 100000))
            return "/daemon/message_d"->text("olc_that_number_is_out_of", ({  })) + "\n";
        s[field] = n;
        break;
    case "class":
        value = value == "none" ? value : "/std/skills"->class_id(value);
        if (member("/daemon/class_d"->query_class_ids() + ({ "none" }), value) < 0)
            return "/daemon/message_d"->text("olc_class_guardian_duelist_rogue", ({ implode("/daemon/class_d"->query_class_ids(), "|") })) + "\n";
        s["class"] = value == "none" ? "" : value;
        break;
    case "quest":
        if (value == "none")
            s["quest"] = "";
        else if (good_id(value))
            // a wizard's quests are called <name>_<id>; the short id will do
            s["quest"] = "/daemon/system_d"->ask("quest_d", "query_quest", ({ name + "_" + value })) ? name + "_" + value : value;
        else
            return "/daemon/message_d"->text("olc_quest_quest_id_quest", ({ })) + "\n";
        break;
    case "tactics": {
        string *all = "/daemon/tactics_d"->query_styles();
        value = implode(explode(value, " "), "");
        if (value != "none" && (value == "" || sizeof(explode(value, ",") - all)))
            return "/daemon/message_d"->text("olc_tactics", ({ implode(all, ", ") })) + "\n";
        s["tactics"] = value == "none" ? "" : value;
        break;
    }
    case "aggressive":
        s["aggressive"] = value == "on" || value == "1" || value == "yes";
        break;
    case "roam":
        if (value == "clear")
            s["roam"] = ({ });
        else if (value == "here") {
            string here = file_name(environment(previous_object()));
            if (strsrch(here, "#") >= 0 || member(s["roam"], here) >= 0 || sizeof(s["roam"]) >= "/obj/rules"->tune("build_mob_rooms", 20))
                return "/daemon/message_d"->text("olc_this_room_can_t_be", ({  })) + "\n";
            s["roam"] += ({ here });
        } else
            return "/daemon/message_d"->text("olc_roam_here_roam_clear", ({ })) + "\n";
        break;
    case "loot": {
        string lp;
        if (sscanf(value, "remove %s", lp) == 1) {
            m_delete(s["loot"], good_id(lp) ? folder(name, "item") + "/" + lp : lp);
            break;
        }
        // a name alone is an item of their own
        if (sscanf(value, "%s %d", lp, n) == 2 && good_id(lp))
            lp = folder(name, "item") + "/" + lp;
        if (n < 1 || !good_path(lp) || n < 1 || n > 100)
            return "/daemon/message_d"->text("olc_loot_item_path_percent_or", ({  })) + "\n";
        if (name != query_admin() && strsrch(lp, "/wizards/" + name + "/") != 0 && !"/daemon/config_d"->is_content(lp))
            return "/daemon/message_d"->text("olc_that_item_path_isn_t", ({  })) + "\n";
        if (sizeof(s["loot"]) >= "/obj/rules"->tune("build_mob_loot", 8))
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
            return "/daemon/message_d"->text("olc_weapon_item_path_weapon", ({ })) + "\n";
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
            return "/daemon/message_d"->text("olc_mod_level_hp_damage", ({ })) + "\n";
        if (!mapp(s["mods"]))
            s["mods"] = ([ ]);
        if (how == "none") {
            m_delete(s["mods"], what);
            break;
        }
        if (sscanf(how, "%d", n) == 1 && "" + n == how) {
            if (what == "level" ? (n < -max(50, "/obj/rules"->query_max_level()) || n > max(50, "/obj/rules"->query_max_level())) : (n < 0 || n > 1000))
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
        if (sizeof(s["topics"]) >= "/obj/rules"->tune("build_mob_topics", 20))
            return "/daemon/message_d"->text("olc_at_most_topics", ({  })) + "\n";
        s["topics"][lower_case(clean(words, 40))] = clean(reply, 300);
        break;
    }
    default:
        return "/daemon/message_d"->text("olc_no_such_field_medit_lists", ({  })) + "\n";
    }
    err = rewrite(path);
    "/daemon/mod_d"->audit(name, "medit", path + " " + field);
    return err || "/daemon/message_d"->text("olc_done", ({ })) + "\n";
}

string oedit(string arg) {
    string name = editor();
    string id, field, value, path, type, err;
    mapping s;
    int n;
    if (!name)
        return 0;
    arg = words_of(arg);
    if (!arg || arg == "" || arg == "list")
        return list(name, "item") + "/daemon/message_d"->text("olc_oedit_help", ({ implode(kind_order, "|"), field_list() })) + "\n";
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
        if (!kinds[type])
            return "/daemon/message_d"->text("olc_oedit_new_kinds", ({ implode(kind_order, "|") })) + "\n";
        if (specs[path] || read_file(path + ".c"))
            return "/daemon/message_d"->text("olc_that_already_exists_oedit", ({ id })) + "\n";
        specs[path] = ([ "kind": "item", "type": type, "short": a_or_an(id),
            "ids": ({ replace_string(id, "_", " "), explode(id, "_")[<1] }), "long": "", "value": 10 ]);
        foreach (mixed *f in fields[type])
            specs[path][f[0]] = f[1] == "resists" ? ([ ]) : f[1] == "number" ? to_int(f[2])
                : f[1] == "slot" && member(slots(), f[2]) < 0 ? slots()[0] : f[2];
        err = rewrite(path);
        return (err || "/daemon/message_d"->text("olc_made_additem_puts_one", ({ path, path })) + "\n") + show(path);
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
    mixed *f = field_of(s["type"], field);
    if (!f && member(({ "short", "long", "ids", "value" }), field) < 0)
        return "/daemon/message_d"->text("olc_a_has_no_oedit_shows", ({ s["type"], field, id })) + "\n";
    switch (f ? f[1] : field) {
    case "short": case "long":
        s[field] = clean(value, field == "long" ? 600 : 60);
        break;
    case "ids":
        s["ids"] = filter_array(map_array(explode(value, ","), (: lower_case(clean(trim($1), 30)) :)), (: $1 != "" :));
        if (!sizeof(s["ids"]))
            return "/daemon/message_d"->text("olc_give_one_or_more_words", ({  })) + "\n";
        break;
    case "text":
        s[field] = clean(value, 60);
        break;
    case "damage_type":
        if (member(types(), value) < 0)
            return "/daemon/message_d"->text("olc_slot", ({ field, implode(types(), "|") })) + "\n";
        s[field] = value;
        break;
    case "item_effect":
        if (value != "" && !"/daemon/class_d"->query_item_effect(value))
            return "/daemon/message_d"->text("olc_slot", ({ field, implode("/daemon/class_d"->query_item_effects(), "|") })) + "\n";
        s[field] = value;
        break;
    case "slot":
        if (member(slots(), value) < 0)
            return "/daemon/message_d"->text("olc_slot", ({ field, implode(slots(), "|") })) + "\n";
        s[field] = value;
        break;
    case "resists": {
        string t;
        if (sscanf(value, "%s %d", t, n) != 2 || member(types(), t) < 0 || n < f[3] || n > to_int(f[4]))
            return "/daemon/message_d"->text("olc_resist_to2", ({ field, implode(types(), "|"), f[3], f[4] })) + "\n";
        if (!mapp(s[field]))
            s[field] = ([ ]);
        if (n)
            s[field][t] = n;
        else
            m_delete(s[field], t);
        break;
    }
    default:
        if (sscanf(value, "%d", n) != 1)
            return "/daemon/message_d"->text("olc_that_needs_a_number", ({  })) + "\n";
        if (f ? n < f[3] || n > (f[4] == "hands" ? "/daemon/body_d"->query_hands() : to_int(f[4])) : n < 0 || n > "/obj/rules"->days(30))
            return "/daemon/message_d"->text("olc_that_number_is_out_of", ({  })) + "\n";
        s[field] = n;
    }
    err = rewrite(path);
    "/daemon/mod_d"->audit(name, "oedit", path + " " + field);
    return err || "/daemon/message_d"->text("olc_done", ({ })) + "\n";
}
