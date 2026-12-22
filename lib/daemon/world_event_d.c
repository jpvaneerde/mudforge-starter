// World events: now and then something happens that everyone online hears about.
//   a raid boss wanders into a town room, with a bonus for those who bring it down
//   a festival gives everyone extra experience for a while
// The administrator can start one with 'worldevent raid|festival|stop'.

object boss;
int festival_until;
int next_at;

void create() {
    next_at = time() + 3600 + random(7200);
    call_out("tick", 60);
}

object query_boss() { return boss; }

int festival_percent() { return time() < festival_until ? 150 : 100; }

private void announce(string text) {
    foreach (object p in users())
        tell_object(p, "/daemon/message_d"->tint(text, "reward") + "\n");
}

void start_raid() {
    object room;
    string *spots = "/obj/rules"->query_raid_rooms();
    if (!trusted() || boss)
        return;
    if (!sizeof(spots) || !"/obj/rules"->query_raid_boss())
        return;     // a game without a raid
    room = load_object(spots[random(sizeof(spots))]);
    if (!room)
        return;
    boss = clone_object("/obj/rules"->query_raid_boss());
    move_object(boss, room);
    announce("/daemon/message_d"->text("world_event_a_dreadful_bellow_rolls", ({ room->short() })));
    call_out("boss_leaves", 1800);
}

void boss_leaves() {
    if (!trusted())
        return;
    if (boss) {
        announce("/daemon/message_d"->text("world_event_the_bog_king_grows", ({ })));
        destruct(boss);
    }
}

void start_festival() {
    if (!trusted())
        return;
    festival_until = time() + 1800;
    announce("/daemon/message_d"->text("world_event_the_harvest_festival_begins", ({ })));
}

void stop() {
    if (!trusted())
        return;
    festival_until = 0;
    boss_leaves();
}

void tick() {
    call_out("tick", 60);
    if (!trusted() || time() < next_at)
        return;
    next_at = time() + 7200 + random(7200);
    if (sizeof(users()) == 0)
        return;
    if (random(2))
        start_raid();
    else
        start_festival();
}

string command(string what) {
    if (!trusted())
        return 0;
    switch (what) {
        case "raid": start_raid(); return "/daemon/message_d"->text("world_event_raid_started", ({ })) + "\n";
        case "festival": start_festival(); return "/daemon/message_d"->text("world_event_festival_started", ({ })) + "\n";
        case "stop": stop(); return "/daemon/message_d"->text("world_event_stopped", ({ })) + "\n";
    }
    return "/daemon/message_d"->text("world_event_worldevent_raid_festival_stop", ({ })) + "\n";
}
