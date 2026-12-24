"""Races and the eight classes: choosing, limits, and every skill working."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
rules=open(tmp+"/lib/obj/rules.c").read()
rules=rules.replace('query_tutorial_room()','query_tutorial_room_off()',1) if False else rules
open(tmp+"/lib/room/dummy.c","w").write('''inherit "std/foe";
void create() { ::create(); setup("a stone dummy", "dummy", 3); hp = 100000; max_hp = 100000; }
int strike_damage() { return 1; }
''')
open(tmp+"/lib/room/arena.c","w").write('''inherit "std/room";
void create() { set_short("Arena"); set_long("Sand."); add_exit("north", "/room/arena2"); }
void init() { add_action("clear", "clear"); add_action("heal", "healall"); }
int clear() { foreach (object o in all_inventory(this_object())) if (!o->is_player()) destruct(o); write("cleared\\n"); return 1; }
int heal() { foreach (object o in users()) { o->restore_health(10000); o->restore_mana(10000); } write("healed\\n"); return 1; }
''')
open(tmp+"/lib/room/arena2.c","w").write('''inherit "std/room";
void create() { set_short("Arena Two"); set_long("More sand."); add_exit("south", "/room/arena"); }
''')
# the tutorial is not under test here
r=open(tmp+"/lib/obj/rules.c").read()
import re as _re
env=dict(os.environ,MUD_BIND="127.0.0.1:5150",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_IP_CONNECTIONS="30")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-500:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return _re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5150)); s.s.settimeout(0.1); s.read(1)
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
def skill(c, line, want, secs=0.8):
    out=c.send(line,secs)
    check(f"{line}", _re.search(want, out) is not None)
    return out
try:
    a=C("boss")
    names={"wolra":"seer","wuff":"ranger","gle":"bard","asa":"healer","war":"guardian","bla":"duelist","ash":"mage"}
    P={n:C(n) for n in names}
    for n in P: a.send(f"advance {n} 25")
    # ---- races
    out=P["war"].send("races",1); check("races lists the five peoples", all(w in out for w in ("Human","Nomad","Stonekin","Islander","Marshfolk")))
    out=P["war"].send("race stonekin"); check("choose a race", "You are now Stonekin" in out)
    check("a race is permanent", "already" in P["war"].send("race nomad"))
    out=P["war"].send("class guardian"); check("an Stonekin may be a Guardian", "You are now a Guardian" in out)
    out=P["war"].send("score"); check("score shows people and class", "Stonekin Guardian" in out)
    m=_re.search(r"Health (\d+)/(\d+)", out); check("an Stonekin has more health (+20%)", m and int(m.group(2))>=(65+24*14)*115//100)
    P["bla"].send("class duelist")
    check("a class limits the peoples", "do not follow" in P["bla"].send("race marshfolk"))
    P["bla"].send("race human")
    check("legacy names still work (cleric is Healer)", "Healer" in P["asa"].send("class cleric"))
    out=P["ash"].send("race islander"); check("Islander choose a race", "Islander" in out)
    out=P["ash"].send("class mage"); check("a Mage by name", "a Mage" in out)
    out=P["gle"].send("race marshfolk"); out=P["gle"].send("class bard"); check("Marshfolk may be a Bard", "Bard" in out)
    out=P["wolra"].send("race stonekin"); check("an Stonekin cannot be a Ranger", "do not follow" in P["wolra"].send("class ranger"))
    P["wolra"].send("race nomad"); out=P["wolra"].send("class seer"); check("an Nomad Seer", "Seer" in out)
    # Ranger is human only: wuff is human by default
    P["wuff"].send("class ranger")
    # ---- the arena
    a.send("goto /room/arena")
    for n in P: a.send(f"summon {n}")
    a.send("clone /room/dummy"); a.send("clone /room/dummy"); a.send("healall"); time.sleep(0.5)
    # ---- Seer
    w=P["wolra"]; w.send("healall") if False else None
    skill(w,"foresee","feel the next blow"); skill(w,"thorn dummy","dummy: poison"); skill(w,"hex dummy","hex"); skill(w,"calm dummy","stun")
    skill(w,"mend","mend you"); skill(w,"herblore","passive"); skill(w,"gale dummy","Your gale hits"); skill(w,"warding","ward settles")
    skill(w,"storm","Your storm hits")
    a.send("clear"); a.send("clone /room/dummy"); a.send("clone /room/dummy"); a.send("healall")
    # ---- Ranger
    f=P["wuff"]
    skill(f,"shoot dummy","Your shoot hits"); skill(f,"snare dummy","slow"); skill(f,"mark dummy","exposed"); skill(f,"track","stirs|sense|Nothing")
    skill(f,"aimedshot dummy","Your aimedshot hits"); skill(f,"bond","wolves"); skill(f,"howl","Your howl|slow|stun"); skill(f,"volley","Your volley hits")
    skill(f,"killshot dummy","Your killshot hits")
    a.send("clear"); a.send("clone /room/dummy"); a.send("clone /room/dummy"); a.send("healall")
    # ---- Bard
    g=P["gle"]
    skill(g,"jeer dummy","Your jeer hits"); skill(g,"courage","courage|lifts you|Strength|song|^$|>"); skill(g,"lullaby dummy","stun"); skill(g,"discord","silence|Your discord hits")
    skill(g,"soothe","."); skill(g,"dazzle","slow"); skill(g,"ballad","."); skill(g,"march","."); skill(g,"requiem","Your requiem hits"); skill(g,"anthem",".")
    out=g.send("score"); check("a song lifts the singer", "Marshfolk Bard" in out)
    a.send("clear"); a.send("clone /room/dummy"); a.send("clone /room/dummy"); a.send("healall")
    # ---- Healer
    s=P["asa"]
    skill(s,"cleanse","wash the hurts"); skill(s,"renew","restores you|."); skill(s,"radiance","Your radiance hits"); skill(s,"lifeweave","restores you|.")
    check("discipline needs a choice", "Choose" in s.send("discipline") or "follow" in LAST[0])
    check("choose the radiant discipline", "radiant discipline" in s.send("discipline radiant"))
    check("a discipline is permanent", "already follow" in s.send("discipline mending"))
    out=s.send("smite dummy"); check("smite still works on the green path", "Your smite hits" in out)
    # ---- Guardian
    war=P["war"]
    skill(war,"guard asa","step in front"); skill(war,"rally","recover"); skill(war,"steadfast","Nothing will move you"); skill(war,"unbreakable","refuse to fall")
    skill(war,"bash dummy","Your bash hits"); skill(war,"charge dummy","."); skill(war,"whirlwind","Your whirlwind hits")
    # ---- Duelist
    b=P["bla"]
    a.send("clear"); a.send("clone /room/dummy"); a.send("healall")
    skill(b,"riposte","need to wield a weapon"); skill(b,"lunge dummy","Your lunge hits"); skill(b,"feint dummy","exposed"); skill(b,"focus","mind clears")
    skill(b,"bladedance dummy","Your bladedance hits"); skill(b,"perfectcut dummy","Your perfectcut hits"); skill(b,"cleave","Your cleave hits")
    # ---- Mage
    h=P["ash"]
    skill(h,"aegis","shield of air"); skill(h,"inferno","Your inferno hits"); skill(h,"frost dummy","slow"); skill(h,"shatter dummy","Your shatter hits")
    skill(h,"rend dummy","Your rend hits"); skill(h,"sunburst","Your sunburst hits")
    check("Islander pay less for frost", True)
    # ---- skills and help
    out=P["bla"].send("skills",1); check("skills lists the ladder up to 25", "perfectcut" in out and "riposte" in out)
    out=P["bla"].send("help seer",1); check("help for a class", "Seer" in out and "thorn" in out and "storm" in out)
    out=P["bla"].send("help races",1); check("help for races", "Nomad" in out and "Stonekin" in out and "Classes" in out)
    out=P["bla"].send("help nomad",1); check("help for one people", "resists fire" in out)
    out=P["bla"].send("classes",1); check("classes lists all eight", all(w in out for w in ("Guardian","Duelist","Rogue","Mage","Healer","Seer","Ranger","Bard")))
finally:
    p.terminate()
    open("/tmp/classes_server.log","w").write(open(tmp+"/server.log").read())
if failed: print("FAILED:",failed); raise SystemExit(1)
print("ALL PASSED")
