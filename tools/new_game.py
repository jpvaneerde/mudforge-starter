#!/usr/bin/env python3
"""Make a new, clean game from the starter: everything except the demo world.

  tools/new_game.py ../my-mud --name "My Mud"

The new folder gets the engine, the mudlib, the systems, the tests and a world of one square with a room for each
service around it, all yours to rename and rewrite. The play tests keep working there, because they bring their own
world (testworld/). Nothing in the folder you run this from is changed."""
import argparse, glob, hashlib, json, os, re, shutil, subprocess, sys

from textfile import read_text, write_text

SOURCE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AREA = "/area/start"
LEAVE = {".git", "target", "__pycache__", ".claude", "update-review", ".starter.json"}
RECORD = ".starter.json"     # in a game: which files came from the starter, and what they were then (for tools/update_game.py)

# file name: (base class, short, long, props, exits, stock)
ROOMS = {
    "square": ("room", "The Square", "An open square. Doors lead off to everything a traveller needs.",
               {"outdoors": 1, "town": 1},
               {"north": "bank", "east": "shop", "up": "inn", "south": "estate_office", "west": "smithy", "out": "/world/8_11"}, []),
    "inn": ("shop", "The Inn", "A warm common room lined with lockers: store <thing>, retrieve <thing>, locker.\n"
            "The innkeeper sells potions and bags: list, buy. The back table serves for alchemy: recipes, craft.",
            {"inn": 1, "town": 1, "no_magic": 1, "no_combat": 1, "crafting": '({ "alchemy" })'}, {"down": "square"},
            ["healing_potion", "greater_healing_potion", "mana_potion", "greater_mana_potion", "leather_bag"]),
    "shop": ("shop", "The Shop", "Shelves to the ceiling: list, buy, sell. There is a sewing bench too: recipes, craft.",
             {"town": 1, "crafting": '({ "tailoring" })'}, {"west": "square", "east": "market_hall"},
             ["torch", "bread", "leather_cap", "healing_potion"]),
    "market_hall": ("room", "The Market Hall", "Sellers leave their goods with the clerk here: auction, auction sell, trade <name>.",
                    {"town": 1, "auction": 1, "no_combat": 1}, {"west": "shop"}, []),
    "bank": ("room", "The Bank", "Gold kept here is safe: balance, deposit, withdraw, transfer.",
             {"town": 1, "bank": 1, "no_combat": 1}, {"south": "square"}, []),
    "smithy": ("room", "The Smithy", "A hot forge: repair <thing>, repair all, enchant <thing>.",
               {"town": 1, "smith": 1, "no_combat": 1}, {"east": "square"}, []),
    "estate_office": ("room", "The Estate Office", "Houses and clan halls are let here: house, house buy, clan create <name>.",
                      {"town": 1, "estate": 1, "no_combat": 1}, {"north": "square", "east": "boutique"}, []),
    "boutique": ("shop", "The Boutique", "Furniture and finery: list, vanity list, pet buy <kind> <name>.",
                 {"town": 1, "boutique": 1, "no_combat": 1}, {"west": "estate_office"},
                 ["furn_" + n for n in "chair table bed rug lantern bookshelf banner fireplace chandelier statue".split()]),
}

NOTES = """# Your starting area

`room/square.c` is where everyone begins after the tutorial. Around it is one room for each service: the inn
(lockers, potions), the shop, the market hall, the bank, the smithy, the estate office and the boutique. A room
offers a service through a property (`set_prop("bank", 1)`), so rename and move them as you like.

Not made for you: monsters, quests, places to gather crafting materials, a raid boss. `help building` in the game shows how
to make them there; `docs/world.md` shows how, with an example, `docs/making-your-game.md` tells about the files, and the starter has a demo area with an example of each. The settings that point into this area are in `lib/game/etc/game.txt`.
"""


README = """# {name}

A text game (MUD) made from MudForge Starter.

## Run it

```sh
cargo build --release
MUD_BIND=127.0.0.1:4000 MUD_WEB_BIND=127.0.0.1:8080 MUD_ADMIN=yourname MUD_LIB=lib MUD_LEGACY_LOGIN=1 ./target/release/mudforge
```

Open <http://localhost:8080/play>. The character with the name in `MUD_ADMIN` is the administrator.

## What is yours

| | |
|---|---|
| `lib/game/` | your settings, lists, messages, help pages, map and plugins; they stand in front of the starter's |
| `lib/area/` | your rooms, monsters, things and quests; `lib/area/start` is where everyone begins |

Everything else came with the starter. Leave it as it is: then a newer starter goes in by itself, with its `tools/update_game.py`.
`docs/admin-guide.md` shows how to run the game, `docs/wizard-guide.md` how to build in it, `docs/making-your-game.md` how to change each part, and
`docs/reference.md` lists every setting.

## Check it

`python3 tools/check_data.py` looks for mistakes in the lists, `python3 tools/check_rooms.py` walks through every door, and
`python3 tools/run_tests.py -j 2` runs the play tests, in a small world of their own.
"""

