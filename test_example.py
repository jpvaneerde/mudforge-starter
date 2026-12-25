"""docs/world.md: its example is taken out of the page as it stands, put into a game and played to the end; and its tables name every function there is."""
import glob, os, re, subprocess, sys, time
from testworld.play import Game

page = open("docs/world.md", encoding="utf-8").read()
files = re.findall(r"```c\n// lib(/area/mill/\S+)\n(.*?)```", page, re.S)
with Game(5721) as g:
    g.check("the example has its eight files", len(files) == 8, str([f for f, _ in files]))
    for path, text in files: g.put(path, text)
    # the way there
    square = "/area/testworld/room/village_square.c"; g.put(square, g.read(square).replace("add_exit(", 'add_exit("mill", "/area/mill/room/yard");\n    add_exit(', 1))
    g.put("/area/mill/room/yard.c", g.read("/area/mill/room/yard.c").replace("add_exit(", 'add_exit("village", "/area/testworld/room/village_square");\n    add_exit(', 1)); g.data_ok()
    r = subprocess.run([sys.executable, "tools/check_rooms.py", g.lib], capture_output=True, text=True); g.check("check_rooms.py finds nothing", "mill" not in r.stdout + r.stderr, r.stdout + r.stderr)
    g.start(MUD_IP_CONNECTIONS="20"); boss, anna = g.player("boss"), g.player("anna"); boss.send("advance anna 5"); anna.send("mill")
    out = anna.send("look"); g.check("the yard", "Mill Yard" in out and "old miller" in out and "up" in out, out)
    g.check("its details", "Moss" in anna.send("look wheel") and "locked" in anna.send("look stair") and "locked" in anna.send("look door"))
    g.check("the loft is locked", "locked" in anna.send("up") and "work first" in anna.send("ask miller about key"))
    out = anna.send("ask miller about work"); g.check("he has work", "as big as cats" in out and "Drive three moths" in out, out)
    out = anna.send("ask miller about key"); g.check("and a key, once", "Here is the key" in out and "have the key" in anna.send("ask miller about key"), out)
    anna.send("unlock up"); anna.send("open up"); out = anna.send("up"); g.check("up the stair", "Mill Loft" in out and out.count("pale moth") == 3 and "flail" in out, out)
    anna.send("get flail"); out = anna.send("wield flail"); g.check("the flail", "flail" in out and "both hands" not in out, out)
    end = time.time() + 90; seen = ""
    while time.time() < end and "Tell the miller" not in seen: seen += anna.send("kill moth", 1.5)
    g.check("three moths", "Tell the miller" in seen, seen); time.sleep(1); anna.send("down"); anna.send("drop key"); before = anna.send("score")
    out = anna.send("ask miller about mill", 1); g.check("the quest is done", "miller's cap" in out + anna.send("i"), out + before)
    g.check("and he knows it", "You have done all" in anna.send("ask miller about work") or "done" in anna.send("ask miller about work").lower())
    out = anna.send("wear cap"); g.check("the cap fits", "cap" in out and "can't" not in out, out)
    # ways with a name of their own
    g.put("/area/mill/room/cave.c", 'inherit "std/room";\nvoid create() { ::create(); set_short("Cave"); add_exit("back", "/area/mill/room/hall"); add_door("back", "closed", 0); }\n')
    g.put("/area/mill/room/hall.c", 'inherit "std/room";\nvoid create() { set_short("Hall"); add_exit("hole", "/area/mill/room/cave"); add_exit("old mine", "/area/mill/room/cave"); add_exit("map", "/area/mill/room/yard"); add_door("hole", "closed", 0); }\n')
    boss.send("goto /area/mill/room/hall"); boss.send("summon anna"); anna.read(.3)
    g.check("a door in one", "closed" in anna.send("hole") and "Hall" in anna.send("look")); anna.send("open hole"); out = anna.send("hole")
    g.check("a way called 'hole'", "Cave" in out, out); out = anna.send("back"); g.check("its door is open on both sides", "Hall" in out, out)
    g.check("go does it too", "Cave" in anna.send("go hole") and "Hall" in anna.send("go back")); g.check("two words", "Cave" in anna.send("old mine")); anna.send("back")
    g.check("a command keeps its name", "Mill Yard" not in anna.send("map")); out = anna.send("go map"); g.check("and go finds the way", "Mill Yard" in out, out)
    g.check("a slip is understood", "village" in anna.send("vilage"))
    said = g.errors(); g.check("without an error", "mill" not in said, said)

    # every function that a file can use is in the tables
    missing = []
    for path in [f"lib/std/{f}.c" for f in "object room shop monster foe weapon armour container food potion torch key furniture ally wayfarer overland".split()] + ["lib/systems/quests/quest.c"]:
        for name in re.findall(r"(?m)^(?:varargs )?void ((?:set|add)_\w+|setup|arm|dress|train|load_talk)\(", open(path).read()):
            if f"`{name}" not in page: missing.append(f"{path}: {name}")
    g.check("the page names every function", not missing, str(missing))
    failed = g.failed
print("FAILED:" if failed else "ALL PASSED", failed or ""); sys.exit(1 if failed else 0)
