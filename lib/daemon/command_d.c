// Every command, from /etc/commands.txt: name|words|handler|function|args|feature|after.
mapping rows = ([ ]);       // name : ({ handler, function, args, feature, after })
mapping names = ([ ]);      // a word players type : the command's name
mapping shown = ([ ]);      // name : the first of its words, or "-" when nobody can type it
mapping others = ([ ]);     // name : its other words

private void load() {
    mapping all = ([ ]);    // name : its words
    foreach (string *f in "/daemon/data_d"->table("/etc/commands.txt")) {
        string name = f[0];
        // a later row replaces an earlier one: /etc/commands.txt is read after the systems'
        rows[name] = ({ f[2], f[3], sizeof(f) > 4 ? f[4] : "", sizeof(f) > 5 ? f[5] : "", sizeof(f) > 6 ? f[6] : "" });
        all[name] = f[1] == "" ? name : f[1];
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

void create() { load(); }

string *verbs() { return keys(rows); }
mixed *row(string name) { return rows[name]; }

// what a typed word means: the command's name, "-" for a name that players may no longer type, or the word itself
// (a command that is not in the table, such as one a room adds)
string canonical(string typed) { return names[typed] || (rows[typed] ? "-" : typed); }

// the word to show for a command, or "-"
string word(string name) { return shown[name] || name; }
string *aliases(string name) { return others[name] || ({ }); }
