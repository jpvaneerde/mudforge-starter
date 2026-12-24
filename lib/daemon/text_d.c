// What people type, made fit to be kept: any language's letters, and nothing that could turn into code or upset a screen.

// text that may stand between quotes in a file of LPC, at most `most` letters long
string safe(string text, int most) {
    string out = "";
    if (!text)
        return "";
    for (int i = 0; i < strlen(text) && strlen(out) < most; i++) {
        int c = text[i];
        if (c == 34)        // a double quote
            out += "'";
        else if (c >= 32 && c != 92 && !(c >= 127 && c < 160)       // not a control letter, nor a backslash
            && !(c >= 8203 && c <= 8207) && !(c >= 8232 && c <= 8238) && !(c >= 8288 && c <= 8303) && c != 65279)   // seen by nobody
            out += text[i..i];
    }
    return out;
}

// a name of letters, spaces, ' and -
// the first so many words in small letters, the rest as it was typed: "Miller Short A Dusty Man" with 2 is "miller short A Dusty Man"
string low_words(string text, int many) {
    int at = 0;
    while (at < strlen(text) && many > 0) {
        if (text[at] == ' ' && at && text[at - 1] != ' ')
            many -= 1;
        at += many > 0 ? 1 : 0;
    }
    return at < 1 ? text : lower_case(text[0..at - 1]) + text[at..];
}

int is_name(string text, int least, int most) {
    return stringp(text) && strlen(text) >= least && strlen(text) <= most && sizeof(regexp(({ text }), "^\\p{L}[\\p{L}\\p{M} '-]*$")) > 0;
}

nosave mapping plain = ([ "à": "a", "á": "a", "â": "a", "ã": "a", "ä": "a", "å": "a", "æ": "ae", "ç": "c", "è": "e", "é": "e", "ê": "e", "ë": "e",
    "ì": "i", "í": "i", "î": "i", "ï": "i", "ð": "d", "ñ": "n", "ò": "o", "ó": "o", "ô": "o", "õ": "o", "ö": "o", "ø": "o", "œ": "oe", "ß": "ss",
    "þ": "th", "ù": "u", "ú": "u", "û": "u", "ü": "u", "ý": "y", "ÿ": "y", "ł": "l", "ń": "n", "ś": "s", "š": "s", "ź": "z", "ż": "z", "ž": "z",
    "ą": "a", "ę": "e", "ć": "c", "č": "c", "ř": "r", "ě": "e", "ů": "u", "ő": "o", "ű": "u", "ğ": "g", "ı": "i", "ş": "s" ]);

// the name of a file for it: "Café Zoë" is cafe_zoe. A name in other letters gives "room" and a number
string file_name_for(string text) {
    string out = "";
    text = lower_case(text);
    for (int i = 0; i < strlen(text); i++) {
        string c = text[i..i];
        if (c == " " || c == "-")
            out += "_";
        else if (sizeof(regexp(({ c }), "^[a-z0-9_]$")))
            out += c;
        else
            out += plain[c] || "";
    }
    return sizeof(regexp(({ out }), "[a-z0-9]")) ? out : "room_" + room_id(text);
}

// may nobody be called this? (/etc/names.txt, the ways of directions.txt, what players type for a command, and the kinds of
// monster in resistances.txt: 'kill goblin' should never be about a player)
int is_kept_name(string name) {
    if (member("/daemon/direction_d"->query_names(), name) >= 0)
        return 1;
    foreach (string *f in "/daemon/data_d"->table("/etc/names.txt"))
        if (f[0] == name && f[1] == "free")
            return 0;
    if ("/daemon/command_d"->canonical(name) != name || "/daemon/command_d"->row(name))
        return 1;
    foreach (string *f in "/daemon/data_d"->table("/etc/resistances.txt"))
        if (lower_case(f[0]) == name)
            return 1;
    foreach (string *f in "/daemon/data_d"->table("/etc/names.txt"))
        if (f[1] == "part" ? strsrch(name, lower_case(f[0])) >= 0 : name == lower_case(f[0]))
            return 1;
    return 0;
}
