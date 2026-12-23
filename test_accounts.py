"""Accounts: one login, up to five characters, a menu to choose from; old characters can move into an account."""
import os,re,shutil,socket,subprocess,tempfile,time
import testworld
tmp=tempfile.mkdtemp(); shutil.copytree("lib",tmp+"/lib",ignore=shutil.ignore_patterns("data"))
testworld.install(tmp+"/lib")
port=5100
env=dict(os.environ,MUD_BIND=f"127.0.0.1:{port}",MUD_LIB=tmp+"/lib",MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",MUD_IP_CONNECTIONS="50",MUD_IP_PER_MINUTE="500")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.DEVNULL,stderr=open(tmp+"/errors.log","w")); time.sleep(1.5)
failed=[]
def check(what, ok):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what)
class C:
    def __init__(self):
        self.s=socket.create_connection(("127.0.0.1",port)); self.s.settimeout(0.2); self.send("",1)
    def send(self,x,secs=0.7):
        self.s.sendall(x.encode()+b"\r\n"); got,end=b"",time.time()+secs
        while time.time()<end:
            try:
                got+=self.s.recv(65536)
                if got.endswith(b"> ") and not os.environ.get("MUD_TEST_SLOW"): end=min(end,time.time()+0.5)
            except socket.timeout: pass
        return re.sub("\x1b\\[[0-9;]*m","",got.decode(errors="replace"))
    def close(self): self.s.close()
PW="longpassword1"
def login(acct):
    c=C(); c.send(acct); return c,c.send(PW,2)
try:
    c=C(); t=c.send("newaccount"); check("the login screen offers newaccount", "Account name" in t)
    t=c.send("jpa"); check("an account name is asked for a password", "password" in t.lower())
    t=c.send(PW,2.5); check("a new account shows its menu", "Waiting Hall" in t and "Account Jpa: 0 of 5" in t and "'new'" in t)
    names=["aldrin","bram","cara","dane","elin"]
    for i,n in enumerate(names):
        if i: c,t=login("jpa")
        c.send("new"); t=c.send(n,1.2)
        if i==0: check("a new character is asked for a people", "Choose a people" in t and "Marshfolk" in t)
        t=c.send("1" if i else "2",1.2)
        if i==0: check("and then a class that suits it", "Choose a class" in t)
        t=c.send("1",1.5)
        check(f"character {i+1} ({n}) enters the game", "Type 'help'" in t or "arrives" in t.lower() or "Waking" in t or "wake" in t.lower())
        c.send("quit",0.5); c.close(); time.sleep(0.5)
    c,t=login("jpa")
    check("the menu lists all five", all(f"{i+1}. {n.capitalize()}" in t for i,n in enumerate(names)) and "0 of" not in t and "5 of 5" in t)
    check("a full account offers no new character", "'new'" not in t)
    t=c.send("new"); check("a sixth is refused", "taken" in t.lower() or "full" in t.lower())
    c.close()
    c=C(); t=c.send("aldrin")
    check("a character of an account can't log in on its own", "belongs to an account" in t)
    c.close()
    c=C(); c.send("jpa"); t=c.send("wrongpassword",2); check("a wrong password is refused", "Wrong password" in t); c.close()
    c=C(); c.send("newaccount"); t=c.send("aldrin"); check("an account can't take a character's name", "taken" in t); c.close()
    c,t=login("jpa"); t=c.send("pick bram",2)
    check("choosing a number plays that character", "Bram" in t or "Type 'help'" in t)
    t=c.send("race"); check("the people chosen at the start is kept", "You are" in t and "Choose with" not in t)
    t=c.send("class"); check("so is the class", "You are" in t and "Choose with" not in t)
    t=c.send("account"); check("the account command names the account", "account Jpa" in t); c.send("quit",0.5); c.close(); time.sleep(0.5)
    c,t=login("jpa"); t=c.send("look aldrin"); check("you can look at a character", "Aldrin is a level 1" in t)
    t=c.send("retire elin"); check("retire asks for the name", "Type the name" in t)
    t=c.send("elin",1); check("a deleted character leaves the menu", "4 of 5" in t and "Elin" not in t.split("Number to play")[0].split("4 of 5")[1])
    check("and the account offers a new one again", "'new'" in t)
    t=c.send("new"); t=c.send("elin"); check("a retired name stays taken", "taken" in t)
    c.send("fiona",1.2); c.send("1",1.2); t=c.send("1",1.5); check("another name takes the free place", "Type 'help'" in t or "wake" in t.lower() or "arrives" in t.lower())
    c.send("quit",0.5); c.close(); time.sleep(0.5)
    # an old character moves into an account
    c=C(); c.send("legacy"); c.send(PW,2.5); c.send("",1.5); t=c.send("skip",1)
    t=c.send("account"); check("an old character is told how to join an account", "account convert" in t)
    t=c.send("account convert jpa"); check("an existing account name is refused", "can't be used" in t)
    t=c.send("account convert zed"); check("convert makes the account", "Done" in t)
    c.send("quit",0.5); c.close(); time.sleep(0.5)
    c=C(); t=c.send("legacy")
    check("the old name no longer logs in directly", "belongs to an account" in t); c.close()
    c,t=login("zed") if False else (None,"")
    c=C(); c.send("zed"); t=c.send(PW,2.5)
    check("the new account lists the old character", "Account Zed: 1 of 5" in t and "1. Legacy" in t)
    c.close()
    # the admin resets an account's password
    b=C(); b.send("boss"); b.send(PW,2.5); b.send("",1.5); b.send("skip",1)
    t=b.send("resetpw zed"); check("resetpw accepts an account name", "account Zed" in t)
    t=b.send("short"); check("a short temporary password changes nothing", "Nothing changed" in t)
    b.send("resetpw zed"); b.send("temporary123",1)
    c=C(); c.send("zed"); t=c.send(PW,2); check("the old account password no longer works", "Wrong password" in t); c.close()
    c=C(); c.send("zed"); t=c.send("temporary123",2); check("the temporary password asks for a new one", "choose a new one" in t.lower())
    t=c.send("temporary123"); check("the same password is refused", "different" in t)
    t=c.send("brandnewpass1",2.5); check("the new password opens the menu", "Account Zed: 1 of 5" in t)
    c.close()
    c=C(); c.send("zed"); t=c.send("brandnewpass1",2.5); check("and it works at the next sign-in, with no more prompts", "Account Zed" in t and "choose a new one" not in t.lower()); c.close()
    t=b.send("resetpw nobodyhere"); check("an unknown name is refused", "no such" in t.lower())
    b.close()
finally:
    p.terminate()
# the real game: no old-style characters any more
env2=dict(env,MUD_BIND=f"127.0.0.1:{port+1}"); env2.pop("MUD_LEGACY_LOGIN")
p2=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env2,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1.5)
try:
    port=port+1
    c=C(); t=c.send("somebody"); check("a name that is no account makes no character", "no such account" in t.lower() and "newaccount" in t)
    t=c.send("newaccount"); check("newaccount still works", "Account name" in t); c.close()
finally:
    p2.terminate()
print("errors.log:", open(tmp+"/errors.log").read()[-400:])
raise SystemExit(1 if failed else 0)
