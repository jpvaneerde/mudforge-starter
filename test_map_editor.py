"""tools/map_editor.py: what it reads, what it writes, and who it answers to; and with a browser at hand, the page itself."""
import json, os, re, shutil, subprocess, sys, tempfile, urllib.error, urllib.request

tmp = tempfile.mkdtemp()
lib = tmp + "/lib"
failed = []


def check(what, ok, seen=""):
    print(("ok - " if ok else "FAIL - ") + what)
    if not ok:
        failed.append(what)
        print("   saw:", repr(seen)[-600:])


def put(path, text):
    os.makedirs(os.path.dirname(lib + path), exist_ok=True)
    open(lib + path, "w", newline="").write(text)


def read(path):
    return open(lib + path, newline="").read()


# a small world: a field with a river, a start town and a village
for folder in ("etc", "map"):
    shutil.copytree("lib/" + folder, lib + "/" + folder)
put("/map/terrain.txt", "".join(row + "\n" for row in ["....r....."] * 6))
put("/map/zonemap.txt", "A" * 10 + "\n" + ("A" * 10 + "\n") * 5)
put("/map/places.csv", "Home|1|1|start|A\nFar|8|4|village|A\n")
put("/map/entries.txt", "# x|y|room\n1|1|/area/home/room/square\n")
put("/map/givers.txt", "8|4|a miller|miller|Floury.|mill|3\n")
put("/area/home/room/square.c", 'inherit "std/room";\nvoid create() { add_exit("out", "/world/1_1"); }\n')
put("/area/home/quest/walk.c", 'string *steps = ({ "/world/8_4", "/world/8_40", "/world/moon/8_4" });\n')
os.makedirs(lib + "/game")

server = subprocess.Popen([sys.executable, "tools/map_editor.py", lib, "--no-browser"], stdout=subprocess.PIPE, text=True)
address = re.search(r"http://[\d.:]+/", server.stdout.readline())[0]


def call(path, body=None, **headers):
    request = urllib.request.Request(address + path, None if body is None else json.dumps(body).encode(), headers)
    try:
        with urllib.request.urlopen(request) as r:
            text = r.read().decode()
            return r.status, text if body is None else json.loads(text)
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read())


