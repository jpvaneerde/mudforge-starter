"""What a game may change or add without touching the starter's files."""
import os, sys
from testworld.play import Game

with Game(5561) as g:
    # ---- the game's own changes to one of the starter's systems, in that system's own folder
    g.put("/game/systems/bank/commands.txt", "deposit|stash|/systems/bank/bank_d|command|wva|bank|\n")
    g.put("/game/systems/bank/messages.txt", "bank_deposit_how_much_deposit_gold|How much goes in the vault?\n")
    g.setting("place_bank", "under the old oak")
    # ---- ranks, professions and the numbers of a system
    g.put("/game/systems/factions/ranks.txt", "Beloved|1500|50|yes\n-faction_revered\n")
    g.put("/game/systems/crafting/professions.txt", "herbalism|Herbalism|1,2|1=100|gather:herb\n")
    g.put("/game/systems/crafting/recipes.txt", "herb crown|2|herb=1|0|alchemy|/area/testworld/item/bread|herbalism\n")
    g.put("/game/etc/rules.txt", "auction_listings|9\nweapon_wear_one_in|0\nparty_size|2\n")
    g.data_ok()
    g.start()
    boss = g.player("boss")
    boss.send("goto /area/testworld/room/village_square")
    g.check("a starter system's command can be renamed in the game's layer", "What?" in boss.send("deposit 1"))
    out = boss.send("stash 1")
    g.check("texts say where this game has put its bank", "The bank is under the old oak." in out, out)
    out = boss.send("help bank")
    g.check("the help says it too", "under the old oak" in out, out)
    out = boss.send("goto /area/testworld/room/bank") + boss.send("stash")
    g.check("and its messages are the game's", "vault" in out, out)
    out = boss.send("professions")
    g.check("a game has professions of its own", "Herbalism level 1" in out and "athering level 1" in out, out)
    out = boss.send("goto /area/testworld/room/inn") + boss.send("craft herb crown")
    g.check("which its recipes can ask for", "needs Herbalism level 2" in out, out)
    out = boss.send("help auctions")
    g.check("help pages show the numbers of rules.txt", "9 listings at a time" in out, out)
    out = boss.send("reputation")
    g.check("standing has the ranks of ranks.txt", "Neutral" in out and "100%" in out, out)
    code = g.finish()

