#!/usr/bin/env python3
"""Checks the game's data files without starting the server: every table against /etc/schema.txt, and the references between
files (a skill's classes exist, a room path exists, a message key is defined, a command's daemon has its function...).
Exit code 1 means problems."""
import difflib, glob, os, re, sys
from textfile import is_utf8, read_text

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB = sys.argv[1] if len(sys.argv) > 1 else ROOT + "/lib"   # a path to another lib can be given
problems = []

SET_IN = {}     # (game.txt or rules.txt, setting): the file and the line that count
class Line(int):
    """the number of a line that knows which file it is in: a table is laid together from several"""
    file = None

def problem(file, line, text):
    file = getattr(line, "file", None) or file
    # a setting is named first in what is wrong with it: where is it written?
    if not line: file, line = SET_IN.get((file, re.match(r"\w*", text)[0]), (own(file) if file.startswith("/map/") else file, 0))
    problems.append(f"{file}{':' + str(line) if line else ''}: {text}")

def own(path):
    """the game's own version of a file (/game/...), if it has one"""
    return "/game" + path if os.path.isfile(LIB + "/game" + path) else path

def read(path):
    try:
        return read_text(LIB + path)
    except OSError:
        return None

_cache = {}

SYSTEMS = sorted({"/systems/" + os.path.basename(d) for g in ("", "/game") for d in glob.glob(LIB + g + "/systems/*") if os.path.isdir(d)})

def rows(path):
    """(line number, fields) for each data row of a table: what the systems add, the starter's file, and the game's changes in
    /game, laid over each other as /daemon/data_d does it."""
    if path not in _cache:
        if path.startswith("/lang/"):       # a translation: laid out like the file it translates; it may be in two places, or nowhere
            shape = "/lang/" + path.split("/")[-1]
            _cache[path] = [r for p in (path, "/game" + path) if path != shape and read(p) is not None for r in _rows(p, shape)]
            return _cache[path]
        if path.startswith("/map/") and not HAS_MAP:
            return []
        if path.startswith("/map/"):       # another map's files (/map/<name>/) are laid out like the main map's
            _cache[path] = _rows(own(path), "/map/" + path.split("/")[-1])
            return _cache[path]
        out = []
        if path.startswith("/etc/"):
            for d in SYSTEMS:
                its = _rows(d + path[4:], path) if read(d + path[4:]) is not None else []
                out += lay(its, "/game" + d + path[4:], path) if read("/game" + d + path[4:]) is not None else its
        if read(path) is not None or read("/game" + path) is None:
            out = lay(out, path, path)
        if read("/game" + path) is not None:
            out = lay(out, "/game" + path, path)
        _cache[path] = out
    return _cache[path]

def lay(base, path, as_path):
    more, count = _rows(path, as_path), schema[as_path][3] if as_path in schema else 1
    extra = [l for l in (read(path) or "").split("\n") if l.startswith("-") and l[1:2] != "|" or l == "!replace"]
    if extra and extra[0] == "!replace":
        return more
    key = lambda f: "|".join(f[:count])
    at = {key(f): (n, f) for n, f in base}
    for l in extra:
        if l[1:] not in at: problem(path, 0, f"'{l}' takes away a row that is not there")
        at.pop(l[1:], None)
    for n, f in more:
        at[key(f)] = (n, f)
    return list(at.values())

def _rows(path, as_path):
    rule = schema.get(as_path)
    text = read(path)
    if rule is None:
        problem(path, 0, "has no row in /etc/schema.txt")
        return []
    if text is None:
        problem(path, 0, "cannot be read")
        return []
    sep, low, types = rule[:3]
    out = []
    for n, line in enumerate(text.split("\n"), 1):
        if line == "" or line[0] in "#-" and line[1:2] != sep or line == "!replace":
            continue
        f = line.split(sep)
        if types.endswith("r") and len(f) >= len(types):
            f = f[:len(types) - 1] + [sep.join(f[len(types) - 1:])]
        while len(f) < low and len(f) and False:
            f.append("")
        if len(f) < low:
            # trailing empty fields may be missing from the end of a line only if the row has the minimum without them
            problem(path, n, f"has {len(f)} fields, needs at least {low}")
            continue
        bad = None
        for i, v in enumerate(f[:len(types)]):
            t = types[i]
            if t == "x" and v == "": bad = bad or f"field {i + 1} is empty"
            elif t == "i" and not re.fullmatch(r"-?(0|[1-9]\d*)", v): bad = bad or f"field {i + 1} ('{v}') is not a whole number"
            elif t == "n" and v != "" and not re.fullmatch(r"-?(0|[1-9]\d*)", v): bad = bad or f"field {i + 1} ('{v}') is not a whole number"
            elif t == "p" and v != "" and not all(re.fullmatch(r"[^=]+=-?(0|[1-9]\d*)", p) for p in v.split(",")):
                bad = bad or f"field {i + 1} ('{v}') is not key=number pairs"
        if bad:
            problem(path, n, bad)
            continue
        at = Line(n)
        at.file = own(path) if path.startswith("/map/") else path
        out.append((at, f))
    return out

schema = {}
for line in "\n".join([read(p + d + "/schema.txt") or "" for d in SYSTEMS for p in ("", "/game")] + [read(p + "/etc/schema.txt") or "" for p in ("", "/game")]).split("\n"):
    f = line.split("|")
    if line and line[0] != "#" and len(f) >= 4:
        schema[f[0]] = ("\t" if f[1] == "tab" else "|", int(f[2]), f[3], int(f[4]) if len(f) > 4 else 1)

def table_of(system, name):
    """the rows of a system's own data file, or none when the game does not have the system"""
    return rows(f"/systems/{system}/{name}") if "/systems/" + system in SYSTEMS else []

def exists_c(path):
    return os.path.isfile(LIB + own(path + ".c"))

def settings(path):
    out = {}
    for p in [p + d + path[4:] for d in SYSTEMS for p in ("", "/game")] + [path, "/game" + path]:
        for n, line in enumerate((read(p) or "").split("\n"), 1):
            if line and line[0] != "#" and "|" in line:
                k, v = line.split("|", 1)
                out[k] = v.split("#")[0].strip() if path.endswith("rules.txt") else v
                SET_IN[path, k] = (p, n)
    return out

# a game may do without the overland map
HAS_MAP = settings("/etc/game.txt").get("feature_map", "on") not in ("off", "0", "no", "false")
if HAS_MAP and read(own("/map/terrain.txt")) is None:
    problem("/map/terrain.txt", 0, "is not there; a game without a map has feature_map|off in game.txt")
    HAS_MAP = False
notes = []

def finish():
    for note in notes: print("note:", note)
    if problems:
        print("\n".join(dict.fromkeys(problems)))
        sys.exit(f"{len(problems)} problem(s) in the data files")

def stumbled(kind, error, trace):
    """something this tool did not expect: most likely a file of an older starter. What was found before that is still worth telling."""
    while trace.tb_next: trace = trace.tb_next
    print("\n".join(problems))
    print(f"the check stopped halfway ({kind.__name__}: {error}, line {trace.tb_lineno} of check_data.py). A file from an older starter may be the cause: look in update-review, and mend what is named above first.", file=sys.stderr)
sys.excepthook = stumbled

for path in schema:
    rows(path)

# ---- the same row from two sides: only one of them counts, so say so
for path, (_, _, _, count) in schema.items():
    if not path.startswith("/etc/") or path == "/etc/schema.txt": continue
    mine = lambda p: {"|".join(f[:count]) for _, f in _rows(p, path)} if read(p) is not None else set()
    core, seen = mine(path), {}
    for d in SYSTEMS:
        for key in mine(d + path[4:]) | mine("/game" + d + path[4:]):
            # (a row of /etc over one of the starter's systems is a change made on purpose; over a plugin's it is not)
            if key in core and key in mine("/game" + d + path[4:]): problem(d + path[4:], 0, f"'{key}' is in {path} too, and that one counts: to replace it, write yours in /game{path}")
            if key in seen: problem(d + path[4:], 0, f"'{key}' is in {seen[key] + path[4:]} too: only the last of the two counts")
            seen[key] = d

game = settings("/etc/game.txt")
rules = settings("/etc/rules.txt")
content = (game.get("content_dirs") or "/area").split(",")
for d in content:
    if not re.fullmatch(r"(/[a-z0-9_]+)+", d) or d.split("/")[1] in ("wizards", "data", "std", "obj", "daemon", "systems", "etc", "help", "map", "lang"):
        problem("/etc/game.txt", 0, f"content_dirs: '{d}' must be a folder of its own, such as /area or /world1 (no spaces)")
if not any(re.fullmatch(re.escape(d) + r"/[a-z0-9_]+", game.get("built_dir") or "/area/built") for d in content): problem("/etc/game.txt", 0, "built_dir must be a folder right under one of content_dirs, such as /area/built")
# the switches of the core: the list in config_d.c
def said_in(path, pattern, usual):
    """what a file of the starter says about itself. A game's own copy of an older one may not say it yet."""
    found = re.search(pattern, read(own(path)) or "")
    if not found: problem(own(path), 0, "is older than this starter: take over what is new in the starter's own (after an update it is in update-review)")
    return found[1] if found else usual
CORE_SWITCHES = set(re.findall(r'"(\w+)"', said_in("/daemon/config_d.c", r"member\(\(\{(.*?)\}\), name\)", ""))) or {"map"}
FEATURES = CORE_SWITCHES | {d[9:] for d in SYSTEMS} | {"bank", "housing", "clans", "vanity", "trade", "mail", "auction", "ascend", "smith", "factions", "achievements", "crafting", "caravans", "quests", "pets"}

