"""The web client: the page, the WebSocket bridge, GMCP, window size and screen reader messages, the
per-address limit, and the player's address through a proxy."""
import json,os,re,urllib.error,shutil,socket,subprocess,tempfile,time,urllib.request,warnings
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
# a plugin's button, a colour of the game's own, and a picture beside its page
os.makedirs(tmp+"/lib/game/etc",exist_ok=True); os.makedirs(tmp+"/lib/game/web",exist_ok=True)
open(tmp+"/lib/game/etc/web.txt","w").write("colour|bg|#102030\nbutton|rest|Take a rest|rest\nbutton|bankbook|bank|balance|bank\n-section|chat\n-button|map\nbar|rage|Fury|#ff0000\n")
open(tmp+"/lib/game/etc/pools.txt","w").write("rage|rage|rp|empty|100|0|||\n")
open(tmp+"/lib/game/web/logo.svg","w").write("<svg/>"); open(tmp+"/lib/game/web/secret.txt","w").write("x")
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
    setup=re.search(rb"Client\.Setup (\{.*?\})\xff\xf0",b.raw,re.S); setup=json.loads(setup[1]) if setup else {}
    check("the page is told how the game wants to look", setup.get("colours",{}).get("bg")=="#102030" and ["health","Health","#d9534f"] in setup["bars"])
    check("a pool of the game's own has a bar", ["rage","Fury","#ff0000"] in setup.get("bars",[]))
    check("buttons are added and taken away", ["Take a rest","rest"] in setup.get("buttons",[]) and ["bank","balance"] in setup["buttons"] and "map" not in [x[0] for x in setup["buttons"]])
    check("and so are parts of the panel", "chat" not in [x[0] for x in setup.get("sections",["chat"])])
    get=lambda path: urllib.request.urlopen("http://127.0.0.1:5381/play/"+path)
    check("a picture beside the page is served", get("files/logo.svg").headers["content-type"]=="image/svg+xml")
    for bad in ("files/secret.txt","files/..%2fgame.txt","files/..%2f..%2fetc%2fweb.svg"):
        try: get(bad); check("nothing else is: "+bad, False)
        except urllib.error.HTTPError as e: check("nothing else is: "+bad, e.code==404)
    open(tmp+"/lib/game/web/client.html","w").write("<title>MudForge</title>mine")
    check("a game may have a page of its own", get("").read().decode()=="<title>MudForge Starter</title>mine")
    os.remove(tmp+"/lib/game/web/client.html")
    b.ws.send("\x01size 100 30"); time.sleep(0.2)
    out=b.send("client"); check("the window size arrives", "width          100" in out and "MUDFORGE-WEB" in out)
    b.ws.send("\x01reader 1"); time.sleep(2.5)
    out=b.read(0.5)+b.send("client"); check("a screen reader can be reported", "screen_reader  1" in out)
    a=W("boss", forwarded="127.0.0.9")
    out=a.send("stat bob"); check("behind the ingress, the player's own address is seen", "Address: 10.0.0.1" in out)
    c=W("cat", forwarded="198.51.100.1"); c2=W("catb", forwarded="198.51.100.1"); c3=W("catc", forwarded="198.51.100.1")
    try:
        W("catd", forwarded="198.51.100.1"); check("the per-address limit holds for browsers", False)
    except InvalidStatus as e:
        check("the per-address limit holds for browsers", e.response.status_code == 429)
    d=W(None, forwarded="192.0.2.5"); d.send("dora"); d.send("correcthorse",2); d.send(""); d.send("quit",1)
    e=W(None, forwarded="192.0.2.5"); e.send("dora",1)
    check("a password prompt turns echo off, so the page hides it", b"\xff\xfb\x01" in e.raw)
    # on a phone: a few lines above the text, the rest behind a button (where a browser is installed)
    try:
        from playwright.sync_api import sync_playwright
        with sync_playwright() as w:
            browser = w.chromium.launch(executable_path=shutil.which("google-chrome") or shutil.which("chromium"), args=["--no-sandbox"]); page = browser.new_page(viewport={"width": 375, "height": 667}, extra_http_headers={"X-Forwarded-For": "192.0.2.9"})
            faults = []; page.on("pageerror", lambda e: faults.append(str(e)))
            page.goto("http://127.0.0.1:%s/play" % env["MUD_WEB_BIND"].split(":")[-1]); time.sleep(1)
            for line in ("wren", "correcthorse", "", "race human", "class warrior", "map", "score"):
                page.locator("#cmd").fill(line); page.keyboard.press("Enter"); time.sleep(1)
            tall = lambda what: page.evaluate("document.querySelector('%s').getBoundingClientRect().height" % what)
            small = tall("#side"); check("on a phone the panel takes little room", small < 160 and tall("#out") > 400)
            check("and the text is followed to its end", page.evaluate("(o => o.scrollTop + o.clientHeight >= o.scrollHeight - 2)(document.querySelector('#out'))"))
            page.locator("#more").click(); time.sleep(0.3); check("the rest is behind a button", tall("#side") > small and page.locator("#reconnect").is_visible())
            check("no faults in the page", faults == []); browser.close()
    except Exception as e:
        if "playwright" not in str(e).lower() and "executable" not in str(e).lower(): raise
        print("skipped - no browser here for the page itself")
    b.ws.send("quit anyway"); time.sleep(0.5)
    check("quitting closes the socket", "Wait" not in b.read(0.5))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-1500:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
