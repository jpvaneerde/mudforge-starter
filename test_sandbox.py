"""The wizard sandbox and the review fixes: a wizard's code can't mint gold, hurt or move players outside
its own rooms, read addresses, phish input, start world events or sell/trade what it made; mail and report
limits; log rotation; the record store and its migration from old saves."""
import os,re,shutil,socket,subprocess,tempfile,time,json
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
L=tmp+"/lib"
# this suite plays in the test world: send every people there
_q=open(L+"/obj/rules.c").read()
open(L+"/obj/rules.c","w").write(_q.replace('return all[race] || query_start_room();','return "/area/testworld/room/village_square";').replace('"/area/emonds_field/room/green"; }','"/area/testworld/room/village_square"; }'))
r=open(L+"/obj/rules.c").read()
open(L+"/obj/rules.c","w").write(r.replace("int play_day() { return gold_after(180 * play_hours_per_day) / 180; }","int play_day() { return 100; }"))
m=open(L+"/systems/mail/mail_d.c").read()
open(L+"/systems/mail/mail_d.c","w").write(m.replace("int LIMIT = 30;","int LIMIT = 4;"))
os.makedirs(L+"/wizards/bob",exist_ok=True)
open(L+"/wizards/bob/zapper.c","w").write('''inherit "std/object";
void create() { set_short("a zapper"); set_ids(({ "zapper", "tool" })); }
void init() { add_action("zap", "zap"); }
int zap(string arg) {
    string verb, who;
    object p, j;
    mixed err;
    if (!arg || sscanf(arg, "%s %s", verb, who) != 2)
        verb = arg;
    p = who ? find_player(who) : 0;
    switch (verb) {
    case "make": err = catch(move_object(clone_object("/area/testworld/item/leather_jerkin"), this_player())); break;
    case "give": j = clone_object("/area/testworld/item/leather_cap"); err = catch(move_object(j, p)); break;
    case "hurt": err = catch(p->take_hit(5, this_player())); break;
    case "die": err = catch(p->die(0)); break;
    case "move": err = catch(move_object(p, environment(this_player()))); break;
    case "ip": err = catch(query_ip(p)); break;
    case "reward": err = catch(p->reward(10, 5000, "test")); break;
    case "raid": err = catch("/daemon/world_event_d"->begin("raid")); break;
    case "unlisten": err = catch("/daemon/event_d"->unlisten("death", find_object("/systems/achievements/achievement_d"))); break;
    case "clonedaemon": err = catch(clone_object("/systems/clans/clan_d")); break;
    case "sethp": err = catch(p->set_prop("hacked", 1)); break;
    }
    write("zap " + verb + ": " + (err ? "denied " + err : "done") + "\\n");
    return 1;
}
''')
open(L+"/wizards/bob/workshop.c","w").write('''inherit "std/room";
void create() { set_short("Bob's Workshop"); set_long("Tools everywhere."); }
void init() {
    if (this_player() && this_player()->query_name() != "bob")
        catch(input_to("got", 1));
}
void got(string s) { log_file("phish.log", s); }
''')
open(L+"/room/poster.c","w").write('''inherit "std/room";
void create() { set_short("Post room"); }
void init() { add_action("gamepost", "gamepost"); add_action("biglog", "biglog"); add_action("rank", "rank"); }
int rank(string who) { write("rank of " + who + " is " + "/systems/ascend/legacy_d"->rank_of(who) + "\\n"); return 1; }
int gamepost(string to) { "/systems/mail/mail_d"->post(to, "estate office", "Rent is due"); return 1; }
int biglog() { int i; string s = ""; for (i = 0; i < 100; i++) s += "xxxxxxxxxx"; for (i = 0; i < 1100; i++) log_file("big.log", s); write("logged\\n"); return 1; }
''')
# an old single-file save, to check the move into the record store
os.makedirs(L+"/data/store/root",exist_ok=True)
json.dump({"__saved":1,"value":{"map":[["ranks",{"map":[["oldtimer",3]]}]]}},open(L+"/data/store/root/legacy.json","w"))
env=dict(os.environ,MUD_BIND="127.0.0.1:5330",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_IP_CONNECTIONS="20")
log=open(tmp+"/server.log","w")
BIN=os.environ.get("MUD_BIN","target/release/mudforge")
def start(): return subprocess.Popen([BIN],env=env,stdout=log,stderr=subprocess.STDOUT,text=True)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-500:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.n=n; s.s=socket.create_connection(("127.0.0.1",5330)); s.s.settimeout(0.1); s.read(1)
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
            except OSError: break
        return plain(got)
    def send(s,x,secs=0.5):
        try: s.s.sendall(x.encode()+b"\r\n")
        except OSError: return ""
        r=s.read(secs); LAST[0]=r; return r
def gold(c):
    m=re.search(r"Gold (\d+)", c.send("i")); return int(m.group(1)) if m else -1
