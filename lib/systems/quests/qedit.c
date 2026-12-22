// The online quest editor (qedit). A wizard's quests go to /wizards/<name>/quest/<name>_<id>.c and pay nothing
// (they are for testing and for story); the administrator's go to /area/built/quest/<id>.c and pay as written.
// Like medit and oedit it writes the whole file from what it knows, and cleans every word that goes into it.
// A monster gives the quest when asked about work: medit <monster> quest <id>.

mapping specs = ([ ]);      // file path : ([ field : value ])

void create() { specs = store_load("qedit.specs"); }

private string editor() {
    object who = previous_object();
    if (!objectp(who) || strsrch(file_name(who), "/obj/player#") != 0 || !who->is_wizard())
        return 0;
    return who->query_name();
}
private string folder(string name) { return name == query_admin() ? ("/daemon/config_d"->get("built_dir") || "/area/built") + "/quest" : "/wizards/" + name + "/quest"; }
private string qid(string name, string id) { return name == query_admin() ? id : name + "_" + id; }

private string clean(string text, int most) {
    string out = "";
    int i;
    if (!text)
        return "";
    for (i = 0; i < strlen(text) && strlen(out) < most; i++) {
        int c = text[i];
        if (c == 34)
            out += "'";
        else if (c >= 32 && c != 92 && c < 127)
            out += text[i..i];
    }
    return out;
}
private int good_id(string id) { return stringp(id) && sizeof(regexp(({ id }), "^[a-z][a-z0-9_]{0,30}$")); }
private string q(string s) { return "\"" + s + "\""; }

private string quest_file(string name, string id, mapping s) {
    string out = "// Made with qedit. qedit writes this whole file again on every change.\ninherit \"systems/quests/quest\";\n\nvoid create() {\n";
    int xp = name == query_admin() ? s["xp"] : 0, gold = name == query_admin() ? s["gold"] : 0;
    out += "    set_id(" + q(qid(name, id)) + ");\n    set_title(" + q(s["title"]) + ");\n";
    if (s["intro"] != "")
        out += "    set_intro(" + q(s["intro"]) + ");\n";
    foreach (mapping st in s["steps"]) {
        out += "    add_step(([ \"text\": " + q(st["text"]) + ", \"type\": " + q(st["type"]);
        if (st["type"] == "kill")
            out += "/daemon/message_d"->text("qedit_target_need", ({ q(st["target"]), st["need"] }));
        else if (st["type"] == "visit")
            out += "/daemon/message_d"->text("qedit_target", ({ q(st["target"]) }));
        out += " ]));\n";
    }
    if (s["faction"] != "")
        out += sprintf("    set_requires(%s, %d);\n", q(s["faction"]), s["points"]);
    out += sprintf("    set_reward(%d, %d);\n", xp, gold);
    return out + "}\n";
}

private string write_it(string name, string id) {
    string path = folder(name) + "/" + id;
    string *parts = explode(path, "/") - ({ "" });
    string dir = "";
    mixed err;
    int i;
    for (i = 0; i < sizeof(parts) - 1; i++) {
        dir += "/" + parts[i];
        catch(mkdir(dir));
    }
    write_file(path + ".c", quest_file(name, id, specs[path]), 1);
    store_sync("qedit.specs", specs, ({ path }));
    err = catch(update(path));
    return err ? "/daemon/message_d"->text("qedit_the_file_was_written", ({ err })) + "\n" : 0;
}

private string show(string name, string id) {
    mapping s = specs[folder(name) + "/" + id];
    string out = "/daemon/message_d"->text("qedit_quest", ({ qid(name, id), s["title"], (s["published"] ? "/daemon/message_d"->text("qedit_published", ({ })) : "/daemon/message_d"->text("qedit_draft", ({ }))) })) + "\n";
    int n = 0;
    out += "/daemon/message_d"->text("qedit_intro", ({ (s["intro"] == "" ? "-" : s["intro"]) })) + "\n";
    foreach (mapping st in s["steps"]) {
        n += 1;
        out += "/daemon/message_d"->text("qedit_step", ({ n, st["text"], st["type"], st["type"] == "kill" ? " " + st["target"] + " x" + st["need"] : st["type"] == "visit" ? " " + st["target"] : "" })) + "\n";
    }
    out += "/daemon/message_d"->text("qedit_reward", ({ (name == query_admin() ? "/daemon/message_d"->text("qedit_xp_gold", ({ s["xp"], s["gold"] })) : "/daemon/message_d"->text("qedit_none_a_wizard_s", ({ }))) })) + "\n";
    if (s["faction"] != "")
        out += "/daemon/message_d"->text("qedit_needs_standing_with", ({ s["points"], s["faction"] })) + "\n";
    return out;
}