# ---- what each system says about itself (system.txt)
STARTER = int(said_in("/daemon/system_d.c", r"#define STARTER (\d+)", "999999999"))
def is_on(name): return (name != "map" or HAS_MAP) and game.get("feature_" + name, "on") not in ("off", "0", "no", "false") and ("/systems/" + name in SYSTEMS or name in CORE_SWITCHES)
daemons = {os.path.basename(p)[:-2]: d[9:] for d in SYSTEMS for g in ("", "/game") for p in glob.glob(LIB + g + d + "/*_d.c")}
for d in SYSTEMS:
    path, its = d + "/system.txt", {}
    for p in (path, "/game" + path):
        for n, line in enumerate((read(p) or "").split("\n"), 1):
            if not line or line[0] == "#": continue
            k, _, v = line.partition("|")
            if k not in ("about", "version", "needs", "uses", "starter"): problem(p, n, f"'{k}' is not about, version, needs, uses or starter")
            its[k] = v.strip()
    if not its: continue
    if not is_on(d[9:]): continue
    if not re.fullmatch(r"\d{1,9}", its.get("starter") or "0"): problem(path, 0, f"starter: '{its['starter']}' is not a number")
    elif int(its.get("starter") or 0) > STARTER: problem(path, 0, f"needs starter {its['starter']}; this one is {STARTER}")
    needs, uses = ([x.strip() for x in its.get(k, "").split(",") if x.strip()] for k in ("needs", "uses"))
    for x in needs:
        if not is_on(x) and x in FEATURES: notes.append(f"{d[9:]} stays off, because {x} is off")
        elif not is_on(x): problem(path, 0, f"needs '{x}', which this game has not: {d[9:]} will stay off")
    for g in ("", "/game"):
        for p in glob.glob(LIB + g + d + "/*.c"):
            for name in re.findall(r'system_d"->(?:ask|daemon)\("(\w+)"', read_text(p)):
                other = daemons.get(name)
                if other and other != d[9:] and other not in needs + uses: problem(path, 0, f"{os.path.basename(p)} calls {name}: name {other} under needs or uses")

# ---- formulas (the same grammar as /daemon/formula_d)
FUNCS = {"min": 2, "max": 2, "abs": 1, "floor": 1, "sqrt": 1, "random": 1, "clamp": 3, "if": 3}

def formula_error(text, names):
    """'' when the formula is fine, otherwise what is wrong; names are the variables it may use"""
    toks = re.findall(r"\d+(?:\.\d*)?|[a-z_]+|<=|>=|==|!=|[-+*/(),<>]|\S", text)
    if "".join(toks) != re.sub(r"\s+", "", text):
        return f"cannot read '{text}'"
    pos = [0]
    def peek(): return toks[pos[0]] if pos[0] < len(toks) else ""
    def take(): pos[0] += 1; return toks[pos[0] - 1]
    def primary():
        t = peek()
        if t == "": return "the formula ends too soon"
        if t in "-+": take(); return primary()
        if t == "(":
            take(); e = cmp()
            if e: return e
            if peek() != ")": return "missing )"
            take(); return ""
        if re.fullmatch(r"\d+(\.\d*)?", t): take(); return ""
        if re.fullmatch(r"[a-z_]+", t):
            take()
            if peek() == "(":
                if t not in FUNCS: return f"unknown function {t}"
                take()
                for i in range(FUNCS[t]):
                    if i:
                        if peek() != ",": return f"{t} needs {FUNCS[t]} numbers"
                        take()
                    e = cmp()
                    if e: return e
                if peek() != ")": return "missing )"
                take(); return ""
            return "" if t in names else f"unknown name {t}"
        return f"unexpected '{t}'"
    def level(sub, ops):
        def f():
            e = sub()
            while not e and peek() in ops:
                take(); e = sub()
            return e
        return f
    term = level(primary, ("*", "/")); total = level(term, ("+", "-"))
    def cmp():
        e = total()
        if not e and peek() in ("<", ">", "<=", ">=", "==", "!="):
            take(); e = total()
        return e
    e = cmp()
    if not e and pos[0] < len(toks): e = f"unexpected '{peek()}'"
    return e

# ---- numbers and words that would break the game, and formulas that would
MOVED = {"tinker_wares": "caravan_wares", "feature_tinkers": "feature_caravans", "pet_kinds": "a kinds.txt in /game/systems/pets"}     # settings of older starters
SOURCES = [p for p in glob.glob(LIB + "/**/*.c", recursive=True) if not p.startswith((LIB + "/data/", LIB + "/wizards/"))]
CODE = "\n".join(read_text(p) for p in SOURCES + glob.glob(ROOT + "/src/**/*.rs", recursive=True))
TABLES = "\n".join(read_text(p) for p in glob.glob(LIB + "/**/*.txt", recursive=True) if os.path.basename(p) != "messages.txt" and not p.startswith((LIB + "/data/", LIB + "/lang/", LIB + "/game/lang/")))
MESSAGES = "\n".join(read_text(p) for p in glob.glob(LIB + "/**/messages.txt", recursive=True) if not p.startswith(LIB + "/data/"))
def unasked(where, line, text, word, among):
    """something of this game that nothing uses: a mistake when it looks like a name there is, else a remark (of a system that was taken out, say)"""
    close = difflib.get_close_matches(word, sorted(among), 1, 0.75)
    where = getattr(line, "file", None) or where
    if close: problem(where, line, f"{text} '{word}' (is it {close[0]}?)")
    else: notes.append(f"{where}{':' + str(line) if line else ''}: {text} '{word}'")
def near(where, line, text, word, among, how=0.75):
    """a word that may be anything, but looks like one that means something"""
    # (one that the game's own code asks for has a meaning)
    close = [] if word in among or '"' + word + '"' in CODE else difflib.get_close_matches(word, sorted(among), 1, how)
    if close: problem(where, line, f"{text} '{word}' (is it {close[0]}?)")
for where, its in (("/etc/game.txt", game), ("/etc/rules.txt", rules)):
    for _, f in rows("/etc/limits.txt"):
        v = its.get(f[0], "")
        if v == "": continue
        at = SET_IN[where, f[0]]
        if not re.fullmatch(r"-?\d+", v): problem(*at, f"{f[0]}: '{v}' is not a whole number")
        elif not int(f[1]) <= int(v) <= int(f[2]): problem(*at, f"{f[0]}: {v} is not between {f[1]} and {f[2]}" + (f" ({f[3]})" if len(f) > 3 and f[3] else ""))
    words = {f[0]: f[1].split(",") for _, f in rows("/etc/choices.txt")}
    for k, v in its.items():
        may = words.get(k) or (["on", "off", "1", "0", "yes", "no", "true", "false"] if k.startswith("feature_") else None)
        if may and v.strip() and v.strip().lower() not in [m.lower() for m in may]: problem(*SET_IN[where, k], f"{k}: '{v}' is not one of {', '.join(may)}")
    # a setting that nothing asks for: a slip of the pen, or one that has another name now
    for k in its:
        if f'"{k}"' not in CODE and "{rule:" + k + "}" not in CODE + TABLES + MESSAGES and not k.startswith(("feature_", "place_")) and k not in MOVED:
            unasked(*SET_IN[where, k], "nothing asks for a setting", k, [x for x in set(its) | set(words) | {f[0] for _, f in rows("/etc/limits.txt")} if x != k and f'"{x}"' in CODE])
for n, f in rows("/etc/names.txt"):
    if f[1] not in ("whole", "part", "free"): problem("/etc/names.txt", n, f"{f[0]}: '{f[1]}' is not whole, part or free")
for n, f in rows("/etc/limits.txt"):
    if int(f[1]) > int(f[2]): problem("/etc/limits.txt", n, f"{f[0]}: the least is more than the most")

class Known(dict):
    def __missing__(self, name): return 0       # as in the game: a name nobody gives is 0
def figure(text, **names):
    """what a formula that formula_error found nothing wrong with comes to (random gives its least)"""
    if not re.fullmatch(r"[\w\s.+\-*/(),<>=!]*", text): return 0
    own = {"min": min, "max": max, "abs": abs, "floor": lambda n: n // 1, "sqrt": lambda n: max(n, 0) ** .5, "random": lambda n: 0,
           "clamp": lambda n, low, high: max(low, min(n, high)), "if_": lambda test, a, b: a if test else b}
    try: return int(eval(re.sub(r"\bif\s*\(", "if_(", text.strip()), {"__builtins__": {}}, Known(own | names)))
    except ZeroDivisionError: return 0

# ---- game.txt
for old, new in MOVED.items():
    if old in game: problem("/etc/game.txt", 0, f"{old} is now {new}")
for k in game:
    if k.startswith("feature_") and k[8:] not in FEATURES and k != "feature_tinkers":
        problem("/etc/game.txt", 0, f"unknown feature '{k[8:]}'")
for k in ("tutorial_room", "start_room", "staff_room", "raid_boss"):
    if game.get(k) and not exists_c(game[k]):
        problem("/etc/game.txt", 0, f"{k}: {game[k]} is not a file")
for k in ("raid_rooms", "inn_wares", "caravan_wares"):
    for p in filter(None, game.get(k, "").split(",")):
        if not exists_c(p):
            problem("/etc/game.txt", 0, f"{k}: {p} is not a file")
for k in ("name", "start_room", "seconds_per_hour"):
    if not game.get(k):
        problem("/etc/game.txt", 0, f"{k} is missing")

# ---- classes, peoples, skills
profs = {f[0]: f for _, f in rows("/etc/classes.txt")}
races = {f[0]: f for _, f in rows("/etc/races.txt")}
skills = {f[0]: f for _, f in rows("/etc/skills.txt")}
discs = {f[0] for _, f in rows("/etc/disciplines.txt")}
tags = set()
for f in profs.values():
    tags |= set(filter(None, f[8].split(",")))
