// Timers that survive a restart. A job calls a function in a file at a given time, with one
// argument that must be a string, number, array or mapping. Jobs are saved with save_data.
//
//   "/daemon/schedule_d"->schedule("/area/<zone>/room/x", "open_gate", 600, "north");   // in 10 minutes
//   "/daemon/schedule_d"->schedule_every("/area/<zone>/room/x", "tick", 300, 0);        // every 5 minutes
//   "/daemon/schedule_d"->cancel(id);
//
// A job that came due while the server was down runs once when it starts again.
// A wizard's job may only call the wizard's own files, and a wizard may have 20 of them.

mapping jobs = ([ ]);       // id : ([ "at", "file", "fn", "arg", "every", "by" ])
int next_id = 1;

// saved in the daemon's own data area, which no wizard code can touch
private void save_jobs() {
    store_sync("schedule.jobs", jobs);
    store_sync("schedule.meta", ([ "next": next_id ]));
}

// Each record is its own row in the record store. The first start after the move takes what
// the old single save held.
private void load_all() {
    mapping old, meta;
    int found;
    jobs = store_load("schedule.jobs");
    found += sizeof(jobs);
    meta = store_load("schedule.meta");
    found += sizeof(meta);
    next_id = meta["next"] || 1;
    if (found)
        return;
    old = load_data("schedule");
    if (!mapp(old))
        return;
    jobs = mapp(old["jobs"]) ? old["jobs"] : ([ ]);
    next_id = old["next"] || 1;
    save_jobs();
}

private string owner() {
    string who = file_name(previous_object());
    if (trusted())
        return "root";
    if (sscanf(who, "/wizards/%s/", who) == 1)
        return who;
    return 0;
}

private int count_of(string by) {
    int n;
    foreach (int id in keys(jobs))
        if (jobs[id]["by"] == by)
            n++;
    return n;
}

private int add(string file, string fn, int delay, int every, mixed arg) {
    string by = owner();
    int id;
    if (!by || !stringp(file) || !stringp(fn) || delay < 1 || delay > 30 * 86400 || every < 0)
        return 0;
    if (every && every < 10)
        return 0;
    if (by != "root" && (strsrch(file, "/wizards/" + by + "/") != 0 || count_of(by) >= 20))
        return 0;
    id = next_id++;
    jobs[id] = ([ "at": time() + delay, "file": file, "fn": fn, "arg": arg, "every": every, "by": by ]);
    save_jobs();
    return id;
}

int schedule(string file, string fn, int delay, mixed arg) { return add(file, fn, delay, 0, arg); }
int schedule_every(string file, string fn, int every, mixed arg) { return add(file, fn, every, every, arg); }

int cancel(int id) {
    if (!jobs[id] || jobs[id]["by"] != owner() && !trusted())
        return 0;
    m_delete(jobs, id);
    save_jobs();
    return 1;
}

// the jobs of a wizard, or all of them for the admin's use
mapping query_jobs() { return jobs; }

void run_job(string file, string fn, mixed arg) {
    string err;
    if (!trusted())
        return;
    err = catch(call_other("/daemon/renamed_d"->place(file), fn, arg));
    if (err)
        "/daemon/admin_d"->caught("schedule.log", file + "->" + fn + ": " + err);
}

void tick() {
    int changed;
    if (!trusted())
        return;
    call_out("tick", 5);
    foreach (int id in keys(jobs)) {
        mapping job = jobs[id];
        if (!job || job["at"] > time())
            continue;
        // in a run of its own, so that a long one does not take the time of the others; no timer free: at the next tick
        if (catch(call_out("run_job", 0, job["file"], job["fn"], job["arg"])))
            break;
        if (job["every"])
            job["at"] = time() + job["every"];
        else
            m_delete(jobs, id);
        changed = 1;
    }
    if (changed)
        save_jobs();
}

void create() {
    load_all();
    call_out("tick", 5);
}
