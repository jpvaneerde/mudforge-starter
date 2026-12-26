// Player-facing text that lives in /etc/messages.txt:  key|text.  A line ends where the text ends; write \n inside it for a line break.
// A key that is missing shows the key itself, so a gap is easy to spot.
//
// In a message:
//   {$1}              part 1 as money, "20 gold"; {coin} and {Coin}: what money is called (see /etc/coins.txt)
//   %1 %2 ...        the parts that change, as given by the code.  %1:12 pads to 12 wide (left aligned), %1:>6 right aligns in 6.
//   {%1|coin|coins}  the first text when part 1 is the number 1, else the second.   {%1||s}: nothing, or an s.
//   {%1?yes|no}      the first text when part 1 is anything but 0 or empty, else the second.
//   {cmd:look}       the word players type for that command (commands.txt may have given it another)
//   {place:bank}     where a service is, in this game's words: the line place_bank of /etc/game.txt ("north of the square")
//   {rule:rent_days} a number of rules.txt, so that a text and the rule it tells of stay the same
//   {danger}...{/}   a colour by meaning, from /etc/colours.txt (the style itself, {bold red}, works too). Players who turned colour
//                    off get the plain text. Tags do not nest; a tag left open ends with the message.
// What the code passes is never read as a tag, so chat lines and names are safe.
//
//   text(key, args)    the finished message          tint(text, name)   text in a colour of the table, for text built in code
// Another language is a folder, /lang/<code>/, with a messages.txt of its own (tools/translate.py makes one). Whoever reads a message
// gets it in the language they chose, and in the game's own where there is no translation. For that the message must know its reader:
//   send(who, key, args)                    to one
//   send_room(room, key, args, not_these)   to everyone there, each in their own language
//   say(key, args)                          to everyone in the room but the player whose command this is
//   text(key, args)                         for the player whose command this is (write, notify_fail)
//   later(key, args)                        as a part of any of these: a message that is put into words only when its reader is known
mapping texts = ([ ]);       // key : the text as written
mapping parsed = ([ ]);      // key : the message as parts (see parse), made the first time it is shown: reading hundreds at start costs too much
mapping colours = ([ ]);     // name : style
string *words = ({ "bold", "italic", "underline", "red", "green", "yellow", "blue", "magenta", "cyan", "white", "grey" });

private int known_style(string spec) {
    if (!spec || spec == "")
        return 0;
    foreach (string w in explode(spec, " "))
        if (member_array(w, words) < 0)
            return 0;
    return 1;
}

// the style for a colour name, or 0 when there is none
string style_of(string name) {
    if (colours[name])
        return colours[name];
    return known_style(name) ? name : 0;
}

private int digits(string s, int at) {
    int to = at;
    while (to < strlen(s) && s[to] >= '0' && s[to] <= '9')
        to += 1;
    return to;
}

// a message as parts: a string is text; ({ 1, n, width, right }) a part; ({ 2, n, many?, one, other }) a choice;
// ({ 3, style }) opens a colour; ({ 4 }) closes it
// what is wrong in the files: in data.log, and among the 'errors'
private void wrong(string text) {
    log_file("data.log", text);
    note_error(text);
}

