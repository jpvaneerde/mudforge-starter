"""Houses, rent and eviction, claim box, clans and clan hall, furniture, titles and colours, pets."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
# the real prices are a share of a play day worth thousands; the test makes a day worth 100 gold
r=open(tmp+"/lib/obj/rules.c").read()
r=r.replace("int play_day() { return gold_after(180 * play_hours_per_day) / 180; }","int play_day() { return 100; }")
for a,b in (("house_days = 90","house_days = 2"),("house_rent_pm = 1000","house_rent_pm = 250"),("hall_days = 600","hall_days = 20"),
            ("hall_rent_pm = 4000","hall_rent_pm = 1500"),("clan_days = 6","clan_days = 5"),("pet_days = 30","pet_days = 4"),("colour_days = 4","colour_days = 4")):
    assert a in r, a
    r=r.replace(a,b)
open(tmp+"/lib/obj/rules.c","w").write(r)
def _rt(**kw):   # rules.txt overrides the defaults in rules.c, so tests change the numbers there
    import re as _re
    _p=tmp+"/lib/etc/rules.txt"; _s=open(_p).read()
    for _k,_v in kw.items():
        _s,_n=_re.subn(r"^"+_k+r"\|\d+",_k+"|"+str(_v),_s,flags=_re.M); assert _n==1,_k
    open(_p,"w").write(_s)
_rt(house_days=2,house_rent_pm=250,hall_days=20,hall_rent_pm=1500,clan_days=5,pet_days=4,colour_days=4)
# a test room that pays gold, and a lever to move rent due dates (the real timing is days)
open(tmp+"/lib/room/purse.c","w").write('''inherit "std/room";
void create() { set_short("Purse"); }
void init() { add_action("rich","rich"); add_action("late","late"); add_action("hour","hour"); add_action("lateclan","lateclan"); }
int lateclan(string days) { int n; sscanf(days, "%d", n); "/systems/housing/housing_d"->test_shift_clan("c:iron wolves", n); return 1; }
int rich() { load_object("/room/payer")->pay(this_player()); return 1; }
int late(string days) { int n; sscanf(days, "%d", n); "/room/shift"->shift(this_player()->query_name(), n); return 1; }
int hour() { "/systems/housing/housing_d"->hourly(); return 1; }
''')
open(tmp+"/lib/room/payer.c","w").write('''inherit "std/monster";
void create() { ::create(); set_short("a payer"); }
void pay(object p) { p->reward(0, 100, "test"); }
''')
open(tmp+"/lib/room/shift.c","w").write('''void shift(string who, int days) { "/systems/housing/housing_d"->test_shift("p:" + who, days); }
''')
# a test hook in a copy of the daemon only
d=open(tmp+"/lib/systems/housing/housing_d.c").read()
d+='''
void test_shift(string key, int days) { if (homes[key]) homes[key]["due"] -= days * 86400; save(); }
void test_shift_clan(string key, int days) { if (homes[key]) homes[key]["due"] -= days * 86400; save(); }
'''
open(tmp+"/lib/systems/housing/housing_d.c","w").write(d)
env=dict(os.environ,MUD_BIND="127.0.0.1:5210",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
failed=[]; LAST=[""]
def until(fn, secs=30):
    end=time.time()+secs
    while time.time()<end:
        if fn(): return True
        time.sleep(0.5)
    return fn()
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-300:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.n=n; s.s=socket.create_connection(("127.0.0.1",5210)); s.s.settimeout(0.1); s.read(1)
        s.hello=s.send(n)+s.send("correcthorse",2)+s.send("")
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
def rich(c,n):
    c.send("goto /room/purse")
    for _ in range(n): c.send("rich",0.3)
try:
    a=C("boss"); b=C("bob"); k=C("kim")
    a.send("promote bob"); a.send("promote kim")
    rich(b,40); rich(k,90)
    b.send("goto /area/testworld/room/village_square")
    check("town reaches the estate office", "Estate Office" in b.send("south"))
    check("not buying away from the office", "Estate Office" in a.send("house buy"))
    check("a house costs gold", "You already" not in b.send("house") and "You have no house" in b.send("house"))
    out=b.send("house buy"); check("buying a house", "hands you a key" in out)
    check("the price was paid", "3800" in b.send("i"))
    check("only one house", "already have a house" in b.send("house buy"))
    out=b.send("home"); check("going home", "House" in out and "bare" in out)
    check("homes are safe rooms", "not allowed" in b.send("kill bob") or "Kill what" in b.send("kill bob"))
    # furniture
    out=b.send("south"); check("leaving by the door", "Village Square" in out)
    b.send("east"); b.send("south") if False else None
    b.send("goto /area/testworld/room/boutique")
    check("the boutique sells furniture", "chair" in b.send("list"))
    check("buying a chair", "You buy a wooden chair" in b.send("buy chair"))
    b.send("home"); 
    check("home from the boutique", "Placed here" in b.send("look") or "bare" in b.send("look"))
    out=b.send("house place chair"); check("placing furniture", "You place it" in out)
    check("it shows in the room", "wooden chair" in b.send("look"))
    check("it can't be picked up", "can't take" in b.send("get chair"))
    out=b.send("house unplace chair"); check("taking it down", "You take down" in out)
    b.send("house place chair")
    check("the house holds placed things", "1 of 8" in b.send("house"))
    # trophies: a wolf pelt
    a.send("goto /room/purse"); a.send("clone /area/testworld/item/wolf_pelt"); a.send("drop pelt")
    b.send("goto /room/purse"); b.send("get pelt"); b.send("home") 
    b.send("goto /area/testworld/room/village_square"); b.send("home")
    check("a trophy can be placed", "You place it" in b.send("house place pelt"))
    # rent: due in 7 days; log-in takes it
    b.send("goto /room/purse"); b.send("late 8")
    b.send("quit"); time.sleep(1); b=C("bob")
    out=b.read(0.3)
    b.send("goto /area/testworld/room/village_square")
    check("rent is taken at login", "3725" in b.send("i"))
    # eviction: ned cannot pay, and is 60 days overdue
    n=C("ned"); a.send("promote ned"); rich(n,4)
    n.send("goto /area/testworld/room/estate_office"); check("ned buys a house", "hands you a key" in n.send("house buy"))
    n.send("goto /area/testworld/room/boutique"); n.send("buy chair"); n.send("home"); n.send("house place chair")
    n.send("goto /room/purse"); n.send("late 60"); n.send("quit"); time.sleep(1); n=C("ned")
    check("an old debt means eviction at login", "Evicted" in n.hello)
    n.send("goto /area/testworld/room/estate_office")
    check("no house any more", "no house" in n.send("house"))
    check("the chair waits in the claim box", "claim box" in n.send("house"))
    out=n.send("house claim"); check("claiming costs a fee", "You claim 1 thing (10 gold" in out)
    check("the chair is back", "wooden chair" in n.send("i"))
    check("the claim box is empty", "Nothing of yours is waiting" in n.send("house claim"))
    # the hourly check evicts someone who is offline too
    a.send("goto /room/purse")
    # -- clans
    k.send("goto /area/testworld/room/village_square"); k.send("south")
    out=k.send("clan create Iron Wolves"); check("founding a clan", "You found the clan Iron Wolves" in out)
    check("clan info", "leader Kim" in k.send("clan"))
    check("not twice", "already in a clan" in k.send("clan create Other Clan"))
    b.send("goto /area/testworld/room/estate_office")
    out=k.send("clan invite bob"); check("inviting", "You invite Bob" in out)
    out=b.read(0.5); check("the invitation arrives", "invites you" in out)
    check("joining", "You join Iron Wolves" in b.send("clan join"))
    check("clan chat", "Kim: hello" in b.send("cc hi") + k.send("cc hello") + b.read(0.5))
    check("who shows clan and title", "[Iron Wolves]" in b.send("who"))
    check("a hall needs treasury", "from the treasury" in k.send("clan hall buy"))
    out=k.send("clan deposit 2500"); check("deposit", "2500 gold in the treasury" in out or "treasury" in out)
    check("the leader rents the hall", "Type 'hall'" in k.send("clan hall buy") + k.read(0.3))
    check("a member can't withdraw", "Only the leader" in b.send("clan withdraw 1"))
    check("a big withdrawal is refused", "at most" in k.send("clan withdraw 100000"))
    check("a small withdrawal", "takes 1 gold" in k.send("clan withdraw 1") + k.read(0.3))
    out=b.send("hall"); check("members enter the hall", "Clan Hall" in out)
    check("decorating the hall is for the leader", "only decorate" in b.send("house place chair").lower() or "can only" in b.send("house place chair"))
    k.send("goto /area/testworld/room/boutique"); k.send("buy banner")
    out=k.send("hall"); check("leader enters", "Clan Hall" in out)
    check("leader places in the hall", "You place it" in k.send("house place banner"))
    # -- guests
    n.send("goto /area/testworld/room/village_square")
    check("no visit without an invitation", "not been invited" in n.send("visit iron wolves"))
    check("only a host can invite", "own house" in n.send("allow kim"))
    check("inviting a guest", "You invite Ned" in k.send("allow ned"))
    check("the guest hears of it", "invites you" in n.read(0.5))
    check("guests are listed", "Ned" in k.send("guests"))
    check("the guest enters", "Clan Hall" in n.send("visit iron wolves"))
    check("a guest can't decorate", "can only" in n.send("house place chair"))
    check("disallow shows them out", "withdrawn" in k.send("disallow ned"))
    check("the guest is shown out", "shown out" in n.read(0.5))
    check("and can't come back", "not been invited" in n.send("visit iron wolves"))
    # the hall's rent comes from the treasury; overdue past the grace period, the hourly check closes it
    a.send("goto /room/purse"); a.send("lateclan 25"); a.send("hour",1.0)
    check("an overdue hall is closed", "no hall" in b.send("hall") or "has no hall" in b.send("hall"))
    k.send("goto /area/testworld/room/estate_office"); k.send("hall")
    check("the leader's things wait in the claim box", "claim box" in k.send("house"))
    check("the leader claims the banner", "You claim 1 thing" in k.send("house claim") and "banner" in k.send("i"))
    check("a plain member can't kick", "Only a clan leader" in b.send("clan kick kim"))
    check("kick", "is out" in k.send("clan kick bob"))
    # -- vanity
    k.send("goto /area/testworld/room/boutique")
    check("a title costs gold", "earn the right" in k.send("vanity buy wanderer"))
    check("wearing a title", "Kim, Wanderer" in k.send("vanity set wanderer"))
    check("buying a colour", "may now wear" in k.send("vanity buy red"))
    k.send("vanity set red")
    check("who shows the title", "Kim, Wanderer" in k.send("who"))
    check("vanity can't be bought elsewhere", "Vanity is sold at the boutique" in (k.send("goto /area/testworld/room/village_square") + k.send("vanity buy blue")))
    # -- pets
    k.send("goto /area/testworld/room/boutique")
    check("pet bad kind", "Usage" in k.send("pet buy dragon Smokey"))
    out=k.send("pet buy cat Whiskers"); check("a pet", "take home Whiskers" in out)
    check("it is in the room", "Whiskers" in k.send("look"))
    k.send("goto /area/testworld/room/estate_office"); until(lambda: "Whiskers" in k.send("look"), 20)
    check("it follows", "Whiskers" in k.send("look"))
    check("it can't be taken", "can't take" in k.send("get whiskers") or "no whiskers" in k.send("get whiskers").lower())
    # -- persistence of the house across a restart
    rich(k,40); k.send("goto /area/testworld/room/estate_office"); k.send("house buy")
    k.send("quit"); a.send("shutdown"); p.wait(timeout=15)
    p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
    k=C("kim"); k.send("goto /area/testworld/room/village_square")
    check("house and clan survive a restart", "holds" in k.send("house") and "Iron Wolves" in k.send("clan"))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-2000:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
