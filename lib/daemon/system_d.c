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
//
// What a system says about itself is in its system.txt: about, version, needs, uses, starter (docs/making-your-game.md). One
// that needs something this game has not (or has switched off), or a newer starter, stays off: see boot.log, or type 'systems'.

#define STARTER 2           // goes up when a system written for the new starter would not work with the old one

mapping paths = ([ ]);      // daemon name : its path
nosave mapping about = ([ ]);       // system : ([ "about", "version", "needs", "uses", "starter" ])
nosave mapping lacks = ([ ]);       // system : what it is waiting for, as text ("" when nothing)
nosave string *asking = ({ });      // the systems being looked at now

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

private mapping info(string name) {
    if (!about[name]) {
        about[name] = ([ ]);
        foreach (string file in ({ "/systems/" + name + "/system.txt", "/game/systems/" + name + "/system.txt" }))
            foreach (string line in file_lines(file) || ({ })) {
                int at = strsrch(line, "|");
                if (at > 0 && line[0] != '#')
                    about[name][line[0..at - 1]] = trim(line[at + 1..]);
            }
    }
    return about[name];
}

// what this system needs and the game has not, or ""
string query_lacks(string name) {
    string *short_of = ({ });
    mapping its = info(name);
    if (lacks[name])
        return lacks[name];
    // two systems that need each other: whoever asked first is waited for by the other
    if (member(asking, name) >= 0)
        return "";
    asking += ({ name });
    if (to_int(its["starter"] || "0") > STARTER)
        short_of += ({ "starter " + its["starter"] });
    foreach (string need in explode(its["needs"] || "", ",") - ({ "" }))
        if (!"/daemon/config_d"->feature(trim(need)))
            short_of += ({ trim(need) });
    asking -= ({ name });
    lacks[name] = implode(short_of, ", ");
    return lacks[name];
}

int has(string name) { return member(dirs, "/systems/" + name + "/") >= 0 && query_lacks(name) == ""; }

// does one of its daemons not load? (the reason is in boot.log)
private int broken(string dir) {
    foreach (string id in keys(paths))
        if (strsrch(paths[id], dir) == 0 && catch(load_object(paths[id])))
            return 1;
    return 0;
}

// commands that two systems want, or that the core has already: only one of them can have it
private void note_clashes() {
    mapping owner = ([ ]);
    foreach (string dir in ({ "/etc/" }) + dirs) {
        mapping mine = ([ ]);
        if (dir != "/etc/" && query_lacks(dir[9..<2]) != "")
            continue;
        // 2: a row of the game's own, which the core's would silence; 1: the starter's, where that is a change made on purpose
        foreach (string line in file_lines(dir + "commands.txt") || ({ }))
            if (strsrch(line, "|") > 0 && line[0] != '#' && line[0] != '-')
                mine[explode(line, "|")[0]] = 1;
        foreach (string line in dir == "/etc/" ? ({ }) : file_lines("/game" + dir + "commands.txt") || ({ }))
            if (strsrch(line, "|") > 0 && line[0] != '#' && line[0] != '-')
                mine[explode(line, "|")[0]] = 2;
        foreach (string verb in keys(mine)) {
            if (owner[verb] && (owner[verb] != "/etc/" || mine[verb] == 2))
                "/daemon/admin_d"->caught("boot.log", "command " + verb + " is in " + dir + " and in " + owner[verb]
                    + (owner[verb] == "/etc/" ? ": the core's counts (write yours in /game/etc/commands.txt to replace it)" : ": the last one counts"));
            owner[verb] = dir;
        }
    }
}

// for the staff: 'systems'
string overview(object who) {
    string out = "";
    if (!"/daemon/mod_d"->is_staff(who->query_name()))
        return 0;
    foreach (string dir in sort_array(dirs, 1)) {
        string name = dir[9..<2];
        mapping its = info(name);
        out += "/daemon/message_d"->text("systems_line", ({ sprintf("%-14s %-6s", name, its["version"] || "-"),
            "/daemon/message_d"->text(query_lacks(name) != "" ? "systems_waits" : broken(dir) ? "systems_broken" : "/daemon/config_d"->feature(name) ? "systems_on" : "systems_off", ({ query_lacks(name) })),
            its["about"] || "" })) + "\n";
    }
    return "/daemon/message_d"->text("systems_title", ({ STARTER })) + "\n" + out;
}

// start every system's daemons
void boot() {
    if (!trusted())
        return;
    foreach (string dir in dirs) {
        string name = dir[9..<2];
        if (query_lacks(name) == "")
            continue;
        "/daemon/admin_d"->caught("boot.log", "system " + name + " stays off: it needs " + query_lacks(name));
        foreach (string id in keys(paths))
            if (strsrch(paths[id], dir) == 0)
                m_delete(paths, id);
    }
    foreach (string name in sort_array(keys(paths), 1)) {
        string err = catch(load_object(paths[name]));
        if (err)
            "/daemon/admin_d"->caught("boot.log", name + ": " + err);
    }
    note_clashes();
}

object daemon(string name) { return paths[name] ? load_object(paths[name]) : 0; }

mixed ask(string name, string func, mixed *args) { return paths[name] ? apply(load_object(paths[name]), func, args) : 0; }

// ----- taking part by having a function -----
nosave mapping having = ([ ]);      // function : the daemons that have it

// after a daemon was changed while the game runs ('update'): look again who has what
void forget() { if (trusted()) having = ([ ]); }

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
            "/daemon/admin_d"->caught("events.log", func + " in " + path + ": " + err);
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

// 'update' is about to load this one again: what it would write at the next autosave is written first
void write_now(string path) {
    object old = find_object(path);
    if (trusted() && is_system(old) && function_exists("sync", old))
        catch(old->sync());
}

// is this one of the systems' own daemons? (for a function that only they may call)
int is_system(object ob) { return objectp(ob) && member(values(paths), file_name(ob)) >= 0; }
