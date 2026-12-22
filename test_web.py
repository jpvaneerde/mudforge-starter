"""The web client: the page, the WebSocket bridge, GMCP, window size and screen reader messages, the
per-address limit, and the player's address through a proxy."""
import os,re,shutil,socket,subprocess,tempfile,time,urllib.request,warnings
import testworld
warnings.filterwarnings("ignore", category=DeprecationWarning)
from websockets.sync.client import connect
from websockets.exceptions import InvalidStatus
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
env=dict(os.environ,MUD_BIND="127.0.0.1:5380",MUD_WEB_BIND="127.0.0.1:5381",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",
         MUD_IP_CONNECTIONS="3",MUD_WEB_TRUST_PROXY="1")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class W:
    """a browser: binary frames in, text lines out"""
    def __init__(s, name, forwarded=None):
        s.ws=connect("ws://127.0.0.1:5381/play/ws", additional_headers={"X-Forwarded-For": forwarded} if forwarded else None)
        s.raw=b""; s.read(1)
        if name: s.hello=s.send(name)+s.send("correcthorse",2)+s.send("")
    def read(s,secs):
        got=b""; end=time.time()+secs
        while time.time()<end:
            try: got+=s.ws.recv(timeout=0.1)
            except TimeoutError: pass
            except Exception: break
        s.raw+=got
        # what a person reads: telnet sequences out
        text=re.sub(rb"\xff\xfa.*?\xff\xf0", b"", got, flags=re.S)
        text=re.sub(rb"\xff[\xfb-\xfe].", b"", text)
        return plain(text.decode(errors="replace"))
    def send(s,x,secs=0.5): s.ws.send(x); return s.read(secs)
try:
    page=urllib.request.urlopen("http://127.0.0.1:5381/play").read().decode()
    check("the page is served", "<title>MudForge Starter</title>" in page and "WebSocket" in page)
    b=W("bob", forwarded="203.0.113.7, 10.0.0.1")
    check("a browser plays", "Square" in b.send("look"))
    check("GMCP comes with it", b"Room.Info" in b.raw and b"Char.Vitals" in b.raw)
    b.ws.send("\x01size 100 30"); time.sleep(0.2)
    out=b.send("client"); check("the window size arrives", "width          100" in out and "MUDFORGE-WEB" in out)
    b.ws.send("\x01reader 1"); time.sleep(2.5)
    out=b.read(0.5)+b.send("client"); check("a screen reader can be reported", "screen_reader  1" in out)
    a=W("boss", forwarded="203.0.113.9")
    out=a.send("stat bob"); check("behind the ingress, the player's own address is seen", "Address: 10.0.0.1" in out)
    c=W("cat", forwarded="198.51.100.1"); c2=W("catb", forwarded="198.51.100.1"); c3=W("catc", forwarded="198.51.100.1")
    try:
        W("catd", forwarded="198.51.100.1"); check("the per-address limit holds for browsers", False)
    except InvalidStatus as e:
        check("the per-address limit holds for browsers", e.response.status_code == 429)
    d=W(None, forwarded="192.0.2.5"); d.send("dora"); d.send("correcthorse",2); d.send(""); d.send("quit",1)
    e=W(None, forwarded="192.0.2.5"); e.send("dora",1)
    check("a password prompt turns echo off, so the page hides it", b"\xff\xfb\x01" in e.raw)
    b.ws.send("quit"); time.sleep(0.5)
    check("quitting closes the socket", "Wait" not in b.read(0.5))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-1500:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
