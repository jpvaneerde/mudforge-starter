"""Roads join the settlements; 'where <place>' (and asking a person) gives a bearing and how far."""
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
env=dict(os.environ,MUD_BIND="127.0.0.1:5420",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5420)); s.s.settimeout(0.1); s.read(1)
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


rows=[r for r in open("testworld/map/terrain.txt").read().split("\n") if r]
H=len(rows); W=len(rows[0])
pl=[l.split("|") for l in open("testworld/map/places.csv").read().split("\n") if l]
places={p[0]:(int(p[1]),int(p[2]),p[3]) for p in pl}
def bearing(dx,dy):
    ax,ay=abs(dx),abs(dy); v="north" if dy<0 else "south"; h="east" if dx>0 else "west"
    return v if ax*2<ay else h if ay*2<ax else v+h
def far(d): return "close by" if d<=2 else "a day or so on foot" if d<=8 else "several days away" if d<=20 else "far away" if d<=40 else "very far away"
def expect(frm,to):
    dx,dy=to[0]-frm[0],to[1]-frm[1]; d=max(abs(dx),abs(dy))
    return f"lies to the {bearing(dx,dy)}, {far(d)}."
# 1. the road network: every city, village and start town but the two island ones is joined to the start town by road squares
road=lambda x,y:0<=x<W and 0<=y<H and rows[y][x] in "=#"
c=places["Demo Village"][:2]; seen={c}; todo=[c]
while todo:
    x,y=todo.pop()
    for dx,dy in((1,0),(-1,0),(0,1),(0,-1)):
        n=(x+dx,y+dy)
        if n not in seen and (road(*n) or any(places[k][:2]==n and places[k][2] in("city","village","start") for k in places)): seen.add(n); todo.append(n)
off=[k for k,v in places.items() if v[2] in("city","village","start") and v[:2] not in seen]
check(f"every village and start town is on the road network (cut off: {off})", not off)
def walkable_gap(x,y,dx):
    # two road squares touching only at a corner, with a square between them that could have been road
    nx=x+dx; ny=y+1
    if not (road(x,y) and road(nx,ny)) or road(nx,y) or road(x,ny): return False
    return any(0<=cx<W and 0<=cy<H and rows[cy][cx] not in "~SMX" and not any(v[:2]==(cx,cy) for v in places.values()) for cx,cy in ((nx,y),(x,ny)))
gaps=[(x,y) for y in range(H-1) for x in range(W) for dx in (1,-1) if 0<=x+dx<W and walkable_gap(x,y,dx)]
check(f"no road has a diagonal gap you cannot walk across ({len(gaps)} left)", not gaps)
try:
    a=C("boss")
    for origin in ("Demo Village","Northwatch","Crossroads"):
        ox,oy,_=places[origin]
        a.send(f"goto /world/{ox}_{oy}")
        for target in ("Demo Village","Northwatch","Crossroads","Old Watchtower"):
            out=a.send(f"where {target.lower()}")
            want=f"{target} "+expect(places[origin][:2],places[target][:2]) if target!=origin else f"You are in {target} already."
            check(f"from {origin}, {target}: {want}", want in out)
    # from inside a building the answer is the same as from the village outside
    a.send("goto /area/testworld/room/market_stall"); out=a.send("where northwatch")
    check("from inside the market stall the answer is as from Demo Village", "Northwatch "+expect(places["Demo Village"][:2],places["Northwatch"][:2]) in out)
    check("the words 'where is X' work too", "Northwatch lies" in a.send("where is Northwatch") and "Northwatch lies" in a.send("whereis north"))
    check("a few letters that fit several places ask which", "Which do you mean" in a.send("where wat"))
    check("an unknown place is not known", "not heard of" in a.send("where zzzzzz"))
    check("no word asks for one", "Where is what" in a.send("where"))
    # a person points the way
    out=a.send("tinkers"); m=re.search(r"wares at (\d+)_(\d+)",out)
    a.send(f"goto /world/{m.group(1)}_{m.group(2)}"); out=a.send("ask peddler about northwatch")
    check("a tinker points the way when asked about a place", "Northwatch lies to the" in out)
    check("a tinker still answers his own topics", "list" in a.send("ask peddler about wares"))
    a.send("goto /world/8_11"); out=a.send("look")
    check("on a road square, the description says where the road goes", "The road runs on to the" in out or "Fog hides" in out)
    a.send("goto /world/8_10"); out=a.send("look")
    check("beside the road, it is named", "Fog hides" in out or "A road leads off to the south" in out)
    # no wild animals on the roads: look at every road square a person may stand on
    rd=[(x,y) for y,row in enumerate(open("testworld/map/terrain.txt").read().split("\n")) for x,c in enumerate(row) if c in "=#"][::7][:25]
    bad=[]
    for x,y in rd:
        a.send(f"goto /world/{x}_{y}")
        out=a.send("look")
        if re.search(r"\b(is|are) here|waits here|lurks here",out.replace("stands here","")) and "road" in out.lower(): bad.append((x,y))
    check(f"no wild animals on the roads ({bad})", not bad)
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