string qedit(string arg) {
    string name = editor();
    string id, field, value, path, rest, err;
    mapping s;
    int n, m;
    if (!name)
        return 0;
    if (!arg || arg == "" || arg == "list") {
        string out = "";
        foreach (string p in sort_array(keys(specs), 1))
            if (strsrch(p, folder(name) + "/") == 0)
                out += "  " + p[strlen(folder(name)) + 1..] + "  " + specs[p]["title"] + (specs[p]["published"] ? "/daemon/message_d"->text("qedit_published", ({ })) : "") + "\n";
        return "/daemon/message_d"->text("qedit_qedit_new_id_qedit", ({ (out == "" ? "/daemon/message_d"->text("qedit_no_quests_made_yet", ({ })) + "\n" : out) })) + "\n";
    }
    if (sscanf(arg, "new %s", id) == 1 || sscanf(arg, "delete %s", id) == 1) {
        if (!good_id(id))
            return "/daemon/message_d"->text("qedit_an_id_is_lower_case", ({  })) + "\n";
        path = folder(name) + "/" + id;
        if (strsrch(arg, "delete") == 0) {
            if (!specs[path])
                return "/daemon/message_d"->text("qedit_there_is_no_quest", ({ id })) + "\n";
            m_delete(specs, path);
            store_sync("qedit.specs", specs, ({ path }));
            "/daemon/mod_d"->audit(name, "qedit delete", path);
            return "/daemon/message_d"->text("qedit_forgotten_the_file_c_stays", ({ path })) + "\n";
        }
        if (specs[path] || read_file(path + ".c"))
            return "/daemon/message_d"->text("qedit_that_already_exists_qedit", ({ id })) + "\n";
        if ("/daemon/system_d"->ask("quest_d", "query_quest", ({ qid(name, id) })))
            return "/daemon/message_d"->text("qedit_another_quest_already_has_that", ({  })) + "\n";
        specs[path] = ([ "title": replace_string(id, "_", " "), "intro": "", "steps": ({ }), "xp": 0, "gold": 0, "faction": "", "points": 0, "published": 0 ]);
        err = write_it(name, id);
        return (err || "/daemon/message_d"->text("qedit_made_add_steps_then", ({ qid(name, id), id })) + "\n") + show(name, id);
    }
    if (sscanf(arg, "%s %s %s", id, field, value) != 3) {
        if (sscanf(arg, "%s %s", id, field) == 2)
            value = "";
        else
            id = arg;
    }
    path = folder(name) + "/" + id;
    s = good_id(id) ? specs[path] : 0;
    if (!s)
        return "/daemon/message_d"->text("qedit_there_is_no_quest_qedit", ({ id })) + "\n";
    if (!field)
        return show(name, id);
    switch (field) {
    case "title":
        s["title"] = clean(value, 60);
        if (s["title"] == "")
            return "/daemon/message_d"->text("qedit_give_it_a_title", ({  })) + "\n";
        break;
    case "intro":
        s["intro"] = clean(value, 400);
        break;
    case "step":
        if (sscanf(value, "remove %d", n) == 1) {
            if (n < 1 || n > sizeof(s["steps"]))
                return "/daemon/message_d"->text("qedit_there_is_no_such_step", ({  })) + "\n";
            s["steps"] = s["steps"][0..n - 2] + s["steps"][n..];
            break;
        }
        if (sizeof(s["steps"]) >= 8)
            return "/daemon/message_d"->text("qedit_at_most_steps", ({  })) + "\n";
        if (sscanf(value, "kill %s %d %s", rest, n, field) == 3) {
            if (!good_id(rest) || n < 1 || n > 50)
                return "/daemon/message_d"->text("qedit_step_kill_monster_kind_text", ({  })) + "\n";
            s["steps"] += ({ ([ "type": "kill", "target": rest, "need": n, "text": clean(field, 120) ]) });
        } else if (sscanf(value, "visit %s %s", rest, field) == 2) {
            if (!sizeof(regexp(({ rest }), "^/(area|wizards|world)/[a-z0-9_/]{1,80}$")) || strsrch(rest, "//") >= 0)
                return "/daemon/message_d"->text("qedit_step_visit_room_path_text", ({  })) + "\n";
            s["steps"] += ({ ([ "type": "visit", "target": rest, "text": clean(field, 120) ]) });
        } else if (sscanf(value, "manual %s", field) == 1)
            s["steps"] += ({ ([ "type": "manual", "text": clean(field, 120) ]) });
        else
            return "/daemon/message_d"->text("qedit_step_kill_kind_number", ({ })) + "\n";
        break;
    case "reward":
        if (name != query_admin())
            return "/daemon/message_d"->text("qedit_a_wizard_s_quests_pay", ({  })) + "\n";
        if (sscanf(value, "%d %d", n, m) != 2 || n < 0 || m < 0 || n > 100000 || m > 100000)
            return "/daemon/message_d"->text("qedit_reward_xp_gold_each_to", ({  })) + "\n";
        s["xp"] = n;
        s["gold"] = m;
        break;
    case "requires":
        if (value == "none") {
            s["faction"] = "";
            s["points"] = 0;
            break;
        }
        if (sscanf(value, "%s %d", rest, n) != 2 || !good_id(rest))
            return "/daemon/message_d"->text("qedit_requires_faction_points_requires", ({ })) + "\n";
        s["faction"] = rest;
        s["points"] = n;
        break;
    case "publish":
        if (!sizeof(s["steps"]))
            return "/daemon/message_d"->text("qedit_add_at_least_one_step", ({  })) + "\n";
        err = write_it(name, id);
        if (err)
            return err;
        err = "/daemon/system_d"->daemon("quest_d")->load_built(path);
        if (err)
            return err;
        s["published"] = 1;
        store_sync("qedit.specs", specs, ({ path }));
        "/daemon/mod_d"->audit(name, "qedit publish", path);
        return "/daemon/message_d"->text("qedit_published_have_a_monster_give", ({ qid(name, id), qid(name, id) })) + "\n";
    default:
        return "/daemon/message_d"->text("qedit_no_such_field_qedit_lists", ({  })) + "\n";
    }
    err = write_it(name, id);
    "/daemon/mod_d"->audit(name, "qedit", path + " " + field);
    return err || "/daemon/message_d"->text("qedit_done", ({ show(name, id) }));
}
