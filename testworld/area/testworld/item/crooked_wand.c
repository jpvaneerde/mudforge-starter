// "zap" exists only while you carry the wand.
inherit "std/object";

int charges = 3;

void create() {
    set_short("a crooked wand");
    set_ids(({ "wand", "crooked wand" }));
}

string long() {
    return sprintf("A crooked wand with %d charges left.\n", charges);
}

void init() {
    if (environment() == this_player())
        add_action("zap", "zap");
}

int zap(string arg) {
    object target;
    if (arg)
        target = present(arg, environment(this_player()));
    if (!target || !living(target) || target == this_player())
        return notify_fail("Zap whom?\n");
    if (charges <= 0) {
        write("The wand fizzles.\n");
        return 1;
    }
    charges--;
    write("Lightning leaps at " + target->short() + "!\n");
    say(capitalize(this_player()->short()) + " zaps " + target->short() + ".\n");
    target->take_hit(8 + random(5), this_player());
    return 1;
}
