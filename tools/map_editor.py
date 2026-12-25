#!/usr/bin/env python3
"""The map editor: paint the land and its zones, put places on it, and save to the text files the game reads.

  python3 tools/map_editor.py                 opens the editor in your browser (stop it with Ctrl+C)
  python3 tools/map_editor.py path/to/lib     edits the maps of another lib
Options: --port N (default: a free one), --no-browser (only print the address).

It needs nothing but Python, answers only to this computer, and writes only files that changed. With a lib/game folder the files
go to lib/game/map/ (the starter's stay as they are), without one to lib/map/. The game reads its map when it starts.
The page itself is tools/map_editor.html."""
import argparse, hashlib, json, os, re, secrets, subprocess, sys, tempfile, threading, webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from textfile import decode

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
FILES = ["terrain.txt", "zonemap.txt", "ground.txt", "terrain_text.txt", "zones.txt", "places.csv", "place_kinds.txt", "entries.txt",
         "ships.txt", "givers.txt", "fauna.txt"]
# another map uses these of the main map when it has none of its own
SHARED = {"ground.txt", "terrain_text.txt", "zones.txt", "place_kinds.txt", "fauna.txt"}
SQUARE = re.compile(r"/world/(?:([a-z0-9_]*[a-z][a-z0-9_]*)/)?(\d+)_(\d+)(?!\w)")
MAX_BODY = 32 * 1024 * 1024


class Refused(Exception):
    """what the person is told, and the status it goes with"""
    def __init__(self, text, status=400):
        super().__init__(text)
        self.status = status


class Maps:
    def __init__(self, lib):
        self.lib = os.path.abspath(lib)
        self.lock = threading.Lock()
        if not os.path.isdir(self.lib):
            raise SystemExit(f"{lib} is not a folder.")

    def layered(self):
        return os.path.isdir(self.lib + "/game")

    def own(self, path):
        """the game's own version of a file, if it has one"""
        return "/game" + path if os.path.isfile(self.lib + "/game" + path) else path

    def folder(self, name):
        if name and not re.fullmatch(r"[a-z0-9_]*[a-z][a-z0-9_]*", name):
            raise Refused("A map's name is small letters, digits and _, with at least one letter.")
        return "/map/" + (name + "/" if name else "")

    def names(self):
        found = set()
        for top in ("", "/game"):
            base = self.lib + top + "/map"
            if os.path.isdir(base):
                found |= {n for n in os.listdir(base) if os.path.isdir(f"{base}/{n}")}
        return [""] + sorted(found)

    def text(self, path):
        """the text with \\n line ends, and a mark of what is on disk (None and "" when there is no file)"""
        try:
            data = open(self.lib + path, "rb").read()
        except OSError:
            return None, ""
        # (a file that is not UTF-8 is read as well, and is UTF-8 once something in it is changed)
        return decode(data)[0].replace("\r\n", "\n"), hashlib.sha256(data).hexdigest()

    def file(self, name, file):
        """where a map's file is read from and where a change to it goes"""
        path = self.folder(name) + file
        source = self.own(path)
        if name and file in SHARED and not os.path.isfile(self.lib + source):
            path = "/map/" + file
            source = self.own(path)
        return source, "/game" + path if self.layered() else path

    def load(self, name):
        files = {}
        for file in FILES:
            source, target = self.file(name, file)
            text, mark = self.text(source)
            files[file] = {"text": text, "mark": mark, "from": "lib" + source, "to": "lib" + target}
        squares = self.mentions(name)
        return {"name": name, "maps": self.names(), "files": files, "rooms": self.rooms(), "steps": self.steps(), "mentions": squares,
                "lib": self.lib, "can_check_rooms": self.can_check_rooms()}

    def steps(self):
        """the ways you can walk from square to square, from directions.txt"""
        ways = {}
        for path in ("/etc/directions.txt", "/game/etc/directions.txt"):
            for line in (self.text(path)[0] or "").split("\n"):
                if line == "!replace":
                    ways = {}
                elif line.startswith("-"):
                    ways.pop(line[1:], None)
                elif line and line[0] != "#":
                    f = line.split("|")
                    ways[f[0]] = f[3:5]
        out = [[int(v or 0) for v in f] for f in ways.values() if len(f) == 2 and (f[0] or f[1])]
        return [s for s in out if s != [0, 0]] or [[0, -1], [0, 1], [1, 0], [-1, 0]]

    def sources(self, tops):
        for top in tops:
            for folder, dirs, names in os.walk(f"{self.lib}/{top}"):
                dirs[:] = sorted(d for d in dirs if d != "data")
                for n in sorted(names):
                    if n.endswith((".c", ".txt")):
                        yield os.path.relpath(os.path.join(folder, n), self.lib).replace(os.sep, "/")

    def content(self):
        """the folders of the world: content_dirs in game.txt, and room"""
        dirs = ["area"]
        for name in ("/etc/game.txt", "/game/etc/game.txt"):
            for line in (self.text(name)[0] or "").splitlines():
                if line.startswith("content_dirs|"):
                    dirs = [d.strip("/ ") for d in line.split("|")[1].split(",") if d.strip("/ ")]
        return dirs + ["room"]

    def rooms(self):
        found = {"/" + p[:-2].removeprefix("game/") for p in self.sources([g + d for g in ("", "game/") for d in self.content()]) if p.endswith(".c")}
        return sorted(p for p in found if "/room/" in p)

    def mentions(self, name):
        """square: the files that name it ("/world/8_11")"""
        out = {}
        for path in self.sources(self.content() + ["game"] + ([] if self.layered() else ["etc", "systems"])):
            if path.startswith(("map/", "game/map/")):
                continue
            for where, x, y in SQUARE.findall(self.text("/" + path)[0] or ""):
                if where == name:
                    files = out.setdefault(f"{int(x)}_{int(y)}", [])
                    if path not in files:
                        files.append(path)
        return out

    def write(self, path, text):
        full = self.lib + path
        try:
            crlf = b"\r\n" in open(full, "rb").read()
        except OSError:
            crlf = False
        os.makedirs(os.path.dirname(full), exist_ok=True)
        handle, temp = tempfile.mkstemp(dir=os.path.dirname(full))
        try:
            with os.fdopen(handle, "wb") as f:
                f.write((text.replace("\n", "\r\n") if crlf else text).encode("utf-8"))
            os.chmod(temp, os.stat(full).st_mode & 0o777 if os.path.exists(full) else 0o644)
            os.replace(temp, full)
        except BaseException:
            if os.path.exists(temp):
                os.remove(temp)
            raise

    def save(self, name, files, moves, force=False):
        """files: name -> {text, mark}; moves: [[x, y, new x, new y]] to follow in the files that name those squares"""
        with self.lock:
            self.folder(name)
            todo = []
            for file, new in files.items():
                if file not in FILES or not isinstance(new.get("text"), str):
                    raise Refused(f"{file} is not a map file.")
                source, target = self.file(name, file)
                if self.text(source)[1] != new.get("mark") and not force:
                    raise Refused(f"lib{source} was changed outside the editor since you opened it.", 409)
                todo.append((target, new["text"]))
            follow = {(x, y): (to_x, to_y) for x, y, to_x, to_y in moves}
            changed = []

            def moved(m):
                there = follow.get((int(m[2]), int(m[3]))) if (m[1] or "") == name else None
                return m[0] if there is None else f"/world/{name + '/' if name else ''}{there[0]}_{there[1]}"
            if follow:
                for path in sorted({p for x, y in follow for p in self.mentions(name).get(f"{x}_{y}", [])}):
                    text = self.text("/" + path)[0]
                    new = SQUARE.sub(moved, text)
                    if new != text:
                        todo.append(("/" + path, new))
            for path, text in todo:
                self.write(path, text)
                changed.append("lib" + path)
            return {"written": changed}

    def can_check_rooms(self):
        # the room check plays the game of this very folder
        return self.lib == ROOT + "/lib" and any(os.path.isfile(f"{ROOT}/target/release/mudforge{e}") for e in ("", ".exe"))

    def check(self, rooms):
        if rooms and not self.can_check_rooms():
            raise Refused("Checking the rooms needs the built game: cargo build --release.")
        command = [sys.executable, HERE + ("/check_rooms.py" if rooms else "/check_data.py")] + ([] if rooms else [self.lib])
        try:
            r = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300, cwd=ROOT)
        except subprocess.TimeoutExpired:
            return {"ok": False, "text": "The check took longer than five minutes and was stopped."}
        return {"ok": r.returncode == 0, "text": (r.stdout + r.stderr).strip()}


