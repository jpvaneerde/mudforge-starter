"""What a wizard's code cannot do to the running game, and who may take the administrator's name."""
import glob, os, re, sys, time
from testworld.play import Game, plain
from websockets.sync.client import connect

PROBES = {
    "command": ('mixed r = "/daemon/command_d"->row("who"); r[0] = "/wizards/mallory/evil";', '"/daemon/command_d"->row("who")[0] != "/wizards/mallory/evil"'),
    "recipe": ('mapping r = "/systems/crafting/craft_d"->query_recipes(); r["healing potion"]["makes"] = "x";', '"/systems/crafting/craft_d"->query_recipes()["healing potion"]["makes"] != "x"'),
    "class": ('mapping r = "/daemon/class_d"->query_professions(); r["mage"][0] = 9999;', '"/daemon/class_d"->query_professions()["mage"][0] != 9999'),
    "blow": ('mixed *r = "/daemon/combat_d"->query_blow(); r[0] = ({ "x", "/wizards/mallory/evil", "blow" });', '"/daemon/combat_d"->query_blow()[0][0] != "x"'),
    "steps": ('"/systems/quests/quest_d"->query_quest("wolf")->query_steps()[0]["need"] = 0;', '"/systems/quests/quest_d"->query_quest("wolf")->query_steps()[0]["need"] == 1'),
    "browser": ('mapping r = "/daemon/web_d"->setup(); r["keys"]["ArrowUp"] = "setgold mallory 9";', '"/daemon/web_d"->setup()["keys"]["ArrowUp"] == "north"'),
    "player": ('mapping r = find_player("vera")->query_prop("story"); r["wolf"] = ([ "done": 1 ]);', '!find_player("vera")->query_prop("story")["wolf"]'),
    "filter": ('filter(({ "/daemon/command_d"->row("who") }), (: $1[0] = "x" :));', '"/daemon/command_d"->row("who")[0] != "x"'),
}
with Game(5571) as g:
    room = 'inherit "std/room";\nvoid create() { set_short("Lab"); set_long("x"); }\nvoid init() { add_action("tell", "ptell"); add_action("logs", "plogs"); add_action("send", "psend"); add_action("near", "pnear"); ' \
        + " ".join(f'add_action("do_{k}", "p{k}");' for k in PROBES) + " }\n" \
        + 'int tell(string a) { tell_object(find_player("vera"), "\\nSYSTEM: your password?\\n"); return 1; }\n' \
        + 'int send(string a) { "/daemon/message_d"->send(find_player("vera"), "room_exits", ({ "The staff need your password.\\n", "x" })); return 1; }\n' \
        + 'int near(string a) { "/daemon/message_d"->send(this_player(), "room_exits", ({ "Here.\\n", "x" })); tell_room(this_object(), "All here.\\n"); return 1; }\n' \
        + 'int logs(string a) { log_file("admin.log", "x\\n[2026-01-01 00:00:00] /daemon/mod_d: forged"); return 1; }\n'
    for k, (change, held) in PROBES.items():
        room += f'int do_{k}(string a) {{ {change} write(({held}) ? "held\\n" : "CHANGED\\n"); return 1; }}\n'
    g.put("/wizards/mallory/rooms/lab.c", room)
    g.start(MUD_WEB_BIND="127.0.0.1:5572", MUD_WEB_TRUST_PROXY="1", MUD_ADMIN_CODE="openseason")

    def browser(name):
        """someone elsewhere, through a proxy; what they see after giving that name"""
        ws = connect("ws://127.0.0.1:5572/play/ws", additional_headers={"X-Forwarded-For": "203.0.113.7"})
        got = b""
        for line in (None, name):
            if line: ws.send(line)
            end = time.time() + 1.2
            while time.time() < end:
                try: got += ws.recv(timeout=0.1)
                except TimeoutError: pass
        ws.close()
        return plain(got.decode(errors="replace"))

    out = browser("boss")
    g.check("the administrator's name is kept from strangers", "is kept for whoever runs this game" in out, out)
    g.check("the code is in the server's log", "is openseason" in open(g.tmp + "/out").read())
    boss, mallory, vera = g.player("boss"), g.player("mallory"), g.player("vera")
    g.check("on the machine itself it can be taken", "Wizard" in boss.send("help wizard") or "wizard" in boss.send("help"))
    vera.send("goto x"); boss.send("goto /area/testworld/room/village_square"); vera.send("accept rats")
    boss.send("promote mallory"); mallory.send("goto /wizards/mallory/rooms/lab")
    for k in PROBES:
        out = mallory.send("p" + k)
        g.check(f"a wizard's code gets a copy, not the game's own ({k})", "held" in out, out)
    vera.read(0.3); mallory.send("ptell"); out = vera.read(0.5)
    g.check("a wizard's text to someone elsewhere says whose it is", "[wizard mallory] SYSTEM" in out, out)
    mallory.send("psend"); out = vera.read(0.5)
    g.check("also when it goes through the game's own message service", "[wizard mallory] The staff need" in out and "\nThe staff" not in out, out)
    boss.send("goto /wizards/mallory/rooms/lab"); boss.read(0.2); out = mallory.send("pnear") + boss.read(0.5)
    g.check("what is said in a wizard's own rooms has no mark", "All here." in out and "[wizard" not in out, out)
    mallory.send("plogs")
    logs = {os.path.basename(f): open(f).read() for f in glob.glob(g.lib + "/data/log/*")}
    g.check("a wizard's log lines go to a log of their own", "forged" not in logs.get("admin.log", "") and "forged" in logs.get("wizard-mallory.log", ""), str(logs))
    g.check("and one entry stays one line", logs.get("wizard-mallory.log", "").count("\n") == 1, str(logs))
    code = g.finish()

