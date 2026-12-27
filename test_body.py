"""The body and the ways to go as data: attributes, slots, hands, directions and the attribute formulas of rules.txt."""
import os,re,shutil,subprocess,tempfile
import testworld
from testworld.client import Client
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
L=tmp+"/lib"
testworld.no_tutorial(L)
src='inherit "std/room";\nvoid create() { set_short("Probe"); }\nvoid init() { add_action("probe","probe"); }\nint probe(string arg) {\n'
src+='    write("ATTRS:" + implode("/daemon/body_d"->query_attributes(), ",") + "\\n");\n'
src+='    write("SLOTS:" + implode("/daemon/body_d"->query_slots(), ",") + "\\n");\n'
src+='    write("HANDS:" + "/daemon/body_d"->query_hands() + "\\n");\n'
src+='    write("HEAD:" + "/daemon/body_d"->is_slot("head") + "/daemon/body_d"->is_slot("tail") + "\\n");\n'
src+='    write("OPP:" + "/daemon/direction_d"->opposite("north") + "/daemon/direction_d"->opposite("up") + "/daemon/direction_d"->full("n") + "/daemon/direction_d"->full("in") + "\\n");\n'
src+='    write("STEP:" + "/daemon/direction_d"->query_steps()["west"][0] + "\\n");\n'
src+='    write("STR:" + "/daemon/body_d"->figure(this_player(), "attr_strike_percent", "0") + "\\n");\n'
src+='    write("HP:" + "/daemon/body_d"->figure(this_player(), "attr_hp_percent", "0") + "\\n");\n'
src+='    write("SLIP:" + "/daemon/body_d"->figure(this_player(), "attr_slip_percent", "0") + "\\n");\n'
src+='    write("UNSET:" + "/daemon/body_d"->figure(this_player(), "no_such_formula", "7 + 1") + "\\n");\n'
src+='    return 1;\n}\n'
open(L+"/room/probe.c","w").write(src)
env=dict(os.environ,MUD_BIND="127.0.0.1:5442",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
class C(Client):
    port, wait = 5442, 0.8
try:
    a=C("boss"); a.send("goto /room/probe"); out=a.send("probe",2.5).replace("\r","")
    got=dict(re.findall(r"([A-Z]+):(\S*)",out))
    check("attributes in order", got.get("ATTRS")=="might,agility,vigor,intellect,spirit")
    check("slots", got.get("SLOTS")=="head,body,shield")
    check("two hands", got.get("HANDS")=="2")
    check("head is a slot, tail is not", got.get("HEAD")=="10")
    check("opposites and short words", got.get("OPP")=="southdownnorthin")
    check("steps", got.get("STEP")=="-1")
    check("a plain character gets close to the base percentages", 95<=int(got.get("STR","0"))<=110 and 95<=int(got.get("HP","0"))<=110 and int(got.get("SLIP","1"))<=0)
    check("a missing formula uses its fallback", got.get("UNSET")=="8")
finally:
    p.terminate()
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
