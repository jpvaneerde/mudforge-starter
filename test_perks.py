"""Perks: what a people or class gives is read from the data files (cost, cooldown, power, xp) and applies by skill name or tag."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
env=dict(os.environ,MUD_BIND="127.0.0.1:5450",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
# give the humans some perks, and the mage class one: the data files alone decide what they do
_f=tmp+"/lib/etc/races.txt"; _r=open(_f).read(); open(_f,"w").write(_r.replace("|xp=5|","|xp=5,cost:water=-50,cost:bash=100,cooldown:flee=100,power:calm=1|"))
open(tmp+"/lib/etc/rules.txt","a").write("\ndiscipline_level|1\n")      # a number in rules.txt changes the game
open(tmp+"/lib/etc/disciplines.txt","a").write("swift|swift|test discipline|amount:smite=10\n")   # and a new discipline needs no code
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5450)); s.s.settimeout(0.1); s.read(1)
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
def cost(out,name):
    m=re.search(r"^[* ] "+name+r" \(level \d+, (\d+) mana\)",out,re.M); return int(m.group(1)) if m else None
try:
    a=C("boss")
    a.send("race human"); a.send("class mage"); a.send("advance boss 5")
    out=a.send("skills",1)
    check("a perk by tag: cost:water=-50 halves frost (8 mana) and aegis stays", cost(out,"frost")==4 and cost(out,"aegis")==8)
    check("a skill with no matching perk keeps its cost", cost(out,"fireball")==8)
    g=C("hgrd"); g.send("race human"); g.send("class guardian")
    check("a perk by skill name: cost:bash=100 doubles bash (4 mana)", cost(g.send("skills",1),"bash")==8)
    k=C("sgrd"); k.send("race stonekin"); k.send("class guardian")
    check("another people does not get the human perks", cost(k.send("skills",1),"bash")==4)
    h=C("hheal"); h.send("race human"); h.send("class healer")
    out=h.send("discipline",1)
    check("rules.txt: discipline_level|1 lets a level 1 healer choose; disciplines.txt lists a new one", "swift: test discipline" in out and "mending:" in out)
    check("a discipline from the data file can be taken", "take the swift discipline" in h.send("discipline swift"))
finally:
    p.terminate()
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
