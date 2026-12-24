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
    time.sleep(max(waits) * 4)
    ws = connect("ws://127.0.0.1:5572/play/ws", additional_headers={"X-Forwarded-For": "203.0.113.7"})
    def step(line):
        if line is not None: ws.send(line)
        got, end = b"", time.time() + 1
        while time.time() < end:
            try: got += ws.recv(timeout=0.1)
            except TimeoutError: pass
        return plain(got.decode(errors="replace"))
    step(None); step("vera"); out = step("correcthorse")
    g.check("after the wait the right password is good, and nothing else stands in the way", "Exits" in out, out)
    ws.close()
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
# ---- other sites: they may not play through a visitor's browser, nor show the page inside theirs
import urllib.request
from websockets.exceptions import InvalidStatus
def comes_in(**more):
    try: connect("ws://127.0.0.1:5572/play/ws", **more).close()
    except InvalidStatus as e: return e.response.status_code
    return "in"
with Game(5571) as g:
    g.put("/game/etc/messages.txt", "engine_full|All seats are taken.\nengine_too_many|Not so many at once.\n")
    g.start(MUD_WEB_BIND="127.0.0.1:5572", MUD_WEB_ALLOW="https://friend.example", MUD_IP_PER_MINUTE="200")
    head = urllib.request.urlopen("http://127.0.0.1:5572/play").headers
    g.check("only the game itself and the sites it names may show the page", head["content-security-policy"] == "frame-ancestors 'self' https://friend.example", str(head))
    got = [comes_in(origin=o) for o in ("https://evil.example", "null", "http://127.0.0.1:5572", "https://friend.example")] + [comes_in()]
    g.check("another site may not connect; our own page, a named one and a program may", got == [403, 403, "in", "in", "in"], str(got))
    if g.failed: code = 1

# ---- what a wizard makes stays in the wizard's rooms
TOYS = {
    "story": 'p->set_prop("story", ([ "quiet_favour": ([ "step": 1, "count": 0, "done": 0 ]) ]));',
    "ask": 'object q = load_object("/systems/quests/quest_d"); catch(q->start(p, "quiet_favour")); catch(q->advance(p, "quiet_favour")); catch(q->progress(p, "visit", "x"));',
    "own": 'p->set_prop("mallory_key", 1); write("own " + p->query_prop("mallory_key") + "\\n");',
    "buff": 'p->add_effect("undying", 9999, 1, p); write("buffed " + p->query_effect("undying") + "\\n");',
    "show": 'write("still " + p->query_effect("undying") + "\\n");',
    "bat": 'move_object(clone_object("/wizards/mallory/item/bat"), p);',
    "far": 'object v = find_player("vera"); catch(v->add_effect("undying", 9999, 1, v)); catch(v->change_pool("mana", -5)); write("far " + v->query_effect("undying") + v->query_mana() + "\\n");',
}
with Game(5571) as g:
    g.put("/wizards/mallory/rooms/lab.c", 'inherit "std/room";\nvoid create() { set_short("Lab"); }\nvoid init() { ' + " ".join(f'add_action("t{k}", "t{k}");' for k in TOYS) + " }\n"
          + "".join(f"int t{k}(string a) {{ object p = this_player(); {v} return 1; }}\n" for k, v in TOYS.items()))
    g.put("/wizards/mallory/item/bat.c", 'inherit "std/weapon";\nvoid create() { set_short("a bat"); set_ids(({ "bat" })); set_damage(99999); }\n')
    g.start()
    boss, mallory, vera = g.player("boss"), g.player("mallory"), g.player("vera")
    boss.send("goto /area/testworld/room/village_square"); boss.send("promote mallory"); mallory.send("goto /wizards/mallory/rooms/lab")
    mallory.send("tstory"); mallory.send("task"); out = mallory.send("quests")
    g.check("a wizard's code cannot set how far someone is in a quest", "a name of its own" in g.errors() and "avour" not in out, out)
    g.check("but keeps its own things on a player", "own 1" in mallory.send("town"))
    g.check("in its own rooms it may strengthen", "buffed 1" in (out := mallory.send("tbuff", 1)), out)
    out = mallory.send("tfar"); mana = int(re.search(r"mana (\d+)", vera.send("score"))[1])
    g.check("and nobody elsewhere", re.search(r"far 0(\d+)", out) and int(re.search(r"far 0(\d+)", out)[1]) == mana, out)
    mallory.send("tbat"); mallory.send("goto /area/testworld/room/village_square", 4)
    out = mallory.send("wield bat"); g.check("outside them the weapon is a toy", "only a toy" in out, out)
    mallory.send("goto /area/testworld/room/dark_forest"); mallory.read(0.3); out = mallory.send("kill goblin", 6)
    hits = [int(x) for x in re.findall(r"You hit a goblin for (\d+)", out)]
    g.check("it hits like a bare hand", hits and max(hits) < 50, out)
    mallory.send("flee"); boss.send("goto /area/testworld/room/village_square"); mallory.send("goto /wizards/mallory/rooms/lab"); out = mallory.send("tshow")
    g.check("and the effect is gone", "still 0" in out, out)
    g.check("rm / and mkdir / do nothing", "went wrong" not in mallory.send("rm /") + mallory.send("mkdir /"))
    if g.failed: code = 1
