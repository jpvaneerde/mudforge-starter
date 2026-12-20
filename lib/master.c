// The master object: creates connections and decides what code may do.
// uid is "root", or the wizard's name for code under /wizards/<name>/.

// the daemons that run on their own
void boot() {
    foreach (string daemon in ({ "event_d", "quest_d", "schedule_d", "time_d", "shutdown_d", "craft_d", "clan_d", "vanity_d", "housing_d", "trade_d", "mail_d", "auction_d", "legacy_d", "faction_d", "achievement_d", "mod_d", "bank_d", "social_d", "admin_d", "profession_d", "world_event_d", "tinker_d" })) {
        string err = catch(load_object("/daemon/" + daemon));
        if (err)
            log_file("boot.log", daemon + ": " + err);
    }
}

object connect() {
    return clone_object("/obj/login");
}

int own(string path, string uid) {
    return strsrch(path, "/wizards/" + uid + "/") == 0;
}

int valid_read(string path, string uid, string func) {
    return uid == "root" || strsrch(path, "/data/") != 0;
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
