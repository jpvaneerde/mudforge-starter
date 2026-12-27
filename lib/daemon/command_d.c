// Every command, from /etc/commands.txt: name|words|handler|function|args|feature|after.
mapping rows = ([ ]);       // name : ({ handler, function, args, feature, after })
mapping names = ([ ]);      // a word players type : the command's name
mapping shown = ([ ]);      // name : the first of its words, or "-" when nobody can type it
mapping others = ([ ]);     // name : its other words
string *order = ({ });      // the words in the order of the file: look before lock

private void load() {
    mapping all = ([ ]);    // name : its words
    foreach (string *f in "/daemon/data_d"->table("/etc/commands.txt")) {
        string name = f[0];
        // a later row replaces an earlier one: /etc/commands.txt is read after the systems'
        rows[name] = ({ f[2], f[3], sizeof(f) > 4 ? f[4] : "", sizeof(f) > 5 ? f[5] : "", sizeof(f) > 6 ? f[6] : "" });
        all[name] = f[1] == "" ? name : f[1];
        order += explode(all[name], ",");
    }
    foreach (string name in keys(all)) {
        string *words = explode(all[name], ",");
        shown[name] = words[0];
        others[name] = words[1..];
        if (all[name] != "-")
            foreach (string word in words)
                names[word] = name;
    }
}

// a word that goes with a command, as the code knows it: subcommands.txt
mapping subs = ([ ]);
string sub(string verb, string word) { return subs[verb + " " + word] || word; }

void create() {
    load();
    foreach (string *f in "/daemon/data_d"->table("/etc/subcommands.txt")) {
        string cmd, own;
        if (sscanf(f[0], "%s %s", cmd, own) == 2)
            foreach (string word in explode(f[1], ","))
                subs[cmd + " " + word] = own;
    }
}

string *verbs() { return keys(rows); }
mixed *row(string name) { return rows[name]; }

// what a typed word means: the command's name, "-" for a name that players may no longer type, or the word itself
// (a command that is not in the table, such as one a room adds)
string canonical(string typed) { return names[typed] || (rows[typed] ? "-" : typed); }

// the word to show for a command, or "-"
string word(string name) { return shown[name] || name; }
string *aliases(string name) { return others[name] || ({ }); }

// what was typed after a command, for a command with commands of its own ("clan invite anna"): the first word of it, and what comes after
// that word (0 when nothing does)
string first_word(string arg) {
    string first, rest;
    return sscanf(arg || "", "%s %s", first, rest) == 2 ? first : arg || "";
}
string after_it(string arg) {
    string first, rest;
    return sscanf(arg || "", "%s %s", first, rest) == 2 ? rest : 0;
}

// a word that is a sign, such as ' for say: it needs no space after it
int is_sign(string sign) { return names[sign] && sizeof(regexp(({ sign }), "[a-z0-9]")) == 0 ? 1 : 0; }

// one slip apart: a letter more, less or wrong, or two that changed places
private int alike(string a, string b) {
    int x = strlen(a), y = strlen(b), from, to, most = max(x, y);
    if (x - y > 1 || y - x > 1)
        return 0;
    while (from < x && from < y && a[from] == b[from])
        from += 1;
    while (to < x - from && to < y - from && a[x - 1 - to] == b[y - 1 - to])
        to += 1;
    return from + to >= most - 1 || x == y && from + to == x - 2 && a[from] == b[from + 1] && a[from + 1] == b[from];
}

// the word someone may have meant by one that is no command, or 0. "more" are other words they know: directions, skills
string near(string typed, string *more, int staff) {
    string found;
    int many;
    if (strlen(typed) < 3 || strlen(typed) > 20)
        return 0;
    foreach (string word in order + more) {
        string name = names[word] || word;
        if (word == "-" || rows[name] && (rows[name][3] != "" && !"/daemon/config_d"->feature(rows[name][3]) || !staff && "/daemon/help_d"->for_staff(name)))
            continue;
        if (alike(typed, word))
            return word;
        // the beginning of one word only
        if (strsrch(word, typed) == 0 && word != found) {
            found = word;
            many += 1;
        }
    }
    return many == 1 ? found : 0;
}
