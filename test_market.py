"""Trading, the auction house and mail."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
open(tmp+"/lib/room/purse.c","w").write('''inherit "std/room";
void create() { set_short("Purse"); }
void init() { add_action("rich","rich"); }
int rich() { load_object("/room/payer")->pay(this_player()); return 1; }
''')
open(tmp+"/lib/room/payer.c","w").write('''inherit "std/monster";
void create() { ::create(); set_short("a payer"); }
void pay(object p) { p->reward(0, 100, "test"); }
''')
env=dict(os.environ,MUD_BIND="127.0.0.1:5250",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-300:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.n=n; s.s=socket.create_connection(("127.0.0.1",5250)); s.s.settimeout(0.1); s.read(1)
        s.hello=s.send(n)+s.send("correcthorse",2)+s.send("")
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
    def send(s,x,secs=0.5):
        s.s.sendall(x.encode()+b"\r\n"); r=s.read(secs); LAST[0]=r; return r
try:
    a=C("boss"); b=C("bob"); c=C("cat")
    a.send("promote bob"); a.send("promote cat")
    for w in (b,c):
        w.send("goto /room/purse")
        for _ in range(20): w.send("rich",0.1)
    for w in (b,c): w.send("goto /area/testworld/room/market_hall")
    a.send("goto /room/purse"); a.send("clone /area/testworld/item/sharp_dagger"); a.send("clone /area/testworld/item/leather_cap"); a.send("drop dagger"); a.send("drop cap")
    b.send("goto /room/purse"); b.send("get dagger"); b.send("get cap"); b.send("goto /area/testworld/room/market_hall")
    # -- trade
    check("ask to trade", "You ask Cat" in b.send("trade cat"))
    check("the request arrives", "asks to trade" in c.read(0.5))
    check("agree", "You start trading" in c.send("trade bob"))
    check("add a thing", "sharp dagger" in b.send("trade add dagger"))
    check("add gold", "500 gold" in b.send("trade gold 500"))
    check("the other sees it", "sharp dagger" in c.read(0.5))
    check("not enough gold to promise", "Offer how much" in c.send("trade gold 99999"))
    c.send("trade gold 100")
    out=c.send("trade accept"); check("one accept waits", "Waiting for Bob" in out)
    b.send("trade accept"); out=c.send("trade accept")
    time.sleep(0.5); check("the trade completes", "complete a trade" in out or "complete a trade" in c.read(0.5))
    check("cat has the dagger", "sharp dagger" in c.send("i"))
    check("gold moved: bob gave 500 and got 100", "Gold 1600" in b.send("i"))
    check("not trading any more", "not trading" in b.send("trade show"))
    check("trade needs the same room", "no one like that" in b.send("trade nobody"))
    # -- auction
    check("browse empty", "Nothing is listed" in c.send("auction"))
    check("sell needs a price", "Usage" in c.send("auction sell dagger"))
    out=c.send("auction sell dagger 200"); check("listing", "Listed a sharp dagger for 200 gold (fee 10)" in out)
    check("it is listed", "sharp dagger" in b.send("auction list"))
    check("can't buy your own", "your own" in c.send("auction buy 1"))
    b.send("goto /area/testworld/room/village_square")
    check("auction only at the hall", "Market Hall" in b.send("auction buy 1"))
    b.send("goto /area/testworld/room/market_hall")
    check("buying", "You buy a sharp dagger" in b.send("auction buy 1"))
    check("the seller gets mail", "auction house" in c.send("mail").lower())
    check("proceeds wait", "180 gold" in c.send("auction mine"))
    out=c.send("auction collect"); check("collecting", "You collect 180 gold" in out)
    a.send("clone /area/testworld/item/leather_cap"); a.send("drop cap"); c.send("goto /room/purse"); c.send("get cap"); c.send("goto /area/testworld/room/market_hall")
    check("a second listing", "Listed a leather cap" in c.send("auction sell cap 100"))
    out=c.send("auction cancel 2")
    c.read(0.2); a.send("goto /area/testworld/room/market_hall")
    for n in range(1, 15):      # both hands and the bag
        a.send("clone /area/testworld/item/torch"); a.send("drop torch")
        if "You take" not in c.send("get torch"): break
    full = c.send("auction collect"); check("with full hands it says that things wait", "stay until you have room" in full and "Nothing" not in full)
    for _ in range(n): c.send("drop torch")
    check("cancel and take back", "Withdrawn" in out and "take back" in c.send("auction collect"))
    # -- mail
    check("no mail", "no mail" in b.send("mail"))
    check("mail to nobody", "no player" in b.send("mail send nobody hello"))
    check("sending mail", "Sent to Cat" in b.send("mail send cat the dagger was a bargain"))
    check("the recipient is told", "new mail" in c.read(0.5))
    out=c.send("mail"); check("list shows it", "bob" in out.lower() and "dagger" in out)
    check("reading", "bargain" in c.send("mail read 2") or "bargain" in c.send("mail read 1"))
    c.send("mail delete all"); check("delete all", "no mail" in c.send("mail"))
    c.send("mail send bob offline test"); b.send("quit anyway"); time.sleep(1)
    c.send("mail send bob while you were out")
    b=C("bob"); check("mail waits while offline", "unread" in b.hello)
    # -- persistence
    a.send("shutdown"); p.wait(timeout=15)
    p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT,text=True); time.sleep(1.5)
    b=C("bob"); check("mail survives a restart", "unread" in b.hello)
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-2000:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
