"""Perks: what a people or class gives is read from the data files (cost, cooldown, power, xp) and applies by skill name or tag."""
import os,re,shutil,subprocess,tempfile
import testworld
from testworld.client import Client
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
testworld.no_tutorial(tmp + "/lib")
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
class C(Client):
    port, wait = 5450, 0.6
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
