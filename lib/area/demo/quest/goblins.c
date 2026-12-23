// On the notice board.
inherit "systems/quests/quest";

void create() {
    set_id("goblins");
    set_title("Cull the goblins in the forest");
    add_step(([ "text": "Kill three goblins.", "type": "kill", "target": "goblin", "need": 3 ]));
    set_reward(40, 25);
}