try:
    page = call("")[1]
    key = {"X-Editor-Key": re.search(r'editor-key" content="([^"]+)"', page)[1]}
    check("a page without the key gets nothing", call("load", {})[0] == 403)
    check("another address for this computer gets nothing", call("", Host="evil.example")[0] == 403)
    status, got = call("load", {}, **key)
    files = got["files"]
    check("the map is read", files["terrain.txt"]["text"].startswith("....r"), got)
    check("changes go to the game's own layer", files["terrain.txt"]["to"] == "lib/game/map/terrain.txt", files["terrain.txt"]["to"])
    check("it knows which files name a square", got["mentions"].get("8_4") == ["area/home/quest/walk.c"], got["mentions"])
    check("rooms are listed", got["rooms"] == ["/area/home/room/square"], got["rooms"])
    before = read("/map/terrain.txt")
    save = lambda text, mark, **more: call("save", {"files": {"terrain.txt": {"text": text, "mark": mark}}, **more}, **key)
    status, out = save("changed\n", files["terrain.txt"]["mark"])
    check("a save writes there", status == 200 and read("/game/map/terrain.txt") == "changed\n", out)
    check("and leaves the starter's file alone", read("/map/terrain.txt") == before)
    status, out = save("again\n", files["terrain.txt"]["mark"])
    check("a file changed outside the editor is not overwritten", status == 409 and read("/game/map/terrain.txt") == "changed\n", out)
    os.remove(lib + "/game/map/terrain.txt")
    check("no file outside the maps can be written", call("save", {"files": {"../../x": {"text": "", "mark": ""}}}, **key)[0] == 400)
    check("nor a map outside the folder", call("save", {"name": "../etc", "files": {}}, **key)[0] == 400)
    put("/game/map/zones.txt", read("/map/zones.txt").replace("\n", "\r\n"))
    got = call("load", {}, **key)[1]["files"]["zones.txt"]
    call("save", {"files": {"zones.txt": got}}, **key)
    check("a file keeps its line ends", "\r" not in got["text"] and read("/game/map/zones.txt").count("\r\n") == got["text"].count("\n"))
    os.remove(lib + "/game/map/zones.txt")
    status, out = call("load", {"name": "moon"}, **key)
    check("a new map shares the main map's kinds of ground", out["files"]["ground.txt"]["from"] == "lib/map/ground.txt" and out["files"]["terrain.txt"]["text"] is None, out["files"]["ground.txt"])
    status, out = call("check", {}, **key)
    check("the check runs and says what is wrong", status == 200 and not out["ok"] and "problem" in out["text"], out)

    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        sync_playwright = None
        print("(no browser here: the page itself is not tried)")
    if sync_playwright:
        with sync_playwright() as w:
            path = shutil.which("google-chrome") or shutil.which("chromium")
            browser = w.chromium.launch(executable_path=path, args=["--no-sandbox"])
            p = browser.new_page(viewport={"width": 1300, "height": 800})
            errors = []
            p.on("pageerror", lambda e: errors.append(str(e)))
            p.goto(address)
            p.wait_for_function("now !== null")
            row = lambda y: p.evaluate(f"textOf('terrain.txt').split('\\n')[{y}]")

            def spot(x, y):
                b = p.evaluate("(() => { const b = canvas.getBoundingClientRect(); return [b.left + view.x, b.top + view.y, view.s]; })()")
                return b[0] + (x + .5) * b[2], b[1] + (y + .5) * b[2]

            def drag(a, b):
                p.mouse.move(*spot(*a)); p.mouse.down(); p.mouse.move(*spot(*b), steps=6); p.mouse.up()
            check("nothing is changed by opening it", p.evaluate("changedFiles().length") == 0)
            check("land across the river is called out", "cannot be reached" in p.inner_text("#problems"), p.inner_text("#problems"))
            p.click("text=Forest"); drag((0, 0), (3, 0))
            check("the brush paints", row(0) == "ffffr.....", row(0))
            p.keyboard.press("Control+z")
            check("undo takes the stroke back", row(0) == "....r.....", row(0))
            p.click(".tools >> text=Road"); drag((1, 1), (8, 4))
            text = p.evaluate("textOf('terrain.txt')")
            check("a road crosses the river by a ford", text.count("#") == 1 and text.count("=") == 10, text)
            check("and now everything can be reached", "None." in p.inner_text("#problems"), p.inner_text("#problems"))
            p.click("[data-mode=places]"); drag((8, 4), (9, 5))
            check("a place moves with its people", p.evaluate("rows('places.csv')[1].join('|')") == "Far|9|5|village|A" and p.evaluate("rows('givers.txt')[0][0]") == "9")
            p.mouse.click(*spot(3, 3)); p.click("text=Put a place here"); p.fill("#inspect input", "Mill | End"); p.keyboard.press("Tab")
            check("a place is added, with a name that fits in the file", p.evaluate("rows('places.csv')[2].join('|')") == "Mill End|3|3|village|A", p.evaluate("rows('places.csv')"))
            p.click("[data-mode=zones]"); p.click("text=Add a zone"); drag((0, 5), (2, 5))
            check("a zone is added and painted", p.evaluate("textOf('zonemap.txt').split('\\n')[5]") == "BBBAAAAAAA")
            p.click("#save"); p.click("dialog >> text=Save"); p.wait_for_function("changedFiles().length === 0")
            check("all of it is saved", read("/game/map/terrain.txt") == text and "Mill End|3|3" in read("/game/map/places.csv") and "BBBA" in read("/game/map/zonemap.txt"))
            check("the quest follows the place that moved, and nothing else does", '"/world/9_5", "/world/8_40", "/world/moon/8_4"' in read("/area/home/quest/walk.c"), read("/area/home/quest/walk.c"))
            check("files that did not change are not written", not os.path.exists(lib + "/game/map/ground.txt") and not os.path.exists(lib + "/game/map/entries.txt"), os.listdir(lib + "/game/map"))
            p.click("#new"); p.fill("dialog input", "moon"); p.click("dialog >> text=Make it"); p.wait_for_function("info.name === 'moon'")
            p.click("#save"); p.wait_for_function("changedFiles().length === 0")
            check("another map is made in its own folder", read("/game/map/moon/terrain.txt") == ("." * 40 + "\n") * 25, os.listdir(lib + "/game/map"))
            check("the page had no errors", not errors, errors)
            browser.close()
finally:
    server.terminate()
    server.wait()
    shutil.rmtree(tmp, ignore_errors=True)
print("FAILED: " + ", ".join(failed) if failed else "all good")
sys.exit(1 if failed else 0)