# ---- a game with words, kinds and a plugin of its own, and parts of the core switched off
with Game(5561) as g:
    g.put("/game/etc/item_kinds.txt", "charm|std/charm|a lucky thing\n")
    g.put("/game/etc/item_fields.txt", "charm|luck|number|3|1|9|set_luck({luck}, {motto});\ncharm|motto|text||||\n")
    g.put("/game/std/charm.c", '''inherit "std/object";
nosave int luck; nosave string motto;
void set_luck(int n, string s) { luck = n; motto = s; }
string long() { return "Luck " + luck + ": " + motto + "\\n"; }
''')
    g.put("/game/etc/effects.txt", "briar|thorns 100; hum loud|thorns all over\n")
    g.put("/game/etc/skills.txt", "bramble|guardian|1|0|1|thorns for everyone\n")
    g.put("/game/etc/skill_effects.txt", "bramble|neighbour|give briar 60 1; msgself Brambles.; telloth Brambles grow on you.|\n")
    g.put("/game/systems/echo/skill_words.txt", "target|neighbour|/systems/echo/echo_d|neighbour|you and the first other player here\n")
    g.put("/game/systems/echo/effect_words.txt", "hum|start|/systems/echo/echo_d|hum|hum WORD\n")
    g.put("/game/systems/echo/echo_d.c", '''mixed neighbour(object user, string arg, string skill) {
    object *found = filter(all_inventory(environment(user)) - ({ user }), (: $1->is_player() :));
    return sizeof(found) ? ({ user, found[0] }) : ({ "echo_alone" });
}
void hum(object bearer, int strength, object source, string rest) { tell_object(bearer, "It hums, " + rest + ".\\n"); }
string may_party(object who, string leader) { return "Not with them."; }
void on_quit(object who) { }
''')
    g.put("/game/systems/echo/messages.txt", "echo_alone|There is nobody beside you.\n")
    g.put("/game/systems/echo/system.txt", "about|words that come back\nversion|3\nneeds|pets\nstarter|2\n")
    g.put("/game/systems/pets/kinds.txt", "newt|blinks,pet_looks_around|2\n-owl\n")
    for name in ("channels", "lockers", "shops"):
        g.setting("feature_" + name, "off")
    g.data_ok()
    g.start()
    boss = g.player("boss")
    g.check("parts of the core can be switched off", all("What?" in boss.send(x) for x in ("newbie hi", "locker", "list")))
    out = boss.send("help")
    g.check("and their help pages go", "lockers" not in out and "parties" in out, out)
    out = boss.send("systems")
    g.check("staff see what the game is made of", "echo           3      on" in out and "words that come back" in out, out)
    boss.send("oedit new acorn charm"); boss.send("oedit acorn motto keep smiling"); boss.send("oedit acorn luck 7")
    g.check("a game's own kind of thing has its limits", "out of range" in boss.send("oedit acorn luck 10"))
    out = boss.send("clone /area/built/item/acorn") + boss.send("look acorn")
    g.check("and can be made with oedit", "Luck 7: keep smiling" in out, out)
    out = boss.send("oedit")
    g.check("which lists it", "charm: luck, motto" in out, out)
    boss.send("goto /area/testworld/room/boutique")
    out = boss.send("pet")
    g.check("the pets on sale are the game's", "newt" in out and "owl" not in out, out)
    boss.send("setgold boss 900000"); out = boss.send("pet buy newt Wiggle")
    g.check("a pet of its own", "Wiggle the newt" in out, out)
    out = boss.send("bramble")
    g.check("a plugin's word can say why a skill has no target", "nobody beside you" in out, out)
    mara = g.player("mara")
    mara.send("quit"); mara = g.player("mara")
    boss.send("goto /area/testworld/room/village_square"); boss.read(3); mara.read(0.2)
    out, theirs = boss.send("bramble"), mara.read(0.5)
    g.check("or find several", "Brambles." in out and "Brambles grow on you" in theirs, out + theirs)
    g.check("a plugin's word for effects is heard when one begins", "It hums, loud." in out and "It hums, loud." in theirs, out + theirs)
    boss.send("invite mara"); out = mara.send("join boss")
    g.check("a plugin may refuse a party", "Not with them." in out, out)
    boss.send("pvp on"); mara.send("pvp on"); mara.send("kill boss"); out = mara.read(4)
    g.check("thorns hurt whoever strikes", "thorns" in out, out)
    code = g.finish() or code

