"""The player of the tests that start a game themselves: signs in over telnet, types, and gives back what came.

    class C(Client): port, wait = 5120, 0.6
    a = C("boss"); out = a.send("look")

(testworld/play.py has a game and players in one, for new tests.)"""
import os, re, socket, time

LAST = [""]         # what any of them saw last, to show when a check fails


def plain(text):
    """without colours"""
    return re.sub("\x1b\\[[0-9;]*m", "", text)


class Client:
    port = 0
    wait = 0.6              # how long send() waits at most, when it is not told
    hurry = True            # stop half a second after the prompt is back: nothing more is coming then
    closed = ""             # what to read when the game hangs up
    after = ()              # what to type once signed in
    clean = staticmethod(plain)

    def __init__(self, name="", login=True, source="127.0.0.1"):
        self.n = name
        self.s = self.connect(source)
        self.s.settimeout(0.1)
        self.read(1)
        self.hello = self.send(name) + self.send("correcthorse", 2) + self.send("", 1.5) if login else ""
        for line in self.after if login else (): self.send(line, 1)

    def connect(self, source):
        """a game that has just been started may need a moment"""
        for _ in range(50):
            try: return socket.create_connection(("127.0.0.1", self.port), source_address=(source, 0))
            except ConnectionRefusedError: time.sleep(0.1)
        raise ConnectionRefusedError(f"no game on port {self.port}")

    def read(self, secs):
        got, end = "", time.time() + secs
        while time.time() < end:
            try: data = self.s.recv(65536)
            except socket.timeout: continue
            except OSError: break
            if not data: got += self.closed; break
            got += data.decode(errors="replace")
            if self.hurry and got.endswith("> ") and not os.environ.get("MUD_TEST_SLOW"): end = min(end, time.time() + 0.5)
        return self.clean(got)

    def send(self, line, secs=None):
        try: self.s.sendall(line.encode() + b"\r\n")
        except OSError: return ""
        LAST[0] = self.read(self.wait if secs is None else secs)
        return LAST[0]
