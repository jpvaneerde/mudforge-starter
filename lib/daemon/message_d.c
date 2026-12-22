// Player-facing text that lives in /etc/messages.txt:  key|text.  A line ends where the text ends; write \n inside it for a line break.
// A key that is missing shows the key itself, so a gap is easy to spot.
//
// In a message:
//   {$1}              part 1 as money, "20 gold"; {coin} and {Coin}: what money is called (see /etc/coins.txt)
//   %1 %2 ...        the parts that change, as given by the code.  %1:12 pads to 12 wide (left aligned), %1:>6 right aligns in 6.
//   {%1|coin|coins}  the first text when part 1 is the number 1, else the second.   {%1||s}: nothing, or an s.
//   {%1?yes|no}      the first text when part 1 is anything but 0 or empty, else the second.
//   {cmd:look}       the word players type for that command (commands.txt may have given it another)
//   {danger}...{/}   a colour by meaning, from /etc/colours.txt (the style itself, {bold red}, works too). Players who turned colour
//                    off get the plain text. Tags do not nest; a tag left open ends with the message.
// What the code passes is never read as a tag, so chat lines and names are safe.
//
//   text(key, args)    the finished message          tint(text, name)   text in a colour of the table, for text built in code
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
                else if (style_of(inside))
                    seen = ({ 3, style_of(inside) });
                if (seen) {
                    if (lit != "")
                        parts += ({ lit });
                    lit = "";
                    parts += ({ seen });
                    i += close + 1;
                    continue;
                }
                log_file("data.log", "/etc/messages.txt: " + key + ": '{" + inside + "}' is not a colour or a choice\n");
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
            log_file("data.log", "/etc/colours.txt: '" + f[1] + "' is not a style\n");
    }
    foreach (string *f in "/daemon/data_d"->table("/etc/messages.txt"))
        texts[f[0]] = implode(explode(f[1], "\\n"), "\n");
}

// the text of a message, with its parts filled in and its colours set
string text(string key, mixed *args) {
    if (!texts[key])
        return key;
    if (!parsed[key])
        parsed[key] = parse(key, texts[key]);
    return render(parsed[key], args);
}

// a text written in code or in an area with colour tags in it ("{fire}Flames burst out!{/}"), as it is shown
string paint(string text) { return render(parse("paint", text), ({ })); }

private string render(mixed *parts, mixed *args) {
    mixed v;
    string out = "", seg = "", open = 0, add;
    foreach (mixed p in parts) {
        if (stringp(p))
            add = p;
        else
            switch (p[0]) {
            case 1:
                add = p[1] <= sizeof(args) ? "" + args[p[1] - 1] : "%" + p[1];
                if (p[2])
                    add = pad(add, p[2], p[3]);
                break;
            case 2:
                v = p[1] <= sizeof(args) ? args[p[1] - 1] : 0;
                add = (p[2] ? (v && v != "") : v == 1) ? p[3] : p[4];
                break;
            case 3:
                out += seg;
                seg = "";
                open = p[1];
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
            default:
                if (open)
                    out += style(seg, open);
                else
                    out += seg;
                seg = "";
                open = 0;
                add = "";
            }
        seg += add;
    }
    if (open)
        return out + style(seg, open);
    return out + seg;
}

// what players type for a command; its own name when nobody can type it
private string command_word(string name) {
    string word = "/daemon/command_d"->word(name);
    return word == "-" ? name : word;
}

// {cmd:look} in any other text: a help page, the description of a room, what someone says
string command_words(string text) {
    string *parts;
    if (!text || strsrch(text, "{cmd:") < 0)
        return text;
    parts = explode(text, "{cmd:");
    for (int i = 1; i < sizeof(parts); i += 1) {
        int end = strsrch(parts[i], "}");
        parts[i] = end < 0 ? "{cmd:" + parts[i] : command_word(parts[i][0..end - 1]) + parts[i][end + 1..];
    }
    return implode(parts, "");
}

// text in a colour of the table (or a style), for lines that are built in code. Unknown names give the text as it is.
string tint(string text, string name) {
    string spec = style_of(name);
    return spec ? style(text, spec) : text;
}

// shows a message to someone, with the line break the message leaves out
void send(object who, string key, mixed *args) {
    if (who)
        tell_object(who, text(key, args) + "\n");
}
