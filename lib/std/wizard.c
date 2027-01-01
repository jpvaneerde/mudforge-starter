// Building commands for wizards, inherited by the player.
// The admin can use any path; other wizards only their own directory.
#define OWN ("/wizards/" + name + "/")

string name;
int wizard;
int builder;                 // a wizard who builds only: the online editors, no file tools
nosave int invisible;        // staff can go unseen with "invis"

nosave string ed_file;
nosave string *ed_lines;
nosave int ed_at;
nosave int ed_dirty;
nosave string reset_who;    // whose password is being reset

int is_wizard() { return wizard || name == query_admin(); }
// staff ranks, lowest first: helper, builder, wizard, administrator
int is_builder() { return wizard && builder && name != query_admin(); }
int query_invisible() { return invisible; }
private int can_go_unseen() { return is_wizard() || "/daemon/mod_d"->is_staff(name); }

// The builder and staff commands are rows in /etc/commands.txt; each one refuses players without the right.

// the online editors for monsters and items
private int olc_cmd(string arg) {
    string out;
    if (!is_wizard())
        return 0;
    out = query_verb() == "medit" ? "/obj/olc"->medit(arg) : "/obj/olc"->oedit(arg);
    write(out || "/daemon/message_d"->text("wizard_you_can_t_do", ({ })) + "\n");
    return 1;
}

private int is_staff() { return "/daemon/mod_d"->is_staff(name); }

private int staff_cmd(string arg) {
    string out;
    if (!is_staff())
        return 0;
    // the first word is a player or what to do; an announcement is all text
    if (arg && query_verb() != "announce")
        arg = "/daemon/text_d"->low_words(arg, query_verb() == "helper" ? 2 : 1);
    out = "/daemon/admin_d"->command(this_object(), query_verb(), arg);
    if (!out)
        return 0;
    write(out);
    return 1;
}

private int demote_cmd(string who) {
    object target;
    if (!is_admin())
        return 0;
    if (!who || !(target = find_player(lower_case(who))))
        return notify_fail("/daemon/message_d"->text("wizard_demote_which_online_wizard", ({  })) + "\n");
    if (target == this_object())
        return notify_fail("/daemon/message_d"->text("wizard_you_are_the_administrator", ({  })) + "\n");
    "/daemon/mod_d"->audit(name, "demote", who);
    target->lose_wizard();
    return 1;
}

// the administrator's own character only, like make_wizard
void lose_wizard() {
    if (previous_object() != find_player(query_admin()))
        return;
    wizard = 0;
    builder = 0;
    this_object()->save_me();
    "/daemon/message_d"->send(this_object(), "wizard_you_are_no_longer_a", ({ }));
    "/daemon/message_d"->send(previous_object(), "wizard_is_no_longer_a_wizard", ({ capitalize(name) }));
}

private int is_admin() { return name == query_admin(); }

// The room a builder or wizard starts from, since they may only build in rooms of their own. One that is there is left alone.
private void make_home() {
    string path = OWN + "rooms/home.c";
    foreach (string dir in ({ "/wizards", "/wizards/" + name, OWN + "rooms" }))
        catch(mkdir(dir));
    if (read_file(path))
        return;
    write_file(path, "inherit \"std/room\";\n\nvoid create() {\n" +
        "    set_short(\"" + replace_string("/daemon/message_d"->text("wizard_workshop", ({ capitalize(name) })), "\"", "'") + "\");\n" +
        "    set_long(\"" + replace_string("/daemon/message_d"->text("wizard_workshop_long", ({ })), "\"", "'") + "\");\n" +
        "    add_exit(\"out\", \"/obj/rules\"->query_start_room());\n    set_prop(\"one_way\", ({ \"out\" }));\n}\n", 1);
}

// Only the admin's own character may promote.
void make_wizard(string rank) {
    if (previous_object() != find_player(query_admin()))
        return;
    wizard = 1;
    builder = rank == "builder";
    make_home();
    this_object()->save_me();
    write("/daemon/message_d"->text("wizard_promoted_to", ({ capitalize(name), "/daemon/message_d"->text(builder ? "word_builder" : "word_wizard", ({ })) })) + "\n");
    "/daemon/message_d"->send(this_object(), "wizard_you_are_now_a_your", ({ "/daemon/message_d"->text(builder ? "word_builder" : "word_wizard", ({ })), OWN }));
}

