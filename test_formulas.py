"""The formula calculator: comparisons, if, clamp, random, and that bad formulas are refused."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
L=tmp+"/lib"
_rp=L+"/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
CASES=[("1 + 2 * 3","7"),("(1 + 2) * 3","9"),("5 > 3","1"),("5 < 3","0"),("5 >= 5","1"),("5 <= 4","0"),("4 == 4","1"),("4 != 4","0"),
 ("if(level > 5, 10, 20)","20"),("if(level < 5, 10, 20)","10"),("clamp(15, 1, 10)","10"),("clamp(-3, 1, 10)","1"),("clamp(5, 1, 10)","5"),
 ("level * 2 + if(level == 1, 3, 0)","5"),("random(1)","0"),("random(0)","0"),("max(random(3), 0) < 3","1"),("abs(0 - 4)","4"),("sqrt(16)","4"),
 ("1 +","ERR"),("random(2","ERR"),("if(1, 2)","ERR"),("nothing + 1","ERR"),("2 ! 3","ERR"),("clamp(1,2)","ERR"),("1 / 0","ERR")]
src='inherit "std/room";\nvoid create() { set_short("Probe"); }\nvoid init() { add_action("probe","probe"); }\nint probe(string arg) {\n    string r;\n'
for i,(f,_) in enumerate(CASES):
    src+='    r = "/daemon/formula_d"->check("%s", ({ "level" })); write("R%d:" + (r == "" ? "" + "/daemon/formula_d"->calc("%s", ([ "level": 1 ])) : "ERR") + "\\n");\n'%(f,i,f)
src+='    return 1;\n}\n'
open(L+"/room/probe.c","w").write(src)
env=dict(os.environ,MUD_BIND="127.0.0.1:5441",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5441)); s.s.settimeout(0.1); s.read(1)
        s.send(n); s.send("correcthorse",2); s.send("")
    def read(s,secs):
        got,end="",time.time()+secs
        while time.time()<end:
            try:
                d=s.s.recv(65536)
                if not d: break
                got+=d.decode(errors="replace")
            except socket.timeout: pass
        return re.sub("\x1b\\[[0-9;]*m","",got)
    def send(s,x,secs=0.8): s.s.sendall(x.encode()+b"\r\n"); return s.read(secs)
try:
    a=C("boss"); a.send("goto /room/probe"); out=a.send("probe",2.5).replace("\r","")
    got=dict(re.findall(r"R(\d+):(\S*)",out))
    for i,(f,want) in enumerate(CASES): check(f"{f} = {want}", got.get(str(i))==want)
finally:
    p.terminate()
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