private mixed *parse(string key, string text) {
    mixed *parts = ({ });
    mixed *seen;
    string lit = "", inside, *two;
    int i = 0, n = strlen(text), c, to, num, width, right, at, close, truthy;
    while (i < n) {
        c = text[i];
        if (c == '%' && i + 1 < n && text[i + 1] >= '0' && text[i + 1] <= '9') {
            to = digits(text, i + 1);
            num = to_int(text[i + 1..to - 1]);
            width = 0;
            right = 0;
            if (to < n && text[to] == ':') {
                at = to + 1;
                if (at < n && text[at] == '>') {
                    right = 1;
                    at += 1;
                }
                if (digits(text, at) > at) {
                    to = digits(text, at);
                    width = to_int(text[at..to - 1]);
                }
            }
            if (lit != "")
                parts += ({ lit });
            lit = "";
            parts += ({ ({ 1, num, width, right }) });
            i = to;
            continue;
        }
        if (c == '{') {
            close = strsrch(text[i..], "}");
            if (close > 0) {
                inside = text[i + 1..i + close - 1];
                seen = 0;
                if (inside == "/")
                    seen = ({ 4 });
                else if (strlen(inside) > 1 && inside[0] == '%') {
                    to = digits(inside, 1);
                    truthy = to < strlen(inside) && inside[to] == '?';
                    if (to > 1 && (truthy || (to < strlen(inside) && inside[to] == '|'))) {
                        // a trailing bar keeps an empty last half: "{%1||s}" is ({ "", "s" })
                        two = explode(inside[to + 1..] + "|", "|");
                        if (sizeof(two) >= 2)
                            seen = ({ 2, to_int(inside[1..to - 1]), truthy, two[0], two[1] });
                    }
                } else if (strlen(inside) > 1 && inside[0] == '$' && digits(inside, 1) == strlen(inside))
                    seen = ({ 5, to_int(inside[1..]) });      // {$1}: part 1 as money (see /etc/coins.txt)
                else if (inside == "coin" || inside == "Coin")
                    seen = ({ 6, inside == "Coin" });
                else if (inside[0..3] == "cmd:")
                    seen = ({ 7, inside[4..] });
                else if (inside[0..5] == "place:")
                    seen = ({ 8, inside[6..] });
                else if (inside[0..4] == "rule:")
                    seen = ({ 9, inside[5..] });
                else if (style_of(inside))
                    seen = ({ 3, style_of(inside), inside });
                if (seen) {
                    if (lit != "")
                        parts += ({ lit });
                    lit = "";
                    parts += ({ seen });
                    i += close + 1;
                    continue;
                }
                wrong("/etc/messages.txt: " + key + ": '{" + inside + "}' is not a colour or a choice");
            }
        }
        lit += text[i..i];
        i += 1;
    }
    if (lit != "")
        parts += ({ lit });
    return parts;
}

private string render(mixed *parts, mixed *args);
private string command_word(string name);
private string place_word(string name);

private string pad(string s, int width, int right) {
    while (strlen(s) < width)
        s = right ? " " + s : s + " ";
    return s;
}

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/colours.txt")) {
        if (known_style(f[1]))
            colours[f[0]] = f[1];
        else
            wrong("/etc/colours.txt: '" + f[1] + "' is not a style");
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/messages.txt"))
        texts[f[0]] = implode(explode(f[1], "\\n"), "\n");
    foreach (string base in ({ "/lang/", "/game/lang/" })) {
        string *found = ({ });
        catch(found = get_dir(base));
        foreach (string dir in found)
            if (dir[<1] == '/' && member(langs, dir[0..<2]) < 0)
                langs += ({ dir[0..<2] });
    }
    own_lang = "/daemon/config_d"->get("language") || "en";
    langs -= ({ own_lang });
}

// ----- languages -----
string own_lang;                    // the one of /etc/messages.txt
string *langs = ({ });              // the others
nosave mapping spoken = ([ ]);      // code : ([ key : text ]), read when the first player uses it
nosave mapping spoken_parsed = ([ ]);
nosave mapping typed = ([ ]);       // code : ([ word : command ])
nosave mapping shown = ([ ]);       // code : ([ command : word ])
nosave object reader;               // who the message being made is for, when that is not the player whose command this is

string *query_languages() { return ({ own_lang }) + langs; }

private void learn(string code) {
    spoken[code] = ([ ]);
    spoken_parsed[code] = ([ ]);
    typed[code] = ([ ]);
    shown[code] = ([ ]);
    foreach (string *f in "/daemon/data_d"->table("/lang/" + code + "/messages.txt"))
        spoken[code][f[0]] = implode(explode(f[1], "\\n"), "\n");
    foreach (string *f in "/daemon/data_d"->table("/lang/" + code + "/commands.txt")) {
        string *some = explode(f[1], ",");
        string cmd, sub;
        shown[code][f[0]] = some[0];
        // "auction sell|verkoop" is a word that goes with a command
        if (sscanf(f[0], "%s %s", cmd, sub) == 2)
            foreach (string word in some)
                typed[code][cmd + " " + word] = sub;
        else
            foreach (string word in some)
                typed[code][word] = f[0];
    }
}

// what a language calls itself (the message "language_name")
string language_name(string code) {
    if (code == own_lang)
        return texts["language_name"] || code;
    if (member(langs, code) < 0)
        return 0;
    if (!spoken[code])
        learn(code);
    return spoken[code]["language_name"] || code;
}

// the language of whoever reads this, or 0 for the game's own
private string lang() {
    object who;
    string code;
    if (!sizeof(langs))
        return 0;
    who = reader || this_player();
    code = who ? who->query_language() : 0;
    if (!code || member(langs, code) < 0)
        return 0;
    if (!spoken[code])
        learn(code);
    return code;
}

