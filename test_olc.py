"""The online editors: medit and oedit write files that load, keep text safe, stay in the wizard's own folder."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
env=dict(os.environ,MUD_BIND="127.0.0.1:5280",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_IP_CONNECTIONS="20")
log=open(tmp+"/server.log","w")
BIN=os.environ.get("MUD_BIN","target/release/mudforge")
p=subprocess.Popen([BIN],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
failed=[]; LAST=[""]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-600:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
def plain(t): return re.sub("\x1b\\[[0-9;]*m","",t)
class C:
    def __init__(s,n):
        s.s=socket.create_connection(("127.0.0.1",5280)); s.s.settimeout(0.1); s.read(1)
        s.send(n); s.send("correcthorse",2); s.send("",1.5); s.send("skip",1)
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
    def send(s,x,secs=0.6):
        s.s.sendall(x.encode()+b"\r\n"); r=s.read(secs); LAST[0]=r; return r
try:
    a=C("boss"); w=C("wanda"); pl=C("pete")
    a.send("promote wanda")
    check("a monster is made", "Made /area/built/mob/cave_bat" in a.send("medit new cave_bat"))
    a.send("medit cave_bat level 3"); a.send("medit cave_bat aggressive off")
    a.send('medit cave_bat long A bat "with" teeth; destruct(this_object()); \\ end')
    src=open(tmp+"/lib/area/built/mob/cave_bat.c").read()
    check("typed text can't become code", '"A bat \'with\' teeth; destruct(this_object());  end"' in src and src.count('"') % 2 == 0)
    check("a resistance", "Done." in a.send("medit cave_bat resist fire -25"))
    check("a topic", "Done." in a.send("medit cave_bat topic hello = Squeak!"))
    check("bad numbers are refused", "out of range" in a.send("medit cave_bat level 99"))
    check("an item is made", "Made /area/built/item/iron_helm" in a.send("oedit new iron_helm armour"))
    a.send("oedit iron_helm slot head"); a.send("oedit iron_helm armour 3"); a.send("oedit iron_helm resist cold 15")
    check("an item shows its fields", "resist      cold 15" in a.send("oedit iron_helm") and "an iron helm" in LAST[0])
    check("a field the type lacks is refused", "has no damage" in a.send("oedit iron_helm damage 5"))
    a.send("oedit new bat_wing item"); a.send("medit cave_bat loot /area/built/item/bat_wing 50")
    a.send("goto /area/testworld/room/sunny_meadow")
    check("the room is stocked with it", "Added" in a.send("addmob /area/built/mob/cave_bat"))
    check("and it is there", "A cave bat" in a.send("look"))
    out=a.send("consider bat"); check("its level and weakness show", "level 3" in out and "weak to fire" in out)
    check("it talks", "Squeak!" in a.send("ask bat about hello"))
    a.send("clone /area/built/item/iron_helm"); a.send("get helm"); a.send("wear helm")
    # an ordinary wizard: own folder only
    w.send("goto /wizards/wanda") 
    check("a wizard's monster goes to their own folder", "Made /wizards/wanda/mob/imp" in w.send("medit new imp"))
    check("loot can't come from another wizard", "isn't yours" in w.send("medit imp loot /wizards/boss/item/x 10"))
    check("a wizard can't touch the administrator's", "There is no monster cave_bat" in w.send("medit cave_bat level 9"))
    check("players can't use the editors", "What?" in pl.send("medit new thing"))
    check("everything is in the audit log", "medit" in a.send("audit"))
    # what a builder changes shows after unstock and addmob; the room does not have to load again
    w.send("goto home"); w.send("addmob imp")
    w.send("qedit new errand"); w.send("qedit errand step wear cap Wear a cap."); w.send("qedit errand step talk imp Show the imp."); w.send("qedit errand publish")
    check("the imp gives the quest", "Done." in w.send("medit imp quest wanda_errand"))
    check("the one that stands there does not know it yet", "nothing to say" in w.send("ask imp about work"))
    check("unstock takes it away at once", "Removed" in w.send("unstock imp") and "imp" not in w.send("look"))
    check("the new one is as it was changed", "Added" in w.send("addmob imp") and "Since you ask" in w.send("ask imp about work"))
    check("halfway it tells you to go on", "Finish what I asked" in w.send("ask imp about work"))
    w.send("qedit errand title A small errand")
    check("a quest that is changed goes on for who is at it", "A small errand: Wear a cap." in w.send("quests"))
    w.send("oedit new cap armour"); w.send("oedit cap slot head"); w.send("additem cap"); w.send("get cap"); w.send("wear cap")
    w.send("qedit errand step remove 2")
    check("also when the step someone was at is gone", "A small errand: Wear a cap." in w.send("quests"))
    w.send("qedit errand step talk imp Show the imp."); w.send("remove cap"); w.send("wear cap")
    out=w.send("ask imp about work")
    check("the answer at the end of a quest is that of the end", "Quest complete" in out and "Finish what I asked" not in out and "You have done all I asked" in out)
    # what a wizard's monster does by itself, it does in the workshop too, and nowhere else
    w.send("dig north Hall")
    open(tmp+"/lib/wizards/wanda/mob/hound.c","w").write('inherit "std/foe";\nvoid create() { ::create(); setup("a hound", "hound", 1); set_state("follow"); }\n')
    w.send("clone mob/hound"); w.send("north"); w.read(7)
    check("a wizard's monster follows into the next room", "hound" in w.send("look"))
    w.send("south"); w.read(7); w.send("out"); w.read(7)
    check("but not out of the wizard's rooms", "hound" not in w.send("look"))
    # a wizard's thing can be put down anywhere
    w.send("goto /area/testworld/room/village_square")
    check("a wizard's thing is dropped in the game's own rooms", "You drop a cap" in w.send("drop cap") and "cap" in w.send("look"))
    # an error behind which a wizard's code is names the wizard, also when it happens elsewhere
    open(tmp+"/lib/wizards/wanda/item/lump.c","w").write('inherit "std/object";\nvoid create() { set_short("a lump"); set_ids(({ "lump" })); set_use("poke", "@poked"); }\n'
        'void init() { add_action("squeeze", "squeeze"); }\nint squeeze(string arg) { environment(this_player())->set_short("Mine"); return 1; }\n')
    w.send("clone item/lump"); w.send("squeeze lump")
    out=a.send("errors"); check("the error says whose code it was", "code of the wizard wanda was at work" in out)
    check("and the wizard sees it too", "wanda was at work" in w.send("errors"))
    # survives a restart
    a.send("shutdown"); p.wait(timeout=20); p=subprocess.Popen([BIN],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
    a=C("boss")
    check("the editors remember after a restart", "level       3" in a.send("medit cave_bat") and "Done." in a.send("medit cave_bat level 4"))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-1500:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
