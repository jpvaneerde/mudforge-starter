"""Names that change while players have them: files, classes, races, skills, quests, pets; what is gone without a word; settings of the server; a small, full game."""
import os, re, socket, subprocess, sys, time
from testworld.play import Game, Player
P = "/area/testworld/"

def back(g, name, secs=1.5):
    p = Player.__new__(Player); p.s = socket.create_connection(("127.0.0.1", g.port)); p.s.settimeout(.1); p.read(.5); p.send(name, .4); p.first = p.send("correcthorse", secs); return p
def stop(g, *players):
    for p in players: p.send("quit", .3); p.send("quit", .5)
    g.process.terminate(); g.process.wait(20)
def row(g, file, key): return [l for l in g.read(file).split("\n") if l.startswith(key + "|")][0]
def data(g): r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True); return r.returncode, r.stdout + r.stderr
failed = []
wide = dict(MUD_IP_CONNECTIONS="40", MUD_IP_PER_MINUTE="900")

with Game(5711) as g:
    g.failed = failed
    g.setting("quit_drop", "none", "/etc/rules.txt"); g.setting("skill_ranks", "on")
    g.put(P + "old/cup.c", 'inherit "std/object";\nvoid create() { set_short("a tin cup"); set_ids(({ "cup", "tin cup" })); value = 5; }\n')
    g.put(P + "old/chair.c", 'inherit "std/furniture";\nvoid create() { set_short("a red chair"); set_ids(({ "chair", "red chair" })); set_price_pm(5); }\n')
    g.start(**wide); boss, anna, carl = g.player("boss"), g.player("anna", cls="mage"), g.player("carl")
    def at(room, who="anna"): boss.send(f"goto {P}room/{room}", .2); boss.send("summon " + who, .3)
    for n in ("anna", "carl"): boss.send(f"setgold {n} 9000000", .1); boss.send(f"advance {n} 5", .1)
    for thing in ("item/leather_bag", "item/sharp_dagger", "old/cup", "old/chair", "item/leather_cap"): boss.send(f"giveitem anna {P}{thing}", .1)
    boss.send(f"giveitem carl {P}item/leather_cap", .1)
    anna.send("wield dagger"); anna.send("train might"); at("village_square"); anna.send("accept rats"); at("boutique")
    g.check("a pet", "Tom" in anna.send("pet buy cat Tom")); at("estate_office"); anna.send("house buy"); anna.send("home", 1); got = anna.send("house place chair"); g.check("a chair in the house", "You place it" in got, got)
    at("market_hall"); got = anna.send("auction sell cup 9"); g.check("a cup at the auction", "Listed" in got, got)
    boss.send(f"giveitem anna {P}old/cup", .1); at("inn"); g.check("another in the locker", "lock away" in anna.send("store cup")); boss.send(f"giveitem anna {P}old/cup", .1)
    before = anna.send("i"); g.check("and one in hand", "tin cup" in before and "sharp dagger" in before, before)
    stop(g, anna, carl, boss)

    # everything gets another name
    os.rename(g.lib + P + "old", g.lib + P + "new"); os.rename(g.lib + P + "item/sharp_dagger.c", g.lib + P + "item/keen_dagger.c"); os.remove(g.lib + P + "item/leather_cap.c")
    g.put("/game/etc/classes.txt", "-mage\nconjurer|" + row(g, "/etc/classes.txt", "mage").split("|", 1)[1] + "\n")
    g.put("/game/etc/races.txt", "-human\nfolk|" + row(g, "/etc/races.txt", "human").split("|", 1)[1].replace("Human", "Folk").replace("mage", "conjurer") + "\n")
    g.put("/game/systems/pets/kinds.txt", "-cat\nkitten|pet_washes_a_paw\n")
    quest = [f for f in os.listdir(g.lib + P + "quest") if 'set_id("rats")' in g.read(P + "quest/" + f)][0]; g.put(P + "quest/" + quest, g.read(P + "quest/" + quest).replace('set_id("rats")', 'set_id("vermin")'))
    rows = f"file|{P}old/|{P}new/\nfile|{P}item/sharp_dagger|{P}item/blade\nfile|{P}item/blade|{P}item/keen_dagger\nclass|mage|conjurer\npet|cat|kitten\nquest|rats|vermin\n"
    g.put("/game/etc/renamed.txt", rows + "race|human|folks\nfile|" + P + "x/|" + P + "nowhere\ncolor|a|b\nfile|" + P + "a|" + P + "gone\n")
    code, said = data(g); g.check("the checker reads the rows", code and "race 'folks' is not there" in said and "a folder has a /" in said and "'color' is not one of" in said and f"file '{P}gone' is not there" in said and "conjurer' is not there" not in said and "blade' is not there" not in said, said)
    g.put("/game/etc/renamed.txt", rows); g.start(**wide); boss = back(g, "boss"); anna = back(g, "anna"); got = anna.send("i")
    g.check("things keep their place when a file or a folder has another name", "tin cup" in got and "sharp dagger" in got, got)
    g.check("also in hand", "wield" in got.lower() or "(in hand" in got or got.count("sharp dagger") == before.count("sharp dagger"), got)
    g.check("the class follows", "Mage" in anna.send("score") and "fireball" not in anna.send("class guardian") and "already" in anna.send("class guardian"))
    g.check("the quest too", "Clear rats" in anna.send("quests")); g.check("and the pet", "kitten" in anna.send("pet"), anna.send("pet"))
    at("inn"); g.check("the locker opens", "tin cup" in anna.send("retrieve cup")); anna.send("home", 1); got = anna.send("look"); g.check("the chair stands in the house", "red chair" in got, got)
    at("market_hall"); boss.send("summon carl"); got = boss.send("auction buy 1", .8); got = boss.send("i"); boss.send("setgold boss 5000"); got = boss.send("auction buy 1", .8); g.check("what is at the auction can be bought", "cup" in boss.send("i"), got)
    # gone without a row
    got = anna.first; g.check("who has something that is gone is told", "Not there with you any more: a leather cap" in got, got)
    g.check("and whose people are gone", "Your people are not in the game any more" in got, got)
    got = boss.send("errors", .8); g.check("the staff sees both", f"anna has {P}item/leather_cap" in got and "anna has the race human" in got and "renamed.txt" in got, got)
    g.check("no class is missed", "the class" not in got)
    got = anna.send("race folk"); g.check("they may choose again", "You are now" in got or "Folk" in got and "do not" not in got and "already" not in got, got); got = anna.send("race folk"); g.check("once", "already" in got, got)
    got = boss.send("setrace anna islander"); g.check("the administrator can change a race", "race is now" in got and "Your people are now" in anna.read(.4), got)
    g.check("only to one there is", "There is no race" in boss.send("setrace anna martian")); g.check("nobody else can", "What?" in anna.send("setrace anna folk"))
    stop(g, anna, boss); g.put(P + "item/leather_cap.c", open("testworld/area/testworld/item/leather_cap.c").read()); g.start(**wide); anna = back(g, "anna")
    g.check("put back, it is theirs again", "leather cap" in anna.send("i") and "Not there" not in anna.first)
    stop(g, anna); g.put("/game/etc/renamed.txt", ""); g.start(**wide); g.check("the new names are in the save", "tin cup" in back(g, "anna").send("i"))