// Turns what was typed into a full path, or 0 if it is off limits.
private string path_of(string arg) {
    if (!arg)
        arg = "";
    if (strsrch(arg, "/") != 0)
        arg = OWN + arg;
    if (arg != "/" && !sizeof(regexp(({ arg }), "^(/[A-Za-z0-9_-][A-Za-z0-9_.-]*)+/?$"))) {
        write("/daemon/message_d"->text("wizard_bad_path", ({ })) + "\n");
        return 0;
    }
    if (name != query_admin() && strsrch(arg, OWN) != 0) {
        write("/daemon/message_d"->text("wizard_you_can_only_use", ({ OWN })) + "\n");
        return 0;
    }
    return arg;
}

private int use_the_editors() { return notify_fail("/daemon/message_d"->text("wizard_builders_use_the_online", ({ })) + "\n"); }

private int clone_cmd(string arg) {
    string path;
    object ob;
    mixed err;
    if (!is_wizard())
        return 0;
    if (is_builder())
        return use_the_editors();
    path = path_of(arg);
    if (!path)
        return 1;
    err = catch(ob = clone_object(path));
    if (err) {
        write(err + "\n");
        return 1;
    }
    if (ob) {
        move_object(ob, environment());
        write("/daemon/message_d"->text("wizard_cloned", ({ file_name(ob) })) + "\n");
    }
    return 1;
}

private int update_cmd(string arg) {
    string path;
    mixed err;
    if (!is_wizard())
        return 0;
    if (is_builder())
        return use_the_editors();
    path = path_of(arg);
    if (!path)
        return 1;
    // a system that writes at the autosave writes now: what it knew is read back by the new one
    "/daemon/system_d"->write_now(path);
    err = catch(update(path));
    // a place or a thing of the world that nobody has visited yet is tried at once: a mistake in its create() shows here, not to a player
    if (!err && !find_object(path) && ("/daemon/config_d"->is_content(path) || strsrch(path, "/wizards/") == 0))
        err = catch(load_object(path));
    "/daemon/system_d"->forget();
    write(err ? err + "\n" : "/daemon/message_d"->text("wizard_updated", ({ path })) + "\n");
    return 1;
}

// the wizards' hall: where the staff meet; the stair up is the administrator's
private int wizhall_cmd(string arg) {
    if (!is_wizard())
        return 0;
    move_object("/daemon/config_d"->get("staff_room") || "/obj/rules"->query_start_room());
    command_look();
    return 1;
}

private int goto_cmd(string path) {
    mixed err;
    if (!is_wizard())
        return 0;
    if (!path)
        return notify_fail("/daemon/message_d"->text("wizard_go_to_which_room", ({  })) + "\n");
    if (path == "home" && !is_admin()) {
        make_home();
        path = OWN + "rooms/home";
    }
    // the administrator can also go to a player: goto <name>
    if (is_admin() && strsrch(path, "/") < 0) {
        object who = find_player(lower_case(path));
        if (!who || !environment(who))
            return notify_fail("/daemon/message_d"->text("wizard_there_is_no_player", ({ path })) + "\n");
        "/daemon/mod_d"->audit(name, "goto", path);
        move_object(environment(who));
        command_look();
        return 1;
    }
    if (strsrch(path, "/") != 0)
        return notify_fail("/daemon/message_d"->text("wizard_give_a_room_s", ({ "/obj/rules"->query_start_room(), (is_admin() ? "/daemon/message_d"->text("wizard_or_a_player_s", ({ })) : "") })) + "\n");
    err = catch(move_object(path));
    if (err) {
        // there, but with a mistake in it: say which
        write((file_exists(path + ".c") ? "/daemon/message_d"->text("wizard_room_broken", ({ path, err[0..0] == "*" ? err[1..] : err })) : "/daemon/message_d"->text("wizard_there_is_no_room", ({ path }))) + "\n");
        return 1;
    }
    command_look();
    return 1;
}

private int ls_cmd(string arg) {
    string path;
    mixed err;
    if (!is_wizard())
        return 0;
    path = path_of(arg);
    if (!path)
        return 1;
    err = catch(write(implode(get_dir(path), "  ") + "\n"));
    if (err)
        write(err + "\n");
    return 1;
}