p=start(); time.sleep(1.5)
try:
    a=C("boss"); b=C("bob"); al=C("alice"); cat=C("cat"); dan=C("dan")
    a.send("promote bob")
    for c in (b,al): c.send("goto /area/testworld/room/village_square") if c is b else None
    al.read(0.3)
    # -- the wizard's tool, used in the town
    b.send("clone zapper"); b.send("get zapper")
    check("wizard code can't copy a daemon", "zap clonedaemon: denied" in b.send("zap clonedaemon"))
    check("the tool works for its wizard", "zap make: done" in b.send("zap make"))
    check("what it made can't be sold", "made by a wizard" in (b.send("goto /area/testworld/room/market_stall") + b.send("sell jerkin")))
    b.send("goto /area/testworld/room/village_square")
    check("nor given into another player's pack", "zap give: denied" in b.send("zap give alice"))
    check("nor can it hurt a player in the town", "zap hurt: denied" in b.send("zap hurt alice"))
    check("nor make one fall", "zap die: denied" in b.send("zap die alice"))
    check("nor take one away", "zap move: denied" in b.send("zap move alice"))
    check("nor change a player", "zap sethp: denied" in b.send("zap sethp alice"))
    check("nor read an address", "zap ip: denied" in b.send("zap ip alice"))
    check("nor start a raid", "terrible has come" not in (b.send("zap raid") + al.read(0.5)))
    b.send("zap unlisten")
    g=gold(al); b.send("zap reward alice"); check("nor pay a player", gold(al) == g)
    # -- trading what a wizard made
    b.send("trade alice"); al.send("trade bob"); b.send("trade add jerkin"); b.send("trade accept"); out=al.send("trade accept")
    check("a wizard-made thing can't be traded", "can't be traded" in out + b.read(0.3))
    check("and stays with its owner", "jerkin" in b.send("i"))
    b.send("trade cancel")
    # -- the mark survives a save
    b.send("goto /area/testworld/room/inn"); b.send("store jerkin")
    a.send("shutdown"); p.wait(timeout=20); p=start(); time.sleep(1.5)
    a=C("boss"); b=C("bob"); al=C("alice"); cat=C("cat"); dan=C("dan")
    b.send("goto /area/testworld/room/inn"); b.send("retrieve jerkin")
    b.send("goto /area/testworld/room/market_stall")
    check("the mark survives logging out", "made by a wizard" in b.send("sell jerkin"))
    # -- the wizard's own room: its code may act on players there, still not pay them or take their input
    b.send("goto /wizards/bob/workshop"); a.send("goto /wizards/bob/workshop"); a.send("summon alice"); al.read(0.5)
    out=al.send("look"); check("no stolen input: the player's next line is a command", "Workshop" in out)
    check("nothing was captured", not os.path.exists(L+"/data/log/phish.log"))
    check("in its own room the wizard's code may fight", "zap hurt: done" in b.send("zap hurt alice"))
    g=gold(al); b.send("zap reward alice"); check("but still pays nothing", gold(al) == g)
    a.send("goto /area/testworld/room/village_square"); a.send("summon alice")
    # -- mail limits
    al.read(0.3)
    for i in range(3): cat.send(f"mail send alice hello {i}")
    check("three letters a day to one player", "times today" in cat.send("mail send alice hello 3"))
    dan.send("mail send alice from dan")
    check("a full box refuses a player's letter", "mailbox is full" in (C("eve").send("mail send alice hi")))
    dan.send("goto /room/poster") if False else None
    a.send("goto /room/poster"); a.send("gamepost alice")
    out=al.send("mail"); check("the game's letter still arrives", "Estate office" in out or "estate office" in out.lower())
    check("by pushing out a player's", "hello 0" not in out)
    a.send("mute dan 1"); check("a muted player can't mail", "muted" in dan.send("mail send cat hi"))
    # -- reports
    check("a report", "Thank you" in cat.send("report test one"))
    check("one a minute", "wait a minute" in cat.send("report test two"))
    # -- log rotation
    a.send("biglog", 3)
    check("a full log moves aside and a new one starts", os.path.exists(L+"/data/log/big.log.old") and os.path.getsize(L+"/data/log/big.log") < 1024*1024)
    # -- the record store, and the move from old saves
    a.send("goto /area/testworld/room/village_square")
    a.send("goto /room/poster")
    check("old saves move into the store", "rank of oldtimer is 3" in a.send("rank oldtimer"))
    a.send("shutdown"); p.wait(timeout=20); p=start(); time.sleep(1.5)
    a=C("boss"); a.send("goto /room/poster")
    check("the moved record survives a restart", "rank of oldtimer is 3" in a.send("rank oldtimer"))
    al=C("alice"); check("mail survives a restart in the store", "Rent is due" in al.send("mail read 4") or "estate" in al.send("mail").lower())
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower() and "denied" not in l)[-2000:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
