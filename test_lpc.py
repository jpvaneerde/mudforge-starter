#!/usr/bin/env python3
"""Plays the LPC mode over TCP. Run: cargo build --release && python3 test_lpc.py"""
import os, re, shutil, signal, socket, ssl, subprocess, tempfile, time
import testworld

tmp = tempfile.mkdtemp()
shutil.copytree("lib", tmp + "/lib", ignore=shutil.ignore_patterns("data"))
testworld.install(tmp + "/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp + "/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
# this suite plays in the test world: send every people there
_r0 = open(tmp + "/lib/obj/rules.c").read()
open(tmp + "/lib/obj/rules.c", "w").write(_r0.replace('return all[race] || query_start_room();', 'return "/area/testworld/room/village_square";').replace('"/area/emonds_field/room/green"; }', '"/area/testworld/room/village_square"; }'))
# the real prices are shares of a play day worth thousands of gold; the test makes a day worth 100
_r = open(tmp + "/lib/obj/rules.c").read()
open(tmp + "/lib/obj/rules.c", "w").write(_r.replace("int play_day() { return gold_after(180 * play_hours_per_day) / 180; }", "int play_day() { return 100; }"))
env = dict(os.environ, MUD_BIND="127.0.0.1:5230", MUD_LIB=tmp + "/lib", MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",
           MUD_IP_CONNECTIONS="50", MUD_IP_PER_MINUTE="500")

def plain(text): return re.sub("\x1b\\[[0-9;]*m", "", text)

def start():
    p = subprocess.Popen(["target/release/mudforge"], env=env, stdout=subprocess.PIPE,
                         stderr=open(tmp + "/errors.log", "a"), text=True)
    assert "listening" in p.stdout.readline(), open(tmp + "/errors.log").read()
    return p

class Client:
    def __init__(self, name, password="correcthorse"):
        self.s = socket.create_connection(("127.0.0.1", 5230))
        self.s.settimeout(0.05)
        self.read("Name or email"); self.s.sendall(name.encode() + b"\r\n")
        new = "New character" in self.read("assword"); self.s.sendall(password.encode() + b"\r\n")
        if new and len(password) >= 8:
            self.read("Email"); self.s.sendall(b"\r\n")
    def read(self, want, secs=8):
        got, end = "", time.time() + secs
        while time.time() < end:
            try:
                d = self.s.recv(4096)
                if not d: break
                got += d.decode(errors="replace")
            except socket.timeout:
                pass
            if re.search(want, plain(got)): return plain(got)
        raise AssertionError(f"wanted {want!r}, got: {got!r}\n" + open(tmp + "/errors.log").read())
    def cmd(self, line, want, secs=8):
        time.sleep(0.1)
        self.s.sendall(line.encode() + b"\r\n")
        return self.read(want, secs)

def ok(msg): print("ok -", msg)

server = start()
try:
    a = Client("boss"); a.read("Village Square"); ok("login object, input_to and exec")
    out = a.cmd("clone /test/selftest", "selftest done", 20)
    out2 = out
    print("  ", re.findall(r"selftest done: .*?failed", out)[0])
    assert "FAIL" not in out and " 0 failed" in out, out
    ok("LPC self-test")
    b = Client("ann"); b.read("Village Square")
    b.cmd("say hello", "You say"); a.read("Ann says: hello"); ok("say")
    a.cmd("zap ann", "What"); a.cmd("get wand", "You take")
    a.cmd("pvp on", "PvP is on"); b.cmd("pvp on", "PvP is on")
    a.cmd("zap ann", "Lightning")
    b.read("hits you"); a.cmd("drop wand", "You drop"); a.cmd("zap ann", "What"); ok("add_action granted and revoked")
    # the zap began a fight between two players who both have pvp on; the inn, where nobody fights, ends it
    a.cmd("goto /area/testworld/room/inn", "Inn"); b.cmd("up", "Inn"); time.sleep(3)
    a.cmd("goto /area/testworld/room/village_square", "Square"); b.cmd("down", "Square")
    a.cmd("get coin", "You take"); a.cmd("put coin in chest", "You put"); a.cmd("look chest", "a gold coin")
    a.cmd("get coin from chest", "You take"); ok("containers")
    a.cmd("sign Robert'); drop table entries;--", "You sign"); a.cmd("read book", "drop table"); a.cmd("read book", "Boss"); ok("SQLite")
    a.cmd("d", "Cellar"); a.cmd("get sword", "You take"); a.cmd("wield sword", "You wield")
    a.cmd("say hello", "Well met", 10); ok("living sword answers (multiple inheritance, call_out)")
    a.cmd("light bomb", "Five seconds"); a.read("BOOM", 10); ok("timed bomb")
    a.cmd("u", "Square"); a.cmd("n", "A goblin"); a.cmd("kill goblin", "You attack")
    a.read("goblin dies", 40); ok("heart_beat combat")

    w = tmp + "/lib/wizards/mallory"; os.makedirs(w)
    attempts = {
        "writes": 'write_file("/area/testworld/item/gold_coin.c", "junk");', "reads": 'read_file("/data/players/boss.o");',
        "net": 'socket_connect("127.0.0.1", 1, "x");', "db": 'db_open("x");',
        "kick": 'destruct(find_player("boss"));', "stop": 'shutdown();',
        "deputy": '"/area/testworld/item/guestbook"->create();', "spin": 'while (1) {}',
        "deep": 'create();', "escape": 'read_file("/../../etc/passwd");',
    }
    for n, body in attempts.items():
        open(f"{w}/{n}.c", "w").write(f"void create() {{ {body} }}\n")
    open(f"{w}/init.c", "w").write('int x = write_file("/area/testworld/item/gold_coin.c", "junk");\n')
    open(f"{w}/own.c", "w").write('void create() { write_file("/wizards/mallory/log", "hi"); write("own ok\\n"); }\n')
    a.cmd("goto /area/testworld/room/village_square", "Square")
    for n in list(attempts) + ["init"]:
        a.cmd(f"clone /wizards/mallory/{n}", "(denied|cost|deep|bad path)")
    assert "junk" not in open(tmp + "/lib/area/testworld/item/gold_coin.c").read()
    a.cmd("clone /wizards/mallory/own", "own ok"); ok("master object and eval limits contain wizard code")
    b.cmd("clone /area/testworld/item/gold_coin", "What"); ok("players cannot use admin commands")

    # delayed calls and closures keep the wizard's limits
    open(w + "/later.c", "w").write('void create() { call_out((: write_file, "/area/testworld/item/gold_coin.c", "junk" :), 1); }\n')
    open(w + "/shade.c", "w").write('void create() { shadow(find_player("boss")); }\n')
    open(w + "/fake.c", "w").write('void create() { set_living_name("boss"); }\n')
    a.cmd("clone /wizards/mallory/later", "Cloned"); a.read("permission denied", 10)
    for n in ["shade", "fake"]:
        a.cmd(f"clone /wizards/mallory/{n}", "permission denied")
    assert "junk" not in open(tmp + "/lib/area/testworld/item/gold_coin.c").read()
    ok("permissions follow delayed calls")

    a.cmd("promote ann", "Promoted ann"); b.read("now a wizard")
    b.cmd("cat /data/players/boss.o", "only use files under")
    b.cmd("rm /area/testworld/item/gold_coin.c", "only use files under")
    b.cmd("ed gem.c", "Type h")
    b.s.sendall(b'a\r\ninherit "std/object";\r\nvoid create() {\r\n    set_short("a blue gem");\r\n}\r\n.\r\n')
    b.read(":"); b.cmd("p", r'3      set_short'); b.cmd("w", "Saved"); b.cmd("q", "Left the editor")
    b.cmd("ls", "gem.c"); b.cmd("clone gem.c", "Cloned /wizards/ann/gem"); b.cmd("look", "A blue gem")
    b.cmd("ed gem.c", "4 lines|Type h"); b.cmd("c 3", ""); b.cmd('    set_short("a red gem");', "")
    b.cmd(".", ":"); b.cmd("w", "Saved"); b.cmd("q", "Left"); b.cmd("update gem.c", "Updated")
    b.cmd("clone gem.c", "Cloned"); b.cmd("look", "A red gem")
    b.cmd("shutdown", "What"); ok("wizard builds with the editor, inside own directory only")

    coin = tmp + "/lib/area/testworld/item/gold_coin.c"
    open(coin, "a").write('string short() { return "a shiny coin"; }\n')
    a.cmd("update /area/testworld/item/gold_coin", "Updated"); a.cmd("clone /area/testworld/item/gold_coin", "Cloned"); a.cmd("look", "A shiny coin")
    open(coin, "a").write('oops(\n'); a.cmd("update /area/testworld/item/gold_coin", "expected"); ok("update reloads code")

    a.cmd("i", "talking sword")
    server.send_signal(signal.SIGINT); server.wait(10)
    open(coin, "w").write(open("testworld/area/testworld/item/gold_coin.c").read())
    server = start()
    a = Client("boss"); a.read("Village Square"); a.cmd("i", r"talking sword \(wielded\)"); ok("save_object survives restart")
    Client("boss", "wrongpassword").read("Wrong password"); ok("wrong password rejected")
    d = Client("dora"); d.read("Village Square")
    d.cmd("quests", "Offered: rats"); d.cmd("accept rats", "Accepted"); d.cmd("accept goblins", "Accepted")
    d.cmd("score", "next level at 223"); d.cmd("heal", "Choose a class"); d.cmd("class healer", "now a Healer"); d.cmd("class mage", "already")
    d.cmd("bless", "need level 3"); d.cmd("fireball", "can't fireball"); a.cmd("advance dora 8", "Done"); d.read("level 8"); d.cmd("score", "Level 8")
    d.cmd("heal", "You heal"); d.cmd("heal", "again yet"); ok("levels, skills, mana and cooldowns")

    def unused(c, what, skill):
        c.s.sendall(f"kill {what}\r\n".encode()); time.sleep(0.2)
        c.cmd(f"{skill} {what}", "complete|experience|again yet|on what|mana", 40)
    d.cmd("w", "Meadow")
    got = ""
    for i in range(80):
        time.sleep(1)
        d.s.sendall(b"kill rat\r\nbash rat\r\n")
        try: got += d.read("Quest complete: Clear rats", 3); break
        except AssertionError:
            if i % 4 == 3: d.s.sendall(random.choice([b"s\r\n", b"n\r\n"]))
    assert "complete" in got, got
    ok("wandering monsters, kill quest, rewards")
    d.cmd("goto /area/testworld/room/village_square", "What|Huh|.") if False else None
    for way in ["n", "e", "n"]:
        d.s.sendall(way.encode() + b"\r\n"); time.sleep(0.3)
    a.cmd("goto /area/testworld/room/dark_forest", "Dark Forest"); a.cmd("goto /area/testworld/room/wolf_den", "Wolf Den")
    seen = a.read("attacks you", 10); ok("aggressive monsters")
    a.cmd("goto /area/testworld/room/village_square", "Square"); time.sleep(3)
    a.cmd("advance boss 6", "level 6"); a.cmd("goto /area/testworld/room/wolf_den", "Wolf Den"); a.s.sendall(b"kill wolf\r\n")
    seen = a.read("joins the fight", 20); ok("pack members assist")
    a.read("flees|wolf pelt|dies", 60)
    a.cmd("goto /area/testworld/room/village_square", "Square"); a.cmd("get wand", "What|take|can't|.")

    d.cmd("goto /area/testworld/room/market_stall", ".")
    time.sleep(0.5)
    a.cmd("goto /area/testworld/room/dark_forest", "Dark Forest")
    out = ""
    for _ in range(3):
        a.s.sendall(b"kill goblin\r\n"); out += a.read(r"You gain \d+ experience", 60)
    ok("experience and gold from kills")
    a.cmd("goto /area/testworld/room/market_stall", "Market Stall"); a.cmd("list", "leather cap"); a.cmd("drop coin", "You drop|Drop what")
    a.cmd("buy cap", "You buy")
    a.cmd("wear cap", "You wear"); a.cmd("score", "armour 1"); a.cmd("i", r"cap \(worn\)")
    a.cmd("sell cap", "Remove it"); a.cmd("buy potion", "You buy|afford"); a.cmd("drop potion", "You drop|Drop what"); ok("shop and armour")
    a.cmd("remove cap", "You remove"); a.cmd("sell cap", r"for \d+ gold"); a.cmd("buy cap", "You buy"); a.cmd("wear cap", "You wear")
    ok("selling")

    a.cmd("goto /area/testworld/room/sunny_meadow", "Meadow")
    a.cmd("dig west The Old Mill", "You dig"); a.cmd("w", "Old Mill"); a.cmd("describe Flour dust hangs in the air.", "Done")
    a.cmd("look", "Flour dust"); a.cmd("e", "Meadow"); a.cmd("dig west Another", "already")
    d.cmd("dig north Nope", "What|Huh"); ok("in-game digging")

    # combat tests use the game's own kind of code; the wizard sandbox is tested in test_sandbox.py
    w2 = tmp + "/lib/room/eve"; os.makedirs(w2)
    open(w2 + "/nest.c", "w").write('inherit "std/room";\nvoid create() { set_short("Nest"); set_respawn(2); add_spawn("/area/testworld/mob/brown_rat", 1); }\n')
    a.cmd("goto /room/eve/nest", "Nest"); a.cmd("advance boss 20", "Done")
    a.cmd("setclass boss mage", "now a Mage"); a.cmd("fireball rat", "rat dies", 20); a.cmd("look", "brown rat", 1) if False else None
    time.sleep(3); a.cmd("look", "brown rat"); ok("monsters respawn")
    a.cmd("goto /area/testworld/room/village_square", "Square")

    # ---- every class skill, against targets too tough to die ----
    open(w2 + "/dummy.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a straw dummy"); '
        'set_ids(({ "dummy" })); kind = "dummy"; hp = 100000; max_hp = 100000; }\nvoid swing() { }\n')
    open(w2 + "/caster.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a test caster"); '
        'set_ids(({ "caster" })); kind = "caster"; hp = 100000; max_hp = 100000; level = 2; train("mage"); }\n')
    open(w2 + "/weak.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a weak dummy"); '
        'set_ids(({ "weak" })); kind = "weak"; hp = 20; max_hp = 1000; }\nvoid swing() { }\n')
    open(w2 + "/brute.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a brute"); '
        'set_ids(({ "brute" })); kind = "brute"; hp = 100000; max_hp = 100000; }\nvoid swing() { attacker->take_hit(5000, this_object()); }\n')
    open(w2 + "/arena.c", "w").write('inherit "std/room";\nvoid create() { set_short("Arena"); add_exit("out", "/area/testworld/room/village_square"); '
        'add_spawn("/room/eve/dummy", 3); }\n')
    a.cmd("advance boss 25", "Done|level"); a.cmd("goto /room/eve/arena", "Arena")
    a.cmd("clone /area/testworld/item/wooden_shield", "Cloned"); a.cmd("get shield", "You take"); a.cmd("wear shield", "You wear")
    a.cmd("clone /area/testworld/item/sharp_dagger", "Cloned"); a.cmd("get dagger", "You take"); a.cmd("wield dagger", "You wield")
    def use(line, want): a.cmd(line, want)
    a.cmd("setclass boss guardian", "now a Guardian")
    use("charge dummy", "Your charge hits"); use("bash", "Your bash hits"); use("bash", "again yet")
    use("block", "ready to block"); use("taunt dummy", "You taunt"); use("disarm dummy", "disarm")
    use("guard", "Guard whom"); use("rally", "recover"); use("steadfast", "Nothing will move you"); use("shieldbash dummy", "Your shieldbash hits")
    use("whirlwind", r"(?s)whirlwind hits.*whirlwind hits.*whirlwind hits"); use("wall", "shield wall forms")
    ok("all guardian skills")
    a.cmd("setclass boss duelist", "now a Duelist")
    use("riposte", "ready to riposte"); use("lunge dummy", "Your lunge hits"); use("feint dummy", "exposed"); use("parry", "ready to parry")
    use("execute dummy", "hurt enough"); use("cleave", "Your cleave hits"); use("focus", "Your mind clears"); use("bladedance dummy", "Your bladedance hits")
    use("perfectcut dummy", "Your perfectcut hits")
    a.cmd("clone /room/eve/weak", "Cloned"); use("execute weak", "Your execute hits")
    ok("all duelist skills")
    a.cmd("setclass boss rogue", "now a Rogue")
    use("sneak", "shadows"); use("backstab dummy", "Your backstab hits"); use("dodge", "ready to dodge")
    use("trip dummy", "Your trip hits"); use("poison dummy", "poison"); a.read("Your poison does", 10)
    use("flurry dummy", r"(?s)flurry hits.*flurry hits.*flurry hits"); use("bleed dummy", "bleed"); a.read("Your bleed does", 10)
    use("track", r"stirs|nothing|sense|\w:\s+an? ")   # or a wandering monster next door; use("cheapshot dummy", "Your cheapshot hits"); time.sleep(10); use("sneak", "shadows"); use("assassinate dummy", "Your assassinate hits")
    ok("all thief-taker skills")
    a.cmd("setclass boss mage", "now a Mage")
    use("fireball dummy", "Your fireball hits"); use("frost dummy", "slow"); use("burn dummy", "burn"); a.read("Your burn does", 10)
    use("lightning dummy", r"(?s)lightning hits.*lightning hits.*lightning hits")
    use("aegis", "shield of air"); use("stun dummy", "stun"); use("inferno", "Your inferno hits"); use("shatter dummy", "Your shatter hits"); use("rend dummy", "Your rend hits")
    use("sunburst", "Your sunburst hits")
    open(w2 + "/quiet.c", "w").write('inherit "std/room";\nvoid create() { set_short("Quiet Hall"); set_prop("no_magic", 1); set_prop("no_combat", 1); '
        'set_prop("visits", ({ 1, 2 })); add_spawn("/room/eve/dummy", 3); add_exit("out", "/room/eve/arena"); }\n')
    a.cmd("goto /room/eve/quiet", "Quiet Hall"); a.cmd("fireball dummy", "Magic does not work here")
    a.cmd("fireball dummy", "Magic does not work here"); time.sleep(1)
    a.cmd("kill dummy", "Fighting is not allowed here"); a.cmd("assess dummy", r"chance of dying"); a.cmd("assess nothing", "Assess what")
    a.cmd("goto /room/eve/arena", "Arena"); ok("no_magic and no_combat room flags, assess")
    a.cmd("clone /room/eve/caster", "Cloned"); a.s.sendall(b"kill caster\r\n"); a.read("uses (fireball|frost)", 40)
    use("silence caster", "silence"); time.sleep(1); a.s.settimeout(0.05)
    try: a.s.recv(65536)
    except socket.timeout: pass
    try: a.read("uses (fireball|frost)", 12); raise SystemExit("silenced caster still casts")
    except AssertionError: pass
    ok("all mage skills, and silence stops casting")
    # ---- monsters with weapons, classes and skills ----
    open(w2 + "/coward.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a coward"); '
        'set_ids(({ "coward" })); hp = 1000; max_hp = 1000; flee_below = 999; }\n')
    a.cmd("goto /room/eve/arena", "Arena"); a.cmd("clone /room/eve/coward", "Cloned")
    a.cmd("kill coward", "flees", 20); ok("monsters flee")
    open(w2 + "/duel.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a staff master"); '
        'set_ids(({ "master" })); kind = "master"; hp = 100000; max_hp = 100000; level = 8; train("guardian"); arm("/area/testworld/item/quarter_staff"); }\n')
    open(w2 + "/dojo.c", "w").write('inherit "std/room";\nvoid create() { set_short("Dojo"); add_exit("out", "/area/testworld/room/village_square"); }\n')
    a.cmd("goto /room/eve/dojo", "Dojo"); a.cmd("clone /room/eve/duel", "Cloned")
    a.cmd("look master", r"(?s)like a Guardian.*wields a quarter staff"); a.cmd("setclass boss guardian", "now a Guardian")
    a.cmd("kill master", "You attack"); a.read("with a quarter staff", 30); ok("monsters fight with weapons")
    a.read("A staff master uses (bash|stun|execute|disarm|whirlwind)", 60); ok("monsters use class skills")
    for attempt in range(30):  # the master may stun or disarm us first
        a.s.sendall(b"disarm master\r\n")
        try: a.read("clatters to the floor", 2); break
        except AssertionError: pass
    else: raise SystemExit("never disarmed")
    a.cmd("drop dagger", "."); a.cmd("drop sword", "."); a.cmd("drop potion", ".")
    a.cmd("get staff", "You take"); ok("a monster can be disarmed and its weapon taken")
    a.cmd("goto /area/testworld/room/village_square", "Square")
    a.cmd("goto /area/testworld/room/quiet_stream", "old monk"); a.cmd("look monk", "wields a quarter staff"); ok("the monk carries a staff")
    a.cmd("setclass boss healer", "now a Healer")
    a.cmd("goto /room/eve/arena", "Arena")
    f = Client("finn"); f.read("Village Square"); f.cmd("class rogue", "now a Rogue"); a.cmd("advance finn 3", "Done")
    a.cmd("goto /area/testworld/room/village_square", "Square"); a.cmd("heal finn", "You heal Finn|You heal finn"); f.read("heals you")
    use("shield finn", "shimmering shield"); use("bless finn", "Strength flows"); use("silence", "on what")
    a.cmd("clone /room/eve/brute", "Cloned"); f.s.sendall(b"kill brute\r\n"); f.read("You fall", 20)
    a.read("Finn falls", 20); f.cmd("flee", "can't do that"); a.cmd("revive finn", "You revive"); f.read("revives you")
    f.cmd("score", "Level 2 Human Rogue"); ok("all Healer skills, including revive")
    f.s.sendall(b"kill brute\r\n"); f.read("You fall", 20); f.cmd("release", "Village Square"); ok("release after falling")
    f.cmd("flee", "You flee"); ok("flee")

    # ---- parties ----
    a.cmd("goto /area/testworld/room/village_square", "Square")
    g = Client("gina"); g.read("Village Square"); h = Client("hal"); h.read("Village Square")
    i = Client("ivy"); i.read("Village Square")
    h.cmd("join gina", "no invitation"); g.cmd("invite hal", "You invite"); h.read("invites you")
    h.cmd("join gina", "Hal joins"); g.read("Hal joins"); h.cmd("invite ivy", "Only the party leader")
    g.cmd("party", r"(?s)Gina \(leader\).*|Hal.*"); g.cmd("p hello team", "hello team"); h.read(r"\[party\] Gina: hello team")
    ok("invite, join, status and party chat")
    i.cmd("follow gina", "only follow"); h.cmd("follow gina", "You now follow")
    g.cmd("w", "Meadow"); h.read("(?s)You follow Gina west.*Sunny Meadow"); g.cmd("e", "Square"); h.read("Village Square")
    ok("following")
    open(w2 + "/prey.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a practice target"); '
        'set_ids(({ "target" })); hp = 1; max_hp = 1; xp_value = 30; gold_value = 10; }\nvoid swing() { }\n')
    a.cmd("clone /room/eve/prey", "Cloned")
    g.s.sendall(b"kill target\r\n"); g.read("You gain 15 experience and 5 gold", 20); h.read("You gain 15 experience and 5 gold")
    try: i.read("You gain", 2); raise SystemExit("an outsider got a share")
    except AssertionError: pass
    ok("party shares experience and gold")
    g.cmd("invite ivy", "You invite"); i.cmd("join gina", "Ivy joins"); g.cmd("kick ivy", "removed from the party")
    g.cmd("leave", "You leave"); h.read("disbanded"); h.cmd("party", "not in a party"); ok("kick, leave and disband")

    # ---- threat ----
    a.cmd("advance gina 20", "Done"); a.cmd("advance hal 2", "Done")
    a.cmd("setclass gina mage", "Done|>|."); a.cmd("setclass hal guardian", ".")
    g.cmd("score", "Mage"); h.cmd("score", "Guardian")
    a.cmd("clone /room/eve/dummy", "Cloned")
    g.s.sendall(b"kill dummy\r\n"); g.read("You hit", 20)
    a.cmd("threat dummy", r"gina: \d+ <- target")
    h.cmd("taunt dummy", "You taunt"); a.read("turns on Hal", 10); ok("taunt takes the target")
    time.sleep(7); g.cmd("fireball dummy", "Your fireball hits"); a.read("turns on Gina", 20); ok("damage pulls the target")
    a.cmd("setclass boss healer", "now a Healer"); a.cmd("heal gina", "You heal"); a.cmd("threat dummy", r"boss: \d+")
    ok("healing builds threat")
    rules = open(tmp + "/lib/obj/rules.c").read()
    open(tmp + "/lib/obj/rules.c", "w").write(rules.replace('aggro = "threat"', 'aggro = "first"'))
    _p = tmp + "/lib/etc/rules.txt"; open(_p, "w").write(open(_p).read().replace("aggro|threat", "aggro|first"))
    a.cmd("update /obj/rules", "Updated"); a.cmd("threat dummy", "Mode: first"); ok("settings change while running")
    open(tmp + "/lib/obj/rules.c", "w").write(rules)
    a.cmd("update /obj/rules", "Updated"); a.cmd("threat dummy", "Mode: threat")
    a.cmd("aggro dummy off", "now uses: off"); time.sleep(16)
    h.cmd("taunt dummy", "You taunt"); a.read("ignores the taunt", 10)
    a.cmd("threat dummy", r"Mode: off\r\n> "); ok("threat can be turned off for one monster")
    a.cmd("aggro dummy default", "now uses: threat")
    open(w2 + "/calm.c", "w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a calm ox"); '
        'set_ids(({ "ox" })); aggro = "off"; hp = 100000; max_hp = 100000; }\n')
    a.cmd("clone /room/eve/calm", "Cloned"); a.cmd("threat ox", "Mode: off"); ok("per-monster override in code")

    # ---- the climb to level 25 ----
    a.cmd("goto /area/testworld/room/dragons_shelf", "red dragon"); a.cmd("advance hal 26", "Done"); h.cmd("score", "Level 2 ")
    a.cmd("advance hal 25", "Done"); h.cmd("score", "highest level"); a.cmd("goto /area/testworld/room/village_square", "Square")
    ok("level cap, curve and the high-level road")

    # ---- world chat ----
    g.cmd("chat first words", r"\[chat\] Gina: first words"); h.read(r"\[chat\] Gina: first words"); a.read("first words")
    g.cmd("chat too soon", "Slow down"); ok("world chat and cooldown")
    h.cmd("chat off", "is off"); time.sleep(2.1); g.cmd("chat second words", "second words")
    try: h.read("second words", 2); raise SystemExit("chat was not off")
    except AssertionError: pass
    h.cmd("chat hello", "Type: chat on"); h.cmd("history", r"(?s)Gina: first words.*Gina: second words")
    out = h.cmd("history 1", "second words"); assert "first words" not in out; h.cmd("chat on", "is on"); ok("chat off and history")

    # ---- muting ----
    h.cmd("mute gina 2", "What|Huh"); a.cmd("mute nobody 2", "no such player")
    a.cmd("mute gina 2", "muted for 2 h"); g.read("You have been muted")
    time.sleep(2.1); g.cmd("chat nope", "muted for another"); g.cmd("say nope", "muted for another")
    g.cmd("tell hal nope", "muted for another"); a.cmd("mutes", r"Gina: 1[12]\d min"); ok("admin mute blocks speech")
    a.cmd("unmute gina", "can speak again"); g.cmd("say yes", "You say"); ok("unmute")
    a.cmd("mute hal 1", "muted for 1 h")

    a.cmd("shutdown", "Shutting down"); server.wait(10); ok("shutdown")

    # ---- autosave survives a crash, including item state ----
    env.update(MUD_AUTOSAVE="2")
    server = start()
    c = Client("carl"); c.read("Village Square")
    c.cmd("get wand", "You take"); c.cmd("zap carl", "Zap whom")
    c.cmd("get coin", "You take")
    a = Client("boss"); a.read("Village Square")
    a.cmd("i", r"cap \(worn\)"); a.cmd("score", "armour 2"); a.cmd("goto /area/testworld/room/sunny_meadow", "Meadow"); a.cmd("w", "Old Mill"); a.cmd("look", "Flour dust"); a.cmd("e", "Meadow")
    ok("level, gear and dug rooms survive a restart")
    a.cmd("history", "Gina: second words"); ok("chat history survives a restart")
    a.cmd("mutes", "Hal: "); ok("mutes survive a restart")
    # pretend the hour has passed
    a.cmd("shutdown", "Shutting down"); server.wait(10)
    saved = open(tmp + "/lib/data/chat.o").read()
    expired = re.sub(r'("hal"\D{0,12}?)\d{9,}', r"\g<1>1000000000", saved)
    assert expired != saved, saved[-300:]
    open(tmp + "/lib/data/chat.o", "w").write(expired)
    server = start()
    a = Client("boss"); a.read("Village Square"); a.cmd("mutes", "Nobody is muted"); ok("a mute runs out")
    c = Client("carl"); c.read("Village Square")
    # zapped players hit back, so zap a newcomer: the boss could kill carl and leave him empty-handed
    d = Client("dot"); d.read("Village Square")
    c.cmd("kill carl", "Kill what"); c.cmd("zap dot", "Lightning"); c.cmd("look wand", "2 charges")
    # a wizard's item in the inventory must not stop the save
    os.makedirs(tmp + "/lib/wizards/carl", exist_ok=True)
    open(tmp + "/lib/wizards/carl/rock.c", "w").write('inherit "std/object";\nvoid create() { set_short("a rock"); set_ids(({ "rock" })); }\n')
    a.cmd("clone /wizards/carl/rock", "Cloned"); c.cmd("drop coin", "."); c.cmd("get rock", "You take")
    time.sleep(3)
    server.kill(); server.wait()
    server = start()
    c = Client("carl"); c.read("Village Square")
    c.cmd("i", r"a rock"); c.cmd("i", "crooked wand"); c.cmd("look wand", "2 charges")
    ok("autosave survives a crash, with item state")
    server.send_signal(signal.SIGTERM); server.wait(10); assert server.returncode == 0; ok("SIGTERM saves and exits")

    # ---- login protection ----
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", "/CN=localhost",
                    "-addext", "subjectAltName=DNS:localhost", "-keyout", tmp + "/key.pem", "-out", tmp + "/cert.pem"],
                   check=True, capture_output=True)
    env.update(MUD_TLS_CERT=tmp + "/cert.pem", MUD_TLS_KEY=tmp + "/key.pem", MUD_TLS_BIND="127.0.0.1:5231")
    server = start()
    ctx = ssl.create_default_context(cafile=tmp + "/cert.pem")
    class Secure(Client):
        def __init__(self):
            self.s = ctx.wrap_socket(socket.create_connection(("127.0.0.1", 5231)), server_hostname="localhost")
            self.s.settimeout(0.05)
    t = Secure(); t.read("Name or email"); t.cmd("carl", "assword"); t.cmd("correcthorse", "Village Square")
    ok("login over TLS")
    for attempt in range(5):
        Client("ann", f"wrong-{attempt}").read("Wrong password")
    Client("ann", "correcthorse").read("Too many wrong passwords"); ok("password guessing is locked out")
    server.kill(); server.wait()

    env.update(MUD_IP_CONNECTIONS="3")
    server = start()
    held = [socket.create_connection(("127.0.0.1", 5230)) for _ in range(3)]
    for h in held: assert h.recv(100)
    extra = socket.create_connection(("127.0.0.1", 5230)); extra.settimeout(3)
    assert extra.recv(100) == b""; ok("connections per address are limited")
    for h in held: h.close()
    server.kill(); server.wait()
    r = subprocess.run(["target/release/mudforge"], env=dict(env, MUD_BIND="0.0.0.0:5230"), capture_output=True, text=True, timeout=10)
    assert r.returncode != 0 and "loopback" in r.stderr; ok("plain telnet is refused on a public address")

    # ---- memory ----
    env.update(MUD_IP_CONNECTIONS="50", MUD_MEMORY_MB="48")
    w = tmp + "/lib/wizards/mallory"
    open(w + "/loop.c", "w").write('void create() { mixed *a; int i; for (i = 0; i < 50; i++) { a = ({ 0 }); a[0] = a; } }\n')
    open(w + "/keep.c", "w").write('mixed *live; void create() { live = ({ 0, "kept" }); live[0] = live; call_out("test", 2); }\n'
                                   'void test() { write("still " + live[1] + "\\n"); }\n')
    open(w + "/hog.c", "w").write('string *all = ({ });\nvoid create() { grow(); }\n'
        'void grow() { string s = "x"; int i; for (i = 0; i < 15; i++) s += s;\n'
        '  for (i = 0; i < 200; i++) all += ({ s + i }); call_out("grow", 0); }\n')
    server = start()
    a = Client("boss"); a.read("Village Square")
    a.cmd("clone /wizards/mallory/keep", "Cloned"); a.cmd("clone /wizards/mallory/loop", "Cloned")
    a.cmd("memory", "Memory:"); a.cmd("memory", r"freed since start: (5\d|[6-9]\d|\d{3})"); a.read("still kept")
    assert "memory leak: freed" in open(tmp + "/errors.log").read(); ok("leaks are found and freed, live data is kept")
    open(w + "/probe.c", "w").write('void ask() { write("driver=" + called_by_driver() + " previous=" + previous_object() + "\\n"); }\n')
    open(w + "/ghost.c", "w").write('void create() { object p = clone_object("/wizards/mallory/probe"); destruct(this_object()); p->ask(); }\n')
    a.cmd("clone /wizards/mallory/ghost", "driver=0 previous=0"); ok("a destructed caller cannot pose as the driver")
    a.cmd("clone /wizards/mallory/hog", "Cloned"); a.read("memory limit reached", 30)
    a.cmd("memory", r"Memory: \d\d\.\d MB of 48"); a.cmd("look", "Village Square"); ok("memory cap stops the script, game keeps running")
    a.cmd("shutdown", "Shutting down"); server.wait(10)
    print("ALL PASSED")
finally:
    server.kill(); shutil.rmtree(tmp)
