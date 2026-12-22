inherit "std/tutorial_room";

void create() {
    ::create();
    set_short("The Common House");
    set_long("The village common house is all long tables and lamplight, where news is traded over cider and " +
             "every voice carries to the rafters. Over the great hearth someone has carved five words into the " +
             "mantel: SAY, TELL, CHAT, NEWBIE, HELP. Travellers' cloaks steam on the pegs by the door.");
    add_detail("mantel", "Five words, deeply cut: SAY, TELL, CHAT, NEWBIE, HELP. Older marks lie beneath them, worn smooth.");
    add_detail("hearth", "A fire that has not gone out in living memory, they say, and certainly not this winter.");
    set_lesson("'{cmd:say} hello' speaks to the room. '{cmd:newbie} <question>' asks every player for help, and staff answers are marked. " +
               "'smile' or 'wave' are two of about 50 socials ('{cmd:socials}'). '{cmd:help}' and '{cmd:commands}' explain everything. " +
               "Then 'north' through the gate to the village.");
    add_exit("south", "/area/tutorial/room/healer");
    add_exit("north", "/area/tutorial/room/gate");
}
