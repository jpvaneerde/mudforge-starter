"""Numbers that were in the code once: characters of an account, recall, wimpy, reports, the memory of channels, guests, rooms that count; and help pages that follow them."""
import re, sys, time
from testworld.play import Game, Player
import socket
P = "/area/testworld/"
R = "/game/etc/rules.txt"

with Game(5741) as g:
    g.put(R, "account_characters|2\nrecall_minutes|0\nwimpy_most|80\nchannel_history|3\nignore_most|1\nreports_a_day|2\nreport_seconds|0\ndark_miss_percent|15\nbuild_mob_level_over|7\n")
    g.put("/game/systems/housing/rules.txt", "guest_minutes|45\nguests_most|1\n")
    g.put("/game/systems/achievements/achievements.txt", "walker|Walker|rooms|302|\n")
    g.data_ok(); g.start(MUD_IP_CONNECTIONS="20", MUD_IP_PER_MINUTE="200"); boss, anna, carl, dora = (g.player(n) for n in ("boss", "anna", "carl", "dora"))
    anna.send("recall"); got = anna.send("recall"); g.check("recall without a wait", "Village Square" in got and "wait" not in got, got)
    got = anna.send("wimpy 80"); g.check("wimpy to 80", "below 80%" in got and "every 10 seconds" in got, got); got = anna.send("wimpy 81"); g.check("no further", "<0-80>" in got, got)
    for i in range(2): got = anna.send(f"report nr {i}")
    g.check("two reports, one after the other", "Thank you" in got, got); got = anna.send("report nr 3"); g.check("not a third", "made 2 reports today" in got, got)
    anna.send("ignore carl"); got = anna.send("ignore dora"); g.check("one to ignore", "You ignore 1 people already" in got, got); anna.send("ignore carl")
    for i in range(5): boss.send(f"chat line {i}", 2.2)
    dora.read(.5); got = dora.send("history"); g.check("three lines are kept", "line 4" in got and "line 2" in got and "line 1" not in got, got)
    for n in ("anna",): boss.send(f"setgold {n} 9000000")
    boss.send(f"goto {P}room/estate_office"); boss.send("summon anna"); anna.send("house buy"); anna.send("home"); carl.read(.2); got = anna.send("allow carl"); g.check("a guest for 45 minutes", "for 45 minutes" in got and "within 45 minutes" in carl.read(.5), got)
    got = anna.send("allow dora"); g.check("one at a time", "enough invitations" in got, got)
    # rooms that count: as many as an achievement asks for
    g.check("help: recall", "once in 0 minutes" in anna.send("help comfort") and "once in 0 minutes" in anna.send("help recall"))
    got = anna.send("help world"); g.check("help: the dark", "15% of blows miss" in got, got); g.check("help: wimpy", "<0-80>" in anna.send("help combat")); g.check("help: channels", "last 3 lines" in anna.send("help channels"))
    got = boss.send("help building"); g.check("help: every kind of thing", "weapon|armour|potion|container|food|light|key|usable|item" in got and "up to 7 above" in got, got); g.check("help: accounts", "up to 2 characters" in boss.send("help admin"))
    g.check("help: guests", "for 45 minutes" in anna.send("help housing"))
    s = Player.__new__(Player); s.s = socket.create_connection(("127.0.0.1", g.port)); s.s.settimeout(.1); s.read(.5)
    for line in ("newaccount", "jpa", "correcthorse"): s.send(line, 1)
    for name in ("eva", "fred"):
        s.send("new", .5); s.send(name, .5); s.send("1", .5); s.send("1", 1); s.send("quit", .5); s.send("quit", .8)
        s.s.close(); s.s = socket.create_connection(("127.0.0.1", g.port)); s.s.settimeout(.1); s.read(.5); s.send("jpa", .5); got = s.send("correcthorse", 1.5)
    g.check("an account of two", "Eva" in got and "Fred" in got, got); got = s.send("new", .6); g.check("is full", "Every place in the hall is taken" in got and "2 of 2" in got, got)
    g.put("/game/etc/messages.txt", "weapon_broken|{%1?a {cmd:look}|b}\n"); import subprocess
    r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, encoding="utf-8"); g.check("the checker finds braces in a choice", "no place for other braces" in r.stdout + r.stderr, r.stdout + r.stderr)
    said = g.errors(); g.check("without an error", said == "", said); failed = g.failed

with Game(5742) as g:
    g.failed = failed
    g.put("/game/systems/achievements/achievements.txt", "walker|Walker|rooms|302|\n")
    g.put(P + "room/lane.c", 'inherit "std/room";\nvoid create() { set_short("Lane"); }\n')
    # three hundred rooms, and one that walks a player through them
    for i in range(304): g.put(f"{P}room/lane{i}.c", f'inherit "std/room";\nvoid create() {{ set_short("Lane {i}"); add_exit("east", "{P}room/lane{(i + 1) % 304}"); }}\n')
    g.start(MUD_IP_CONNECTIONS="20", MUD_COMMANDS_PER_SECOND="200"); boss, anna = g.player("boss"), g.player("anna"); boss.send(f"goto {P}room/lane0"); boss.send("summon anna")
    anna.s.sendall(b"east\r\n" * 303); end = time.time() + 60; seen = ""
    while time.time() < end and "Achievement: Walker" not in seen: seen += anna.read(1)
    g.check("the three hundred and second room still counts", "Achievement: Walker" in seen, seen[-300:]); failed = g.failed
print("FAILED:" if failed else "ALL PASSED", failed or ""); sys.exit(1 if failed else 0)
