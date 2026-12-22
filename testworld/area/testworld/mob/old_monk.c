// Stands his ground and only fights those who start it.
inherit "std/foe";

void create() {
    ::create();
    setup("an old monk", "monk", 5);
    set_long("He leans on his staff and watches you without blinking.");
    set_ids(({ "monk", "old monk" }));
    train("guardian");
    arm("/area/testworld/item/quarter_staff");
    add_topic("monk|himself|name", "I have kept this square quiet for forty years. Do not shake the well.");
    add_topic("well", "Old water, good water. Drink nothing else in the south.");
    add_topic("favour|quest|help|work", "@favour_talk");
    add_topic("inn|potions|innkeeper", "The innkeeper sells healing, and the spirit to use it. Mind the cooldown.");
    set_topic_default("The monk smiles and says nothing at all.");
    set_resist("holy", 50);
}

string favour_talk(object who) {
    string state = "/daemon/system_d"->ask("quest_d", "query_state", ({ who, "quiet_favour" }));
    if (state == "none") {
        "/daemon/system_d"->ask("quest_d", "start", ({ who, "quiet_favour" }));
        return "Since you ask: there is a small matter. See your quest log.";
    }
    return state == "done" ? "You have already done me that kindness." : "Go on with what I asked. Check 'quests' if you forget.";
}

// offers the story quest to anyone who walks up
void on_enter(object who, object from) {
    ::on_enter(who, from);
    if (who && who->is_player() && "/daemon/system_d"->ask("quest_d", "query_state", ({ who, "quiet_favour" })) == "none")
        "/daemon/system_d"->ask("quest_d", "start", ({ who, "quiet_favour" }));
}
