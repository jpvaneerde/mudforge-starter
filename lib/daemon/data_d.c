// The one reader for the game's table files (/etc/*.txt, /map/*.txt). Each file has a row in /etc/schema.txt that says how it is
// separated, how many fields a row needs at least, and what each field must look like. A row that does not fit is skipped
// and reported (to data.log and to the checkers) instead of silently breaking something later.
//
//   table("/etc/races.txt")   the rows as arrays of fields; blank lines and lines starting with # are left out
//   query_problems()          what was wrong in the files read so far
//
// Field types in the schema:  x text that must not be empty   s any text   i whole number   n whole number or empty
//   p perks and pairs: key=number,key=number (or empty)   l a comma list (or empty)   r the rest of the line, as one field
//
// The last column of a schema row is how many fields name a row (1 when it is left out); see lay().
mapping schema = ([ ]);      // file : ({ separator, minimum fields, types, fields in the key })
mapping checked = ([ ]);     // file : the positions of the fields that have something to check (not s, l or r)
string *problems = ({ });
mapping limits;              // a setting of game.txt or rules.txt : ({ least, most }), from /etc/limits.txt
mapping choices;             // one that is a word : ({ the words it may be }), from /etc/choices.txt

private void problem(string file, int line, string what) {
    string text;
    // what a wizard's code asks for is not the game's trouble, and neither are more than a few hundred lines
    if (!trusted() || sizeof(problems) >= 500)
        return;
    text = (file + (line ? ":" + line : "") + ": " + what)[0..299];
    problems += ({ text });
    log_file("data.log", text + "\n");
    // the staff finds the first of them under 'errors'
    if (sizeof(problems) <= 20)
        note_error(sizeof(problems) < 20 ? text : "more is wrong in the data files: see data.log, or run tools/check_data.py");
}

private string set_in(string file, string key);

// for whoever reads a table: a row that does not fit with the rest of the game, for data.log and 'errors'
void wrong(string file, string row, string what) { problem(set_in(file, row), 0, what); }

void create() {
    string text = read_file("/etc/schema.txt") || "";
    foreach (string dir in "/daemon/system_d"->folders())
        text += "\n" + (read_file(dir + "schema.txt") || "") + "\n" + (read_file("/game" + dir + "schema.txt") || "");
    text += "\n" + (read_file("/game/etc/schema.txt") || "");
    foreach (string line in explode(text, "\n")) {
        string *f = explode(line, "|");
        if (line == "" || line[0] == '#' || sizeof(f) < 4)
            continue;
        schema[f[0]] = ({ f[1] == "tab" ? "\t" : "|", to_int(f[2]), f[3], sizeof(f) > 4 ? to_int(f[4]) : 1 });
        checked[f[0]] = ({ });
        for (int i = 0; i < strlen(f[3]); i += 1)
            if (f[3][i] == 'x' || f[3][i] == 'i' || f[3][i] == 'n' || f[3][i] == 'p')
                checked[f[0]] += ({ i });
    }
}

// a whole number as plain digits (with a minus), checked without a pattern: this runs for every row of every file
private int whole(string value) { return value == "" + to_int(value); }

private int fits(int type, string value) {
    string key, rest;
    int n;
    switch (type) {
    case 'x': return value != "";
    case 'i': return whole(value);
    case 'n': return value == "" || whole(value);
    case 'p':
        if (value == "")
            return 1;
        foreach (string part in explode(value, ",")) {
            if (sscanf(part, "%s=%s", key, rest) != 2 || key == "" || !whole(rest))
                return 0;
        }
        return 1;
    }
    return 1;
}

string *query_problems() { return problems + ({ }); }

// the lines of a file that are instructions, not rows: "-key" and "!replace"
private string *marks(string file) {
    return filter(file_lines(file) || ({ }), (: $1 != "" && ($1[0] == '-' && $1[0..1] != "-|" || $1 == "!replace") :));
}

private mixed *rows(string file, string as) {
    mixed *out = ({ });
    string *lines;
    int kept = 0;
    mixed rule = schema[as];
    string *text = file_lines(file);        // a table may be longer than a string can be
    string sep, types;
    int min, number = 0;
    if (!rule) {
        problem(file, 0, "has no row in /etc/schema.txt");
        return out;
    }
    sep = rule[0];
    min = rule[1];
    types = rule[2];
    if (!text) {
        problem(file, 0, "cannot be read");
        return out;
    }
    lines = text;
    // the rows are filled in place: adding to an array one row at a time costs the square of the rows
    out = allocate(sizeof(lines));
    foreach (string line in lines) {
        string *f;
        string bad = 0;
        int i;
        number += 1;
        // ("#|" and "-|" are rows all the same: of the ground of a map, whose letters may be anything)
        if (line == "" || (line[0] == '#' || line[0] == '-') && line[0..1] != line[0..0] + sep || line == "!replace")
            continue;
        f = explode(line, sep);
        if (strlen(types) && types[<1] == 'r' && sizeof(f) >= strlen(types))
            f = f[0..strlen(types) - 2] + ({ implode(f[strlen(types) - 1..], sep) });
        if (sizeof(f) < min) {
            problem(file, number, "has " + sizeof(f) + " fields, needs at least " + min);
            continue;
        }
        foreach (int at in checked[as]) {
            i = at;
            if (i >= sizeof(f))
                break;
            if (!fits(types[i], f[i]))
                bad = bad || "field " + (i + 1) + " ('" + f[i] + "') is not " +
                    (types[i] == 'x' ? "filled in" : types[i] == 'p' ? "key=number pairs" : "a whole number");
        }
        if (bad) {
            problem(file, number, bad);
            continue;
        }
        out[kept] = f;
        kept += 1;
    }
    return kept ? out[0..kept - 1] : ({ });
}

