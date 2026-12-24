"""Rent: from the purse, else from the bank, also of someone who is away; a home is lost only when there is no gold for it."""
import re, sys, time
from testworld.play import Game, Player
import socket

with Game(5575) as g:
    code = g.read("/systems/housing/housing_d.c")
    g.put("/systems/housing/housing_d.c", code + 'void test_shift(string key, int days) { if (homes[key]) homes[key]["due"] -= days * 86400; save(); }\n')
    g.put("/room/lever.c", 'inherit "std/room";\nvoid create() { set_short("Lever"); }\nvoid init() { add_action("late", "late"); }\n'
          'int late(string a) { string who; int n; sscanf(a, "%s %d", who, n); "/systems/housing/housing_d"->test_shift("p:" + who, n); "/systems/housing/housing_d"->hourly(); write("Done.\\n"); return 1; }\n')
    g.put("/game/etc/rules.txt", "house_days|1\nhouse_rent_pm|100\n")
    g.start(MUD_IP_PER_MINUTE="200", MUD_IP_CONNECTIONS="30"); boss = g.player("boss")
    def at(who, room): boss.send("goto /area/testworld/room/" + room); boss.send("summon " + who); boss.send("goto /room/lever")
    def back(name):
        p = Player.__new__(Player); p.s = socket.create_connection(("127.0.0.1", 5575)); p.s.settimeout(0.1); p.read(0.5); p.send(name); p.hello = p.send("correcthorse", 2); return p
    rent = 0
    def tenant(name, bank, purse):
        """someone with a house, so much in the bank and so much in the purse, who then goes away"""
        global rent
        p = g.player(name); boss.send(f"setgold {name} 100000"); at(name, "estate_office"); out = p.send("house buy"); rent = int(re.search(r"Rent is (\d+)", out)[1])
        boss.send(f"setgold {name} {bank + purse}"); at(name, "bank")
        if bank: p.send(f"deposit {bank}")
        p.send("quit", 1)
    tenant("banker", 100000, 0); boss.send("late banker 8"); p = back("banker")
    g.check("the bank pays for someone who is away, and says so", f"{rent} gold of rent came out of your account" in p.hello and "overdue" not in p.hello, p.hello)
    at("banker", "bank"); out = p.send("balance"); g.check("once", str(100000 - rent) in out, out); p.send("quit", 1)
    boss.send("late banker 210"); p = back("banker"); out = p.send("house")
    g.check("months away, and the house is still there", "Your house holds" in out and "Evicted" not in p.hello and f"{30 * rent} gold of rent" in p.hello, p.hello + out)
    g.check("the bank keeps a line of it", "charged" in open(g.lib + "/data/log/bank.log").read())
    tenant("walker", 0, 50000); boss.send("late walker 60"); p = back("walker"); out = p.send("house") + p.send("score")
    g.check("with the gold in the purse it waits, and is paid at login", "Your house holds" in out and "Evicted" not in p.hello and re.search(r"gold (4\d{4})", out), p.hello + out)
    tenant("pauper", 0, rent); boss.send("late pauper 60"); p = back("pauper"); home = p.send("house"); out = p.send("score")
    g.check("without enough the lease ends, and nothing is taken for it", "no house" in home or "no house" in p.read(3), p.hello + home); g.check("...nothing at all", f"gold {rent}." in out, out)
    tenant("late", 0, 0); boss.send("late late 10"); p = back("late"); g.check("a short debt is a warning", "overdue" in p.hello and "Your house holds" in p.send("house"), p.hello)
    code = g.finish()

with Game(5575) as g:
    g.put("/game/etc/rules.txt", "rent_days|0\nauction_cut_percent|300\n"); r = __import__("subprocess").run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True).stdout
    g.check("the numbers of the systems have limits too", "rent_days: 0 is not between 1" in r and "auction_cut_percent: 300 is not between 0 and 100" in r, r)
    if g.failed: code = 1
sys.exit(code)
