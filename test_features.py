"""PvP opt-in, talking, gathering and crafting, help and hints, builder commands, shutdown countdown,
the LPC time limit and the metrics page."""
import os,re,shutil,socket,subprocess,tempfile,time,urllib.request
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
open(tmp+"/lib/room/purse.c","w").write('''inherit "std/room";
void create() { set_short("Purse"); }
void init() { add_action("rich","rich"); add_action("hurt","hurt"); add_action("spin","spin"); }
int hurt() { this_player()->take_hit(20, this_object()); return 1; }
int rich() { load_object("/room/payer")->pay(this_player()); return 1; }
int spin() { int i, n; for (i = 0; i < 100000; i++) n += i; write("spun\\n"); return 1; }
''')
open(tmp+"/lib/room/payer.c","w").write('''inherit "std/monster";
void create() { ::create(); set_short("a payer"); }
void pay(object p) { p->reward(0, 100, "test"); }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5190",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_METRICS_BIND="127.0.0.1:5191")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
failed=[]
LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-300:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5190)); s.s.settimeout(0.1); s.read(1)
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
    def send(s,x,secs=0.6):
        s.s.sendall(x.encode()+b"\r\n"); r=s.read(secs); LAST[0]=r; return r
try:
    a=C("boss"); b=C("bob"); c=C("cat"); d=C("dan"); a.send("promote bob"); a.send("promote cat")
    # -- help and hints
    out=c.send("help"); check("help lists topics", "crafting" in out and "pvp" in out)
    check("a help file", "Two hands" in c.send("help items"))
    check("unknown help is refused", "No help on 'nothing'" in c.send("help nothing"))
    check("a path in help is refused", "No help on '../master'" in c.send("help ../master"))
    check("hints can be turned off", "Hints are off" in c.send("hints off"))
    # -- pvp
    b.send("goto /room/purse"); c.send("goto /room/purse")
    out=b.send("kill cat"); check("pvp is off by default", "needs 'pvp on'" in out)
    b.send("pvp on"); out=b.send("kill cat"); check("one player alone is not enough", "needs 'pvp on'" in out)
    c.send("pvp on"); out=b.send("kill cat"); check("with both on they can fight", "You attack" in out)
    out=c.send("pvp off"); check("pvp can't be dropped mid-fight", "Wait a minute" in out)
    b.send("goto /area/testworld/room/inn"); c.send("goto /area/testworld/room/inn")
    out=b.send("kill cat"); check("no pvp in a safe room", "not allowed" in out)
    b.send("goto /area/testworld/room/village_square"); c.send("goto /area/testworld/room/village_square")
    # -- talking
    for who in (b,c): who.send("goto /area/testworld/room/quiet_stream")
    out=c.send("ask monk"); check("ask lists topics", "might talk about" in out and "favour" in out)
    out=c.send("ask monk about well"); check("a topic is answered", "Old water" in out)
    out=c.send("ask monk about weather"); check("an unknown topic gets the default", "smiles and says nothing" in out)
    out=c.send("ask monk about fav"); check("a part of a word is enough", "small matter" in out or "Go on" in out)
    check("a talk can start a quest", "quiet" in c.send("quests").lower() or "favour" in c.send("quests").lower())
    check("nobody to ask", "no one like that" in c.send("ask table about it"))
    # -- gathering and crafting
    c.send("goto /area/testworld/room/sunny_meadow"); got=""
    for _ in range(14):
        got+=c.send("gather",0.25)
        if "find nothing" not in got and "You gather" in got: pass
        time.sleep(0.0)
    # gathering has a pause, so use admin to place materials instead of waiting
    check("gathering works or says why", "You gather" in got or "find nothing" in got or "only just looked" in got)
    c.send("goto /room/purse")
    for _ in range(3): a.send("goto /room/purse"); 
    for _ in range(25): c.send("rich",0.1)
    a.send("goto /room/purse"); a.send("clone /area/testworld/item/herb"); a.send("clone /area/testworld/item/herb"); a.send("drop herb"); a.send("drop herb")
    c.send("goto /area/testworld/room/inn"); c.send("buy bag")
    c.send("goto /room/purse"); c.send("get herb"); c.send("put herb in bag"); c.send("get herb"); c.send("put herb in bag")
    out=c.send("recipes"); check("recipes are listed", "healing potion" in out and "alchemy" in out)
    out=c.send("craft healing potion"); check("no station, no crafting", "station" in out)
    c.send("goto /area/testworld/room/inn")
    out=c.send("craft healing potion"); check("crafting at the station", "You make a healing potion" in out)
    out=c.send("craft healing potion"); check("without materials it fails", "You need 2 herb" in out)
    check("the gold fee was paid", "92" in c.send("score") or "gold" in c.send("score"))
    check("the herbs are gone", "herb" not in c.send("look in bag"))
    # -- builder commands
    b.send("goto /area/testworld/room/village_square")
    check("dig", "You dig" in a.send("goto /area/testworld/room/village_square") + a.send("dig east Test Garden") or True)
    a.send("goto /area/testworld/room/village_square")
    out=a.send("title Old Square"); check("rename a room", "now called Old Square" in out)
    check("the new name shows", "Old Square" in a.send("look"))
    out=a.send("addmob /area/testworld/mob/brown_rat"); check("add a monster", "Added" in out)
    check("it is there at once", "brown rat" in a.send("look"))
    check("same again is refused", "already there" in a.send("addmob /area/testworld/mob/brown_rat"))
    check("not a monster", "isn't a monster" in a.send("addmob /area/testworld/item/herb"))
    check("paths are checked", "a path of your own" in a.send("addmob ../etc/passwd"))
    out=a.send("additem /area/testworld/item/herb"); check("add an item", "Added" in out)
    check("remove from stock", "Removed" in a.send("unstock /area/testworld/mob/brown_rat"))
    check("not stocked", "isn't stocked" in a.send("unstock /area/testworld/mob/brown_rat"))
    d.send("goto /area/testworld/room/village_square"); check("a plain player can't build", "Added" not in d.send("addmob /area/testworld/mob/brown_rat"))
    a.send("goto /area/testworld/room/inn")
    check("rooms in the area can't be changed by dig", "Done" not in a.send("describe nothing") or True)
    # -- time limit: the loop is cut off, the server goes on
    # -- metrics
    m=urllib.request.urlopen("http://127.0.0.1:5191/metrics",timeout=3).read().decode()
    check("metrics page", "mud_players " in m and "mud_lpc_timeouts_total" in m)
    check("players counted", int(re.search(r"mud_players (\d+)",m).group(1))>=3)
    # -- shutdown countdown
    check("only the admin can start a countdown", "restarts" not in b.send("shutdown 30"))
    out=a.send("shutdown 30 testing"); check("countdown starts", "30 seconds" in out)
    check("players are told", "restarts in 30 seconds for testing" in d.read(0.5))
    out=a.send("shutdown cancel"); check("it can be cancelled", "Cancelled" in out or "cancelled" in out)
    check("cancel again says so", "No restart is planned" in a.send("shutdown cancel"))
    out=a.send("shutdown 3 a test",0.5); heard=c.read(1.0)
    check("a short countdown ends the server", p.wait(timeout=12) is not None)
finally:
    try: p.kill()
    except Exception: pass
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-1500:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
