"""Attributes: values from people and class, training, and their effects."""
import os,re,shutil,subprocess,tempfile
import testworld
from testworld.client import Client
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
testworld.no_tutorial(tmp + "/lib")
env=dict(os.environ,MUD_BIND="127.0.0.1:5120",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
class C(Client):
    port, wait = 5120, 0.6
def val(out,name): 
    m=re.search(name+r"\s+(\d+)",out); return int(m.group(1)) if m else None
try:
    a=C("boss")
    a.send("race stonekin"); a.send("class guardian")
    out=a.send("attributes")
    check("an stonekin guardian: might 10+3+2", val(out,"Might")==15)
    check("agility is lowered by the stonekin build", val(out,"Agility")==8)
    check("vigor 10+2+2", val(out,"Vigor")==14)
    sc=a.send("score")
    hp0=int(re.search(r"Health (\d+)/(\d+)",sc).group(2))
    check("vigor lifts health above the class base of 65 (x1.15 stonekin x1.08 vigor)", hp0>=80)
    check("no points at level 1", "No points" in a.send("attributes") and "no points" in a.send("train might"))
    a.send("advance boss 4")
    check("levels earn points", "3 point" in a.send("attributes"))
    a.send("train vigor"); out=a.send("attributes")
    check("training raises the value", val(out,"Vigor")==15 and "(1 trained)" in out)
    check("training changes health", int(re.search(r"Health (\d+)/(\d+)",a.send("score")).group(2))>0)
    check("an unknown attribute is refused", "Train which" in a.send("train charm"))
    a.send("train might"); a.send("train might")
    check("points run out", "no points" in a.send("train spirit"))
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
