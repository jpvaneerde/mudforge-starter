// Socials: smile, wave, bow... alone or at someone here. Plus emote, for anything else.
//   <social> [player or monster here]      emote <text>      socials
// In the messages %n is who does it and %t whom it is done to.

mapping socials = ([ ]);   // name : ({ alone to you, alone to the room, to you, to them, to the room }), from /etc/socials.txt

mapping ignoring = ([ ]);   // player : ({ names they ignore })

// is there a character of this name, online or saved?
int exists(string name) {
    return stringp(name) && sizeof(regexp(({ name }), "^[a-z]{2,16}$")) &&
        (find_player(name) || file_exists("/data/players/" + name + ".o"));
}

void create() {
    ignoring = store_load("social.ignoring");
    foreach (string *f in "/daemon/data_d"->table("/etc/socials.txt"))
        socials[f[0]] = map_array(f[1..5], (: $1 == "" ? 0 : $1 :));
}

// whether `who` does not want to hear from `from`. The staff can always be heard.
int ignores(string who, string from) {
    if ("/daemon/mod_d"->is_staff(from))
        return 0;
    return ignoring[who] && member(ignoring[who], from) >= 0;
}

string ignore(object who, string arg) {
    string me;
    string *list;
    if (!trusted() || !objectp(who))
        return 0;
    me = who->query_name();
    list = ignoring[me] || ({ });
    if (!arg || arg == "")
        return sizeof(list) ? "/daemon/message_d"->text("social_you_ignore", ({ implode(map_array(sort_array(list, 1), (: capitalize($1) :)), ", ") })) + "\n" : "/daemon/message_d"->text("social_you_ignore_nobody_ignore", ({ })) + "\n";
    arg = lower_case(arg);
    if (member(list, arg) >= 0) {
        ignoring[me] = list - ({ arg });
        if (!sizeof(ignoring[me]))
            m_delete(ignoring, me);
        store_sync("social.ignoring", ignoring);
        return "/daemon/message_d"->text("social_you_hear_again", ({ capitalize(arg) })) + "\n";
    }
    if (arg == me)
        return "/daemon/message_d"->text("social_you_can_t_ignore_yourself", ({  })) + "\n";
    if ("/daemon/mod_d"->is_staff(arg))
        return "/daemon/message_d"->text("social_the_staff_can_t_be", ({  })) + "\n";
    if (!"/daemon/social_d"->exists(arg))
        return "/daemon/message_d"->text("social_there_is_no_such_player", ({  })) + "\n";
    if (sizeof(list) >= "/obj/rules"->tune("ignore_most", 50))
        return "/daemon/message_d"->text("social_you_ignore_people_already", ({ sizeof(list) })) + "\n";
    ignoring[me] = list + ({ arg });
    store_sync("social.ignoring", ignoring);
    return "/daemon/message_d"->text("social_you_ignore_ignore_again_hears", ({ capitalize(arg), arg })) + "\n";
}

string *query_socials() { return sort_array(keys(socials), 1); }
int is_social(string verb) { return socials[verb] ? 1 : 0; }

private string called(object ob) { return ob->query_invisible() ? "/daemon/message_d"->text("word_someone", ({ })) : ob->is_player() ? capitalize(ob->query_name()) : ob->short(); }

private string fill(string text, object who, object target) {
    text = replace_string(text, "%n", called(who));
    if (target)
        text = replace_string(text, "%t", target == who ? "/daemon/message_d"->text("word_yourself", ({ })) : called(target));
    return text;
}

string *query_words() { return keys(socials); }

// The player object hands each typed social here. 0 = not a social.
string perform(object who, string verb, string arg) {
    mixed *s = socials[verb];
    object room, target;
    string no;
    if (!trusted() || !s || !objectp(who) || !(room = environment(who)))
        return 0;
    if (arg && arg != "") {
        target = present(lower_case(arg), room);
        if (!target || !living(target) || target != who && target->query_invisible() && !"/daemon/message_d"->sees_unseen(who))
            return "/daemon/message_d"->text("social_there_is_no_here", ({ arg })) + "\n";
        if (target->is_player() && target->ignores(who->query_name()))
            return "/daemon/message_d"->text("social_is_not_listening_to_you", ({ capitalize(target->short()) })) + "\n";
        if ((no = "/daemon/event_d"->may("social", who, verb, target)))
            return no;
        tell_room(room, fill(s[4], who, target) + "\n", ({ who, target }));
        if (target != who)
            tell_object(target, fill(s[3], who, target) + "\n");
        tell_object(who, fill(s[2], who, target) + "\n");
        "/daemon/event_d"->emit("social", room, who, verb, target);
        return "";
    }
    if ((no = "/daemon/event_d"->may("social", who, verb, 0)))
        return no;
    if (s[1])
        tell_room(room, fill(s[1], who, 0) + "\n", ({ who }));
    tell_object(who, s[0] + "\n");
    "/daemon/event_d"->emit("social", room, who, verb, 0);
    return "";
}

string emote(object who, string text) {
    if (!trusted() || !objectp(who) || !environment(who))
        return 0;
    if (!text || text == "")
        return "/daemon/message_d"->text("social_emote_what_for_example_emote", ({  })) + "\n";
    if (strlen(text) > 200)
        text = text[0..199];
    string no = "/daemon/event_d"->may("emote", who, text);
    if (no)
        return no;
    tell_room(environment(who), called(who) + " " + text + "\n", ({ who }));
    tell_object(who, "/daemon/message_d"->text("social_you_emote", ({ capitalize(who->query_name()), text })) + "\n");
    "/daemon/event_d"->emit("emote", environment(who), who, text);
    return "";
}

string list() {
    string *names = query_socials();
    string out = "/daemon/message_d"->text("social_socials_alone_or_at", ({ sizeof(names) })) + "\n";
    int i;
    for (i = 0; i < sizeof(names); i++)
        out += sprintf("%-11s%s", names[i], i % 7 == 6 ? "\n" : "");
    return "/daemon/message_d"->text("social_nand_emote_text_for_anything", ({ out })) + "\n";
}

// everything about someone who is erased (the administrator's 'erase')
void forget_player(string name) {
    if (!trusted())
        return;
    m_delete(ignoring, name);
    foreach (string who in keys(ignoring)) {
        ignoring[who] -= ({ name });
        if (!sizeof(ignoring[who]))
            m_delete(ignoring, who);
    }
    store_sync("social.ignoring", ignoring);
}
