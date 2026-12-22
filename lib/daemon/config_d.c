// Reads /etc/game.txt: the settings of this game that are not balance numbers (those are in /obj/rules).
//   get("name")            the value, or 0
//   get_list("raid_rooms") a comma list as an array
//   get_int("seconds_per_hour", 120)
mapping values = ([ ]);

void create() {
    string text = read_file("/etc/game.txt");
    if (!text)
        return;
    foreach (string line in explode(text, "\n")) {
        int at = strsrch(line, "|");
        if (line == "" || line[0] == '#' || at < 1)
            continue;
        values[line[0..at - 1]] = line[at + 1..];
    }
}

string get(string key) { return values[key]; }

string *get_list(string key) {
    string v = values[key];
    return v && v != "" ? explode(v, ",") : ({ });
}

int get_int(string key, int fallback) {
    string v = values[key];
    return v && v != "" ? to_int(v) : fallback;
}

// is a part of the game switched on? Everything is on unless /etc/game.txt says  feature_<name>|off  (or 0, no, false).
int feature(string name) {
    string v = values["feature_" + name];
    if (v && (v == "off" || v == "0" || v == "no" || v == "false"))
        return 0;
    // a system whose folder is not there is off too; these three are part of the core
    return name == "classes" || name == "races" || name == "levels" || "/daemon/system_d"->has(name);
}
