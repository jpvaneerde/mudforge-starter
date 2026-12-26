// The master object: creates connections and decides what code may do.
// uid is "root", or the wizard's name for code under /wizards/<name>/.

// the daemons that run on their own
void boot() {
    foreach (string daemon in ({ "event_d", "schedule_d", "time_d", "shutdown_d", "mod_d", "social_d", "admin_d", "world_event_d", "idle_d" })) {
        string err = catch(load_object("/daemon/" + daemon));
        if (err)
            "/daemon/admin_d"->caught("boot.log", daemon + ": " + err);
    }
    // the channels remember what was said, which only the game's own code may read: so they do not wait for whoever is first to use them
    catch(load_object("/obj/chat"));
    "/daemon/system_d"->boot();
}

// Called by the engine at every autosave (MUD_AUTOSAVE) and when it stops.
void save_systems() {
    if (find_object("/daemon/system_d"))
        "/daemon/system_d"->collect("sync", ({ }));
}

// Called by the engine when saving goes wrong (why), and with 0 when it works again. copy: it was only the daily copy.
void save_trouble(mixed why, int copy) { "/daemon/admin_d"->save_trouble(why, copy); }

object connect() {
    return clone_object("/obj/login");
}

int own(string path, string uid) {
    return strsrch(path, "/wizards/" + uid + "/") == 0;
}

// a wizard's files are that wizard's own, but for what is in /wizards/<name>/public/
int valid_read(string path, string uid, string func) {
    string *bits;
    if (uid == "root")
        return 1;
    if (strsrch(path, "/data/") == 0)
        return 0;
    bits = explode(path, "/") - ({ "" });
    return sizeof(bits) < 2 || bits[0] != "wizards" || bits[1] == uid || sizeof(bits) > 2 && bits[2] == "public";
}

int valid_write(string path, string uid, string func) {
    return uid == "root" || own(path, uid);
}

int valid_destruct(string target, string uid, string func) {
    return uid == "root" || own(target, uid);
}

int valid_socket(string target, string uid, string func) { return uid == "root"; }
int valid_database(string target, string uid, string func) { return uid == "root"; }
int valid_shadow(string target, string uid, string func) {
    return uid == "root" || own(target, uid);
}
int valid_password(string target, string uid, string func) { return uid == "root"; }
// Redis commands from scripts: only the game's own code, never a wizard's
int valid_redis(string target, string uid, string func) { return uid == "root"; }
int valid_mail(string target, string uid, string func) { return uid == "root"; }
int valid_auth(string target, string uid, string func) { return uid == "root"; }
int valid_memory(string target, string uid, string func) { return uid == "root"; }
int valid_living_name(string target, string uid, string func) { return uid == "root"; }
int valid_exec(string target, string uid, string func) { return uid == "root"; }
int valid_update(string target, string uid, string func) { return uid == "root"; }
int valid_shutdown(string target, string uid, string func) { return uid == "root"; }
int valid_ip(string target, string uid, string func) { return uid == "root"; }
int valid_errors(string target, string uid, string func) { return uid == "root"; }
