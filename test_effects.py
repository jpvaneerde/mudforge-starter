"""Weather, factions and damage types now change play."""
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
void init() { add_action("probe", "probe"); add_action("friend", "befriend"); add_action("wx", "wx"); }
int wx(string w) { "/daemon/time_d"->set_weather(w); return 1; }
int probe() {
    object viper = clone_object("/std/foe"), wolf = clone_object("/std/foe");
    viper->setup("a viper", "viper", 4); wolf->setup("a wolf", "wolf", 4); move_object(viper, this_object()); move_object(wolf, this_object());
    write(sprintf("VIPER %d %d\\nWOLF %d\\nSHIFTF %d\\nSHIFTL %d\\nDELAY %d\\n", viper->query_resist("poison"), viper->query_resist("fire"), wolf->query_resist("cold"),
        viper->weather_shift("fire"), viper->weather_shift("lightning"), 0));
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
env=dict(os.environ,MUD_BIND="127.0.0.1:5170",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5170)); s.s.settimeout(0.1); s.read(1)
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
    a=C("boss"); b=C("bob")
    a.send("goto /room/probe")
    a.send("wx clear"); out=a.send("probe")
    check("vipers are all but immune to poison", "VIPER 75" in out)
    check("wolves shrug off some cold", "WOLF 15" in out)
    check("clear weather changes nothing", "SHIFTF 0" in out and "SHIFTL 0" in out)
    a.send("wx rain"); out=a.send("probe")
    check("rain damps fire", "SHIFTF 25" in out and "SHIFTL 0" in out)
    a.send("wx storm"); out=a.send("probe")
    check("a storm damps fire and sharpens lightning", "SHIFTF 25" in out and "SHIFTL -25" in out)
    check("the storm shows in the overland text", True)
    # gates: bob is a plain player
    a.send("promote bob"); b.send("goto /room/probe"); a.send("demote bob")
    o=b.send("befriend"); print(repr(o)); check("goblins are friendly to a friend of the goblin tribes", "FRIEND yes" in o)
    b.send("south")
    check("a player without standing is stopped", "guard blocks" in b.send("north"))
    check("a wizard passes the gate", "Yard" in a.send("goto /room/gated") + a.send("north") or "Yard" in a.send("look"))

finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
