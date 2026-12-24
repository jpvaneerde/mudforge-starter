"""MUD_CONTENT: an archive of areas is laid over the mudlib at the start. What was made in the game (built_dir of game.txt) is not its business."""
import os, subprocess, sys, time
from testworld.play import Game

with Game(5560) as g:
    archive = g.tmp + "/content.tgz"
    g.put("/area/testworld/room/fresh.c", 'inherit "std/room";\nvoid create() { set_short("Fresh"); }\n')
    g.put("/game/etc/rules.txt", "max_level|40\n")
    subprocess.run(["sh", "tools/pack_content.sh", g.lib, archive], check=True)
    os.remove(g.lib + "/area/testworld/room/fresh.c")
    g.put("/area/testworld/room/stale.c", 'inherit "std/room";\n')
    g.setting("built_dir", "/area/made")
    g.put("/area/made/item/bow.c", 'inherit "std/weapon";\nvoid create() { set_short("a bow"); }\n')
    os.remove(g.lib + "/game/etc/rules.txt"); g.start(MUD_CONTENT=archive, MUD_CONTENT_EVERY="1")
    time.sleep(1)
    there = lambda p: os.path.exists(g.lib + p)
    g.check("the archive's rooms are there", there("/area/testworld/room/fresh.c"))
    g.check("a room it does not have is gone", not there("/area/testworld/room/stale.c"))
    g.check("what was built in the game stays", there("/area/made/item/bow.c"))
    boss = g.player("boss"); boss.send("advance boss 40"); g.check("its numbers count", "Level 40" in boss.send("score"))
    out = boss.send("advance boss 41"); g.check("a level above the top is refused", "from 1 to 40" in out, out)
    g.put("/game/etc/rules.txt", "max_level|50\n"); subprocess.run(["sh", "tools/pack_content.sh", g.lib, archive], check=True); g.put("/game/etc/rules.txt", "max_level|40\n"); time.sleep(3)
    out = boss.send("advance boss 50") + boss.send("score"); g.check("also when they change in a running game", "Level 50" in out, out)
    subprocess.run(["tar", "-czf", archive, "-C", g.lib, "room", "obj/rules.c", "area/testworld"], check=True); time.sleep(3)
    g.check("an archive without them takes none away", there("/etc/rules.txt") and there("/game/etc/rules.txt"))
    code = g.finish()
sys.exit(code)
