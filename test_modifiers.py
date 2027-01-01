"""Monster modifiers (set_mod), the formula calculator, and the medit mod field."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
os.makedirs(tmp+"/lib/room",exist_ok=True)
open(tmp+"/lib/room/modded.c","w").write('''inherit "std/foe";
void create() { ::create(); setup("a stone ogre", "ogre", 16); set_mod("level", 2); set_mod("hp", 150); set_mod("damage", 50); set_mod("xp", 200); set_mod("gold", 50); }
''')
open(tmp+"/lib/room/adaptive.c","w").write('''inherit "std/foe";
void create() { ::create(); setup("an adaptive ogre", "ogre", 16); set_mod("hp", "100 + plevel * 10"); set_mod("level", "players"); set_mod("xp", "sqrt(pxp)"); set_mod("damage", 0); }
''')
open(tmp+"/lib/room/onemod.c","w").write('''inherit "std/foe";
void create() { ::create(); setup("an ogre", "ogre", 16); set_mod("damage", 80); }
''')
open(tmp+"/lib/room/probe.c","w").write('''inherit "std/room";
void create() { set_short("Probe"); set_long("."); }
void init() { add_action("probe", "probe"); add_action("calc", "calc"); }
int probe() {
    object a = clone_object("/room/modded"), b = clone_object("/room/adaptive"), plain = clone_object("/area/testworld/mob/ogre"), one = clone_object("/room/onemod");
    write(sprintf("ONE %d %d %d %d %d\\n", one->query_level(), one->query_max_hp(), one->query_xp_value(), one->query_gold_value(), one->query_damage_pct()));
    write(sprintf("PLAIN %d %d %d %d\\nMODDED %d %d %d %d %d\\n", plain->query_level(), plain->query_max_hp(), plain->query_xp_value(), plain->query_gold_value(),
        a->query_level(), a->query_max_hp(), a->query_xp_value(), a->query_gold_value(), a->query_damage_pct()));
    write(sprintf("BEFORE %d %d\\n", b->query_level(), b->query_max_hp()));
    move_object(b, this_object());
    b->attack(this_player());
    write(sprintf("ADAPTED %d %d %d players %d plevel %d\\n", b->query_level(), b->query_max_hp(), b->query_xp_value(), 1, this_player()->query_level()));
    return 1;
}
int calc(string arg) {
    mapping v = ([ "level": 10, "plevel": 5, "pxp": 10000, "players": 2, "maxlevel": 25 ]);
    int n = "/daemon/formula_d"->calc(arg, v);
    write("CALC " + n + " [" + "/daemon/formula_d"->query_error() + "]\\n");
    return 1;
}
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5260",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=open(tmp+"/server.log","w"),stderr=subprocess.STDOUT); time.sleep(1.5)
s=socket.create_connection(("127.0.0.1",5260)); s.settimeout(0.2)
def send(x,secs=0.7):
    s.sendall(x.encode()+b"\r\n"); got,end=b"",time.time()+secs
    while time.time()<end:
        try:
            got+=s.recv(65536)
            if got.endswith(b"> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)   # the prompt is back
        except socket.timeout: pass
    return re.sub("\x1b\\[[0-9;]*m","",got.decode(errors="replace"))
failed=[]
def check(what, ok, shown=""):
    print(("ok - " if ok else "FAIL - ")+what+("" if ok else "   "+repr(shown)[-300:]))
    if not ok: failed.append(what)
try:
    send(""); send("boss"); send("correcthorse",2); send("",1.5); send("skip",1)
    send("goto /room/probe",1); out=send("probe",1.5)
    def nums(tag): m=re.search(tag+r" ([\d ]+)",out); return [int(x) for x in m.group(1).split()] if m else []
    plain,mod=nums("PLAIN"),nums("MODDED")
    check("a plain ogre is level 16 as written", plain[:2]==[16,156], out)
    check("one thing that is set leaves the others as they are", nums("ONE")==plain+[80], out)
    check("level +2 gives level 18", mod[0]==18, out)
    check("health follows the level, then 150 percent", mod[1]==(156*(12+9*18)//(12+9*16))*150//100, out)
    check("experience follows the level, then 200 percent", mod[2]==plain[2]*(10+5*18)//(10+5*16)*200//100, out)
    check("gold follows the level, then 50 percent", mod[3]==plain[3]*18//16*50//100, out)
    check("damage 50 percent is kept", mod[4]==50, out)
    before=nums("BEFORE"); ad=nums("ADAPTED"); lvl=int(re.search(r"plevel (\d+)",out).group(1))
    check("a formula monster is neutral until a fight starts", before[0]==16 and before[1]==156, out)
    check("once attacked it works out the player's level and who is there", ad[0]==16+1 and ad[2]==0 and ad[1]==(156*(12+9*17)//(12+9*16))*(100+lvl*10)//100, out)
    # formula calculator
    def calc(f):
        r=send("calc "+f); m=re.search(r"CALC (-?\d+) \[(.*)\]",r); return (int(m.group(1)),m.group(2)) if m else None
    check("arithmetic and precedence", calc("2 + 3 * 4")==(14,""))
    check("brackets and names", calc("(plevel + 1) * 2")==(12,""))
    check("decimals are rounded", calc("level * 0.25")==(3,"") and calc("level * 0.24")==(2,""))
    check("min, max, abs, floor, sqrt", calc("max(3, min(9, 5))")==(5,"") and calc("abs(0 - 7)")==(7,"") and calc("floor(2.9)")==(2,"") and calc("sqrt(pxp)")==(100,""))
    check("division", calc("pxp / 4")==(2500,""))
    check("division by zero is an error, not a crash", calc("1 / 0")[1]!="")
    check("an unknown name is an error", "unknown name" in calc("level + coins")[1])
    check("a missing bracket is an error", calc("(1 + 2")[1]!="")
    check("garbage is an error", calc("1 + * 2")[1]!="")
    check("a very long formula is refused", calc("1+"*100+"1")[1]!="")
    # medit
    out=send("medit new bat",1); out=send("medit bat mod hp 100 + plevel * 2",1)
    check("medit takes a formula", "Done" in out, out)
    check("medit refuses a broken formula", "does not work" in send("medit bat mod hp 100 + nonsense"))
    check("medit takes a number", "Done" in send("medit bat mod damage 80"))
    check("medit refuses a silly number", "out of range" in send("medit bat mod damage 5000"))
    out=send("medit bat",1); check("the modifiers are listed", "mods" in out and "damage 80" in out and "plevel" in out, out)
    f=open(tmp+"/lib/area/built/mob/bat.c").read() if os.path.exists(tmp+"/lib/area/built/mob/bat.c") else ""
    check("the file has the set_mod calls", 'set_mod("damage", 80);' in f and 'set_mod("hp", "100 + plevel * 2");' in f, f)
    check("and it loads", "Cloned" in send("clone /area/built/mob/bat",1), f)
    check("a modifier can be removed", "Done" in send("medit bat mod damage none") and "damage 80" not in send("medit bat",1))
    check("help for builders", "set_mod" in send("help modifiers",1))
finally:
    p.kill()
if failed: print("FAILED",failed); raise SystemExit(1)
print("ALL PASSED")