for f in skills.values():
    if len(f) > 6:
        tags |= set(filter(None, f[6].split(",")))
for n, f in rows("/etc/skills.txt"):
    if f[1] != "*":
        for c in f[1].split(","):
            if c not in profs: problem("/etc/skills.txt", n, f"{f[0]}: class '{c}' is not in classes.txt")
for n, f in rows("/etc/races.txt"):
    for c in filter(None, f[5].split(",")):
        if c not in profs: problem("/etc/races.txt", n, f"{f[0]}: class '{c}' is not in classes.txt")
    if f[7] and not exists_c(f[7]): problem("/etc/races.txt", n, f"{f[0]}: start room {f[7]} is not a file")
    if f[7] == "" and False: pass
if not any("discipline" in f[8].split(",") for f in profs.values()) and discs:
    pass
if any("discipline" in f[8].split(",") for f in profs.values()) and not discs:
    problem("/etc/disciplines.txt", 0, "a class has the discipline tag but there are no disciplines")
def check_perks(path, n, who, text):
    for part in filter(None, text.split(",")):
        key = part.split("=")[0]
        kind, _, target = key.partition(":")
        if kind not in ("cost", "cooldown", "power", "xp", "amount"):
            problem(path, n, f"{who}: perk kind '{kind}' is unknown"); continue
        if kind == "xp" and target: problem(path, n, f"{who}: xp perks take no target")
        if kind != "xp" and not target: problem(path, n, f"{who}: perk '{key}' needs a skill or tag after the colon")
        if target and target not in skills and target not in tags:
            problem(path, n, f"{who}: '{target}' is neither a skill nor a tag")
for n, f in rows("/etc/classes.txt"): check_perks("/etc/classes.txt", n, f[0], f[10] if len(f) > 10 else "")
for n, f in rows("/etc/races.txt"): check_perks("/etc/races.txt", n, f[0], f[8] if len(f) > 8 else "")
for n, f in rows("/etc/disciplines.txt"): check_perks("/etc/disciplines.txt", n, f[0], f[3])

for n, f in rows("/etc/classes.txt"):
    if int(f[2]) < 1 or int(f[3]) < 0: problem("/etc/classes.txt", n, f"{f[0]}: health has to be 1 or more, and cannot shrink with the level")
    if int(f[4]) < 0 or int(f[5]) < 0: problem("/etc/classes.txt", n, f"{f[0]}: mana cannot be less than 0")

# ---- body: attributes, slots, hands
attributes, slots = [], []
for n, f in rows("/etc/body.txt"):
    if f[0] == "attribute": attributes.append(f[1])
    elif f[0] == "slot": slots.append(f[1])
    elif f[0] == "hands":
        if not f[1].isdigit() or int(f[1]) < 1: problem("/etc/body.txt", n, "hands needs a number from 1")
    else: problem("/etc/body.txt", n, f"'{f[0]}' is not attribute, slot or hands")
if not slots: problem("/etc/body.txt", 0, "no slots")
for key in ("attr_strike_percent", "attr_slip_percent", "attr_regen_percent", "attr_hp_percent", "attr_mana_percent") if attributes else ():
    if key in rules:
        err = formula_error(rules[key], set(attributes) | {"level"})
        if err: problem("/etc/rules.txt", 0, f"{key}: {err}"); rules[key] = ""
for key, names in {"hit_percent": {"level", "t_level"} | set(attributes), "base_damage": {"weapon", "level"} | set(attributes),
                   "armour_damage": {"damage", "armour", "level"}, "xp_needed": {"level", "maxlevel"}, "xp_per_kill": {"level"},
                   "monster_health": {"level"}, "gold_per_kill": {"level"}, "skill_rank_percent": {"rank", "level"}}.items():
    if rules.get(key):
        err = formula_error(rules[key], names)
        if err: problem("/etc/rules.txt", 0, f"{key}: {err}"); rules[key] = ""
# what the formulas come to for a beginner and at the top, with the attributes everyone starts with
whole = lambda key, usual: int(rules[key]) if re.fullmatch(r"-?\d+", rules.get(key, "")) else usual
TOP = max(whole("max_level", 25), 1)
for lv in sorted({1, TOP}):
    everyone = dict({a: whole("attr_base", 10) for a in attributes}, level=lv)
    for key, least in {"attr_hp_percent": 1, "attr_mana_percent": 0, "attr_strike_percent": 1, "monster_health": 1, "xp_per_kill": 0, "gold_per_kill": 0}.items():
        if rules.get(key) and figure(rules[key], **everyone) < least:
            problem("/etc/rules.txt", 0, f"{key}: comes to {figure(rules[key], **everyone)} at level {lv}, and it has to be {least} or more")
if rules.get("xp_needed"):
    steps = [figure(rules["xp_needed"], level=lv, maxlevel=TOP) for lv in range(2, min(TOP, 200) + 1)]
    low = next((i + 2 for i, x in enumerate(steps) if x <= (steps[i - 1] if i else 0)), 0)
    if low: problem("/etc/rules.txt", 0, f"xp_needed: level {low} needs no more than the one before it")
for path in glob.glob(LIB + "/**/*.c", recursive=True):
    for i, line in enumerate(read_text(path).split("\n"), 1):
        m = re.match(r'\s*slot\s*=\s*"([^"]*)"', line)
        if m and m.group(1) not in slots:
            problem(path[len(LIB):], i, f"slot '{m.group(1)}' is not in /etc/body.txt")

# ---- effects
HOOKS = {"avoid", "counter", "consume", "taken", "absorb", "share", "survive", "dealt", "strike_pct", "strike_add", "no_weapon", "armour", "resist",
         "skip", "slow", "no_magic", "hidden", "light", "immune", "tick_hurt", "tick_heal", "none"}
def has_function(table, n, path, fn):
    if path.startswith("/game/"): problem(table, n, f"write {path[5:]}: files under /game go by their name without it"); return
    code = read(own(path + ".c"))
    if code is None: problem(table, n, f"{path} is not a file")
    elif not re.search(r"\b%s\(" % re.escape(fn), code): problem(table, n, f"{path} has no function {fn}")
for n, f in rows("/etc/effect_words.txt"):
    if f[1] not in ("taken", "dealt", "round", "attack", "start", "end", "mark"): problem("/etc/effect_words.txt", n, f"when '{f[1]}' is unknown")
    if f[0] in HOOKS: problem("/etc/effect_words.txt", n, f"'{f[0]}' is built in")
    HOOKS.add(f[0])
    if f[1] != "mark": has_function("/etc/effect_words.txt", n, f[2], f[3])
for n, f in rows("/etc/web.txt"):
    if f[0] not in ("colour", "ansi", "bar", "button", "key", "section", "text"): problem("/etc/web.txt", n, f"kind '{f[0]}' is unknown")
    if f[0] == "bar" and f[1] not in {g[0] for _, g in rows("/etc/pools.txt")} | {"health", "mana"}: problem("/etc/web.txt", n, f"'{f[1]}' is not a pool of pools.txt")
    if f[0] == "button" and len(f) < 4: problem("/etc/web.txt", n, f"button {f[1]} needs a command")
    if f[0] == "section" and f[1] not in ("character", "room", "quick", "chat", "settings"): problem("/etc/web.txt", n, f"section '{f[1]}' is unknown")
kinds = {f[0] for _, f in rows("/etc/item_kinds.txt")}
for n, f in rows("/etc/item_kinds.txt"):
    if not exists_c("/" + f[1].lstrip("/")): problem("/etc/item_kinds.txt", n, f"{f[1]} is not a file")
for n, f in rows("/etc/item_fields.txt"):
    if f[0] not in kinds: problem("/etc/item_fields.txt", n, f"'{f[0]}' is not a kind of item_kinds.txt")
    if f[2] not in ("number", "text", "slot", "damage_type", "item_effect", "resists"): problem("/etc/item_fields.txt", n, f"type '{f[2]}' is unknown")
effects = {}
MSGKEYS = set()       # (key, file, line): message keys named in data files, checked once the messages are read
for n, f in rows("/etc/effects.txt"):
    effects[f[0]] = f[1]
    for clause in f[1].split(";"):
        clause = clause.strip()
        if not clause: continue
        word, _, rest = clause.partition(" ")
        if word not in HOOKS:
            problem("/etc/effects.txt", n, f"{f[0]}: '{word}' is not a hook"); continue
        pieces = [x.strip() for x in rest.split("=>")] if rest else []
        want_formulas = {"avoid": 1, "counter": 2, "taken": 1, "dealt": 1, "strike_pct": 1, "strike_add": 1, "armour": 1, "resist": 1, "tick_hurt": 1, "tick_heal": 1, "share": 1}.get(word, 0)
        for text in pieces[:want_formulas]:
            err = formula_error(text, {"s", "level", "dmg", "strike"})
            if err: problem("/etc/effects.txt", n, f"{f[0]}: {word} '{text}': {err}")
        if word in ("avoid", "counter"):
            msg = pieces[-1] if len(pieces) > want_formulas else ""
            if not msg: problem("/etc/effects.txt", n, f"{f[0]}: {word} needs '=> message_key'")
            else: MSGKEYS.add((msg, "/etc/effects.txt", n))

# ---- the day, the seasons, the weather, the ground
season_names = {f[0] for _, f in rows("/etc/seasons.txt")}
for n, f in rows("/etc/phases.txt"):
    if f[2] not in ("dark", "light"): problem("/etc/phases.txt", n, f"{f[0]}: is dark or light")
    if f[3] != "-": MSGKEYS.add((f[3], "/etc/phases.txt", n))
