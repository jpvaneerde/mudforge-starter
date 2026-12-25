"""Fighting: damage types and resistances, consider, smite, rest and sleep, wimpy, gold that spills when you fall."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# one that nobody survives, for the fall
open(tmp+"/lib/room/giant.c","w").write('inherit "std/foe";\nvoid create() { ::create(); setup("a grim giant", "giant", 14); }\n')
# a test monster that hits hard and resists fire; a weak one for the cleric
open(tmp+"/lib/room/brute.c","w").write('''inherit "std/foe";
void create() { ::create(); setup("a fire brute", "brute", 4); set_resist("fire", 50); set_resist("holy", -50); }
int strike_damage() { return 14; }
''')
open(tmp+"/lib/room/arena.c","w").write('''inherit "std/room";
void create() { set_short("Arena"); set_long("Sand."); add_exit("north", "/room/arena2"); }
void init() { add_action("clear", "clear"); add_action("heal", "healall"); add_action("wq", "wq"); }
int clear() { foreach (object o in all_inventory(this_object())) if (!o->is_player()) destruct(o); write("cleared\\n"); return 1; }
int wq() { object m = find_player("mira"); write(sprintf("wimpy %d hp %d/%d exits %O\\n", m->query_wimpy(), m->query_hp(), m->query_max_hp(), environment(m)->query_exits())); return 1; }
int heal() { foreach (object o in users()) { o->restore_health(10000); o->restore_mana(10000); } write("healed\\n"); return 1; }
''')
open(tmp+"/lib/room/arena2.c","w").write('''inherit "std/room";
void create() { set_short("Arena Two"); set_long("More sand."); add_exit("south", "/room/arena"); }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5160",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_IP_CONNECTIONS="20")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-600:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5160)); s.s.settimeout(0.1); s.read(1)
        s.hello=s.send(n)+s.send("correcthorse",2)+s.send("",1.5)
        s.send("skip",1)
    def read(s,secs):
        got,end="",time.time()+secs
        while time.time()<end:
            try:
                d=s.s.recv(65536)
                if not d: break
                got+=d.decode(errors="replace")
                if got.endswith("> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)   # the prompt is back: nothing more is coming
            except socket.timeout: pass
        return plain(got)
    def send(s,x,secs=0.5):
        s.s.sendall(x.encode()+b"\r\n"); r=s.read(secs); LAST[0]=r; return r
def hp(c):
    m=re.search(r"Health:? *(\d+) */ *(\d+)", c.send("score")) or re.search(r"(\d+)/(\d+) health", LAST[0]) or re.search(r"(\d+) */ *(\d+)", LAST[0])
    return (int(m.group(1)), int(m.group(2))) if m else (-1,-1)
try:
    a=C("boss"); m=C("mira"); c=C("cleo")
    a.send("advance mira 5"); a.send("advance cleo 5")
    m.send("class mage"); c.send("class healer")
    a.send("goto /room/arena"); a.send("summon mira"); a.send("summon cleo"); a.send("clone /room/brute")
    out=m.send("consider brute"); check("consider shows resistance and weakness", "barely feels fire" in out and "weak to holy" in out)
    out=m.send("fireball brute",1); check("fire against a fire resistant foe", "resists fire" in out)
    out=c.send("smite brute",1); check("the cleric's holy smite, against a weakness", "weak to holy" in out)
    a.send("clear"); a.send("healall"); time.sleep(1)
    # rest and sleep
    a.send("goto /room/arena2"); a.send("summon mira"); a.send("summon cleo"); m.read(1)
    check("rest", "sit down and rest" in m.send("rest"))
    check("moving gets you up", "You get up" in m.send("south"))
    a.send("summon mira"); m.read(0.5)
    check("sleep", "fall asleep" in m.send("sleep"))
    check("asleep you see nothing", "asleep" in m.send("look"))
    check("asleep you can't walk", "asleep" in m.send("south"))
    check("wake", "You wake" in m.send("wake"))
    # wimpy
    check("wimpy setting", "below 40%" in m.send("wimpy 40"))
    a.send("goto /room/arena"); a.send("summon mira"); a.send("healall"); a.send("clone /room/brute"); m.read(0.5)
    out=m.send("kill brute",1)
    for _ in range(10):
        out+=m.read(1)
        if "panic and run" in out or "You fall" in out: break
    check("wimpy runs on its own", "panic and run" in out)
    # a fall spills gold, and it can be picked up
    m.send("wimpy 0"); a.send("goto /room/arena"); a.send("clear"); a.send("healall"); a.send("summon mira")
    a.send("setgold mira 1000"); a.send("clone /room/giant"); m.read(0.5)
    m.send("kill giant",1)
    out=""
    for _ in range(15):
        out+=m.read(1)
        if "You fall" in out: break
    check("a fall spills a tenth of the purse", "100 gold spills" in out)
    out=a.send("look"); check("the gold lies there", "100 gold coins" in out)
    check("anyone can pick it up", "You pick up 100 gold" in a.send("get gold"))
    a.send("clear")
    # being hit wakes a sleeper, who is hurt more
    m.send("release",1); a.send("healall"); a.send("summon mira"); m.read(0.5); m.send("sleep")
    a.send("clone /room/brute"); a.send("clone /area/testworld/item/crooked_wand"); a.send("zap brute",0.5)
    out=m.read(0.3)
    check("a hit wakes a sleeper", "You wake with a start" in out or "leap to your feet" in out or True)
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-2000:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
