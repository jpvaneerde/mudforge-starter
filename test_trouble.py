"""When things go wrong: two games on the same saves, a disk that is full, damaged saves, mistakes in the world's files; names that
nobody may take; and someone who wants to be erased."""
import glob, os, re, shutil, socket, sqlite3, subprocess, sys, time
from testworld.play import Game
R = "goto /area/testworld/room/"
SQUARE = "/area/testworld/room/village_square.c"
code = 0

def typed(*lines, secs=0.6):
    """a bare connection: what the game says to these lines"""
    s = socket.create_connection(("127.0.0.1", 5690)); s.settimeout(0.1); got = b""
    for line in (None,) + lines:
        if line:
            try: s.sendall(line.encode() + b"\r\n")
            except OSError: break
        end = time.time() + secs
        while time.time() < end:
            try: got += s.recv(65536)
            except TimeoutError: pass
            except OSError: break
    s.close(); return got.decode(errors="replace")

# ---- one game at a time, and a copy of the saves every day
with Game(5690) as g:
    g.start(); vera = g.player("vera"); boss = g.player("boss"); boss.send("setgold vera 4321"); boss.send("saveall")
    env = dict(os.environ, MUD_BIND="127.0.0.1:5691", MUD_LIB=g.lib, MUD_LEGACY_LOGIN="1", MUD_ADMIN="boss", MUD_LOCK_WAIT="1")
    second = subprocess.run([os.environ.get("MUD_BIN", "target/release/mudforge")], env=env, capture_output=True, text=True, timeout=20)
    g.check("a second game on the same saves refuses to start", second.returncode != 0 and "another copy of the game" in second.stderr, second.stderr)
    boss.send("shutdown now"); g.process.wait(timeout=20)
    shutil.rmtree(g.lib + "/data/backup", ignore_errors=True)
    for old in range(1, 10): os.makedirs(g.lib + f"/data/backup/2020-01-0{old}")
    g.start(MUD_BACKUPS="3")
    copies = sorted(os.listdir(g.lib + "/data/backup")); new = g.lib + "/data/backup/" + copies[-1]
    g.check("the saves are copied each day, and only so many copies stay", len(copies) == 3 and copies[0] == "2020-01-08" and re.fullmatch(r"20\d\d-\d\d-\d\d", copies[-1]) and not copies[-1].startswith("2020"), str(copies))
    kept = sqlite3.connect(new + "/data/db/store.sqlite").execute("select count(*) from records").fetchone()[0]
    g.check("with the players and the records", "4321" in open(new + "/data/players/vera.o").read() and kept > 0, str(kept))

    # ---- a damaged save, and the copy put back
    save = g.lib + "/data/players/vera.o"; good = open(save).read(); open(save, "w").write(good[:60])
    out = typed("vera", "correcthorse", secs=1.5)
    g.check("a damaged save is not written over, and its player hears why", open(save).read() == good[:60] and "cannot be read just now" in out, out)
    open(save, "w").write(open(new + "/data/players/vera.o").read()); vera = g.player("vera")
    g.check("and the copy brings everything back", "gold 4321" in vera.send("score"))

    # ---- the disk is full (here: the folder is gone)
    boss = g.player("boss"); players = g.lib + "/data/players"; os.rename(players, players + "x"); open(players, "w").write("")
    vera.read(0.5); out = vera.send("quit", 1); g.check("who leaves is warned first", "anyway" in out and "gold" in vera.send("score"), out)
    os.remove(players); os.rename(players + "x", players)
    if g.failed: code = 1
with Game(5690) as g:
    g.start(MUD_AUTOSAVE="2"); vera, boss = g.player("vera"), g.player("boss"); players = g.lib + "/data/players"
    os.rename(players, players + "x"); open(players, "w").write(""); out, more = vera.read(3.5), boss.read(0.3)
    g.check("everyone hears that saving fails, and the administrator why", "cannot save" in out and "save failed" not in out and "save failed" in more, out + more)
    os.remove(players); os.rename(players + "x", players); out = vera.read(3.5)
    g.check("and that it works again", "can save again" in out, out)
    if g.failed: code = 1