# ---- a plugin that needs what the game has not stays off, and says so
with Game(5561) as g:
    g.put("/game/systems/tolls/system.txt", "about|a toll at the bridge\nversion|1\nneeds|bank,ferries\n")
    g.put("/game/systems/tolls/commands.txt", "toll||/systems/tolls/toll_d|command|w|tolls|\n")
    g.put("/game/systems/tolls/toll_d.c", 'string command(object who) { return "Pay up.\\n"; }\nstring score_lines(object who) { return "Tolls paid.\\n"; }\n')
    g.put("/game/systems/news/system.txt", "about|written for a later starter\nstarter|99\n")
    r = __import__("subprocess").run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True)
    g.put("/systems/letters/system.txt", "about|Letters.\nstarter|soon\n"); r2 = __import__("subprocess").run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True)
    g.check("and what is not a number", "starter: 'soon' is not a number" in r2.stdout and "Traceback" not in r2.stderr, r2.stdout + r2.stderr)
    import shutil; shutil.rmtree(g.lib + "/systems/letters")
    # the balance tool plays with the classes, races and skills this game has
    g.put("/game/etc/classes.txt", "-bard\ntinker|Tinker|60|12|30|4|100|might=1||||makes things\n"); g.put("/game/etc/races.txt", "gnome|Gnome|-5|5||tinker,mage|intellect=2|||small\n")
    g.put("/game/etc/skills.txt", "whack|tinker|1|3|4|a blow with a wrench|\n"); g.put("/game/etc/skill_effects.txt", "whack|foe|hit 4 3 3; juggle 3\n"); g.put("/game/etc/rules.txt", "max_level|10\n")
    r3 = __import__("subprocess").run([sys.executable, "tools/balance_sim.py", "gnome"], capture_output=True, text=True, env=dict(os.environ, MUD_LIB=g.lib))
    g.check("balance_sim.py plays this game's own classes, races and skills", "\ntinker " in r3.stdout and "\nbard" not in r3.stdout and "L10 " in r3.stdout and "L25" not in r3.stdout
            and "not for a gnome" in r3.stdout and "the step 'juggle'" in r3.stdout and not r3.stderr, r3.stdout + r3.stderr)
    for f in ("classes", "races", "skills", "skill_effects", "rules"): os.remove(g.lib + "/game/etc/" + f + ".txt")
    g.check("check_data.py says what is missing", "needs 'ferries'" in r.stdout and "needs starter 99" in r.stdout and "'bank'" not in r.stdout, r.stdout)
    g.start()
    boss = g.player("boss")
    g.check("the command of a plugin that lacks something is not there", "What?" in boss.send("toll"))
    g.check("nor does it take part", "Tolls paid" not in boss.send("score"))
    out = boss.send("systems")
    g.check("the staff can see why", "off, needs ferries" in out and "off, needs starter 99" in out, out)
    g.check("and so does the log", "system tolls stays off: it needs ferries" in g.errors())
    if g.failed: code = 1

# ---- a game with ways and words of its own can be built in, and its map speaks them
with Game(5561) as g:
    g.put("/game/etc/directions.txt", "!replace\nfore|aft|f|0|-1\naft|fore|a|0|1\nstarboard|port|s|1|0\nport|starboard|p|-1|0\nhatch|ladder|||\nladder|hatch|||\n")
    g.put("/game/etc/weather.txt", "!replace\nclear|3||||0|time_the_clouds_part|\n")     # fog would hide the road
    g.put("/game/etc/messages.txt", "room_exits|%1Ways out: %2\ndirection_between|%1-%2\n")
    g.put("/game/etc/game.txt", "built_dir|/area/yard\n")
    g.put("/game/etc/rules.txt", "build_mob_loot|1\n")
    g.data_ok()
    g.start()
    boss = g.player("boss")
    boss.send("goto /area/testworld/room/village_square")
    out = boss.send("dig sideways Lab")
    g.check("dig names the game's own ways", "fore, aft, starboard, port, hatch, ladder" in out, out)
    out = boss.send("dig aft The Lab") + boss.send("aft") + boss.send("look")
    g.check("and digs them, with a way back", "You dig aft" in out and "The Lab" in out and "Ways out: fore" in out, out)
    import os
    g.check("rooms go where built_dir says", os.path.exists(g.lib + "/area/yard/room/the_lab.c"))
    out = boss.send("dig hatch Hold") + boss.send("map")
    g.check("a way that is not on the flat stands beside the map", "Also: hatch" in out and "[@]" in out, out)
    out = "".join(boss.send(f"goto /world/{x}_11") for x in range(9, 12))
    g.check("a road is still mentioned when 'Exits' is reworded", "Ways out:" in out and "road" in out.lower() and ("runs on to" in out or "leads off" in out), out)
    out = boss.send("goto /world/12_10") + boss.send("where northwatch")
    g.check("the compass speaks the game's words", "fore-starboard" in out or "to the starboard" in out or "to the fore" in out, out)
    g.check("nothing says north", "north" not in out.lower().replace("northwatch", ""), out)
    boss.send("medit new imp"); boss.send("medit imp loot /area/testworld/item/bread 50")
    out = boss.send("medit imp loot /area/testworld/item/torch 50")
    g.check("the builders' limits are the game's", "At most 1 kinds" in out, out)
    if g.finish(): code = 1

