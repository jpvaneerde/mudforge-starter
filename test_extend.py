"""Changing the starter without editing it: a game's own layer in /game, systems that refuse or change what happens, add rows to
any table and new words for skills."""
import sys
from testworld.play import Game

with Game(5520) as g:
    # ----- the game's own layer
    g.put("/game/std/torch.c", 'inherit "core/std/torch";\nvoid create() { set_short("a very odd torch"); set_long("Odd."); set_ids(({ "torch" })); }\n')
    g.put("/game/etc/game.txt", "name|Layered Mud\n")
    g.put("/game/etc/rules.txt", "potion_cooldown|7\n")
    g.put("/game/etc/channels.txt", "-ooc\nchat|[gossip]|bold magenta\ndream|[dream]|bold blue\n")
    g.put("/game/etc/messages.txt", "player_drop_what|Let go of what?\n")
    g.put("/game/etc/socials.txt", "!replace\nyodel|You yodel.|%n yodels.|You yodel at %t.|%n yodels at you.|%n yodels at %t.\n")
    g.put("/game/help/basics.txt", "Our own basics.\n")
    g.put("/game/systems/extra/extra_d.c", 'string command(object who, string arg) { return "Extra! " + "/obj/rules"->query_potion_cooldown() + "\\n"; }\n')
    g.put("/game/systems/extra/commands.txt", "extra||/systems/extra/extra_d|command|wa||\n")
    # ----- a system that has a say, and that brings a skill
    g.put("/systems/say/say_d.c", '''
string may_move(object who, string way, string path) { return way == "north" && strsrch(path, "/world/") < 0 ? "A voice says no." : 0; }
string may_drop(object who, object item) { return item->id("coin") ? "The coin sticks to your hand." : 0; }
int adjust_price(int n, object who, object item) { return 77; }
int adjust_max_health(int n, object who) { return n + 1000; }
string score_lines(object who) { return "The voice likes you.\\n"; }
void zap(object user, object subject, string *words, string skill) { tell_object(user, "Zap " + user->work_out(implode(words, " "), subject) + "!\\n"); }
''')
    g.put("/systems/say/skills.txt", "zap|*|1|0|1|a zap\ncallwolf|*|1|0|1|call a wolf\n")
    g.put("/systems/say/skill_words.txt", "step|zap|/systems/say/say_d|zap|\n")
    g.put("/systems/say/skill_effects.txt", "zap|self|zap 40 + 2\ncallwolf|self|summon /systems/say/wolf 60 level + 4\n")
    g.put("/systems/say/wolf.c", 'inherit "std/ally";\nvoid create() { ::create(); setup("a grey wolf", "wolf", 1); set_long("A wolf."); }\n')
    g.put("/area/testworld/room/ring.c", 'inherit "std/room";\nvoid create() { set_short("The Ring"); set_long("Sand."); add_exit("out", "/area/testworld/room/village_square"); add_item("/area/testworld/item/dog"); }\n')
    g.put("/area/testworld/item/dog.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a mad dog", "dog", 3); set_long("Mad."); }\n')
    # ----- another map, another sky
    g.put("/map/moon/terrain.txt", "~~~~~\n~..#~\n~.o.~\n~~~~~\n")
    g.put("/map/moon/ground.txt", ".|yes|1|,|0|||dust\no|yes|1|o|0|glass||glass\n#|yes|1|=|0|road||track\n~|no|1| |0||overland_the_sea_lies_to|\n")
    g.put("/map/moon/places.csv", "Tranquil|1|1|village|A\n")
    g.put("/map/moon/terrain_text.txt", ".|Dust|Grey dust.|Grey dust, again.\no|Glass|Black glass.\n#|Track|A track.\n")
    g.put("/map/ships.txt", "8|12|/world/moon/2_2\n")
    g.put("/game/etc/weather.txt", "!replace\nsnow|1||cold||0|snow_comes|snow_lies\n")
    g.put("/game/etc/phases.txt", "!replace\neverdark|0|dark|snow_comes\n")
    g.put("/game/etc/seasons.txt", "!replace\nmoonspring|3\n")
    g.put("/game/etc/messages.txt", g.read("/game/etc/messages.txt") + "snow_comes|Snow falls.\nsnow_lies|Snow lies deep. \n")
    # ----- a command under another name: every text follows
    g.put("/game/etc/commands.txt", "drop|discard|self|drop|||\nquests|errands|/systems/quests/quest_d|command|wva|quests|\nlook|peer|self|look|||\n")
    g.data_ok()
    g.start()
    a = g.player("boss")
    out = a.send("clone /std/torch"); out += a.send("peer")
    g.check("a file in /game stands in for the starter's and builds on it", "very odd torch" in out, out)
    out = a.send("channels")
    g.check("table rows are replaced, added and taken away", "dream" in out and "ooc" not in out, out)
    out = a.send("chat hello"); g.check("the changed row is used", "[gossip]" in out, out)
    out = a.send("discard"); g.check("so is a changed message", "Let go of what?" in out, out)
    out = a.send("socials"); g.check("!replace starts a table afresh", "yodel" in out and "bow" not in out, out)
    out = a.send("help basics"); g.check("and a help page", "Our own basics." in out, out)
    out = a.send("extra"); g.check("a system in /game works, with the game's own rule", "Extra! 7" in out, out)
    out = a.send("clone /core/std/torch"); g.check("/core can only be inherited", "cannot be loaded" in out or "error" in out.lower(), out)
    out = a.send("north"); g.check("a system can refuse a step", "A voice says no." in out, out)
    a.send("get coin"); out = a.send("discard coin"); g.check("and a drop", "sticks to your hand" in out, out)
    out = a.send("score"); g.check("it changes a number and adds to 'score'", "/10" in out and "The voice likes you." in out, out)
    a.send("goto /area/testworld/room/inn"); out = a.send("list"); g.check("it sets prices", " 77" in out or "77 " in out, out)
    out = a.send("zap"); g.check("a skill step that a system brings", "Zap 42!" in out, out)
    a.send("goto /area/testworld/room/ring"); out = a.send("callwolf"); g.check("a summoned helper appears", "a grey wolf" in out.lower(), out)
    out = a.send("kill dog", 15); g.check("the foe falls and you are paid", "dies" in out and "experience" in out, out)
    out = a.send("time"); g.check("the day, the weather and the seasons are the game's own", "everdark, snow, moonspring" in out, out)
    a.send("goto /world/8_12"); out = a.send("ship"); g.check("a ship leads to another map", "Dust" in out or "Glass" in out, out)
    g.check("whose ground is its own, under the same sky", "Black glass." in out and "Snow lies deep." in out and "Tranquil" in out, out)
    out = a.send("map"); g.check("it is drawn its own way", ",,=" in out.replace("o,,=", ",,=") or ",=" in out, out)
    out = a.read(2); a.send("west", 2.5); out = a.send("north", 2.5); g.check("and you can walk it", "Tranquil" in out and "in" in out, out)
    out = a.send("in", 2); g.check("to a village with an inn", "lockers" in out.lower() or "inn" in out.lower(), out)
    out = a.send("help newbie"); g.check("help follows a renamed command", "'peer'" in out and "'look'" not in out and "{cmd" not in out, out)
    out = a.send("help drop"); g.check("so does the help of the command", "discard" in out, out)
    out = a.send("brief"); g.check("and a message", "'peer' still shows" in out, out)
    out = a.send("help"); g.check("no tag is left showing", "{" not in out, out)
    code = g.finish()
sys.exit(code)