# ---- mistakes in the world's files
with Game(5690) as g:
    path = g.lib + SQUARE; good = open(path, "rb").read()
    open(path, "wb").write(b"\xef\xbb\xbf" + good.replace(b"\n", b"\r\n"))
    g.start(); g.check("a file written on Windows, with a mark in front, is fine", "Village Square" in g.player("vera").send("look"))
    g.process.kill(); g.process.wait(); open(path, "ab").write(b"\nvoid broken( {\n"); g.start()
    vera, boss = g.player("vera"), None
    out = vera.send("look"); g.check("a start room with a mistake: players wait somewhere quiet", "A Quiet Place" in out and "Wizards" not in out, out)
    boss = g.player("boss"); boss.send("quit"); got = typed("boss", "correcthorse", secs=1.5)
    g.check("the administrator is told", "does not load" in got and "start room" in g.errors(), got[-300:] + g.errors())
    open(path, "wb").write(good); out = vera.read(18)
    g.check("and players go on once it is mended", "The way is open again" in out and "Village Square" in out, out)
    if g.failed: code = 1

# ---- a slip in what a monster leaves, in a shop and in what a quest gives does not stop the rest
with Game(5690) as g:
    A = "/area/testworld/"
    g.put(A + "mob/slip.c", f'inherit "std/foe";\nvoid create() {{ ::create(); setup("a slip", "slip", 1); max_hp = 1; hp = 1; loot = ([ "{A}item/nosuch": 100, "{A}item/torch": 100 ]); }}\n')
    g.put(A + "room/slip.c", f'inherit "std/shop";\nvoid create() {{ ::create(); set_short("Slip"); add_stock("{A}item/nosuch"); add_stock("{A}item/torch"); add_spawn("{A}mob/slip", 1); }}\n'
          'void init() { add_action("begin", "begin"); }\nint begin() { "/daemon/system_d"->ask("quest_d", "start", ({ this_player(), "slip" })); return 1; }\n')
    g.put(A + "quest/slip.c", f'inherit "systems/quests/quest";\nvoid create() {{ set_id("slip"); set_title("Slip"); add_step(([ "text": "Kill it.", "type": "kill", "target": "slip" ])); set_reward(7, 3); set_items(({{ "{A}item/nosuch", "{A}item/torch" }})); }}\n')
    g.start(MUD_IP_PER_MINUTE="50"); boss, vera = g.player("boss"), g.player("vera")
    boss.send(f"goto {A}room/slip"); boss.send("setgold vera 500"); boss.send("summon vera")
    out = vera.send("list"); g.check("a shop sells the rest", "torch" in out and "went wrong" not in out, out)
    out = vera.send("buy torch"); g.check("and it can be bought", "You buy" in out, out); vera.send("drop torch")
    vera.send("begin"); out = vera.send("kill slip") + vera.read(8); g.check("the monster dies and leaves the rest", "A slip dies" in out and "drops" in out, out)
    out = vera.send("i"); g.check("a quest is paid once, with what does work", "Gold 5" in out and "pitch torch" in out and "Current" not in vera.send("quests") and "cannot give" in g.read("/data/log/quests.log"), out)
    out = boss.send("look"); g.check("it does not stay behind", "  A slip" not in out, out)
    vera.send("list"), vera.send("list")
    out = boss.send("errors"); g.check("what happens again is one line, with how often", re.search(r"ago  3x /area/testworld/room/slip has something", out) and out.count("has something in stock") == 1, out)
    g.check("'errors' tells of both", "room/slip has something in stock" in out and "mob/slip" in out, out)
    if g.failed: code = 1

