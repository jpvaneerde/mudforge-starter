// The optional systems. Each is a folder under /systems with its own daemons, commands.txt, messages.txt, help and data, and the
// rest of the game only reaches it through here, so a folder can be deleted (or a new one added) without touching other code.
//   ask("bank_d", "total", ({ }))   call a system's daemon; 0 when the game does not have that system
//   daemon("quest_d")              the daemon itself, or 0 (for a function that checks who is calling)
mapping paths = ([ ]);      // daemon name : its path

string *dirs = ({ });       // the systems' folders, "/systems/<name>/"

void create() {
    string *found;
    if (catch(found = get_dir("/systems/")))
        return;         // a game with no optional systems at all
    foreach (string dir in found)
        if (dir[<1] == '/') {
            dirs += ({ "/systems/" + dir });
            foreach (string file in get_dir("/systems/" + dir))
                if (strlen(file) > 4 && file[<4..] == "_d.c")
                    paths[file[0..<3]] = "/systems/" + dir + file[0..<3];
        }
}

// the folders of the systems this game has
string *folders() { return dirs + ({ }); }

int has(string name) { return member(dirs, "/systems/" + name + "/") >= 0; }

// start every system's daemons
void boot() {
    foreach (string name in sort_array(keys(paths), 1)) {
        string err = catch(load_object(paths[name]));
        if (err)
            log_file("boot.log", name + ": " + err);
    }
}

object daemon(string name) { return paths[name] ? load_object(paths[name]) : 0; }

mixed ask(string name, string func, mixed *args) { return paths[name] ? apply(load_object(paths[name]), func, args) : 0; }
