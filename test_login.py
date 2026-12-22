"""The steps of making a character come from /etc/login.txt: add an agreement and a question of your own, and change the order."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); L=tmp+"/lib"; shutil.copytree("lib",L,ignore=shutil.ignore_patterns("data"))
testworld.install(L)
open(L+"/etc/login.txt","w").write("agree|rules|login_rules|\nclass|\nrace|\nchoose|gender|login_gender|woman,man,other\n")
open(L+"/etc/messages.txt","a").write("login_rules|Be kind to each other.\nlogin_gender|Who are you?\n")
open(L+"/room/probe.c","w").write('inherit "std/room";\nvoid create(){ set_short("Probe"); set_long("."); }\nvoid init(){ add_action("me","probe"); }\nint me(){ write("I=" + this_player()->query_prop("choice_gender") + "\\n"); return 1; }\n')
_g=open(L+"/etc/game.txt").read(); open(L+"/etc/game.txt","w").write(re.sub(r"(?m)^tutorial_room\|.*","tutorial_room|/room/probe",_g))
env=dict(os.environ,MUD_BIND="127.0.0.1:5500",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
s=socket.create_connection(("127.0.0.1",5500)); s.settimeout(0.1)
def read(secs=1.0):
    got,end="",time.time()+secs
    while time.time()<end:
        try:
            d=s.recv(65536)
            if not d: break
            got+=d.decode(errors="replace")
        except socket.timeout: pass
    return plain(got)
def send(x,secs=1.0): s.sendall(x.encode()+b"\r\n"); return read(secs)
try:
    read(); send("newaccount"); send("kate"); t=send("correcthorse",3)
    check("the account has its hall", "Hall of Faces" in t)
    send("new"); t=send("vera")
    check("the first step is the agreement", "Be kind" in t and "cancel" in t)
    check("anything but yes repeats it", "Type yes" in send("no"))
    t=send("yes"); check("then the class, as the file orders it", "Choose a class" in t and "go back" in t)
    t=send("1"); check("then a people that may take it", "Choose a people" in t)
    check("b goes back a step", "Choose a class" in send("b"))
    send("1"); t=send("1"); check("then the game's own question", "Who are you?" in t and "Other" in t)
    send("3",3)
    check("the answer stays on the character", "I=other" in send("probe"))
finally:
    p.terminate()
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
