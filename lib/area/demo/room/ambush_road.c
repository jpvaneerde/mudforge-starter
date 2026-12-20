inherit "std/room";

void create() {
    set_short("Ambush Road");
    set_long("Creatures of about level 4 prowl here.");
    add_exit("north", "/area/demo/room/quiet_stream");
    add_exit("east", "/area/demo/room/black_fen");
    add_spawn("/area/demo/mob/bandit", 4);
}
