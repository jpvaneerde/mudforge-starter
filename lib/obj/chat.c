// The channels: chat (the world), newbie (questions, answered by anyone), market (buying and selling) and ooc.
// Each keeps its last lines across restarts: channel_history in rules.txt says how many.

mixed *lines = ({ });   // the chat channel: ({ time, name, text })
mapping others = ([ ]); // the other channels : lines like the above

// channel : ({ label, style }), from /etc/channels.txt
mapping channels = ([ ]);
// a channel's label in its colour, as this reader sees it; 0 for no such channel
string sample(string channel) { return channels[channel] ? style(channels[channel][0], channels[channel][1], channel) : 0; }
string *query_channels() { return sort_array(keys(channels), 1); }
mapping muted = ([ ]);  // name : when the mute ends

void create() {
    restore_object("/data/chat");
    foreach (string *f in "/daemon/data_d"->table("/etc/channels.txt"))
        channels[f[0]] = ({ f[1], f[2] });
}

// seconds a player still has to stay quiet, or 0
int muted_for(string name) {
    if (!muted[name])
        return 0;
    if (muted[name] > time())
        return muted[name] - time();
    m_delete(muted, name);
    save_object("/data/chat");
    return 0;
}

private int from_admin() {
    object who = previous_object();
    return objectp(who) && strsrch(file_name(who), "/obj/player#") == 0 && "/daemon/mod_d"->is_staff(who->query_name());
}

// hours 0 lifts the mute
void set_mute(string name, int hours) {
    if (!from_admin())
        return;
    if (hours > 0)
        muted[name] = time() + hours * 3600;
    else
        m_delete(muted, name);
    save_object("/data/chat");
}

string *query_muted() {
    string *names = ({ });
    foreach (string name in keys(muted))
        if (muted_for(name))
            names += ({ name });
    return names;
}

// the game's own notice on a channel (a newcomer has arrived)
void announce(string channel, string text) {
    if (!trusted() || !channels[channel])
        return;
    foreach (object listener in users())
        if (listener->query_listening(channel))
            tell_object(listener, style(channels[channel][0], channels[channel][1], channel) + " " + text + "\n");
}

varargs mixed *query_lines(int n, string channel) {
    mixed *all = !channel || channel == "chat" ? lines : others[channel] || ({ });
    int size = sizeof(all);
    return n >= size ? all + ({ }) : all[size - n..size - 1];
}

// only a player object can post, and only under its own name
varargs void post(string text, string channel) {
    object who = previous_object();
    string name, label;
    mixed *all;
    if (!channel)
        channel = "chat";
    if (!objectp(who) || strsrch(file_name(who), "/obj/player#") != 0 || !channels[channel])
        return;
    name = who->query_name();
    string no = "/daemon/event_d"->may("chat", who, channel, text);
    if (no) {
        tell_object(who, no);
        return;
    }
    all = channel == "chat" ? lines : others[channel] || ({ });
    all += ({ ({ time(), name, text }) });
    if (sizeof(all) > "/obj/rules"->tune("channel_history", 100))
        all = all[sizeof(all) - "/obj/rules"->tune("channel_history", 100)..];
    if (channel == "chat")
        lines = all;
    else
        others[channel] = all;
    save_object("/data/chat");
    // staff are marked, so a new player knows whose answer it is
    label = capitalize(name) + ("/daemon/mod_d"->is_staff(name) ? "/daemon/message_d"->text("chat_staff", ({ })) : "");
    foreach (object listener in users())
        if (listener->query_listening(channel) && !listener->ignores(name))
        {
            tell_object(listener, style(channels[channel][0], channels[channel][1], channel) + " " + label + ": " + text + "\n");
            listener->gmcp_channel(channel == "chat" ? "world" : channel, capitalize(name), text);
        }
    "/daemon/event_d"->emit("chat", 0, who, channel, text);
}

private mixed *without(mixed *said, string name) {
    mixed *out = ({ });
    foreach (mixed *line in said)
        if (lower_case(line[1]) != name)
            out += ({ line });
    return out;
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    lines = without(lines, name);
    foreach (string channel in keys(others))
        others[channel] = without(others[channel], name);
    m_delete(muted, name);
    save_object("/data/chat");
}
