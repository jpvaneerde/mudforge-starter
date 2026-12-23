// On the notice board.
inherit "systems/quests/quest";

void create() {
    set_id("rats");
    set_title("Clear rats from the meadow");
    add_step(([ "text": "Kill two rats.", "type": "kill", "target": "rat", "need": 2 ]));
    set_reward(20, 15);
}