class Page(BaseHTTPRequestHandler):
    maps = key = None

    def log_message(self, *_): pass

    def answer(self, status, body, kind="application/json"):
        data = body.encode() if isinstance(body, str) else json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", kind + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Frame-Options", "DENY")
        self.end_headers()
        self.wfile.write(data)

    def handle_one(self, body):
        # only a page this program served, on this computer, may read or write the files
        host = (self.headers.get("Host") or "").rsplit(":", 1)[0]
        if host not in ("127.0.0.1", "localhost"):
            return self.answer(403, {"error": "This editor answers only to this computer."})
        path = self.path.split("?")[0]
        if path == "/" and body is None:
            page = open(HERE + "/map_editor.html", encoding="utf-8").read()
            return self.answer(200, page.replace("%KEY%", self.key), "text/html")
        if not secrets.compare_digest(self.headers.get("X-Editor-Key") or "", self.key):
            return self.answer(403, {"error": "The editor was started again. Reload this page."})
        try:
            if body is None:
                raise Refused("There is nothing here.", 404)
            if path == "/load":
                return self.answer(200, self.maps.load(body.get("name", "")))
            if path == "/save":
                return self.answer(200, self.maps.save(body.get("name", ""), body["files"], body.get("moves", []), bool(body.get("force"))))
            if path == "/check":
                return self.answer(200, self.maps.check(bool(body.get("rooms"))))
            raise Refused("There is nothing here.", 404)
        except Refused as e:
            self.answer(e.status, {"error": str(e)})
        except (KeyError, TypeError, ValueError, AttributeError) as e:
            self.answer(400, {"error": f"The editor sent something it should not have: {e!r}"})
        except OSError as e:
            self.answer(500, {"error": f"The file could not be written or read: {e}"})

    def do_GET(self): self.handle_one(None)

    def do_POST(self):
        size = int(self.headers.get("Content-Length") or 0)
        if size > MAX_BODY:
            return self.answer(413, {"error": "That is too much for one map."})
        try:
            body = json.loads(self.rfile.read(size) or b"{}")
        except ValueError:
            body = None
        if not isinstance(body, dict):
            return self.answer(400, {"error": "The editor sent something that is not JSON."})
        self.handle_one(body)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("lib", nargs="?", default=ROOT + "/lib")
    ap.add_argument("--port", type=int, default=0)
    ap.add_argument("--no-browser", action="store_true")
    args = ap.parse_args()
    Page.maps, Page.key = Maps(args.lib), secrets.token_urlsafe(24)
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Page)
    address = f"http://127.0.0.1:{server.server_address[1]}/"
    print(f"The map editor is at {address}  (Ctrl+C stops it)", flush=True)
    if not args.no_browser:
        threading.Timer(0.3, webbrowser.open, [address]).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print()


if __name__ == "__main__":
    main()
