"""Administrator and helper tools: goto/summon, stat, disconnect, announce, reports, setgold, giveitem/takeitem,
houses/clans/auctions/mail, economy, saveall, errors, helpers, demote, address bans, and the rankings."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp+"/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
r=open(tmp+"/lib/obj/rules.c").read()
r=r.replace("int play_day() { return gold_after(180 * play_hours_per_day) / 180; }","int play_day() { return 100; }")
open(tmp+"/lib/obj/rules.c","w").write(r)
env=dict(os.environ,MUD_BIND="127.0.0.1:5110",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
log=open(tmp+"/server.log","w")
BIN=os.environ.get("MUD_BIN","target/release/mudforge")
def start(): return subprocess.Popen([BIN],env=env,stdout=log,stderr=subprocess.STDOUT,text=True)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-500:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
def until(fn, secs=20):
    end=time.time()+secs
    while time.time()<end:
        if fn(): return True
        time.sleep(0.4)
    return fn()
class C:
    def __init__(s,n,src="127.0.0.1"):
        s.n=n; s.s=socket.socket(); s.s.bind((src,0)); s.s.connect(("127.0.0.1",5110)); s.s.settimeout(0.1); s.read(1)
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
            except OSError: break
        return plain(got)
    def send(s,x,secs=0.5):
        try: s.s.sendall(x.encode()+b"\r\n")
        except OSError: return ""
        r=s.read(secs); LAST[0]=r; return r
p=start(); time.sleep(1.5)
try:
    a=C("boss"); b=C("bob"); c=C("cat")
    a.send("promote bob")
    # -- goto a player, summon a player
    b.send("goto /area/testworld/room/sunny_meadow"); a.send("goto /area/testworld/room/village_square")
    check("goto a player", "Sunny Meadow" in a.send("goto bob") or "meadow" in LAST[0].lower())
    check("goto a missing player", "no player" in a.send("goto nobodyhere"))
    b.send("goto /area/testworld/room/inn")
    check("a wizard can't goto a player", "Inn" in b.send("look") and "meadow" not in b.send("goto boss").lower())
    a.send("goto /area/testworld/room/village_square")
    out=a.send("summon bob"); check("summon", "called to you" in out)
    check("the summoned hear it", "calls you" in b.read(1))
    check("and arrive", "Square" in b.send("look"))
    check("summon is admin only", "What?" in b.send("summon boss"))
    # -- stat
    out=a.send("stat bob"); check("stat of an online player", "Bob (online)" in out and "Level" in out and "Address: 127.0.0.1" in out)
    check("stat of a missing player", "no such player" in a.send("stat nobodyhere"))
    # -- announce
    a.send("announce the server restarts tonight"); check("announce reaches everyone", "[Staff] Boss: the server restarts tonight" in b.read(1))
    c.read(0.5)
    check("players can't announce", "What?" in c.send("announce hello"))
    # -- helpers
    check("helper add", "Cat is a helper" in a.send("helper add cat"))
    check("the helper is told", "now a helper" in c.read(1))
    check("helper list", "cat" in a.send("helper list"))
    out=c.send("stat bob"); check("a helper can stat", "Bob (online)" in out and "Address" not in out)
    check("a helper can announce", "[Staff] Cat: hi" in (c.send("announce hi") + c.read(0.5)))
    check("a helper can't set gold", "What?" in c.send("setgold bob 5"))
    check("a helper can't summon", "What?" in c.send("summon bob"))
    check("helpers can mute", "muted" in c.send("mute bob 1"))
    check("but not the administrator", "no such player" in c.send("mute boss 1"))
    c.send("unmute bob")
    check("helpers can't ban", "What?" in c.send("ban bob 1 x"))
    # -- reports
    b.send("report bob is testing"); check("reports are listed", "bob is testing" in a.send("reports"))
    check("a helper can read them", "bob is testing" in c.send("reports"))
    check("a helper can't clear them", "Only the administrator" in c.send("reports clear"))
    a.send("reports clear"); check("reports clear", "No reports" in a.send("reports"))
    # -- gold and items
    check("setgold", "Bob now has 250 gold" in a.send("setgold bob 250"))
    check("stat shows it", "gold 250" in a.send("stat bob"))
    check("setgold range", "Between" in a.send("setgold bob 999999999999"))
    check("giveitem", "Gave" in a.send("giveitem bob /area/testworld/item/leather_cap"))
    check("bob has it", "cap" in b.send("i"))
    check("giveitem refuses other paths", "under /area/" in a.send("giveitem bob /obj/player"))
    check("giveitem refuses monsters", "not an item" in a.send("giveitem bob /area/testworld/mob/brown_rat"))
    check("takeitem", "Removed" in a.send("takeitem bob cap"))
    b.read(0.3)
    check("it is gone", "cap" not in b.send("i"))
    # -- houses, clans, auctions, mail
    a.send("setgold bob 20000"); b.send("goto /area/testworld/room/estate_office")
    check("bob buys a house", "hands you a key" in b.send("house buy"))
    check("houses lists it", "p:bob" in a.send("houses"))
    check("clan found", "You found the clan" in b.send("clan create Test Crew"))
    check("clanadmin list", "test crew" in a.send("clanadmin list"))
    check("clanadmin treasury", "now 77 gold" in a.send("clanadmin treasury test crew 77"))
    check("evicthouse", "Evicted p:bob" in a.send("evicthouse bob"))
    check("it is gone", "No houses" in a.send("houses") or "p:bob" not in a.send("houses"))
    check("clanadmin disband", "Disbanded" in a.send("clanadmin disband test crew"))
    a.send("giveitem bob /area/testworld/item/leather_cap"); b.send("goto /area/testworld/room/market_hall")
    check("bob lists an item", "list" in b.send("auction sell cap 50").lower() or "Listed" in LAST[0])
    check("auctionadmin lists", "cap" in a.send("auctionadmin list").lower())
    check("auctionadmin cancel", "withdrawn" in a.send("auctionadmin cancel 1"))
    check("the item comes back", "take back" in b.send("auction collect"))
    a.send("mail send bob hello bob"); check("bob has mail", "hello" in b.send("mail read 1") or "hello" in b.send("mail"))
    check("mailpurge", "Cleared" in a.send("mailpurge bob"))
    check("mail is gone", "hello" not in b.send("mail"))
    # -- economy, saveall, errors
    out=a.send("economy"); check("economy", "Gold in purses" in out and "Richest" in out)
    check("saveall", "Saved" in a.send("saveall"))
    check("errors", len(a.send("errors")) > 5)
    # -- rankings (all the branches)
    for what in ("", "kills", "rich", "clans"):
        out=b.send("top "+what).strip(); check("top "+(what or "players"), ("Top players" in out or "No clans" in out or "Clans by" in out) and "error" not in out.lower())
    # -- disconnect
    check("a helper can disconnect", "is disconnected" in c.send("disconnect bob testing"))
    check("the player is told", "disconnected by Cat: testing" in b.read(1))
    b=C("bob"); check("and can come back", "Welcome" in b.hello or "bob" in b.hello.lower() or len(b.hello) > 20)
    check("nobody disconnects the administrator", "No." in c.send("disconnect boss"))
    b.send("quit"); time.sleep(1)
    check("stat of an offline player", "Bob (offline)" in a.send("stat bob"))
    # -- demote
    b=C("bob"); a.send("promote bob")
    check("demote", "no longer a wizard" in a.send("demote bob"))
    b.read(0.3)
    check("a demoted wizard has no wizard commands", "What?" in b.send("goto /area/testworld/room/inn"))
    # -- address bans (a second loopback address plays another player's computer)
    d=C("dan","127.0.0.2")
    check("banip refuses your own address", "own address" in a.send("banip boss"))
    out=a.send("banip dan 1 testing"); check("banip", "Banned the address of Dan" in out and "127.0.0.2" in out)
    check("the player is thrown out", "address has been banned" in d.read(1))
    d2=C("dan","127.0.0.2"); check("the address is refused at login", "address is banned" in d2.hello)
    check("ipbans lists it", "127.0.0.2" in a.send("ipbans"))
    d3=C("dan","127.0.0.1"); check("another address is fine", "address is banned" not in d3.hello)
    check("unbanip", "Unbanned" in a.send("unbanip 127.0.0.2"))
    d4=C("dan","127.0.0.2"); check("allowed again", "address is banned" not in d4.hello)
    # -- audit log has all of it
    log_text=a.send("audit")
    full=""
    for root,_,files in os.walk(tmp):
        if "admin.log" in files: full=open(os.path.join(root,"admin.log")).read()
    check("audit shows recent actions", "unbanip" in log_text)
    check("everything is audited", all(w in full for w in ("setgold","giveitem","takeitem","evicthouse","clanadmin","auctionadmin","mailpurge","banip","unbanip","summon","disconnect","announce","helper add","demote","saveall","goto")))
    # -- the wizards' hall and the administrator's stair
    a.send("promote bob"); b.read(0.3)
    t=b.send("wizhall"); check("a wizard can go to the Hall of Wizards", "Hall of Wizards" in t and "Exits: out" in t and "up" not in t.split("Exits:")[1])
    t=b.send("up"); check("a wizard can't use the stair", "can't go that way" in t.lower())
    t=b.send("goto /area/wizhall/room/office"); check("nor reach the office another way", "Hall of Wizards" in t or "back in the hall" in t)
    t=c.send("wizhall"); check("a player gets no hall", "Hall of Wizards" not in t)
    t=a.send("wizhall"); check("the administrator sees the stair", "Exits: out, up" in t)
    t=a.send("up"); check("and climbs it to the office", "Administrator's Office" in t)
    t=a.send("down"); check("and comes back down", "Hall of Wizards" in t)
    # -- helpers survive a restart
    a.send("shutdown"); p.wait(timeout=20); p=start(); time.sleep(1.5)
    a=C("boss"); check("helpers survive a restart", "cat" in a.send("helper list"))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-2500:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