for n, f in rows("/etc/weather.txt"):
    for key in (f[6], f[7]):
        if key: MSGKEYS.add((key, "/etc/weather.txt", n))
    for s in filter(None, f[2].split(",")):
        if s.split("=")[0] not in season_names: problem("/etc/weather.txt", n, f"{f[0]}: '{s}' is not a season")
for n, f in rows("/map/ground.txt"):
    if f[1] not in ("yes", "no"): problem("/map/ground.txt", n, f"{f[0]}: walk is yes or no")
    if f[6]: MSGKEYS.add((f[6], "/map/ground.txt", n))

for n, f in rows("/etc/world_events.txt"):
    for key in (f[6], f[7]):
        if key: MSGKEYS.add((key, "/etc/world_events.txt", n))
    if f[3] in ("boss", "call"):
        for p in filter(None, [f[4]] + f[5].split(",")):
            if not exists_c(p): problem("/etc/world_events.txt", n, f"{f[0]}: {p} is not a file")
    elif not f[4].isdigit(): problem("/etc/world_events.txt", n, f"{f[0]}: value is a percent, such as 150")

# ---- skill effects
# step : (number of plain words, or "f" for a formula after N words). A formula may use these names:
POOLS = [f[0] for _, f in rows("/etc/pools.txt") if f[0] not in ("health", "mana")]
SKILL_NAMES = {"level", "hp", "max_hp", "mana", "max_mana", "strike", "hidden", "t_hp", "t_max_hp", "t_level"} | set(POOLS) | {"max_" + p for p in POOLS}
STEPS = {"pool": "f1", "hit": 3, "dmg": "f0", "hits": "f1", "splash": "f1", "afflict": 4, "give": "f2", "self": "f2", "buff": 4, "buffdiv": 4, "restore": 2, "heal": "f0",
         "cleanse": 0, "calm": 0, "taunt": 0, "disarm": 0, "revive": 0, "flee": 0, "unfight": 0, "recall": 0, "scan": 0, "helped": 1, "note": 1,
         "msg": "t", "msgself": "t", "tell": "t", "telloth": "t"}
TARGETS = {"foe", "area", "ally", "other", "self", "party", "fallen"}
NEEDS = {"shield", "weapon", "exits", "hurt", "fresh", "unseen", "hidden"}
NPC = {"never", "hurt", "no", "foe_no", "shield", "weapon", "foe_weapon", "foe_hurt", "foe_caster"}
WORDS = {"target": set(), "step": set(), "need": set(), "npc": set()}     # the words a table adds
for n, f in rows("/etc/skill_words.txt"):
    if f[0] not in WORDS: problem("/etc/skill_words.txt", n, f"kind '{f[0]}' is not target, step, need or npc"); continue
    WORDS[f[0]].add(f[1])
    has_function("/etc/skill_words.txt", n, f[2], f[3])
for n, f in rows("/etc/behaviours.txt"):
    if f[0] not in ("state", "condition"): problem("/etc/behaviours.txt", n, f"kind '{f[0]}' is not state or condition")
    has_function("/etc/behaviours.txt", n, f[2], f[3])
for n, f in rows("/etc/blow.txt"):
    f = f + ["", ""]
    if f[1]: has_function("/etc/blow.txt", n, f[1], f[2])
    elif f[0] not in ("avoid", "slip", "guard", "asleep", "armour", "resist", "taken", "adjust", "least", "absorb"): problem("/etc/blow.txt", n, f"step '{f[0]}' is unknown and names no object")
TARGETS |= WORDS["target"]; NEEDS |= WORDS["need"]; NPC |= WORDS["npc"]
effect_names = set(effects)
formula_names = SKILL_NAMES | set(attributes) | {f"me_{e}" for e in effect_names} | {f"t_{e}" for e in effect_names}
effect_rows = rows("/etc/skill_effects.txt")
item_effect_rows = rows("/etc/item_effects.txt")
for where, n, f in [("/etc/skill_effects.txt", n, f) for n, f in effect_rows] + [("/etc/item_effects.txt", n, f) for n, f in item_effect_rows]:
    name, target, steps = f[0], f[1], f[2]
    needs = [x.strip() for x in f[3].split(";") if x.strip()] if len(f) > 3 else []
    npc = [x.strip() for x in f[4].split(";") if x.strip()] if len(f) > 4 else []
    if where == "/etc/skill_effects.txt" and name not in skills: problem(where, n, f"{name} is not a skill in skills.txt")
    base = target.split(":")[0]
    if base not in TARGETS or (":" in target and (base != "area" or not target.split(":")[1].isdigit())):
        problem(where, n, f"{name}: target '{target}' is unknown")
    for need in needs:
        word = need.split(":")[0]
        if word not in NEEDS: problem(where, n, f"{name}: need '{need}' is unknown")
        if word == "hurt" and not need.partition(":")[2].isdigit(): problem(where, n, f"{name}: 'hurt' needs a percent: hurt:30")
    for cond in npc:
        word, _, what = cond.partition(":")
        if word not in NPC: problem(where, n, f"{name}: npc condition '{cond}' is unknown")
        if word in ("no", "foe_no") and what not in effect_names: problem(where, n, f"{name}: '{cond}': '{what}' is not an effect")
    for step in steps.split(";"):
        w = step.split()
        if not w or w[0] in WORDS["step"]: continue
        if w[0] not in STEPS:
            problem(where, n, f"{name}: step '{w[0]}' is unknown"); continue
        kind = STEPS[w[0]]
        if kind == "t": continue
        words = len(w) - 1
        if isinstance(kind, str):
            lead = int(kind[1:])
            if words <= lead: problem(where, n, f"{name}: '{step.strip()}' needs a formula")
            else:
                err = formula_error(" ".join(w[1 + lead:]), formula_names)
                if err: problem(where, n, f"{name}: '{step.strip()}': {err}")
        elif words < kind and not (w[0] == "hit" and words >= 3):
            problem(where, n, f"{name}: '{step.strip()}' needs {kind} words")
        if w[0] in ("afflict", "buff", "buffdiv", "give", "self") and len(w) > 1 and w[1] not in effect_names:
            problem(where, n, f"{name}: '{w[1]}' is not an effect of effects.txt")
        if w[0] == "note" and len(w) > 1: MSGKEYS.add((w[1], where, n))
        if w[0] == "hit" and len(w) > 5 and w[5] not in effect_names:
            problem(where, n, f"{name}: '{w[5]}' is not an effect")
# ---- resource pools, and what skills cost
for n, f in rows("/etc/skills.txt"):
    price = f[3].split()
    if not price or not price[0].isdigit() or len(price) > 2 or (len(price) == 2 and price[1] not in POOLS + ["mana"]):
        problem("/etc/skills.txt", n, f"{f[0]}: cost '{f[3]}' is not a number, or a number and a pool of pools.txt")
for n, f in rows("/etc/pools.txt"):
    f = f + [""] * 9
    if f[3] not in ("full", "empty"): problem("/etc/pools.txt", n, f"{f[0]}: start is full or empty")
    for text, names in ((f[4], {"level", "base"}), (f[5], {"level", "max", "fighting"}), (f[6], {"level", "max", "damage"}), (f[7], {"level", "max", "damage"})):
        if text:
            err = formula_error(text, names | set(attributes))
            if err: problem("/etc/pools.txt", n, f"{f[0]}: '{text}': {err}")
    for c in filter(None, f[8].split(",")):
        if c not in profs: problem("/etc/pools.txt", n, f"{f[0]}: class '{c}' is not in classes.txt")
have_effect = {f[0] for _, f in effect_rows}
for name in skills:
    if name not in have_effect: problem("/etc/skill_effects.txt", 0, f"skill {name} has no row (every skill needs one)")

# ---- resistances and damage types
for n, f in rows("/etc/damage_types.txt"):
    if len(f) > 2 and f[2] not in ("", "armour"): problem("/etc/damage_types.txt", n, f"{f[0]}: '{f[2]}' is not armour (or empty)")
    for s in f[1].split(","):
        if s and s not in skills: near("/etc/damage_types.txt", n, f"{f[0]}: there is no skill", s, set(skills), 0.85)

# ---- factions, recipes, achievements
NUMBER = lambda x: bool(re.fullmatch(r"-?\d+", x))
professions = {f[0] for _, f in table_of("crafting", "professions.txt")}
groups = {f[1] for _, f in table_of("factions", "factions.txt") if f[0] == "group"}
for n, f in table_of("factions", "factions.txt"):
    if f[0] not in ("group", "kind"): problem("/systems/factions/factions.txt", n, f"row type '{f[0]}' is not group or kind")
    if f[0] == "kind":
        for g in f[2::2]:
            if g not in groups: problem("/systems/factions/factions.txt", n, f"group '{g}' is not defined")
        for change in f[3::2]:
            if not NUMBER(change): problem("/systems/factions/factions.txt", n, f"the change '{change}' is not a whole number")
        if len(f) % 2: problem("/systems/factions/factions.txt", n, f"group '{f[-1]}' has no change behind it")
for n, f in table_of("factions", "ranks.txt"):
    if len(f) > 3 and f[3] not in ("yes", "no", ""): problem("/systems/factions/ranks.txt", n, f"'{f[3]}' is not yes (or empty)")
sf = rules.get("shop_faction", "none")
if sf != "none" and "/systems/factions" in SYSTEMS and sf not in groups: problem("/etc/rules.txt", 0, f"shop_faction '{sf}' is not a group in factions.txt")
for n, f in table_of("crafting", "recipes.txt"):
    if not exists_c(f[5]): problem("/systems/crafting/recipes.txt", n, f"{f[0]} makes {f[5]}, which is not a file")
    if len(f) > 6 and f[6] and f[6] not in professions: problem("/systems/crafting/recipes.txt", n, f"{f[0]}: '{f[6]}' is not a profession of professions.txt")
