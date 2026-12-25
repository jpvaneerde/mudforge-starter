// What players shape for themselves: shortcuts, the prompt and the score, colours, a description and the language. Inherited by the player.
// The limits are in /etc/rules.txt (alias_most, alias_commands, prompt_length, description_length).

string name;
int xp, gold;
mapping aliases = ([ ]);        // word : what it stands for
int prompt_on;                  // 'prompt on': a status prompt before each input
string prompt_own;              // their own prompt, or 0
string score_layout;            // a name of /etc/score.txt, "own", or 0
string score_own;
mapping colour_own = ([ ]);     // a colour of colours.txt or a channel : their style for it, "" for plain
int colour_off;
string wrap_own;
int reader_mode;
string description;
string language;                // a folder of /lang, or 0 for the game's own

string query_language();
private string say_it(string key, mixed *args) { return "/daemon/message_d"->text(key, args) + "\n"; }
// what is typed after a command, with the first word in small letters: 'Short' is 'short', 'own Hello' keeps its capital
// (and a word that stands for another there: subcommands.txt, or "auction sell|verkoop" in a language's commands.txt)
private string low_first(string arg) {
    int at = strsrch(arg, " ");
    string first = lower_case(at < 0 ? arg : arg[0..at - 1]);
    first = "/daemon/message_d"->command_in(query_language(), query_verb() + " " + first) || "/daemon/command_d"->sub(query_verb(), first);
    return at < 0 ? first : first + arg[at..];
}

private int most(string key, int usual) { return "/obj/rules"->tune(key, usual); }

// typed text, kept to one line of ordinary characters
private string tidy(string text) {
    string out = "";
    for (int i = 0; i < strlen(text); i += 1)
        if (text[i] >= 32 && text[i] != 127)
            out += text[i..i];
    return trim(out);
}

// ----- shortcuts -----

// the driver asks this for every line typed: the commands it stands for. A shortcut is not looked for inside another.
string *expand_line(string line) {
    string *words = explode(line, " ") - ({ "" });
    string *out = ({ });
    string text, rest;
    if (!sizeof(words))
        return ({ line });
    if (!aliases[words[0]]) {
        // 'hello   is say hello: a sign that is one of a command's words needs no space after it
        if (strlen(words[0]) > 1 && "/daemon/command_d"->is_sign(line[0..0]))
            return ({ line[0..0] + " " + line[1..] });
        // go north
        if (sizeof(words) == 2 && this_object()->command_word(words[0]) == "go") {
            text = this_object()->command_word(words[1]);
            if (member("/daemon/direction_d"->query_verbs(), text) >= 0)
                return ({ words[1] });
        }
        return ({ line });
    }
    text = aliases[words[0]];
    rest = implode(words[1..], " ");
    if (strsrch(text, "$") < 0 && rest != "")
        text += " $*";
    foreach (string part in explode(text, ";")) {
        for (int i = 1; i <= 9; i += 1)
            if (strsrch(part, "$" + i) >= 0)
                part = replace_string(part, "$" + i, i < sizeof(words) ? words[i] : "");
        part = trim(replace_string(part, "$*", rest));
        if (part != "")
            out += ({ part });
    }
    return out;
}

private int alias_cmd(string arg) {
    string word, text;
    if (!arg) {
        if (!sizeof(keys(aliases)))
            write(say_it("alias_none", ({ })));
        foreach (string one in sort_array(keys(aliases), 1))
            write(say_it("alias_line", ({ one, aliases[one] })));
        write(say_it("alias_help", ({ })));
        return 1;
    }
    if (sscanf(arg, "%s %s", word, text) != 2)
        return notify_fail(aliases[arg] ? say_it("alias_line", ({ arg, aliases[arg] })) : say_it("alias_help", ({ })));
    text = tidy(text);
    if (!sizeof(regexp(({ word }), "^[a-zA-Z0-9]{1,16}$")) || member(({ "alias", "unalias" }), "/daemon/command_d"->canonical(word)) >= 0)
        return notify_fail(say_it("alias_bad_word", ({ })));
    if (strlen(text) > 200)
        return notify_fail(say_it("personal_too_long", ({ 200 })));
    if (sizeof(explode(text, ";")) > most("alias_commands", 5))
        return notify_fail(say_it("alias_too_much", ({ most("alias_commands", 5) })));
    if (!aliases[word] && sizeof(keys(aliases)) >= most("alias_most", 40))
        return notify_fail(say_it("alias_too_many", ({ most("alias_most", 40) })));
    aliases[word] = text;
    write(say_it("alias_set", ({ word, text })));
    return 1;
}

