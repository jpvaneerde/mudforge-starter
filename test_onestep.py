"""What one command saves is written in one step: a game that is killed at any moment has a thing once, not twice and not at all; also
when Redis hangs, and when the players' files cannot be written. And a wizard's code cannot fill the memory, or take
more than its time, by saving or by making texts; and another program that holds the database does not stop the game."""
import os, re, shutil, signal, socket, sqlite3, subprocess, sys, time
from testworld.play import Game, Player

P = "/area/testworld/"
HUB = '''inherit "std/room";
void create() { set_short("Hub"); set_long("A hall."); foreach (string what in ({ "inn", "bank", "auction" })) set_prop(what, 1); add_exit("east", "%sroom/inn"); }
int is_inn() { return 1; }
''' % P
code = 0
# what is typed, what is typed before it, and what there must be of the dagger and the gold afterwards, wherever they are
CASES = [("auction sell dagger 5", [], 1000), ("auction collect", ["auction sell dagger 5", "auction cancel 1"], None), ("give dagger to boss", [], 1000), ("deposit 700", [], 1000),
         ("store dagger", [], 1000), ("retrieve dagger", ["store dagger"], 1000)]


def back(g, name):
    """someone who has a character already"""
    p = Player.__new__(Player); p.s = socket.create_connection(("127.0.0.1", g.port)); p.s.settimeout(0.05)
    p.read(0.3); p.send(name, 0.3); p.send("correcthorse", 1); return p


def there(g):
    """how many daggers there are, and how much gold anna has with her and in the bank"""
    a, b = back(g, "anna"), back(g, "boss")
    seen = "".join(a.send(line, 0.2) for line in ("i", "locker", "auction mine")) + b.send("i", 0.2)
    gold = int(re.search(r"Gold (\d+)", seen)[1]) + int((re.findall(r"have (\d+) gold in the bank", a.send("balance", 0.2)) or ["0"])[0])
    return len(re.findall(r"^\W*(?:\d+ +)?a [^\n]*dagger", seen, re.M)) + int((re.findall(r"(\d+) returned", seen) or ["0"])[0]), gold


# a new world for each command would take minutes: the saves are put back as they were instead
with Game(5695) as g:
    g.put(P + "room/hub.c", HUB); g.setting("start_room", P + "room/hub"); g.setting("hands", "9", "/etc/body.txt")
    data, clean, redis = g.lib + "/data", g.tmp + "/clean", None
    g.start(); b, a = g.player("boss"), g.player("anna")
    b.send("setgold anna 1000"); b.send(f"giveitem anna {P}item/sharp_dagger"); g.process.terminate(); g.process.wait(); shutil.copytree(data, clean)
    for hangs in (False, True) if shutil.which("redis-server") else (False,):
        for command, before, gold in CASES[:4] if hangs else CASES:
            shutil.rmtree(data); shutil.copytree(clean, data); how = {}
            if hangs:
                redis = subprocess.Popen(["redis-server", "--port", "5696", "--save", "", "--dir", g.tmp], stdout=subprocess.DEVNULL); time.sleep(0.3)
                how = {"MUD_REDIS_URL": "redis://127.0.0.1:5696"}
            g.start(**how); a, b = back(g, "anna"), back(g, "boss")
            for line in before: a.send(line, 0.2)
            b.send("saveall", 0.4)
            if hangs:
                redis.send_signal(signal.SIGSTOP); a.s.sendall((command + "\r\n").encode()); time.sleep(0.25); g.process.kill(); redis.send_signal(signal.SIGCONT)
            else:
                # the records can be written and the players' files cannot: the game is killed just between the two
                players = data + "/players"; os.rename(players, players + "x"); open(players, "w").write("")
                a.send(command, 0.3); g.process.kill(); os.remove(players); os.rename(players + "x", players)
            g.process.wait(); g.start(**how); many, has = there(g)
            g.check(f"'{command}' and killed {'while Redis hangs' if hangs else 'halfway'}: the dagger is there once and the gold is right", many == 1 and (gold is None or has in (gold, gold - 1)), f"{many} daggers, {has} gold")
            g.process.kill(); g.process.wait()
            if redis: redis.kill(); redis.wait()
    if g.failed: code = 1

