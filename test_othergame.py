"""Another game entirely, built only from data and area files: a space station with its own peoples, classes, skills, damage types,
attributes, armour slots, hands and directions, and every optional system off. It must play from start to finish, and nothing of the
demo game may show through. If this test fails, something that belongs in data has been written into code."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); T=tmp+"/lib"
shutil.copytree("lib",T,ignore=shutil.ignore_patterns("data"))
testworld.install(T)
def w(p,t):
    os.makedirs(os.path.dirname(T+p),exist_ok=True); open(T+p,"w").write(t)
shutil.rmtree(T+"/area",ignore_errors=True)
w("/etc/classes.txt","pilot|Pilot|50|10|20|4|100|reflex=3||||flies things\nmedic|Medic|45|9|30|6|100|tech=3|caster|||patches people\n")
w("/etc/races.txt","android|Android|10|0|laser=30|pilot,medic|tech=2|||built, not born\nmartian|Martian|0|5||pilot,medic|reflex=1|||red and wiry\n")
w("/etc/skills.txt","zap|pilot|1|3|4|fire a beam|beam\npatch|medic|1|4|4|patch a wound|healing\nflee|*|1|0|10|run away|\n")
w("/etc/skill_effects.txt","zap|foe|dmg 5 + level * 2 + strength||\npatch|ally|heal 8 + tech||hurt\nflee|self|flee||\n")
w("/etc/disciplines.txt","")
w("/etc/damage_types.txt","laser|zap,beam\nemp|pulse\n")
w("/etc/resistances.txt","drone|laser=20,emp=-50\n")
w("/etc/body.txt","attribute|strength|hits\nattribute|reflex|dodges\nattribute|tech|energy\nslot|helmet|\nslot|suit|\nslot|boots|\nhands|4|\n")
r=open(T+"/etc/rules.txt").read()
r=re.sub(r"attr_strike_percent\|.*","attr_strike_percent|100 + strength - 10",r); r=re.sub(r"attr_slip_percent\|.*","attr_slip_percent|reflex - 10",r)
r=re.sub(r"attr_regen_percent\|.*","attr_regen_percent|100",r); r=re.sub(r"attr_hp_percent\|.*","attr_hp_percent|100",r); r=re.sub(r"attr_mana_percent\|.*","attr_mana_percent|100 + tech",r)
w("/etc/rules.txt",r+"\nshop_faction|none\n")
w("/etc/directions.txt","fore|aft|f||\naft|fore|a||\nport|starboard|p||\nstarboard|port|sb||\n")
shutil.rmtree(T+"/systems")     # no optional system at all: the folders are simply not there
for f in("zones.txt","places.csv","entries.txt","fauna.txt","terrain.txt","zonemap.txt","terrain_text.txt","givers.txt","ships.txt"): w("/map/"+f,"")
g=open(T+"/etc/game.txt").read(); g=re.sub(r"(feature_(?!classes|races|levels|shops)\w+)\|on",r"\1|off",g)
g=re.sub(r"(?m)^(staff_room|tutorial_room|start_room|raid_rooms|raid_boss|tinker_wares|inn_wares|name|weather)\|.*\n","",g)
w("/etc/game.txt",g+"\nname|Station Nine\nstart_room|/area/nine/room/bridge\nweather|clear,ion_storm\n")
A="/area/nine/"
w(A+"room/bridge.c",'inherit "std/room";\nvoid create(){ set_short("The Bridge"); set_long("Screens glow."); add_exit("aft","/area/nine/room/corridor"); add_item("/area/nine/item/visor"); add_item("/area/nine/item/blaster");}\nvoid init(){ add_action("probe","probe"); }\nint probe(){ write("LASER=" + this_player()->query_resist("laser") + "\\n"); return 1; }\n')
w(A+"room/corridor.c",'inherit "std/room";\nvoid create(){ set_short("A Corridor"); set_long("Cold metal."); add_exit("fore","/area/nine/room/bridge"); add_exit("port","/area/nine/room/dock"); set_prop("outdoors",1); add_item("/area/nine/mob/drone");}\n')
w(A+"room/dock.c",'inherit "std/shop";\nvoid create(){ set_short("The Dock"); set_long("A vending wall."); add_exit("starboard","/area/nine/room/corridor"); add_stock("/area/nine/item/visor");}\n')
w(A+"item/visor.c",'inherit "std/armour";\nvoid create(){ set_short("a visor"); set_ids(({"visor"})); slot="helmet"; points=1; value=2; set_resist("laser",10);}\n')
w(A+"item/blaster.c",'inherit "std/weapon";\nvoid create(){ set_short("a blaster"); set_ids(({"blaster"})); set_damage(6); value=2;}\n')
w(A+"mob/drone.c",'inherit "std/foe";\nvoid create(){ ::create(); setup("a drone","drone",1); }\n')
# a start room that will not compile, for the last part
w(A+"room/broken.c",'inherit "std/room";\nvoid create(){ set_short("Broken"); this_is_not_a_function(); }\n')

r=subprocess.run([sys.executable,"tools/check_data.py",T],capture_output=True,text=True)
failed=[]
def check(what, ok, seen=""):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok:
        failed.append(what); print(seen[-700:])
check("check_data.py accepts the other game's files", r.returncode==0, r.stdout+r.stderr)

def start():
    env=dict(os.environ,MUD_BIND="127.0.0.1:5460",MUD_LIB=T,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
    p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
    return p
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5460)); s.s.settimeout(0.1); s.read(1)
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

p=start()
seen=""
def say(c,x,secs=1.0):
    global seen
    out=c.send(x,secs); seen+=out; return out
try:
    c=C("tester"); seen+=c.hello
    check("a new character starts in the start room", "Bridge" in say(c,"look"))
    check("classes lists the game's classes with no race called human", "Pilot" in say(c,"classes"))
    check("a class can be chosen before a race", "went wrong" not in say(c,"class pilot"))
    say(c,"race android")
    out=say(c,"probe"); check("the race's resistances apply with ascend off", "LASER=30" in out, out)
    say(c,"get visor"); say(c,"wear visor"); say(c,"get blaster"); say(c,"wield blaster")
    out=say(c,"inventory")
    check("the game's own number of hands is shown", "Hands free: 3 of 4" in out, out)
    say(c,"aft"); out=say(c,"kill drone",9)
    check("fighting works", "drone" in out, out)
    # nobody walks out of a fight for certain, so see it through first
    until=time.time()+90
    while "You gain" not in out and time.time()<until:
        time.sleep(2); out+=say(c,"")
    check("the drone is destroyed", "You gain" in out, out)
    say(c,"look"); check("the game's own directions work", "Dock" in say(c,"port"))
    check("the shop works", "visor" in say(c,"list"))
    out=say(c,"commands",2)
    check("commands lists nothing of the switched-off systems", not re.search(r"\b(auction|balance|trade|craft|house|clan|mail|ascend|quests|reputation|achievements)\b",out), out)
    check("commands names the game's directions, not north", "north" not in out and "fore" in out, out)
    for topic in ("bank","housing","clans","quests","crafting","trading","auctions","post"):
        out=say(c,"help "+topic); check("no help topic for a system that is off (%s)"%topic, "No help on" in out, out)
    out=say(c,"help attributes",2)
    check("help on attributes lists the game's own", "Strength" in out and "Might" not in out, out)
    out=say(c,"help basics",2)
    check("help on basics has the game's directions and hands", "starboard" in out and "4 hands" in out, out)
    say(c,"quit")
    c=C("tester")
    out=say(c,"probe"); check("resistances are still there after logging in again (gear is left behind on quitting)", "LASER=30" in out, out)
    check("nothing went wrong on the way", "went wrong" not in seen, seen)
    for word in ("Might","Agility","Intellect","guardian","channeler","village"):
        check("nothing of the demo game shows (%s)"%word, word not in seen, seen)
finally:
    p.terminate(); p.wait()
# the start room no longer loads: newcomers must still end up somewhere
g=open(T+"/etc/game.txt").read().replace("start_room|/area/nine/room/bridge","start_room|/area/nine/room/broken")
w("/etc/game.txt",g+"staff_room|/area/nine/room/corridor\n")
p=start()
try:
    c=C("newcomer")
    out=c.send("look")
    check("a broken start room does not strand a newcomer", "Corridor" in out, c.hello+out)
finally:
    p.terminate()
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
