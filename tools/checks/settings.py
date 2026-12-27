"""The settings (game.txt, rules.txt), and what the systems say about themselves."""
import glob, os, re

from .files import *
from .formulas import figure, formula_error

MOVED = {"tinker_wares": "caravan_wares", "feature_tinkers": "feature_caravans", "pet_kinds": "a kinds.txt in /game/systems/pets"}     # settings of older starters


def twice():
    """the same row from two sides: only one of them counts, so say so"""
    for path, (_, _, _, count) in schema.items():
        if not path.startswith("/etc/") or path == "/etc/schema.txt": continue
        mine = lambda p: {"|".join(f[:count]) for _, f in read_rows(p, path)} if read(p) is not None else set()
        core, seen = mine(path), {}
        for d in SYSTEMS:
            for key in mine(d + path[4:]) | mine("/game" + d + path[4:]):
                # (a row of /etc over one of the starter's systems is a change made on purpose; over a plugin's it is not)
                if key in core and key in mine("/game" + d + path[4:]):
                    problem(d + path[4:], f"'{key}' is in {path} too, and that one counts: to replace it, write yours in /game{path}")
                if key in seen: problem(d + path[4:], f"'{key}' is in {seen[key] + path[4:]} too: only the last of the two counts")
                seen[key] = d


def folders():
    """where the rooms of this game are (content_dirs, built_dir)"""
    content = (game.get("content_dirs") or "/area").split(",")
    for d in content:
        if not re.fullmatch(r"(/[a-z0-9_]+)+", d) or d.split("/")[1] in ("wizards", "data", "std", "obj", "daemon", "systems", "etc", "help", "map", "lang"):
            problem("/etc/game.txt", f"content_dirs: '{d}' must be a folder of its own, such as /area or /world1 (no spaces)")
    if not any(re.fullmatch(re.escape(d) + r"/[a-z0-9_]+", game.get("built_dir") or "/area/built") for d in content):
        problem("/etc/game.txt", "built_dir must be a folder right under one of content_dirs, such as /area/built")


def systems():
    """what each system says about itself (system.txt)"""
    starter = int(said_in("/daemon/system_d.c", r"#define STARTER (\d+)", "999999999"))
    daemons = {os.path.basename(p)[:-2]: d[9:] for d in SYSTEMS for g in ("", "/game") for p in glob.glob(LIB + g + d + "/*_d.c")}
    for d in SYSTEMS:
        path, its = d + "/system.txt", {}
        for p in (path, "/game" + path):
            for n, line in enumerate((read(p) or "").split("\n"), 1):
                if not line or line[0] == "#": continue
                k, _, v = line.partition("|")
                if k not in ("about", "version", "needs", "uses", "starter"): problem((p, n), f"'{k}' is not about, version, needs, uses or starter")
                its[k] = v.strip()
        if not its or not is_on(d[9:]): continue
        if not re.fullmatch(r"\d{1,9}", its.get("starter") or "0"): problem(path, f"starter: '{its['starter']}' is not a number")
        elif int(its.get("starter") or 0) > starter: problem(path, f"needs starter {its['starter']}; this one is {starter}")
        needs, uses = ([x.strip() for x in its.get(k, "").split(",") if x.strip()] for k in ("needs", "uses"))
        for x in needs:
            if not is_on(x) and x in FEATURES: notes.append(f"{d[9:]} stays off, because {x} is off")
            elif not is_on(x): problem(path, f"needs '{x}', which this game has not: {d[9:]} will stay off")
        for g in ("", "/game"):
            for p in glob.glob(LIB + g + d + "/*.c"):
                for name in re.findall(r'system_d"->(?:ask|daemon)\("(\w+)"', read_text(p)):
                    other = daemons.get(name)
                    if other and other != d[9:] and other not in needs + uses:
                        problem(path, f"{os.path.basename(p)} calls {name}: name {other} under needs or uses")