private int cat_cmd(string arg) {
    string path;
    mixed text;
    if (!is_wizard())
        return 0;
    path = path_of(arg);
    if (!path || !arg || path == "/")
        return 1;
    text = read_file(path);
    write(text ? text : "/daemon/message_d"->text("wizard_no_such_file", ({ })) + "\n");
    return 1;
}

private int mkdir_cmd(string arg) {
    string path;
    if (!is_wizard())
        return 0;
    if (is_builder())
        return use_the_editors();
    path = path_of(arg);
    if (path && arg && path != "/")
        write(mkdir(path) ? "/daemon/message_d"->text("wizard_created", ({ })) + "\n" : "/daemon/message_d"->text("wizard_could_not_create_it", ({ })) + "\n");
    return 1;
}

private int rm_cmd(string arg) {
    string path;
    if (!is_wizard())
        return 0;
    if (is_builder())
        return use_the_editors();
    path = path_of(arg);
    if (path && arg && path != "/")
        write(rm(path) ? "/daemon/message_d"->text("wizard_removed", ({ })) + "\n" : "/daemon/message_d"->text("wizard_could_not_remove_it", ({ })) + "\n");
    return 1;
}

// shutdown            at once
// shutdown 120 [why]  a countdown, players are warned
// shutdown cancel     call it off
private int shutdown_cmd(string arg) {
    int seconds;
    string why;
    object daemon = load_object("/daemon/shutdown_d");
    if (!is_admin())
        return 0;
    if (arg)
        arg = "/daemon/text_d"->low_words(arg, 1);
    "/daemon/mod_d"->audit(name, "shutdown", arg);
    if (arg == "cancel") {
        write(daemon->cancel() ? "/daemon/message_d"->text("wizard_cancelled", ({ })) + "\n" : "/daemon/message_d"->text("wizard_no_restart_is_planned", ({ })) + "\n");
        return 1;
    }
    if (arg && arg != "now") {
        if (sscanf(arg, "%d %s", seconds, why) < 1)
            return notify_fail("/daemon/message_d"->text("wizard_usage_shutdown_now_cancel", ({  })) + "\n");
        if (!daemon->start(seconds, why))
            return notify_fail("/daemon/message_d"->text("wizard_give_a_number_of", ({  })) + "\n");
        write("/daemon/message_d"->text("wizard_the_game_restarts_in", ({ seconds })) + "\n");
        return 1;
    }
    write("/daemon/message_d"->text("wizard_shutting_down", ({  })) + "\n");
    shutdown();
    return 1;
}

private int ban_cmd(string arg) {
    if (!is_admin())
        return 0;
    write("/daemon/mod_d"->ban(this_object(), arg));
    return 1;
}
private int unban_cmd(string arg) {
    if (!is_admin())
        return 0;
    write("/daemon/mod_d"->unban(this_object(), arg ? lower_case(arg) : 0));
    return 1;
}
private int bans_cmd(string arg) {
    if (!is_admin())
        return 0;
    write("/daemon/mod_d"->list(this_object()));
    return 1;
}
private int worldevent_cmd(string arg) {
    if (!is_admin())
        return 0;
    if (arg)
        arg = lower_case(arg);
    "/daemon/mod_d"->audit(name, "worldevent", arg);
    write("/daemon/world_event_d"->command(arg));
    return 1;
}
private int audit_cmd(string arg) {
    if (!is_admin())
        return 0;
    write("/daemon/admin_d"->last_of("admin.log", 20) || "/daemon/message_d"->text("wizard_nothing_logged_yet", ({ })) + "\n");
    return 1;
}

private int shedit_cmd(string arg) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->shop(arg));
    return 1;
}
private int redit_cmd(string arg) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->behaviour(arg));
    return 1;
}

private int invis_cmd(string arg) {
    if (!can_go_unseen())
        return 0;
    if (query_verb() == "invis") {
        if (invisible)
            return notify_fail("/daemon/message_d"->text("wizard_you_are_already_invisible", ({  })) + "\n");
        invisible = 1;
        "/daemon/mod_d"->audit(name, "invis", "");
        write("/daemon/message_d"->text("wizard_you_are_invisible_players", ({  })) + "\n");
    } else {
        if (!invisible)
            return notify_fail("/daemon/message_d"->text("wizard_you_are_not_invisible", ({  })) + "\n");
        invisible = 0;
        write("/daemon/message_d"->text("wizard_you_are_visible_again", ({  })) + "\n");
    }
    return 1;
}
private int vis_cmd(string arg) { return invis_cmd(arg); }

