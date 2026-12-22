"""What a game may change about the world and its fights by data: turns or rounds, two weapons, the order of a blow, world events,
quest steps, conversations and what monsters do."""
import sys
from testworld.play import Game

NPC = '''inherit "std/foe";
void create() { ::create(); setup("a wise woman", "woman", 1); set_long("Wise."); load_talk("/area/testworld/talk/woman.txt"); }
'''
with Game(5530) as g:
    g.setting("combat_mode", "turns", "/etc/rules.txt"); g.setting("turn_seconds", "4", "/etc/rules.txt"); g.setting("dual_wield", "on", "/etc/rules.txt")
    g.put("/area/testworld/talk/woman.txt", """[start] What brings you here?
- I look for work. -> work
- I am a hero. -> hero | level 20
- Nothing. -> end
[work] Then talk to me again, and wear a cap.
- I will. -> end | | quest errand; give /area/testworld/item/leather_cap
""")
    g.put("/area/testworld/quest/errand.c", '''inherit "systems/quests/quest";
void create() {
    set_id("errand"); set_title("An errand");
    add_step(([ "text": "Wear a cap.", "type": "wear", "target": "cap" ]));
    add_step(([ "text": "Talk to the woman.", "type": "talk", "target": "woman" ]));
    add_step(([ "text": "Bring her bread.", "type": "deliver", "target": "woman:bread" ]));
    set_reward(700, 5); set_items(({ "/area/testworld/item/torch" })); set_repeat(1);
}
''')
    g.put("/area/testworld/item/woman.c", NPC)
    g.put("/area/testworld/item/dog.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a mad dog", "dog", 1); max_hp = 60; hp = 60; set_long("Mad."); }\n')
    g.put("/area/testworld/item/cat.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a stray cat", "cat", 1); set_long("Stray."); set_state("follow"); }\n')
    g.put("/area/testworld/item/club.c", 'inherit "std/weapon";\nvoid create() { set_short("a club"); set_long("A club."); set_ids(({ "club" })); set_damage(3); }\n')
    g.put("/area/testworld/item/knife.c", 'inherit "std/weapon";\nvoid create() { set_short("a knife"); set_long("A knife."); set_ids(({ "knife" })); set_damage(3); }\n')
    g.put("/area/testworld/room/ring.c", 'inherit "std/room";\nvoid create() { set_short("The Ring"); set_long("Sand."); add_exit("east", "/area/testworld/room/ring2"); }\n')
    g.put("/area/testworld/room/ring2.c", 'inherit "std/room";\nvoid create() { set_short("The Second Ring"); set_long("Sand."); add_exit("west", "/area/testworld/room/ring"); }\n')
    g.put("/game/daemon/lucky_d.c", 'int luck(int damage, object victim, object from, string type) { return victim->is_player() ? 1 : damage; }\n')
    g.put("/game/etc/blow.txt", "lucky|/daemon/lucky_d|luck\n")
    g.put("/game/etc/world_events.txt", "-raid\nharvest|0|5|xp|300||harvest_begins|\n")
    g.put("/game/etc/messages.txt", "harvest_begins|The harvest is in, for %2 minutes!\n")
    g.data_ok()
    g.start()
    a = g.player("boss")
    a.send("goto /area/testworld/room/ring")
    # conversation and quest
    a.send("clone /area/testworld/item/woman"); out = a.send("talk to woman")
    g.check("a conversation offers what you may say", "What brings you here" in out and "1. I look for work" in out and "2. Nothing" in out and "hero" not in out, out)
    out = a.send("talk 1"); g.check("a choice leads on", "wear a cap" in out, out)
    out = a.send("talk 1"); g.check("and starts a quest", "An errand" in out and "over" in out, out)
    out = a.send("wear cap"); g.check("a 'wear' step", "Talk to the woman." in out, out)
    a.send("talk woman"); out = a.send("talk 2"); g.check("a 'talk' step", "Bring her bread." in out, out)
    a.send("clone /area/testworld/item/bread"); a.send("get bread"); out = a.send("give bread to woman")
    g.check("a 'deliver' step ends it", "Quest complete" in out, out)
    g.check("with a thing as reward", "torch" in a.send("inventory"))
    # monsters
    a.send("clone /area/testworld/item/cat"); a.send("east"); out = a.read(7)
    g.check("a monster follows", "stray cat" in out.lower(), out)
    # two weapons, turns
    for x in ("drop torch", "clone /area/testworld/item/club", "clone /area/testworld/item/knife", "get club", "wield club"): a.send(x)
    a.send("get knife"); a.send("wield knife"); out = a.send("inventory")
    g.check("a weapon in each hand", "club (wielded)" in out and "knife (wielded) (other hand)" in out, out)
    a.send("clone /area/testworld/item/dog"); out = a.send("kill dog")
    g.check("a command is a turn: you strike with both, the dog strikes back once", "with a knife" in out and out.count("hits you") == 1 and "Your turn." in out, out)
    g.check("a step of the game's own changes the blow", "hits you for 1." in out, out)
    out = a.read(2.5); g.check("then the game waits for you", "hit" not in out, out)
    out = a.read(3); g.check("but not for ever", "wait too long" in out and "hits you" in out, out)
    out = a.send("pass"); g.check("you may let a turn go by", "bide your time" in out and "You hit" not in out, out)
    # world events
    out = a.send("worldevent harvest"); g.check("a world event of the game's own", "for 5 minutes!" in out, out)
    out = a.send("worldevent raid"); g.check("one that was taken away", "worldevent festival|harvest|stop" in out, out)
    code = g.finish()
sys.exit(code)
