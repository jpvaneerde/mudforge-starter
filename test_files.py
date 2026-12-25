"""Files as the editors of Windows save them, the tools as they run there, and ways out of a room with a name of their own."""
import os, re, shutil, subprocess, sys, tempfile, time
from testworld.play import Game
P = "/area/testworld/"
failed = []

for port, kind, plain in ((5731, "utf-8-sig", True), (5732, "cp1252", False), (5733, "utf-16", False)):
    with Game(port) as g:
        g.failed = failed
        def raw(path, text): g.put(path, ""); open(g.lib + path, "wb").write(text.replace("\n", "\r\n").encode(kind))
        raw("/game/etc/game.txt", "name|Ålesund\ntutorial_room|\n"); raw("/game/etc/messages.txt", "player_goodbye|Hej då.\n"); raw("/game/etc/rules.txt", "# så här\nkill_xp_most|9\nstaff_places|7\n")
        raw(P + "room/cafe.c", 'inherit "std/room";\nvoid create() { set_short("Café"); set_long("Ett kafé."); add_exit("out", "%sroom/village_square"); }\n' % P)
        r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, encoding="utf-8"); said = r.stdout + r.stderr
        if plain: g.check("a mark in front of a file does no harm", r.returncode == 0, said)
        else: g.check(f"the checker names the {kind} files", r.returncode == 1 and said.count("is not saved as UTF-8") == 4 and "/game/etc/game.txt: is not" in said and "room/cafe.c: is not" in said and "Traceback" not in said, said)
        g.start(MUD_IP_CONNECTIONS="20"); boss = g.player("boss"); got = boss.send(f"goto {P}room/cafe")
        g.check(f"a room in {kind}", "Café" in got and "Ett kafé." in got, got)
        got = boss.send("errors"); g.check("the staff hears of it" if not plain else "nothing to tell", ("rules.txt: is not saved as UTF-8" in got and "cafe.c: is not saved" in got) != plain, got)
        g.check("the first line counts", "Ålesund" in subprocess.run([sys.executable, "-c", f"import socket,time; s=socket.create_connection(('127.0.0.1',{port})); time.sleep(.5); print(s.recv(999).decode('utf-8','replace'))"], capture_output=True, encoding="utf-8", env=dict(os.environ, PYTHONIOENCODING="utf-8")).stdout)
        got = boss.send("quit"); g.check("the words of the game", "Hej då." in got, got)

# what is wrong in the data files is among the errors
with Game(5734) as g:
    g.failed = failed; g.put("/game/etc/rules.txt", "quit_drop|sideways\n"); g.put("/game/etc/skills.txt", "broken|x\n"); g.start(); boss = g.player("boss"); got = boss.send("errors")
    g.check("mistakes in the data files are among the errors", "quit_drop: 'sideways' is not one of" in got and "/game/etc/skills.txt:1" in got, got)

# the tools as they run on Windows, where a file is not UTF-8 unless one says so
tmp = tempfile.mkdtemp(); shim = tmp + "/win.py"
open(shim, "w").write('''import builtins, os, runpy, sys
real = builtins.open
def windows(file, mode="r", buffering=-1, encoding=None, errors=None, newline=None, *rest, **more):
    if "b" not in mode:
        encoding = encoding or "cp1252"
        if "w" in mode and newline is None: newline = "\\r\\n"
    return real(file, mode, buffering, encoding, errors, newline, *rest, **more)
builtins.open = windows
sys.argv = sys.argv[1:]; sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0])))
runpy.run_path(sys.argv[0], run_name="__main__")
''')
def tool(*words): r = subprocess.run([sys.executable, shim, *words], capture_output=True, encoding="utf-8", errors="replace"); return r.returncode, r.stdout + r.stderr
check = lambda what, ok, saw="": (print(("ok - " if ok else "FAIL - ") + what), ok or (failed.append(what), print("   saw:", repr(saw[-600:]))))
code, said = tool("tools/new_game.py", tmp + "/game", "--name", "Älvornas Värld"); check("a game with a name of its own", code == 0 and "Traceback" not in said, said)
mine = open(tmp + "/game/lib/game/etc/game.txt", "rb").read(); check("its settings are UTF-8", "name|Älvornas Värld\n".encode() in mine and b"\r" not in mine, repr(mine[-300:]))
for name, words in (("check_data.py", ()), ("translate.py", ("sv", "--name", "Svenska (å)")), ("make_mudlet_package.py", ()), ("balance_sim.py", ("--help",))):
    code, said = tool(tmp + "/game/tools/" + name, *words); check(name + " runs", "Traceback" not in said and (code == 0 or name == "balance_sim.py"), said)