BOMB = "mixed a = ({ 1 }); for (int i = 0; i < 14; i++) a = ({ a, a, a, a, a, a, a }); "
BOMBS = {
    "save_data": BOMB + 'save_data("k", a);', "store_sync": BOMB + 'store_sync("k", ([ "a": a ]));', "save_variables": BOMB + "hold = a; save_variables();",
    "gmcp": 'mixed a = allocate(200); for (int i = 0; i < 3; i++) a = map(allocate(200), (: $2 :), a); gmcp("X.Y", a);',
    "regreplace": 'regreplace(repeat_string("x", 60000), "x+", repeat_string("$0", 30000));',
    "format_table": 'mixed *r = map(allocate(9000), (: ({ "a", "b" }) :)); r[0] = ({ repeat_string("x", 65000), "b" }); format_table(r);',
}
with Game(5695) as g:
    lab = 'inherit "std/room";\nmixed hold;\nvoid create() { set_short("Lab"); set_long("x"); }\nvoid init() {' + "".join(f' add_action("do_{k}", "try_{k}");' for k in BOMBS) + ' add_action("dump", "dump"); add_action("fill", "fill"); add_action("flood", "flood"); }\n'
    lab += "".join(f'int do_{k}(string s) {{ {what} write("done\\n"); return 1; }}\n' for k, what in BOMBS.items())
    lab += 'int dump(string s) { write("long " + strlen(dump_value("a" + repeat_string("é", 9000))) + "\\n"); return 1; }\n'
    lab += f'int fill(string s) {{ while (sizeof(all_inventory(this_object())) < 1100) if (catch(move_object(clone_object("{P}item/bread"), this_object()))) break; write("full " + sizeof(all_inventory(this_object())) + "\\n"); return 1; }}\n'
    lab += 'int flood(string s) { mkdir("/wizards/mallory/d"); for (int i = 0; i < 60000; i++) save_object("/wizards/mallory/d/f" + i % 5000); write("done\\n"); return 1; }\n'
    g.put("/wizards/mallory/rooms/lab.c", lab); g.put(P + "room/lab.c", lab)
    g.start(); b, m = g.player("boss"), g.player("mallory"); b.send("promote mallory"); m.send("goto /wizards/mallory/rooms/lab")
    peak = lambda: int(re.search(r"VmHWM:\s+(\d+)", open(f"/proc/{g.process.pid}/status").read())[1]) // 1024
    for k in BOMBS:
        out = m.send("try_" + k, 1.5)
        g.check(f"{k} of a wizard's code stays small", g.process.poll() is None and "done" not in out and peak() < 400, f"{out} {peak() if g.process.poll() is None else 'the game is gone'}")
        if g.process.poll() is not None: sys.exit(1)
    b.send("goto " + P + "room/lab")
    g.check("a long text with accents can be looked at", "long " in b.send("dump"), g.errors())
    out = b.send("fill", 2); v = g.player("vera"); b.send("giveitem boss " + P + "item/bread"); b.send("summon vera")
    g.check("a room that is full keeps nobody out", "full 1000" in out and "Lab" in v.send("look"), out + v.send("look")[:200])
    out = b.send("drop bread")
    g.check("and what does not go in stays where it was", "bread" in b.send("i"), out)
    # (its code may have to wait first, for the time the ones before took)
    for _ in range(12):
        out = m.send("flood", 5)
        if "went wrong" in out or "done" in out: break
    g.check("a wizard's code that saves without end is cut off", "done" not in out and "went wrong" in out, out)

    # another program is changing the database: the game goes on, and saves when it can
    other = sqlite3.connect(g.lib + "/data/db/store.sqlite", isolation_level=None); other.execute("BEGIN IMMEDIATE")
    b.send(f"goto {P}room/bank"); b.send("setgold boss 500"); b.send("deposit 77"); began = time.time()
    for _ in range(3):
        got = ""; b.s.sendall(b"balance\r\n")
        while "bank" not in got and time.time() < began + 30: got += b.read(0.05)
    g.check("a database that is locked does not stop the game", "have 77 gold" in got and time.time() - began < 4, f"{time.time() - began:.1f}s {got}")
    other.execute("ROLLBACK"); time.sleep(2.5)
    g.check("and what waited is saved after that", ("77",) in other.execute("SELECT value FROM records WHERE store LIKE '%bank%'").fetchall(), str(other.execute("SELECT store, value FROM records").fetchall())[:500])
    other.close()
    if g.failed: code = 1
sys.exit(code)