for n, f in table_of("crafting", "professions.txt"):
    levels = f[2].split(",") if f[2] else []
    if not all(map(NUMBER, levels)) or [int(x) for x in levels] != sorted({int(x) for x in levels}): problem("/systems/crafting/professions.txt", n, f"{f[0]}: '{f[2]}' is not a list of whole numbers that go up")
    for how in f[4].split(",") if len(f) > 4 and f[4] else []:
        if how.split(":")[0] not in ("gather", "craft") and f'"{how}"' not in CODE: problem("/systems/crafting/professions.txt", n, f"{f[0]}: '{how}' is not gather, gather:<material> or craft")
for n, f in table_of("vanity", "vanity.txt"):
    if f[0] not in ("title", "colour"): problem("/systems/vanity/vanity.txt", n, f"'{f[0]}' is not title or colour")
    elif f[0] == "title" and not (NUMBER(f[2]) and int(f[2]) >= 0): problem("/systems/vanity/vanity.txt", n, f"{f[1]}: the price '{f[2]}' is not a whole number")

# (a word_like_this is the key of a message; other words are shown as they are)
for system, file, col in (("crafting", "professions.txt", 1), ("factions", "ranks.txt", 0), ("pets", "kinds.txt", 1)):
    for n, f in table_of(system, file): MSGKEYS.update((x, f"/systems/{system}/{file}", n) for x in f[col].split(",") if re.fullmatch(r"[a-z0-9]+(_[a-z0-9]+)+", x))
for n, f in table_of("crafting", "recipes.txt"):
    if '"' + f[4] + '"' not in CODE: unasked("/systems/crafting/recipes.txt", n, f"{f[0]}: no room is a", f[4], {g[4] for _, g in table_of("crafting", "recipes.txt") if '"' + g[4] + '"' in CODE})
    for x in re.findall(r"([^,=]+)=", f[2]):
        if '"' + x + '"' not in CODE: notes.append(f"{n.file}:{n}: {f[0]}: nothing in the game is a '{x}'")

# ---- directions, and small words with a meaning
ways = {f[0] for _, f in rows("/etc/directions.txt")}
for n, f in rows("/etc/directions.txt"):
    if f[1] not in ways: problem("/etc/directions.txt", n, f"{f[0]}: its opposite '{f[1]}' is not a direction")
for file, col, sep, means in (("/etc/skills.txt", 6, ",", {"magic", "healing"}), ("/etc/classes.txt", 8, ",", {"caster", "discipline", "potion_bonus"}), ("/etc/weather.txt", 3, ",", {"hides"})):
    for n, f in rows(file):
        for word in f[col].split(sep) if len(f) > col else []: near(file, n, f"{f[0]}: nothing looks at", word, means)
for n, f in rows("/etc/item_fields.txt"):
    f = f + [""] * (6 - len(f))
    if f[2] == "number":
        for what, value in (("start", f[3]), ("least", f[4]), ("most", f[5])):
            if not NUMBER(value) and not (what == "most" and value == "hands"): problem("/etc/item_fields.txt", n, f"{f[0]} {f[1]}: the {what} '{value}' is not a whole number")
if game.get("language", "en") not in ["en", ""] + [os.path.basename(d) for g in ("", "/game") for d in glob.glob(LIB + g + "/lang/*")]:
    problem("/etc/game.txt", 0, f"language: there is no folder /lang/{game['language']}")

# ---- commands
TYPED = {}
LAST = {}
for n, f in rows("/etc/commands.txt"):
    LAST[f[0]] = (n, f)
for n, f in LAST.values():
    f = f + [""] * (7 - len(f))
    name, words, handler, fn, args, feature, after = f[:7]
    for w in ((words or name).split(",") if words != "-" else []):
        if w in TYPED: problem("/etc/commands.txt", n, f"'{w}' already means {TYPED[w]}")
        TYPED[w] = name
    if after not in ("", "settle", "staff"): problem("/etc/commands.txt", n, f"{name}: '{after}' is not settle or staff (or empty)")
    if feature and feature not in FEATURES: problem("/etc/commands.txt", n, f"feature '{feature}' is unknown")
    if handler == "object": continue
    if handler == "self":
        code = "".join(read(p + x[len(LIB):-2] + ".c") or "" for p in ("", "/game") for x in [LIB + "/obj/player.c", LIB + "/std/skills.c", LIB + "/std/wizard.c"] + glob.glob(LIB + "/std/player/*.c"))
    else:
        if not exists_c(handler): problem("/etc/commands.txt", n, f"{handler} is not a file"); continue
        code = (read(own(handler + ".c")) or "") + ((read(handler + ".c") or "") if own(handler + ".c") != handler + ".c" else "")
        if not re.fullmatch(r"[wvaslh]+", args): problem("/etc/commands.txt", n, f"arguments '{args}' may only use w v a s l h")
    fn = fn.replace("*", name)
    if not re.search(r"^\S[^\n(]*\b%s\(" % re.escape(fn), code, re.M):
        problem("/etc/commands.txt", n, f"{handler} has no function {fn}")

# ---- help
# a page of the core that explains a system's command would still be there when the system is not
SYSTEM_COMMANDS = {l.split("|")[0]: d[9:] for d in SYSTEMS for l in (read(d + "/commands.txt") or "").split("\n") if "|" in l and l[0] not in "#-"}
for path in sorted(glob.glob(LIB + "/help/*.txt")):
    for n, line in enumerate(read_text(path).split("\n"), 1):
        for c in re.findall(r"\{cmd:(\w+)\}", line):
            if c in SYSTEM_COMMANDS: problem("/help/" + os.path.basename(path), n, f"explains '{c}', a command of the system {SYSTEM_COMMANDS[c]}: that belongs in its own help folder")
for n, f in rows("/etc/help_topics.txt"):
    for t in f[1].split(","):
        if t != "classes" and not any(os.path.isfile(LIB + own(f"{d}/help/{t}.txt")) for d in [""] + SYSTEMS):   # "classes" is made from classes.txt
            problem("/etc/help_topics.txt", n, f"topic file help/{t}.txt is missing")

# ---- colours and messages
STYLE_WORDS = {"bold", "italic", "underline", "red", "green", "yellow", "blue", "magenta", "cyan", "white", "grey"}
colours = {}
for n, f in rows("/etc/colours.txt"):
    if not f[1].split() or any(w not in STYLE_WORDS for w in f[1].split()):
        problem("/etc/colours.txt", n, f"'{f[1]}' is not a style (words: {' '.join(sorted(STYLE_WORDS))})")
    colours[f[0]] = f[1]
def style_ok(name):
    return name in colours or (name.split() and all(w in STYLE_WORDS for w in name.split()))

for n, f in rows("/etc/channels.txt"):
    if not style_ok(f[2]): problem("/etc/channels.txt", n, f"{f[0]}: '{f[2]}' is not a colour of colours.txt, nor words of a style")
CSS = set("""aliceblue antiquewhite aqua aquamarine azure beige bisque black blanchedalmond blue blueviolet brown burlywood cadetblue chartreuse chocolate coral
cornflowerblue cornsilk crimson cyan darkblue darkcyan darkgoldenrod darkgray darkgreen darkgrey darkkhaki darkmagenta darkolivegreen darkorange darkorchid darkred
darksalmon darkseagreen darkslateblue darkslategray darkslategrey darkturquoise darkviolet deeppink deepskyblue dimgray dimgrey dodgerblue firebrick floralwhite
forestgreen fuchsia gainsboro ghostwhite gold goldenrod gray green greenyellow grey honeydew hotpink indianred indigo ivory khaki lavender lavenderblush lawngreen
lemonchiffon lightblue lightcoral lightcyan lightgoldenrodyellow lightgray lightgreen lightgrey lightpink lightsalmon lightseagreen lightskyblue lightslategray
lightslategrey lightsteelblue lightyellow lime limegreen linen magenta maroon mediumaquamarine mediumblue mediumorchid mediumpurple mediumseagreen mediumslateblue
mediumspringgreen mediumturquoise mediumvioletred midnightblue mintcream mistyrose moccasin navajowhite navy oldlace olive olivedrab orange orangered orchid
palegoldenrod palegreen paleturquoise palevioletred papayawhip peachpuff peru pink plum powderblue purple rebeccapurple red rosybrown royalblue saddlebrown salmon
sandybrown seagreen seashell sienna silver skyblue slateblue slategray slategrey snow springgreen steelblue tan teal thistle tomato transparent turquoise violet
wheat white whitesmoke yellow yellowgreen currentcolor""".split())
for n, f in rows("/etc/web.txt"):
    colour = f[2] if f[0] in ("colour", "ansi") else f[3] if f[0] == "bar" and len(f) > 3 else ""
    if colour and colour.lower() not in CSS and not re.fullmatch(r"#([0-9a-fA-F]{3,4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})|[a-z-]+\(.*\)", colour): problem("/etc/web.txt", n, f"{f[1]}: '{colour}' is not a colour of CSS")
    if f[0] == "ansi" and not (f[1].isdigit() and int(f[1]) < 16): problem("/etc/web.txt", n, f"ansi: '{f[1]}' is not a number from 0 to 15")
    if f[0] == "colour": near("/etc/web.txt", n, "the page has no colour", f[1], {"bg", "panel", "line", "text", "dim", "ok", "warn", "down", "button", "target"}, 0.6)
    # (a room or a thing may have a command of its own)
    known = set(LAST) | set(TYPED) | set(skills) | ways | {s[0] for _, s in rows("/etc/socials.txt")} | {d[2] for _, d in rows("/etc/directions.txt") if len(d) > 2} | set(re.findall(r'add_action\([^;]*?,\s*"([^"]+)"', CODE))
    if f[0] == "button" and len(f) > 3 and f[3].split(" ")[0] not in known and (f[3][:1].isalnum() or f[3][:1] not in known): unasked(n.file, n, f"button {f[1]}: there is no command", f[3].split(" ")[0], known)
    if f[0] == "button" and len(f) > 4 and f[4] and f[4] not in FEATURES: problem("/etc/web.txt", n, f"button {f[1]}: feature '{f[4]}' is unknown")

