// Quests with several steps. Progress lives in the player's "story" property, so it is saved
// with the character. Quest files are found under /area/*/quest/ when the server starts.

mapping quests = ([ ]);

void load_quests() {
    if (!trusted())
        return;
    foreach (string area in get_dir("/area/")) {
        string *files;
        if (catch(files = get_dir("/area/" + area + "/quest/")) || !files)
            continue;
        foreach (string file in files) {
            object q;
            string err, name;
            if (sscanf(file, "%s.c", name) != 1)
                continue;
            err = catch(q = load_object("/area/" + area + "/quest/" + name));
            if (err)
                log_file("quests.log", "cannot load " + area + "/" + file + ": " + err);
            else if (q && q->query_id())
                quests[q->query_id()] = q;
        }
    }
}

// a quest made with qedit, loaded when it is published; the file must be one qedit wrote
string load_built(string path) {
    object q;
    mixed err;
    if (previous_object() != find_object("/systems/quests/qedit"))
        return "/daemon/message_d"->text("quest_only_the_quest_editor_loads", ({  })) + "\n";
    if (!sizeof(regexp(({ path }), "^/(" + ("/daemon/config_d"->get("built_dir") || "/area/built")[1..] + "|wizards/[a-z]+)/quest/[a-z0-9_]+$")))
        return "/daemon/message_d"->text("quest_that_is_not_a_quest", ({  })) + "\n";
    err = catch(q = load_object(path));
    if (err || !q || !q->query_id())
        return "/daemon/message_d"->text("quest_the_quest_does_not_load", ({  })) + "\n";
    if (quests[q->query_id()] && quests[q->query_id()] != q)
        return "/daemon/message_d"->text("quest_another_quest_already_has_that", ({  })) + "\n";
    quests[q->query_id()] = q;
    return 0;
}

// what wizards published with qedit. The file may have been changed since, so its id must still be the wizard's own.
private void load_wizards() {
    mapping all = "/systems/quests/qedit"->query_published();
    foreach (string path in keys(all)) {
        object q;
        string err = catch(q = load_object(path));
        if (err)
            log_file("quests.log", "cannot load " + path + ": " + err);
        else if (q && q->query_id() == all[path] && !quests[all[path]])
            quests[all[path]] = q;
    }
}

void create() {
    load_quests();
    load_wizards();
}

// May the code that runs now move someone along in this quest? The game's own code always. A wizard's monster or room only in
// that wizard's own quests, which pay nothing, and only for someone who is in a room of that wizard.
private int allowed(object q, object who) {
    string owner, rest;
    if (trusted())
        return 1;
    return sscanf(file_name(q), "/wizards/%s/%s", owner, rest) == 2 && environment(who)
        && strsrch(file_name(environment(who)), "/wizards/" + owner + "/") == 0;
}

object query_quest(string id) { return quests[id]; }
string *query_ids() { return keys(quests); }

private mapping story(object who) {
    mixed s = who->query_prop("story");
    return mapp(s) ? s : ([ ]);
}

// "none", "active" or "done"
string query_state(object who, string id) {
    mapping st = story(who)[id];
    // one that may be done again is as good as new after its hours
    if (!st || st["done"] && quests[id] && quests[id]->query_repeat() && st["at"] + 3600 * quests[id]->query_repeat() <= time())
        return "none";
    return st["done"] ? "done" : "active";
}

private void say_step(object who, object q, int n) {
    "/daemon/message_d"->send(who, "quest_step", ({ q->query_title(), q->query_steps()[n]["text"] }));
}

int start(object who, string id) {
    mapping all;
    object q = quests[id];
    if (!q || !objectp(who) || !who->is_player() || query_state(who, id) != "none" || !allowed(q, who))
        return 0;
    if (q->query_requires_faction() && "/daemon/system_d"->ask("faction_d", "points", ({ who->query_name(), q->query_requires_faction() })) < q->query_requires_points()) {
        "/daemon/message_d"->send(who, "quest_they_look_you_over", ({ }));
        return 0;
    }
    // one that comes after another
    if (q->query_after() && query_state(who, q->query_after()) != "done") {
        "/daemon/message_d"->send(who, "quest_not_yet", ({ }));
        return 0;
    }
    all = story(who);
    all[id] = ([ "step": 0, "count": 0, "done": 0 ]);
    who->set_prop("story", all);
    if (q->query_intro() != "")
        tell_object(who, q->query_intro() + "\n");
    say_step(who, q, 0);
    check_level(who);
    return 1;
}

void advance(object who, string id);

private void check_level(object who) {
    foreach (string id in active(who, "level"))
        if (who->query_level() >= to_int(quests[id]->query_steps()[story(who)[id]["step"]]["target"]))
            advance(who, id);
}