for words in (("init", "-q"), ("add", "-A"), ("-c", "user.name=x", "-c", "user.email=x@x", "commit", "-qm", "a")): subprocess.run(["git", *words], cwd=tmp + "/game", capture_output=True)
code, said = tool("tools/update_game.py", tmp + "/game"); check("and can be updated", code == 0 and "Traceback" not in said, said); shutil.rmtree(tmp, ignore_errors=True)

# ways with a name of their own
with Game(5735) as g:
    g.failed = failed; square = P + "room/village_square.c"
    g.put(square, g.read(square).replace("add_exit(", 'add_exit("Big Hole", "%sroom/hole");\n    add_door("Big Hole", "closed", 0);\n    add_exit(' % P, 1))
    g.put(P + "room/hole.c", 'inherit "std/room";\nvoid create() { set_short("Hole"); add_exit("up", "%sroom/village_square"); add_door("up", "closed", 0); }\n' % P)
    g.start(MUD_IP_CONNECTIONS="20", MUD_IP_PER_MINUTE="200"); boss, anna, carl = g.player("boss"), g.player("anna"), g.player("carl"); anna.read(.3)
    got = anna.send("big hole"); g.check("its door, in words that fit", "The door (Big Hole) is closed" in got, got)
    carl.read(.3); got = anna.send("open big hole"); heard = carl.read(.3); g.check("opened", "You open the door (Big Hole)" in got and "Anna opens the door (Big Hole)" in heard, got + heard)
    got = anna.send("BIG HOLE"); heard = carl.read(.3); g.check("capitals do not matter", "Hole\r" in got and "Anna leaves (Big Hole)" in heard, got + heard)
    got = anna.send("close up"); g.check("up and down too", "You close the door (up)" in got, got); anna.send("open up"); anna.send("up"); g.check("go does the same", "Hole\r" in anna.send("go big hole")); anna.send("up")
    anna.send("invite carl"); carl.send("join anna"); carl.send("follow anna"); anna.send("big hole", 1); got = carl.read(.5); g.check("followers", "You follow Anna (Big Hole)" in got, got); anna.send("up", 1); carl.read(.3)
    got = anna.send("map"); g.check("the map names it", re.search(r"Also: .*Big Hole", got), got)
    boss.send(f"goto {P}room/village_square"); got = boss.send("dig old mine / daylight = Deep Shaft"); g.check("dug", "You dig a way (old mine) and make Deep Shaft. The way back is: daylight" in got, got)
    g.check("there and back", "Deep Shaft" in boss.send("old mine") and "Village Square" in boss.send("daylight"))
    got = boss.send("redit door old mine locked rusty key"); g.check("with a door", "locked" in boss.send("update " + P + "room/village_square") + boss.send("look"), got); boss.send("redit door old mine remove")
    got = boss.send("dig map / out = Side Door"); g.check("one that is a command as well", "is a command as well" in got and "Side Door" in boss.send("go map"), got); boss.send("out")
    got = boss.send("dig nroth Hall"); g.check("a slip digs nothing", "Dig which way" in got and "old mine / daylight" in got, got); g.check("nor does a number", "letters only" in boss.send("dig a1 / b2 = Hall"))
    got = boss.send("undig old mine"); g.check("and closed again", "old mine" not in boss.send("look"), got); g.check("a direction as before", "You dig ashore" in boss.send("dig ashore Hall") + boss.send("dig dock Hall"))
    said = g.errors(); g.check("without an error", said == "", said)
print("FAILED:" if failed else "ALL PASSED", failed or ""); sys.exit(1 if failed else 0)
