"""The limits of the engine and how they are met: a full game, a crowd that only knocks, who sits still, long lines, and mistakes that nobody saw."""
import re, select, socket, subprocess, sys, threading, time
from testworld.play import Game
P = "/area/testworld/"
failed = []
def plain(b): return re.sub(r"\x1b\[[0-9;]*m", "", re.sub(rb"\xff\xfa.*?\xff\xf0|\xff[\xfb-\xfe].|\xff\xef", b"", b, flags=re.S).decode("utf-8", "replace"))
class Line:
    """a bare connection, from an address of its own (127.0.0.x)"""
    def __init__(self, port, ip="127.0.0.1", hello=b""):
        self.s = socket.create_connection(("127.0.0.1", port), 5, source_address=(ip, 0)); self.s.sendall(hello) if hello else None
    def read(self, secs=.5, until=None):
        out, end = b"", time.time() + secs
        while time.time() < end and not (until and until in plain(out)):
            if not select.select([self.s], [], [], max(end - time.time(), 0))[0]: break
            try: d = self.s.recv(65536)
            except OSError: self.over = True; break
            if not d: self.over = True; break
            out += d
        return plain(out)
    over = False
    def send(self, text, secs=.5, until=None): self.s.sendall(text.encode() + b"\r\n"); return self.read(secs, until)
    def sign_up(self, name):
        self.read(2, "name"); out = self.send(name, 2, "assword")
        return out + self.finish()
    def finish(self):
        out = self.send("correcthorse", 3, "mail")
        for line in ("", "race human", "class guardian"): out += self.send(line, 1.5, "Exits" if line[:1] == "c" else ">")
        return out
window = lambda w: b"\xff\xfb\x1f\xff\xfa\x1f" + bytes([w >> 8, w & 255, 0, 40]) + b"\xff\xf0"

