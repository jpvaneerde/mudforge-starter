// The optional systems. Each is a folder under /systems with its own daemons, commands.txt, messages.txt, help and data, and the
// rest of the game only reaches it through here, so a folder can be deleted (or a new one added) without touching other code.
//   ask("bank_d", "total", ({ }))   call a system's daemon; 0 when the game does not have that system
//   daemon("quest_d")              the daemon itself, or 0 (for a function that checks who is calling)
mapping paths = ([ ]);      // daemon name : its path

string *dirs = ({ });       // the systems' folders, "/systems/<name>/"

private string *entries(string dir) {
    string *found = ({ });
    catch(found = get_dir(dir));
    return found;
}

void create() {
    // the starter's systems and the game's own (/game/systems/<name>/), which may also add files to one of the starter's
    string *found = entries("/systems/");
    found += entries("/game/systems/") - found;
    foreach (string dir in found)
        if (dir[<1] == '/') {
            dirs += ({ "/systems/" + dir });
            foreach (string file in entries("/systems/" + dir) + entries("/game/systems/" + dir))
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
