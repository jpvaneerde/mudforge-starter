"""Events, story quests, the scheduler, monster states and the language additions."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
L=tmp+"/lib"
os.makedirs(L+"/wizards/bob",exist_ok=True)
open(L+"/room/ev.c","w").write(r'''inherit "std/room";
void create() { set_short("Event Room"); add_exit("south", "/room/ev2"); }
void on_enter(object who, object from) { log_file("ev.log", "enter " + who->query_name()); }
void on_leave(object who, string to) { log_file("ev.log", "leave " + who->query_name() + " " + to); }
void on_hit(object a, object v, int d) { log_file("ev.log", "hit " + a->query_name() + " " + (d > 0)); }
void on_death(object v, object k, mixed f) { log_file("ev.log", "death " + v->short()); }
void on_give(object g, object t, object i) { log_file("ev.log", "give " + g->query_name() + " " + i->short()); }
void on_boom() { error("handler failure"); }
void init() { add_action("boom", "boom"); }
int boom() { "/daemon/event_d"->emit("boom", this_object()); write("boomed\n"); return 1; }
''')
open(L+"/room/ev2.c","w").write('inherit "std/room";\nvoid create() { set_short("Other Room"); add_exit("north", "/room/ev"); }\n')
open(L+"/room/bot.c","w").write(r'''inherit "std/monster";
int flagged;
void create() {
    ::create();
    set_short("a bot"); set_ids(({ "bot" })); hp = 50; max_hp = 50; xp_value = 1;
    add_transition("idle", "guard", "flag", 0);
    add_transition("guard", "idle", "unflag", 0);
}
int cond_flag(int v) { return flagged; }
int cond_unflag(int v) { return !flagged; }
void on_give(object g, object t, object i) { if (t == this_object()) flagged = 1; }
void unflag() { flagged = 0; }
string long() { return "It is in state " + state + ".\n"; }
''')
open(L+"/room/sleeper.c","w").write(r'''inherit "std/monster";
void create() {
    ::create();
    set_short("a sleeper"); set_ids(({ "sleeper" })); hp = 30; max_hp = 30; aggressive = 1; wake_chance = 0;
    set_state("sleep");
}
''')
open(L+"/room/walker.c","w").write(r'''inherit "std/monster";
void create() {
    ::create();
    set_short("a walker"); set_ids(({ "walker" })); hp = 30; max_hp = 30; wander_every = 2; call_out("wander", 2);
    set_route(({ "/room/ev", "/room/ev2" })); set_state("patrol");
}
''')
open(L+"/wizards/bob/job.c","w").write('inherit "std/room";\nvoid ring(mixed arg) { log_file("job.log", "ring " + arg); }\nvoid create() { set_short("Job Room"); }\n')
open(L+"/wizards/bob/sched.c","w").write(r'''inherit "std/room";
void create() { set_short("Sched Room"); }
int go() { return "/daemon/schedule_d"->schedule("/wizards/bob/job", "ring", 3, "bob"); }
int other() { return "/daemon/schedule_d"->schedule("/area/testworld/room/inn", "create", 3, 0); }
int go2() { return "/daemon/schedule_d"->schedule("/wizards/bob/job", "ring", 6, "again"); }
int cancelled() { int id = "/daemon/schedule_d"->schedule("/wizards/bob/job", "ring", 60, "never"); return "/daemon/schedule_d"->cancel(id); }
int forged() { return "/systems/quests/quest_d"->start(this_player(), "quiet_favour"); }
string data() { save_data("mine", ([ "a": 1 ])); return "ok"; }
void init() {
    add_action("c1", "s1"); add_action("c2", "s2"); add_action("c3", "s3"); add_action("c4", "s4"); add_action("c5", "s5"); add_action("c6", "s6");
}
int c1() { write("id " + go() + "\n"); return 1; }
int c2() { write("other " + other() + "\n"); return 1; }
int c3() { write("again " + go2() + "\n"); return 1; }
int c4() { write("cancel " + cancelled() + "\n"); return 1; }
int c5() { write("forged " + forged() + "\n"); return 1; }
int c6() { write(data() + " " + implode(data_keys(), ",") + "\n"); return 1; }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5180",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
procs=[]
def start():
    p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=open(tmp+"/err.log","a"),text=True)
    procs.append(p); time.sleep(1.2); return p
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t).replace("\r","")
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5180)); s.s.settimeout(0.1); s.read(1)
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
def until(fn, secs=30):
    end=time.time()+secs
    while time.time()<end:
        if fn(): return True
        time.sleep(0.5)
    return fn()
def log(name):
    try: return open(L+"/data/log/"+name).read()
    except OSError: return ""
try:
    server=start()
    a=C("boss"); b=C("bob"); a.send("promote bob")
    # ---- events
    a.send("goto /room/ev2"); a.send("north"); a.send("south"); a.send("north")
    l=log("ev.log")
    check("on_enter and on_leave", "enter boss" in l and "leave boss /room/ev2" in l)
    a.send("clone /area/testworld/mob/brown_rat"); a.send("kill rat",3)
    for _ in range(30):
        if "death a brown rat" in log("ev.log"): break
        time.sleep(1)
    l=log("ev.log"); check("on_hit", "hit boss 1" in l); check("on_death", "death a brown rat" in l)
    a.send("clone /area/testworld/item/gold_coin"); a.send("get coin"); a.send("clone /area/testworld/mob/brown_rat"); a.send("give coin to rat")
    check("on_give", "give boss a gold coin" in log("ev.log"))
    a.send("goto /room/ev"); out=a.send("kill rat"); time.sleep(0.5)
    out=a.send("boom"); check("a failing handler is logged and does nothing else", "boomed" in out and "handler failure" in log("events.log"))
    # ---- story quest
    a.send("goto /area/testworld/room/sunny_meadow"); out=a.send("south")
    check("the monk offers the quest", "A quiet favour" in out and "Kill two rats" in out)
    out=a.send("quests"); check("quests shows it", "A quiet favour: Kill two rats. (0 of 2)" in out)
    a.send("clone /area/testworld/mob/brown_rat"); a.send("clone /area/testworld/mob/brown_rat")
    out=""
    for _ in range(40):
        a.send("kill rat",1); time.sleep(2)
        out=a.send("quests")
        if "Walk back to the quiet stream" in out: break
    check("kills count", "Walk back to the quiet stream" in out)
    out=""
    for _ in range(15):     # a meadow rat may hold us in a fight, and the quest daemon may take a moment
        out+=a.send("north")+a.send("south",1)
        if "Quest complete: A quiet favour" in out: break
        time.sleep(1)
    check("visit step finishes the quest", "Quest complete: A quiet favour" in out)
    check("finished quests are listed", "A quiet favour (finished)" in a.send("quests"))
    check("wizard code cannot start quests", "forged 0" in (b.send("goto /wizards/bob/sched") + b.send("s5")))
    # ---- scheduler
    check("a wizard can schedule his own file", re.search(r"id [1-9]", b.send("s1")) is not None)
    check("but not someone else's", "other 0" in b.send("s2"))
    check("cancel works", "cancel 1" in b.send("s4"))
    b.send("s3")
    check("wizard data is private to the wizard", "ok mine" in b.send("s6"))
    until(lambda: "ring bob" in log("wizard-bob.log"), 30)
    check("a job runs at its time", "ring bob" in log("wizard-bob.log"))
    server.kill(); server.wait(); time.sleep(0.5)
    # a job that is due while the server is down runs when it comes back
    server=start(); b=C("bob"); b.send("goto /wizards/bob/sched")
    for _ in range(10):   # wait until the room's command answers, not for a fixed time
        if "again" in b.send("s3"): break
        time.sleep(0.5)
    time.sleep(0.5)
    server.kill(); server.wait(); time.sleep(7)
    server=start(); until(lambda: "ring again" in log("wizard-bob.log"), 30)
    check("a job survives a restart", "ring again" in log("wizard-bob.log"))
    a=C("boss")
    # ---- language
    open(L+"/room/lang.c","w").write(r'''inherit "std/room";
varargs int add(int a, int b = 10, mixed ...more) { return a + b + sizeof(more); }
void init() { add_action("go", "lang"); }
int go() {
    mapping m = ([ "a": 1, "b": 2, "c": 3 ]);
    string out = sprintf("%d %d %d|", add(1), add(1, 2), add(1, 2, 3, 4));
    out += implode(unique(({ 1, 2, 1, 3, 2 })), ",") + "|" + map(m, (: $2 * 10 :))["b"] + sizeof(filter(m, (: $2 > 1 :))) + "|";
    out += function_exists("add") + " " + function_exists("nope") + "|" + implode(inherit_list(), ",") + "|";
    out += sprintf("[%|9s][%05d]", "mid", 42) + "|" + wrap_text("the quick brown fox jumps over the lazy dog", 16, 2) + "|";
    out += columns(({ "aa", "bb", "cc", "dd", "ee" }), 12) + format_table(({ ({ "sword", 12 }), ({ "shield", 140 }) }), ({ "item", "price" }));
    out += ansi_strip(style("red", "red")) + "|" + implode(all_inventory(this_object())->short(), ",");
    write(out + "\n");
    return 1;
}
''')
    a.send("goto /room/lang"); out=a.send("lang", 1)
    check("default and rest arguments", "11 3 5|" in out)
    check("unique, map and filter on mappings", "1,2,3|" in out and "202|" in out)
    check("introspection", "1 0|std/room,std/object|" in out)
    check("sprintf centring and zero padding", "[   mid   ][00042]" in out)
    check("text tools", "the quick brown\n  fox jumps over\n  the lazy dog" in out and "aa  bb  cc  dd  ee" in out and "shield    140" in out)
    check("ansi_strip and array calls", "red|boss" in out)
    # ---- time and weather
    out=a.send("time"); check("the clock", re.search(r"It is \d\d:\d\d, (dawn|day|dusk|night), \w+, \w+\.", out) is not None)
    # ---- monster states
    a.send("goto /room/ev"); a.send("clone /room/sleeper")
    time.sleep(1); out=a.send("look"); a.send("south"); out=a.send("north")
    check("a sleeper does not attack", "attacks you" not in out and "sleeper" in out)
    out=a.send("kill sleeper",1)
    for _ in range(6):   # the creature wakes on the next round: keep listening until it does
        if "wakes up" in out: break
        out+=a.send("",1)
    check("a hit wakes it", "wakes up" in out)
    a.send("goto /room/ev2"); a.send("clone /room/bot")
    a.send("clone /area/testworld/item/gold_coin"); a.send("get coin"); out=a.send("give coin to bot")
    check("a monster starts idle", "state idle" in a.send("look bot"))
    a.send("clone /area/testworld/item/gold_coin"); a.send("get coin"); a.send("give coin to bot")
    until(lambda: "state guard" in a.send("look bot"), 30); check("an event can change a monster's state", "state guard" in a.send("look bot"))
    a.send("goto /room/ev"); a.send("clone /room/walker")
    seen = set()
    for _ in range(9):
        time.sleep(1); here = "\n  A walker" in a.send("look", 0.3)
        seen.add(here)
    check("a patrol walks its route", seen == {True, False})
finally:
    for p in procs:
        try: p.kill()
        except Exception: pass
    print(open(tmp+"/err.log").read()[-1500:]) if failed or True else None
    shutil.rmtree(tmp)
raise SystemExit(1 if failed else 0)
