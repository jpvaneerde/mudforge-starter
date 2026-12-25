"""tools/new_game.py: the game it makes has no demo, its data checks out and a player can walk every door."""
import os,re,shutil,socket,subprocess,sys,tempfile,time
tmp=tempfile.mkdtemp(); game=tmp+"/game"
failed=[]
def check(what, ok, seen=""):
    print(("ok - " if ok else "FAIL - ")+what)
    if not ok: failed.append(what); print("   saw:",repr(seen[-600:]))
r=subprocess.run([sys.executable,"tools/new_game.py",game,"--name","Fresh Mud"],capture_output=True,text=True)
check("the game is made", r.returncode==0, r.stdout+r.stderr)
lib=game+"/lib"
import zipfile
package=zipfile.ZipFile(game+"/client/mudforge.mpackage").read("config.lua").decode()
check("the Mudlet package has its name, and nobody else's address", "Fresh Mud" in package and "Starter" not in package and "jplay" not in package, package)
check("the demo is left out", not os.path.exists(lib+"/area/demo"))
left=[p for part in ("area","game") for d,_,fs in os.walk(lib+"/"+part) for f in fs for p in [os.path.join(d,f)] if "/area/demo" in open(p,errors="replace").read()]
check("nothing of its own points at the demo", not left, str(left))
same=[os.path.join(d,f) for part in ("etc","std","obj","daemon","systems","map","help") for d,_,fs in os.walk("lib/"+part) for f in fs
      if open(os.path.join(d,f),"rb").read()!=open(lib+os.path.join(d,f)[3:],"rb").read()]
check("the starter's own files are untouched, for merging a newer one", not same, str(same))
r=subprocess.run([sys.executable,"tools/check_data.py",lib],capture_output=True,text=True)
check("the data files are sound", r.returncode==0, r.stdout+r.stderr)
env=dict(os.environ,MUD_BIND="127.0.0.1:5510",MUD_LIB=lib,MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss")
p=subprocess.Popen([os.environ.get("MUD_BIN","target/release/mudforge")],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
def read(s,secs=0.6):
    got,end="",time.time()+secs
    while time.time()<end:
        try:
            d=s.recv(65536)
            if not d: break
            got+=d.decode(errors="replace")
        except socket.timeout: pass
    return re.sub("\x1b\\[[0-9;]*m","",got)
def send(s,x,secs=0.6):
    s.sendall(x.encode()+b"\r\n"); return read(s,secs)
try:
    for _ in range(50):
        try: s=socket.create_connection(("127.0.0.1",5510)); break
        except OSError: time.sleep(0.1)
    s.settimeout(0.1); read(s,1); send(s,"boss"); send(s,"correcthorse",1); send(s,"correcthorse",2); send(s,"",2)
    send(s,"race human"); send(s,"class guardian"); out=send(s,"skip",1.5)
    check("a new player arrives in the square", "The Square" in out, out)
    for way,room,back in (("north","The Bank","south"),("east","The Shop","west"),("up","The Inn","down"),
                          ("south","The Estate Office","north"),("west","The Smithy","east")):
        out=send(s,way); check("%s of the square is %s"%(way,room), room in out, out); send(s,back)
    out=send(s,"where demo"); check("the map is the game's own, not the demo's", "Demo" not in out, out)
    out=send(s,"where home"); check("and its place is known", "Home" in out, out)
    send(s,"up"); out=send(s,"list"); check("the inn sells potions", "potion" in out, out)
finally:
    p.terminate(); p.wait()
shutil.rmtree(tmp,ignore_errors=True)
print("FAILED:" if failed else "ALL PASSED", failed or "")
sys.exit(1 if failed else 0)
