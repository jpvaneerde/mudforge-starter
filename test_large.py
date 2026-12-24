"""A large overland map, and a wizard's code that wants to fill the game: with places, with complaints, by setting services up again."""
import collections, re, subprocess, sys, time
from testworld.play import Game

def grow(g, wide, high):
    for f, fill in (("terrain", None), ("zonemap", None)):
        rows = [l for l in g.read(f"/map/{f}.txt").split("\n") if l]
        fill = rows[-1][-1] if f == "zonemap" else collections.Counter("".join(rows)).most_common(1)[0][0]
        g.put(f"/map/{f}.txt", "\n".join([l + fill * (wide - len(l)) for l in rows] + [fill * wide] * (high - len(rows))) + "\n")

with Game(5576) as g:
    grow(g, 900, 800)       # 720 thousand squares: far more than one string may hold
    g.data_ok(); g.start(); vera, boss = g.player("vera"), g.player("boss")
    t = time.time(); out = vera.send("out", 1); g.check("a map of 900 by 800 squares", "Demo Village" in out and "went wrong" not in out, out)
    out = vera.send("map", 1); g.check("is drawn", "went wrong" not in out and len(out) > 100, out)
    boss.send("goto /world/850_750"); out = boss.send("look"); g.check("to its far corner", "Exits:" in out and "went wrong" not in out, out)
    out = boss.send("west", 4); g.check("...and walked", "Exits:" in out, out)
    code = g.finish()

with Game(5576) as g:
    grow(g, 240, 240); lab = "/wizards/mallory/rooms/lab"
    g.put(lab + ".c", 'inherit "std/room";\nint c, how;\nvoid create() { set_short("Lab"); }\nvoid init() { add_action("a", "pa"); }\n'
          'void go() { call_out("go", 0); for (int i = 0; i < 40; i++) { c++; if (how == 1) catch(load_object("/world/" + c % 240 + "_" + c / 240));\n'
          '    else catch("/daemon/data_d"->within("/etc/rules.txt", "max_level", "x" + c + repeat_string("z", 60000))); } }\n'
          'int a(string x) { if (x == "setup") { foreach (string d in ({ "/daemon/help_d", "/daemon/pool_d", "/daemon/money_d", "/daemon/message_d", "/obj/rules" })) write(catch(load_object(d)->create()) ? "refused\\n" : "DONE\\n"); return 1; }\n'
          '    how = to_int(x); c = 0; if (find_call_out("go") < 0) call_out("go", 0); return 1; }\n')
    g.start(MUD_WIZARD_SHARE="60"); boss, mallory, vera = g.player("boss"), g.player("mallory"), g.player("vera"); boss.send("promote mallory"); mallory.send("goto " + lab)
    before = vera.send("score"); out = mallory.send("pa setup"); g.check("a wizard cannot set the game's services up again", out.count("refused") == 5 and "DONE" not in out and vera.send("score") == before, out)
    mallory.send("pa 2"); time.sleep(8); out = boss.send("memory"); used = float(re.search(r"Memory: ([\d.]+)", out)[1]); g.check("nor fill the memory with complaints", used < 60, out)
    mallory.send("pa 1"); time.sleep(10); out = boss.send("memory"); n = int(re.search(r"Objects: (\d+)", out)[1]); g.check("nor the game with places (each may bring a creature or two)", 1500 < n < 4000, out)
    out = vera.send("out", 1) + boss.send("goto /world/200_200", 1); g.check("the others go where they like", "went wrong" not in out and out.count("Exits:") == 2, out)
    if g.failed: code = 1

with Game(5576) as g:
    g.put("/area/testworld/item/pile.c", 'inherit "std/object";\nvoid create() { set_short("a pile"); for (int i = 0; i < 300; i++) clone_object("/area/testworld/item/torch"); }\n')
    g.start(MUD_MAX_OBJECTS="2000"); boss = g.player("boss"); boss.send("goto /area/testworld/room/village_square")
    for _ in range(6): boss.send("clone /area/testworld/item/pile", 0.3)
    out = boss.send("memory", 1); n = int(re.search(r"Objects: (\d+)", out)[1]); g.check("the most objects is a setting", 1100 < n <= 1500, out)
    out = g.player("zoe").send("look"); g.check("and newcomers still get in", "Village Square" in out, out + g.errors()[-300:])
    if g.failed: code = 1
sys.exit(code)
