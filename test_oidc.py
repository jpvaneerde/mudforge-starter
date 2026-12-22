#!/usr/bin/env python3
"""Sign-in with Google and Microsoft, against a fake provider on this computer.
Run: cargo build --release && python3 test_oidc.py  (needs the 'cryptography' package)"""
import base64, hashlib, http.cookiejar, http.server, json, os, re, secrets, shutil, socket, subprocess, tempfile, threading, time
import testworld
import urllib.error, urllib.parse, urllib.request
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import padding, rsa

MS_PERSONAL = "9188040d-6c67-4c5b-b112-36a304b66dad"
KEY, OTHER_KEY = (rsa.generate_private_key(public_exponent=65537, key_size=2048) for _ in range(2))
b64 = lambda b: base64.urlsafe_b64encode(b).rstrip(b"=").decode()
claims, codes, tamper = {}, {}, {}

def plain(text): return re.sub("\x1b\\[[0-9;]*m", "", text)

def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]

IDP, WEB, MUD = free_port(), free_port(), free_port()

def sign(payload, key):
    head = b64(json.dumps({"alg": "RS256", "kid": "k1"}).encode()) + "." + b64(json.dumps(payload).encode())
    return head + "." + b64(key.sign(head.encode(), padding.PKCS1v15(), hashes.SHA256()))

class Provider(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def reply(self, body, status=200, location=None):
        self.send_response(status)
        if location: self.send_header("Location", location)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        self.wfile.write(json.dumps(body).encode())
    def do_GET(self):
        url = urllib.parse.urlparse(self.path)
        kind = url.path.split("/")[1]
        base = f"http://127.0.0.1:{IDP}/{kind}"
        if url.path.endswith("openid-configuration"):
            self.reply({"issuer": base + ("/{tenantid}" if kind == "ms" else ""), "authorization_endpoint": base + "/authorize",
                        "token_endpoint": base + "/token", "jwks_uri": base + "/keys"})
        elif url.path.endswith("/keys"):
            n = KEY.public_key().public_numbers()
            self.reply({"keys": [{"kty": "RSA", "kid": "k1", "alg": "RS256", "use": "sig",
                        "n": b64(n.n.to_bytes(256, "big")), "e": b64(n.e.to_bytes(3, "big"))}]})
        else:
            q = dict(urllib.parse.parse_qsl(url.query))
            assert q["code_challenge_method"] == "S256" and q["scope"] == "openid email profile"
            code = secrets.token_hex(8)
            codes[code] = (kind, q, dict(claims))
            self.reply({}, 302, q["redirect_uri"] + "?" + urllib.parse.urlencode({"code": code, "state": q["state"]}))
    def do_POST(self):
        form = dict(urllib.parse.parse_qsl(self.rfile.read(int(self.headers["Content-Length"])).decode()))
        kind, q, person = codes.pop(form["code"])
        assert form["client_secret"] == "s3cret" and b64(hashlib.sha256(form["code_verifier"].encode()).digest()) == q["code_challenge"]
        iss = f"http://127.0.0.1:{IDP}/{kind}" + (f"/{person['tid']}" if kind == "ms" else "")
        payload = {"iss": iss, "aud": q["client_id"], "exp": int(time.time()) + 300, "nonce": q["nonce"], **person, **tamper}
        self.reply({"id_token": sign(payload, OTHER_KEY if tamper.get("forged") else KEY)})

threading.Thread(target=http.server.ThreadingHTTPServer(("127.0.0.1", IDP), Provider).serve_forever, daemon=True).start()

tmp = tempfile.mkdtemp()
shutil.copytree("lib", tmp + "/lib", ignore=shutil.ignore_patterns("data"))
testworld.install(tmp + "/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp + "/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
env = dict(os.environ, MUD_BIND=f"127.0.0.1:{MUD}", MUD_LIB=tmp + "/lib", MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",
           MUD_IP_CONNECTIONS="90", MUD_IP_PER_MINUTE="500", MUD_WEB_BIND=f"127.0.0.1:{WEB}", MUD_WEB_URL=f"http://127.0.0.1:{WEB}",
           MUD_GOOGLE_CLIENT_ID="g-app", MUD_GOOGLE_CLIENT_SECRET="s3cret", MUD_GOOGLE_ISSUER=f"http://127.0.0.1:{IDP}/google",
           MUD_MS_CLIENT_ID="m-app", MUD_MS_CLIENT_SECRET="s3cret", MUD_MS_ISSUER=f"http://127.0.0.1:{IDP}/ms")

def start():
    p = subprocess.Popen(["target/release/mudforge"], env=env, stdout=subprocess.PIPE, stderr=open(tmp + "/errors.log", "a"), text=True)
    # the game and the sign-in page announce themselves in the first lines
    first = p.stdout.readline() + p.stdout.readline()
    assert "Sign-in page (google, microsoft)" in first and "listening" in first, first
    return p

class Client:
    def __init__(self):
        self.s = socket.create_connection(("127.0.0.1", MUD)); self.s.settimeout(0.05)
        self.read("Name or email")
    def read(self, want, secs=8):
        got, end = "", time.time() + secs
        while time.time() < end:
            try:
                d = self.s.recv(4096)
                if not d: break
                got += d.decode(errors="replace")
            except socket.timeout: pass
            if re.search(want, plain(got)): return plain(got)
        raise AssertionError(f"wanted {want!r}, got: {got!r}\n" + open(tmp + "/errors.log").read())
    def cmd(self, line, want):
        time.sleep(0.05); self.s.sendall(line.encode() + b"\r\n"); return self.read(want)

def new_browser():
    return urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))

