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
    if (!who || !"/daemon/social_d"->exists(who))
        return notify_fail("/daemon/message_d"->text("player_finger_whom_there_is", ({  })) + "\n");
    p = find_player(who);
    b = "/daemon/system_d"->ask("achievement_d", "board_of", ({ who }));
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
    clan = "/daemon/system_d"->ask("clan_d", "clan_of", ({ who }));
    if (clan)
        out += "Member of " + "/daemon/system_d"->ask("clan_d", "clan_title", ({ clan })) + ".\n";
    if ("/daemon/mod_d"->is_staff(who))
        out += who == query_admin() ? "The administrator.\n" : "A helper on the staff.\n";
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
    "/daemon/message_d"->send(this_object(), "player_colour_is", ({ arg }));
    return 1;
}

