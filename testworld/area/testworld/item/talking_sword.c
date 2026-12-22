// A talking sword: a weapon, a container and a living thing at once.
inherit "std/weapon";
inherit "std/container";
inherit "std/living";

void create() {
    living::create();
    set_short("a talking sword");
    set_long("Its hilt has a mouth and a small hidden hollow.");
    set_ids(({ "sword", "talking sword" }));
    set_damage(9);
}

void catch_tell(string text) {
    // answers anyone who greets it
    if (regexp(text, "says: (hello|hi)\\b"))
        call_out("answer", 1);
}

void answer() {
    object where = environment();
    if (where && !where->is_room())
        where = environment(where);
    if (where)
        tell_room(where, "The sword says: 'Well met. Now find me something to cut.'\n");
}
