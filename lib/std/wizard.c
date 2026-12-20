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

// Everyone gets these; each one refuses players without the right.
void wizard_commands() {
    foreach (string verb in ({ "clone", "update", "goto", "ls", "cat", "mkdir", "rm", "ed", "promote", "shutdown", "dig", "describe", "addmob", "additem", "unstock", "undig", "title", "advance", "setclass", "threat", "aggro", "mute", "unmute", "mutes", "resetpw", "lockerof", "ban", "unban", "bans", "worldevent", "audit", "wizhall", "invis", "vis", "qedit", "shedit", "redit", "tinkers" }))
        add_action(verb + "_cmd", verb);
    // the administrator's and the helpers' tools live in /daemon/admin_d
    foreach (string verb in ({ "stat", "disconnect", "announce", "reports", "summon", "setgold", "giveitem", "takeitem", "houses", "evicthouse", "clanadmin", "auctionadmin", "mailpurge", "economy", "saveall", "errors", "helper", "banip", "unbanip", "ipbans" }))
        add_action("staff_cmd", verb);
    add_action("demote_cmd", "demote");
    add_action("olc_cmd", "medit");
    add_action("olc_cmd", "oedit");
}

// the online editors for monsters and items
private int olc_cmd(string arg) {
    string out;
    if (!is_wizard())
        return 0;
    out = query_verb() == "medit" ? "/obj/olc"->medit(arg) : "/obj/olc"->oedit(arg);
    write(out || "You can't do that.\n");
    return 1;
}

private int is_staff() { return "/daemon/mod_d"->is_staff(name); }

private int staff_cmd(string arg) {
    string out;
    if (!is_staff())
        return 0;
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
        return notify_fail("Demote which online wizard?\n");
    if (target == this_object())
        return notify_fail("You are the administrator.\n");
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
    tell_object(this_object(), "You are no longer a wizard.\n");
    tell_object(previous_object(), capitalize(name) + " is no longer a wizard.\n");
}

private int is_admin() { return name == query_admin(); }

// Only the admin's own character may promote.
void make_wizard(string rank) {
    if (previous_object() != find_player(query_admin()))
        return;
    wizard = 1;
    builder = rank == "builder";
    mkdir("/wizards/" + name);
    write("Promoted " + name + " to " + (builder ? "builder" : "wizard") + ".\n");
    tell_object(this_object(), "You are now a " + (builder ? "builder" : "wizard") + ". Your directory is " + OWN + "\n");
}

// Turns what was typed into a full path, or 0 if it is off limits.
private string path_of(string arg) {
    if (!arg)
        arg = "";
    if (strsrch(arg, "/") != 0)
        arg = OWN + arg;
    if (strsrch(arg, "..") != -1)
        return 0;
    if (name != query_admin() && strsrch(arg, OWN) != 0) {
        write("You can only use files under " + OWN + "\n");
        return 0;
    }
    return arg;
}

private int clone_cmd(string arg) {
    string path;
    object ob;
    mixed err;
    if (!is_wizard())
        return 0;
    if (builder && name != query_admin())
        return notify_fail("Builders use the online editors: dig, describe, addmob, additem, medit, oedit.\n");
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
        write("Cloned " + file_name(ob) + "\n");
    }
    return 1;
}

private int update_cmd(string arg) {
    string path;
    mixed err;
    if (!is_wizard())
        return 0;
    if (builder && name != query_admin())
        return notify_fail("Builders use the online editors: dig, describe, addmob, additem, medit, oedit.\n");
    path = path_of(arg);
    if (!path)
        return 1;
    err = catch(update(path));
    write(err ? err + "\n" : "Updated " + path + "\n");
    return 1;
}

