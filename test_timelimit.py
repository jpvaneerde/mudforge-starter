"""A script that runs too long in wall-clock time is stopped, and the server carries on."""
import os,re,shutil,socket,subprocess,tempfile,time,urllib.request
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
open(tmp+"/lib/room/purse.c","w").write('''inherit "std/room";
void create() { set_short("Purse"); }
void init() { add_action("spin","spin"); add_action("quickie","quickie"); }
// slow on the clock but cheap to count, so the limit in this test can be wide enough for a busy machine to log in
int spin() { string s = repeat_string("ab cd ", 2400); while (1) regexp(({ s }), "([a-z]{40}|[0-9]{40}){40}q"); write("spun\\n"); return 1; }
int quickie() { write("quick\\n"); return 1; }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5360",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_LPC_MS="100",MUD_SLOW_MS="5",MUD_METRICS_BIND="127.0.0.1:5361")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT,text=True)
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
def connect():
    for _ in range(50):
        try: return socket.create_connection(("127.0.0.1",5360))
        except OSError: time.sleep(0.1)
class C:
    def __init__(s,n):
        s.s=connect(); s.s.settimeout(0.1); s.read(1)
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
def warm_up():
    """The first logins compile the login code, and on a slow machine that alone can pass the tiny limit
    this test sets. Log in and out until it works, so only the script under test can be too slow."""
    for _ in range(8):
        try:
            c=C("boss"); ok="What?" not in c.send("look"); c.s.close()
            if ok: return
        except Exception: pass
        time.sleep(0.5)
try:
    warm_up()
    a=C("boss"); a.send("goto /room/purse")
    out=a.send("spin",1.0)
    for _ in range(10):     # a busy runner may take a while to hit the limit
        if "time limit exceeded" in out: break
        out += a.read(1)
    if "time limit exceeded" not in out: print("   saw:", repr(out[-200:]))
    check("a slow script is stopped", "time limit exceeded" in out and "spun" not in out)
    check("a quick one is not", "quick" in a.send("quickie"))
    check("the game carries on", "Purse" in a.send("look"))
    m=urllib.request.urlopen("http://127.0.0.1:5361/metrics",timeout=3).read().decode()
    check("the timeout is counted", int(re.search(r"mud_lpc_timeouts_total (\d+)",m).group(1))>=1)
    check("the slow run is counted", int(re.search(r"mud_lpc_slow_total (\d+)",m).group(1))>=1)
    check("it is in the log", "slow LPC run" in open(tmp+"/server.log").read())
finally:
    p.kill()
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
