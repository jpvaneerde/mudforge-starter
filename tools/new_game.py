#!/usr/bin/env python3
"""Make a new, clean game from the starter: everything except the demo world.

  tools/new_game.py ../my-mud --name "My Mud"

The new folder gets the engine, the mudlib, the systems, the tests and a world of one square with a room for each
service around it, all yours to rename and rewrite. The play tests keep working there, because they bring their own
world (testworld/). Nothing in the folder you run this from is changed."""
import argparse, glob, os, re, shutil, sys

SOURCE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AREA = "/area/start"
LEAVE = {".git", "target", "__pycache__", ".claude"}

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

Not made for you: monsters, quests, places to gather crafting materials, a raid boss. `docs/building.md` shows how
to add them. The settings that point into this area are in `lib/etc/game.txt`.
"""


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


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


def setting(text, key, value):
    changed, n = re.subn(rf"^{key}\|.*$", lambda m: f"{key}|{value}", text, flags=re.M)
    return changed if n else text.rstrip("\n") + f"\n{key}|{value}\n"


def make(target, name):
    if os.path.exists(target) and os.listdir(target):
        sys.exit(f"{target} already has something in it; name a new or empty folder.")
    if os.path.abspath(target).startswith(SOURCE + os.sep):
        sys.exit("Put the new game outside the starter's own folder.")
    lib = os.path.join(SOURCE, "lib")
    player_made = [os.path.join(lib, p) for p in ("data", "wizards", "area/demo", "area/built")]

    def skip(folder, names):
        return [n for n in names if n in LEAVE or os.path.join(folder, n) in player_made]

    shutil.copytree(SOURCE, target, ignore=skip, dirs_exist_ok=True)
    lib = os.path.join(target, "lib")
    area = lib + AREA

    # everything that pointed at the demo now points at the new area
    for path in glob.glob(lib + "/**/*", recursive=True):
        if os.path.isfile(path) and path.endswith((".c", ".txt", ".csv")):
            text = open(path).read()
            if "/area/demo/" in text:
                write(path, text.replace("/area/demo/", AREA + "/").replace(AREA + "/room/village_square", AREA + "/room/square"))

    for file, spec in ROOMS.items():
        write(f"{area}/room/{file}.c", room(*spec))
    write(f"{area}/README.md", NOTES)

    game = open(lib + "/etc/game.txt").read()
    for key, value in (("name", name), ("start_room", AREA + "/room/square"), ("raid_rooms", ""), ("raid_boss", "")):
        game = setting(game, key, value)
    write(lib + "/etc/game.txt", game)

    # the map keeps its land; the demo's named places go
    write(lib + "/map/places.csv", "Home|8|11|start|A\n")
    write(lib + "/map/entries.txt", "# x|y|room: the room a place's square leads into (its exit 'in'); the room's exit 'out' leads back\n"
          f"8|11|{AREA}/room/square\n")

    # bring over the things the rooms, the settings, the recipes and the tutorial name
    wanted = set()
    for path in glob.glob(lib + "/**/*", recursive=True):
        if os.path.isfile(path) and path.endswith((".c", ".txt")):
            wanted |= set(re.findall(AREA + r"/item/([a-z0-9_]+)", open(path).read()))
    wanted.discard("")
    for item in sorted(wanted):
        source = os.path.join(SOURCE, "testworld", "area", "testworld", "item", item + ".c")
        if os.path.exists(source):
            os.makedirs(area + "/item", exist_ok=True)
            shutil.copy(source, f"{area}/item/{item}.c")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folder")
    ap.add_argument("--name", default="My Mud")
    args = ap.parse_args()
    make(os.path.abspath(args.folder), args.name)
    print(f"Made {args.name} in {args.folder}. Next: cd there, cargo build --release, then tools/check_rooms.py.")
