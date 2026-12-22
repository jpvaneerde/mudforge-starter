inherit "std/tutorial_room";

void create() {
    ::create();
    set_short("The Scarecrow Field");
    set_long("Stubble crunches underfoot in a harvested field behind the shed, the hills grey against a wide sky. " +
             "A scarecrow stands on a post, patched and re-patched, a black rag wrapped across its painted face " +
             "so that it looks, in the half light, like something that has crept out of an old tale.");
    add_detail("scarecrow", "Straw, sacking and a hood of black rag. The village children dare each other to touch it, " +
             "and the warden sets his pupils against it.");
    add_detail("sky", "Low cloud rolls over the hills. Somewhere far off a crow calls, and another answers.");
    set_lesson("First choose your people and your path: '{cmd:races}' lists the peoples, '{cmd:race} human' picks one, '{cmd:classes}' lists the paths, then '{cmd:class} guardian' (or duelist, rogue, mage, healer, seer, ranger, bard). " +
               "'{cmd:consider} scarecrow' tells you your chances. '{cmd:kill} scarecrow' starts a fight, and '{cmd:skills}' shows what your class can do. " +
               "If a fight goes badly, 'flee'. When the scarecrow is down, go 'north'.");
    remove_prop("no_combat");
    add_exit("south", "/area/tutorial/room/armoury");
    add_exit("north", "/area/tutorial/room/healer");
    add_spawn("/area/tutorial/mob/dummy", 1);
}