def visit(url, browser=None):
    try:
        return (browser or new_browser()).open(url, timeout=10).read().decode()
    except urllib.error.HTTPError as e:
        return e.read().decode()

def link_in(text): return re.search(r"(http://\S+/auth/start/\S+)", text).group(1)

def web_code(url, person):
    claims.clear(); claims.update(person)
    page = visit(url)
    return re.search(r">([A-Z2-9]{8})<", page).group(1)

def ok(msg): print("ok -", msg)

google = lambda sub, email, verified=True: {"sub": sub, "email": email, "email_verified": verified}
personal = lambda sub, email: {"sub": sub, "email": email, "tid": MS_PERSONAL}

def sign_in(provider, person, want):
    c = Client()
    url = link_in(c.cmd(provider, "Then type the code"))
    return c, c.cmd(web_code(url, person), want)

def manual(name, email, password="correcthorse"):
    c = Client(); c.cmd(name, "Choose a password"); c.cmd(password, "Email"); c.cmd(email, "Village Square")
    return c

server = start()
try:
    c, _ = sign_in("google", google("g1", "Ann@gmail.com"), "Choose an account name")
    c.cmd("ann", "Choose a password"); c.cmd("short", "At least 8"); c.cmd("annspassword", "Hall of Faces")
    c.cmd("account", r"(?s)ann@gmail.com \(verified\).*Linked: google"); ok("sign up with Google, password required")
    c = Client(); c.cmd("ann@gmail.com", "Password"); c.cmd("annspassword", "Hall of Faces"); ok("log in with email and password")
    c = Client(); c.cmd("ann", "Password"); c.cmd("annspassword", "Hall of Faces"); ok("log in with name and password")
    sign_in("google", google("g1", "ann@gmail.com"), "Hall of Faces"); ok("log in with Google")
    c, out = sign_in("microsoft", personal("m1", "ann@gmail.com"), "Hall of Faces")
    assert "Linked to your account Ann" in out
    c.cmd("account", "Linked: (google, microsoft|microsoft, google)"); ok("both sides verified: linked automatically")
    c = Client(); c.cmd("nobody@gmail.com", "Password"); c.cmd("whatever1", "Wrong password"); ok("unknown address looks like a wrong password")

    # someone registers another person's address first
    manual("squatter", "vic@gmail.com")
    c, out = sign_in("google", google("g2", "vic@gmail.com"), "Enter its password")
    c.cmd("", "Choose an account name"); c.cmd("vic", "Choose a password"); c.cmd("vicspassword", "Hall of Faces")
    c.cmd("account", r"vic@gmail.com \(verified\)")
    s = Client(); s.cmd("squatter", "Password"); s.cmd("correcthorse", "Village Square"); s.cmd("account", "(?s)Email: none.*Linked: nothing")
    ok("a claimed address gives no access to its real owner's sign-in")

    manual("bea", "bea@gmail.com")
    c, _ = sign_in("google", google("g3", "bea@gmail.com"), "Enter its password")
    c.cmd("wrongpassword", "Wrong password"); c.cmd("correcthorse", "Village Square")
    c.cmd("account", r"(?s)\(verified\).*Linked: google"); ok("manual account linked after its password")

    c, out = sign_in("microsoft", {"sub": "evil", "email": "ann@gmail.com", "tid": "11111111-2222-3333-4444-555555555555"}, "Choose an account name")
    assert "ann@" not in out.lower() and "Ann" not in out
    c.cmd("mallory", "Choose a password"); c.cmd("malspassword", "Hall of Faces"); c.cmd("account", "Email: none")
    ok("an unverified Microsoft address links nothing")
    sign_in("google", google("g9", "ann@corp.example"), "Choose an account name"); ok("new address, new account")

    # linking by hand from inside the game
    m = manual("carl", ""); url = link_in(m.cmd("link google", "Then type: link"))
    m.cmd("link " + web_code(url, google("g4", "carl@gmail.com")), "now linked"); m.cmd("account", r"(?s)carl@gmail.com \(verified\).*google")
    url = link_in(m.cmd("link microsoft", "Then type: link"))
    m.cmd("link " + web_code(url, personal("m1", "x@outlook.com")), "already used")
    m.cmd("unlink google", "Unlinked"); ok("link and unlink by hand")
    m.cmd("email ann@gmail.com", "Your password"); m.cmd("correcthorse", "can't be used")
    m.cmd("email new@example.com", "Your password"); m.cmd("nottheone", "Wrong password")
    m.cmd("email new@example.com", "Your password"); m.cmd("correcthorse", "Email set"); m.cmd("account", r"new@example.com \(not verified\)")
    ok("changing the address needs the password and resets verification")

    # ---- accounts: the same sign-ins, kept on the account ----
    c = Client(); c.cmd("newaccount", "Account name"); c.cmd("evea", "Choose a password"); c.cmd("evespassword", "Hall of Faces")
    url = link_in(c.cmd("link google", "Then type: link"))
    c.cmd("link " + web_code(url, google("g20", "eve@gmail.com")), "now linked"); c.cmd("account", r"(?s)eve@gmail.com \(verified\).*Linked: google")
    sign_in("google", google("g20", "eve@gmail.com"), "Hall of Faces"); ok("an account can link Google from its hall and sign in with it")
    c.cmd("unlink google", "Unlinked"); c.cmd("account", "Linked: nothing"); ok("and unlink it")
    c = Client(); c.cmd("eve@gmail.com", "Password"); c.cmd("evespassword", "Hall of Faces"); ok("an account is found by its verified email")
    m2 = manual("fred", ""); url = link_in(m2.cmd("link google", "Then type: link"))
    m2.cmd("link " + web_code(url, google("g21", "fred@gmail.com")), "now linked")
    m2.cmd("account convert fredsacct", "Done"); m2.s.close()
    c, _ = sign_in("google", google("g21", "fred@gmail.com"), "Hall of Faces")
    c.cmd("account", r"(?s)fred@gmail.com \(verified\).*Linked: google"); ok("converting a character takes its Google sign-in to the account")
    c.cmd("1", "Type 'help'|Village"); c.cmd("account", r"(?s)account Fredsacct.*fred@gmail.com.*google"); ok("in the game, the character shares the account's sign-ins")

    # ---- abuse of the sign-in itself ----
    c = Client(); url = link_in(c.cmd("google", "Then type the code")); web_code(url, google("g1", "ann@gmail.com"))
    c.cmd("AAAAAAAA", "isn't the code"); c.cmd("BBBBBBBB", "isn't the code"); c.cmd("CCCCCCCC", "cancelled"); ok("three wrong codes cancel")
    c = Client(); url = link_in(c.cmd("google", "Then type the code"))
    opener = urllib.request.build_opener(type("Stop", (urllib.request.HTTPRedirectHandler,), {"redirect_request": lambda *a: None}))
    visit(url, opener)
    assert "another browser" in visit(url); ok("a second browser can't take over a link")
    state = url.rsplit("/", 1)[1]
    assert "another browser" in visit(f"http://127.0.0.1:{WEB}/auth/callback?code=x&state={state}"); ok("callback needs the same browser")
    for name, bad in [("signature", {"forged": True}), ("audience", {"aud": "someone-else"}), ("nonce", {"nonce": "old"}),
                      ("issuer", {"iss": "https://evil.example"}), ("expiry", {"exp": 1000})]:
        c = Client(); url = link_in(c.cmd("google", "Then type the code"))
        tamper.clear(); tamper.update(bad); claims.clear(); claims.update(google("g1", "ann@gmail.com"))
        assert "Sign-in failed" in visit(url), name
        tamper.clear()
    ok("forged or stale tokens are refused")

    boss = manual("boss", ""); dan = manual("dan", "dan@example.com")
    dan.cmd("resetpw boss", "(?i)what|huh|unknown|not")
    boss.cmd("resetpw nobody", "no such player"); boss.cmd("resetpw boss", "no such player")
    boss.cmd("resetpw dan", "Temporary password"); boss.cmd("short", "Nothing changed")
    boss.cmd("resetpw dan", "Temporary password"); boss.cmd("temporary123", "choose a new one")
    dan.read("reset by the admin")
    c = Client(); c.cmd("dan", "Password"); c.cmd("correcthorse", "Wrong password")
    c.cmd("temporary123", "Choose a new one"); c.s.close(); ok("admin reset replaces the old password")
    boss.s.sendall(b"look\r\n"); time.sleep(0.5); r = boss.s.recv(65536); assert b"Village Square" in r and b"\x1b[" in r, r
    boss.cmd("colour off", "Colour is off"); time.sleep(0.3)
    boss.s.sendall(b"look\r\n"); time.sleep(0.5); raw = boss.s.recv(65536)
    assert b"Village Square" in raw and b"\x1b" not in raw, raw
    boss.cmd("colour on", "Colour is on"); ok("colour can be turned off")
    server.terminate(); server.wait(10); server = start()
    c = Client(); c.cmd("dan@example.com", "Password"); c.cmd("temporary123", "Choose a new one")
    c.cmd("temporary123", "different one"); c.cmd("dansownsecret", "Village Square")
    c = Client(); c.cmd("dan", "Password"); c.cmd("temporary123", "Wrong password"); c.cmd("dansownsecret", "Village Square")
    ok("temporary password must be changed, even after a restart")

    sign_in("google", google("g1", "ann@gmail.com"), "Hall of Faces"); ok("links survive a restart")
    print("ALL PASSED")
finally:
    server.kill()
