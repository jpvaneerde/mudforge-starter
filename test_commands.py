"""Every command is a row in /etc/commands.txt: rename one, give it aliases or take it away, and help follows."""
import glob,os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
L=tmp+"/lib"
def words(name,w):
    for f in [L+"/etc/commands.txt"]+glob.glob(L+"/systems/*/commands.txt"):
        c,n=re.subn(r"(?m)^%s\|[^|]*\|"%name, "%s|%s|"%(name,w), open(f).read())
        if n: open(f,"w").write(c); return
    raise AssertionError(name)
words("look","peek,pk"); words("balance","purse"); words("say","-"); words("skills","powers"); words("goto","warp")
words("wield","ready")
c=re.sub(r"(?m)^who\|.*\n","",open(L+"/etc/commands.txt").read())
# a row in /etc wins over the system's own row
open(L+"/etc/commands.txt","w").write(c+"mail|post|/systems/mail/mail_d|command|wa|mail|\n")
env=dict(os.environ,MUD_BIND="127.0.0.1:5480",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5480)); s.s.settimeout(0.1); s.read(1)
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
    room=a.send("peek")
    check("a renamed command works (peek = look)", "Square" in room or "Village" in room)
    check("so does an alias (pk)", a.send("pk")==room)
    check("the old names are gone", "What?" in a.send("look") and "What?" in a.send("l"))
    check("a command renamed in a system still works (purse = balance)", "What?" not in a.send("purse") and "What?" in a.send("balance"))
    check("a command with - as its words is gone (say)", "What?" in a.send("say hello"))
    check("a deleted row is gone (who)", "What?" in a.send("who"))
    check("a class command can be renamed (powers = skills)", "What?" not in a.send("powers") and "What?" in a.send("skills"))
    check("a builder command can be renamed (warp = goto)", "What?" in a.send("goto /area/testworld/room/square") and "What?" not in a.send("warp /area/testworld/room/square"))
    a.send("warp /area/testworld/room/square")
    check("a thing's own command can be renamed (ready = wield)", "What?" not in a.send("ready nothing") and "What?" in a.send("wield nothing"))
    check("a row in /etc replaces a system's own (post, no longer mail)", "What?" not in a.send("post") and "What?" in a.send("mail"))
    listed=a.send("commands",1.5)
    check("the command list shows the new names", re.search(r"\bpeek\b",listed) and re.search(r"\bpurse\b",listed) and re.search(r"\bwarp\b",listed))
    check("and none of the old or removed ones", not re.search(r"\b(look|balance|say|who|goto)\b",listed))
    h=a.send("help peek",1.0)
    check("help answers to the new name and shows the aliases", "peek [thing]" in h and "also: pk" in h)
    check("help knows nothing of a removed name", "say <text>" not in a.send("help say",1.0))
finally:
    p.terminate()
r=subprocess.run([sys.executable,"tools/check_data.py",L],capture_output=True,text=True)
check("check_data.py accepts the edited table", r.returncode==0)
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
