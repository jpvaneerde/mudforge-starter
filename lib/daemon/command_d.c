// The commands of the optional systems, from /etc/commands.txt: feature|verbs|daemon|function|arguments|after.
// player.c registers every verb listed here whose feature is switched on and passes it to one handler, so a new system
// needs no change to player.c.
mapping rows = ([ ]);     // verb : ({ feature, daemon, function, arguments, after })

void create() {
    foreach (string *f in "/daemon/data_d"->table("/etc/commands.txt"))
        foreach (string verb in explode(f[1], ","))
            rows[verb] = ({ f[0], f[2], f[3], f[4], sizeof(f) > 5 ? f[5] : "" });
}

string *verbs() { return keys(rows); }
mixed *row(string verb) { return rows[verb]; }
