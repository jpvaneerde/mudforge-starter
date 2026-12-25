// What has another name now: /etc/renamed.txt (a game's own in /game/etc/renamed.txt). The saves keep the names of what a character is
// and has, so when a class, a skill or the file of a thing gets another name, a row there lets the saves follow.
//   now("class", "mage")                 the name of today (the same, when it has not changed)
//   place("/area/old/item/cup")          the same for a file: a row for the file itself, or for a folder it is in
//   keyed("skill", ranks)                a mapping whose keys are such names
//   thing(entry)                         a saved thing, and what is in it
mapping names = ([ ]);      // "class mage" : "wizardry"
mapping folders = ([ ]);    // "/area/old/" : "/area/new/"
nosave mapping told = ([ ]);

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/renamed.txt"))
        if (f[0] == "file" && f[1][<1] == '/')
            folders[f[1]] = f[2];
        else
            names[f[0] + " " + f[1]] = f[2];
}

string now(string kind, string old) {
    // (a name may have changed more than once)
    for (int i = 0; i < 20 && stringp(old) && names[kind + " " + old]; i += 1)
        old = names[kind + " " + old];
    return old;
}

string place(string path) {
    for (int i = 0; i < 20 && stringp(path); i += 1) {
        string was = path;
        path = now("file", path);
        foreach (string folder in keys(folders))
            if (strsrch(path, folder) == 0) {
                path = folders[folder] + path[strlen(folder)..];
                break;
            }
        if (path == was)
            break;
    }
    return path;
}

mapping keyed(string kind, mapping m) {
    if (mapp(m))
        foreach (string old in keys(m))
            if (stringp(old) && now(kind, old) != old) {
                // what is there under the new name already counts
                if (!member(m, now(kind, old)))
                    m[now(kind, old)] = m[old];
                map_delete(m, old);
            }
    return m;
}

string *listed(string kind, string *list) { return arrayp(list) ? unique(map(list, (: now($2, $1) :), kind)) : list; }

mapping thing(mapping entry) {
    if (mapp(entry) && stringp(entry["path"])) {
        entry["path"] = place(entry["path"]);
        foreach (mapping inner in entry["inside"] || ({ }))
            thing(inner);
    }
    return entry;
}

// Something of a character does not exist any more, and no row says what it is now: the staff finds it under 'errors', once for each start.
void missing(string who, string what) {
    if (!trusted() || told[who + what])
        return;
    told[who + what] = 1;
    "/daemon/admin_d"->caught("saves.log", who + " has " + what + ", which is not there any more: put it back, or say in renamed.txt what it is now");
}
