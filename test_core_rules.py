"""The core rules as data: formulas, weapon damage types, coins, resource pools, a second class, skill ranks, death rules, and a game
with no classes, races or levels."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
tmp=tempfile.mkdtemp()
failed=[]
def check(what, ok, seen=""):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok:
        failed.append(what); print(seen[-700:])
ROOM="""inherit "std/room";
void create(){ set_short("The Arena"); set_long("Sand."); add_item("/area/t/item/torchblade"); add_item("/area/t/mob/brute"); }
void init(){ add_action("die","die"); add_action("show","show"); }
int die(){ this_player()->suffer(99999, this_player(), "bleed"); return 1; }
int show(){ object p=this_player(); write("POOLS rage=" + p->query_pool("rage") + " ammo=" + p->query_pool("ammo") + " GOLD=" + p->query_gold() + " XP=" + p->query_xp() + " LEVEL=" + p->query_level() + "\\n"); return 1; }
"""
BLADE="""inherit "std/weapon";
void create(){ set_short("a torchblade"); set_ids(({"torchblade"})); set_damage(4); set_damage_type("fire"); }
"""
BRUTE="""inherit "std/foe";
void create(){ ::create(); setup("a brute","brute",1); set_resist("fire",50); }
"""
def build(name, rules, game, extra={}):
    lib=tmp+"/"+name
    shutil.copytree("lib",lib,ignore=shutil.ignore_patterns("data"))
    testworld.install(lib)
    def w(p,t,mode="w"):
        os.makedirs(os.path.dirname(lib+p),exist_ok=True); open(lib+p,mode).write(t)
    w("/area/t/room/arena.c",ROOM); w("/area/t/item/torchblade.c",BLADE); w("/area/t/mob/brute.c",BRUTE)
    g=open(lib+"/etc/game.txt").read()
    g=re.sub(r"(?m)^(tutorial_room|start_room|max_classes|skill_ranks|feature_classes|feature_races|feature_levels)\|.*\n","",g)
    w("/etc/game.txt",g+"start_room|/area/t/room/arena\n"+game)
    r=open(lib+"/etc/rules.txt").read()
    for line in rules.splitlines():
        r=re.sub(r"(?m)^%s\|.*\n"%line.split("|")[0],"",r)
    w("/etc/rules.txt",r+rules)
    for path,text in extra.items():
        w(path,text[1:] if text.startswith("+") else text,"a" if text.startswith("+") else "w")
    r=subprocess.run([sys.executable,"tools/check_data.py",lib],capture_output=True,text=True)
    check("check_data.py accepts the %s game"%name, r.returncode==0, r.stdout+r.stderr)
    return lib
def start(lib):
    env=dict(os.environ,MUD_BIND="127.0.0.1:5470",MUD_LIB=lib,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
    p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
    return p
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5470)); s.s.settimeout(0.1); s.read(1)
        s.send(n); s.send("correcthorse",2); s.hello=s.send("")
    def read(s,secs):
        got,end="",time.time()+secs
        while time.time()<end:
            try:
                d=s.s.recv(65536)
                if not d: break
                got+=d.decode(errors="replace")
                if got.endswith("> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)
            except socket.timeout: pass
        return re.sub("\x1b\\[[0-9;]*m","",got).replace("\r","")
    def send(s,x,secs=0.8): s.s.sendall(x.encode()+b"\r\n"); return s.read(secs)

def say(c,x,secs=1.0): return c.send(x,secs)

lib=build("rich",
    "critical_one_in|0\nmonster_health|24\nxp_per_kill|7\ndeath_drop|carried\ndeath_wake|here\n",
    "max_classes|2\nskill_ranks|on\n",
    {"/etc/coins.txt":"crown|100|crown|crowns\nmark|10|mark|marks\nbit|1|bit|bits\n",
     "/etc/pools.txt":"+rage|rage|rp|empty|100|0|10|5|\nammo|ammo|am|full|5|0|||\n",
     "/etc/skills.txt":"+smash|guardian|1|5 rage|0|a furious blow|\nshoot|guardian|1|2 ammo|0|a shot|\n",
     "/etc/skill_effects.txt":"+smash|foe|dmg 1||\nshoot|foe|dmg 1||\n"})
p=start(lib)
try:
    c=C("boss")
    out=say(c,"class guardian")+say(c,"class mage")
    check("a second class can be taken", out.count("You are now") == 2, out)
    out=say(c,"class seer"); check("but not a third", "already" in out, out)
    out=say(c,"show"); check("an empty pool starts empty and a full one full", "rage=0 ammo=5" in out, out)
    out=say(c,"score"); check("the pools are in the score", "rage 0/100" in out and "ammo 5/5" in out, out)
    say(c,"setgold boss 12g3s") ; say(c,"setgold boss 1234")
    out=say(c,"score"); check("money reads as the game's coins", "12 crowns 3 marks 4 bits" in out, out)
    say(c,"get torchblade"); say(c,"wield torchblade")
    out=say(c,"smash brute"); check("a skill costs its own pool", "Not enough rage" in out, out)
    out=say(c,"shoot brute"); out+=say(c,"show"); check("ammo is spent", "ammo=3" in out, out)
    out+=say(c,"",5); got=say(c,"show")
    check("rage builds up from blows", re.search(r"rage=([1-9]\d*)",got) is not None, got)
    check("a weapon's blows have its damage type", "resists fire" in out, out)
    until=time.time()+90
    while "You gain" not in out and time.time()<until:
        time.sleep(2); out+=say(c,"")
    check("monster health and experience follow the formulas", "You gain 7 experience" in out, out)
    say(c,"drop torchblade"); say(c,"get torchblade"); say(c,"wield torchblade")
    out=say(c,"die"); check("you fall", "fall" in out.lower(), out)
    out=say(c,"release"); out+=say(c,"inventory")
    check("death_drop carried keeps what you wield", "torchblade (wielded)" in out, out)
finally:
    p.terminate(); p.wait()

lib=build("plain",
    "critical_one_in|0\nhit_percent|0\npermadeath|on\n",
    "feature_classes|off\nfeature_races|off\nfeature_levels|off\n")
p=start(lib)
try:
    c=C("boss")
    out=say(c,"score"); check("no class, race or level in the score", "Level" not in out and "Human" not in out and "adventurer" not in out, out)
    out=say(c,"class guardian")+say(c,"race human"); check("no class or race commands", out.count("went wrong")==0 and "You are now" not in out, out)
    say(c,"setgold boss 50")
    out=say(c,"bash brute",4); check("any skill can be used, and hit_percent decides blows", "You miss" in out and "bash" in out, out)
    out=say(c,"die"); out+=say(c,"release"); check("permadeath starts the character over", "begin again" in out, out)
    out=say(c,"show"); check("the purse is gone with the old life", "GOLD=0 " in out and "LEVEL=1" in out, out)
finally:
    p.terminate()
for name in ("rich","plain"):
    path=tmp+"/"+name+"/errors.log"
    text=open(path).read() if os.path.exists(path) else ""
    check("no errors in the %s game"%name, not text, text)
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