// a word typed in someone's language as the command it stands for, or 0
string command_in(string code, string word) {
    if (!code || member(langs, code) < 0)
        return 0;
    if (!spoken[code])
        learn(code);
    return typed[code][word];
}

// The small words between what a player types, such as "from" in "get bread from chest", are messages too: word_from, word_to ... with commas
// between more of them. Whoever plays in another language may use its words and the game's own.
string *words_for(string key) {
    string code = lang();
    return (code && spoken[code][key] ? explode(spoken[code][key], ",") : ({ })) + explode(texts[key] || "", ",") - ({ "" });
}
int is_word(string typed, string key) { return stringp(typed) && member(words_for(key), simplify(typed)) >= 0; }
// "bread from chest" with word_from: ({ "bread", "chest" }), or 0 when the word is not in it
string *split(string typed, string key) {
    string low = lower_case(typed);
    foreach (string word in words_for(key)) {
        int at = strsrch(low, " " + word + " ");
        if (at > 0)
            return ({ typed[0..at - 1], trim(typed[at + strlen(word) + 2..]) });
    }
    return 0;
}
// "in chest" with word_in: "chest"; 0 when it does not begin with the word
string after(string typed, string key) {
    foreach (string word in words_for(key))
        if (strsrch(lower_case(typed), word + " ") == 0)
            return trim(typed[strlen(word) + 1..]);
    return 0;
}

// a help page in the reader's language, or 0
string page(string topic) {
    string code = lang();
    return code ? read_file("/lang/" + code + "/help/" + topic + ".txt") || read_file("/game/lang/" + code + "/help/" + topic + ".txt") : 0;
}

// everything made until reading(0) is for this one: for text that is put together by someone else, such as a room's
// (gives who it was for before, to go back to)
object query_reader() { return reader; }
object reading(object who) {
    object before = reader;
    reader = who;
    return before;
}

// the text of a message, with its parts filled in and its colours set
string text(string key, mixed *args) {
    string code = lang();
    if (code && spoken[code][key]) {
        if (!spoken_parsed[code][key])
            spoken_parsed[code][key] = parse(key, spoken[code][key]);
        return render(spoken_parsed[code][key], args);
    }
    if (!texts[key])
        return key;
    if (!parsed[key])
        parsed[key] = parse(key, texts[key]);
    return render(parsed[key], args);
}

mixed *later(string key, mixed *args) { return ({ "later:", key, args }); }

// a part as it is shown: a message that waited for its reader, or the thing itself
private mixed part(mixed v) { return pointerp(v) && sizeof(v) == 3 && v[0] == "later:" ? text(v[1], v[2]) : v; }

// a text written in code or in an area with colour tags in it ("{fire}Flames burst out!{/}"), as it is shown
string paint(string text) { return render(parse("paint", text), ({ })); }

// a colour of colours.txt goes out by name, so that a player may see it in another; a bare style ("bold red") is what it is
private string in_colour(string text, mixed *p) { return colours[p[2]] ? style(text, p[1], p[2]) : style(text, p[1]); }

private string render(mixed *parts, mixed *args) {
    mixed v;
    string out = "", seg = "", open = 0, add;
    foreach (mixed p in parts) {
        if (stringp(p))
            add = p;
        else
            switch (p[0]) {
            case 1:
                add = p[1] <= sizeof(args) ? "" + part(args[p[1] - 1]) : "%" + p[1];
                if (p[2])
                    add = pad(add, p[2], p[3]);
                break;
            case 2:
                v = p[1] <= sizeof(args) ? part(args[p[1] - 1]) : 0;
                add = (p[2] ? (v && v != "") : v == 1) ? p[3] : p[4];
                // a number may stand in either half: "{%1?%1 letters wide|of any width}"
                if (strsrch(add, "%") >= 0)
                    for (int at = sizeof(args); at > 0; at -= 1)
                        add = replace_string(add, "%" + at, "" + part(args[at - 1]));
                break;
            case 3:
                out += seg;
                seg = "";
                open = p;
                add = "";
                break;
            case 5:
                add = p[1] <= sizeof(args) ? "/daemon/money_d"->text(args[p[1] - 1]) : "%" + p[1];
                break;
            case 6:
                add = "/daemon/money_d"->word();
                if (p[1])
                    add = capitalize(add);
                break;
            case 7:
                add = command_word(p[1]);
                break;
            case 8:
                add = place_word(p[1]);
                break;
            case 9:
                add = "/obj/rules"->tune_text(p[1], "?");
                break;
            default:
                if (open)
                    out += in_colour(seg, open);
                else
                    out += seg;
                seg = "";
                open = 0;
                add = "";
            }
        seg += add;
    }
    if (open)
        return out + in_colour(seg, open);
    return out + seg;
}

