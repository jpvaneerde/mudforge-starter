inherit "std/tutorial_room";

void create() {
    ::create();
    set_short("The Herbalist's Cottage");
    set_long("Bundles of feverfew and yarrow hang from the low beams over three narrow cots with quilted covers. " +
             "A kettle murmurs on the hearth. The herbalist, a stout woman in a stained apron, hums " +
             "as she grinds leaves in a stone bowl, and looks you over for anything that needs a bandage.");
    add_detail("woman", "Grey hair under a kerchief, sleeves rolled past strong forearms. The village " +
             "says she has delivered half its folk and buried a few of the rest.");
    add_detail("cots", "Clean linen and warm quilts. Anyone who comes in hurt leaves with a little more of themselves.");
    set_lesson("Hurt? '{cmd:rest}' and you recover twice as fast, '{cmd:sleep}' three times ('{cmd:wake}' to get up). " +
               "The herbalist gives you a potion: '{cmd:drink} potion' heals at once. '{cmd:score}' shows your health. Then 'north'.");
    add_exit("south", "/area/tutorial/room/yard");
    add_exit("north", "/area/tutorial/room/voices");
}

void init() {
    ::init();
    if (this_player() && this_player()->is_player() && !this_player()->query_prop("tutorial_potion")) {
        this_player()->set_prop("tutorial_potion", 1);
        move_object(clone_object("/area/testworld/item/healing_potion"), this_player());
        call_out("given", 0, this_player());
    }
}

void given(object who) {
    if (who)
        tell_object(who, "The herbalist presses a small potion into your hand. 'Keep it for when you need it.'\n");
}
