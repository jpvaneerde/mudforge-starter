"""MUD_CONTENT: an archive of areas is laid over the mudlib at the start. What was made in the game (built_dir of game.txt) is not its business."""
import os, subprocess, sys, time
from testworld.play import Game

with Game(5560) as g:
    archive = g.tmp + "/content.tgz"
    g.put("/area/testworld/room/fresh.c", 'inherit "std/room";\nvoid create() { set_short("Fresh"); }\n')
    subprocess.run(["sh", "tools/pack_content.sh", g.lib, archive], check=True)
    os.remove(g.lib + "/area/testworld/room/fresh.c")
    g.put("/area/testworld/room/stale.c", 'inherit "std/room";\n')
    g.setting("built_dir", "/area/made")
    g.put("/area/made/item/bow.c", 'inherit "std/weapon";\nvoid create() { set_short("a bow"); }\n')
    g.start(MUD_CONTENT=archive)
    time.sleep(1)
    there = lambda p: os.path.exists(g.lib + p)
    g.check("the archive's rooms are there", there("/area/testworld/room/fresh.c"))
    g.check("a room it does not have is gone", not there("/area/testworld/room/stale.c"))
    g.check("what was built in the game stays", there("/area/made/item/bow.c"))
    code = g.finish()
sys.exit(code)
