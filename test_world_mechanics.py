"""Doors and keys, darkness and light, food."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
open(tmp+"/lib/room/a.c","w").write('''inherit "std/room";
void create() { set_short("Hall A"); set_long("A plain hall."); add_exit("north", "/room/b"); add_door("north", "locked", "iron key"); }
''')
open(tmp+"/lib/room/b.c","w").write('''inherit "std/room";
void create() { set_short("Cellar B"); set_long("A cold cellar."); set_prop("dark", 1); add_exit("south", "/room/a"); add_door("south", "locked", "iron key"); }
''')
open(tmp+"/lib/room/ik.c","w").write('''inherit "std/key";
void create() { set_short("an iron key"); set_key_id("iron key"); }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5400",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5400)); s.s.settimeout(0.1); s.read(1)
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
try:
    a=C("boss")
    a.send("goto /room/a")
    check("exits show the locked door", "north (locked door)" in a.send("look"))
    check("a locked door stops you", "locked" in a.send("north"))
    check("you cannot unlock without the key", "no key" in a.send("unlock north"))
    a.send("clone /room/ik"); a.send("get key")
    check("the key unlocks", "You unlock the north door" in a.send("unlock north"))
    check("an unlocked door is closed, not open", "closed door" in a.send("look"))
    check("walking into a closed door fails", "closed" in a.send("north"))
    check("opening it", "You open the north door" in a.send("open north"))
    out=a.send("north")
    check("a dark room is dark", "pitch dark" in out)
    check("the far side moved in step (open both ways)", "iron" not in out)
    check("closing and locking from here", "You close the south door" in a.send("close south") and "You lock the south door" in a.send("lock south"))
    check("the other side is locked too", "locked" in a.send("south"))
    a.send("unlock south"); a.send("open south")
    a.send("south")
    a.send("clone /area/testworld/item/torch"); a.send("get torch")
    check("a torch shows as unlit", "pitch torch" in a.send("inventory") and "(lit)" not in a.send("inventory"))
    check("lighting", "You light" in a.send("light torch"))
    check("a lit torch shows in inventory", "(lit)" in a.send("inventory"))
    a.send("open north"); a.send("north")
    out=a.send("look")
    check("with a torch you can see the dark room", "Cellar B" in out and "pitch dark" not in out)
    check("putting it out", "put out" in a.send("douse torch"))
    check("dark again", "pitch dark" in a.send("look"))
    a.send("goto /room/a")
    a.send("drop torch"); a.send("drop key")
    a.send("clone /area/testworld/item/stew"); a.send("get stew")
    check("eating", "You eat a bowl of stew" in a.send("eat stew"))
    a.send("drop all")
    a.send("clone /area/testworld/item/bread"); a.send("get bread")
    check("a second meal at once is refused", "still full" in a.send("eat bread"))
    a.send("drop bread")
    a.send("clone /area/testworld/item/ale"); a.send("get ale")
    check("ale cannot be eaten", "can't eat" in a.send("eat ale"))
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
