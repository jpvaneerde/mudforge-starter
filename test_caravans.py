"""Two caravans: a shop and a mending fire on two squares, a day's walk every day, saved across restarts."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
open(tmp+"/lib/room/gated.c","w").write('''inherit "std/room";
void create() { set_short("Gate"); set_long("A gate."); add_exit("north", "/room/yard"); add_gate("north", "bandits", 150, "The guard blocks the way."); }
''')
open(tmp+"/lib/room/yard.c","w").write('''inherit "std/room";
void create() { set_short("Yard"); set_long("A yard."); add_exit("south", "/room/gated"); }
''')
open(tmp+"/lib/room/probe.c","w").write('''inherit "std/room";
void create() { set_short("Probe"); set_long("."); set_prop("outdoors", 1); add_exit("south", "/room/gated"); }
void init() { add_action("probe", "probe"); add_action("friend", "befriend"); add_action("pounces", "pounces"); add_action("wx", "wx"); }
int wx(string w) { "/daemon/time_d"->set_weather(w); return 1; }
int probe() {
    object viper = clone_object("/std/foe"), wolf = clone_object("/std/foe");
    viper->setup("a viper", "viper", 4); wolf->setup("a wolf", "wolf", 4); move_object(viper, this_object()); move_object(wolf, this_object());
    write(sprintf("VIPER %d %d\\nWOLF %d\\nSHIFTF %d\\nSHIFTL %d\\nDELAY %d\\n", viper->query_resist("poison"), viper->query_resist("fire"), wolf->query_resist("cold"),
        viper->weather_shift("fire"), viper->weather_shift("lightning"), 0));
    return 1;
}
int pounces() {
    int i, hits = 0;
    for (i = 0; i < 40; i++) {
        object m = clone_object("/std/foe");
        m->setup("a wolf", "wolf", 4);
        move_object(m, this_object());
        m->pounce(this_player());
        if (m->query_attacker()) hits++;
        destruct(m);
    }
    write("HITS " + hits + "\\n");
    return 1;
}
int friend() { "/systems/factions/faction_d"->test_set(this_player()->query_name(), "goblins", 200); write("FRIEND " + ("/systems/factions/faction_d"->friendly(this_player()->query_name(), "goblin") ? "yes" : "no") + "\\n"); return 1; }
''')
# test hooks
t=open(tmp+"/lib/daemon/time_d.c").read()
t=t.replace("string query_weather()","void set_weather(string w) { weather = w; weather_until = time() + 9999; }\nstring query_weather()",1)
open(tmp+"/lib/daemon/time_d.c","w").write(t)
f=open(tmp+"/lib/systems/factions/faction_d.c").read()
f=f.replace("int points(string who, string faction) {","void test_set(string who, string fac, int n) { if (!standing[who]) standing[who] = ([ ]); standing[who][fac] = n; }\nint points(string who, string faction) {",1)
open(tmp+"/lib/systems/factions/faction_d.c","w").write(f)
env=dict(os.environ,MUD_BIND="127.0.0.1:5410",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5410)); s.s.settimeout(0.1); s.read(1)
        s.send(n); s.send("correcthorse",2); s.send("")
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
    def send(s,x,secs=0.6): s.s.sendall(x.encode()+b"\r\n"); return s.read(secs)

def start():
    global p
    p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline(); return p
def bands(a):
    out=a.send("caravans")
    return {m.group(1).strip():tuple(int(v) for v in m.groups()[1:5]) for m in re.finditer(r"^(\S[^\n]*?)\s+wares at (\d+)_(\d+), mending at (\d+)_(\d+)",out,re.M)}
def settled(a, prev=None):
    """the bands move one at a time, a few seconds apart: wait until every band is placed (and, after a move, has moved)"""
    for _ in range(30):
        cur=bands(a)
        if len(cur)==2 and all(v[0] and v[2] for v in cur.values()) and (prev is None or all(cur[n][:2]!=prev[n][:2] for n in prev)): return cur
        time.sleep(1)
    return cur
rows=[r for r in open("testworld/map/terrain.txt").read().split("\n") if r]
places={}
for l in open("testworld/map/places.csv").read().split("\n"):
    if l: f=l.split("|"); places[(int(f[1]),int(f[2]))]=f[0]
def valid(x,y): return 0<=y<len(rows) and 0<=x<len(rows[0]) and (x,y) not in places and rows[y][x] not in "~SMrBX"
try:
    a=C("boss")
    b0=settled(a)
    check("there are two bands", len(b0)==2)
    check("each camp is two squares side by side, on open ground, away from every place",
          all(abs(x-x2)+abs(y-y2)==1 and valid(x,y) and valid(x2,y2) for x,y,x2,y2 in b0.values()))
    (name,(x,y,x2,y2))=sorted(b0.items())[0]
    a.send(f"goto /world/{x}_{y}"); out=a.send("look")
    check("the wagon square shows the camp", "caravan has drawn up beside the road" in out and "trader" in out)
    check("the shop lists wares", "torch" in a.send("list"))
    a.send("setgold boss 100"); out=a.send("buy torch"); check("the shop sells", "You buy" in out)
    check("the camp is safe ground", "not allowed" in a.send("kill trader"))
    a.send(f"goto /world/{x2}_{y2}"); out=a.send("look")
    check("the fire square shows the mender", "repair fire" in out and "mender" in out)
    out=a.send("repair"); check("the fire mends", "no smithy" not in out)
    check("but does not enchant", "knows nothing of enchanting" in a.send("enchant sword"))
    check("the mender talks", "Show me your gear" in a.send("ask mender about mending"))
    # smoke from a few squares away
    near=[(x+dx,y+dy) for dx,dy in ((2,0),(-2,0),(0,2),(0,-2)) if valid(x+dx,y+dy) and (x+dx,y+dy)!=(x2,y2)]
    if near:
        a.send("goto /world/%d_%d"%near[0]); out=a.send("look")
        check("smoke shows from two squares away (fog hides it)", "Smoke from a caravan's camp" in out or "Fog hides" in out)
    # a day's travel
    a.send("caravans move"); b1=settled(a,b0)
    for name in b0:
        x,y,x2,y2=b0[name]; nx,ny,nx2,ny2=b1[name]
        d=abs(x-nx)+abs(y-ny)
        check(f"{name} moved a day's travel ({d} squares)", 1<=d<=14)
        check(f"{name} stands somewhere valid", abs(nx-nx2)+abs(ny-ny2)==1 and valid(nx,ny) and valid(nx2,ny2))
    x,y,x2,y2=b0[sorted(b0)[0]]
    a.send(f"goto /world/{x}_{y}"); check("the old square is empty again", "trader" not in a.send("look"))
    # many days: always valid and never the same square twice in a row
    wrong=[]; last=b1
    for i in range(6):
        a.send("caravans move"); cur=settled(a,last)
        for name,(x,y,x2,y2) in cur.items():
            if not (valid(x,y) and valid(x2,y2) and abs(x-x2)+abs(y-y2)==1) or (x,y)==last[name][:2]: wrong.append((name,(x,y,x2,y2),"from",last[name]))
            # (a day is 14 steps at most, or 24 when there is no free ground nearer)
            if abs(x-last[name][0])+abs(y-last[name][1])>24: wrong.append((name,(x,y),"too far from",last[name]))
        last=cur
    if wrong: print("   saw:",wrong)
    check("six more days: always a valid camp, always on the move", not wrong)
    check("the two bands never share a square", len({(v[0],v[1]) for v in last.values()}|{(v[2],v[3]) for v in last.values()})==4)
    # a restart keeps them where they are
    a.send("saveall"); time.sleep(0.5)
    a.s.close(); p.terminate(); p.wait(); time.sleep(0.5)
    start(); time.sleep(1)
    a=C("boss"); after=bands(a)
    check("a restart does not move them", after==last)
    x,y,x2,y2=sorted(after.values())[0]
    a.send(f"goto /world/{x}_{y}"); check("and the camp is there to see", "trader" in a.send("look"))
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
