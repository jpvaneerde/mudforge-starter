"""What a game may change or add without touching the starter's files."""
import sys
from testworld.play import Game

with Game(5561) as g:
    # ---- the game's own changes to one of the starter's systems, in that system's own folder
    g.put("/game/systems/bank/commands.txt", "deposit|stash|/systems/bank/bank_d|command|wva|bank|\n")
    g.put("/game/systems/bank/messages.txt", "bank_deposit_how_much_deposit_gold|How much goes in the vault?\n")
    g.setting("place_bank", "under the old oak")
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
    code = g.finish()
sys.exit(code)
