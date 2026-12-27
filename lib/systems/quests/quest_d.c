// Quests with several steps. Progress lives in the player's "story" property, so it is saved
// with the character. Quest files are found under /area/*/quest/ (the folders of content_dirs in game.txt) when the server starts.

mapping quests = ([ ]);
nosave mapping files = ([ ]);       // the id of a quest : its file

private void know(object q) {
    quests[q->query_id()] = q;
    files[q->query_id()] = explode(file_name(q), "#")[0];
}

// the quest of this id. One whose file was changed (update, qedit) is taken in as it is now.
object query_quest(string id) {
    object q = quests[id];
    if (!q && files[id] && !catch(q = load_object(files[id])) && q && q->query_id() == id)
        quests[id] = q;
    return quests[id];
}

// the step someone is at. When a change took it out of the quest, that is the last one there is.
private mapping step_now(object q, mapping st) {
    mixed *steps = q->query_steps();
    if (st["step"] >= sizeof(steps)) {
        st["step"] = max(sizeof(steps) - 1, 0);
        st["count"] = 0;
    }
    return sizeof(steps) ? steps[st["step"]] : ([ ]);
}

private void load_area(string folder) {
    string *files;
    if (catch(files = get_dir(folder)) || !files)
        return;
    foreach (string file in files) {
        object q;
        string err, name;
        if (sscanf(file, "%s.c", name) != 1)
            continue;
        err = catch(q = load_object(folder + name));
        if (err)
            "/daemon/admin_d"->caught("quests.log", "cannot load " + folder + file + ": " + err);
        else if (q && q->query_id())
            know(q);
    }
}

