"""Leaving the game and what goes from hand to hand: quit_drop and its warning, no thing twice after a crash, handing a clan over,
high level caps, what the smith takes, staff words with capitals, names nobody may have."""
import os, re, signal, time
from testworld.play import Game

SQUARE, OFFICE, SMITHY = ("/area/testworld/room/" + r for r in ("village_square", "estate_office", "smithy"))
DAGGER, TORCH = "/area/testworld/item/sharp_dagger", "/area/testworld/item/torch"
def gold(p): return int(re.search(r"gold ([\d,]+)", p.send("score")).group(1).replace(",", ""))
def cut(p): p.s.close(); time.sleep(0.4)

with Game(5871) as g:
    g.start(MUD_IP_CONNECTIONS="60", MUD_IP_PER_MINUTE="500")
    boss, anna, carl = g.player("boss"), g.player("anna"), g.player("carl")
    def fetch(room, *who):
        boss.send("goto " + room, 0.2)
        for w in who: boss.send("summon " + w, 0.2)

    # ----- quitting -----
    boss.send("giveitem carl " + TORCH)
    out = carl.send("quit"); g.check("quit first says what stays behind", "pitch torch" in out and "Goodbye" not in out, out)
    out = carl.send("quit"); g.check("the second time it is meant", "Goodbye" in out, out)
    carl = g.player("carl"); out = carl.send("quit"); g.check("with empty hands nothing is asked", "Goodbye" in out, out)
    carl = g.player("carl"); boss.send("giveitem carl " + TORCH); out = carl.send("Quit Anyway"); g.check("'quit anyway' does not ask", "Goodbye" in out, out)
    carl = g.player("carl"); g.check("the help says the same", "is left behind" in carl.send("help basics"))

    # ----- a crash right after something changed hands -----
    boss.send("giveitem anna " + DAGGER); boss.send("giveitem anna " + TORCH)
    cut(anna); anna = g.player("anna")
    out = anna.send("give dagger to carl") + anna.send("drop torch") + carl.send("get torch"); g.check("things change hands", "You give" in out and "You take" in out, out)
    cut(carl); os.kill(g.process.pid, signal.SIGKILL); g.process.wait(); g.start(MUD_IP_CONNECTIONS="60", MUD_IP_PER_MINUTE="500")
    boss, anna, carl = g.player("boss"), g.player("anna"), g.player("carl")
    a, c = anna.send("inventory"), carl.send("inventory")
    g.check("after a crash the taker has them, and nobody else", "dagger" in c and "torch" in c and "dagger" not in a and "torch" not in a, a + c)

    # ----- clans -----
    for p in ("anna", "carl"): boss.send(f"setgold {p} 90000000")
    fetch(OFFICE, "anna", "carl")
    anna.send("clan create The Iron Wolves"); anna.send("clan invite carl"); carl.send("clan join"); anna.send("clan deposit 5000000"); anna.send("clan hall buy")
    out = anna.send("hall"); g.check("a hall keeps the capitals of the clan's name", "The Iron Wolves Clan Hall" in out, out)
    out = carl.send("clan leader carl"); g.check("only the leader hands a clan over", "Only a clan leader" in out, out)
    out = anna.send("clan leader nobody"); g.check("and only to a member", "to whom" in out, out)
    out = anna.send("Clan Leader Carl"); g.check("the leader hands it over", "Carl leads the clan now" in out, out)
    out = anna.send("clan leave"); g.check("and may leave then", "You leave the clan" in out, out)
    out = carl.send("clan"); g.check("the treasury stays", "leader Carl" in out and "treasury 0" not in out, out)
    carl.send("clan invite anna"); anna.send("clan join")
    out = boss.send("clanadmin Leader The Iron Wolves Anna"); g.check("the administrator can name another leader", "Anna leads" in out, out)

    # ----- capitals, and an answer for everything -----
    out = boss.send("Advance Anna 5"); g.check("advance takes capitals", "Anna is now level 5" in out, out)
    out = boss.send("advance anna 3"); g.check("a level only goes up, and it says so", "level 5 already" in out, out)
    out = boss.send("setclass Anna Nonsense"); g.check("setclass names the classes there are", "There is no class" in out and "mage" in out, out)
    out = boss.send("Setclass Anna Mage"); g.check("and says what it did", "Anna's class is now Mage" in out, out)
    out = boss.send("Helper Add Carl") + boss.send("Helper Remove Carl"); g.check("helper", "is a helper" in out and "no longer" in out, out)
    boss.send("ban carl 1 rude"); out = boss.send("unban Carl"); g.check("unban", "may come back" in out, out)
    out = boss.send("worldevent Festival") + boss.send("Worldevent Stop"); g.check("worldevent", "started" in out and "Stopped" in out, out)
    out = boss.send("shutdown 600 test") + boss.send("Shutdown Cancel"); g.check("shutdown", "calls it off" in out and "ancelled" in out, out)

    # ----- a system loaded again keeps what it knew -----
    before = anna.send("achievements"); out = boss.send("update /systems/achievements/achievement_d"); after = anna.send("achievements")
    g.check("update loses no achievements", "[x] Clan founder" in before and "[x] Clan founder" in after, out + after)

    # ----- names -----
    s = g.player("newface"); s.send("quit")
    import socket
    from testworld.play import plain
    for name in ("new", "leave", "goblin", "inventory", "north"):
        c = socket.create_connection(("127.0.0.1", g.port)); c.settimeout(0.1); time.sleep(0.4); c.sendall(name.encode() + b"\r\n"); got = b""; end = time.time() + 0.8
        while time.time() < end:
            try: got += c.recv(4096)
            except socket.timeout: pass
        g.check(f"nobody is called {name}", "assword" not in plain(got.decode(errors="replace")).split("\n", 3)[-1], got.decode(errors="replace")); c.close()
    g.finish_errors = g.errors(); g.check("no errors", g.finish_errors.strip() == "", g.finish_errors[-400:])

