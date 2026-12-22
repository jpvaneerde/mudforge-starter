#!/usr/bin/env python3
"""Email confirmation and password reset, against a fake mail server on this computer.
Run: cargo build --release && python3 test_mail.py"""
import base64, email, os, queue, re, shutil, socket, socketserver, subprocess, tempfile, threading, time
import testworld

def plain(text): return re.sub("\x1b\\[[0-9;]*m", "", text)

def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]

SMTP, MUD = free_port(), free_port()
inbox = queue.Queue()

class Smtp(socketserver.StreamRequestHandler):
    def say(self, line): self.wfile.write((line + "\r\n").encode())
    def handle(self):
        self.say("220 fake")
        to = None
        while line := self.rfile.readline().decode(errors="replace"):
            word = line.split()[0].upper() if line.split() else ""
            if word == "EHLO": self.say("250-fake"); self.say("250 AUTH PLAIN LOGIN")
            elif word == "AUTH":
                assert base64.b64decode(line.split()[2]) == b"\0mud@example.com\0app pass", line
                self.say("235 ok")
            elif word == "RCPT": to = re.search("<(.*)>", line).group(1); self.say("250 ok")
            elif word == "DATA":
                self.say("354 go")
                body = []
                while (l := self.rfile.readline()) not in (b".\r\n", b""): body.append(l)
                msg = email.message_from_bytes(b"".join(body))
                inbox.put((to, msg["Subject"], msg.get_payload(decode=True).decode()))
                self.say("250 ok")
            elif word == "QUIT": self.say("221 bye"); return
            else: self.say("250 ok")

class Server(socketserver.ThreadingTCPServer):
    daemon_threads = True

threading.Thread(target=Server(("127.0.0.1", SMTP), Smtp).serve_forever, daemon=True).start()

tmp = tempfile.mkdtemp()
shutil.copytree("lib", tmp + "/lib", ignore=shutil.ignore_patterns("data"))
testworld.install(tmp + "/lib")
# these tests start new characters in the village, not the tutorial
_rp=tmp + "/lib" + "/obj/rules.c"; _t=open(_rp).read(); open(_rp, "w").write(_t.replace('string query_tutorial_room() { return "/daemon/config_d"->get("tutorial_room"); }', 'string query_tutorial_room() { return 0; }'))
env = dict(os.environ, MUD_BIND=f"127.0.0.1:{MUD}", MUD_LIB=tmp + "/lib", MUD_LEGACY_LOGIN="1",MUD_ADMIN="boss",
           MUD_IP_CONNECTIONS="90", MUD_IP_PER_MINUTE="500", MUD_SMTP_HOST="127.0.0.1", MUD_SMTP_PORT=str(SMTP),
           MUD_SMTP_USER="mud@example.com", MUD_SMTP_PASSWORD="app pass")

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

def mail(to, subject):
    got_to, got_subject, body = inbox.get(timeout=8)
    assert got_to == to and subject in got_subject, (got_to, got_subject)
    return re.search(r"\n\s+([A-Z2-9]{8})\s", body).group(1)

def no_mail():
    time.sleep(0.4); assert inbox.empty(), inbox.get()

def new(name, address):
    c = Client(); c.cmd(name, "Choose a password"); c.cmd("correcthorse", "Email"); c.cmd(address, "Village Square")
    return c

def ok(msg): print("ok -", msg)

server = subprocess.Popen(["target/release/mudforge"], env=env, stdout=subprocess.PIPE, stderr=open(tmp + "/errors.log", "a"), text=True)
try:
    assert "Sending mail through" in server.stdout.readline()
    assert "listening" in server.stdout.readline()

    ann = new("ann", "ann@example.com")
    code = mail("ann@example.com", "confirm")
    ann.cmd("account", "not verified"); ann.cmd("verify WRONGONE", "isn't the code")
    ann.cmd("verify " + code.lower(), "is confirmed"); ann.cmd("account", r"ann@example.com \(verified\)")
    ann.cmd("verify " + code, "No code is waiting"); ok("new address confirmed by a code, once")

    bob = new("bob", "bob@example.com"); mail("bob@example.com", "confirm")
    bob.cmd("verify", "No mail was sent"); no_mail(); ok("no second mail within a minute")

    # reset, while the character is still logged in
    c = Client(); c.cmd("ann", "Password"); c.cmd("forgot", "Code: ")
    # the confirmation a moment ago counts towards the one-a-minute limit
    no_mail(); ok("reset respects the mail limit")
    time.sleep(61)
    c = Client(); c.cmd("ann@example.com", "Password"); c.cmd("forgot", "Code: ")
    code = mail("ann@example.com", "password reset")
    c.cmd("AAAAAAAA", "isn't the code"); c.cmd(code, "New password"); c.cmd("short", "At least 8")
    c.cmd("brandnewpass", "Password changed"); ann.read("password was reset")
    d = Client(); d.cmd("ann", "Password"); d.cmd("correcthorse", "Wrong password"); d.cmd("brandnewpass", "Village Square")
    ok("password reset by email replaces the old password")

    c = Client(); c.cmd("bob", "Password"); c.cmd("forgot", "Code: "); no_mail()
    c.cmd("AAAAAAAA", "Code: "); c.cmd("BBBBBBBB", "Code: "); c.cmd("CCCCCCCC", "isn't the code")
    ok("an unconfirmed address can't reset a password")
    c = Client(); c.cmd("ghost@example.com", "Password"); c.cmd("forgot", "If that account has.*\n?.*Code: "); no_mail()
    ok("unknown addresses get the same answer")

    # someone typed in another person's address: the owner can take it back
    squat = new("squatter", "vic@example.com"); mail("vic@example.com", "confirm")
    time.sleep(61)
    vic = new("vic", "vic@example.com"); code = mail("vic@example.com", "confirm")
    vic.cmd("verify " + code, "is confirmed"); squat.cmd("account", "Email: none"); ok("the real owner takes the address")
    squat.cmd("email vic@example.com", "Your password"); squat.cmd("correcthorse", "can't be used"); no_mail()

    vic.cmd("email typo@example.com", "Your password"); vic.cmd("correcthorse", "code has been sent")
    mail("typo@example.com", "confirm"); vic.cmd("account", r"vic@example.com \(verified\)")
    ok("a confirmed address stays until the new one is confirmed")
    print("ALL PASSED")
finally:
    server.kill()