private int unalias_cmd(string arg) {
    if (!arg || !aliases[arg])
        return notify_fail(say_it("alias_no_such", ({ arg || "" })));
    map_delete(aliases, arg);
    write(say_it("alias_gone", ({ arg })));
    return 1;
}

// ----- the prompt and the score -----

// the first colour tag in a player's text that this game does not have, or 0
private string bad_tag(string text) {
    foreach (string id in "/daemon/pool_d"->query_ids())
        text = replace_string(text, "%{" + id + "}", "");
    foreach (string part in explode(" " + text, "{")[1..]) {
        int end = strsrch(part, "}");
        if (end < 0 || part[0..end - 1] != "/" && !"/daemon/message_d"->style_of(part[0..end - 1]))
            return "{" + (end < 0 ? part : part[0..end]);
    }
    return 0;
}

// what a sign in a prompt or a score stands for (they are listed in /etc/score.txt)
private string sign(int c) {
    object foe = query_attacker();
    int next;
    switch (c) {
    case 'h': return "" + (query_hp() < 0 ? 0 : query_hp());
    case 'H': return "" + query_max_hp();
    case 'm': return "" + query_mana();
    case 'M': return "" + query_max_mana();
    case 'p': return pool_text(1);
    case 'P': return capitalize(pool_text(0));
    case 'a': return "" + query_armour();
    case 'l': return "" + query_level();
    case 'x': return "" + xp;
    case 'X':
        next = query_level() < "/obj/rules"->query_max_level() ? "/obj/rules"->xp_for(query_level() + 1) - xp : 0;
        return "" + (next < 0 ? 0 : next);
    case 'N': return this_object()->next_level_text();
    case 'T': return this_object()->score_title();
    case 'k': return this_object()->people_and_class();
    case 'n': return capitalize(name);
    case 'g': return "/daemon/money_d"->bare(gold);
    case 'W': return "/daemon/money_d"->word();
    case 'r': return environment() ? environment()->short() : "";
    case 't': return sprintf("%02d:%02d", "/daemon/time_d"->query_hour(), "/daemon/time_d"->query_minute());
    case 'w': return "/daemon/time_d"->query_weather();
    case 'f': return foe && environment(foe) == environment() ? foe->query_hp() * 100 / foe->query_max_hp() + "%" : "-";
    case 's': return "/daemon/system_d"->text("score_lines", ({ this_object() }));
    case '%': return "%";
    }
    return "%" + sprintf("%c", c);
}

private string fill_signs(string text) {
    string out = "";
    int at;
    while ((at = strsrch(text, "%")) >= 0 && at + 1 < strlen(text)) {
        int end = text[at + 1] == '{' ? strsrch(text, "}") : -1;
        if (at > 0)
            out += text[0..at - 1];
        if (end > at) {
            out += query_pool(text[at + 2..end - 1]);
            text = text[end + 1..];
        } else {
            out += sign(text[at + 1]);
            text = text[at + 2..];
        }
    }
    return out + text;
}

// %{rage} is a pool and {good} a colour: the pools step aside while the colours are put in
private string shape(string text) {
    text = replace_string(text, "%{", "%\t");
    text = "/daemon/message_d"->paint(text);
    foreach (string id in "/daemon/pool_d"->query_ids())
        text = replace_string(text, "%\t" + id + "}", "" + query_pool(id));
    return fill_signs(text);
}