LANGS = sorted({os.path.basename(d) for g in ("", "/game") for d in glob.glob(LIB + g + "/lang/*") if os.path.isdir(d)})
messages = {}      # key : the highest %n it uses
translated = [(f"/lang/{code}/messages.txt", n, f) for code in LANGS for n, f in rows(f"/lang/{code}/messages.txt")]
for where, n, f in [("/etc/messages.txt", n, f) for n, f in rows("/etc/messages.txt")] + translated:
    key, text = f[0], f[1]
    top = 0
    for m in re.finditer(r"%(\d+)", text):
        top = max(top, int(m.group(1)))
    for m in re.finditer(r"\{\$(\d+)\}", text):
        top = max(top, int(m.group(1)))
    depth = 0
    if re.search(r"\{%\d+[|?][^{}]*\{", text): problem(where, n, f"{key}: in a choice ({{%1|one|many}}) there is no place for other braces; make two messages of it")
    for m in re.finditer(r"\{([^{}]*)\}", text):
        inside = m.group(1)
        if inside == "/":
            depth -= 1
            if depth < 0: problem(where, n, f"{key}: {{/}} closes nothing"); depth = 0
        elif inside.startswith("cmd:") or re.fullmatch(r"place:[a-z_]+", inside):
            if inside[:6] == "place:" and "place_" + inside[6:] not in game: problem(where, n, f"{key}: there is no place_{inside[6:]} in game.txt")
        elif inside.startswith("rule:"):
            if inside[5:] not in rules: problem(where, n, f"{key}: there is no rule '{inside[5:]}' in rules.txt")
        elif inside in ("coin", "Coin") or re.fullmatch(r"\$\d+", inside):
            pass
        elif inside.startswith("%"):
            c = re.fullmatch(r"%(\d+)([|?])(.*)", inside)
            if not c or len(c.group(3).split("|")) != 2:
                problem(where, n, f"{key}: '{{{inside}}}' is not a choice: {{%1|one|many}} or {{%1?yes|no}}")
            else:
                top = max(top, int(c.group(1)))
        elif style_ok(inside):
            if depth >= 1: problem(where, n, f"{key}: colours do not nest ('{{{inside}}}' inside another)")
            depth += 1
        else:
            problem(where, n, f"{key}: '{{{inside}}}' is not a colour of colours.txt, nor a style")
    if depth > 0:
        problem(where, n, f"{key}: a colour is not closed with {{/}}")
    if where == "/etc/messages.txt": messages[key] = top
    elif key not in messages: problem(where, n, f"'{key}' is not a message of messages.txt (any more)")
    elif top > messages[key]: problem(where, n, f"'{key}' uses %{top}, but the message has only {messages[key]} part(s)")
defined = set(messages)
# a message of this game's own that nothing says: misspelled, or the starter has given it another name
starters = {f[0] for p in ["/etc/messages.txt"] + [d + "/messages.txt" for d in SYSTEMS] if read(p) is not None for _, f in _rows(p, "/etc/messages.txt")}
for p in ["/game/etc/messages.txt"] + ["/game" + d + "/messages.txt" for d in SYSTEMS]:
    for n, f in _rows(p, "/etc/messages.txt") if read(p) is not None else []:
        if f[0] not in starters and not re.search(r"\b" + re.escape(f[0]) + r"\b", CODE + TABLES): unasked(p, n, "nothing says a message", f[0], starters)
for key, where, line in sorted(MSGKEYS):
    if key not in defined: problem(where, line, f"message key '{key}' is not in messages.txt")

# ---- a command named in text is written {cmd:look}, so that it follows commands.txt
def names_command(where, line, text):
    for m in re.finditer(r"\{cmd:([^}]*)\}", text):
        if m.group(1) not in LAST and m.group(1) not in HELPED: problem(where, line, f"'{m.group(0)}' is not a command of commands.txt")
    for m in re.finditer(r"(?<![A-Za-z>}\\])'([a-z]+)(?=[ '])(?=[^'\n]*')", text):
        if m.group(1) in LAST: problem(where, line, f"names the command '{m.group(1)}': write '{{cmd:{m.group(1)}}}, so that it follows a rename")
# a command a game has taken out may still be named; one that never was is a slip of the pen
HELPED = {f[0] for _, f in rows("/etc/help_commands.txt")} | {w for f in glob.glob(ROOT + "/lib/etc/commands.txt") + glob.glob(ROOT + "/lib/systems/*/commands.txt") for w in re.findall(r"(?m)^([a-z]+)\|", read_text(f))}
for n, f in rows("/etc/messages.txt"):
    if not f[0].startswith("login_"): names_command("/etc/messages.txt", n, f"{f[1]}")
for n, f in rows("/etc/subcommands.txt"):
    if len(f[0].split(" ")) != 2 or f[0].split(" ")[0] not in LAST: problem("/etc/subcommands.txt", n, f"'{f[0]}' is not a command and the word after it")
for code in LANGS:
    for n, f in rows(f"/lang/{code}/commands.txt"):
        if f[0].split(" ")[0] not in LAST and f[0] not in {d[0] for _, d in rows("/etc/directions.txt")} | set(skills): problem(f"/lang/{code}/commands.txt", n, f"'{f[0]}' is not a command, a direction or a skill")
TOKENS = set("hHmMpPxXlgarntwfTNskW%")
for n, f in rows("/etc/score.txt") + [(n, ["prompt", f[1]]) for n, f in rows("/etc/messages.txt") if f[0] == "prompt_default"]:
    for t in re.findall(r"%(\{[a-z_]+\}|.)", f[1]):
        if len(t) == 1 and t not in TOKENS: problem("/etc/score.txt", n, f"{f[0]}: '%{t}' means nothing (see the head of the file)")
for n, f in rows("/etc/help_commands.txt"): names_command("/etc/help_commands.txt", n, f[3])
for path in glob.glob(LIB + "/help/*.txt") + glob.glob(LIB + "/systems/*/help/*.txt") + glob.glob(LIB + "/game/**/help/*.txt", recursive=True):
    for i, line in enumerate(read_text(path).split("\n"), 1):
        names_command(path[len(LIB):], i, line)
        for m in re.finditer(r"\{(?:on|off):([^}]*)\}", line):
            for f in m.group(1).split(","):
                if f.strip() not in FEATURES: problem(path[len(LIB):], i, f"there is no switch 'feature_{f.strip()}' in game.txt")
        for m in re.finditer(r"\{rule:([^}]*)\}", line):
            if m.group(1) not in rules: problem(path[len(LIB):], i, f"there is no rule '{m.group(1)}' in rules.txt")

def split_args(text):
    """the top-level pieces of an argument list, ignoring commas inside brackets and strings"""
    out, depth, cur, q, i = [], 0, "", None, 0
    while i < len(text):
        ch = text[i]
        if q:
            cur += ch
            if ch == "\\": cur += text[i + 1]; i += 1
            elif ch == q: q = None
        elif ch in "\"'":
            q = ch; cur += ch
        elif ch in "([{": depth += 1; cur += ch
        elif ch in ")]}": depth -= 1; cur += ch
        elif ch == "," and depth == 0: out.append(cur); cur = ""
        else: cur += ch
        i += 1
    if cur.strip(): out.append(cur)
    return out

def balanced(text, start):
    """the text between the bracket at `start` and its match"""
    depth, q, i = 0, None, start
    while i < len(text):
        ch = text[i]
        if q:
            if ch == "\\": i += 1
            elif ch == q: q = None
        elif ch in "\"'": q = ch
        elif ch == "(": depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0: return text[start + 1:i]
        i += 1
    return None

uses = 0
for dp, _, fs in os.walk(LIB):
    for fn in fs:
        if not fn.endswith(".c"): continue
        where = os.path.relpath(dp + "/" + fn, LIB)
        src = read_text(dp + "/" + fn)
        for m in re.finditer(r'message_d"->(text_for|text|later|say|send_room|send_tinted|send)\(', src):
            inner = balanced(src, m.end() - 1)
            if inner is None: continue
            parts = split_args(inner)
            at = 0 if m.group(1) in ("text", "later", "say") else 1
            if len(parts) <= at + 1: continue
            keypart = parts[at].split("?", 1)[1] if "?" in parts[at] else parts[at]      # a condition before ? is not a key
            keys = re.findall(r'"(\w+)"', keypart)
            arr = parts[at + 1].strip()
            count = None
            if arr.startswith("({") and arr.endswith("})"):
                count = len(split_args(arr[2:-2]))
            line = src[:m.start()].count("\n") + 1
            for k in keys:
                uses += 1
                if k not in defined:
                    # a key built in code ("staff_burst_" + type + "_self") is checked by its start and end only when it is spelled out
                    if re.search(r'"%s"\s*\+' % re.escape(k), parts[at]) or re.search(r'\+\s*"%s"' % re.escape(k), parts[at]):
                        continue
                    problem(where, line, f"message key '{k}' is not in messages.txt")
                elif count is not None and messages[k] > count:
                    problem(where, line, f"message '{k}' uses %{messages[k]} but the call gives {count} part(s)")

