// The skill words of /etc/skill_words.txt that come with the starter. They are written the way a game would add its own.

// summon PATH SECONDS LEVEL
void summon(object user, object subject, string *words, string skill) {
    object helper, foe = user->query_attacker();
    int n = sizeof(words);
    if (!trusted() || n < 3 || !environment(user))
        return;
    // one at a time
    foreach (object ob in all_inventory(environment(user)))
        if (ob->query_master() == user)
            destruct(ob);
    helper = clone_object(words[0]);
    helper->serve(user, user->work_out(implode(words[2..], " "), subject), user->work_out(words[1], subject));
    move_object(helper, environment(user));
    "/daemon/message_d"->send_room(environment(user), "step_appears", ({ capitalize(helper->short()), capitalize(user->short()) }));
    if (foe && environment(foe) == environment(user))
        helper->attack(foe);
}

// teleport PATH
void teleport(object user, object subject, string *words, string skill) {
    if (!trusted() || !sizeof(words) || !subject || !living(subject))
        return;
    if (subject->is_player()) {
        // the place may hold them: may_recall in /daemon/event_d
        string no = "/daemon/event_d"->may("recall", subject, words[0]);
        if (no)
            tell_object(user, no);
        else
            subject->recall_to(words[0]);
    }
    else
        move_object(subject, words[0]);
}

void swap(object user, object subject, string *words, string skill) {
    int mine, theirs;
    if (!trusted() || !subject || subject == user)
        return;
    mine = user->query_hp() * 100 / user->query_max_hp();
    theirs = subject->query_hp() * 100 / subject->query_max_hp();
    user->set_health_percent(theirs);
    subject->set_health_percent(mine);
}

string outdoors(object user, object target, string number) {
    return environment(user)->query_prop("outdoors") ? 0 : "step_only_outdoors";
}
string night(object user, object target, string number) { return "/daemon/time_d"->is_dark() ? 0 : "step_only_at_night"; }

// ---------- targets ----------
object weakest(object user, string arg, string skill) {
    object found = user;
    foreach (object ob in all_inventory(environment(user)))
        if (living(ob) && user->same_side(ob) && ob->query_hp() > 0
            && ob->query_hp() * 100 / max(ob->query_max_hp(), 1) < found->query_hp() * 100 / max(found->query_max_hp(), 1))
            found = ob;
    return found;
}
object *everyone(object user, string arg, string skill) {
    return filter(all_inventory(environment(user)) - ({ user }), (: living($1) && $1->query_hp() > 0 :));
}
