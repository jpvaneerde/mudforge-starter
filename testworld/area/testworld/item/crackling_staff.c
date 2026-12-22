// Hits feebly, but one blow in four sets off a random burst of magic.
inherit "std/weapon";

void create() {
    set_short("a crackling staff");
    set_ids(({ "staff", "crackling staff" }));
    set_damage(2);
    set_hands(2);
    set_unique();
    value = 0;   // the trader won't pay for it, so it can't be farmed for gold
}

string long() { return "Sparks crawl along the wood. It hits softly, but now and then it lets loose.\n"; }

// called after each swing that leaves the target standing
void on_hit(object wielder, object target) {
    string effect;
    if (random(100) >= 25)
        return;
    // the damage type, which is also its colour; what you see and what the room sees are in the messages
    effect = ({ "fire", "frost", "lightning", "shadow" })[random(4)];
    tell_object(wielder, "/daemon/message_d"->text("staff_burst_" + effect + "_self", ({ })) + "\n");
    tell_room(environment(wielder), "/daemon/message_d"->text("staff_burst_" + effect + "_room", ({ })) + "\n", wielder);
    // a little more than the staff's own blow at any level
    target->suffer(wielder->query_level() + 3 + random(3), wielder, effect);
}