with Game(5873) as g:
    g.setting("quit_drop", "carried", "/etc/rules.txt"); g.setting("enchant_most", "7", "/etc/rules.txt"); g.setting("enchant_days", "1", "/etc/rules.txt"); g.setting("max_level", "1000", "/etc/rules.txt")
    g.setting("wake_health_percent", "100", "/etc/rules.txt"); g.setting("xp_per_kill", "10 + 5 * level", "/etc/rules.txt"); g.setting("gold_per_kill", "2 * level", "/etc/rules.txt"); g.setting("quit_warning", "on", "/etc/rules.txt")
    g.start(MUD_IP_CONNECTIONS="60", MUD_IP_PER_MINUTE="500")
    boss, anna = g.player("boss"), g.player("anna")
    boss.send("setgold anna 100000000"); boss.send("giveitem anna " + DAGGER); boss.send("giveitem anna " + TORCH); boss.send("goto " + SMITHY); boss.send("summon anna")
    for i in range(7): out = anna.send("enchant dagger")
    g.check("a thing gets as good as the setting says", "+7" in out, out)
    was = gold(anna); out = anna.send("enchant dagger"); g.check("and then it costs nothing more", "cannot be improved" in out and gold(anna) == was, out)
    anna.send("wield dagger"); out = anna.send("quit"); g.check("only what is not worn or wielded is named", "torch" in out and "dagger" not in out, out)
    anna.send("quit"); anna = g.player("anna"); out = anna.send("inventory"); g.check("what was wielded came along", "dagger" in out and "torch" not in out, out)
    g.check("the help follows the setting", "stays yours" in anna.send("help basics"))
    out = boss.send("advance anna 1000", 2); g.check("a thousand levels", "Anna is now level 1000" in out, out)
    out = anna.send("score", 1) + anna.send("skills", 1); g.check("with the numbers of the top", "highest level" in out and "wrong" not in out, out)
    boss.send("advance boss 400", 1); out = boss.send("score"); need = re.search(r"(\d+) experience \(next level at (\d+)\)", out)
    g.check("on the way up the next level is ahead", need and int(need.group(1)) < int(need.group(2)), out)
    out = g.errors(); g.check("nothing ran out of time", out.strip() == "", out[-400:])
    g.finish()
