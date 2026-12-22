// Uses SQLite. Player text only ever goes in through ? placeholders.
inherit "std/object";

nosave int db;

void create() {
    set_short("a guestbook");
    set_ids(({ "guestbook", "book" }));
    db = db_open("guestbook");
    db_exec(db, "create table if not exists entries (id integer primary key, who text, line text)");
}

int is_fixed() { return 1; }

void init() {
    add_action("sign", "sign");
    add_action("read", "read");
}

int sign(string arg) {
    if (!arg)
        return notify_fail("Sign with what?\n");
    db_exec(db, "insert into entries (who, line) values (?, ?)", ({ this_player()->short(), arg[0..99] }));
    write("You sign the book.\n");
    return 1;
}

int read(string arg) {
    if (!arg || !id(arg))
        return 0;
    foreach (mixed *row in db_exec(db, "select who, line from entries order by id desc limit 10"))
        write(sprintf("%-16s %s\n", capitalize(row[0]), row[1]));
    return 1;
}