// the wizards' hall: where the staff meet; the stair up is the administrator's
// where the wandering tinker bands are camped; the administrator can send them on
private int tinkers_cmd(string arg) {
    if (!is_wizard())
        return 0;
    if (arg == "move") {
        if (!is_admin())
            return notify_fail("Only the administrator can move the bands.\n");
        "/daemon/mod_d"->audit(name, "tinkers", "move");
        "/daemon/tinker_d"->move_all();
    }
    write("/daemon/tinker_d"->report());
    return 1;
}

private int wizhall_cmd(string arg) {
    if (!is_wizard())
        return 0;
    move_object("/area/wizhall/room/hall");
    command_look();
    return 1;
}

private int goto_cmd(string path) {
    if (!is_wizard())
        return 0;
    if (!path)
        return notify_fail("Go to which room?\n");
    // the administrator can also go to a player: goto <name>
    if (is_admin() && strsrch(path, "/") < 0) {
        object who = find_player(lower_case(path));
        if (!who || !environment(who))
            return notify_fail("There is no player " + path + " in the game.\n");
        "/daemon/mod_d"->audit(name, "goto", path);
        move_object(environment(who));
        command_look();
        return 1;
    }
    if (strsrch(path, "/") != 0)
        return notify_fail("Give a room's path, such as /area/demo/room/inn" + (is_admin() ? ", or a player's name" : "") + ".\n");
    if (catch(move_object(path))) {
        write("There is no room " + path + ".\n");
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
    if (!path || !arg)
        return 1;
    text = read_file(path);
    write(text ? text : "No such file.\n");
    return 1;
}

private int mkdir_cmd(string arg) {
    string path;
    if (!is_wizard())
        return 0;
    if (builder && name != query_admin())
        return notify_fail("Builders use the online editors: dig, describe, addmob, additem, medit, oedit.\n");
    path = path_of(arg);
    if (path && arg)
        write(mkdir(path) ? "Created.\n" : "Could not create it.\n");
    return 1;
}

private int rm_cmd(string arg) {
    string path;
    if (!is_wizard())
        return 0;
    if (builder && name != query_admin())
        return notify_fail("Builders use the online editors: dig, describe, addmob, additem, medit, oedit.\n");
    path = path_of(arg);
    if (path && arg)
        write(rm(path) ? "Removed.\n" : "Could not remove it.\n");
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
    "/daemon/mod_d"->audit(name, "shutdown", arg);
    if (arg == "cancel") {
        write(daemon->cancel() ? "Cancelled.\n" : "No restart is planned.\n");
        return 1;
    }
    if (arg && arg != "now") {
        if (sscanf(arg, "%d %s", seconds, why) < 1)
            return notify_fail("Usage: shutdown [now | cancel | <seconds> [reason]]\n");
        if (!daemon->start(seconds, why))
            return notify_fail("Give a number of seconds from 1 to 3600.\n");
        write("The game restarts in " + seconds + " seconds. 'shutdown cancel' calls it off.\n");
        return 1;
    }
    write("Shutting down.\n");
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
    write("/daemon/mod_d"->unban(this_object(), arg));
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
    "/daemon/mod_d"->audit(name, "worldevent", arg);
    write("/daemon/world_event_d"->command(arg));
    return 1;
}
private int audit_cmd(string arg) {
    if (!is_admin())
        return 0;
    write(read_file("/data/log/admin.log") ? tail_text(read_file("/data/log/admin.log"), 20) : "Nothing logged yet.\n");
    return 1;
}
private string tail_text(string text, int lines) {
    string *rows = explode(text, "\n");
    string out = "";
    int i;
    for (i = sizeof(rows) > lines ? sizeof(rows) - lines : 0; i < sizeof(rows); i++)
        out += rows[i] + "\n";
    return out;
}

private int qedit_cmd(string arg) {
    string out;
    if (!is_wizard())
        return 0;
    out = "/obj/qedit"->qedit(arg);
    write(out || "You can't do that.\n");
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
            return notify_fail("You are already invisible.\n");
        invisible = 1;
        "/daemon/mod_d"->audit(name, "invis", "");
        write("You are invisible. Players can't see you in rooms, in 'who' or by name. 'vis' shows you again.\n");
    } else {
        if (!invisible)
            return notify_fail("You are not invisible.\n");
        invisible = 0;
        write("You are visible again.\n");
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
    if (rank != "wizard" && rank != "builder")
        return notify_fail("Usage: promote <player> [builder|wizard]\n");
    if (who)
        target = find_player(lower_case(who));
    if (!target)
        return notify_fail("Promote which online player?\n");
    target->make_wizard(rank);
    return 1;
}

// ---------- line editor ----------

private int ed_cmd(string arg) {
    string path;
    mixed text;
    if (!is_wizard())
        return 0;
    if (builder && name != query_admin())
        return notify_fail("Builders use the online editors: dig, describe, addmob, additem, medit, oedit.\n");
    path = path_of(arg);
    if (!path || !arg)
        return notify_fail("Edit which file?\n");
    ed_file = path;
    text = read_file(path);
    ed_lines = text ? explode(text, "\n") : ({ });
    if (sizeof(ed_lines) && ed_lines[<1] == "")
        ed_lines = ed_lines[0..<2];
    ed_dirty = 0;
    write(sprintf("Editing %s, %d lines. Type h for help.\n:", path, sizeof(ed_lines)));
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
        write("p  print\na  append at the end\ni N  insert before line N\n"
              "c N  replace line N\nd N  delete line N\nw  save\n"
              "q  quit\nQ  quit without saving\n"
              "Finish typed text with a single . on its own line.\n");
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
            write("No such line.\n");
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
            write("No such line.\n");
            break;
        }
        // arrays are rebuilt by position, because - would drop every equal line
        ed_lines = ed_lines[0..n - 2] + ed_lines[n..];
        ed_dirty = 1;
        break;
    case "w":
        if (write_file(ed_file, implode(ed_lines, "\n") + "\n", 1)) {
            ed_dirty = 0;
            write("Saved.\n");
        } else {
            write("Could not save.\n");
        }
        break;
    case "q":
        if (ed_dirty) {
            write("Unsaved changes: w to save, Q to discard.\n");
            break;
        }
        write("Left the editor.\n");
        return;
    case "Q":
        write("Left the editor.\n");
        return;
    default:
        write("Unknown. h for help.\n");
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
    string dir, title;
    if (!is_wizard())
        return 0;
    if (!arg || sscanf(arg, "%s %s", dir, title) != 2)
        return notify_fail("Usage: dig <direction> <room name>\n");
    write("/obj/builder"->dig(dir, title));
    return 1;
}

