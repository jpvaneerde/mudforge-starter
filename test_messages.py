"""Messages: parts, widths, choices and colour tags, and what stays literal."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
L=tmp+"/lib"
_rp=L+"/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
open(L+"/etc/messages.txt","a").write("""t_plain|Hello %1, you have %2 gold.
t_width|[%1:8][%2:>6]
t_plural|You have %1 {%1|coin|coins}.
t_plural2|You claim %1 thing{%1||s}.
t_yes|It is {%1?open|shut}.
t_colour|{danger}Ouch %1!{/} Fine.
t_style|{bold green}Yes{/}
t_open|{good}no end
t_bad|{nonesuch}x{/} and { alone and 100% sure
""")
open(L+"/room/probe.c","w").write('''inherit "std/room";
void create() { set_short("Probe"); }
void init() { add_action("probe","probe"); }
int probe(string arg) {
    write("A:" + "/daemon/message_d"->text("t_plain", ({ "Bob", 5 })) + "\\n");
    write("B:" + "/daemon/message_d"->text("t_width", ({ "ab", 42 })) + "\\n");
    write("C:" + "/daemon/message_d"->text("t_plural", ({ 1 })) + "|" + "/daemon/message_d"->text("t_plural", ({ 3 })) + "\\n");
    write("D:" + "/daemon/message_d"->text("t_plural2", ({ 1 })) + "|" + "/daemon/message_d"->text("t_plural2", ({ 2 })) + "\\n");
    write("E:" + "/daemon/message_d"->text("t_yes", ({ 1 })) + "|" + "/daemon/message_d"->text("t_yes", ({ 0 })) + "\\n");
    write("F:" + "/daemon/message_d"->text("t_colour", ({ "{good}" })) + "\\n");
    write("G:" + "/daemon/message_d"->text("t_style", ({ })) + "\\n");
    write("H:" + "/daemon/message_d"->text("t_open", ({ })) + "\\n");
    write("I:" + "/daemon/message_d"->text("t_bad", ({ })) + "\\n");
    write("J:" + "/daemon/message_d"->text("t_plain", ({ "x" })) + "\\n");
    write("K:" + "/daemon/message_d"->tint("hi", "danger") + "|" + "/daemon/message_d"->tint("hi", "nonesuch") + "\\n");
    return 1;
}
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5440",MUD_LIB=L,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def raw(t): return t
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5440)); s.s.settimeout(0.1); s.read(1)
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
        return got
    def send(s,x,secs=0.8): s.s.sendall(x.encode()+b"\r\n"); return s.read(secs)
try:
    a=C("boss"); a.send("goto /room/probe"); out=a.send("probe",1.5)
    plain=re.sub("\x1b\\[[0-9;]*m","",out)
    L_={l[0]:l[2:] for l in plain.replace("\r","").split("\n") if len(l)>2 and l[1]==":"}
    check("parts fill in", L_.get("A")=="Hello Bob, you have 5 gold.")
    check("a width pads left aligned, :> right aligns", L_.get("B")=="[ab      ][    42]")
    check("{%1|coin|coins} picks by the number 1", L_.get("C")=="You have 1 coin.|You have 3 coins.")
    check("an empty half works ({%1||s})", L_.get("D")=="You claim 1 thing.|You claim 2 things.")
    check("{%1?a|b} picks by truth", L_.get("E")=="It is open.|It is shut.")
    check("tags are removed and an argument that looks like a tag stays", L_.get("F")=="Ouch {good}! Fine.")
    check("a style written out works", L_.get("G")=="Yes")
    check("a tag left open ends with the message", L_.get("H")=="no end")
    check("an unknown tag and a lone brace stay as written (a stray {/} is dropped)", L_.get("I")=="{nonesuch}x and { alone and 100% sure")
    check("a missing part shows as %n", L_.get("J")=="Hello x, you have %2 gold.")
    check("tint with a missing name gives the text", L_.get("K")=="hi|hi")
    check("a colour is a real escape code", "\x1b[1;31mOuch" in out and "\x1b[1;32mYes" in out)
    log=open(L+"/data/log/data.log").read() if os.path.exists(L+"/data/log/data.log") else ""
    check("an unknown tag is reported in data.log", "nonesuch" in log)
finally:
    p.terminate()
print("PASS" if not failed else "FAILED:",failed)
raise SystemExit(1 if failed else 0)
