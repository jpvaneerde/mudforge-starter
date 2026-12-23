// What the browser client is told when it connects: its colours, bars, buttons, keys and words, from /etc/web.txt.
nosave mapping told;

private mapping load() {
    mapping colours = ([ ]), ansi = ([ ]), words = ([ ]), press = ([ ]), bars = ([ ]);
    mixed *buttons = ({ }), *sections = ({ }), *shown = ({ });
    foreach (string *f in "/daemon/data_d"->table("/etc/web.txt")) {
        string more = sizeof(f) > 3 ? f[3] : "";
        switch (f[0]) {
        case "colour": colours[f[1]] = f[2]; break;
        case "ansi": ansi[f[1]] = f[2]; break;
        case "text": words[f[1]] = f[2]; break;
        case "bar": bars[f[1]] = ({ f[2], more }); break;
        case "section": sections += ({ ({ f[1], f[2] }) }); break;
        case "key": press[f[1]] = f[2]; break;
        case "button": {
                string verb = explode(more + " ", " ")[0];
                mixed *row = "/daemon/command_d"->row(verb);
                string typed = "/daemon/command_d"->word(verb);
                if (typed != "-" && !(sizeof(f) > 4 && f[4] != "" && !"/daemon/config_d"->feature(f[4]))
                    && !(row && row[3] != "" && !"/daemon/config_d"->feature(row[3])))
                    buttons += ({ ({ f[2], typed + more[strlen(verb)..] }) });
            }
        }
    }
    foreach (string id in ({ "health", "mana" }) + "/daemon/pool_d"->query_others())
        if (!bars[id])
            shown += ({ ({ id, capitalize("/daemon/pool_d"->query_name(id)), "" }) });
        else if (bars[id][0] != "hide")
            shown += ({ ({ id, bars[id][0], bars[id][1] }) });
    return ([ "colours": colours, "ansi": ansi, "text": words, "bars": shown, "buttons": buttons, "keys": press, "sections": sections,
        "exits": "/daemon/direction_d"->query_names() ]);
}

mapping setup() {
    if (!told)
        told = load();
    return told;
}