private int promote_cmd(string arg) {
    object target;
    string who, rank = "wizard";
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "promote", arg);
    if (arg && sscanf(arg, "%s %s", who, rank) != 2)
        who = arg;
    rank = lower_case(rank);
    if (rank != "wizard" && rank != "builder")
        return notify_fail("/daemon/message_d"->text("wizard_usage_promote_player_builder", ({  })) + "\n");
    if (who)
        target = find_player(lower_case(who));
    if (!target)
        return notify_fail("/daemon/message_d"->text("wizard_promote_which_online_player", ({  })) + "\n");
    target->make_wizard(rank);
    return 1;
}

// ---------- line editor ----------

private int ed_cmd(string arg) {
    string path;
    mixed text;
    if (!is_wizard())
        return 0;
    if (is_builder())
        return use_the_editors();
    path = path_of(arg);
    if (!path || !arg)
        return notify_fail("/daemon/message_d"->text("wizard_edit_which_file", ({  })) + "\n");
    ed_file = path;
    text = read_file(path);
    ed_lines = text ? explode(text, "\n") : ({ });
    if (sizeof(ed_lines) && ed_lines[<1] == "")
        ed_lines = ed_lines[0..<2];
    ed_dirty = 0;
    write("/daemon/message_d"->text("wizard_editing_lines_type_h", ({ path, sizeof(ed_lines) })));
    input_to("ed_command");
    return 1;
}

private void ed_command(string line) {
    string cmd;
    int n, i;
    if (sscanf(line, "%s %d", cmd, n) != 2) {
        cmd = line;
        n = 0;
    }
    switch (cmd) {
    case "h":
        write("/daemon/message_d"->text("wizard_editor_help", ({ })) + "\n");
        break;
    case "p":
        for (i = 0; i < sizeof(ed_lines); i++)
            write(sprintf("%3d  %s\n", i + 1, ed_lines[i]));
        break;
    case "a":
        ed_at = sizeof(ed_lines);
        input_to("ed_text");
        return;
    case "i":
    case "c":
        if (n < 1 || n > sizeof(ed_lines)) {
            write("/daemon/message_d"->text("wizard_no_such_line", ({  })) + "\n");
            break;
        }
        ed_at = n - 1;
        if (cmd == "c") {
            ed_lines = ed_lines[0..ed_at - 1] + ed_lines[ed_at + 1..];
            ed_dirty = 1;
        }
        input_to("ed_text");
        return;
    case "d":
        if (n < 1 || n > sizeof(ed_lines)) {
            write("/daemon/message_d"->text("wizard_no_such_line", ({  })) + "\n");
            break;
        }
        // arrays are rebuilt by position, because - would drop every equal line
        ed_lines = ed_lines[0..n - 2] + ed_lines[n..];
        ed_dirty = 1;
        break;
    case "w":
        if (write_file(ed_file, implode(ed_lines, "\n") + "\n", 1)) {
            ed_dirty = 0;
            write("/daemon/message_d"->text("wizard_saved", ({  })) + "\n");
        } else {
            write("/daemon/message_d"->text("wizard_could_not_save", ({  })) + "\n");
        }
        break;
    case "q":
        if (ed_dirty) {
            write("/daemon/message_d"->text("wizard_unsaved_changes_w_to", ({  })) + "\n");
            break;
        }
        write("/daemon/message_d"->text("wizard_left_the_editor", ({  })) + "\n");
        return;
    case "Q":
        write("/daemon/message_d"->text("wizard_left_the_editor", ({  })) + "\n");
        return;
    default:
        write("/daemon/message_d"->text("wizard_unknown_h_for_help", ({  })) + "\n");
    }
    write(":");
    input_to("ed_command");
}

private void ed_text(string line) {
    if (line == ".") {
        write(":");
        input_to("ed_command");
        return;
    }
    ed_lines = ed_lines[0..ed_at - 1] + ({ line }) + ed_lines[ed_at..];
    ed_at++;
    ed_dirty = 1;
    input_to("ed_text");
}

