inherit "std/object";

void create() {
    set_short("a notice board");
    set_long("Type 'quests' to read the notices.");
    set_ids(({ "board", "notice board" }));
}

int is_fixed() { return 1; }
int is_board() { return 1; }

// the quests on it: files in /area/testworld/quest
string *offers() { return ({ "goblins", "rats", "wolf" }); }
