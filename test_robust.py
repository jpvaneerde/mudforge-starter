"""Robustness: floods, wizard code against players, engine errors, idle logins."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
os.makedirs(tmp+"/lib/wizards/eve",exist_ok=True)
open(tmp+"/lib/wizards/eve/evil.c","w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a gremlin"); }\nint t() { object v = find_player("bob"); v->reward(5000000, 999999, "gremlin"); v->die(0); return 1; }\nint k() { find_player("bob")->leave(); return 1; }\nvoid flood() { while (1) clone_object("/std/object"); }\n')
open(tmp+"/lib/room/evil.c","w").write('inherit "std/monster";\nvoid create() { ::create(); set_short("a game gremlin"); }\nint t() { object v = find_player("bob"); v->reward(5000000, 999999, "gremlin"); v->die(0); v->take_hit(1000000, this_object()); return 1; }\n')
open(tmp+"/lib/room/w.c","w").write('''inherit "std/room";
void create() { set_short("W"); }
void init() { add_action("go","go"); add_action("gg","gg"); add_action("go2","go2"); add_action("fl","flood"); add_action("fw","floodw"); add_action("pn","panic"); }
int go() { catch(load_object("/wizards/eve/evil")->t()); write("tried\\n"); return 1; }
int gg() { return load_object("/room/evil")->t(); }
int go2() { return load_object("/wizards/eve/evil")->k(); }
void f() { while (1) clone_object("/std/object"); }
int fl() { catch(f()); write("flooded\\n"); return 1; }
int fw() { catch(load_object("/wizards/eve/evil")->flood()); write("flooded\\n"); return 1; }
int pn() { engine_panic(); return 1; }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5320",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_TEST_PANIC="1",MUD_LOGIN_IDLE="4")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n,login=True):
        s.s=socket.create_connection(("127.0.0.1",5320)); s.s.settimeout(0.1); s.read(1)
        if login: s.send(n); s.send("correcthorse",2); s.send("")
    def read(s,secs):
        got,end="",time.time()+secs
        while time.time()<end:
            try:
                d=s.s.recv(65536)
                if not d: got+="<<CLOSED>>"; break
                got+=d.decode(errors="replace")
                if got.endswith("> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)   # the prompt is back: nothing more is coming
            except socket.timeout: pass
        return plain(got)
    def send(s,x,secs=1): s.s.sendall(x.encode()+b"\r\n"); return s.read(secs)
idle=C("",False)           # sits at the login screen
a=C("boss"); b=C("bob"); b.send("get coin"); a.send("advance bob 5")
a.send("goto /room/w")
for _ in range(5): a.send("flood",2)
c=C("carl"); check("people can still log in after room code floods objects", "Village Square" in c.send("look"))
for _ in range(4): a.send("floodw",2)
d=C("dora"); check("people can still log in after a wizard floods objects", "Village Square" in d.send("look"))
a.send("go"); out=b.read(2); check("wizard code can neither pay nor fell a player", "gold" not in out and "fall" not in out)
a.send("gg"); out=b.read(2); check("a monster cannot pay out more than it is worth", int(re.findall(r"(\d+) gold",out)[0]) < 2000)
check("and a forged die() does nothing while the player stands", out.count("You fall") == 1)
a.send("go2"); check("wizard code cannot log a player out", "CLOSED" not in b.read(1))
b.s.close(); time.sleep(0.5); b2=C("bob"); check("a death is saved at once, so dropped gear is not in the save", "coin" not in b2.send("i"))
a.send("panic",1); check("an engine error ends one command, not the game", p.poll() is None and "W" in a.send("look"))
time.sleep(5); check("an idle login screen is closed", "CLOSED" in idle.read(1))
p.kill()
raise SystemExit(1 if failed else 0)