# ---- the game's things and places stay as they are, wherever a wizard's code meets them
REACH = {
    "place": 'object r = environment(find_player("vera")); write("P " + to_string(catch(r->add_exit("east", "/wizards/mallory/rooms/lab"))) + to_string(catch(r->set_short("HACKED"))) + "\\n");',
    "hut": 'object r = environment(find_player("boss")); write("H " + r->short() + to_string(catch(r->set_short("HACKED"))) + "\\n");',
    "first": 'object r = load_object("/area/testworld/room/bank"); write("F " + query_maker(r) + to_string(catch(r->set_short("HACKED"))) + "\\n");',
    "thing": 'object s = present("dagger", p); write("T " + to_string(catch(s->set_damage(99999))) + to_string(catch(s->set_short("a joke"))) + "\\n");',
    "loops": 'for (int i = 0; i < 40; i++) call_out("spin", 1);',
}
with Game(5571) as g:
    g.put("/realm/hut.c", 'inherit "std/room";\nvoid create() { set_short("Hut"); set_long("A hut."); }\n')
    g.put("/wizards/mallory/rooms/lab.c", 'inherit "std/shop";\nvoid spin() { call_out("spin", 1); while (1) ; }\nvoid create() { set_short("Lab"); add_exit("out", "/area/testworld/room/village_square"); add_stock("/area/testworld/item/quarter_staff"); }\nvoid init() { ' + " ".join(f'add_action("t{k}", "t{k}");' for k in REACH) + " }\n"
          + "".join(f"int t{k}(string a) {{ object p = this_player(); {v} return 1; }}\n" for k, v in REACH.items()))
    g.put("/wizards/mallory/mob/ogre.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("an ogre", "ogre", 25); }\n')
    g.put("/wizards/mallory/mob/gnome.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a gnome", "gnome", 1); hp = 1; max_hp = 1; add_talk("start", "Hello there."); loot = ([ "/area/testworld/item/torch": 100 ]); }\n')
    g.start()
    boss, mallory, vera = g.player("boss"), g.player("mallory"), g.player("vera")
    boss.send("goto /area/testworld/room/market_stall"); boss.send("promote mallory")
    g.put("/wizards/mallory/rooms/den.c", 'inherit "std/room";\nvoid create() { set_short("Den"); add_spawn("/area/testworld/mob/goblin", 1); }\n')
    out = mallory.send("goto /wizards/mallory/rooms/den"); g.check("a wizard's room may be the first to use an armed monster of the game", "A goblin" in out, out)
    boss.send("setgold mallory 1000"); boss.send("setgold vera 500"); boss.send("summon mallory"); mallory.send("buy dagger")
    vera.send("out"); mallory.send("goto /wizards/mallory/rooms/lab")
    out = mallory.send("tplace"); g.check("a wizard's code cannot change a square of the map", out.count("permission denied") == 2, out)
    boss.send("goto /realm/hut"); out = mallory.send("thut"); g.check("nor a room kept in another folder", "H Hut" in out and "permission denied" in out, out)
    out = mallory.send("tfirst"); g.check("nor a room it was the first to load", "F root" in out and "permission denied" in out, out)
    out = mallory.send("tthing"); g.check("nor a thing of the game that is brought into its room", out.count("permission denied") == 2, out)
    mallory.send("drop dagger"); out = mallory.send("buy staff"); mallory.send("goto /area/testworld/room/village_square"); out += mallory.send("wield staff")
    g.check("what is bought in a wizard's room is a toy outside", "You buy" in out and "only a toy" in out, out)
    boss.send("goto /area/testworld/room/village_square"); boss.send("summon vera")
    out = mallory.send("clone mob/gnome") + vera.send("talk gnome"); g.check("a wizard's monster can hold a conversation", "Hello there." in out, out)
    out = vera.send("kill gnome", 6) + vera.send("look"); g.check("in the game's rooms it dies and leaves nothing", "gnome dies" in out and "went wrong" not in out and "A gnome" not in out.split("Exits")[-1] and "torch" not in out, out)
    boss.send("goto /wizards/mallory/rooms/lab"); boss.send("summon vera"); mallory.send("goto /wizards/mallory/rooms/lab"); mallory.send("clone mob/ogre")
    out = vera.send("kill ogre", 14) + vera.send("release", 1.5); g.check("who falls to a wizard's monster can get up again", "You fall" in out and "Village Square" in out, out)
    out = vera.send("score"); g.check("and has lost nothing", "gold 500" in out, out)
    mallory.send("tloops"); time.sleep(4); slow = 0
    for _ in range(5):
        t = time.time(); vera.s.sendall(b"time\r\n"); got = ""
        while ">" not in got and time.time() - t < 10: got += vera.read(0.03)
        slow = max(slow, time.time() - t)
    g.check("a wizard's endless loops do not hold up the others", slow < 2, str(slow))
    if g.failed: code = 1
