inherit "std/tutorial_room";

void create() {
    ::create();
    set_short("The Warden's Shed");
    set_long("Rain-dark timber walls hold racks of staves, blunted swords and bows with their strings slackened. " +
             "A one-armed warden with a grey beard sits on an upturned barrel, oiling a blade and watching you " +
             "with eyes that have seen more than this quiet farm. The air smells of linseed and cold iron.");
    add_detail("warden", "Scarred, weathered and patient. His cloak is the green of the old border guard, " +
             "faded nearly to grey. He says nothing, but he misses nothing either.");
    add_detail("racks", "Practice weapons, all of them blunt. Whatever is dangerous in this shed is kept elsewhere.");
    set_lesson("The warden gives you a practice sword and a padded vest. '{cmd:inventory}' (or 'i') shows what you carry. " +
               "'{cmd:wield} sword' and '{cmd:wear} vest', then 'i' again. Go 'north' when you are ready.");
    add_exit("south", "/area/tutorial/room/waking");
    add_exit("north", "/area/tutorial/room/yard");
}

void init() {
    ::init();
    if (this_player() && this_player()->is_player() && !present("practice sword", this_player())) {
        move_object(clone_object("/area/tutorial/item/practice_sword"), this_player());
        move_object(clone_object("/area/tutorial/item/padded_vest"), this_player());
        call_out("given", 0, this_player());
    }
}

void given(object who) {
    if (who)
        tell_object(who, "Without a word, the warden tosses you a practice sword and a padded vest.\n");
}
