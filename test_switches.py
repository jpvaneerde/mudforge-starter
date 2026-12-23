"""Feature switches, the command table and the data checks: a system switched off in game.txt has no commands, a new command is one row
in commands.txt, and a bad row in a data file is reported instead of breaking something later."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
L=tmp+"/lib"
# switch things off, add a command with one row, and break one row of the recipes
g=open(L+"/etc/game.txt").read()
for f in ("housing","caravans","vanity"): g=g.replace("feature_%s|on"%f,"feature_%s|off"%f)
open(L+"/etc/game.txt","w").write(g)
open(L+"/etc/commands.txt","a").write("post||/systems/mail/mail_d|command|wa|mail|\n")
open(L+"/systems/crafting/recipes.txt","a").write("broken recipe|one|herb=2|1|alchemy|/area/testworld/item/healing_potion\n")
env=dict(os.environ,MUD_BIND="127.0.0.1:5430",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5430)); s.s.settimeout(0.1); s.read(1)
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
    out=a.send("house"); check("a system that is off has no command (housing)", "Huh" in out or "What" in out or "don't understand" in out.lower() or "can't" in out.lower() or "unknown" in out.lower())
    check("a system that is on still works (bank)", "bank" in a.send("balance").lower() or "gold" in a.send("balance").lower())
    check("a system that is on still works (mail)", "mail" in a.send("mail").lower() or "no mail" in a.send("mail").lower() or "inbox" in a.send("mail").lower())
    check("a row in commands.txt makes a new command (post = mail)", a.send("post") == a.send("mail") or "mail" in a.send("post").lower())
    check("the who list works with vanity off", "boss" in a.send("who").lower())
    check("the world still plays with caravans off", "Village" in a.send("look") or "Square" in a.send("look"))
finally:
    p.terminate()
log=open(L+"/data/log/data.log").read() if os.path.exists(L+"/data/log/data.log") else ""
check("a bad row is reported in data.log", "recipes.txt" in log and "not a whole number" in log)
r=subprocess.run([sys.executable,"tools/check_data.py"],capture_output=True,text=True)
check("check_data.py passes on the shipped files", r.returncode==0)
shutil.copytree("lib",tmp+"/bad",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/bad")
open(tmp+"/bad/etc/skills.txt","a").write("ghost|nonesuch|1|1|1|a skill for a class that is not there|\n")
r=subprocess.run([sys.executable,"tools/check_data.py",tmp+"/bad"],capture_output=True,text=True)
check("check_data.py finds a skill whose class does not exist", r.returncode!=0 and "nonesuch" in r.stdout+r.stderr)
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