// the first fields of a row that together name it: how many is the last column of its schema row (1 when it is left out)
private string key_of(string *f, int count) { return implode(f[0..count - 1], "|"); }

// Lays a second file over the first: a row with the same key takes the place of the old one, any other is added at the end.
// A line that starts with "-" takes a row away ("-goblin"), and a first line "!replace" starts from nothing.
private mixed *lay(mixed *base, string file, string as) {
    mapping at = ([ ]);
    mixed *more = rows(file, as);
    string *extra = marks(file);
    int count = schema[as] ? schema[as][3] : 1;
    int n = 0;
    if (sizeof(extra) && extra[0] == "!replace")
        return more;
    foreach (string *f in base) {
        at[key_of(f, count)] = n;
        n += 1;
    }
    foreach (string line in extra)
        if (member(at, line[1..]))
            base[at[line[1..]]] = 0;
    foreach (string *f in more) {
        string key = key_of(f, count);
        if (member(at, key))
            base[at[key]] = f;
        else
            base += ({ f });
    }
    return base - ({ 0 });
}

// A table, put together from up to three places: what the systems add ("/systems/<name>/skills.txt" for "/etc/skills.txt"), the
// starter's own file, and what this game changes ("/game/etc/skills.txt"). Later ones win.
mixed *table(string file) {
    mixed *out = ({ });
    // a map is one drawing: the game's own file stands in for the starter's (the driver sees to that)
    // (another map's files, in /map/<name>/, are laid out like the main map's)
    if (strsrch(file, "/map/") == 0)
        return rows(file, "/map/" + explode(file, "/")[<1]);
    // another language: laid out like the file it translates, and never required
    if (strsrch(file, "/lang/") == 0) {
        string as = "/lang/" + explode(file, "/")[<1];
        return (file_exists(file) ? rows(file, as) : ({ })) + (file_exists("/game" + file) ? rows("/game" + file, as) : ({ }));
    }
    if (strsrch(file, "/etc/") == 0)
        foreach (string dir in "/daemon/system_d"->folders()) {
            // a system's rows, with this game's changes to them (/game/systems/<name>/commands.txt) over the starter's
            mixed *its = file_exists(dir + file[5..]) ? rows(dir + file[5..], file) : ({ });
            if (file_exists("/game" + dir + file[5..]))
                its = file == "/etc/messages.txt" ? its + rows("/game" + dir + file[5..], file) : lay(its, "/game" + dir + file[5..], file);
            out += its;
        }
    if (file_exists(file)) {
        // messages are thousands of rows and their reader keeps the last of each key anyway
        out = !sizeof(out) || file == "/etc/messages.txt" ? out + rows(file, file) : lay(out, file, file);
    } else if (!file_exists("/game" + file))
        problem(file, 0, "cannot be read");
    if (file_exists("/game" + file))
        out = file == "/etc/messages.txt" ? out + rows("/game" + file, file) : lay(out, "/game" + file, file);
    return out;
}

// the lines of a key|value file (game.txt, rules.txt) from the same places, in the order they are to be read: the last one wins
string *lines(string file) {
    string *out = ({ });
    foreach (string dir in "/daemon/system_d"->folders())
        out += (file_lines(dir + file[5..]) || ({ })) + (file_lines("/game" + dir + file[5..]) || ({ }));
    return out + (file_lines(file) || ({ })) + (file_lines("/game" + file) || ({ }));
}

// which of those places the setting that counts is written in, with its line: "/game/systems/moons/rules.txt:3"
private string set_in(string file, string key) {
    string *places = ({ });
    foreach (string dir in "/daemon/system_d"->folders())
        places += ({ dir + file[5..], "/game" + dir + file[5..] });
    places += ({ file, "/game" + file });
    for (int i = sizeof(places) - 1; i >= 0; i -= 1) {
        string *text = file_lines(places[i]) || ({ });
        for (int at = sizeof(text) - 1; at >= 0; at -= 1)
            if (strsrch(text[at], key + "|") == 0)
                return places[i] + ":" + (at + 1);
    }
    return file;
}

// A number of game.txt or rules.txt that would break the game is brought back between its limits, and reported; so is a word that means nothing.
string within(string file, string key, string value) {
    int n;
    if (!limits) {
        limits = ([ ]);
        foreach (string *f in table("/etc/limits.txt"))
            limits[f[0]] = ({ to_int(f[1]), to_int(f[2]) });
        choices = ([ ]);
        foreach (string *f in table("/etc/choices.txt"))
            choices[f[0]] = explode(f[1], ",");
    }
    if (value != "" && (choices[key] || strsrch(key, "feature_") == 0)) {
        string *may = choices[key] || ({ "on", "off", "1", "0", "yes", "no", "true", "false" });
        // (capitals do not matter: On is on)
        foreach (string word in may)
            if (lower_case(word) == lower_case(trim(value)))
                return word;
        problem(set_in(file, key), 0, key + ": '" + value + "' is not one of " + implode(may, ", ") + "; the usual one is used");
        return "";
    }
    if (!limits[key] || value == "")
        return value;
    if (!whole(value)) {
        problem(set_in(file, key), 0, key + ": '" + value + "' is not a whole number; the usual one is used");
        return "";
    }
    n = to_int(value);
    if (n >= limits[key][0] && n <= limits[key][1])
        return value;
    n = n < limits[key][0] ? limits[key][0] : limits[key][1];
    problem(set_in(file, key), 0, key + ": " + value + " is not between " + limits[key][0] + " and " + limits[key][1] + "; " + n + " is used");
    return "" + n;
}