LAYER = """# What this game changes

Files here stand in front of the starter's, so the starter's own files stay untouched and a newer starter can take their place
(`tools/update_game.py`, see docs/making-your-game.md).

- `game/etc/<table>.txt`: rows added to a table, or in place of the row with the same name. `-name` takes a row away; a first
  line `!replace` starts the table from nothing. The same for a system's own tables: `game/systems/<name>/<table>.txt`.
- `game/std/room.c` and so on: your version of a file. It can build on the starter's: `inherit "core/std/room";`.
- `game/help/`, `game/map/`: your help pages and map files, whole.
- `game/systems/<name>/`: a system of your own.

See docs/making-your-game.md.
"""


def moved(text):
    """a text of the starter that names the demo area, for a game that has its own area instead"""
    return text.replace("/area/demo/", AREA + "/").replace(AREA + "/room/village_square", AREA + "/room/square")


def moved_back(text):
    return text.replace(AREA + "/room/square", "/area/demo/room/village_square").replace(AREA + "/", "/area/demo/")


def demo_rows(lib):
    """the rows of the starter's tables that point into the demo area, pointed at the game's own: file (/etc/game.txt) : rows"""
    out = {}
    for path in sorted(glob.glob(lib + "/etc/*.txt") + glob.glob(lib + "/systems/*/*.txt")):
        rows = [moved(l) for l in read_text(path).split("\n") if "/area/demo/" in l and not l.startswith("#")]
        if rows:
            out[path[len(lib):].replace(os.sep, "/")] = rows
    return out


def bring_items(target):
    """the things that the rooms, the settings, the recipes and the tutorial name"""
    lib, brought = os.path.join(target, "lib"), []
    wanted = set()
    for path in glob.glob(lib + "/**/*", recursive=True):
        if os.path.isfile(path) and path.endswith((".c", ".txt")) and not path.startswith(os.path.join(lib, "data")):
            wanted |= set(re.findall(AREA + r"/item/([a-z0-9_]+)", read_text(path)))
    for item in sorted(wanted):
        source, to = os.path.join(SOURCE, "testworld", "area", "testworld", "item", item + ".c"), f"{lib}{AREA}/item/{item}.c"
        if os.path.exists(source) and not os.path.exists(to):
            os.makedirs(os.path.dirname(to), exist_ok=True)
            shutil.copy(source, to)
            brought.append(item)
    return brought


def blob(data):
    """the name git gives to a file with this in it, whatever line ends it has on this computer"""
    data = data.replace(b"\r\n", b"\n")
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def own_areas(root):
    """the areas a game made itself (lib/area/<name>), for when the new game is made from a game: they need that game's own lists"""
    path, areas = os.path.join(root, RECORD), os.path.join(root, "lib", "area")
    if not os.path.isfile(path): return []
    came = {n.split("/")[2] for n in json.loads(read_text(path))["files"] if n.startswith("lib/area/")}
    return [a for a in sorted(os.listdir(areas)) if a not in came and os.path.isdir(os.path.join(areas, a))]


