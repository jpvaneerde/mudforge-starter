inherit "std/room";

// Where people wait while the room they should be in does not load: a mistake in its file, say. Every now and then it looks whether
// that is mended, and sends them on. Another room can take its place: waiting_room in game.txt.
void create() {
    set_short("/daemon/message_d"->text("waiting_short", ({ })));
    set_long("/daemon/message_d"->text("waiting_long", ({ })));
    set_prop("no_combat", 1);
}
void init() {
    remove_call_out("look_again");
    call_out("look_again", 15);
}
void look_again() {
    int left;
    foreach (object who in all_inventory(this_object())) {
        string to;
        if (!who->is_player())
            continue;
        to = "/daemon/class_d"->query_race_start(who->query_race()) || "/obj/rules"->query_start_room();
        if ("/obj/rules"->room_loads(to)) {
            move_object(who, to);
            "/daemon/message_d"->send(who, "waiting_over", ({ environment(who)->short() }));
        } else
            left += 1;
    }
    if (left)
        call_out("look_again", 15);
}