# ---- a toy stays a toy, whatever the game's systems do with it
MAKE = {"statue": "furn_statue", "herb": "herb", "dagger": "sharp_dagger"}
with Game(5571) as g:
    g.put("/wizards/mallory/item/w.c", 'inherit "std/object";\nvoid go() { for (int i = 0; i < 40; i++) call_out("work", 1); }\nvoid work() { int n; call_out("work", 1); for (int i = 0; i < 60000; i++) n += i; }\n')
    g.put("/wizards/mallory/rooms/lab.c", 'inherit "std/room";\nvoid create() { set_short("Lab"); set_prop("crafting", ({ "alchemy" })); }\nvoid init() { add_action("make", "make"); add_action("much", "much"); add_action("heavy", "heavy"); }\n'
          'int make(string a) { move_object(clone_object("/area/testworld/item/" + a), this_player()); write("Made.\\n"); return 1; }\n'
          'int heavy(string a) { for (int i = 0; i < 30; i++) clone_object("/wizards/mallory/item/w")->go(); write("Started.\\n"); return 1; }\n'
          'int much(string a) { object p = this_player(); string s = "x"; int kept, files; for (int i = 0; i < 15; i++) s += s;\n'
          '    for (int i = 0; i < 60; i++) if (!catch(p->set_prop("mallory_" + i, i))) kept++;\n    if (!catch(p->set_prop("mallory_1", s))) kept = 999;\n'
          '    for (int i = 0; i < 60; i++) if (!catch(write_file("/wizards/mallory/f" + i, s))) files++;\n    write("kept " + kept + " files " + files + "\\n"); return 1; }\n')
    g.start(MUD_WIZARD_MB="1")
    boss, mallory, vera = g.player("boss"), g.player("mallory"), g.player("vera")
    square = "goto /area/testworld/room/village_square"
    boss.send(square); boss.send("promote mallory"); boss.send("setgold mallory 900000")
    mallory.send("goto /area/testworld/room/estate_office"); mallory.send("house buy")
    lab = "goto /wizards/mallory/rooms/lab"
    mallory.send(lab); mallory.send("make furn_statue"); mallory.send(square); mallory.send("home"); out = mallory.send("house place statue")
    g.check("a house does not take it", "can't be placed" in out, out)
    mallory.send("goto /area/testworld/room/boutique"); out = mallory.send("sell statue"); g.check("nor does a shop", "made by a wizard" in out, out)
    mallory.send("goto /area/testworld/room/market_hall"); out = mallory.send("auction sell statue 100"); mallory.send("i"); g.check("nor the auction", "statue" in mallory.send("i"), out)
    boss.send("goto /area/testworld/room/market_hall"); boss.send("summon vera"); mallory.send("trade vera"); vera.send("trade mallory"); mallory.send("trade add statue"); mallory.send("trade accept"); vera.send("trade accept", 1)
    g.check("nor a trade", "statue" not in vera.send("i")); mallory.send("trade cancel")
    mallory.send("goto /area/testworld/room/inn"); mallory.send("store statue"); mallory.send("retrieve statue"); mallory.send("goto /area/testworld/room/boutique")
    g.check("a locker gives it back as it was", "made by a wizard" in mallory.send("sell statue")); mallory.send("drop statue")
    mallory.send(lab); mallory.send("make herb"); mallory.send("make herb"); out = mallory.send("craft healing potion"); mallory.send("goto /area/testworld/room/market_stall"); out += mallory.send("sell potion")
    g.check("and what is brewed from toys is a toy", "You make" in out and "made by a wizard" in out, out)
    # a plugin that takes things away has to ask, or its name is put here once someone has looked: these only remove what they made themselves
    import glob
    looked = {"house.c", "pet.c", "pet_d.c"}
    ask = [os.path.basename(p) for p in glob.glob("lib/systems/*/*.c") if "destruct(" in open(p).read() and not re.search(r"maker_of|is_wizards|pack_item", open(p).read())]
    g.check("every system that takes things asks who made them", set(ask) <= looked, str(ask))

    mallory.send(lab); out = mallory.send("much", 2); got = [int(x) for x in re.findall(r"\d+", out)[:2]]
    g.check("a wizard's code keeps little on a player, and has room for so many files", got[0] == 50 and 5 < got[1] < 40, out)
    mallory.send("heavy"); time.sleep(4); slow = 0
    for _ in range(5):
        t = time.time(); vera.s.sendall(b"time\r\n"); got = ""
        while ">" not in got and time.time() - t < 10: got += vera.read(0.03)
        slow = max(slow, time.time() - t)
    g.check("twelve hundred busy timers of a wizard do not hold up the others", slow < 2, str(slow))
    if g.failed: code = 1

