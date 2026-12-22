// A small story quest: the old monk at the stream asks for a favour.
inherit "systems/quests/quest";

void create() {
    set_id("quiet_favour");
    set_title("A quiet favour");
    set_intro("The old monk says: \"The rats in the meadow gnaw at my garden. Thin them out, and come back.\"");
    add_step(([ "text": "Kill two rats.", "type": "kill", "target": "rat", "need": 2 ]));
    add_step(([ "text": "Walk back to the quiet stream.", "type": "visit", "target": "/area/testworld/room/quiet_stream" ]));
    set_reward(45, "/obj/rules"->days_pm(8));
}