private int describe_cmd(string text) {
    if (!is_wizard())
        return 0;
    if (!text)
        return notify_fail("Describe this room as what?\n");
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
    if (!arg || sscanf(arg, "%s %d", who, n) != 2 || !(target = find_player(who)))
        return notify_fail("Usage: advance <player> <level>\n");
    target->set_level(n);
    write("Done.\n");
    return 1;
}

private int setclass_cmd(string arg) {
    string who, id;
    object target;
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "setclass", arg);
    if (!arg || sscanf(arg, "%s %s", who, id) != 2 || !(target = find_player(who)))
        return notify_fail("Usage: setclass <player> <class>\n");
    target->set_profession(id);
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
        return notify_fail("Show the threat of which monster?\n");
    table = target->query_threat();
    write("Mode: " + target->query_aggro() + "\n");
    foreach (string id in keys(table))
        write(sprintf("  %s: %d%s\n", id, table[id], target->query_attacker() == find_player(id) ? " <- target" : ""));
    return 1;
}

// changes how one monster picks targets, until it dies
private int aggro_cmd(string arg) {
    string what, mode;
    object target;
    if (!is_wizard())
        return 0;
    if (arg && sscanf(arg, "%s %s", what, mode) == 2)
        target = present(what, environment());
    if (!target || !target->query_kind() || member(({ "threat", "first", "weakest", "random", "off", "default" }), mode) < 0)
        return notify_fail("Usage: aggro <monster> threat|first|weakest|random|off|default\n");
    target->set_aggro(mode);
    write(capitalize(target->short()) + " now uses: " + target->query_aggro() + "\n");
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
        return notify_fail("Usage: mute <player> <hours, 1 to 8760>\n");
    who = lower_case(who);
    if (who == name || who == query_admin() || !sizeof(regexp(({ who }), "^[a-z]+$")) || !find_player(who) && !read_file("/data/players/" + who + ".o"))
        return notify_fail("There is no such player to mute.\n");
    "/obj/chat"->set_mute(who, hours);
    write(capitalize(who) + " is muted for " + hours + " h.\n");
    if (find_player(who))
        tell_object(find_player(who), "You have been muted for " + hours + " h.\n");
    return 1;
}