# ---- the maps: the main one and each folder under /map
MAPS = ["/map/"] + sorted({"/map/" + os.path.basename(d) + "/" for g in ("", "/game") for d in glob.glob(LIB + g + "/map/*") if os.path.isdir(d)})
for base in MAPS if HAS_MAP else []:
    def there(name): return read(own(base + name)) is not None
    def shared(name): return rows((base if there(name) else "/map/") + name)
    terrain = [l for l in (read(own(base + "terrain.txt")) or "").split("\n") if l]
    zonemap = [l for l in (read(own(base + "zonemap.txt")) or "").split("\n") if l]
    if not terrain:
        if base != "/map/": problem(base + "terrain.txt", 0, "is missing")
        continue
    grounds = {f[0] for _, f in shared("ground.txt")}
    kinds = {f[0] for _, f in shared("place_kinds.txt")}
    for ch in sorted({c for l in terrain for c in l} - grounds):
        problem(base + "terrain.txt", 0, f"letter '{ch}' is not in ground.txt")
    if len({len(l) for l in terrain}) > 1: problem(base + "terrain.txt", 0, "rows are not all the same length")
    if (zonemap or base == "/map/") and (len(zonemap) != len(terrain) or any(len(a) != len(b) for a, b in zip(zonemap, terrain))):
        problem(base + "zonemap.txt", 0, "is not the same size as terrain.txt")
    zones = {f[0] for _, f in shared("zones.txt")}
    creatures = {f[0] for _, f in shared("fauna.txt")}
    for n, f in shared("zones.txt"):
        for who in f[6].split(","):
            if who and who not in creatures: problem(base + "zones.txt", n, f"{f[1]}: '{who}' is not a creature of fauna.txt")
        if int(f[2]) > int(f[3]): problem(base + "zones.txt", n, f"{f[1]}: its lowest level is more than its highest")
    for n, f in shared("ground.txt"):
        if f[1] not in ("yes", "no"): problem(base + "ground.txt", n, f"'{f[1]}' is not yes or no")
        if len(f[3]) != 1: problem(base + "ground.txt", n, f"'{f[3]}': the map draws a square with one sign")
        for word in f[5].split(","): near(base + "ground.txt", n, "nothing looks at", word, {"road", "nocamp", "crowded"})
    for n, f in shared("place_kinds.txt"):
        if f[2] not in ("yes", "no"): problem(base + "place_kinds.txt", n, f"'{f[2]}' is not yes or no")
        if len(f[1]) != 1: problem(base + "place_kinds.txt", n, f"'{f[1]}': the map draws a square with one sign")
    if base == "/map/":
        for n, f in table_of("caravans", "caravans.txt"):
            at = re.fullmatch(r"(\d+)_(\d+)", f[2])
            if not at or int(at[2]) >= len(terrain) or int(at[1]) >= len(terrain[0]): problem("/systems/caravans/caravans.txt", n, f"{f[0]}: '{f[2]}' is not a square of the map (x_y)")
    for l in zonemap:
        for ch in set(l) - zones - {" ", "."}:
            problem(base + "zonemap.txt", 0, f"zone letter '{ch}' is not in zones.txt"); break
    for name, kind in (("places.csv", "place"), ("entries.txt", "entry"), ("ships.txt", "ship")):
        path = base + name
        for n, f in rows(path) if there(name) else []:
            x, y = (int(f[1]), int(f[2])) if path.endswith("csv") else (int(f[0]), int(f[1]))
            if not (0 <= y < len(terrain) and 0 <= x < len(terrain[0])): problem(path, n, f"{kind} at {x},{y} is off the map")
            if path.endswith("csv"):
                if f[3] not in kinds: problem(path, n, f"kind '{f[3]}' is not in place_kinds.txt")
            elif not exists_c(f[2]) and not f[2].startswith("/world/"): problem(path, n, f"room {f[2]} is not a file")

# ---- what has another name now
def first(table, col=0, only=None, system=None):
    data = table_of(system, table) if system else rows("/etc/" + table)
    return {f[col] for _, f in data if len(f) > col and (only is None or f[0] == only)}
IDS = {"class": lambda: first("classes.txt"), "race": lambda: first("races.txt"), "skill": lambda: set(skills), "discipline": lambda: first("disciplines.txt"),
       "attribute": lambda: first("body.txt", 1, "attribute"), "pool": lambda: first("pools.txt"), "faction": lambda: first("factions.txt", 1, "group", "factions"),
       "achievement": lambda: first("achievements.txt", system="achievements"), "profession": lambda: first("professions.txt", system="crafting"),
       "title": lambda: first("vanity.txt", 1, "title", "vanity") | first("achievements.txt", 4, system="achievements"), "colour": lambda: first("vanity.txt", 1, "colour", "vanity"), "pet": lambda: first("kinds.txt", system="pets"),
       "quest": lambda: set(re.findall(r'set_id\("([^"]+)"\)', CODE))}
renamed = rows("/etc/renamed.txt")
for n, f in renamed:
    kind, old, new = f[:3]
    if kind == "file":
        there = os.path.isdir(LIB + new) if new.endswith("/") else exists_c(new)
        if old.endswith("/") != new.endswith("/"): problem("/etc/renamed.txt", n, f"'{old}' and '{new}': a folder has a / at its end, and then both have one"); continue
        if not old.startswith("/") or old.endswith(".c") or new.endswith(".c"): problem("/etc/renamed.txt", n, f"'{old}' and '{new}' are paths from the top (/area/...), without .c"); continue
    elif kind in IDS: there = new in IDS[kind]()
    else: problem("/etc/renamed.txt", n, f"'{kind}' is not one of file, {', '.join(IDS)}"); continue
    if not there and not any(g[0] == kind and (g[1] == new or kind == "file" and g[1].endswith("/") and new.startswith(g[1])) for _, g in renamed):
        problem("/etc/renamed.txt", n, f"{kind} '{new}' is not there")

