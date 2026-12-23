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
sys.exit(code)
