// Mail between players, kept on the server so it waits for offline players.
//
//   mail                 list your mail         mail read <n>      mail delete <n | all>
//   mail send <player> <text>
// The game's own services send mail with post(to, from, text), for instance the estate office.

mapping boxes = ([ ]);      // player : ({ ([ "from", "text", "at", "read" ]) })
#define LIMIT "/obj/rules"->tune("mail_box", 30)
#define SEND_PER_HOUR "/obj/rules"->tune("mail_per_hour", 10)
#define SAME_PER_DAY "/obj/rules"->tune("mail_same_per_day", 3)
nosave mapping sent = ([ ]);   // sender : ({ ({ time, to }) ... }) for the last day

private void save() {
    store_sync("mail.boxes", boxes);
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    boxes = store_load("mail.boxes");
    found += sizeof(boxes);
    if (found)
        return;
    old = load_data("mail");
    if (!mapp(old))
        return;
    boxes = mapp(old["boxes"]) ? old["boxes"] : ([ ]);
    save();
}

void create() {
    load_all();
}

void purge(string who) {
    if (trusted() && boxes[who]) {
        map_delete(boxes, who);
        save();
    }
}


int unread(string name) {
    int n;
    foreach (mapping m in boxes[name] || ({ }))
        if (!m["read"])
            n++;
    return n;
}

// for the game's own code
// A letter into a box. The game's own letters (evictions, sales) always arrive: when the box is full
// the oldest letter from a player makes way. A player's letter never pushes anything out.
private int deliver(string to, string from, string text, int game) {
    mixed *box;
    int i;
    if (!"/daemon/social_d"->exists(to) || !stringp(text) || strlen(text) > "/obj/rules"->tune("mail_length", 400))
        return 0;
    box = boxes[to] || ({ });
    if (sizeof(box) >= LIMIT) {
        if (!game)
            return 0;
        for (i = 0; i < sizeof(box); i++)
            if (!box[i]["game"])
                break;
        if (i == sizeof(box))
            i = 0;      // all of it is the game's own: the oldest goes
        box = box[0..i - 1] + box[i + 1..sizeof(box) - 1];
    }
    boxes[to] = box + ({ ([ "from": from, "text": text, "at": time(), "read": 0, "game": game ]) });
    save();
    if (find_player(to))
        "/daemon/message_d"->send(find_player(to), "mail_new", ({ capitalize(from) }));
    "/daemon/event_d"->emit("mail", 0, to, from, text);
    return 1;
}

// the game's services
int post(string to, string from, string text) {
    if (!trusted())
        return 0;
    return deliver(to, from, text, 1);
}

// what stops one player from flooding another: an answer, or 0 when the letter may go
private string too_many(string name, string to) {
    mixed *recent = ({ });
    int hour, same;
    foreach (mixed *s in sent[name] || ({ }))
        if (s[0] > time() - 86400) {
            recent += ({ s });
            if (s[0] > time() - 3600)
                hour++;
            if (s[1] == to)
                same++;
        }
    sent[name] = recent;
    if (hour >= SEND_PER_HOUR)
        return "/daemon/message_d"->text("mail_you_have_sent_letters_in", ({ SEND_PER_HOUR })) + "\n";
    if (same >= SAME_PER_DAY)
        return "/daemon/message_d"->text("mail_you_have_written_to_times", ({ capitalize(to), SAME_PER_DAY })) + "\n";
    return 0;
}

// at login
void on_login(object who) {
    int n = unread(who->query_name());
    if (trusted() && n)
        "/daemon/message_d"->send(who, "mail_unread", ({ n }));
}