private int dig_cmd(string arg) {
    string dir, title, home;
    if (!is_wizard())
        return 0;
    // dig old mine / daylight = Deep Shaft: ways with names of their own, there and back
    if (arg && sscanf(arg, "%s/%s=%s", dir, home, title) == 3) {
        write("/obj/builder"->dig(trim(dir), trim(title), trim(home)));
        return 1;
    }
    if (!arg || sscanf(arg, "%s %s", dir, title) != 2)
        return notify_fail("/daemon/message_d"->text("wizard_usage_dig_direction_room", ({  })) + "\n");
    write("/obj/builder"->dig(dir, title));
    return 1;
}

private int describe_cmd(string text) {
    if (!is_wizard())
        return 0;
    if (!text)
        return notify_fail("/daemon/message_d"->text("wizard_describe_this_room_as", ({  })) + "\n");
    write("/obj/builder"->describe(text));
    return 1;
}

private int addmob_cmd(string path) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->add_stock("mob", path));
    return 1;
}

private int additem_cmd(string path) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->add_stock("item", path));
    return 1;
}

private int unstock_cmd(string path) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->remove_stock(path));
    return 1;
}

private int undig_cmd(string dir) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->unlink_exit(dir));
    return 1;
}

private int title_cmd(string text) {
    if (!is_wizard())
        return 0;
    write("/obj/builder"->set_title(text));
    return 1;
}

private int advance_cmd(string arg) {
    string who;
    int n;
    object target;
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "advance", arg);
    if (!arg || sscanf(arg, "%s %d", who, n) != 2)
        return notify_fail("/daemon/message_d"->text("wizard_usage_advance_player_level", ({  })) + "\n");
    if (!(target = find_player(lower_case(who))))
        return notify_fail("/daemon/message_d"->text("wizard_there_is_no_player", ({ who })) + "\n");
    if (n < 1 || n > "/obj/rules"->query_max_level())
        return notify_fail("/daemon/message_d"->text("wizard_level_between", ({ "/obj/rules"->query_max_level() })) + "\n");
    if (n <= target->query_level())
        return notify_fail("/daemon/message_d"->text("wizard_already_level", ({ capitalize(target->query_name()), target->query_level() })) + "\n");
    target->set_level(n);
    target->passed_on();
    write("/daemon/message_d"->text("wizard_is_now_level", ({ capitalize(target->query_name()), target->query_level() })) + "\n");
    return 1;
}

private int setclass_cmd(string arg) {
    string who, id;
    object target;
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "setclass", arg);
    if (!arg || sscanf(arg, "%s %s", who, id) != 2)
        return notify_fail("/daemon/message_d"->text("wizard_usage_setclass_player_class", ({  })) + "\n");
    if (!(target = find_player(lower_case(who))))
        return notify_fail("/daemon/message_d"->text("wizard_there_is_no_player", ({ who })) + "\n");
    if (!target->set_profession(lower_case(id)))
        return notify_fail("/daemon/message_d"->text("wizard_no_such_class", ({ id, implode(sort_array(keys("/daemon/class_d"->query_professions()), 1), ", ") })) + "\n");
    target->passed_on();
    write("/daemon/message_d"->text("wizard_class_is_now", ({ capitalize(target->query_name()), target->class_shown() })) + "\n");
    return 1;
}

private int setrace_cmd(string arg) {
    string who, id;
    object target;
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "setrace", arg);
    if (!arg || sscanf(arg, "%s %s", who, id) != 2)
        return notify_fail("/daemon/message_d"->text("wizard_usage_setrace", ({ })) + "\n");
    if (!(target = find_player(lower_case(who))))
        return notify_fail("/daemon/message_d"->text("wizard_there_is_no_player", ({ who })) + "\n");
    if (!target->set_people(lower_case(id)))
        return notify_fail("/daemon/message_d"->text("wizard_no_such_race", ({ id, implode(sort_array(keys("/daemon/class_d"->query_races()), 1), ", ") })) + "\n");
    target->passed_on();
    write("/daemon/message_d"->text("wizard_race_is_now", ({ capitalize(target->query_name()), target->race_name() })) + "\n");
    return 1;
}

// shows a monster's threat table, for tuning
private int threat_cmd(string arg) {
    object target;
    mapping table;
    if (!is_wizard())
        return 0;
    if (arg)
        target = present(arg, environment());
    if (!target || !target->query_kind())
        return notify_fail("/daemon/message_d"->text("wizard_show_the_threat_of", ({  })) + "\n");
    table = target->query_threat();
    write("/daemon/message_d"->text("wizard_mode", ({ target->query_aggro() })) + "\n");
    foreach (string id in keys(table))
        write(sprintf("  %s: %d%s\n", id, table[id], target->query_attacker() == find_player(id) ? "/daemon/message_d"->text("wizard_target", ({ })) : ""));
    return 1;
}

