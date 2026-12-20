// A tinker of a wandering band: one sells from the wagon, the other mends at the fire.
inherit "std/foe";

void configure(string band, string role) {
    if (role == "wares") {
        setup("a tinker peddler", "peddler", 3);
        set_long("A broad man in a coat of a hundred pockets, with a cloth spread out and every kind of useful thing on it. A painted sign says " + band + ".");
        add_topic("wares|shop|buy|sell|goods|trade", "Everything on the cloth is for sale. 'list' shows what and for how much, 'buy' takes it, 'sell' lets me look at what you have.");
        add_topic("mend|mending|repair|fire", "My sister at the fire mends worn gear. She is a step away, mind the sparks.");
    } else {
        setup("a tinker mender", "mender", 3);
        set_long("A lean woman with a small anvil on a stump, a hammer in her belt and a pot of glowing coals. A painted sign says " + band + ".");
        add_topic("mend|mending|repair|work|fire", "Show me your gear. 'repair' lists what is worn and what I charge, 'repair all' sets it right. I do not enchant; that is smith's work.");
        add_topic("wares|shop|buy|goods", "My brother sells from the wagon. He charges fair, for a tinker.");
    }
    set_ids(({ "tinker", role == "wares" ? "peddler" : "mender" }));
    add_topic("tinkers|tinker|band|camp", "We walk where the road goes, " + band + " folk, and we are never in one place for long.");
    add_topic("road|travel|move|moving|next|where|tomorrow", "Tomorrow? Ask the wind. We follow the road a day's walk and see what is there.");
    set_topic_default("They rattle a pot and smile. \"Ask about wares or mending, friend.\"");
}