# the staff's logs, and the settings of the server
with Game(5712) as g:
    g.failed = failed
    g.start(MUD_CONNECTIONS="lots", MUD_CONECTIONS="500", MUD_SERVICE_HOST="10.0.0.1", MUD_PORT="tcp://10.0.0.1:4443", MUD_PORT_4443_TCP_PORT="4443", **wide)
    out = open(g.tmp + "/out").read()
    g.check("a setting that is no number is told", "MUD_CONNECTIONS: 'lots' is not a whole number; 100 is used" in out, out)
    g.check("a slip in its name too", "MUD_CONECTIONS is not a setting of this server (is it MUD_CONNECTIONS?)" in out, out)
    g.check("not what Kubernetes sets", "SERVICE" not in out and "MUD_PORT" not in out, out)
    boss, anna = g.player("boss"), g.player("anna"); got = boss.send("errors"); g.check("the administrator sees them", "MUD_CONECTIONS is not a setting" in got and "'lots'" in got, got)
    anna.send("report The well is dry"); boss.send("setgold anna 5"); got = boss.send("reports"); line = [l for l in got.split("\n") if "well" in l][-1]
    g.check("a report reads well", re.match(r"\s*\d+ s ago  anna in /area/\S+: The well is dry", line), line)
    got = boss.send("audit"); g.check("so does the log of the staff", re.search(r"\n?\s*\d+ s ago  boss: setgold anna 5", got) and "mod_d" not in got, got)
    s = socket.create_connection(("127.0.0.1", g.port)); s.sendall(b"\xff\xfd\x46"); time.sleep(.5); seen = s.recv(9999); g.check("a listing has no address of Kubernetes for a port", b"tcp://" not in seen and b"CODEBASE" in seen, repr(seen[-300:]))

# a small server that is full
with Game(5713) as g:
    g.failed = failed
    g.start(MUD_CONNECTIONS="4", **wide); anna, carl, dora = g.player("anna"), g.player("carl"), g.player("dora")
    g.check("three of four can play", all("Exits" in p.send("look") for p in (anna, carl, dora)))
    s = Player.__new__(Player); s.s = socket.create_connection(("127.0.0.1", g.port)); s.s.settimeout(.1); got = s.read(1)
    g.check("who comes next hears at once that it is full", "The game is full at the moment" in got and "ame" in got, got)
    got = s.send("gerda", .6); g.check("and is not asked for a password", "full" in got and "password" not in got.lower(), got); got = s.send("newaccount", .6); g.check("nor for an account", "full" in got and "account name" not in got, got)
    got = s.send("boss", .6); g.check("the administrator is", "password" in got.lower(), got)
    carl.send("quit", .4); carl.send("quit", .6); s.s.close(); time.sleep(.3); gerda = g.player("gerda"); g.check("with a place free anyone can", "Exits" in gerda.send("look"))
bad = failed
print("FAILED:" if bad else "ALL PASSED", bad or ""); sys.exit(1 if bad else 0)
