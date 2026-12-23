// The optional systems. Each is a folder under /systems with its own daemons, commands.txt, messages.txt, help and data, and the
// rest of the game only reaches it through here, so a folder can be deleted (or a new one added) without touching other code.
//   ask("bank_d", "total", ({ }))   call a system's daemon; 0 when the game does not have that system
//   daemon("quest_d")              the daemon itself, or 0 (for a function that checks who is calling)
//
// Places where any system can take part by having a function of the right name in one of its daemons, with no edit elsewhere:
//   string score_lines(object who)       lines at the end of 'score'          string finger_lines(string name)   the same for 'finger'
//   string stat_lines(string name)       lines for the staff's 'stat'         string economy_lines()             for 'economy'
//   string quest_lines(object who)       lines in 'quests'                    string name_shown(object who)      how 'who' writes a name
//   void player_saved(object who)        a player's file was just written     void sync()                        'saveall': write now
//   void square_made(object square)      a square of the map was just made    string horizon(int x, int y, object map)   what is seen from there
//   string group_of(string player) ...  groups of players that can have a hall: see /systems/housing/housing_d
//   string record_of(string name)        ... and every on_, may_ and adjust_ function of /daemon/event_d.
//   collect("sync", ({ }))    call it in every system that has it: the answers that are not 0
//   first(...)                the first of those, or 0                        text(...)   all of them as one text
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

// ----- taking part by having a function -----
nosave mapping having = ([ ]);      // function : the daemons that have it

// after a daemon was changed while the game runs ('update'): look again who has what
void forget() { having = ([ ]); }

// the daemons of the systems in use that have this function
string *with(string func) {
    if (!having[func]) {
        string *found = ({ });
        foreach (string name in sort_array(keys(paths), 1)) {
            string *bits = explode(paths[name], "/");
            object ob = 0;
            if (!"/daemon/config_d"->feature(bits[sizeof(bits) - 2]))
                continue;
            catch(ob = load_object(paths[name]));
            if (ob && function_exists(func, ob))
                found += ({ paths[name] });
        }
        having[func] = found;
    }
    return having[func];
}

mixed *collect(string func, mixed *args) {
    mixed *out = ({ });
    foreach (string path in with(func)) {
        mixed got = 0;
        string err = catch(got = apply(load_object(path), func, args));
        if (err)
            log_file("events.log", func + " in " + path + ": " + err);
        if (got)
            out += ({ got });
    }
    return out;
}

mixed first(string func, mixed *args) {
    mixed *all = collect(func, args);
    return sizeof(all) ? all[0] : 0;
}

string text(string func, mixed *args) {
    string out = "";
    foreach (mixed part in collect(func, args))
        if (stringp(part))
            out += part;
    return out;
}

// is this one of the systems' own daemons? (for a function that only they may call)
int is_system(object ob) { return objectp(ob) && member(values(paths), file_name(ob)) >= 0; }
