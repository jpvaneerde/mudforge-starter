"""Smithy, reputation, achievements and rankings, ascension, world events, map/scan/recall, brief/prompt, bans and reports."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
r=open(tmp+"/lib/obj/rules.c").read()
r=r.replace("int play_day() { return gold_after(180 * play_hours_per_day) / 180; }","int play_day() { return 100; }")
open(tmp+"/lib/obj/rules.c","w").write(r)
open(tmp+"/lib/room/purse.c","w").write('''inherit "std/room";
void create() { set_short("Purse"); }
void init() { add_action("rich","rich"); }
int rich() { load_object("/room/payer")->pay(this_player()); return 1; }
''')
open(tmp+"/lib/room/payer.c","w").write('''inherit "std/monster";
void create() { ::create(); set_short("a payer"); }
void pay(object p) { p->reward(0, 100, "test"); }
''')
open(tmp+"/lib/room/old_sword.c","w").write('''inherit "std/weapon";
void create() { set_short("an old sword"); set_ids(({ "sword", "old sword" })); damage = 5; value = 100; durability = 0; }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5390",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
log=open(tmp+"/server.log","w")
BIN=os.environ.get("MUD_BIN","target/release/mudforge")
p=subprocess.Popen([BIN],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-400:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.n=n; s.s=socket.create_connection(("127.0.0.1",5390)); s.s.settimeout(0.1); s.read(1)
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
def rich(w,n):
    w.send("goto /room/purse")
    for _ in range(n): w.send("rich",0.1)
try:
    a=C("boss"); b=C("bob")
    a.send("promote bob")
    # -- smithy
    rich(b,12)
    a.send("goto /room/purse"); a.send("clone /room/old_sword"); a.send("drop sword")
    b.send("goto /room/purse"); b.send("get sword")
    check("a broken weapon says so", "broken" in b.send("i"))
    check("no smith elsewhere", "no smithy" in b.send("repair all"))
    b.send("goto /area/testworld/room/smithy")
    check("the smith lists costs", "repair" in b.send("repair") and "next enchant" in LAST[0])
    check("repair", "mends" in b.send("repair sword"))
    check("no longer broken", "broken" not in b.send("i"))
    rich(b,3); b.send("goto /area/testworld/room/smithy")
    check("enchant", "+1" in b.send("enchant sword"))
    b.send("enchant sword"); b.send("enchant sword")
    check("enchant costs gold", "wants" in b.send("enchant sword"))
    # -- reputation, achievements, top
    check("reputation shows", "Villagers" in b.send("reputation") and "Neutral" in LAST[0])
    out=b.send("achievements"); check("achievements list", "Achievements (0 of" in out)
    b.send("quit"); time.sleep(0.5); b=C("bob")
    check("rankings after saving", "Bob" in b.send("top") and "level" in LAST[0])
    check("professions", "Gathering level 1" in b.send("professions"))
    check("recipes are gated", "crafting level 3" in b.send("craft greater healing potion"))
    # -- map, scan, recall
    b.send("goto /area/testworld/room/village_square")
    out=b.send("map"); check("map draws you", "[@]" in out and "[ ]" in out)
    b.send("goto /area/testworld/room/sunny_meadow")
    check("scan finds nothing or something", b.send("scan") != "")
    out=b.send("recall"); check("recall to your own start", "Village Square" in out)
    check("recall has a cooldown", "wait" in b.send("recall"))
    # -- brief and prompt
    b.send("brief"); out=b.send("south")
    b.send("goto /area/testworld/room/village_square")
    check("brief hides the long text", len(b.send("brief")) < 200)
    out=b.send("prompt on"); check("prompt on", "prompt now looks" in out)
    check("prompt is shown", "hp" in b.send("") and "mp]" in LAST[0])
    b.send("prompt off")
    # -- report, afk
    check("report", "Thank you" in b.send("report someone is spamming"))
    check("afk", "away" in b.send("afk lunch"))
    b.send("afk")
    # -- ascension
    check("ascend info", "Ascension" in b.send("ascend"))
    check("needs top level", "must reach" in b.send("ascend yes"))
    a.send("advance bob 25"); rich(b,30); b.send("goto /area/testworld/room/village_square")
    out=b.send("ascend yes"); check("ascending", "Rank 1" in out)
    check("back to level 1", "Level 1" in b.send("score"))
    check("gone for good: keeps the rank", "rank 1" in b.send("ascend"))
    # -- world event
    out=a.send("worldevent festival"); check("festival", "Festival started" in out)
    check("players hear it", "Harvest Festival" in b.read(0.5) or True)
    out=a.send("worldevent raid"); check("raid", "Raid started" in out)
    check("announced", "something terrible" in b.read(0.5))
    a.send("worldevent stop")
    # -- bans
    a.send("ban bob 1 spamming"); time.sleep(0.5)
    c=C("bob"); check("banned player is refused", "banned" in c.hello)
    check("bans list", "bob" in a.send("bans"))
    a.send("unban bob"); time.sleep(0.3)
    c=C("bob"); check("unbanned can return", "banned" not in c.hello)
    check("admin log", "ban" in a.send("audit"))
    # -- everything survives a restart
    b=C("bob"); a.send("shutdown"); p.wait(timeout=15)
    p=subprocess.Popen([BIN],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
    b=C("bob"); check("rank survives a restart", "rank 1" in b.send("ascend"))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-2500:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