void advance(object who, string id) {
    mapping all = story(who);
    mapping st = all[id];
    object q = quests[id];
    int pays;
    if (!q || !st || st["done"] || !allowed(q, who))
        return;
    st["step"] = st["step"] + 1;
    st["count"] = 0;
    if (st["step"] >= sizeof(q->query_steps())) {
        // only the game's own quests (under /area) pay; a wizard's are for story and testing
        pays = strsrch(file_name(q), "/area/") == 0;
        st["done"] = 1;
        "/daemon/message_d"->send(who, pays ? "quest_done_pays" : "quest_done", ({ q->query_title(), q->query_xp(), q->query_gold() }));
        if (pays) {
            who->grant(q->query_xp(), q->query_gold());
            foreach (string path in q->query_items())
                who->receive(clone_object(path));
            "/daemon/system_d"->ask("achievement_d", "count", ({ who->query_name(), "quests", 1 }));
        }
        st["at"] = time();
        who->set_prop("story", all);
        "/daemon/event_d"->emit("quest_done", environment(who), who, id);
        return;
    }
    say_step(who, q, st["step"]);
    who->set_prop("story", all);
    check_level(who);
}

// the progress text for the quests command
string quest_lines(object who) { return summary(who); }
string summary(object who) {
    string text = "";
    mapping all = story(who);
    foreach (string id in sort_array(keys(all), 1)) {
        mapping st = all[id];
        object q = quests[id];
        mapping step;
        if (!q)
            continue;
        if (st["done"]) {
            text += "/daemon/message_d"->text("quest_finished", ({ q->query_title() })) + "\n";
            continue;
        }
        step = q->query_steps()[st["step"]];
        text += "  " + q->query_title() + ": " + step["text"];
        if (step["need"] > 1)
            text += "/daemon/message_d"->text("quest_count", ({ st["count"], step["need"] }));
        text += "\n";
    }
    return text;
}

// the ids of the player's active quests whose current step is of this type
private string *active(object who, string type) {
    string *ids = ({ });
    mapping all = story(who);
    foreach (string id in keys(all)) {
        object q = quests[id];
        if (q && !all[id]["done"] && q->query_steps()[all[id]["step"]]["type"] == type)
            ids += ({ id });
    }
    return ids;
}

// is this the thing the step asks for? a word: that word; an object: one that answers to it, or whose file it is; no target: anything
private int fits(string target, mixed thing) {
    string path;
    if (!target || target == "" || target == "any")
        return 1;
    if (stringp(thing))
        return thing == target;
    if (!objectp(thing))
        return 0;
    path = explode(file_name(thing), "#")[0];
    return path == target || thing->id(target);
}

// Someone did something that a step of this type may be waiting for. A system with steps of its own calls this too:
//   "/daemon/system_d"->ask("quest_d", "progress", ({ player, "fish", item }))      for a step of type "fish"
void progress(object who, string type, mixed thing) {
    if (!objectp(who) || !who->is_player())
        return;
    foreach (string id in active(who, type)) {
        mapping all = story(who);
        mapping step = quests[id]->query_steps()[all[id]["step"]];
        int need = step["need"] ? step["need"] : 1;
        if (!allowed(quests[id], who) || !fits(step["target"], thing))
            continue;
        all[id]["count"] = all[id]["count"] + 1;
        who->set_prop("story", all);
        if (all[id]["count"] >= need)
            advance(who, id);
        else
            "/daemon/message_d"->send(who, "quest_progress", ({ quests[id]->query_title(), all[id]["count"], need }));
    }
}

// what the rest of the game announces, as steps (see steps.txt)
void on_death(object victim, object killer, mixed fighters) {
    if (!objectp(victim) || victim->is_player())
        return;
    foreach (object p in pointerp(fighters) ? fighters : ({ killer }))
        progress(p, "kill", victim->query_kind());
}
void on_enter(object who, object from) { if (objectp(who) && environment(who)) progress(who, "visit", file_name(environment(who))); }
void on_get(object who, object item) { progress(who, "get", item); }
void on_wear(object who, object item) { progress(who, "wear", item); }
void on_wield(object who, object item) { progress(who, "wield", item); }
void on_buy(object who, object item, int price) { progress(who, "buy", item); }
void on_gather(object who, string material) { progress(who, "gather", material); }
void on_craft(object who, object item) { progress(who, "craft", item); }
void on_skill(object who, string skill, object target) { progress(who, "skill", skill); }
void on_ask(object who, object monster, string topic) { progress(who, "talk", monster); }

// "deliver": the target is "<who>:<what>"
void on_give(object who, object to, object item) {
    string *active_ids = active(who, "deliver");
    if (!trusted() || !objectp(who) || !who->is_player())
        return;
    foreach (string id in active_ids) {
        string person, thing;
        string target = quests[id]->query_steps()[story(who)[id]["step"]]["target"];
        if (sscanf(target, "%s:%s", person, thing) == 2 && fits(person, to) && fits(thing, item)) {
            progress(who, "deliver", target);
            return;
        }
    }
}

// "level": the target is a number. Someone who is there already is past it at once.
void on_level(object who, int level) { check_level(who); }
