// Reads the locker out of a saved player file, for the admin's lockerof command.
mixed *locker = ({ });

int load(string who) {
    if (!restore_object("/data/players/" + who))
        return 0;
    return 1;
}

string *names() {
    string *all = ({ });
    foreach (mapping entry in locker)
        all += ({ entry["name"] });
    return all;
}
