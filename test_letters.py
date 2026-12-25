"""Letters: names that look alike, piles of accents, Enter as older telnet programs send it; and settings that are a word."""
import re, socket, time
from testworld.play import Game, plain

with Game(5961) as g:
    g.setting("quit_warning", "maybe", "/etc/rules.txt"); g.setting("quit_drop", "none", "/etc/rules.txt"); g.setting("feature_pets", "of"); g.setting("tutorial_room", "")
    g.start(MUD_IP_CONNECTIONS="60", MUD_IP_PER_MINUTE="500")
    boss, anna, carl = g.player("boss"), g.player("anna"), g.player("carl")
    log = g.read("/data/log/data.log")
    g.check("a word that means nothing is reported at the start", "quit_warning: 'maybe' is not one of on, off" in log and "feature_pets: 'of' is not one of" in log and "quit_drop" not in log, log)
    g.check("without a tutorial they begin in the game", "Village Square" in anna.send("look"))

    boss.send("goto /area/testworld/room/estate_office")
    for p in ("anna", "carl"): boss.send(f"setgold {p} 900000"); boss.send("summon " + p)
    anna.send("clan create Wolves")
    for name in ("W\u043elves", "WoIves", "W0lves", "wolves", "Wo\u0301lves", "\uff37olves"):
        out = carl.send("clan create " + name); g.check(f"no second clan that looks like it: {name}", "You found the clan" not in out, out)
    out = carl.send("clan create Woodland Wolves"); g.check("another name is fine", "You found the clan Woodland Wolves" in out, out)

    anna.read(0.3); carl.send("say a" + "\u0301" * 200 + "b"); out = anna.read(0.6)
    g.check("a pile of accents is cut to three", out.count("\u0301") == 3 and "b" in out, out)
    carl.send("say Vie\u0323\u0302t e\u0301 \u0e17\u0e35\u0e48"); out = anna.read(0.6); g.check("accents and marks that belong there stay", "Vie\u0323\u0302t e\u0301 \u0e17\u0e35\u0e48" in out, out)

    for enter, what in ((b"\r\n", "CR LF"), (b"\r\0", "CR NUL"), (b"\r", "CR"), (b"\n", "LF")):
        s = socket.create_connection(("127.0.0.1", g.port)); s.settimeout(0.2); time.sleep(0.3)
        got = b""
        for word in (b"novice" + what.replace(" ", "").lower().encode(), b"correcthorse"):
            s.sendall(word + enter); end = time.time() + 1.2
            while time.time() < end:
                try: got += s.recv(65536)
                except socket.timeout: pass
        out = plain(got.decode(errors="replace")); g.check(f"Enter as {what}", out.count("assword") == 1 and "Email" in out, out); s.close()
    log = g.errors(); g.check("no errors", all("is not one of" in l for l in log.split("\n") if l), log)
    print("FAILED:" if g.failed else "ALL PASSED", g.failed or ""); raise SystemExit(1 if g.failed else 0)