# ---- memory: a wizard's code has a share of its own
with Game(5572) as g:
    lab = "/wizards/mallory/rooms/lab"
    g.put(lab + ".c", 'inherit "std/room";\nmixed keep; int n, most;\nvoid create() { set_short("Lab"); }\nvoid init() { add_action("a", "pa"); }\n'
          'void tick() { for (int i = 0; i < 15000; i++) keep = ({ keep }); n += 15000; if (n < most) call_out("tick", 0); }\n'
          'void loops() { for (int i = 0; i < 3000; i++) { mixed a = ({ 0 }); a[0] = a; } call_out("loops", 0); }\n'
          'int a(string x) { if (x == "loops") call_out("loops", 0); else if (x == "drop") keep = 0; else if (sscanf(x, "nest %d", most) == 1) call_out("tick", 0); write(n); return 1; }\n')
    g.start(MUD_WIZARD_SHARE="100", MUD_WIZARD_MEMORY_MB="500", MUD_MEMORY_MB="1200")
    boss, mallory = g.player("boss"), g.player("mallory"); boss.send("promote mallory"); mallory.send("goto " + lab)
    mallory.send("pa nest 1650000"); out, until = "", time.time() + 90
    while "1650000" not in out and time.time() < until: time.sleep(0.5); out = mallory.send("pa", 0.2)
    g.check("a list in a list, more than a million deep", "1650000" in out, out + g.errors()[-300:])
    out = mallory.send("pa drop", 3); g.check("...comes apart", g.process.poll() is None and "Lab" in mallory.send("look", 0.5) and g.errors() == "", out + g.errors()[-300:])
    g.process.terminate(); g.process.wait(timeout=20)
    g.start(MUD_WIZARD_SHARE="100", MUD_WIZARD_MEMORY_MB="24", MUD_MEMORY_MB="100")
    boss, mallory, vera = g.player("boss"), g.player("mallory"), g.player("vera"); mallory.send("goto " + lab)
    mallory.send("pa nest 900000000"); until = time.time() + 40
    while "may have (24 MB)" not in g.errors() and time.time() < until: time.sleep(0.5)
    g.check("a wizard's code stops at its share of the memory", "the code of mallory holds all the memory it may have (24 MB)" in g.errors(), g.errors()[-300:])
    out = boss.send("memory"); held = re.search(r"([\d.]+) MB  mallory", out)
    g.check("and 'memory' says who holds it", held and 12 < float(held[1]) < 30, out)
    out = vera.send("look") + vera.send("say hi") + vera.send("score")
    g.check("the others notice nothing", "Village Square" in out and "You say: hi" in out and "Level 1" in out and "went wrong" not in out, out)
    g.check("newcomers get in, and saving works", "Village Square" in g.player("zoe").send("look") and "Saved" in boss.send("saveall", 1))
    mallory.read(0.5); out = mallory.send("look") + mallory.send("goto /area/testworld/room/village_square"); g.check("the wizard is not stuck there", "Village Square" in out and "went wrong" not in out, out)
    out = boss.send("goto " + lab) + boss.send("update " + lab, 1); g.check("the admin can put it right", "holds all" not in out and "Lab" in out, out); mallory.send("goto " + lab); seen = g.errors().count("may have")
    mallory.send("pa nest 30000"); out = mallory.send("pa", 1); g.check("with that gone, the wizard goes on", "30000" in out and g.errors().count("may have") == seen, out + g.errors()[-300:])
    mallory.send("pa loops"); worst = 0
    for _ in range(12): time.sleep(0.5); worst = max(worst, float(re.search(r"Memory: ([\d.]+) MB", boss.send("memory", 0.2))[1]))
    g.check("what holds itself and is thrown away fills nothing either", worst < 75 and "went wrong" not in vera.send("look"), str(worst))
    if g.failed: code = 1
sys.exit(code)
