"""Inn: potions, bag, locker limits and the admin's locker view."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }').replace("int locker_slots = 50;","int locker_slots = 10;"))
assert "int locker_slots = 50;" in _t
def _rt(**kw):   # rules.txt overrides the defaults in rules.c, so tests change the numbers there
    import re as _re
    _p=tmp+"/lib/etc/rules.txt"; _s=open(_p).read()
    for _k,_v in kw.items():
        _s,_n=_re.subn(r"^"+_k+r"\|\d+",_k+"|"+str(_v),_s,flags=_re.M); assert _n==1,_k
    open(_p,"w").write(_s)
_rt(locker_slots=10)
open(tmp+"/lib/room/purse.c","w").write('''inherit "std/room";
void create() { set_short("Purse"); }
void init() { add_action("rich","rich"); add_action("hurt","hurt");  }
int hurt() { this_player()->take_hit(20, this_object()); return 1; }
int rich() { load_object("/room/payer")->pay(this_player()); return 1; }
''')
open(tmp+"/lib/room/payer.c","w").write('''inherit "std/monster";
void create() { ::create(); set_short("a payer"); }
void pay(object p) { p->reward(0, 100, "test"); }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5220",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5220)); s.s.settimeout(0.1); s.read(1)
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
    a=C("boss"); b=C("bob"); a.send("promote bob")
    b.send("goto /room/purse")
    for _ in range(25): b.send("rich",0.15)
    b.send("goto /area/testworld/room/inn")
    check("inn shows what is for sale", "potion" in b.send("list") and "bag" in b.send("list"))
    b.send("goto /room/purse"); b.send("hurt"); b.send("goto /area/testworld/room/inn")
    b.send("buy healing potion"); out=b.send("drink healing potion")
    check("a healing potion heals", "Warmth" in out and "Health 50/50" in b.send("i"))
    b.send("goto /room/purse"); b.send("hurt"); b.send("goto /area/testworld/room/inn")
    b.send("buy healing potion"); out=b.send("drink healing potion")
    check("a second potion has to wait", "can't drink another health potion" in out)
    b.send("buy mana potion")
    out=b.send("i"); check("potions held in hands", "Hands free: 0 of 2" in out)
    out=b.send("buy bag"); check("a bag takes no hand", "You buy a leather bag" in out and "Hands free: 0" in b.send("i"))
    check("buying with full hands puts it in the bag", "put it in your bag" in b.send("buy greater mana"))
    check("only one bag", "already carry a bag" in b.send("buy bag"))
    out=b.send("i"); check("the bag shows its contents", "(1 of 10" in out and "      a greater mana potion" in out)
    check("the bag can be looked into", "greater mana potion" in b.send("look in bag"))
    for i in range(9): b.send("buy greater mana",0.2)
    check("a bag holds ten", "(10 of 10" in b.send("i"))
    out=b.send("buy greater mana"); check("a full bag and full hands refuse", "hands are full" in out)
    # things in the bag can be stored without taking them out; the locker holds ten
    out=b.send("store greater mana",1.5); check("storing is free", "gold" not in out and "lock away" in out)
    for i in range(9): b.send("store greater mana",0.3)
    check("ten things in the locker", "(10 of 10" in b.send("locker"))
    b.send("buy greater mana"); out=b.send("store greater mana")
    check("an eleventh is refused", "locker is full" in out)
    check("the locker can be read away from the inn", "(10 of 10" in b.send("goto /area/testworld/room/village_square") + b.send("locker"))
    check("admin sees a locker (online)", "greater mana potion" in a.send("lockerof bob"))
    check("only the admin can", "greater" not in b.send("lockerof bob"))
    # hands: a two-handed weapon leaves no hand free
    b.send("goto /room/purse")
    for w in ("healing potion", "mana potion", "greater mana potion"): b.send("drop "+w,0.4)
    a.send("goto /room/purse")
    a.send("clone /area/testworld/item/quarter_staff"); a.send("clone /area/testworld/item/sharp_dagger"); a.send("clone /area/testworld/item/leather_cap")
    a.send("get staff"); a.send("get dagger"); a.send("get cap"); a.send("drop staff"); a.send("drop dagger"); a.send("drop cap")
    b.send("get staff"); check("a two-handed weapon needs both hands", "You wield" in b.send("wield staff"))
    out=b.send("get dagger"); check("with a two-handed weapon nothing more can be carried", "hands are full" in out)
    check("but it can go straight into the bag", "You put a sharp dagger in a leather bag" in b.send("put dagger in bag"))
    check("or be worn from the floor", "You wear a leather cap" in b.send("wear cap"))
    out=b.send("unwield staff"); check("unwielding a two-handed weapon frees a hand", "1 of 2 hands free" in out)
    a.send("clone /area/testworld/item/talking_sword"); a.send("get sword"); a.send("drop sword"); b.send("get dagger from bag"); b.send("get sword")
    out=b.send("wield dagger"); check("a one-handed weapon leaves one hand", "You wield" in out)
    out=b.send("wield staff"); check("a second hand is not enough for a staff while carrying", "both hands" in out)
    b.send("quit anyway"); time.sleep(1)
    out=a.send("lockerof bob",1.5)
    check("admin sees a locker (offline)", out.count("greater mana potion") == 10)
    check("a missing player is reported", "no such player" in a.send("lockerof nobody"))
finally:
    p.kill(); shutil.rmtree(tmp)
raise SystemExit(1 if failed else 0)
