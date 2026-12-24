"""Monsters, weapons and armour follow the levelling settings in /obj/rules."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
def run(max_level, port):
    tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
    testworld.install(tmp+"/lib")
    r=open(tmp+"/lib/obj/rules.c").read(); r=r.replace("int max_level = 25;","int max_level = %d;"%max_level,1)
    open(tmp+"/lib/obj/rules.c","w").write(r)
    def _rt(**kw):   # rules.txt overrides the defaults in rules.c, so tests change the numbers there
        import re as _re
        _p=tmp+"/lib/etc/rules.txt"; _s=open(_p).read()
        for _k,_v in kw.items():
            _s,_n=_re.subn(r"^"+_k+r"\|\d+",_k+"|"+str(_v),_s,flags=_re.M); assert _n==1,_k
        open(_p,"w").write(_s)
    _rt(max_level=max_level)
    open(tmp+"/lib/room/probe.c","w").write('''inherit "std/room";
void create() { set_short("Probe"); set_long("."); }
void init() { add_action("probe", "probe"); }
int probe() {
    object ogre = clone_object("/area/testworld/mob/ogre"), rat = clone_object("/area/testworld/mob/brown_rat");
    object dagger = clone_object("/area/testworld/item/sharp_dagger"), jerkin = clone_object("/area/testworld/item/leather_jerkin");
    write(sprintf("OGRE level %d hp %d xp %d gold %d\\nRAT level %d hp %d\\nDAGGER %d\\nJERKIN %d\\nXP10 %d\\nANTHEM %d\\nCHARGE %d\\n", ogre->query_level(), ogre->query_hp(),
        ogre->query_xp_value(), ogre->query_gold_value(), rat->query_level(), rat->query_hp(), dagger->query_damage(), jerkin->query_armour_points(), "/obj/rules"->xp_for(10), this_player()->query_skill_table()["anthem"][1], this_player()->query_skill_table()["charge"][1]));
    return 1;
}
''')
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
    send(""); send("boss"); send("correcthorse",2); send("",1.5); send("skip",1)
    send("goto /room/probe",1); out=send("probe",1)
    p.kill(); shutil.rmtree(tmp)
    return {k:[int(x) for x in re.findall(r"\d+",v)] for k,v in re.findall(r"^([A-Z0-9]+) (.*)$",out,re.M)}
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
a=run(25,5340); b=run(50,5341); c=run(10,5342); d=run(200,5343)
print(a); print(b); print(c)
check("standard game: the ogre is level 16", a["OGRE"][0]==16 and a["OGRE"][1]==12+9*16)
check("standard game: dagger and jerkin are as written", a["DAGGER"][0]==6 and a["JERKIN"][0]==2)
check("a game twice as long: the ogre is level 32 with matching health", b["OGRE"][0]==32 and b["OGRE"][1]==12+9*32)
check("a game twice as long: monsters pay by level", b["OGRE"][2]==10+5*32 and b["OGRE"][3]==2*32)
check("a game twice as long: weapons and armour double", b["DAGGER"][0]==12 and b["JERKIN"][0]==4)
check("a game of ten levels: the ogre is level 7, the rat still level 1", c["OGRE"][0]==7 and c["RAT"][0]==1)
check("a game of ten levels: weapons shrink but never to nothing", c["DAGGER"][0]==2 and c["JERKIN"][0]>=1)
check("skills unlock at the same share of the game: standard", a["ANTHEM"][0]==25 and a["CHARGE"][0]==3)
check("a game twice as long: skills unlock twice as late", b["ANTHEM"][0]==50 and b["CHARGE"][0]==5)
check("a game of ten levels: skills unlock sooner, never below 1", c["ANTHEM"][0]==10 and 1<=c["CHARGE"][0]<3)
check("a game of two hundred levels: the weakest foe is still level 1, and the first level takes a fight", d["RAT"][0]==1 and d["XP10"][0]>=9*15)
if failed: print("FAILED",failed); raise SystemExit(1)
print("ALL PASSED")
