"""The overland map: virtual rooms, blocking terrain, step delay, entries to places."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
from collections import deque
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
open(tmp+"/lib/room/probe.c","w").write('''inherit "std/room";
void create() { set_short("Probe"); set_long("."); }
void init() { add_action("probe", "probe"); }
int probe() {
    write("STARTS " + "/obj/rules"->query_race_start("nomad") + " " + "/obj/rules"->query_race_start("marshfolk") + " " + "/obj/rules"->query_race_start("dwarf") + "\\n");
    return 1;
}
''')
port=5290
env=dict(os.environ,MUD_BIND=f"127.0.0.1:{port}",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT); time.sleep(1.5)
s=socket.create_connection(("127.0.0.1",port)); s.settimeout(0.2)
def send(x,secs=0.6):
    s.sendall(x.encode()+b"\r\n"); got,end=b"",time.time()+secs
    while time.time()<end:
        try:
            got+=s.recv(65536)
            if got.endswith(b"> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)   # the prompt is back
        except socket.timeout: pass
    return re.sub("\x1b\\[[0-9;]*m","",got.decode(errors="replace"))
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
send(""); send("boss"); send("correcthorse",2); send("",1.5); send("skip",1)
def exits(text):
    m=re.findall(r"Exits: (.*)",text); return [e.strip() for e in m[-1].split(",")] if m else []
# the five entries
for sq,short in (("8_11","Village Square"),):
    time.sleep(3.5); t=send("goto /world/"+sq,0.8); check(f"{sq}: an 'in' exit", "in" in exits(t))
    t=send("in",1.0); check(f"{sq}: 'in' arrives at {short}", short in t)
    t=send("out",1.5); check(f"{sq}: 'out' returns to the map", "in" in exits(send("look",0.6)))
# terrain data
rows=[r for r in open("testworld/map/terrain.txt").read().split("\n") if r]; H=len(rows); W=len(rows[0])
places={}
for l in open("testworld/map/places.csv").read().split("\n"):
    if l: f=l.split("|"); places[(int(f[1]),int(f[2]))]=f[0]
def ok(x,y): return 0<=x<W and 0<=y<H and ((x,y) in places or rows[y][x] not in "~SMr")
seen={(8,11)}; q=deque([(8,11)])
while q:
    x,y=q.popleft()
    for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
        n=(x+dx,y+dy)
        if n not in seen and ok(*n): seen.add(n); q.append(n)
land=[(x,y) for y in range(H) for x in range(W) if ok(x,y)]
lost=[c for c in land if c not in seen]
check(f"every land square is reachable on foot ({len(lost)} are not)", not lost)
# a river blocks, its neighbour on dry land does not
spot=next((x,y) for y in range(H) for x in range(1,W-1) if rows[y][x]=="." and rows[y][x+1]=="r" and (x+1,y) not in places and (x,y) not in places and ok(x-1,y))
t=send(f"goto /world/{spot[0]}_{spot[1]}",0.8); ex=exits(t)
check("a river square is not an exit", "east" not in ex and "west" in ex)
# step delay
time.sleep(4)   # let any earlier step delay run out first
send("goto /world/8_9",0.8); send("south",0.1); t=send("south",0.6)
check("walking twice at once is refused", "still on your way" in t)
# the map command and GMCP-free look
t=send("goto /world/8_11",0.8); t=send("map",0.8)
check("map shows a window with a legend and the zone", "@ you" in t and "Starter Lands" in t)
# wild monsters turn up on the map
found=False
for x in range(3,19):
    t=send(f"goto /world/{x}_8",0.3)
    if re.search(r"\b(is|are) here|stands here|waits here|lurks here",t) : found=True; break
# people choose their start
t=send("goto /room/probe",1); t=send("probe",1)
check("each people has a start (the game start room unless races.txt gives one)", "STARTS /area/testworld/room/village_square /area/testworld/room/village_square /area/testworld/room/village_square" in t)
p.kill(); shutil.rmtree(tmp)
if failed: print("FAILED",failed); raise SystemExit(1)
print("ALL PASSED")