// changes how one monster picks targets, until it dies
private int aggro_cmd(string arg) {
    string what, mode;
    object target;
    if (!is_wizard())
        return 0;
    if (arg && sscanf(lower_case(arg), "%s %s", what, mode) == 2)
        target = present(what, environment());
    if (!target || !target->query_kind() || member(({ "threat", "first", "weakest", "random", "off", "default" }), mode) < 0)
        return notify_fail("/daemon/message_d"->text("wizard_usage_aggro_monster_threat", ({  })) + "\n");
    target->set_aggro(mode);
    write("/daemon/message_d"->text("wizard_now_uses", ({ capitalize(target->short()), target->query_aggro() })) + "\n");
    return 1;
}

// what a monster weighs up, and what each move is worth now; or another style, until it dies
private int tactics_cmd(string arg) {
    string what, styles;
    object target, foe;
    string *all = "/daemon/tactics_d"->query_styles();
    if (!is_wizard())
        return 0;
    target = arg ? present(arg, environment()) : 0;
    if (!target && arg && sscanf(lower_case(arg), "%s %s", what, styles) == 2) {
        // (the styles are the last word: "tactics grey wolf pack,grudge")
        string *w = explode(lower_case(arg), " ") - ({ "" });
        styles = w[<1];
        target = present(implode(w[0..<2], " "), environment());
        if (member(({ "off", "default" }), styles) < 0 && sizeof(explode(styles, ",") - all))
            return notify_fail("/daemon/message_d"->text("olc_tactics", ({ implode(all, ", ") })) + "\n");
    } else
        styles = 0;
    if (!target || !target->query_kind())
        return notify_fail("/daemon/message_d"->text("wizard_usage_tactics", ({ })) + "\n");
    if (styles)
        target->set_tactics(styles == "default" ? explode(file_name(target), "#")[0]->query_tactics() : styles);
    if (!target->thinks()) {
        write("/daemon/message_d"->text("wizard_tactics_none", ({ capitalize(target->short()), implode(all, ", ") })) + "\n");
        return 1;
    }
    foe = target->query_attacker() || this_object();
    write("/daemon/message_d"->text("wizard_tactics", ({ capitalize(target->short()), target->query_tactics() || "-", target->query_kin(), target->query_away(), foe->short(), "/obj/rules"->tune("tactics_ordinary", 50) })) + "\n");
    foreach (mixed *row in "/daemon/tactics_d"->weigh(target, foe))
        write("/daemon/message_d"->text("wizard_tactics_row", ({ sprintf("%4d", row[2]), row[0] + " " + row[1], row[3], row[4] ? "/daemon/message_d"->text("wizard_tactics_waits", ({ row[4] })) : "" })) + "\n");
    return 1;
}

// ----- muting, admin only -----

private int mute_cmd(string arg) {
    string who;
    int hours;
    if (!is_staff())
        return 0;
    "/daemon/mod_d"->audit(name, "mute", arg);
    if (!arg || sscanf(arg, "%s %d", who, hours) != 2 || hours < 1 || hours > 8760)
        return notify_fail("/daemon/message_d"->text("wizard_usage_mute_player_hours", ({  })) + "\n");
    who = lower_case(who);
    if (who == name || who == query_admin() || !sizeof(regexp(({ who }), "^[a-z]+$")) || !find_player(who) && !file_exists("/data/players/" + who + ".o"))
        return notify_fail("/daemon/message_d"->text("wizard_there_is_no_such", ({  })) + "\n");
    "/obj/chat"->set_mute(who, hours);
    write("/daemon/message_d"->text("wizard_is_muted_for_h", ({ capitalize(who), hours })) + "\n");
    if (find_player(who))
        "/daemon/message_d"->send(find_player(who), "wizard_you_have_been_muted_for", ({ hours }));
    return 1;
}

// ----- password reset, admin only -----