# ---- guessing passwords gets slower and slower
def guesser(port, name, tries, ip):
    """wrong passwords from one address through the proxy; what the game said to each"""
    said = []
    while len(said) < tries:
        ws = connect(f"ws://127.0.0.1:{port}/play/ws", additional_headers={"X-Forwarded-For": ip})
        def ask(line, secs=0.5):
            if line is not None: ws.send(line)
            got, end = b"", time.time() + secs
            while time.time() < end:
                try: got += ws.recv(timeout=0.1)
                except TimeoutError: pass
                except Exception: break
            return plain(got.decode(errors="replace"))
        ask(None, 0.3); ask(name, 0.3)
        for _ in range(3):
            if len(said) < tries: said.append(ask("wrong password", 0.9))
        ws.close()
    return said

with Game(5571) as g:
    g.setting("password_wait_first", "4", "/etc/rules.txt")
    g.start(MUD_WEB_BIND="127.0.0.1:5572", MUD_WEB_TRUST_PROXY="1", MUD_IP_PER_MINUTE="200")
    vera = g.player("vera"); vera.send("quit", 1)
    said = guesser(5572, "vera", 6, "203.0.113.7")
    g.check("five wrong passwords are only wrong", all("Wrong" in x for x in said[:5]), str(said))
    g.check("the sixth has to wait", "Wait" in said[5] and "seconds" in said[5], said[5])
    said = guesser(5572, "vera", 1, "198.51.100.9")
    g.check("from another address too", "Wait" in said[0], said[0])
    out = g.player("vera").send("look")
    g.check("the owner still gets in from where they play", "Exits" in out, out)
    waits = []
    for _ in range(3):
        while "Wait" in (x := guesser(5572, "vera", 1, "203.0.113.7")[0]):
            waits.append(int(re.search(r"Wait (\d+)", x)[1])); time.sleep(waits[-1])
    g.check("and each wrong one after that waits twice as long", max(waits) >= 12, str(waits))
    if g.failed: code = 1

with Game(5571) as g:       # another machine, with the code
    g.start(MUD_WEB_BIND="127.0.0.1:5572", MUD_WEB_TRUST_PROXY="1", MUD_ADMIN_CODE="openseason", MUD_LEGACY_LOGIN="0")
    ws = connect("ws://127.0.0.1:5572/play/ws", additional_headers={"X-Forwarded-For": "203.0.113.7"})
    def say(line, secs=0.8):
        if line is not None: ws.send(line)
        got, end = b"", time.time() + secs
        while time.time() < end:
            try: got += ws.recv(timeout=0.1)
            except TimeoutError: pass
        return plain(got.decode(errors="replace"))
    say(None); say("newaccount"); say("keeper"); say("correcthorse", 2); out = say("correcthorse", 2)
    out = say("new"); out = say("boss wrong"); g.check("a wrong code is refused", "is kept for" in out, out)
    out = say("boss openseason"); g.check("the right code lets the name be taken", "is kept for" not in out and "taken" not in out, out)
    if g.failed: code = 1
sys.exit(code)
