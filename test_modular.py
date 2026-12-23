"""What a game may change or add without touching the starter's files."""
import sys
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
sys.exit(code)
