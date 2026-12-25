// Talking: the world channel, the other channels, replies and history. Inherited by the player.

int chat_off;
string *channels_off = ({ });
nosave int chatted;
string name;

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
    return "/daemon/message_d"->text("social_h_min", ({ (minutes / 60), (minutes % 60) }));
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
    if (text && member(({ "on", "off" }), lower_case(text)) >= 0)
        text = lower_case(text);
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
        return "/daemon/message_d"->text("social_just_now", ({ }));
    if (seconds < 3600)
        return "/daemon/message_d"->text("social_min_ago", ({ (seconds / 60) }));
    if (seconds < 86400)
        return "/daemon/message_d"->text("social_h_ago", ({ (seconds / 3600) }));
    return "/daemon/message_d"->text("social_days_ago", ({ (seconds / 86400) }));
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

// ---------- channels, socials, ignore, finger, reply ----------
nosave string reply_to;
void set_reply_to(string who) { if (trusted()) reply_to = who; }

private int reply_cmd(string arg) {
    int done;
    if (!reply_to)
        return notify_fail("/daemon/message_d"->text("player_nobody_has_told_you", ({  })) + "\n");
    if (!arg)
        return notify_fail("/daemon/message_d"->text("player_reply_what", ({  })) + "\n");
    answering = 1;
    string err = catch(done = tell_cmd(reply_to + " " + arg));
    answering = 0;
    if (err)
        error(err);
    return done;
}

private int channel_cmd(string text) {
    string channel = query_verb();
    if (text && member(({ "on", "off" }), lower_case(text)) >= 0)
        text = lower_case(text);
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
    string out = "/daemon/message_d"->text("social_channels_type_the_name", ({ })) + "\n";
    foreach (string c in "/obj/chat"->query_channels())
        out += sprintf("  %-8s %s\n", c, query_listening(c) ? "on" : "off");
    write("/daemon/message_d"->text("player_history_channel_shows_what", ({ out })) + "\n");
    return 1;
}

// the engine asks here first whenever something is typed behind a word: is there a thing here that is used with it, a scroll to read, a
// lever to pull (set_use in /std/object)? "name" is the command that the word stands for.
int use_word(string typed, string words, string name) {
    if (!called_by_driver())
        return 0;
    return "/daemon/use_d"->use(this_object(), typed, words, 1) || typed != name && "/daemon/use_d"->use(this_object(), name, words, 1);
}

// may a wizard's thing have this command? Not one of the game's own, outside the wizards' rooms: it would hear what is said, or stop
// people from walking away. (Words that belong to things, such as wield, are another matter.)
int lets_command(string verb) {
    mixed *row = "/daemon/command_d"->row(verb);
    if (is_wizard() || environment() && strsrch(file_name(environment()), "/wizards/") == 0)
        return 1;
    return !(row && row[0] != "object" || member("/daemon/direction_d"->query_verbs(), verb) >= 0 || member(this_object()->own_skills(), verb) >= 0);
}

// the engine asks here when no command took what was typed
int unknown_command(string verb, string arg) {
    string text, way;
    if (!trusted())
        return 0;
    // a way out of this room with a name of its own ("mill"), when no command has that name
    way = environment() ? environment()->way_called(arg ? verb + " " + arg : verb, this_object()) : 0;
    if (way)
        return this_object()->walk_way(way);
    // a wizard's thing in the wrong place, or one to use with a word that nobody knows: it says so
    if ("/daemon/use_d"->use(this_object(), verb, arg, 0))
        return 1;
    if (!"/daemon/social_d"->is_social(verb)) {
        // a word they know, that had nothing to say this time
        int known = "/daemon/command_d"->row(verb) || member("/daemon/direction_d"->query_verbs() + this_object()->own_skills(), verb) >= 0;
        text = known ? 0 : "/daemon/command_d"->near(verb, "/daemon/direction_d"->query_names() + (environment() ? keys(environment()->exits_for(this_object())) : ({ })) + this_object()->own_skills() + "/daemon/social_d"->query_words(), this_object()->is_wizard());
        if (text)
            "/daemon/message_d"->send(this_object(), "player_did_you_mean", ({ text }));
        else
            "/daemon/message_d"->send(this_object(), known && pointerp("/daemon/command_d"->row(verb)) && "/daemon/command_d"->row(verb)[0] == "object" ? "player_not_here" : "engine_what", ({ }));
        return 1;
    }
    if (position == "sleeping") {
        write("/daemon/message_d"->text("player_you_are_asleep", ({  })) + "\n");
        return 1;
    }
    text = "/daemon/social_d"->perform(this_object(), verb, arg);
    if (!text)
        return 0;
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

// level and class, or as much of them as this game has
private string standing(int n, string what) {
    if (!what || what == "" || !"/daemon/config_d"->feature("classes"))
        what = "/daemon/message_d"->text("word_adventurer", ({ }));
    return "/daemon/config_d"->feature("levels") ? "/daemon/message_d"->text("social_level", ({ n, what })) : capitalize(what) + ".";
}

private int finger_cmd(string arg) {
    string who = arg ? lower_case(arg) : 0;
    object p;
    mapping b;
    string out;
    if (!who || !"/daemon/social_d"->exists(who))
        return notify_fail("/daemon/message_d"->text("player_finger_whom_there_is", ({  })) + "\n");
    p = find_player(who);
    if (p && p->unseen_by(this_object()))
        p = 0;
    b = "/daemon/system_d"->first("record_of", ({ who }));
    out = capitalize(who);
    if (p && interactive(p))
        out += "/daemon/message_d"->text("social_is_online_now", ({ ("/daemon/mod_d"->away_note(who) ? "/daemon/message_d"->text("social_away", ({ "/daemon/mod_d"->away_note(who) })) : "") })) + "\n";
    else if (p)
        out += "/daemon/message_d"->text("social_has_lost_their_connection", ({ })) + "\n";
    else if (b)
        out += "/daemon/message_d"->text("social_was_last_seen", ({ ago(time() - b["at"]) })) + "\n";
    else
        out += "/daemon/message_d"->text("social_has_not_been_seen", ({ })) + "\n";
    if (p)
        out += standing(p->query_level(), "/daemon/config_d"->feature("classes") ? p->class_name(p->query_profession()) : "") + "\n";
    else if (b)
        out += standing(b["level"], b["class"]) + "\n";
    out += "/daemon/system_d"->text("finger_lines", ({ who }));
    if (who == query_admin() || "/daemon/mod_d"->is_helper(who))
        out += who == query_admin() ? "/daemon/message_d"->text("social_the_administrator", ({ })) + "\n" : "/daemon/message_d"->text("social_a_helper_on_the", ({ })) + "\n";
    write(out);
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
    write("/daemon/message_d"->text("psocial_what_your_client_reports_nscreen", ({ out, (reader_mode ? "on" : "off"), (colour_off || reader_mode ? "off" : "on") })) + "\n");
    return 1;
}

private int screenreader_cmd(string arg) {
    if (arg != "on" && arg != "off")
        return notify_fail("/daemon/message_d"->text("social_usage_screenreader_on_off", ({ (reader_mode ? "on" : "off") })) + "\n");
    reader_mode = arg == "on";
    reader_set = 1;
    this_object()->use_colours();
    write(reader_mode ? "/daemon/message_d"->text("social_screen_reader_mode_on", ({ })) + "\n" : "/daemon/message_d"->text("social_screen_reader_mode_off", ({ })) + "\n");
    return 1;
}

