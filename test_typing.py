"""What players type: capitals, articles, numbers, "all", signs, slips; settings that would break the game; a game without mana."""
import re, subprocess, sys
from testworld.play import Game

with Game(5574) as g:
    g.put("/area/testworld/item/scroll.c", 'inherit "std/object";\nvoid create() { set_short("an old scroll"); set_ids(({ "scroll" })); set_long("Tiny letters."); }\n'
          'void init() { add_action("read_it", "read"); }\nint read_it(string arg) { if (!is_meant(arg)) return 0; write("It says: " + query_verb() + ".\\n"); return 1; }\n')
    g.put("/game/etc/rules.txt", "escape_fails_one_in|1\nrevive_rounds|8\n")      # walking out of a fight always fails, but for someone just revived
    g.start()
    boss, vera, wim = g.player("boss"), g.player("vera"), g.player("wim")
    def at(who, room): boss.send("goto /area/testworld/room/" + room); boss.send("summon " + who); boss.send("goto /area/wizhall/room/hall")
    boss.send("setgold vera 5000"); at("vera", "market_stall"); vera.read(0.3)
    out = vera.send("Buy a Dagger") + vera.send("BUY THE SHARP DAGGER") + vera.send("Wield  the Dagger")
    g.check("capitals and articles do not count", out.count("You buy a sharp dagger") == 2 and "You wield a sharp dagger" in out, out)
    out = vera.send("drop Dagger 2"); g.check("the second of two", "You drop a sharp dagger" in out and vera.send("i").count("sharp dagger") == 1, out)
    out = vera.send("get dagger 2") + vera.send("get 1.dagger"); g.check("there is no second one now", "There is no dagger 2 here" in out and "You take a sharp dagger" in out, out)
    out = vera.send("Go West"); g.check("go west is west", "Village Square" in out, out); vera.send("east")
    g.check("a way that is none", "can't go" in vera.send("go sideways") and "Go where" in vera.send("go"))
    out = vera.send("'hello  there") + vera.send(":waves") + vera.send('"Hi'); g.check("signs for say and emote", "You say: hello  there" in out and "Vera waves" in out and "You say: Hi" in out, out)
    for typed, meant in (("lok", "look"), ("inventroy", "inventory"), ("quests now", None), ("baash x", "bash"), ("smle", "smile"), ("xyzzy", None), ("shutdwn", None), ("inven", "inventory")):
        out = vera.send(typed); g.check(f"'{typed}' may be {meant}", f"Did you mean '{meant}'" in out if meant else "Did you mean" not in out, out)

    at("vera", "village_square"); boss.send("giveitem vera /area/testworld/item/scroll"); vera.read(0.5); out = vera.send("Read the scroll"); g.check("a thing's own word comes first", "It says: read" in out, out)
    out = vera.send("read board") + vera.send("examine scroll"); g.check("and otherwise it is a word for look", "read the notices" in out and "Tiny letters" in out, out); vera.send("drop scroll")
    at("vera", "market_stall"); vera.read(0.3)

    out = vera.send("Score Short") + vera.send("Chat Off") + vera.send("Chat On"); g.check("the word after a command may have a capital too", "level 1," in out and "World chat is off" in out and "[chat]" not in out, out); vera.send("score full")
    at("vera", "village_square"); out = vera.send("Accept Rats"); g.check("also for a quest", "Clear rats" in out, out); at("vera", "market_stall"); vera.read(0.3)

    # all of it
    out = vera.send("sell all"); g.check("sell all leaves what you wield", out.count("You sell") == 1 and "wielded" in vera.send("i"), out)
    for thing in ("leather cap", "leather jerkin", "healing potion"): vera.send("buy " + thing); vera.send("drop " + thing)
    vera.send("buy healing potion"); vera.send("drop healing potion")
    out = vera.send("wear all"); g.check("wear all takes one for each place", "You wear a leather cap" in out and "You wear a leather jerkin" in out, out)
    out = vera.send("get all potion"); g.check("get all of a kind, until the hands are full", out.count("You take a healing potion") == 1 and "no room for more" in out, out)
    out = vera.send("drop all"); g.check("drop all keeps what is worn and wielded", out.count("You drop") == 1 and "worn" in vera.send("i"), out)
    g.check("nothing of that kind", "nothing to take" in vera.send("get all swords")); vera.send("remove all"); out = vera.send("i"); g.check("remove all", "worn" not in out, out)
    vera.send("wear all"); vera.send("unwield"); vera.send("drop all")
    at("vera", "market_stall"); vera.send("buy dagger"); vera.send("buy healing potion"); at("vera", "market_hall"); vera.read(0.3)
    out = vera.send("auction sell The Healing Potion 12") + vera.send("Auction Sell Dagger 1 10"); g.check("a thing of two words, or the first of its kind, at auction", "a healing potion for 12 gold" in out and "a sharp dagger for 10 gold" in out, out)
    at("vera", "inn"); vera.send("buy leather bag"); vera.send("buy healing potion"); vera.send("buy healing potion"); vera.send("buy healing potion")
    out = vera.send("drop all") ; out2 = vera.send("get all"); g.check("get all fills the hands and then the bag", out.count("You drop") == 3 and out2.count("healing potion") == 3 and "1 of 10" in vera.send("i"), out + out2)
    out = vera.send("put all in bag"); g.check("put all in a bag", "3 of 10" in vera.send("i"), out)
    out = vera.send("get all from bag"); g.check("get all from a bag, as far as the hands go", out.count("You take") == 2, out)
    out = vera.send("Store All"); g.check("store all", out.count("You lock away") == 3 and "3 of 50" in vera.send("locker"), out)
    out = vera.send("retrieve all healing"); g.check("retrieve all", out.count("from your locker") == 3 and "0 of 50" in vera.send("locker"), out)
    at("wim", "inn"); vera.read(0.3); out = vera.send("give all to Wim"); g.check("give all, as much as they can hold", out.count("You give a healing potion to Wim") == 2, out)
    out = vera.send("look at Wim"); g.check("look at someone by the name you see", "don't see" not in out, out)

    # one of three goblins, and a last blow
    at("vera", "dark_forest"); vera.read(0.3); out = vera.send("Kill the Goblin 2"); g.check("the second goblin", "You attack a goblin" in out, out)
    # a real last blow, then a healer
    g.put("/area/testworld/mob/brute.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a brute", "brute", 1); max_hp = hp = 500; }\nint strike_damage() { return 5000; }\n')
    hana = g.player("hana", cls="healer"); boss.send("advance hana 10"); at("vera", "sunny_meadow"); at("hana", "sunny_meadow"); boss.send("goto /area/testworld/room/sunny_meadow"); boss.send("clone /area/testworld/mob/brute"); vera.read(0.3)
    out = vera.send("kill brute", 5); g.check("health is never shown below nought", re.search(r"hits you for \d+\. \(0/\d+\)", out) and "You fall" in out, out)
    out = hana.send("revive Vera", 0.5); g.check("names keep their capital", "You revive Vera." in out, out)
    out = vera.send("kill brute", 2.5); g.check("someone just revived has a moment to get away", "You are only just up again" in out and "You fall" not in out, out)
    out = vera.send("south", 1); g.check("...and does, without fail", "Quiet Stream" in out, out)
    code = g.finish()

