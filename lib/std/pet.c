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
    set_short(called + ", " + (member_array(what[0..0], ({ "a", "e", "i", "o", "u" })) >= 0 ? "an " : "a ") + what);
    set_long(called + " is " + (member_array(what[0..0], ({ "a", "e", "i", "o", "u" })) >= 0 ? "an " : "a ") + what + " who has decided to stay with " + capitalize(who) + ".");
    set_ids(({ "pet", what, lower_case(called) }));
    if (!started) {
        started = 1;
        call_out("tick", 3);
    }
}

private string emote() {
    mapping lines = ([
        "cat": ({ "purrs", "washes a paw", "stretches and yawns" }),
        "dog": ({ "wags its tail", "pants happily", "sniffs the ground" }),
        "fox": ({ "flicks its tail", "listens to something far away", "trots a small circle" }),
        "owl": ({ "blinks slowly", "ruffles its feathers", "turns its head right around" }),
        "rabbit": ({ "twitches its nose", "thumps a foot", "nibbles at nothing" }),
    ]);
    string *list = lines[kind] || ({ "looks around" });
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
            tell_room(here, capitalize(short()) + " trots after " + capitalize(owner) + ".\n", this_object());
        move_object(environment(boss));
        tell_room(environment(boss), capitalize(short()) + " trots in.\n", this_object());
    } else if (random(100) < 8)
        tell_room(here, capitalize(pet_name) + " " + emote() + ".\n");
}
