"""The files of the game that is checked: tables as the game sees them (the starter's, what the systems add and the game's own changes in /game,
laid over each other), its settings, its code, and the list of what is wrong with them.

A check imports everything here and says problem(at, text), where at is the row of a table, a (file, line), or a file as a whole. What the
checks need is read once, when this is imported."""
import difflib, glob, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from textfile import read_text

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIB = sys.argv[1] if len(sys.argv) > 1 else ROOT + "/lib"   # a path to another lib can be given

# ---- what is wrong
problems, notes = [], []
SET_IN = {}             # (game.txt or rules.txt, setting): the file and the line that count
message_keys = set()    # (key, row): message keys named in tables, looked up once all tables are read


class Line(int):
    """the number of a line that knows which file it is in: a table is laid together from several"""
    file = None


def place(at):
    """(file, line) of a row, of a (file, line) or of a file as a whole"""
    if isinstance(at, Line): return at.file, int(at)
    if isinstance(at, tuple): return at
    return own(at) if at.startswith("/map/") else at, 0


def say(at, text):
    file, line = place(at)
    return f"{file}{':' + str(line) if line else ''}: {text}"


def problem(at, text):
    # a setting is named first in what is wrong with it: where is it written?
    if isinstance(at, str): at = SET_IN.get((at, re.match(r"\w*", text)[0]), at)
    problems.append(say(at, text))


def note(at, text):
    notes.append(say(at, text))


def unasked(at, text, word, among):
    """something of this game that nothing uses: a mistake when it looks like a name there is, else a remark (of a system that was taken out, say)"""
    close = difflib.get_close_matches(word, sorted(among), 1, 0.75)
    if close: problem(at, f"{text} '{word}' (is it {close[0]}?)")
    else: note(at, f"{text} '{word}'")


def near(at, text, word, among, how=0.75):
    """a word that may be anything, but looks like one that means something"""
    # (one that the game's own code asks for has a meaning)
    close = [] if word in among or in_code(word) else difflib.get_close_matches(word, sorted(among), 1, how)
    if close: problem(at, f"{text} '{word}' (is it {close[0]}?)")


def in_code(word):
    """is it written in the game's code, or the engine's, as a word of its own?"""
    return f'"{word}"' in CODE


# ---- reading
SYSTEMS = sorted({"/systems/" + os.path.basename(d) for g in ("", "/game") for d in glob.glob(LIB + g + "/systems/*") if os.path.isdir(d)})
_tables = {}


def own(path):
    """the game's own version of a file (/game/...), if it has one"""
    return "/game" + path if os.path.isfile(LIB + "/game" + path) else path


def read(path):
    try:
        return read_text(LIB + path)
    except OSError:
        return None


def rows(path):
    """(line number, fields) for each data row of a table: what the systems add, the starter's file, and the game's changes in
    /game, laid over each other as /daemon/data_d does it."""
    if path not in _tables:
        if path.startswith("/lang/"):       # a translation: laid out like the file it translates; it may be in two places, or nowhere
            shape = "/lang/" + path.split("/")[-1]
            _tables[path] = [r for p in (path, "/game" + path) if path != shape and read(p) is not None for r in read_rows(p, shape)]
            return _tables[path]
        if path.startswith("/map/") and not HAS_MAP:
            return []
        if path.startswith("/map/"):       # another map's files (/map/<name>/) are laid out like the main map's
            _tables[path] = read_rows(own(path), "/map/" + path.split("/")[-1])
            return _tables[path]
        out = []
        if path.startswith("/etc/"):
            for d in SYSTEMS:
                its = read_rows(d + path[4:], path) if read(d + path[4:]) is not None else []
                out += lay(its, "/game" + d + path[4:], path) if read("/game" + d + path[4:]) is not None else its
        if read(path) is not None or read("/game" + path) is None:
            out = lay(out, path, path)
        if read("/game" + path) is not None:
            out = lay(out, "/game" + path, path)
        _tables[path] = out
    return _tables[path]


def lay(base, path, as_path):
    """a file laid over rows that are there already: "-key" takes one away, "!replace" all of them"""
    more, count = read_rows(path, as_path), schema[as_path][3] if as_path in schema else 1
    extra = [l for l in (read(path) or "").split("\n") if l.startswith("-") and l[1:2] != "|" or l == "!replace"]
    if extra and extra[0] == "!replace":
        return more
    key = lambda f: "|".join(f[:count])
    at = {key(f): (n, f) for n, f in base}
    for l in extra:
        if l[1:] not in at: problem(path, f"'{l}' takes away a row that is not there")
        at.pop(l[1:], None)
    for n, f in more:
        at[key(f)] = (n, f)
    return list(at.values())