string query_prompt() { return shape(prompt_own || "/daemon/message_d"->text("prompt_default", ({ }))) + " "; }

private int prompt_cmd(string arg) {
    string bad;
    arg = arg ? low_first(arg) : 0;
    if (!arg) {
        write(say_it("prompt_help", ({ prompt_on ? prompt_own || "/daemon/message_d"->text("prompt_default", ({ })) : "off", "{danger}", "{/}" })));
        return 1;
    }
    if (arg == "usual")
        prompt_own = 0;
    else if (arg != "on" && arg != "off") {
        arg = tidy(arg);
        if (strlen(arg) > most("prompt_length", 120))
            return notify_fail(say_it("personal_too_long", ({ most("prompt_length", 120) })));
        bad = bad_tag(arg);
        if (bad)
            return notify_fail(say_it("personal_bad_colour", ({ bad })));
        prompt_own = arg;
    }
    prompt_on = arg != "off";
    custom_prompt(prompt_on);
    write(prompt_on ? say_it("player_your_prompt_now_shows", ({ })) : say_it("player_plain_prompt", ({ })));
    return 1;
}

private int score_cmd(string arg) {
    mapping layouts = ([ ]);
    string *order = ({ });
    string text, bad;
    arg = arg ? low_first(arg) : 0;
    foreach (string *f in "/daemon/data_d"->table("/etc/score.txt")) {
        layouts[f[0]] = f[1];
        order += ({ f[0] });
    }
    if (arg && sscanf(arg, "own %s", text) == 1) {
        text = tidy(text);
        if (strlen(text) > 400)
            return notify_fail(say_it("personal_too_long", ({ 400 })));
        bad = bad_tag(text);
        if (bad)
            return notify_fail(say_it("personal_bad_colour", ({ bad })));
        score_own = text;
        score_layout = "own";
    } else if (arg) {
        if (!layouts[arg] && !(arg == "own" && score_own)) {
            write(say_it("score_layouts", ({ implode(order, ", ") + (score_own ? ", own" : ""), score_layout || (sizeof(order) ? order[0] : "-") })));
            return 1;
        }
        score_layout = arg;
    }
    text = score_layout == "own" ? score_own : layouts[score_layout] || (sizeof(order) ? layouts[order[0]] : "=score_full");
    if (text[0] == '=')
        text = "/daemon/message_d"->text(text[1..], ({ }));
    text = shape(implode(explode(text, "\\n"), "\n"));
    while (strlen(text) && text[<1] == '\n')
        text = text[0..<2];
    write(text + "\n");
    return 1;
}

// ----- colours -----

void use_colours() {
    set_colour(!colour_off && !reader_mode);
    own_colours(colour_own);
    // and how wide the lines are: -1 is the window of a plain telnet program, -2 the window of any
    if (!wrap_own)
        set_wrap(reader_mode || "/obj/rules"->tune_text("wrap_text", "auto") == "off" ? 0 : -1);
    else
        set_wrap(wrap_own == "off" ? 0 : wrap_own == "on" ? -2 : to_int(wrap_own));
}

private int wrap_cmd(string arg) {
    int n = arg ? to_int(arg) : 0;
    if (arg) {
        arg = low_first(trim(arg));
        if (member(({ "on", "off", "usual" }), arg) < 0 && (n < 20 || n > 500 || arg != "" + n))
            return notify_fail(say_it("wrap_help", ({ })));
        wrap_own = arg == "usual" ? 0 : arg;
        use_colours();
    }
    if (!wrap_own)
        write(say_it("wrap_usual", ({ })));
    else if (wrap_own == "on")
        write(say_it(query_client(this_object())["width"] ? "wrap_on" : "wrap_on_unknown", ({ query_client(this_object())["width"] })));
    else
        write(say_it(wrap_own == "off" ? "wrap_off" : "wrap_at", ({ wrap_own })));
    if (!arg)
        write(say_it("wrap_help", ({ })));
    return 1;
}

