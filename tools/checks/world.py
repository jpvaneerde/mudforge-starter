"""The clock, the weather, the maps, and what has another name now."""
import os, re

from .files import *

def time():
    """the day, the seasons, the weather, the ground, world events"""
    season_names = {f[0] for _, f in rows("/etc/seasons.txt")}
    for n, f in rows("/etc/phases.txt"):
        if f[2] not in ("dark", "light"): problem(n, f"{f[0]}: is dark or light")
        if f[3] != "-": message_keys.add((f[3], n))
    for n, f in rows("/etc/weather.txt"):
        for key in (f[6], f[7]):
            if key: message_keys.add((key, n))
        for s in filter(None, f[2].split(",")):
            if s.split("=")[0] not in season_names: problem(n, f"{f[0]}: '{s}' is not a season")
    for n, f in rows("/map/ground.txt"):
        if f[1] not in ("yes", "no"): problem(n, f"{f[0]}: walk is yes or no")
        if f[6]: message_keys.add((f[6], n))
    for n, f in rows("/etc/world_events.txt"):
        for key in (f[6], f[7]):
            if key: message_keys.add((key, n))
        if f[3] in ("boss", "call"):
            for p in filter(None, [f[4]] + f[5].split(",")):
                if not exists_c(p): problem(n, f"{f[0]}: {p} is not a file")
        elif not f[4].isdigit(): problem(n, f"{f[0]}: value is a percent, such as 150")


def directions():
    """directions, and small words with a meaning"""
    if not ways: note("/etc/directions.txt", "there are no directions: players can only walk through exits with names of their own")
    for n, f in rows("/etc/directions.txt"):
        if f[1] not in ways: problem(n, f"{f[0]}: its opposite '{f[1]}' is not a direction")
    for table, col, means in (("skills.txt", 6, {"magic", "healing"}), ("classes.txt", 8, {"caster", "discipline", "potion_bonus"}), ("weather.txt", 3, {"hides"})):
        for n, f in rows("/etc/" + table):
            for word in f[col].split(",") if len(f) > col else []: near(n, f"{f[0]}: nothing looks at", word, means)


def map_files():
    """the main map and each folder under /map"""
    for base in MAPS if HAS_MAP else []: one_map(base)


def one_map(base):
    # (a map without a file of its own has the main map's)
    def there(name): return read(own(base + name)) is not None
    def shared(name): return rows((base if there(name) else "/map/") + name)
    terrain = [l for l in (read(own(base + "terrain.txt")) or "").split("\n") if l]
    zonemap = [l for l in (read(own(base + "zonemap.txt")) or "").split("\n") if l]
    if not terrain:
        if base != "/map/": problem(base + "terrain.txt", "is missing")
        return
    grounds = {f[0] for _, f in shared("ground.txt")}
    kinds = {f[0] for _, f in shared("place_kinds.txt")}
    for ch in sorted({c for l in terrain for c in l} - grounds):
        problem(base + "terrain.txt", f"letter '{ch}' is not in ground.txt")
    if len({len(l) for l in terrain}) > 1: problem(base + "terrain.txt", "rows are not all the same length")
    if (zonemap or base == "/map/") and (len(zonemap) != len(terrain) or any(len(a) != len(b) for a, b in zip(zonemap, terrain))):
        problem(base + "zonemap.txt", "is not the same size as terrain.txt")
    zones = {f[0] for _, f in shared("zones.txt")}
    creatures = {f[0] for _, f in shared("fauna.txt")}
    for n, f in shared("zones.txt"):
        for who in f[6].split(","):
            if who and who not in creatures: problem(n, f"{f[1]}: '{who}' is not a creature of fauna.txt")
        if int(f[2]) > int(f[3]): problem(n, f"{f[1]}: its lowest level is more than its highest")
    for n, f in shared("ground.txt"):
        if f[1] not in ("yes", "no"): problem(n, f"'{f[1]}' is not yes or no")
        if len(f[3]) != 1: problem(n, f"'{f[3]}': the map draws a square with one sign")
        for word in f[5].split(","): near(n, "nothing looks at", word, {"road", "nocamp", "crowded"})
    for n, f in shared("place_kinds.txt"):
        if f[2] not in ("yes", "no"): problem(n, f"'{f[2]}' is not yes or no")
        if len(f[1]) != 1: problem(n, f"'{f[1]}': the map draws a square with one sign")
    if base == "/map/":
        for n, f in table_of("caravans", "caravans.txt"):
            at = re.fullmatch(r"(\d+)_(\d+)", f[2])
            if not at or int(at[2]) >= len(terrain) or int(at[1]) >= len(terrain[0]):
                problem(n, f"{f[0]}: '{f[2]}' is not a square of the map (x_y)")
    for l in zonemap:
        for ch in sorted(set(l) - zones - {" ", "."})[:1]:
            problem(base + "zonemap.txt", f"zone letter '{ch}' is not in zones.txt")
    for name, kind in (("places.csv", "place"), ("entries.txt", "entry"), ("ships.txt", "ship")):
        path = base + name
        for n, f in rows(path) if there(name) else []:
            x, y = (int(f[1]), int(f[2])) if path.endswith("csv") else (int(f[0]), int(f[1]))
            if not (0 <= y < len(terrain) and 0 <= x < len(terrain[0])): problem(n, f"{kind} at {x},{y} is off the map")
            if path.endswith("csv"):
                if f[3] not in kinds: problem(n, f"kind '{f[3]}' is not in place_kinds.txt")
            elif not exists_c(f[2]) and not f[2].startswith("/world/"): problem(n, f"room {f[2]} is not a file")


def renamed():
    """what has another name now (renamed.txt)"""
    names = {
        "class": classes, "skill": skills, "race": first("races.txt"), "discipline": first("disciplines.txt"), "attribute": set(attributes), "pool": first("pools.txt"),
        "faction": first("factions.txt", 1, "group", "factions"), "achievement": first("achievements.txt", system="achievements"),
        "profession": first("professions.txt", system="crafting"), "pet": first("kinds.txt", system="pets"),
        "title": first("vanity.txt", 1, "title", "vanity") | first("achievements.txt", 4, system="achievements"),
        "colour": first("vanity.txt", 1, "colour", "vanity"), "quest": set(re.findall(r'set_id\("([^"]+)"\)', CODE)),
    }
    table = rows("/etc/renamed.txt")
    for n, f in table:
        kind, old, new = f[:3]
        if kind == "file":
            if old.endswith("/") != new.endswith("/"): problem(n, f"'{old}' and '{new}': a folder has a / at its end, and then both have one"); continue
            if not old.startswith("/") or old.endswith(".c") or new.endswith(".c"): problem(n, f"'{old}' and '{new}' are paths from the top (/area/...), without .c"); continue
            there = os.path.isdir(LIB + new) if new.endswith("/") else exists_c(new)
        elif kind in names: there = new in names[kind]
        else: problem(n, f"'{kind}' is not one of file, {', '.join(names)}"); continue
        # (it may have been renamed again)
        again = any(g[0] == kind and (g[1] == new or kind == "file" and g[1].endswith("/") and new.startswith(g[1])) for _, g in table)
        if not there and not again: problem(n, f"{kind} '{new}' is not there")