// what players type for a command; its own name when nobody can type it
private string command_word(string name) {
    string word = "/daemon/command_d"->word(name), code = lang();
    if (code && shown[code][name] && word != "-")
        return shown[code][name];
    return word == "-" ? name : word;
}

// where this game has put a service, for the texts that send people there
private string place_word(string name) {
    string where = "/daemon/config_d"->get("place_" + name);
    return where && where != "" ? where : text("place_unknown", ({ }));
}

// {cmd:look}, {place:bank} and {rule:rent_days} in any other text: a help page, the description of a room, what someone says
string command_words(string text) {
    foreach (string tag in ({ "cmd", "place", "rule" })) {
        string *parts, open = "{" + tag + ":";
        if (!text || strsrch(text, open) < 0)
            continue;
        parts = explode(text, open);
        for (int i = 1; i < sizeof(parts); i += 1) {
            int end = strsrch(parts[i], "}");
            string name = end < 0 ? "" : parts[i][0..end - 1];
            parts[i] = end < 0 ? open + parts[i]
                : (tag == "cmd" ? command_word(name) : tag == "place" ? place_word(name) : "/obj/rules"->tune_text(name, "?")) + parts[i][end + 1..];
        }
        text = implode(parts, "");
    }
    return text;
}

// text in a colour of the table (or a style), for lines that are built in code. Unknown names give the text as it is.
string tint(string text, string name) {
    string spec = style_of(name);
    return !spec ? text : colours[name] ? style(text, spec, name) : style(text, spec);
}

mapping query_colours() { return colours + ([ ]); }
int is_style(string spec) { return known_style(spec); }

// a message made for this reader
string text_for(object who, string key, mixed *args) {
    object before = reader;
    string out;
    reader = who;
    out = text(key, args);
    reader = before;
    return out;
}

// shows a message to someone, with the line break the message leaves out
void send(object who, string key, mixed *args) {
    if (who)
        tell_object(who, text_for(who, key, args) + "\n");
}

// the same in a colour of the table
void send_tinted(object who, string key, mixed *args, string colour) {
    if (who)
        tell_object(who, tint(text_for(who, key, args), colour) + "\n");
}

// to everyone in a room, except the one or the ones named
varargs void send_room(mixed room, string key, mixed *args, mixed except) {     // the room, or its path
    object *not_these = pointerp(except) ? except : objectp(except) ? ({ except }) : ({ });
    if (stringp(room))
        room = load_object(room);
    if (!objectp(room))
        return;
    // one language: one text for all
    if (!sizeof(langs)) {
        tell_room(room, text(key, args) + "\n", not_these);
        return;
    }
    foreach (object ob in all_inventory(room))
        if (objectp(ob) && living(ob) && member(not_these, ob) < 0)
            send(ob, key, args);
}

// can this one see staff who go unseen?
int sees_unseen(object ob) { return ob->is_player() && (ob->is_wizard() || "/daemon/mod_d"->is_staff(ob->query_name())); }
// the name that others know someone by who may go unseen: "Someone" for whoever cannot see them (args begins with the name)
private mixed *nameless(mixed *args) { return ({ text("word_someone", ({ })) }) + args[1..]; }

// to everyone in the room but the player whose command this is
void say(string key, mixed *args) { say_of(this_player() || previous_object(), key, args); }

// the same about someone else, who may be moved or woken by another's command. The first of args is their name. What staff who go unseen do
// is only seen by who can see them; what they say is heard, from "Someone"
void say_of(object who, string key, mixed *args) {
    if (environment(who) && who->query_invisible()) {
        foreach (object ob in all_inventory(environment(who)))
            if (ob != who && living(ob) && (sees_unseen(ob) || key == "player_says"))
                send(ob, key, sees_unseen(ob) ? args : nameless(args));
    } else if (environment(who))
        send_room(environment(who), key, args, who);
    // and what the speaker carries, if it can hear (a talking sword)
    foreach (object ob in all_inventory(who))
        if (living(ob))
            send(ob, key, args);
}

// "a cat", "an owl": the article of the game's language (article, article_vowel and article_vowels in messages.txt)
string with_article(string thing) {
    return text(thing != "" && strsrch(text("article_vowels", ({ })), lower_case(thing[0..0])) >= 0 ? "article_vowel" : "article", ({ thing }));
}