# ---- a game without a map or attributes, with a hundred levels, and with plugins that do not work
import shutil, subprocess
with Game(5561) as g:
    shutil.rmtree(g.lib + "/map")
    g.setting("feature_map", "off")
    g.put("/game/etc/body.txt", "".join(f"-attribute|{a}\n" for a in ("might", "agility", "vigor", "intellect", "spirit")))
    g.put("/game/etc/rules.txt", "max_level|100\n")
    g.data_ok()
    g.put("/game/systems/one/commands.txt", "greet||/systems/one/one_d|command|w|one|\nlook||/systems/one/one_d|command|w|one|\n")
    g.put("/game/systems/one/one_d.c", 'string command(object w) { return "one\\n"; }')
    g.put("/game/systems/two/commands.txt", "greet||/systems/two/two_d|command|w|two|\n")
    g.put("/game/systems/two/two_d.c", "void create( {\n")
    r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True)
    g.check("check_data.py names a command of two plugins, and one the core has", "'greet' is in /systems/one/commands.txt too" in r.stdout and "'look' is in /etc/commands.txt too" in r.stdout, r.stdout)
    g.start()
    boss = g.player("boss")
    boss.send("goto /area/testworld/room/village_square")
    out = boss.send("map")
    g.check("a game can do without the overland map", "[@]" in out, out)
    g.check("and its caravans stay off by themselves", "off, needs map" in boss.send("systems"))
    out = boss.send("help classes", 1.5)
    g.check("a hundred levels are no trouble for the help", "fireball" in out and "went wrong" not in out and "Error" not in out, out)
    out = boss.send("score")
    g.check("nor is a game without attributes", "Health" in out, out)
    out = boss.send("systems")
    g.check("a plugin that does not load is not called on", "broken, see boot.log" in out, out)
    log = g.errors()
    g.check("the log says why, and which commands clash", "two_d" in log and "command greet is in" in log and "command look is in" in log, log)
    if g.failed: code = 1

# ---- names and texts in any language, and a wizard's own files
with Game(5561) as g:
    g.put("/wizards/wanda/plan.c", "secret plan\n")
    g.put("/wizards/wanda/public/tips.c", "open to all\n")
    g.put("/wizards/mallory/rooms/lab.c", 'inherit "std/room";\nvoid create() { set_short("Lab"); }\nvoid init() { add_action("peek", "peek"); }\n'
          'int peek(string a) { write("P " + catch(read_file("/wizards/wanda/plan.c")) + "\\nT " + read_file("/wizards/wanda/public/tips.c") + "O " + sizeof(get_dir("/wizards/mallory")) + "\\n"); return 1; }\n')
    g.start()
    boss, mallory = g.player("boss"), g.player("mallory")
    boss.send("goto /area/testworld/room/village_square")
    out = boss.send("dig hidden Café Zoë") + boss.send("dig ship Café Zoë") + boss.send("ship") + boss.send("look")
    g.check("rooms take names with accents", "Café Zoë" in out, out)
    import os
    g.check("in a file with a plain name", os.path.exists(g.lib + "/area/built/room/cafe_zoe.c"))
    boss.send("oedit new cup item"); boss.send("oedit cup short a café crème"); boss.send('oedit cup long "Göteborg" \\ 東京.')
    boss.send("medit new nils"); boss.send("medit nils long Han är från Malmö.")
    boss.send("redit detail skylt = Välkommen!"); boss.send("addmob /area/built/mob/nils"); boss.send("additem /area/built/item/cup"); boss.read(1)
    out = boss.send("look") + boss.send("look nils") + boss.send("look skylt") + boss.send("look cup")
    g.check("and so do things, monsters and details", all(x in out for x in ("A café crème", "Han är från Malmö.", "Välkommen!", "'Göteborg'", "東京")) and "\\" not in out, out)
    boss.send("promote mallory"); mallory.send("goto /wizards/mallory/rooms/lab"); out = mallory.send("peek")
    g.check("a wizard's files are closed to other wizards' code, but for the public folder", "P *permission denied" in out and "open to all" in out and "O 0" not in out, out)
    out = boss.send("cat a b") + boss.send("mkdir x y")
    g.check("a path with a space is just refused", out.count("A path has letters") == 2, out)
    code = (1 if g.failed else 0) or code
    print(g.errors()[-500:])