# ---- a builder types like everyone else
with Game(5574) as g:
    g.start(); boss, wim, vera = g.player("boss"), g.player("wim"), g.player("vera"); boss.send("promote wim builder"); wim.send("goto home"); wim.read(0.3)
    out = wim.send("Dig North The Mill Loft") + wim.send("go North") + wim.send("s"); g.check("dig", "make The Mill Loft" in out and "A newly dug room" in out, out)
    out = wim.send("Medit New Miller") + wim.send("Medit Miller Short a Dusty Miller") + wim.send("medit miller Topic Mill|stone = It Grinds.") + wim.send("medit miller Aggressive Off") + wim.send("Addmob Miller")
    g.check("a monster, and by its id", "Made /wizards/wim/mob/miller" in out and "Added" in out and "A Dusty Miller" in wim.send("look"), out)
    out = wim.send("Oedit New Sack Item") + wim.send("oedit Sack Short a Flour Sack") + wim.send("additem sack") + wim.send("medit miller loot sack 50"); g.check("an item, and as loot", "Added" in out and out.count("Done") == 2 and "/wizards/wim/item/sack 50" in wim.send("medit miller"), out)
    out = wim.send("Shedit Open") + wim.send("shedit Add Sack") + wim.send("list"); g.check("a shop", "For sale" in out and "gold: a Flour Sack" in out, out)
    out = wim.send("Redit Dark On") + wim.send("redit Dark Off") + wim.send("Redit Detail Wheel = A Great wheel.") + wim.send("look at the Wheel") + wim.send("Redit Door North Closed"); g.check("the room", "A Great wheel." in out and out.count("Done") == 4, out)
    out = wim.send("Qedit New Flour") + wim.send("qedit Flour Title Bring the Flour") + wim.send("qedit flour Step Talk miller Ask the Miller."); g.check("a quest", "Bring the Flour" in out and "Ask the Miller." in out, out)
    out = wim.send("ask Miller about the Stone"); g.check("someone answers to the word, whatever stands before it", "It Grinds." in out, out)
    out = wim.send("unstock Miller") + wim.send("shedit remove sack") + wim.send("Undig North"); g.check("and away again", "Removed" in out and "is closed" in out, out)
    out = vera.send("eat pie") + vera.send("Drink potion"); g.check("a word that is right, with nothing to do it with", out.count("nothing here to do that with") == 2, out)
    out = vera.send("promote wim"); g.check("a staff word means nothing to a player", "What?" in out, out)
    out = boss.send("Setgold Vera 77") + vera.send("score"); g.check("staff commands", "gold 77" in out, out)
    if g.finish(): code = 1

