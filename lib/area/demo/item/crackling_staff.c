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
    mixed *effect;
    if (random(100) >= 25)
        return;
    // style, what you see, what the room sees, damage type
    effect = ({
        ({ "bold red", "Flames burst from your staff!", "Flames burst from the staff!", "fire" }),
        ({ "bold cyan", "Frost explodes from your staff!", "Frost explodes from the staff!", "frost" }),
        ({ "bold yellow", "Lightning arcs from your staff!", "Lightning arcs from the staff!", "lightning" }),
        ({ "bold magenta", "Shadows lash out from your staff!", "Shadows lash out from the staff!", "shadow" }),
    })[random(4)];
    tell_object(wielder, style(effect[1], effect[0]) + "\n");
    tell_room(environment(wielder), style(effect[2], effect[0]) + "\n", wielder);
    // a little more than the staff's own blow at any level
    target->suffer(wielder->query_level() + 3 + random(3), wielder, effect[3]);
}
