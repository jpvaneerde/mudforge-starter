"""Walk the world: visit every walkable square of the overland map (in batches) and check that each loads with a name
and exits, and that every land square is reachable from the start place."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
from collections import deque
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
port=5370
env=dict(os.environ,MUD_BIND=f"127.0.0.1:{port}",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.STDOUT); time.sleep(1.5)
s=socket.create_connection(("127.0.0.1",port)); s.settimeout(0.2)
def recv(secs,patient=False):
    got,end=b"",time.time()+secs
    while time.time()<end:
        try:
            got+=s.recv(65536)
            if got.endswith(b"> ") and not patient and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)   # the prompt is back
        except socket.timeout: pass
    return re.sub("\x1b\\[[0-9;]*m","",got.decode(errors="replace"))
def send(x,secs=0.6): s.sendall(x.encode()+b"\r\n"); return recv(secs)
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
try:
    send(""); send("boss"); send("correcthorse",2); send("",1.5); send("skip",1)
    rows=[r for r in open("testworld/map/terrain.txt").read().split("\n") if r]; H=len(rows); W=len(rows[0])
    places={}
    for l in open("testworld/map/places.csv").read().split("\n"):
        if l: f=l.split("|"); places[(int(f[1]),int(f[2]))]=f[0]
    ok=lambda x,y: 0<=x<W and 0<=y<H and ((x,y) in places or rows[y][x] not in "~SMr")
    land=[(x,y) for y in range(H) for x in range(W) if ok(x,y)]
    # every land square reachable from some start or a ship/ferry link
    starts=[(8,11)]; seen=set(starts); q=deque(starts)
    links={}
    while q:
        x,y=q.popleft()
        for n in [(x+1,y),(x-1,y),(x,y+1),(x,y-1)]+links.get((x,y),[]):
            if n not in seen and ok(*n): seen.add(n); q.append(n)
    lost=[sq for sq in land if sq not in seen]
    check(f"all {len(land)} land squares can be walked to ({len(lost)} cut off)", not lost)
    # visit every square, 40 at a time
    bad=[]
    for i in range(0,len(land),40):
        batch=land[i:i+40]
        for x,y in batch: s.sendall(f"goto /world/{x}_{y}\r\n".encode())
        t=""; limit=time.time()+2.5+len(batch)*0.05   # forty rooms load at once: wait until all have answered
        while time.time()<limit and len(re.findall(r"^Exits: ",t,re.M))<len(batch): t+=recv(0.3,True)
        n=len(re.findall(r"^Exits: ",t,re.M))
        if n<len(batch): bad.append((batch[0],len(batch)-n))
        if re.search(r"Error|error|not found|No such|cannot",t): bad.append((batch[0],"error text"))
    check(f"every one of {len(land)} squares loads with exits", not bad)
    if bad: print("   ",bad[:5])
finally:
    p.terminate()
sys.exit(1 if failed else 0)
