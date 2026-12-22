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
    set_short(called + ", " + (member_array(what[0..0], ({ "a", "e", "i", "o", "u" })) >= 0 ? "/daemon/message_d"->text("pet_an", ({ })) : "a ") + what);
    set_long("/daemon/message_d"->text("pet_is_who_has_decided", ({ called, (member_array(what[0..0], ({ "a", "e", "i", "o", "u" })) >= 0 ? "/daemon/message_d"->text("pet_an", ({ })) : "a "), what, capitalize(who) })));
    set_ids(({ "pet", what, lower_case(called) }));
    if (!started) {
        started = 1;
        call_out("tick", 3);
    }
}

private string emote() {
    mapping lines = ([
        "cat": ({ "purrs", "/daemon/message_d"->text("pet_washes_a_paw", ({ })), "/daemon/message_d"->text("pet_stretches_and_yawns", ({ })) }),
        "dog": ({ "/daemon/message_d"->text("pet_wags_its_tail", ({ })), "/daemon/message_d"->text("pet_pants_happily", ({ })), "/daemon/message_d"->text("pet_sniffs_the_ground", ({ })) }),
        "fox": ({ "/daemon/message_d"->text("pet_flicks_its_tail", ({ })), "/daemon/message_d"->text("pet_listens_to_something_far", ({ })), "/daemon/message_d"->text("pet_trots_a_small_circle", ({ })) }),
        "owl": ({ "/daemon/message_d"->text("pet_blinks_slowly", ({ })), "/daemon/message_d"->text("pet_ruffles_its_feathers", ({ })), "/daemon/message_d"->text("pet_turns_its_head_right", ({ })) }),
        "rabbit": ({ "/daemon/message_d"->text("pet_twitches_its_nose", ({ })), "/daemon/message_d"->text("pet_thumps_a_foot", ({ })), "/daemon/message_d"->text("pet_nibbles_at_nothing", ({ })) }),
    ]);
    string *list = lines[kind] || ({ "/daemon/message_d"->text("pet_looks_around", ({ })) });
    return list[random(sizeof(list))];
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
            tell_room(here, "/daemon/message_d"->text("pet_trots_after", ({ capitalize(short()), capitalize(owner) })) + "\n", this_object());
        move_object(environment(boss));
        tell_room(environment(boss), "/daemon/message_d"->text("pet_trots_in", ({ capitalize(short()) })) + "\n", this_object());
    } else if (random(100) < 8)
        tell_room(here, capitalize(pet_name) + " " + emote() + ".\n");
}