# ---- numbers that would break the game
with Game(5574) as g:
    g.put("/game/etc/rules.txt", "design_max_level|0\nsell_percent|300\nparty_size|many\nattr_mana_percent|0-50\nattr_hp_percent|0\n"); g.put("/game/etc/game.txt", "hours_per_day|0\nseconds_per_hour|0\n")
    g.put("/game/etc/pools.txt", "-mana\n"); g.put("/game/etc/score.txt", "!replace\n")
    r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True).stdout
    g.check("check_data.py names each of them", all(x in r for x in ("design_max_level: 0 is not", "sell_percent: 300 is not", "party_size: 'many' is not", "attr_hp_percent: comes to 0", "attr_mana_percent: comes to -50", "hours_per_day: 0 is not")), r)
    g.start(); vera = g.player("vera"); out = vera.send("time") + vera.send("score")
    g.check("the game brings them back between their limits", "went wrong" not in out and "Health" in out and not re.search(r"-\d+/|/-\d+|/0\b.*Health", out), out)
    out = vera.send("skills") + vera.send("block") + vera.send("bash"); g.check("without mana, skills are free", "bash (level 1, free)" in out and "Not enough" not in out, out)
    g.check("and nothing else is wrong", all("limits.txt" not in l and ("is used" in l) for l in g.errors().split("\n") if l), g.errors())
    if g.failed: code = 1
    r = subprocess.run([sys.executable, "tools/balance_sim.py"], capture_output=True, text=True, env=dict(__import__("os").environ, MUD_LIB=g.lib)); g.check("the balance tool does without mana too", "guardian" in r.stdout and not r.stderr, r.stderr)
    g.put("/game/etc/skills.txt", "zap|mage|x|3|4|a|\n"); r = subprocess.run([sys.executable, "tools/balance_sim.py"], capture_output=True, text=True, env=dict(__import__("os").environ, MUD_LIB=g.lib))
    g.check("and says what to do about a bad row", "tools/check_data.py says which" in r.stderr and "Traceback" not in r.stderr, r.stderr)
    # words and numbers in one list
    g.put("/wizards/mallory/rooms/lab.c", 'inherit "std/room";\nvoid create() { set_short("Lab"); }\nvoid init() { add_action("a", "pa"); }\n'
          'int a(string x) { mixed l = allocate(2000); for (int i = 0; i < 2000; i++) l[i] = i % 3 ? to_string(random(1000)) : i % 2 ? random(1000) : random(1000) * 1.0; l = sort_array(l, 1); write("sorted " + intp(l[0]) + floatp(l[0]) + stringp(l[1999]) + "\\n"); return 1; }\n')
    boss = g.player("boss"); boss.send("goto /wizards/mallory/rooms/lab"); out = boss.send("pa", 1); g.check("a mixed list can be sorted", re.search("sorted (10|01)1", out), out)
    if g.failed: code = 1

