// The one reader for the game's table files (/etc/*.txt, /map/*.txt). Each file has a row in /etc/schema.txt that says how it is
// separated, how many fields a row needs at least, and what each field must look like. A row that does not fit is skipped
// and reported (to data.log and to the checkers) instead of silently breaking something later.
//
//   table("/etc/races.txt")   the rows as arrays of fields; blank lines and lines starting with # are left out
//   query_problems()          what was wrong in the files read so far
//
// Field types in the schema:  x text that must not be empty   s any text   i whole number   n whole number or empty
//   p perks and pairs: key=number,key=number (or empty)   l a comma list (or empty)   r the rest of the line, as one field
mapping schema = ([ ]);      // file : ({ separator, minimum fields, types })
mapping checked = ([ ]);     // file : the positions of the fields that have something to check (not s, l or r)
string *problems = ({ });

private void problem(string file, int line, string what) {
    string text = file + (line ? ":" + line : "") + ": " + what;
    problems += ({ text });
    log_file("data.log", text + "\n");
}

void create() {
    string text = read_file("/etc/schema.txt") || "";
    foreach (string dir in "/daemon/system_d"->folders())
        text += "\n" + (read_file(dir + "schema.txt") || "");
    foreach (string line in explode(text, "\n")) {
        string *f = explode(line, "|");
        if (line == "" || line[0] == '#' || sizeof(f) < 4)
            continue;
        schema[f[0]] = ({ f[1] == "tab" ? "\t" : "|", to_int(f[2]), f[3] });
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

private mixed *rows(string file, string as) {
    mixed *out = ({ });
    string *lines;
    int kept = 0;
    mixed rule = schema[as];
    string text = read_file(file);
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
    lines = explode(text, "\n");
    // the rows are filled in place: adding to an array one row at a time costs the square of the rows
    out = allocate(sizeof(lines));
    foreach (string line in lines) {
        string *f;
        string bad = 0;
        int i;
        number += 1;
        if (line == "" || line[0] == '#')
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

// A table. The ones every system may add to are read from the systems' folders too, those rows first.
mixed *table(string file) {
    mixed *out = ({ });
    if (member(({ "/etc/commands.txt", "/etc/help_commands.txt", "/etc/help_topics.txt", "/etc/messages.txt" }), file) >= 0)
        foreach (string dir in "/daemon/system_d"->folders()) {
            string own = dir + file[5..];
            if (read_file(own))
                out += rows(own, file);
        }
    return out + rows(file, file);
}
