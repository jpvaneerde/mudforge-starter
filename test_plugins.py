"""The optional systems are folders under lib/systems. Delete them all and the game still runs, with nothing left over; drop a new
folder in and its command, help, messages and data work without a change anywhere else."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
L=tmp+"/lib"
shutil.rmtree(L+"/systems"); os.makedirs(L+"/systems/weather/help")
def w(p,t): open(L+"/systems/weather/"+p,"w").write(t)
w("barometer_d.c",'''mapping signs;
void create() { foreach (string *f in "/daemon/data_d"->table("/systems/weather/signs.txt")) signs = ([ f[0] : f[1] ]); }
string command(object who, string arg) {
    mixed rich = "/daemon/system_d"->ask("bank_d", "total", ({ }));
    return "/daemon/message_d"->text("barometer_reads", ({ signs["now"] })) + (rich ? " bank" : " no bank") + "\\n";
}
''')
w("signs.txt","now|steady\n"); w("schema.txt","/systems/weather/signs.txt|pipe|2|xx\n")
w("commands.txt","barometer|barometer,baro|/systems/weather/barometer_d|command|wa||\n")
w("messages.txt","barometer_reads|The glass reads %1.\n")
w("help_commands.txt","barometer\tSettings\tbarometer\tread the glass\n")
w("help_topics.txt","Starting out|weather|player\n")
w("help/weather.txt","All about the glass.\n")
# a second new folder only listens: it hears what players do without a line changed anywhere else
os.makedirs(L+"/systems/diary")
open(L+"/systems/diary/diary_d.c","w").write('''string *seen = ({ });
void create() { foreach (string e in ({ "login", "skill", "level", "buy", "sell", "get", "drop", "wear", "wield", "attack" })) "/daemon/event_d"->listen(e, this_object()); }
private void note(string e) { if (member(seen, e) < 0) seen += ({ e }); }
void on_login(object who) { note("login"); }
void on_buy(object who, object item, int price) { note("buy"); }
void on_sell(object who, object item, int price) { note("sell"); }
void on_get(object who, object item) { note("get"); }
void on_drop(object who, object item) { note("drop"); }
void on_wear(object who, object item) { note("wear"); }
void on_wield(object who, object item) { note("wield"); }
void on_attack(object who, object target) { note("attack"); }
string command(object who, string arg) { return "HEARD " + implode(sort_array(seen, 1), " ") + "\\n"; }
''')
open(L+"/systems/diary/commands.txt","w").write("diary||/systems/diary/diary_d|command|wa||\n")
env=dict(os.environ,MUD_BIND="127.0.0.1:5490",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5490)); s.s.settimeout(0.1); s.read(1)
        s.send(n); s.send("correcthorse",2); s.send("")
    def read(s,secs):
        got,end="",time.time()+secs
        while time.time()<end:
            try:
                d=s.s.recv(65536)
                if not d: break
                got+=d.decode(errors="replace")
                if got.endswith("> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)
            except socket.timeout: pass
        return plain(got)
    def send(s,x,secs=0.8): s.s.sendall(x.encode()+b"\r\n"); return s.read(secs)
try:
    a=C("boss"); a.send("race human"); a.send("class guardian")
    check("the game plays with every system deleted", "Square" in a.send("look") or "Village" in a.send("look"))
    check("a deleted system's commands are gone", all("What?" in a.send(x) for x in ("balance","house","clan","mail","auction","craft","quests")))
    check("the core still works without them", "boss" in a.send("who").lower() and "Health" in a.send("score",1.0))
    check("finger works without mail", "boss" in a.send("finger boss").lower())
    for x in ("north","south","east","west","list","inventory","gather","ask monk about work","kill rat"): a.send(x)
    check("the new folder's command and message work", "The glass reads steady. no bank" in a.send("barometer"))
    check("and its alias", "steady" in a.send("baro"))
    check("its help topic", "All about the glass." in a.send("help weather") and "weather" in a.send("help",1.0))
    for x in ("goto /area/testworld/room/village_square","get crooked wand","drop wand","get wand","drop wand","clone /area/testworld/item/quarter_staff","get staff","wield staff","clone /area/testworld/item/leather_cap","wear cap","goto /area/testworld/room/dark_forest"): a.send(x)
    a.send("kill goblin",2)
    heard=a.send("diary")
    check("the listening folder heard what happened", all(w in heard for w in ("login","get","drop","wear","wield","attack")))
    listed=a.send("commands",1.5)
    check("the command list has it and nothing of the deleted ones", "barometer" in listed and not re.search(r"\b(auction|balance|craft|house|clan|mail|quests)\b",listed))
finally:
    p.terminate()
log=open(L+"/data/log/boot.log").read() if os.path.exists(L+"/data/log/boot.log") else ""
errs=open(L+"/data/log/errors.log").read() if os.path.exists(L+"/data/log/errors.log") else ""
check("no load or runtime errors", not log and not errs)
if log or errs: print(log, errs)
r=subprocess.run([sys.executable,"tools/check_data.py",L],capture_output=True,text=True); print(r.stdout[-2000:])
check("check_data.py accepts it", r.returncode==0)
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