string command(object who, string arg) {
    string name, verb, rest, to, text, out;
    int n;
    mixed *box;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    name = who->query_name();
    box = boxes[name] || ({ });
    if (!arg)
        arg = "";
    if (sscanf(arg, "%s %s", verb, rest) != 2) {
        verb = arg;
        rest = 0;
    }
    switch (verb) {
    case "":
        if (!sizeof(box))
            return "/daemon/message_d"->text("mail_you_have_no_mail_send", ({  })) + "\n";
        out = "/daemon/message_d"->text("mail_your_mail_read_one", ({ })) + "\n";
        for (n = 0; n < sizeof(box); n++)
            out += sprintf("  %2d %s %-10s %s\n", n + 1, box[n]["read"] ? " " : "*", capitalize(box[n]["from"]),
                strlen(box[n]["text"]) > 40 ? box[n]["text"][0..39] + "..." : box[n]["text"]);
        return out;
    case "read":
        if (!rest || sscanf(rest, "%d", n) != 1 || n < 1 || n > sizeof(box))
            return "/daemon/message_d"->text("mail_read_which_give_a_number", ({  })) + "\n";
        box[n - 1]["read"] = 1;
        save();
        return "/daemon/message_d"->text("mail_read", ({ capitalize(box[n - 1]["from"]), (time() - box[n - 1]["at"]) / 60, box[n - 1]["text"] })) + "\n";
    case "delete":
        if (rest && "/daemon/message_d"->is_word(rest, "word_all")) {
            boxes[name] = ({ });
            save();
            return "/daemon/message_d"->text("mail_your_mail_is_cleared", ({  })) + "\n";
        }
        if (!rest || sscanf(rest, "%d", n) != 1 || n < 1 || n > sizeof(box))
            return "/daemon/message_d"->text("mail_delete_which_a_number_or", ({  })) + "\n";
        {
            mixed *kept = ({ });
            int i;
            for (i = 0; i < sizeof(box); i++)
                if (i != n - 1)
                    kept += ({ box[i] });
            boxes[name] = kept;
        }
        save();
        return "/daemon/message_d"->text("mail_deleted", ({ })) + "\n";
    case "send":
        if (!rest || sscanf(rest, "%s %s", to, text) != 2)
            return "/daemon/message_d"->text("mail_usage_mail_send_player_text", ({  })) + "\n";
        to = lower_case(to);
        if (!"/daemon/social_d"->exists(to))
            return "/daemon/message_d"->text("mail_there_is_no_player_called", ({ to })) + "\n";
        if (strlen(text) > "/obj/rules"->tune("mail_length", 400))
            return "/daemon/message_d"->text("mail_up_to_characters", ({  })) + "\n";
        if ("/obj/chat"->muted_for(name))
            return "/daemon/message_d"->text("mail_you_are_muted_and_can", ({  })) + "\n";
        if (to == name)
            return "/daemon/message_d"->text("mail_write_to_someone_else", ({  })) + "\n";
        if ((out = too_many(name, to)))
            return out;
        if ("/daemon/social_d"->ignores(to, name))
            return "/daemon/message_d"->text("mail_does_not_want_your_mail", ({ capitalize(to) })) + "\n";
        if (!deliver(to, name, text, 0))
            return "/daemon/message_d"->text("mail_s_mailbox_is_full", ({ capitalize(to) })) + "\n";
        sent[name] = (sent[name] || ({ })) + ({ ({ time(), to }) });
        return "/daemon/message_d"->text("mail_sent_to", ({ capitalize(to) })) + "\n";
    }
    return "/daemon/message_d"->text("mail_mail_mail_mail_read", ({ })) + "\n";
}

// for the administrator
string mailpurge(object who, string arg) {
    string t = "/daemon/admin_d"->a_name(arg);
    if (!"/daemon/admin_d"->is_admin(who))
        return 0;
    if (!t)
        return "/daemon/message_d"->text("admin_mailpurge_player", ({  })) + "\n";
    purge(t);
    "/daemon/mod_d"->audit(who->query_name(), "mailpurge", t);
    return "/daemon/message_d"->text("admin_cleared_the_mailbox_of", ({ capitalize(t) })) + "\n";
}

string stat_lines(string name) { return "/daemon/message_d"->text("admin_mail_waiting_unread", ({ unread(name) })) + "\n"; }

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(boxes, name);
    // what they wrote to others is not theirs to take back, but their name comes off it
    foreach (string who in keys(boxes))
        foreach (mapping letter in boxes[who])
            if (lower_case(letter["from"]) == name)
                letter["from"] = "/daemon/message_d"->text("word_erased", ({ }));
    m_delete(sent, name);
    save();
}