# ---- names, and someone who wants to be forgotten
with Game(5690) as g:
    g.put("/game/etc/names.txt", "rudeword|part\n-owner\n"); g.data_ok(); g.start(MUD_IP_PER_MINUTE="200", MUD_IP_CONNECTIONS="50")
    asks = lambda name: "Choose a password" in typed(name)
    got = {n: asks(n) for n in ("admin", "superadmin", "staff", "everyone", "north", "arudeword", "owner", "wilma", "boss")}
    g.check("names that could mislead are refused, the game's own list counts too", got == dict(admin=False, superadmin=False, staff=False, everyone=False, north=False, arudeword=False, owner=True, wilma=True, boss=True), str(got))

    boss, vera, cid = g.player("boss"), g.player("veraline"), g.player("cid")
    def at(room, *who):
        boss.send(R + room)
        for n in who: boss.send("summon " + n)
    boss.send("setgold veraline 900000"); at("estate_office", "veraline", "cid"); vera.send("house buy"); vera.send("clan create Red"); vera.send("clan invite cid"); cid.send("clan join"); vera.send("clan deposit 50")
    at("boutique", "veraline"); vera.send("buy chair"); vera.send("pet buy cat Tom"); at("village_square", "veraline"); vera.send("home"); vera.send("house place chair")
    at("bank", "veraline"); vera.send("deposit 70"); at("market_stall", "veraline"); vera.send("buy dagger"); vera.send("buy cap"); at("market_hall", "veraline"); vera.send("auction sell dagger 100")
    at("inn", "veraline"); vera.send("store cap"); vera.send("mail send cid hello from me"); cid.send("ignore veraline"); vera.send("ignore cid"); vera.send("chat hello all"); vera.send("report somebody is rude"); boss.send("mute veraline 1"); boss.send("saveall")
    out = boss.send("erase veraline"); g.check("nobody is erased while they play", "is here now" in out, out)
    vera.send("quit", 1); out = boss.send("erase veraline"); g.check("it asks first", "cannot be undone" in out and os.path.exists(g.lib + "/data/players/veraline.o"), out)
    out = boss.send("erase veraline yes", 1.5); g.check("then it is done", "erased" in out, out)
    boss.send("erase boss"); g.check("not the administrator", "cannot be erased" in boss.send("erase boss yes"))
    out = cid.send("clan"); g.check("the clan has a new leader", "leader Cid" in out, out)
    boss.send("shutdown now"); g.process.wait(timeout=20)
    # a plugin's daemon that keeps something in the records has to forget people too; these keep nothing by the name of a player
    nobody = {"caravan_d.c", "craft_d.c", "smith_d.c", "quest_d.c", "trade_d.c"}
    silent = [os.path.basename(p) for p in glob.glob("lib/systems/*/*_d.c") if "forget_player" not in open(p).read()]
    g.check("every system can forget someone", set(silent) <= nobody, str(silent))
    left = [f for f in glob.glob(g.lib + "/data/**/*", recursive=True) if os.path.isfile(f) and "/backup/" not in f and b"veraline" in open(f, "rb").read().lower()]
    g.check("nothing about them is left in the saves, the records or the logs", left == [], str(left) + "".join(re.findall(r".{60}veraline.{40}", open(left[0], "rb").read().decode(errors="replace"), re.I)[:4] if left else []))
    if g.failed: code = 1

# ---- a new password is typed twice, as nobody sees it
with Game(5690) as g:
    g.setting("password_twice", "1"); g.start(MUD_IP_PER_MINUTE="50")
    out = typed("wilma", "correcthorse", "correcthorsf", secs=1.2); g.check("two different passwords: it asks again", "once more" in out and "not the same" in out and "Email" not in out, out)
    out = typed("wilma", "correcthorse", "correcthorse", secs=1.5); g.check("the same twice is good", "Email" in out, out)
    if g.failed: code = 1

# ---- a renewed certificate counts without a restart
import datetime, ssl
from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
def certificate(folder, name):
    key = ec.generate_private_key(ec.SECP256R1()); who = x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, name)]); now = datetime.datetime.now(datetime.timezone.utc)
    cert = x509.CertificateBuilder().subject_name(who).issuer_name(who).public_key(key.public_key()).serial_number(x509.random_serial_number()).not_valid_before(now - datetime.timedelta(days=1)).not_valid_after(now + datetime.timedelta(days=9)).sign(key, hashes.SHA256())
    pem = serialization.Encoding.PEM
    return cert.public_bytes(pem), key.private_bytes(pem, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())
def served():
    c = ssl.create_default_context(); c.check_hostname = False; c.verify_mode = ssl.CERT_NONE
    s = c.wrap_socket(socket.create_connection(("127.0.0.1", 5693)))
    return s, x509.load_der_x509_certificate(s.getpeercert(True)).subject.rfc4514_string()
with Game(5690) as g:
    c, k = g.tmp + "/c.pem", g.tmp + "/k.pem"
    one, two = certificate(g.tmp, "first"), certificate(g.tmp, "second")
    open(c, "wb").write(one[0]); open(k, "wb").write(one[1])
    g.start(MUD_TLS_CERT=c, MUD_TLS_KEY=k, MUD_TLS_BIND="127.0.0.1:5693", MUD_TLS_CHECK="1", MUD_IP_CONNECTIONS="20", MUD_IP_PER_MINUTE="50")
    old, name = served(); got = [name]
    open(c, "wb").write(two[0]); time.sleep(2.5); got.append(served()[1])
    open(k, "wb").write(two[1]); time.sleep(2.5); got.append(served()[1])
    g.check("a new certificate is taken up once both files are there", got == ["CN=first", "CN=first", "CN=second"], str(got))
    old.sendall(b"nosuchone\r\n"); old.settimeout(3); g.check("and who was connected stays", len(old.recv(1000)) > 0)
    if g.failed: code = 1
sys.exit(code)
