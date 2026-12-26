"""Redis: saves are mirrored there, scripts get their own keys, and the game survives Redis going away."""
import os, re, shutil, socket, subprocess, sys, tempfile, time
import testworld

if not shutil.which("redis-server"):
    print("skipped - redis-server is not installed"); sys.exit(0)
failed = []
def check(what, ok):
    print(("ok - " if ok else "FAIL - ") + what)
    if not ok: failed.append(what)

tmp = tempfile.mkdtemp()
shutil.copytree("lib", tmp + "/lib", ignore=shutil.ignore_patterns("data"))
testworld.install(tmp + "/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp + "/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
os.makedirs(tmp + "/lib/wizards/eve", exist_ok=True)
calls = 'string t(string w) { return catch(r = redis_cmd(explode(w, " "))) ? "ERR" : sprintf("%O", r); }\nmixed r;\n'
open(tmp + "/lib/room/rd.c", "w").write('inherit "std/room";\nvoid create() { set_short("Rd"); }\nvoid init() { add_action("go", "rd"); add_action("sv", "sv"); add_action("ld", "ld"); add_action("ss", "ss"); add_action("sl", "sl"); }\n' + calls +
    'int ss() { store_sync("t", ([ "a": 1, "c": ([ "deep": ({ 2 }) ]) ])); write("synced\\n"); return 1; }\n' +
    'int sl() { write("S " + sprintf("%O", store_load("t")) + "\\n"); return 1; }\n' +
    'int go(string w) { mixed e = catch(r = redis_cmd(explode(w, " "))); write("R " + (e ? "ERR " + e : sprintf("%O", r)) + "\\n"); return 1; }\n' +
    'int sv() { save_data("jobs", ({ 1, 2, 3 })); write("saved\\n"); return 1; }\n' +
    'int ld() { write("D " + sprintf("%O", load_data("jobs")) + " " + implode(data_keys(), ",") + "\\n"); return 1; }\n')
open(tmp + "/lib/wizards/eve/rd.c", "w").write('inherit "std/room";\nvoid create() { set_short("Eve"); }\nvoid init() { add_action("go", "rd"); }\n' +
    'int go(string w) { mixed e = catch(redis_cmd(explode(w, " "))); write("R " + (e ? "ERR " + e : "allowed") + "\\n"); return 1; }\n')

RPORT, GPORT = 6391, 5310
def redis(*args):
    return subprocess.run(["redis-cli", "-p", str(RPORT), *args], capture_output=True, text=True).stdout.strip()
def start_redis():
    p = subprocess.Popen(["redis-server", "--port", str(RPORT), "--save", "", "--appendonly", "no"], stdout=subprocess.DEVNULL)
    for _ in range(50):
        if redis("ping") == "PONG": break
        time.sleep(0.1)
    return p
rs = start_redis()
env = dict(os.environ, MUD_BIND=f"127.0.0.1:{GPORT}", MUD_LIB=tmp + "/lib", MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss", MUD_REDIS_URL=f"redis://127.0.0.1:{RPORT}")
game = subprocess.Popen(["target/release/mudforge"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(1.5)

def plain(t): return re.sub("\x1b\\[[0-9;]*m", "", t)
class C:
    def __init__(s, n):
        s.s = socket.create_connection(("127.0.0.1", GPORT)); s.s.settimeout(0.1); s.read(1)
        s.send(n); s.send("correcthorse", 2); s.send("")
    def read(s, secs):
        got, end = "", time.time() + secs
        while time.time() < end:
            try: got += s.s.recv(65536).decode(errors="replace")
            except socket.timeout: pass
        return plain(got)
    def send(s, x, secs=1): s.s.sendall(x.encode() + b"\r\n"); return s.read(secs)

a = C("boss"); a.send("quit anyway"); time.sleep(0.5)
saved = redis("get", "mud:save:/data/players/boss.o"); check("a save is mirrored in Redis", '"name":"boss"' in saved)
# the file is lost, Redis still has the character
os.remove(tmp + "/lib/data/players/boss.o")
a = C("boss"); a.send("look"); a.send("quit anyway"); time.sleep(0.5)
check("a character comes back from Redis when its file is gone", re.search(r'"password_hash":"[^"]*"', saved).group(0) in open(tmp + "/lib/data/players/boss.o").read())
a.send("quit anyway")
# Redis emptied: files carry on
redis("flushall"); a = C("boss"); check("an empty Redis changes nothing", "Village Square" in a.send("look"))
# a stale copy in Redis must not win
a.send("quit anyway"); time.sleep(0.5)
old = redis("get", "mud:save:/data/players/boss.o").replace('"gold":0', '"gold":777')
redis("set", "mud:save:/data/players/boss.o", re.sub(r'"__saved":\d+', '"__saved":1', old))
a = C("boss"); check("the newer save wins over an old Redis copy", "Gold 777" not in a.send("i"))
# scripts
a.send("goto /room/rd")
a.send("rd set score 5"); check("a script's keys are kept apart from the saves", redis("get", "mud:app:score") == "5")
check("a script can read back and count", "6" in a.send("rd incr score") and "6" in a.send("rd get score"))
check("commands outside the list are refused", "ERR" in a.send("rd flushall x") and "ERR" in a.send("rd config get x"))
check("one key per DEL, so the prefix cannot be skipped", "ERR" in a.send("rd del a b") and redis("get", "mud:app:score") == "6")
# wizard data is kept in Redis too, and comes back when the file is lost
a.send("sv"); check("saved data is mirrored in Redis", "__saved" in redis("get", "mud:save:data/store/root/jobs"))
os.remove(tmp + "/lib/data/store/root/jobs.json")
out = a.send("ld"); check("data comes back from Redis when its file is gone", "D ({ 1, 2, 3, })" in out or "1, 2, 3" in out)
check("and its key is still listed", "jobs" in out)
# the record store: each record is mirrored, and a newer copy in Redis wins
a.send("ss"); check("store records are mirrored in Redis", '"a"' in redis("hkeys", "mud:store:root/t"))
redis("hset", "mud:store:root/t", '"b"', '{"at":99999999999999,"value":7}')
out = a.send("sl"); check("a record only Redis has comes back", 'b: 7' in out and 'a: 1' in out)
a.send("goto /wizards/eve/rd"); check("a wizard's code cannot use Redis", "ERR" in a.send("rd get score"))
# Redis goes away
rs.terminate(); rs.wait(); time.sleep(0.3)
t0 = time.time(); out = a.send("look", 1)
check("the game carries on without Redis", "Eve" in out and time.time() - t0 < 3)
a.send("saveall"); out = a.send("errors"); check("and the administrator is told, once", out.count("Redis does not answer") == 1)
a.send("quit anyway"); time.sleep(0.5)
check("saves still reach the file", os.path.exists(tmp + "/lib/data/players/boss.o"))
rs = start_redis(); time.sleep(6)
a = C("boss"); check("and it finds Redis again", "Village Square" in a.send("look") and "ERR" not in a.send("goto /room/rd"))
check("and says so", "Redis answers again" in a.send("errors"))
game.kill(); rs.terminate(); rs.wait()
game = subprocess.Popen(["target/release/mudforge"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1.5)
a = C("boss"); check("a game that starts without Redis plays, and tells", "Redis does not answer" in a.send("errors")); game.kill()
sys.exit(1 if failed else 0)