// ----- password reset, admin only -----

private int resetpw_cmd(string who) {
    if (!is_admin())
        return 0;
    "/daemon/mod_d"->audit(name, "resetpw", who);
    if (!who)
        return notify_fail("Usage: resetpw <player>\n");
    who = lower_case(who);
    if (who == name || !sizeof(regexp(({ who }), "^[a-z]+$")) || !find_player(who) && !read_file("/data/players/" + who + ".o") && !"/daemon/acct_d"->admin_chars_of(who))
        return notify_fail("There is no such player or account to reset.\n");
    reset_who = who;
    write("Temporary password for " + (!"/daemon/acct_d"->admin_chars_of(who) ? "" : "account ") + capitalize(who) + " (8 or more characters): ");
    input_to("reset_entered", 1);
    return 1;
}

private void reset_entered(string password) {
    if (strlen(password) < 8) {
        write("Too short. Nothing changed.\n");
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
                tell_object(target, "Your account password was reset by the admin.\n");
                target->leave();
            }
        }
        tell_object(this_object(), "Account " + capitalize(reset_who) + " must sign in with that password and then choose a new one.\n");
        reset_who = 0;
        return;
    }
    if (!"/obj/accounts"->set_temporary(reset_who, hash))
        return;
    // whoever is using the character now is logged out
    target = find_player(reset_who);
    if (target) {
        tell_object(target, "Your password was reset by the admin.\n");
        target->leave();
    }
    tell_object(this_object(), capitalize(reset_who) + " must log in with that password and then choose a new one.\n");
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
        return notify_fail("Usage: lockerof <player>\n");
    who = lower_case(who);
    if (!sizeof(regexp(({ who }), "^[a-z]+$")))
        return notify_fail("There is no such player.\n");
    if (find_player(who))
        names = find_player(who)->query_locker_names();
    else {
        view = clone_object("/obj/lockerview");
        if (!view->load(who)) {
            destruct(view);
            return notify_fail("There is no such player.\n");
        }
        names = view->names();
        destruct(view);
    }
    write(sizeof(names) ? capitalize(who) + "'s locker:\n" : capitalize(who) + "'s locker is empty.\n");
    foreach (string entry in names)
        write("  " + entry + "\n");
    return 1;
}

private int unmute_cmd(string who) {
    if (!is_staff())
        return 0;
    "/daemon/mod_d"->audit(name, "unmute", who);
    if (!who || !"/obj/chat"->muted_for(lower_case(who)))
        return notify_fail("That player is not muted.\n");
    who = lower_case(who);
    "/obj/chat"->set_mute(who, 0);
    write(capitalize(who) + " can speak again.\n");
    if (find_player(who))
        tell_object(find_player(who), "You can speak again.\n");
    return 1;
}

private int mutes_cmd(string arg) {
    string *names;
    if (!is_staff())
        return 0;
    names = "/obj/chat"->query_muted();
    if (!sizeof(names))
        write("Nobody is muted.\n");
    foreach (string who in names)
        write(sprintf("  %s: %d min left\n", capitalize(who), ("/obj/chat"->muted_for(who) + 59) / 60));
    return 1;
}