private int colour_cmd(string arg) {
    mapping usual = "/daemon/message_d"->query_colours();
    string what, how;
    arg = arg ? low_first(arg) : 0;
    if (!arg) {
        foreach (string id in sort_array(keys(usual), 1) + "/obj/chat"->query_channels())
            write(say_it("colour_line", ({ id, "/obj/chat"->sample(id) || "/daemon/message_d"->tint(member(colour_own, id) ? colour_own[id] == "" ? "plain" : colour_own[id] : usual[id], id) })));
        write(say_it("colour_help", ({ colour_off ? "off" : "on" })));
        return 1;
    }
    if (arg == "on" || arg == "off") {
        colour_off = arg == "off";
        use_colours();
        "/daemon/message_d"->send(this_object(), "player_colour_is", ({ arg }));
        return 1;
    }
    if (arg == "usual") {
        colour_own = ([ ]);
        use_colours();
        write(say_it("colour_reset", ({ })));
        return 1;
    }
    if (sscanf(arg, "%s %s", what, how) != 2 || !usual[what] && member("/obj/chat"->query_channels(), what) < 0)
        return notify_fail(say_it("personal_bad_colour", ({ what || arg })));
    how = lower_case(trim(how));
    if (how == "usual")
        map_delete(colour_own, what);
    else if (how == "plain")
        colour_own[what] = "";
    else if ("/daemon/message_d"->is_style(how))
        colour_own[what] = how;
    else
        return notify_fail(say_it("colour_bad_style", ({ })));
    use_colours();
    write(say_it("colour_set", ({ "/obj/chat"->sample(what) || "/daemon/message_d"->tint(what, what) })));
    return 1;
}

// ----- a description -----

string query_description() { return description; }
void clear_description() { if (trusted()) description = 0; }

private int description_cmd(string arg) {
    string who;
    if (!arg) {
        write(description ? say_it("description_yours", ({ description })) : say_it("description_none", ({ })));
        return 1;
    }
    // the staff can take away one that has no place in the game
    if (sscanf(arg, "clear %s", who) == 1 && "/daemon/mod_d"->is_staff(name)) {
        object other = find_player(lower_case(who));
        if (!other)
            return notify_fail("/daemon/message_d"->text("admin_there_is_no_such_player", ({ })) + "\n");
        other->clear_description();
        "/daemon/mod_d"->audit(name, "description clear", who);
        write(say_it("description_cleared", ({ })));
        return 1;
    }
    if (arg == "clear") {
        description = 0;
        write(say_it("description_cleared", ({ })));
        return 1;
    }
    if ("/obj/chat"->muted_for(name))
        return notify_fail("/daemon/message_d"->text("description_muted", ({ })) + "\n");
    arg = tidy(arg);
    if (strlen(arg) > most("description_length", 400))
        return notify_fail(say_it("personal_too_long", ({ most("description_length", 400) })));
    description = arg;
    write(say_it("description_set", ({ description })));
    return 1;
}

// ----- the language -----

string query_language() { return language; }
// the choice made at sign-in, before there was a character
void set_language(string code) { if (trusted() && "/daemon/message_d"->language_name(code)) language = code; }

private int language_cmd(string arg) {
    string *all = "/daemon/message_d"->query_languages();
    string *shown = ({ });
    arg = arg ? low_first(arg) : 0;
    if (sizeof(all) < 2) {
        write(say_it("language_only", ({ "/daemon/message_d"->language_name(all[0]) })));
        return 1;
    }
    if (arg && member(all, lower_case(arg)) >= 0) {
        language = lower_case(arg);
        write(say_it("language_set", ({ "/daemon/message_d"->language_name(language) })));
        return 1;
    }
    if (arg)
        return notify_fail(say_it("language_no_such", ({ })));
    foreach (string code in all)
        shown += ({ code + " (" + "/daemon/message_d"->language_name(code) + ")" });
    write(say_it("language_list", ({ implode(shown, ", ") })));
    return 1;
}