# ---- a world in folders of its own
with Game(5561) as g:
    g.put("/game/etc/game.txt", "content_dirs|/area,/realms\nbuilt_dir|/realms/built\n")
    g.put("/game/etc/item_kinds.txt", "sign|std/object|a board with two sides\n")
    g.put("/game/etc/item_fields.txt", "sign|front|text||||set_long({front} + {back});\nsign|back|text||||\n")
    g.put("/realms/north/item/cup.c", 'inherit "std/object";\nvoid create() { set_short("a tin cup"); set_ids(({ "cup" })); }\n')
    g.put("/realms/north/room/hall.c", 'inherit "std/room";\nvoid create() { set_short("North Hall"); set_long("A hall."); add_spawn("/realms/north/mob/guide", 1); }\n')
    g.put("/realms/north/quest/errand.c", 'inherit "systems/quests/quest";\nvoid create() { set_id("errand"); set_title("An errand"); set_intro("Would you?"); add_step(([ "text": "Go north.", "type": "visit", "target": "/realms/north/room/hall" ])); }\n')
    g.put("/realms/north/mob/guide.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a guide", "guide", 1); set_quest("errand"); }\n')
    g.data_ok()
    g.start()
    boss = g.player("boss")
    out = boss.send("giveitem boss /realms/north/item/cup") + boss.send("i")
    g.check("things may be kept in a folder of the game's own", "a tin cup" in out, out)
    out = boss.send("goto /realms/north/room/hall") + boss.send("medit new imp") + boss.send("medit imp loot /realms/north/item/cup 50") + boss.send("medit imp")
    g.check("monsters are built there and carry what is there", "/realms/built/mob/imp" in out and "isn't" not in out and "/realms/north/item/cup" in out, out)
    out = boss.send("addmob /realms/built/mob/imp"); g.check("and can be put in a room", "Added" in out, out)
    boss.send("qedit new trip"); out = boss.send("qedit trip step visit /realms/north/room/hall Go and see."); g.check("a quest can lead there", "Go and see" in out + boss.send("qedit trip"), out)
    boss.send("oedit new board sign"); boss.send("oedit board front hello{back}"); out = boss.send("oedit board back ); shout_all('x'); (")
    made = g.read("/realms/built/item/board.c")
    g.check("what is typed in the item editor stays text", "does not load" not in out and '"hello{back}" + "); shout_all(' in made, out + made)
    out = boss.send("ask guide about work") + boss.send("quests")
    g.check("and its quests load", "Go north." in out, out)
    if g.failed: code = 1

# ---- nothing is lost at a restart, and no line ends the visit
import os, re, signal, time
from websockets.sync.client import connect
with Game(5561) as g:
    g.put("/wizards/mallory/rooms/lab.c", 'inherit "std/room";\nvoid create() { set_short("Lab"); }\n')
    g.start(MUD_WEB_BIND="127.0.0.1:5562")
    boss, vera, cid = g.player("boss"), g.player("vera"), g.player("cid")
    for room in ("bank", "smithy", "market_hall"):
        boss.send("goto /area/testworld/room/" + room); boss.send("summon vera"); boss.send("summon cid")
    found = lambda text: re.search(r"rooms found (\d+)", text)[1]
    before = found(vera.send("achievements"))
    boss.send("goto /wizards/mallory/rooms/lab"); boss.send("summon vera")
    g.check("a wizard's room is not one more found", found(vera.send("achievements")) == before)
    boss.send("goto /area/testworld/room/bank"); boss.send("summon vera"); boss.send("summon cid")
    out = vera.send("say " + "å" * 1500, 1)
    g.check("a line that is too long is cut, and the player hears of it", "only the first 1000 letters" in out and "å" * 990 in out and "Gold" in vera.send("i"), out[:200])
    ws = connect("ws://127.0.0.1:5562/play/ws"); time.sleep(0.5); ws.send("x" * 1500); got, end = b"", time.time() + 1
    while time.time() < end:
        try: got += ws.recv(timeout=0.1)
        except TimeoutError: pass
    ws.close(); g.check("in the browser too", b"only the first 1000 letters" in got, str(got[-300:]))
    cid.read(0.3); vera.send("say \u202eevil\u200b."); out = cid.read(0.5)
    g.check("letters that turn a text about are left out", "says: evil." in out, repr(out))
    vera.send("trade cid"); cid.send("trade vera"); cid.send("trade accept"); cid.send("quit", 1); out = vera.send("trade accept")
    g.check("a trade ends when the other one leaves", "Cid calls the trade off" in out and "went wrong" not in out, out)
    os.kill(g.process.pid, signal.SIGTERM); g.process.wait(timeout=20); g.start(MUD_WEB_BIND="127.0.0.1:5562")
    g.check("achievements are kept at a restart", found(g.player("vera").send("achievements")) == before)
    g.check("no errors in all this", g.errors() == "", g.errors())
    if g.failed: code = 1