def starter_files(root, demo=False):
    """the files of a starter that a game gets, and that stay the starter's: not the demo, nor what a game writes itself"""
    apart = ["README.md", "lib/game/", "lib/data/", "lib/wizards/", "lib/area/built/", "lib/room/built/"] + ([] if demo else ["lib/area/demo/"]) + [f"lib/area/{a}/" for a in own_areas(root)]
    if os.path.isdir(os.path.join(root, ".git")) or os.path.isfile(os.path.join(root, ".git")):
        names = subprocess.run(["git", "ls-files", "-z", "-c", "-o", "--exclude-standard"], cwd=root, capture_output=True, check=True).stdout.decode().split("\0")
    else:
        names = [os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/") for d, _, fs in os.walk(root) for f in fs]
    return sorted(n for n in names if n and not LEAVE & set(n.split("/")) and not any(n == a or a.endswith("/") and n.startswith(a) for a in apart)
                  and os.path.isfile(os.path.join(root, n)))


def record(target, demo=False):
    """writes down what the starter's files were, so that a later update knows which of them the game has changed"""
    files = {n: blob(open(os.path.join(SOURCE, n), "rb").read()) for n in starter_files(SOURCE, demo)}
    write(os.path.join(target, RECORD), json.dumps({"about": "The starter's files as this game got them. tools/update_game.py reads and writes this; keep it.", "files": files}, indent=0) + "\n")


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    write_text(path, text)


def room(base, short, long, props, exits, stock):
    lines = [f'inherit "std/{base}";', ""]
    if "inn" in props:
        lines += ["int is_inn() { return 1; }", ""]
    lines.append("void create() {")
    for key, value in props.items():
        lines.append(f'    set_prop("{key}", {value});')
    lines.append(f'    set_short("{short}");')
    escaped = long.replace("\n", "\\n")
    lines.append(f'    set_long("{escaped}");')
    for way, to in exits.items():
        lines.append(f'    add_exit("{way}", "{to if to.startswith("/") else AREA + "/room/" + to}");')
    lines += [f'    add_stock("{AREA}/item/{item}");' for item in stock]
    return "\n".join(lines + ["}", ""])


def make(target, name):
    if os.path.exists(target) and os.listdir(target):
        sys.exit(f"{target} already has something in it; name a new or empty folder.")
    if os.path.abspath(target).startswith(SOURCE + os.sep):
        sys.exit("Put the new game outside the starter's own folder.")
    lib = os.path.join(SOURCE, "lib")
    player_made = [os.path.join(lib, p) for p in ["data", "wizards", "area/demo", "area/built", "game"] + ["area/" + a for a in own_areas(SOURCE)]]

    def skip(folder, names):
        return [n for n in names if n in LEAVE or os.path.join(folder, n) in player_made]

    shutil.copytree(SOURCE, target, ignore=skip, dirs_exist_ok=True)
    lib = os.path.join(target, "lib")
    area = lib + AREA

    # What this game changes goes in lib/game, and the starter's own tables stay as they are, so that a newer starter can take
    # their place later. Rows that pointed at the demo point at the new area.
    for path in glob.glob(lib + "/area/**/*", recursive=True):
        if os.path.isfile(path) and path.endswith((".c", ".txt")) and "/area/demo/" in read_text(path):
            write(path, moved(read_text(path)))
    own = demo_rows(lib)

    for file, spec in ROOMS.items():
        write(f"{area}/room/{file}.c", room(*spec))
    write(f"{area}/README.md", NOTES)

    settings = dict(row.split("|", 1) for row in own.pop("/etc/game.txt", []))
    settings.update({"name": name, "start_room": AREA + "/room/square", "raid_rooms": "", "raid_boss": "",
                     "place_inn": "up the stairs from the square", "place_bank": "north of the square", "place_auction": "in the market hall, east of the shop",
                     "place_smith": "at the smithy, west of the square",
                     "place_housing": "at the estate office, south of the square",
                     "place_vanity": "at the boutique, east of the estate office",
                     "place_pets": "at the boutique, east of the estate office"})
    write(lib + "/game/etc/game.txt", "# This game's own settings; the rest are in /etc/game.txt.\n" + "".join(f"{k}|{v}\n" for k, v in settings.items()))
    write(lib + "/game/etc/world_events.txt", "# This game has no raid boss yet: when it has one, name it in game.txt and take this line out.\n-raid\n")
    for path, rows in own.items():
        write(lib + "/game" + path, "\n".join(rows) + "\n")
    write(lib + "/game/README.md", LAYER)
    write(target + "/README.md", README.replace("{name}", name))

    # the map keeps its land; the demo's named places go
    write(lib + "/game/map/places.csv", "Home|8|11|start|A\n")
    write(lib + "/game/map/entries.txt", "# x|y|room: the room a place's square leads into (its exit 'in'); the room's exit 'out' leads back\n"
          f"8|11|{AREA}/room/square\n")

    bring_items(target)
    record(target)
    # the Mudlet package carries the new game's name
    subprocess.run([sys.executable, os.path.join(target, "tools", "make_mudlet_package.py")], check=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folder")
    ap.add_argument("--name", default="My Mud")
    args = ap.parse_args()
    make(os.path.abspath(args.folder), args.name)
    print(f"Made {args.name} in {args.folder}. Next: cd there, cargo build --release, then tools/check_rooms.py.")