private int resetpw_cmd(string who) {
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "resetpw", who);
    if (!who)
        return notify_fail("/daemon/message_d"->text("wizard_usage_resetpw_player", ({  })) + "\n");
    who = lower_case(who);
    if (who == name || !sizeof(regexp(({ who }), "^[a-z]+$")) || !find_player(who) && !file_exists("/data/players/" + who + ".o") && !"/daemon/acct_d"->admin_chars_of(who))
        return notify_fail("/daemon/message_d"->text("wizard_there_is_no_such2", ({  })) + "\n");
    reset_who = who;
    write("/daemon/message_d"->text("wizard_temporary_password_for_or", ({ (!"/daemon/acct_d"->admin_chars_of(who) ? "" : "/daemon/message_d"->text("wizard_account", ({ }))), capitalize(who) })));
    input_to("reset_entered", 1);
    return 1;
}

private void reset_entered(string password) {
    if (strlen(password) < 8) {
        write("/daemon/message_d"->text("wizard_too_short_nothing_changed", ({  })) + "\n");
        return;
    }
    hash_password(password, "reset_hashed");
}

// called by the driver with the hash
void reset_hashed(mixed hash) {
    object target;
    string *chars;
    if (!called_by_driver() || !stringp(hash) || !reset_who)
        return;
    chars = "/daemon/acct_d"->admin_chars_of(reset_who);
    if (chars) {
        // an account: its password stands for all its characters
        if (!"/daemon/acct_d"->set_temporary_hash(reset_who, hash))
            return;
        foreach (string c in chars) {
            target = find_player(c);
            if (target) {
                "/daemon/message_d"->send(target, "wizard_your_account_password_was", ({ }));
                target->leave();
            }
        }
        "/daemon/message_d"->send(this_object(), "wizard_account_must_sign_in_with", ({ capitalize(reset_who) }));
        reset_who = 0;
        return;
    }
    if (!"/obj/accounts"->set_temporary(reset_who, hash))
        return;
    // whoever is using the character now is logged out
    target = find_player(reset_who);
    if (target) {
        "/daemon/message_d"->send(target, "wizard_your_password_was_reset", ({ }));
        target->leave();
    }
    "/daemon/message_d"->send(this_object(), "wizard_must_log_in_with_that", ({ capitalize(reset_who) }));
    reset_who = 0;
}

// what a player keeps in the inn locker, whether or not they are online
private int lockerof_cmd(string who) {
    string *names;
    object view;
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "lockerof", who);
    if (!who)
        return notify_fail("/daemon/message_d"->text("wizard_usage_lockerof_player", ({  })) + "\n");
    who = lower_case(who);
    if (!sizeof(regexp(({ who }), "^[a-z]+$")))
        return notify_fail("/daemon/message_d"->text("wizard_there_is_no_such3", ({  })) + "\n");
    if (find_player(who))
        names = find_player(who)->query_locker_names();
    else {
        view = clone_object("/obj/lockerview");
        if (!view->load(who)) {
            destruct(view);
            return notify_fail("/daemon/message_d"->text("wizard_there_is_no_such3", ({  })) + "\n");
        }
        names = view->names();
        destruct(view);
    }
    write(sizeof(names) ? "/daemon/message_d"->text("wizard_s_locker", ({ capitalize(who) })) + "\n" : "/daemon/message_d"->text("wizard_s_locker_is_empty", ({ capitalize(who) })) + "\n");
    foreach (string entry in names)
        write("  " + entry + "\n");
    return 1;
}

private int unmute_cmd(string who) {
    if (!is_staff())
        return 0;
    "/daemon/mod_d"->audit(name, "unmute", who);
    if (!who || !"/obj/chat"->muted_for(lower_case(who)))
        return notify_fail("/daemon/message_d"->text("wizard_that_player_is_not", ({  })) + "\n");
    who = lower_case(who);
    "/obj/chat"->set_mute(who, 0);
    write("/daemon/message_d"->text("wizard_can_speak_again", ({ capitalize(who) })) + "\n");
    if (find_player(who))
        "/daemon/message_d"->send(find_player(who), "wizard_you_can_speak_again", ({ }));
    return 1;
}

private int mutes_cmd(string arg) {
    string *names;
    if (!is_staff())
        return 0;
    names = "/obj/chat"->query_muted();
    if (!sizeof(names))
        write("/daemon/message_d"->text("wizard_nobody_is_muted", ({  })) + "\n");
    foreach (string who in names)
        write("/daemon/message_d"->text("wizard_min_left", ({ capitalize(who), ("/obj/chat"->muted_for(who) + 59) / 60 })) + "\n");
    return 1;
}
