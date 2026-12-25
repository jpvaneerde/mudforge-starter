// Players who type nothing for long: warned first, then their connection is closed. The character stays in the world for
// link_dead_minutes, as when the line drops. The numbers are in rules.txt: idle_minutes (0: never) and idle_warning_minutes.
mapping warned = ([ ]);     // name : 1, until they type again

private void look_at(object who, int least, int warning) {
    string name = who->query_name();
    int idle = query_idle(who);
    if (idle >= least) {
        map_delete(warned, name);
        "/daemon/message_d"->send(who, "idle_goodbye", ({ least / 60, "/obj/rules"->query_link_dead_minutes() }));
        remove_interactive(who);
    } else if (warning > 0 && idle >= least - warning) {
        if (warned[name])
            return;
        warned[name] = 1;
        "/daemon/message_d"->send(who, "idle_warning", ({ max(idle / 60, 1), max((least - idle + 59) / 60, 1) }));
        if (who->leaves_things())
            "/daemon/message_d"->send(who, "idle_things", ({ "/obj/rules"->query_link_dead_minutes() }));
    } else
        map_delete(warned, name);
}

void tick() {
    int least = "/obj/rules"->tune("idle_minutes", 30) * 60;
    int warning = min("/obj/rules"->tune("idle_warning_minutes", 5) * 60, least / 2);
    if (!trusted())
        return;
    call_out("tick", 10);
    if (least > 0)
        foreach (object who in users())
            if (who->is_player())
                look_at(who, least, warning);
}

void create() { call_out("tick", 10); }