# ---- more characters than one list of a wizard's may hold
import json, sqlite3
with Game(5561) as g:
    for i in range(1500): g.put(f"/area/crowded/quest/a{i}.txt", "x")
    g.put("/area/crowded/quest/last.c", 'inherit "systems/quests/quest";\nvoid create() { set_id("last"); set_title("The last one"); set_intro("At the very end."); add_step(([ "text": "Go.", "type": "visit", "target": "/area/testworld/room/bank" ])); }\n')
    g.put("/area/crowded/room/hut.c", 'inherit "std/room";\nvoid create() { set_short("Hut"); set_long("A hut."); add_spawn("/area/crowded/mob/clerk", 1); }\n')
    g.put("/area/crowded/mob/clerk.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a clerk", "clerk", 1); set_quest("last"); }\n')
    g.start()
    vera = g.player("vera"); boss = g.player("boss"); boss.send("goto /area/crowded/room/hut"); out = boss.send("ask clerk about work")
    g.check("a folder of any length is read to its end", "At the very end" in out, out)
    boss.send("setgold vera 700"); boss.send("saveall"); boss.send("shutdown now"); g.process.wait(timeout=20)
    db = sqlite3.connect(g.lib + "/data/db/store.sqlite")
    for store, value in db.execute("select store, value from records where key = '\"vera\"' and store like 'root/achievements.%'").fetchall():
        kept = json.loads(value)
        if store.endswith("board"): kept["map"] = [x for x in kept["map"] if x[0] not in ("score", "kills", "level")]     # as an older version kept it
        db.executemany("insert or replace into records values (?, ?, ?, 1)", [(store, json.dumps("p%05d" % i), json.dumps({"map": kept["map"] + [["level", i % 20]]} if store.endswith("board") else kept)) for i in range(12000)])
    db.commit(); db.close()
    open(g.lib + "/data/players/bigone.o", "w").write(json.dumps({"name": "bigone", "xp": 1, "carried": ["y" * 70000]}))
    g.start(); boss = g.player("boss"); zoe = g.player("zoe")
    boss.send("goto /area/testworld/room/bank"); boss.send("summon zoe")
    out = zoe.send("achievements"); g.check("a newcomer's deeds count, however many came before", "rooms found 0" not in out and "rooms found" in out, out)
    out = zoe.send("top", 1); g.check("the rankings hold everyone, also from an older save", out.count("level 19") == 10, out)
    out = boss.send("economy", 1.5); g.check("so does the economy", "1200" in out and "8400" in out, out)
    out = boss.send("finger bigone") + boss.send("ban bigone 1 loud"); g.check("someone with a very large save can be looked up and banned", "Error" not in out and "went wrong" not in out and "banned" in out, out)
    g.check("nothing went wrong", g.errors() == "", g.errors())
    if g.failed: code = 1
sys.exit(code)
