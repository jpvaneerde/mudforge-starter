"""Fog hides the land: a smaller map, no scan, no named places, creatures lose you."""
import os,re,shutil,subprocess,tempfile
import testworld
from testworld.client import Client
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
testworld.no_tutorial(tmp + "/lib")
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
env=dict(os.environ,MUD_BIND="127.0.0.1:5200",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
class C(Client):
    port, wait = 5200, 0.6
try:
    a=C("boss")
    a.send("goto /room/probe"); a.send("wx clear")
    a.send("goto /world/9_11")
    out=a.send("look"); check("in clear weather the square names the places near it", "day's walk" in out)
    clear_map=a.send("map")
    check("in clear weather the map is wide and has no fog note", "Fog hides" not in clear_map)
    a.send("goto /room/probe"); a.send("wx fog"); a.send("goto /world/9_11")
    out=a.send("look")
    check("in fog the square says so", "Fog hides everything" in out)
    check("in fog the near places are hidden", "day's walk" not in out)
    fog_map=a.send("map")
    check("in fog the map says how little shows", "Fog hides the land" in fog_map)
    check("in fog the map still names the zone", "(levels" in fog_map)
    check("in fog the map window is smaller", fog_map.count("\n") < clear_map.count("\n"))
    a.send("goto /room/probe")
    check("scan in outdoor fog shows nothing", "Fog hides whatever lies nearby" in a.send("scan"))
    a.send("wx clear")
    check("scan works again when it clears", "Fog hides whatever" not in a.send("scan"))
    # creatures lose you in fog: they strike less often than in clear weather
    a.send("wx clear"); clear_hits=int(re.search(r"HITS (\d+)",a.send("pounces")).group(1))
    a.send("wx fog"); fog_hits=int(re.search(r"HITS (\d+)",a.send("pounces")).group(1))
    check(f"in clear weather every creature strikes ({clear_hits}/40)", clear_hits>=36)
    check(f"in fog a good share lose you ({fog_hits}/40)", 8<=fog_hits<=32)
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