with Game(5701) as g:
    g.failed = failed
    g.setting("staff_places", "2", "/etc/rules.txt"); g.setting("tutorial_room", "")
    g.setting("idle_minutes", "1", "/etc/rules.txt"); g.setting("idle_warning_minutes", "1", "/etc/rules.txt")
    g.put(P + "mob/x.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("an x", "x", 1); }\n')
    g.start(MUD_CONNECTIONS="8", MUD_IP_CONNECTIONS="3", MUD_IP_PER_MINUTE="60", MUD_LINE_LENGTH="100", MUD_COMMANDS_PER_SECOND="4")
    # one address has its limit, and is told
    three = [Line(g.port, "127.0.0.9") for _ in range(3)]; time.sleep(.3); four = Line(g.port, "127.0.0.9"); said = four.read(2)
    g.check("one too many of an address is told so", "Too many connections" in said and four.over, said)
    # a crowd that only knocks does not keep out someone who takes a moment to sign in
    anna = Line(g.port, "127.0.0.2"); anna.read(1, "name"); crowd = three[:]
    for i in range(24): crowd.append(Line(g.port, f"127.0.0.{20 + i % 3}")); time.sleep(.03)
    time.sleep(.3); got = anna.send("anna", 2, "password")
    g.check("who is signing in keeps the place", "password" in got.lower() and not anna.over, got)
    pushed = [c for c in crowd if "went to someone else" in c.read(.05)]
    g.check("those who only knock make way, and hear why", len(pushed) >= 15, str(len(pushed)))
    for c in crowd: c.s.close()
    got = anna.finish()
    g.check("and comes in", "Exits" in anna.send("look", 1, "Exits"), got)
    # six play, two places are the staff's
    names = ["berta", "carla", "doris", "erika", "frida"]; rest = [Line(g.port, f"127.0.0.{40 + i}") for i in range(5)]
    each = [threading.Thread(target=c.sign_up, args=(n,)) for n, c in zip(names, rest)]; [t.start() for t in each]; [t.join() for t in each]
    g.check("the game fills up", all("Exits" in c.send("look", 1, "Exits") for c in rest))
    late = Line(g.port, "127.0.0.50"); got = late.sign_up("gerda")
    g.check("the last places are for the staff", "The game is full at the moment" in got and "password" not in got.lower(), got[-300:])
    boss = Line(g.port, "127.0.0.1"); got = boss.sign_up("boss"); g.check("the administrator can still come in", "Exits" in got, got[-300:])
    # a long line, and hasty typing
    g.check("the length of a line is a setting", "first 100 letters" in boss.send("say " + "x" * 200, .6))
    t = time.time(); boss.s.sendall(b"time\r\n" * 5); seen = ""
    while seen.count("It is") < 5 and time.time() - t < 5: seen += boss.read(.3)
    g.check("so is the number of commands a second", .8 < time.time() - t < 3, str(time.time() - t))
    # who sits still is warned, and then cut off, with the character still there
    boss.send("goto " + P + "room/village_square"); [boss.send("summon " + n, .3) for n in ("anna", "berta")]
    boss.send("giveitem berta " + P + "item/torch"); anna.read(.1); rest[0].read(.1); start = time.time(); a = b_ = ""; kept = ""
    while time.time() - start < 95 and not rest[0].over:
        a += anna.read(.5); b_ += rest[0].read(.5); boss.send("time", .1)
        if "Press Enter" in a and not kept: kept = "yes"; anna.send("", .1)
    g.check("who sits still is warned", "Press Enter to stay" in b_ and "left lying here" in b_, b_[-500:])
    g.check("only what would be lost is spoken of", "left lying here" not in a, a[-400:])
    g.check("and cut off, with a word", rest[0].over and "connection is closed" in b_, b_[-300:])
    g.check("whoever answers stays", kept and not anna.over and "Exits" in anna.send("look", 1, "Exits"))
    g.check("the character waits", "Berta" in boss.send("look", .6))
    back = Line(g.port, "127.0.0.40"); back.read(1, "name"); back.send("berta", 1, "assword"); got = back.send("correcthorse", 2, "Exits")
    g.check("and its player finds everything as it was", "torch" in back.send("i", .6), got)

with Game(5702) as g:
    g.failed = failed
    g.setting("tutorial_room", "")
    long = " ".join(["Wandering", "through", "bracken", "and", "bramble", "you", "come", "upon", "somewhere"] * 4) + "."
    head = 'inherit "std/room";\nvoid create() { set_short("Glade"); set_long("%s\\n"); add_exit("north", "%sroom/broken"); add_exit("east", "%sroom/typo"); add_exit("out", "%sroom/village_square"); }\n'
    g.put(P + "room/glade.c", head % (long, P, P, P))
    g.put(P + "room/broken.c", 'inherit "std/room";\nvoid create() {\n    int none;\n    set_short("Broken" + 1 / none);\n}\n')
    g.put(P + "room/typo.c", 'inherit "std/room";\nvoid create() {\n    set_short("x") }\n')
    g.put(P + "room/jobs.c", 'inherit "std/room";\nvoid create() { set_short("Jobs"); }\nvoid init() { add_action("pull", "pull"); }\nint pull(string s) { "/daemon/schedule_d"->schedule("%sroom/jobs", "fails", 1, 0); return 1; }\nvoid fails(mixed a) { int none; none = 1 / none; }\nvoid on_drop(object who, object item) { int none; none = 2 / none; }\n' % P)
    g.start(MUD_IP_CONNECTIONS="20", MUD_IP_PER_MINUTE="200"); boss = g.player("boss"); anna = g.player("anna")
    # long lines
    narrow = Line(g.port, hello=window(40)); narrow.sign_up("nora"); boss.send(f"goto {P}room/glade"); boss.send("summon nora"); time.sleep(.3); narrow.read(.3)
    def glade(c): return [l for l in c.send("look", .8).replace("> ", "").split("\r\n") if l.strip()]
    words = set(long.split()); seen = glade(narrow); text = [l for l in seen if set(l.split()) & words]
    g.check("lines are broken to fit the window", len(text) > 5 and max(map(len, text)) <= 40, repr(seen))
    g.check("between words", all(w in words for l in text for w in l.split()), repr(text))
    narrow.s.sendall(window(60)); time.sleep(.2); text = glade(narrow); g.check("the window may change", 40 < max(map(len, text)) <= 60, repr(text))
    narrow.send("wrap 30"); text = glade(narrow); g.check("a width of one's own", 20 < max(len(l) for l in text) <= 30, repr(text))
    narrow.send("wrap off"); g.check("or none", any(len(l) > 200 for l in glade(narrow)))
    g.check("'wrap' tells how it is", "sent as they are" in narrow.send("wrap") and "20-500" in narrow.send("wrap 3") and "20-500" in narrow.send("wrap 40x"))
    narrow.send("wrap usual"); narrow.send("screenreader on"); g.check("a screen reader gets whole lines", any(len(l) > 200 for l in glade(narrow)))
    got = narrow.send("wrap on"); g.check("it says how wide", "(60 letters wide)" in " ".join(got.split()), got); g.check("unless asked", max(map(len, glade(narrow))) <= 60); narrow.send("screenreader off"); narrow.send("wrap usual")
    narrow.s.sendall(b"\xff\xfd\xc9"); time.sleep(.3); narrow.read(.2); g.check("a client with GMCP folds them itself", any(len(l) > 200 for l in glade(narrow)))
    narrow.send("wrap on"); g.check("but may ask for it", max(map(len, glade(narrow))) <= 60)
    # a mistake in a room says what it is
    got = boss.send(f"goto {P}room/broken"); g.check("goto says what is wrong with a room", "does not work" in got and "division by zero" in got and "line 4" in got, got)
    got = boss.send(f"goto {P}room/typo"); g.check("a slip of the pen too", "does not work" in got and "line 3" in got, got)
    g.check("and that there is none", "There is no room" in boss.send(f"goto {P}room/nowhere"))
    got = boss.send(f"update {P}room/broken"); g.check("update does as well", "division by zero" in got and "Updated" not in got, got)
    g.check("a good one is updated", "Updated" in boss.send(f"update {P}room/market_hall"))
    # a room that breaks while someone is in it: they stay in the old one
    g.put(P + "room/glade.c", 'inherit "std/room";\nvoid create() { int none; set_short("Glade" + 1 / none); }\n'); got = boss.send(f"update {P}room/glade")
    g.check("the old room stays when the new one fails", "division by zero" in got and "Glade" in narrow.send("look", .6), got)
    g.put(P + "room/glade.c", head % ("Mended.", P, P, P)); boss.send(f"update {P}room/glade"); g.check("until it is mended", "Mended" in narrow.send("look", .6))
    boss.send(f"goto {P}room/glade"); boss.read(.2); got = narrow.send("north", .8); heard = boss.read(.4)
    g.check("nobody leaves for a room that is broken", "went wrong" in got and "leaves" not in heard and "Glade" in narrow.send("look", .6), got + heard)
    # what runs by itself
    boss.send("goto " + P + "room/jobs"); boss.send("pull"); boss.send(f"giveitem boss {P}item/torch"); boss.send("drop torch"); time.sleep(7); got = boss.send("errors", .8)
    g.check("a job that fails is among the errors", "jobs->fails: *division by zero" in got, got)
    g.check("a handler too", "on_drop in" in got, got)
    # words about things
    boss.send(f"giveitem anna {P}item/torch"); anna.read(.2); got = anna.send("light torch") + anna.send("douse torch")
    g.check("no doubled articles", "You light a pitch torch." in got and "You put out a pitch torch." in got, got)
    boss.send("goto " + P + "room/market_hall"); boss.send("summon anna"); boss.send("setgold anna 500"); anna.send("auction sell torch 20"); got = anna.send("auction")
    g.check("a week is seven days", "7 days left" in got, got)

# settings, and a skill nobody can use
with Game(5703) as g:
    g.failed = failed
    def data(): r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True); return r.returncode, r.stdout + r.stderr
    g.put("/game/etc/game.txt", "feature_pets|OFF\n"); g.put("/game/etc/rules.txt", "quit_drop|None # nothing\nquit_warning|On\n")
    code, said = data(); g.check("capitals and one space before a note are fine", code == 0, said)
    g.put("/game/systems/moons/rules.txt", "# moons\naggro|sideways\n"); g.put("/game/systems/moons/system.txt", "Moons\n"); g.put("/etc/rules.txt", g.read("/etc/rules.txt").replace("aggro|threat\n", ""))
    code, said = data(); g.check("a wrong word is reported where it is written", code and "/game/systems/moons/rules.txt:2: aggro" in said, said)
    g.start(); boss = g.player("boss")
    g.check("the game reads them so too", "What?" in boss.send("pet") or "Did you mean" in boss.send("pet"))
    log = g.read("/data/log/data.log") or ""; g.check("and names the same place", "/game/systems/moons/rules.txt:2: aggro" in log and "quit_drop" not in log, log)
with Game(5704) as g:
    g.failed = failed
    g.put("/game/etc/skills.txt", "trade|*|1|0|0|barter|\nnorth|*|1|0|0|go|\n"); g.put("/game/etc/skill_effects.txt", "trade|self|heal 5||\nnorth|self|heal 5||\n")
    r = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True); said = r.stdout + r.stderr
    g.check("a skill that is typed like a command is a mistake", "'trade' can never be used" in said and "'north' can never be used" in said, said)
print("FAILED:" if failed else "ALL PASSED", failed or ""); sys.exit(1 if failed else 0)
