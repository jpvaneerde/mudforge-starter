#!/usr/bin/env python3
"""Starts a throwaway server on a copy of lib/ and checks every room. Exit code 1 means problems."""
import os, re, shutil, socket, subprocess, sys, tempfile, time

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tmp = tempfile.mkdtemp()
shutil.copytree(root + "/lib", tmp + "/lib", ignore=shutil.ignore_patterns("data"))
with socket.socket() as s:
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
env = dict(os.environ, MUD_BIND=f"127.0.0.1:{port}", MUD_LIB=tmp + "/lib", MUD_LEGACY_LOGIN="1", MUD_ADMIN="checker",
           MUD_TLS_CERT="", MUD_TLS_KEY="")
log = open(tmp + "/server.log", "w+", encoding="utf-8", errors="replace")
server = subprocess.Popen([root + "/target/release/mudforge"], env=env, stdout=subprocess.PIPE, stderr=log, text=True, encoding="utf-8", errors="replace")

def plain(text): return re.sub("\x1b\\[[0-9;]*m", "", text)

def fail(reason):
    server.kill()
    log.seek(0)
    sys.exit(f"{reason}\n--- server log ---\n{log.read()[-4000:]}")

if "listening" not in server.stdout.readline():
    fail("The server did not start.")
conn = socket.create_connection(("127.0.0.1", port))
conn.settimeout(0.1)

def read(want, secs=30):
    got, end = "", time.time() + secs
    while time.time() < end:
        try:
            data = conn.recv(4096)
            if not data:
                break
            got += data.decode(errors="replace")
        except socket.timeout:
            pass
        if re.search(want, plain(got)):
            return plain(got)
    fail(f"Waited for {want!r}, got: {got[-1000:]!r}")

def send(line):
    conn.sendall(line.encode() + b"\r\n")

def answer(secs=30):
    """What the game says until it is quiet: its words are the game's own, in any language."""
    got, end, last = "", time.time() + secs, None
    while time.time() < end and not (last and time.time() - last > 0.6):
        try:
            data = conn.recv(4096)
            if not data:
                break
            got, last = got + data.decode(errors="replace"), time.time()
        except socket.timeout:
            pass
    if not got:
        fail("The game says nothing.")
    return plain(got)

# a name, a password (once, or twice when the game asks so), and nothing more for the questions after that
answer()
for line in ("checker", "throwaway-password", "throwaway-password", "", ""):
    send(line)
    answer()
send("clone /test/roomcheck")
out = read(r"roomcheck done: \d+ rooms, \d+ problems", 120)
server.kill()
for line in re.findall(r"PROBLEM .*", out):
    print(line.strip())
summary = re.search(r"roomcheck done: (\d+) rooms, (\d+) problems", out)
print(summary.group(0))
sys.exit(1 if int(summary.group(2)) else 0)
