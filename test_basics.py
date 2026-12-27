"""New players and everyday play: the tutorial, help, socials and emote, channels, ignore, finger, reply, the bank."""
import os,shutil,subprocess,tempfile,time
import testworld
from testworld.client import Client, LAST
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
env=dict(os.environ,MUD_BIND="127.0.0.1:5130",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_IP_CONNECTIONS="20")
log=open(tmp+"/server.log","w")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
failed=[]
def check(what, ok):
    if not ok: print("   last output:",repr(LAST[0][-600:]))
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
class C(Client):
    port, wait = 5130, 0.5
try:
    # ---- the tutorial
    a=C("boss")
    n=C("nova")
    check("a new character starts in the tutorial", "Farmhouse Loft" in n.hello)
    check("the guide says what to try", "Guide:" in n.hello + n.read(1.5))
    check("scenery can be looked at", "Five rooms lie ahead" in n.send("look sign"))
    out=n.send("north",1.5); check("the trainer hands out gear", "practice sword" in out)
    check("gear to wield", "You wield" in n.send("wield sword"))
    n.send("wear vest"); out=n.send("north",1.5); check("the training yard has a scarecrow", "scarecrow" in out)
    n.send("class guardian"); check("consider works on the scarecrow", "chance of dying" in n.send("consider scarecrow"))
    n.send("kill scarecrow",1)
    for _ in range(30):
        if "scarecrow" not in n.send("look").split("Exits:")[1]: break
        time.sleep(1)
    check("the scarecrow can be beaten", "scarecrow" not in n.send("look").split("Exits:")[1])
    out=n.send("north",1.5); check("the healer gives a potion", "potion" in out)
    n.send("north",1.5); out=n.send("north",1.5)
    check("the last room is the gate", "Village Gate" in out)
    out=n.send("north",1); check("walking out finishes it, with gold", "20 gold" in out and "Village Square" in out)
    check("and the newbie channel hears of it", "has just arrived" in a.read(0.5))
    s=C("skipper"); out=s.send("skip",1); check("skip goes straight to the village", "Village Square" in out)
    s.send("quit anyway"); time.sleep(0.5); s=C("skipper"); check("a returning player is not sent back", "Village Square" in s.hello)
    # ---- help
    out=n.send("help"); check("help has an index by category", "Starting out" in out and "Fighting" in out)
    check("help on a command", "kill <monster>" in n.send("help kill"))
    out=n.send("help mage"); check("help on a class lists its skills", "fireball" in out and "level  1" in out)
    check("help on a skill", "a blast of fire" in n.send("help fireball"))
    check("help search", "command" in n.send("help search bank") and "bank" in LAST[0])
    check("commands lists every command", "Getting around" in n.send("commands") and "Talking" in LAST[0])
    check("staff help is for staff", "No help" in n.send("help building") and "medit" in a.send("help building"))
    # ---- socials and emote
    a.send("goto /area/testworld/room/village_square"); a.read(0.3); n.read(0.3)
    check("a social alone", "You smile." in n.send("smile") and "Nova smiles." in a.read(0.5))
    check("a social at someone", "You wave to Boss." in n.send("wave boss") and "Nova waves to you." in a.read(0.5))
    check("emote", "Nova stretches lazily" in (n.send("emote stretches lazily") + a.read(0.5)))
    check("socials lists them", "Socials (" in n.send("socials"))
    # ---- channels
    out=n.send("newbie where is the bank?"); check("the newbie channel", "[newbie] Nova: where is the bank?" in out + a.read(0.5))
    time.sleep(2.1)
    a.send("newbie north of the market hall"); out=n.read(0.8); check("staff are marked", "Boss (staff)" in out)
    time.sleep(2.1)
    check("a channel can be turned off", "off" in n.send("market off"))
    a.send("market selling a sword"); time.sleep(0.3); check("and is then not heard", "[market]" not in n.read(0.5))
    check("channels lists them", "market   off" in n.send("channels"))
    check("history per channel", "where is the bank" in n.send("history newbie"))
    # ---- tell, reply, ignore, finger
    a.send("tell nova hello there"); n.read(0.3)
    check("reply answers the last tell", "Sent." in n.send("reply hi boss") and "Nova tells you: hi boss" in a.read(0.5))
    s.read(0.3); check("ignore", "You ignore Nova" in s.send("ignore nova"))
    check("an ignored tell is refused", "not listening" in n.send("tell skipper hi"))
    check("an ignored social is refused", "not listening" in (s.send("goto /area/testworld/room/village_square") + n.send("poke skipper")) or "There is no skipper" in LAST[0])
    check("the staff can't be ignored", "can't be ignored" in s.send("ignore boss"))
    s.send("ignore nova")
    out=n.send("finger skipper"); check("finger: online, level, class", "online now" in out and "Level 1" in out)
    s.send("quit anyway"); time.sleep(0.6)
    check("finger: last seen", "last seen" in n.send("finger skipper"))
    # ---- the bank
    a.send("setgold nova 500")
    check("no bank outside the bank", "no bank here" in n.send("balance"))
    a.send("summon nova"); a.send("goto /area/testworld/room/bank"); a.send("summon nova"); n.read(0.5)
    check("deposit", "balance is 300" in n.send("deposit 300"))
    check("withdraw", "balance is 200" in n.send("withdraw 100"))
    check("balance", "200 gold in the bank and 300 in your purse" in n.send("balance"))
    check("transfer", "transfer 50 gold to Boss" in n.send("transfer 50 to boss"))
    check("withdraw all", "balance is 0" in n.send("withdraw all"))
    a.send("shutdown"); p.wait(timeout=20); p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=log,stderr=subprocess.STDOUT); time.sleep(1.5)
    a=C("boss"); a.send("goto /area/testworld/room/bank")
    check("accounts survive a restart", "50 gold in the bank" in a.send("balance"))
finally:
    p.kill()
print("".join(l for l in open(tmp+"/server.log") if "error" in l.lower())[-2000:])
print("FAILED:",failed) if failed else print("ALL PASSED")
raise SystemExit(1 if failed else 0)