# ---- whole parts taken out
with Game(5574) as g:
    for name in ("directions", "seasons", "weather"): g.put(f"/game/etc/{name}.txt", "!replace\n")
    g.put("/game/etc/rules.txt", "rest_speed|1\n"); g.put("/game/etc/pools.txt", "-health\n")
    r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True); g.check("health cannot be taken out, and no directions is told", r.returncode and "there is no health" in r.stdout and "there are no directions" in r.stdout, r.stdout)
    g.put("/game/etc/pools.txt", ""); g.data_ok(); g.start(); vera = g.player("vera")
    out = vera.send("time"); g.check("the time without seasons or weather", ", ," not in out and ", ." not in out and "It is" in out, out)
    out = vera.send("commands"); g.check("the list of commands without directions", "Getting around" in out and "went wrong" not in out, out)
    out = vera.send("rest"); g.check("rest that makes no difference is not '1 times'", "as fast as ever" in out, out)
    if g.finish(): code = 1

# ---- a game in another language: its small words, its word for all, its words that go with a command
with Game(5574) as g:
    g.put("/game/etc/messages.txt", "word_all|alles\nword_from|uit,van\nword_in|in\nword_to|aan\nword_at|naar\nword_about|over\nword_door|deur\nengine_articles|de,het,een\nengine_what|Wat?\n")
    g.put("/game/etc/commands.txt", "get|pak|self|get|||\nput|stop|self|put|||\ngive|geef|self|give_cmd|||\nlook|kijk|self|look|||\ndeposit|stort|/systems/bank/bank_d|command|wvl|bank|\nauction|veiling|/systems/auction/auction_d|command|ws|auction|settle\n")
    g.put("/game/etc/subcommands.txt", "auction sell|verkoop,aanbieden\n")
    g.data_ok(); g.start(); boss, vera, wim = g.player("boss"), g.player("vera"), g.player("wim")
    def at(who, room): boss.send("goto /area/testworld/room/" + room); boss.send("summon " + who); boss.send("goto /area/wizhall/room/hall")
    boss.send("setgold vera 500"); at("vera", "market_stall"); vera.send("buy dagger"); vera.send("buy leather cap"); at("vera", "village_square"); vera.read(0.3)
    out = vera.send("stop Alles in de chest"); g.check("put all in the chest", out.count("You put") == 2, out)
    out = vera.send("pak de dagger uit het chest") + vera.send("pak alles van chest"); g.check("get from it", out.count("You take") == 2, out)
    at("wim", "village_square"); out = vera.send("geef cap aan Wim"); g.check("give to someone", "You give a leather cap to Wim" in out, out)
    out = vera.send("kijk naar Wim") + vera.send("kijk in de chest"); g.check("look at and in", "don't see" not in out, out)
    at("vera", "market_hall"); out = vera.send("veiling Verkoop dagger 10"); g.check("a word that goes with a command", "Listed a sharp dagger for 10 gold" in out, out)
    at("vera", "bank"); out = vera.send("stort Alles"); g.check("all of it to the bank", "You deposit" in out, out)
    out = vera.send("xyzzy"); g.check("what the game says to nonsense", "Wat?" in out and "What?" not in out, out)
    g.check("no errors", g.errors() == "", g.errors())
    # the same for one player of several languages
    g.process.terminate(); g.process.wait(timeout=20); import os
    for f in ("messages", "commands", "subcommands"): os.remove(g.lib + f"/game/etc/{f}.txt")
    g.put("/lang/nl/messages.txt", "language_name|Nederlands\nword_all|alles\nword_from|uit\nengine_what|Wat?\n"); g.put("/lang/nl/commands.txt", "get|pak\nauction sell|verkoop\nauction|veiling\n")
    g.data_ok(); g.start(); boss, vera = g.player("boss"), g.player("vera"); vera.send("language nl"); out = vera.send("xyzzy"); g.check("in the player's own language", "Wat?" in out, out)
    boss.send("setgold vera 100"); boss.send("goto /area/testworld/room/market_hall"); boss.send("summon vera"); boss.send("giveitem vera /area/testworld/item/torch"); vera.read(0.3); out = vera.send("veiling verkoop torch 5"); g.check("with the player's own words", "torch" in out and "Usage" not in out and "list [word]" not in out, out)
    g.check("no errors in that either", g.errors() == "", g.errors())
    if g.failed: code = 1
sys.exit(code)
