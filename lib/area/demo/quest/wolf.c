// On the notice board.
inherit "systems/quests/quest";

void create() {
    set_id("wolf");
    set_title("Bring down a wolf");
    add_step(([ "text": "Kill a wolf.", "type": "kill", "target": "wolf", "need": 1 ]));
    set_reward(60, 50);
}