void load_quests() {
    if (!trusted())
        return;
    foreach (string dir in "/daemon/config_d"->content_dirs()) {
        string *areas;
        if (!catch(areas = get_dir(dir + "/")) && areas)
            foreach (string area in areas)
                load_area(dir + "/" + area + "/quest/");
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
    if (query_quest(q->query_id()) && query_quest(q->query_id()) != q)
        return "/daemon/message_d"->text("quest_another_quest_already_has_that", ({  })) + "\n";
    know(q);
    return 0;
}

// what wizards published with qedit. The file may have been changed since, so its id must still be the wizard's own.
private void load_wizards() {
    mapping all = "/systems/quests/qedit"->query_published();
    foreach (string path in keys(all)) {
        object q;
        string err = catch(q = load_object(path));
        if (err)
            "/daemon/admin_d"->caught("quests.log", "cannot load " + path + ": " + err);
        else if (q && q->query_id() == all[path] && !query_quest(all[path]))
            know(q);
    }
}

int start(object who, string id);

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

string *query_ids() { return keys(quests); }

private mapping story(object who) {
    mixed s = who->query_prop("story");
    return mapp(s) ? s : ([ ]);
}

// "none", "active" or "done"
string query_state(object who, string id) {
    mapping st = story(who)[id];
    // one that may be done again is as good as new after its hours
    if (!st || st["done"] && query_quest(id) && query_quest(id)->query_repeat() && st["at"] + 3600 * query_quest(id)->query_repeat() <= time())
        return "none";
    return st["done"] ? "done" : "active";
}

private void say_step(object who, object q, int n) {
    "/daemon/message_d"->send(who, "quest_step", ({ q->query_title(), q->query_steps()[n]["text"] }));
}

// a wizard's code may hand out and move on wizards' quests, not the game's own
private int is_free(string id) { return trusted() || query_quest(id) && strsrch(file_name(query_quest(id)), "/wizards/") == 0; }

int start(object who, string id) {
    mapping all;
    object q = query_quest(id);
    if (!q || !is_free(id) || !objectp(who) || !who->is_player() || query_state(who, id) != "none" || !allowed(q, who))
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
        if (who->query_level() >= to_int(step_now(query_quest(id), story(who)[id])["target"]))
            advance(who, id);
}

void advance(object who, string id) {
    mapping all = story(who);
    mapping st = all[id];
    object q = query_quest(id);
    int pays;
    if (!q || !is_free(id) || !st || st["done"] || !allowed(q, who))
        return;
    st["step"] = st["step"] + 1;
    st["count"] = 0;
    if (st["step"] >= sizeof(q->query_steps())) {
        // the game's own quests pay; a wizard's are for story and testing
        pays = strsrch(file_name(q), "/wizards/") != 0;
        st["done"] = 1;
        "/daemon/message_d"->send(who, pays ? "quest_done_pays" : "quest_done", ({ q->query_title(), q->query_xp(), q->query_gold() }));
        if (pays) {
            who->grant(q->query_xp(), q->query_gold());
            // (a thing that does not load is told of, and the quest is done all the same: else it could be done and paid again)
            foreach (string path in q->query_items()) {
                object gift;
                string slip = catch(gift = clone_object(path));
                if (gift)
                    who->receive(gift);
                else
                    "/daemon/admin_d"->caught("quests.log", id + ": cannot give " + path + ": " + slip);
            }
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
        object q = query_quest(id);
        mapping step;
        if (!q)
            continue;
        if (st["done"]) {
            text += "/daemon/message_d"->text("quest_finished", ({ q->query_title() })) + "\n";
            continue;
        }
        step = step_now(q, st);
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
        object q = query_quest(id);
        if (q && !all[id]["done"] && step_now(q, all[id])["type"] == type)
            ids += ({ id });
    }
    return ids;
}

// ---------- notice boards ----------
// A thing in a room with is_board() and   string *offers() { return ({ "rats", "wolf" }); }   offers those quests: 'accept rats'.
// (A board of an older game gives a mapping, id : ([ "title", "kind", "need", "xp", "gold" ]); it is made into quests here.)
private string *offered(object room) {
    foreach (object ob in room ? all_inventory(room) : ({ })) {
        mixed offers;
        if (!ob->is_board())
            continue;
        offers = ob->offers();
        if (mapp(offers)) {
            foreach (string id in keys(offers)) {
                mapping o = offers[id];
                object q;
                if (query_quest(id) || query_maker(ob) != "root" || strsrch(file_name(ob), "/wizards/") == 0)
                    continue;
                q = clone_object("/systems/quests/quest");
                q->set_id(id);
                q->set_title(o["title"]);
                q->add_step(([ "text": o["title"], "type": "kill", "target": o["kind"], "need": o["need"] ]));
                q->set_reward(o["xp"], o["gold"]);
                quests[id] = q;
            }
            offers = keys(offers);
        }
        return pointerp(offers) ? filter(offers, (: query_quest($1) :)) : ({ });
    }
    return 0;
}

// quests, accept <id>, abandon <id>
string command(object who, string verb, string arg) {
    string *here, *new = ({ });
    string out = "", mine;
    if (!trusted() || !objectp(who) || !who->is_player())
        return 0;
    if (verb == "abandon") {
        mapping all = story(who);
        if (!arg || !all[arg] || all[arg]["done"])
            return "/daemon/message_d"->text("quest_abandon_which", ({ })) + "\n";
        m_delete(all, arg);
        who->set_prop("story", all);
        return "/daemon/message_d"->text("quest_abandoned", ({ })) + "\n";
    }
    here = offered(environment(who));
    foreach (string id in here || ({ }))
        if (query_state(who, id) == "none")
            new += ({ id });
    if (verb == "accept") {
        if (!arg || member(new, arg) < 0)
            return "/daemon/message_d"->text("quest_none_such_here", ({ })) + "\n";
        // 0 when they do not trust you yet, or it comes after another: start() has said so
        if (start(who, arg))
            "/daemon/message_d"->send(who, "quest_accepted", ({ query_quest(arg)->query_title() }));
        return "";
    }
    foreach (string id in sort_array(new, 1))
        out += "/daemon/message_d"->text("quest_offered", ({ id, query_quest(id)->query_title(), query_quest(id)->query_xp(), query_quest(id)->query_gold() })) + "\n";
    mine = "/daemon/system_d"->text("quest_lines", ({ who }));
    if (mine != "")
        out += "/daemon/message_d"->text("quest_your_quests", ({ mine }));
    return out == "" ? "/daemon/message_d"->text("quest_no_quests", ({ })) + "\n" : out;
}

// what an older version kept in the player for the boards goes to where the other quests are
void on_login(object who) {
    mapping all, old;
    string *done;
    mixed *was;
    if (!trusted() || !objectp(who))
        return;
    was = who->take_old_quests();
    old = was[0];
    done = was[1];
    if (!sizeof(old) && !sizeof(done))
        return;
    all = story(who);
    foreach (string id in done)
        if (!all[id])
            all[id] = ([ "step": 0, "count": 0, "done": 1, "at": time() ]);
    foreach (string id in keys(old))
        if (!all[id])
            all[id] = ([ "step": 0, "count": old[id]["have"], "done": 0 ]);
    who->set_prop("story", all);
}
void on_start_over(object who) { if (trusted()) who->remove_prop("story"); }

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
varargs void progress(object who, string type, mixed thing, int wizards) {
    // what a wizard made counts for that wizard's quests alone
    if (!objectp(who) || !who->is_player())
        return;
    wizards = wizards || objectp(thing) && "/daemon/event_d"->is_wizards(thing) || environment(who) && "/daemon/event_d"->is_wizards(environment(who));
    foreach (string id in active(who, type)) {
        mapping all = story(who);
        mapping step = step_now(query_quest(id), all[id]);
        int need = step["need"] ? step["need"] : 1;
        if (!allowed(query_quest(id), who) || !fits(step["target"], thing) || !is_free(id) || wizards && strsrch(file_name(query_quest(id)), "/wizards/") != 0)
            continue;
        all[id]["count"] = all[id]["count"] + 1;
        who->set_prop("story", all);
        if (all[id]["count"] >= need)
            advance(who, id);
        else
            "/daemon/message_d"->send(who, "quest_progress", ({ query_quest(id)->query_title(), all[id]["count"], need }));
    }
}

// what the rest of the game announces, as steps (see steps.txt)
void on_death(object victim, object killer, mixed fighters) {
    if (!objectp(victim) || victim->is_player())
        return;
    foreach (object p in pointerp(fighters) ? fighters : ({ killer }))
        progress(p, "kill", victim->query_kind(), "/daemon/event_d"->is_wizards(victim));
}
void on_enter(object who, object from) { if (objectp(who) && environment(who)) progress(who, "visit", file_name(environment(who))); }
void on_get(object who, object item) { progress(who, "get", item); }
void on_wear(object who, object item) { progress(who, "wear", item); }
void on_wield(object who, object item) { progress(who, "wield", item); }
void on_use(object who, object item, object target) { progress(who, "use", item); }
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
        string target = step_now(query_quest(id), story(who)[id])["target"];
        if (sscanf(target, "%s:%s", person, thing) == 2 && fits(person, to) && fits(thing, item)) {
            progress(who, "deliver", target, "/daemon/event_d"->is_wizards(to) || "/daemon/event_d"->is_wizards(item));
            return;
        }
    }
}

// "level": the target is a number. Someone who is there already is past it at once.
void on_level(object who, int level) { check_level(who); }