def limits():
    """numbers and words that would break the game"""
    for where, its in (("/etc/game.txt", game), ("/etc/rules.txt", rules)):
        for _, f in rows("/etc/limits.txt"):
            v = its.get(f[0], "")
            if v == "": continue
            at = SET_IN[where, f[0]]
            if not is_number(v): problem(at, f"{f[0]}: '{v}' is not a whole number")
            elif not int(f[1]) <= int(v) <= int(f[2]):
                problem(at, f"{f[0]}: {v} is not between {f[1]} and {f[2]}" + (f" ({f[3]})" if len(f) > 3 and f[3] else ""))
        words = {f[0]: f[1].split(",") for _, f in rows("/etc/choices.txt")}
        for k, v in its.items():
            may = words.get(k) or (["on", "off", "1", "0", "yes", "no", "true", "false"] if k.startswith("feature_") else None)
            if may and v.strip() and v.strip().lower() not in [m.lower() for m in may]:
                problem(SET_IN[where, k], f"{k}: '{v}' is not one of {', '.join(may)}")
        # a setting that nothing asks for: a slip of the pen, or one that has another name now
        asked = [x for x in set(its) | set(words) | first("limits.txt") if in_code(x)]
        for k in its:
            if not in_code(k) and "{rule:" + k + "}" not in CODE + TABLES + MESSAGES and not k.startswith(("feature_", "place_")) and k not in MOVED:
                unasked(SET_IN[where, k], "nothing asks for a setting", k, asked)
    for n, f in rows("/etc/names.txt"):
        if f[1] not in ("whole", "part", "free"): problem(n, f"{f[0]}: '{f[1]}' is not whole, part or free")
    for n, f in rows("/etc/limits.txt"):
        if int(f[1]) > int(f[2]): problem(n, f"{f[0]}: the least is more than the most")


def game_txt():
    """rooms, features and folders in game.txt"""
    for old, new in MOVED.items():
        if old in game: problem("/etc/game.txt", f"{old} is now {new}")
    for k in game:
        if k.startswith("feature_") and k[8:] not in FEATURES and k != "feature_tinkers":
            problem("/etc/game.txt", f"unknown feature '{k[8:]}'")
    for k in ("tutorial_room", "start_room", "staff_room", "raid_boss"):
        if game.get(k) and not exists_c(game[k]):
            problem("/etc/game.txt", f"{k}: {game[k]} is not a file")
    for k in ("raid_rooms", "inn_wares", "caravan_wares"):
        for p in filter(None, game.get(k, "").split(",")):
            if not exists_c(p):
                problem("/etc/game.txt", f"{k}: {p} is not a file")
    for k in ("name", "start_room", "seconds_per_hour"):
        if not game.get(k):
            problem("/etc/game.txt", f"{k} is missing")


def formulas():
    """the formulas of rules.txt, and what they come to"""
    for key in ("attr_strike_percent", "attr_slip_percent", "attr_regen_percent", "attr_hp_percent", "attr_mana_percent") if attributes else ():
        if key in rules:
            err = formula_error(rules[key], set(attributes) | {"level"})
            if err: problem("/etc/rules.txt", f"{key}: {err}"); rules[key] = ""
    for key, names in {"hit_percent": {"level", "t_level"} | set(attributes), "base_damage": {"weapon", "level"} | set(attributes),
                       "armour_damage": {"damage", "armour", "level"}, "xp_needed": {"level", "maxlevel"}, "xp_per_kill": {"level"},
                       "monster_health": {"level"}, "gold_per_kill": {"level"}, "skill_rank_percent": {"rank", "level"}}.items():
        if rules.get(key):
            err = formula_error(rules[key], names)
            if err: problem("/etc/rules.txt", f"{key}: {err}"); rules[key] = ""
    # what the formulas come to for a beginner and at the top, with the attributes everyone starts with
    whole = lambda key, usual: int(rules[key]) if is_number(rules.get(key, "")) else usual
    top = max(whole("max_level", 25), 1)
    for lv in sorted({1, top}):
        everyone = dict({a: whole("attr_base", 10) for a in attributes}, level=lv)
        for key, least in {"attr_hp_percent": 1, "attr_mana_percent": 0, "attr_strike_percent": 1, "monster_health": 1, "xp_per_kill": 0, "gold_per_kill": 0}.items():
            if rules.get(key) and figure(rules[key], **everyone) < least:
                problem("/etc/rules.txt", f"{key}: comes to {figure(rules[key], **everyone)} at level {lv}, and it has to be {least} or more")
    if rules.get("xp_needed"):
        steps = [figure(rules["xp_needed"], level=lv, maxlevel=top) for lv in range(2, min(top, 200) + 1)]
        low = next((i + 2 for i, x in enumerate(steps) if x <= (steps[i - 1] if i else 0)), 0)
        if low: problem("/etc/rules.txt", f"xp_needed: level {low} needs no more than the one before it")
