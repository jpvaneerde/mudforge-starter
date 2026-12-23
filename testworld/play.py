"""A small helper for the play tests: a game in a copy of lib, and players that type into it."""
import os, re, shutil, socket, subprocess, sys, tempfile, time
import testworld


def plain(text):
    return re.sub("\x1b\\[[0-9;]*m", "", text)


class Game:
    """with Game(port) as g: write files with g.put(path, text), then g.start(), then g.player("boss")"""
    def __init__(self, port):
        self.port, self.failed, self.process = port, [], None
        self.tmp = tempfile.mkdtemp()
        self.lib = self.tmp + "/lib"
        shutil.copytree("lib", self.lib, ignore=shutil.ignore_patterns("data"))
        testworld.install(self.lib)
        self.setting("tutorial_room", "")

    def __enter__(self): return self

    def __exit__(self, *_):
        if self.process:
            self.process.terminate()
            self.process.wait()
        shutil.rmtree(self.tmp, ignore_errors=True)

    def put(self, path, text):
        os.makedirs(os.path.dirname(self.lib + path), exist_ok=True)
        open(self.lib + path, "w").write(text)

    def read(self, path):
        return open(self.lib + path).read()

    def setting(self, key, value, file="/etc/game.txt"):
        lines = [l for l in self.read(file).split("\n") if not l.startswith(key + "|")]
        self.put(file, "\n".join(lines).rstrip("\n") + f"\n{key}|{value}\n")

    def start(self, **env):
        env = dict(os.environ, MUD_BIND=f"127.0.0.1:{self.port}", MUD_LIB=self.lib, **{"MUD_LEGACY_LOGIN": "1", "MUD_ADMIN": "boss", **env})
        self.process = subprocess.Popen([os.environ.get("MUD_BIN", "target/release/mudforge")], env=env,
                                        stdout=open(self.tmp + "/out", "w"), stderr=subprocess.STDOUT, text=True)
        # the web port opens a moment after the other one
        for port in [self.port] + [int(b.rsplit(":", 1)[1]) for b in [env.get("MUD_WEB_BIND")] if b]:
            for _ in range(100):
                try:
                    socket.create_connection(("127.0.0.1", port)).close()
                    break
                except OSError:
                    time.sleep(0.1)

    def errors(self):
        """what went wrong while it ran"""
        logs = ""
        for name in ("boot", "data", "events"):
            path = f"{self.lib}/data/log/{name}.log"
            logs += open(path).read() if os.path.exists(path) else ""
        return logs + "".join(l for l in open(self.tmp + "/out") if "error" in l.lower())

    def player(self, name, race="human", cls="guardian"):
        return Player(self, name, race, cls)

    def check(self, what, ok, saw=""):
        print(("ok - " if ok else "FAIL - ") + what)
        if not ok:
            self.failed.append(what)
            print("   saw:", repr(saw[-700:]))

    def data_ok(self):
        r = subprocess.run([sys.executable, "tools/check_data.py", self.lib], capture_output=True, text=True)
        self.check("check_data.py accepts it", r.returncode == 0, r.stdout + r.stderr)

    def finish(self):
        self.check("no errors along the way", self.errors() == "", self.errors())
        print("FAILED:" if self.failed else "ALL PASSED", self.failed or "")
        return 1 if self.failed else 0


class Player:
    def __init__(self, game, name, race, cls):
        self.s = socket.create_connection(("127.0.0.1", game.port))
        self.s.settimeout(0.1)
        self.read(1)
        for line, secs in ((name, 1), ("correcthorse", 2), ("", 1.5), ("race " + race, 0.8), ("class " + cls, 0.8)):
            self.send(line, secs)

    def read(self, secs):
        got, end = "", time.time() + secs
        while time.time() < end:
            try:
                data = self.s.recv(65536)
                if not data: break
                got += data.decode(errors="replace")
            except socket.timeout:
                pass
        return plain(got)

    def send(self, line, secs=0.6):
        self.s.sendall(line.encode() + b"\r\n")
        return self.read(secs)
