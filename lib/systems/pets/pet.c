// A harmless companion. It follows its owner and does small things; it never fights and can't be hurt.
inherit "std/object";

string owner;
string kind;
string pet_name;
nosave int started;

int is_pet() { return 1; }
int is_fixed() { return 1; }
string query_owner() { return owner; }

void setup(string who, string what, string called) {
    if (!trusted())
        return;
    owner = who;
    kind = what;
    pet_name = called;
    set_short(called + ", " + "/daemon/message_d"->with_article(what));
    set_long("/daemon/message_d"->text("pet_is_who_has_decided", ({ called, "/daemon/message_d"->with_article(what), capitalize(who) })));
    set_ids(({ "pet", what, lower_case(called) }));
    if (!started) {
        started = 1;
        call_out("tick", 3);
    }
}

private string emote() {
    string *list = "/systems/pets/pet_d"->query_acts(kind);
    return "/daemon/message_d"->text(list[random(sizeof(list))], ({ }));
}

void tick() {
    object boss = find_player(owner);
    object here = environment();
    if (!boss || !environment(boss)) {
        destruct(this_object());
        return;
    }
    call_out("tick", 3);
    if (here != environment(boss)) {
        if (here)
            "/daemon/message_d"->send_room(here, "pet_trots_after", ({ capitalize(short()), capitalize(owner) }), this_object());
        move_object(environment(boss));
        "/daemon/message_d"->send_room(environment(boss), "pet_trots_in", ({ capitalize(short()) }), this_object());
    } else if (random(100) < 8)
        tell_room(here, capitalize(pet_name) + " " + emote() + ".\n");
}