def read_rows(path, as_path):
    """the rows of one file, laid out like the table as_path; those that are not are told of"""
    rule = schema.get(as_path)
    text = read(path)
    if rule is None:
        problem(path, "has no row in /etc/schema.txt")
        return []
    if text is None:
        problem(path, "cannot be read")
        return []
    sep, low, types = rule[:3]
    out = []
    for n, line in enumerate(text.split("\n"), 1):
        if line == "" or line[0] in "#-" and line[1:2] != sep or line == "!replace":
            continue
        f = line.split(sep)
        if types.endswith("r") and len(f) >= len(types):
            f = f[:len(types) - 1] + [sep.join(f[len(types) - 1:])]
        if len(f) < low:
            # trailing empty fields may be missing from the end of a line only if the row has the minimum without them
            problem((path, n), f"has {len(f)} fields, needs at least {low}")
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
            problem((path, n), bad)
            continue
        at = Line(n)
        at.file = own(path) if path.startswith("/map/") else path
        out.append((at, f))
    return out


def read_schema():
    """table : (separator, fewest fields, types, how many fields are the key)"""
    out = {}
    for path in [p + d + "/schema.txt" for d in SYSTEMS for p in ("", "/game")] + ["/etc/schema.txt", "/game/etc/schema.txt"]:
        for line in (read(path) or "").split("\n"):
            f = line.split("|")
            if line and line[0] != "#" and len(f) >= 4:
                out[f[0]] = ("\t" if f[1] == "tab" else "|", int(f[2]), f[3], int(f[4]) if len(f) > 4 else 1)
    return out


schema = read_schema()


def table_of(system, name):
    """the rows of a system's own data file, or none when the game does not have the system"""
    return rows(f"/systems/{system}/{name}") if "/systems/" + system in SYSTEMS else []


def exists_c(path):
    return os.path.isfile(LIB + own(path + ".c"))


def settings(path):
    """game.txt or rules.txt, with what the systems add and the game changes"""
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
    problem("/map/terrain.txt", "is not there; a game without a map has feature_map|off in game.txt")
    HAS_MAP = False

game = settings("/etc/game.txt")
rules = settings("/etc/rules.txt")


# ---- code and words, to look things up in
SOURCES = [p for p in glob.glob(LIB + "/**/*.c", recursive=True) if not p.startswith((LIB + "/data/", LIB + "/wizards/"))]
CODE = "\n".join(read_text(p) for p in SOURCES + glob.glob(ROOT + "/src/**/*.rs", recursive=True))
TABLES = "\n".join(read_text(p) for p in glob.glob(LIB + "/**/*.txt", recursive=True)
                   if os.path.basename(p) != "messages.txt" and not p.startswith((LIB + "/data/", LIB + "/lang/", LIB + "/game/lang/")))
MESSAGES = "\n".join(read_text(p) for p in glob.glob(LIB + "/**/messages.txt", recursive=True) if not p.startswith(LIB + "/data/"))


# ---- which parts this game has
def said_in(path, pattern, usual):
    """what a file of the starter says about itself. A game's own copy of an older one may not say it yet."""
    found = re.search(pattern, read(own(path)) or "")
    if not found: problem(own(path), "is older than this starter: take over what is new in the starter's own (after an update it is in update-review)")
    return found[1] if found else usual


# the switches of the core: the list in config_d.c
CORE_SWITCHES = set(re.findall(r'"(\w+)"', said_in("/daemon/config_d.c", r"member\(\(\{(.*?)\}\), name\)", ""))) or {"map"}
# and the systems, those of the starter too when this game took them out
FEATURES = CORE_SWITCHES | {d[9:] for d in SYSTEMS} | {"bank", "housing", "clans", "vanity", "trade", "mail", "auction", "ascend", "smith",
                                                       "factions", "achievements", "crafting", "caravans", "quests", "pets"}


def is_on(name):
    if name == "map" and not HAS_MAP or game.get("feature_" + name, "on") in ("off", "0", "no", "false"): return False
    return "/systems/" + name in SYSTEMS or name in CORE_SWITCHES


# ---- names that many checks need
def first(table, col=0, only=None, system=None):
    """the names in one column of a table"""
    data = table_of(system, table) if system else rows("/etc/" + table)
    return {f[col] for _, f in data if len(f) > col and (only is None or f[0] == only)}


def is_number(text):
    return bool(re.fullmatch(r"-?\d+", text))


for _path in schema:       # (reading a table is what checks its rows)
    rows(_path)

classes, skills, effects = first("classes.txt"), first("skills.txt"), first("effects.txt")
attributes = [f[1] for _, f in rows("/etc/body.txt") if f[0] == "attribute"]
slots = [f[1] for _, f in rows("/etc/body.txt") if f[0] == "slot"]
pools = [f[0] for _, f in rows("/etc/pools.txt") if f[0] not in ("health", "mana")]
ways = first("directions.txt")
commands = {f[0]: (n, f + [""] * (7 - len(f))) for n, f in rows("/etc/commands.txt")}
typed = {word for _, f in commands.values() if f[1] != "-" for word in (f[1] or f[0]).split(",")}
MAPS = ["/map/"] + sorted({"/map/" + os.path.basename(d) + "/" for g in ("", "/game") for d in glob.glob(LIB + g + "/map/*") if os.path.isdir(d)})
LANGS = sorted({os.path.basename(d) for g in ("", "/game") for d in glob.glob(LIB + g + "/lang/*") if os.path.isdir(d)})