# ---- what rooms, things, monsters and quests name in their code: a slip there is found by nobody until a player meets it
def bare(text): return re.sub(r"(?m)(^|\s)//.*", "", re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), text, flags=re.S))
WRITTEN = {p[len(LIB):].replace(os.sep, "/"): bare(read_text(p)) for p in SOURCES}
ALL = "\n".join(WRITTEN.values())
ASKED = set(re.findall(r'query_prop\(\s*"(\w+)"', ALL))
CLASSES, TYPES = {f[0] for _, f in rows("/etc/classes.txt")}, {f[0] for _, f in rows("/etc/damage_types.txt")}
KINDS = {f[0] for _, f in table_of("quests", "steps.txt")}
QUESTS = set(re.findall(r'set_id\(\s*"([^"]+)"', ALL))
FUNCTIONS = set(re.findall(r"(?m)^[ \t]*(?:(?:private|varargs|static|nomask|public|protected)\s+)*(?:void|int|string|object|mapping|mixed|float|status|closure)\s*\*?\s*(\w+)\s*\(", ALL))
ELSEWHERE = "\n".join(t for p, t in WRITTEN.items() if "/quest/" not in p) + "\n".join('"' + x + '"' for _, f in rows("/map/fauna.txt") for x in f)
# the events and questions there are: those that event_d.c tells of, and any that code sends or calls itself
EVENTS = set(re.findall(r"\b((?:on|may|adjust)_\w+)", read(own("/daemon/event_d.c")) or "")) | {"on_" + x for x in re.findall(r'emit\(\s*"(\w+)"', ALL)} | {f"{a}_{x}" for a, x in re.findall(r'->(may|adjust)\(\s*"(\w+)"', ALL)} | {x for x in re.findall(r'"(?:(?:on|may|adjust)_\w+)"|->(?:on|may|adjust)_\w+', ALL) for x in [x.strip('"->')]}
STATES = {"idle", "sleep", "guard", "patrol", "flee"} | {f[1] for _, f in rows("/etc/behaviours.txt") if f[0] == "state"} | set(re.findall(r"\b(?:enter|do|leave)_(\w+)\s*\([^()]*\)\s*\{", ALL))
WHENS = {"hurt", "rested", "enemy", "calm", "player_near", "alone"} | {f[0] for _, f in rows("/etc/phases.txt")} | {f[1] for _, f in rows("/etc/behaviours.txt") if f[0] == "condition"} | set(re.findall(r"\bcond_(\w+)\s*\(", ALL))
EFFECTS = {f[0] for _, f in rows("/etc/item_effects.txt")}
for path, code in WRITTEN.items():
    def each(pattern):
        for m in re.finditer(pattern, code): yield code.count("\n", 0, m.start(m.lastindex or 0)) + 1, m
    for n, m in each(r'"(/(?:area|room|std|obj|daemon|systems|game)/[\w/.-]*\w)"(?!\s*\+)'):
        if re.search(r"\b(?:set_long|set_short|write|say|add_talk|add_topic)\([^;]*$", code[:m.start()][-300:]): continue       # words, not a file
        there = [LIB + g + m[1] + x for g in ("", "/game") for x in ("", ".c", ".h", ".txt")]
        if not any(map(os.path.exists, there)) and "/built" not in m[1] and not path.startswith("/test/") and not (m[1].startswith("/game/") and m[1].endswith(".txt")): problem(path, n, f"{m[1]} is not a file")
    for n, m in each(r'set_prop\(\s*"(\w*[a-z])"'):
        if m[1] not in ASKED and path.startswith(("/area/", "/room/", "/game/")): unasked(path, n, "nothing asks for a property", m[1], ASKED)
    for n, m in each(r'\btrain\(\s*"(\w+)"'):
        if m[1] not in CLASSES: problem(path, n, f"train: '{m[1]}' is not a class of classes.txt")
    for n, m in each(r'set_(?:resist|damage_type)\(\s*"(\w+)"'):
        if m[1] not in TYPES: problem(path, n, f"'{m[1]}' is not a kind of damage of damage_types.txt")
    for n, m in each(r'->(?:tune|price|price_pm)\(\s*"(\w+)"'):
        if m[1] not in rules and path != "/obj/rules.c": unasked(path, n, "rules.txt has no setting", m[1], rules)
    for n, m in each(r'(?:call_out|add_action)\(\s*"(\w+)"'):
        if m[1] not in FUNCTIONS: problem(path, n, f"there is no function {m[1]}()")
    for n, m in each(r'"/daemon/system_d"->ask\(\s*"(\w+)"\s*,\s*"(\w+)"'):
        its = [t for p, t in WRITTEN.items() if "/systems/" in p and p.endswith("/" + m[1] + ".c")]
        if its and not re.search(r"(?m)^[^\s/][^\n(;]*\b%s\(" % m[2], "\n".join(its)): problem(path, n, f"{m[1]} has no function {m[2]}()")
    if path.startswith(("/area/", "/room/", "/game/")):
        for n, m in each(r"(?m)^[ \t]*(?:\w+[ \t]+)+\*?((?:on|may|adjust)_\w+)\s*\([^()]*\)\s*\{"):
            if m[1] in EVENTS or len(re.findall(r"\b%s\b" % m[1], code)) > 1: continue
            if m[1].startswith("may_") and "on_" + m[1][4:] in EVENTS: notes.append(f"{path}:{n}: nobody is asked {m[1]}; there is only on_{m[1][4:]}, when it has happened")
            else: unasked(path, n, "nothing calls a function", m[1], EVENTS)
    for n, m in each(r'\b(?:set_use|add_topic|add_choice)\(([^;]*(?:"[^"]*"[^;"]*)*)\);'):
        for x in re.findall(r'(?:"|;\s*)@(\w+)', m[1]):
            if x not in FUNCTIONS: problem(path, n, f"there is no function {x}()")
    for n, m in each(r'\bset_use\(\s*"[^"]*"\s*,\s*"(\w+)"'):
        if m[1] not in EFFECTS: problem(path, n, f"'{m[1]}' is not in item_effects.txt")
    for n, m in each(r'\bset_state\(\s*"(\w+)"\s*\)'):
        if m[1] not in STATES: unasked(path, n, "a monster does nothing in a state", m[1], STATES)
    for n, m in each(r'\badd_transition\(\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"'):
        for x in m[1], m[2]:
            if x != "*" and x not in STATES: unasked(path, n, "a monster does nothing in a state", x, STATES)
        if m[3] not in WHENS: problem(path, n, f"add_transition: '{m[3]}' is not a condition")
    for n, m in each(r'\bset_aggro\(\s*"(\w+)"'):
        if m[1] not in ("threat", "first", "weakest", "random", "off", "default"): problem(path, n, f"set_aggro: '{m[1]}' is not threat, first, weakest, random or off")
    for n, m in each(r'\bset_mod\(\s*"(\w+)"\s*,'):
        if m[1] not in ("level", "hp", "damage", "xp", "gold"): problem(path, n, f"set_mod: '{m[1]}' is not level, hp, damage, xp or gold")
    # (a room that gets its ways from elsewhere too is left alone)
    if re.search(r'\binherit\s+"/?std/', code) and not re.search(r'\bexits\b|add_exit\(\s*[^"\s]', code):
        out = set(re.findall(r'\badd_exit\(\s*"([^"]+)"', code))
        for n, m in each(r'(?<!->)\b(?:add_door|hide_exit)\(\s*"([^"]+)"'):
            if out and m[1] not in out: problem(path, n, f"there is no way '{m[1]}' here for a door or to hide")
    if "/systems/quests" not in SYSTEMS or path.startswith("/systems/quests/"): continue
    for n, m in each(r'"quest_d"\s*,\s*"\w+"\s*,\s*\(\{\s*\w+(?:\(\))?\s*,\s*"([^"]+)"|\bset_(?:after|quest)\(\s*"([^"+]+)"'):
        if (m[1] or m[2]) not in QUESTS: problem(path, n, f"there is no quest '{m[1] or m[2]}'")
    for n, m in each(r"offers\(\)\s*\{\s*return\s*\(\{([^{}]*)\}\)"):
        for x in re.findall(r'"([^"]+)"', m[1]):
            if x not in QUESTS: problem(path, n, f"there is no quest '{x}'")
    for n, m in each(r"add_step\(\s*\(\[(.*?)\]\)\s*\)"):
        step = dict(re.findall(r'"(\w+)"\s*:\s*("[^"]*"|\w+)', m[1]))
        kind, target = step.get("type", "").strip('"'), step.get("target", "")
        for word in step:
            if word not in ("text", "type", "target", "need") and f'["{word}"]' not in ALL: problem(path, n, f"a step has no '{word}' (it has text, type, target and need)")
        if '"text"' not in m[1] or '"type"' not in m[1]: problem(path, n, "a step needs a text and a type")
        elif step["type"].startswith('"') and kind not in KINDS: problem(path, n, f"'{kind}' is not a type of steps.txt, so this step can never be done")
        elif target.startswith('"') and kind == "skill" and target.strip('"') not in skills: problem(path, n, f"there is no skill {target}")
        elif target.startswith('"') and kind not in ("skill", "level", "manual"):
            for x in target.strip('"').split(":" if kind == "deliver" else "\0"):
                if x and x[0] != "/" and '"' + x + '"' not in ELSEWHERE: problem(path, n, f"nothing in the game is a '{x}', so this step can never be done")

# ---- files of the game's own layer that nothing reads: a name that is misspelled leaves out everything in the file
if os.path.isdir(LIB + "/game"):
    def tables(folder): return {os.path.basename(p) for p in schema if p.startswith(folder)}
    def unread(folder, among):
        for p in sorted(glob.glob(LIB + folder + "*")):
            name = os.path.basename(p)
            # code and pages are found by others; what an editor leaves behind does no harm
            if not os.path.isfile(p) or name in among or name.endswith((".c", ".h", ".md", "~", ".bak", ".orig", ".swp", ".tmp", ".old")): continue
            stem = {x.rsplit(".", 1)[0]: x for x in among}
            close = [x for x in among if x.lower() == name.lower() or x == name + ".txt" or name == x + ".txt"] or [stem[x] for x in difflib.get_close_matches(name.rsplit(".", 1)[0], sorted(stem), 1, 0.75)]
            home = [os.path.dirname(x) for x in schema if os.path.basename(x) == name]
            if close: problem(folder + name, 0, f"nothing reads a file '{name}' (is it {close[0]}?)")
            elif home: problem(folder + name, 0, f"nothing reads it here: it belongs in /game{home[0]}/")
            else: notes.append(f"{folder}{name}: nothing reads a file '{name}'")
    PLAIN = {"schema.txt", "game.txt", "rules.txt"} | set(re.findall(r"/etc/([\w-]+\.(?:txt|csv))\"", CODE))
    unread("/game/etc/", tables("/etc/") | PLAIN)
    for base in MAPS: unread("/game" + base, tables("/map/") | {"terrain.txt", "zonemap.txt", "terrain_text.txt"})
    for d in SYSTEMS:
        mine = LIB + "/game" + d
        unread("/game" + d + "/", tables("/etc/") | tables(d + "/") | PLAIN | {"system.txt"} | {x for x in re.findall(r"([\w-]+\.(?:txt|csv))\"", CODE) if not any(os.path.basename(p) == x for p in schema)})
        if os.path.isdir(mine) and not os.path.isdir(LIB + d) and not glob.glob(mine + "/*.c") and not os.path.isfile(mine + "/system.txt"):
            unasked("/game" + d + "/", 0, "there is no system", d[9:], {x[9:] for x in SYSTEMS if x != d})
    for p in sorted(glob.glob(LIB + "/game/*")):
        its = {"etc", "help", "lang", "map", "std", "systems", "web", "area", "daemon", "obj", "room"}
        near("/game/" + os.path.basename(p), 0, "nothing reads", os.path.basename(p), its, 0.6)

# ---- files that an editor saved in another way: the game reads them, but letters may be wrong, and other tools stumble
for path in glob.glob(LIB + "/**/*", recursive=True):
    if path.endswith((".c", ".txt", ".csv", ".h")) and os.path.isfile(path) and not path.startswith(LIB + "/data/") and not is_utf8(path):
        problem(path[len(LIB):].replace(os.sep, "/"), 0, "is not saved as UTF-8: open it in your editor and save it as UTF-8")

# ---- a word that two commands answer to
words = {}
for n, f in rows("/etc/commands.txt"):
    for x in (f[1] or f[0]).split(",") if f[1] != "-" else []:
        if x in words: problem("/etc/commands.txt", n, f"the word '{x}' is typed for {words[x]} and for {f[0]}")
        words[x] = f[0]
# (a direction, a skill or a social that is typed like a command never gets its turn)
TYPED_BY = {x: f[0] for n, f in rows("/etc/directions.txt") for x in [f[0]] + f[2:3] if x}
for n, f in rows("/etc/skills.txt"):
    if f[0] in words: problem("/etc/skills.txt", n, f"the skill '{f[0]}' can never be used: that word is the command '{words[f[0]]}'")
    elif f[0] in TYPED_BY: problem("/etc/skills.txt", n, f"the skill '{f[0]}' can never be used: that word is a direction")

finish()
print(f"data files ok: {len(schema)} tables, {len(defined)} messages, {uses} uses in code checked")
