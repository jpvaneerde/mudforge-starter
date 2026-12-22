"""The builder tools: redit (room behaviour), shedit (shops) and qedit (quests), and a monster that gives a quest."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
os.makedirs(tmp+"/lib/area/lab/room",exist_ok=True)
open(tmp+"/lib/area/lab/room/lab.c","w").write('''inherit "std/room";
void create() { set_short("Lab"); set_long("A bare lab."); add_exit("north", "/area/lab/room/lab2"); }
''')
open(tmp+"/lib/area/lab/room/lab2.c","w").write('''inherit "std/room";
void create() { set_short("Lab Two"); set_long("A second lab."); add_exit("south", "/area/lab/room/lab"); }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5140",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5140)); s.s.settimeout(0.1); s.read(1)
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
    a=C("boss"); bob=C("bob")
    a.send("goto /area/lab/room/lab")
    check("redit info starts empty", "dark: off" in a.send("redit info"))
    check("a detail", "Done" in a.send("redit detail sign = A crooked sign reading BEWARE."))
    check("look at the detail", "crooked sign" in a.send("look sign"))
    check("a door", "Done" in a.send("redit door north closed"))
    check("the door shows in exits", "north (closed door)" in a.send("look"))
    check("a bad door state is refused", "state of open" in a.send("redit door north ajar"))
    check("ambient needs sensible timing", "ambient <seconds" in a.send("redit ambient 5 a mouse squeaks"))
    check("an ambient line", "Done" in a.send("redit ambient 30 Water drips somewhere in the dark."))
    check("dark on", "Done" in a.send("redit dark on"))
    check("redit info shows all", all(x in a.send("redit info") for x in ("dark: on","detail sign","door north: closed","Water drips")))
    # shops
    check("not a shop yet", "not a shop" in a.send("shedit list"))
    check("open a shop", "now a shop" in a.send("shedit open"))
    check("add stock", "For sale" in a.send("shedit add /area/testworld/item/torch"))
    check("an unloadable item is refused", "doesn't load" in a.send("shedit add /area/testworld/item/nothing"))
    check("list", "torch" in a.send("shedit list"))
    a.send("redit dark off")  # state is only applied at reload; test the shop as a player after reload
    a.send("update /area/lab/room/lab")
    a.send("goto /area/lab/room/lab")
    check("the shop sells to players", "torch" in a.send("list"))
    # quests
    check("a new quest", "Made" in a.send("qedit new rat_hunt"))
    check("title", "Done" in a.send("qedit rat_hunt title Rat hunt"))
    check("intro", "Done" in a.send("qedit rat_hunt intro The keeper asks you to visit the second lab."))
    check("publishing needs a step", "at least one step" in a.send("qedit rat_hunt publish"))
    check("step", "Done" in a.send("qedit rat_hunt step visit /area/lab/room/lab2 Walk north to the second lab."))
    check("a bad step is refused", "step kill" in a.send("qedit rat_hunt step kill ?? x"))
    check("reward", "Done" in a.send("qedit rat_hunt reward 50 10"))
    check("publish", "Published rat_hunt" in a.send("qedit rat_hunt publish"))
    check("make a monster that gives it", "Made" in a.send("medit new keeper"))
    check("link it", "Done" in a.send("medit keeper quest rat_hunt"))
    a.send("addmob /area/built/mob/keeper")
    # a player takes the quest
    a.send("promote bob"); bob.send("goto /area/lab/room/lab"); a.send("demote bob")
    out=bob.send("ask keeper about work")
    check("the keeper gives the quest", "quest log" in out or "Since you ask" in out)
    check("it is in the log", "Rat hunt" in bob.send("quests"))
    bob.send("promote" ) 
    out=bob.send("north")
    check("a closed door stops the player", "closed" in out)
    bob.send("open north"); out=bob.send("north")
    check("finishing the quest pays the administrator's reward", "Quest complete" in out)
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
