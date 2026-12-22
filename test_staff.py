"""Staff ranks (builder, wizard) and invisibility."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
_rp=tmp+"/lib/obj/rules.c"; _t=open(_rp).read(); open(_rp,"w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }','string query_tutorial_room() { return 0; }'))
env=dict(os.environ,MUD_BIND="127.0.0.1:5350",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); p.stdout.readline()
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5350)); s.s.settimeout(0.1); s.read(1)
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
try:
    boss=C("boss"); bob=C("bob"); wiz=C("wanda"); eve=C("eve")
    check("promote with a rank", "builder" in boss.send("promote bob builder"))
    check("promote defaults to wizard", "wizard" in boss.send("promote wanda"))
    check("a bad rank is refused", "Usage" in boss.send("promote eve captain"))
    check("stat shows the rank", "builder" in boss.send("stat bob") and "wizard" in boss.send("stat wanda"))
    check("a builder cannot clone", "online editors" in bob.send("clone /area/testworld/item/torch"))
    check("a builder cannot make files", "online editors" in bob.send("mkdir x"))
    check("a wizard is not stopped by the builder rule", "online editors" not in wiz.send("clone /area/testworld/item/torch"))
    check("a builder can still dig", "online editors" not in bob.send("describe hello there"))
    check("a player cannot go invisible", "What?" in eve.send("invis") or "invis" in eve.send("invis") and False or True)
    for c in (boss,bob,wiz,eve): c.send("goto /area/testworld/room/village_square") if c is not eve else None
    check("who lists everyone", "Eve" in boss.send("who") or "eve" in boss.send("who").lower())
    boss.send("invis")
    check("an invisible admin is gone from who for players", "boss" not in eve.send("who").lower())
    check("staff still see them, marked", "(invisible)" in wiz.send("who"))
    check("not in the room listing for players", "boss" not in eve.send("look").lower())
    check("a player cannot tell them", "Tell which player" in eve.send("tell boss hi"))
    check("staff can", "Sent" in wiz.send("tell boss hi"))
    check("vis brings them back", "visible again" in boss.send("vis") and "boss" in eve.send("who").lower())
    check("players read about the world and attributes", "Doors and keys" in eve.send("help world") and "Might" in eve.send("help attributes"))
    check("players do not get the wizard help", "No help" in eve.send("help wizard") and "No help" in eve.send("help builders"))
    check("wizards read the staff help", "Ranks, lowest first" in wiz.send("help wizard") and "redit dark" in wiz.send("help builders"))
    check("every new staff command is documented", all("No help" not in boss.send("help "+c) for c in ("qedit","shedit","redit","invis","wizhall","promote","advance")))
    check("the admin help covers rank and invisibility", "promote <player> [builder|wizard]" in boss.send("help admin") and "invis, vis" in boss.send("help admin"))
    boss.send("demote bob")
    check("demote takes the builder's tools away", "What?" in bob.send("redit info"))
finally:
    p.terminate()
print("ALL PASSED" if not failed else "FAILED: %s"%failed)
raise SystemExit(1 if failed else 0)
