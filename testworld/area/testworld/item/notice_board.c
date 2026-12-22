inherit "std/object";

void create() {
    set_short("a notice board");
    set_long("Type 'quests' to read the notices.");
    set_ids(({ "board", "notice board" }));
}

int is_fixed() { return 1; }
int is_board() { return 1; }

mapping offers() {
    return ([
        "goblins": ([ "title": "Cull the goblins in the forest", "kind": "goblin", "need": 3, "xp": 40, "gold": 25 ]),
        "rats": ([ "title": "Clear rats from the meadow", "kind": "rat", "need": 2, "xp": 20, "gold": 15 ]),
        "wolf": ([ "title": "Bring down a wolf", "kind": "wolf", "need": 1, "xp": 60, "gold": 50 ]),
    ]);
}
