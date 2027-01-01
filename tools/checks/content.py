"""What rooms, things, monsters and quests name in their code: a slip there is found by nobody until a player meets it."""
import os, re

from .files import *
from .formulas import formula_error

def bare(text):
    """code without its comments, line for line"""
    return re.sub(r"(?m)(^|\s)//.*", "", re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), text, flags=re.S))
WRITTEN = {p[len(LIB):].replace(os.sep, "/"): bare(read_text(p)) for p in SOURCES}
ALL = "\n".join(WRITTEN.values())
ASKED = set(re.findall(r'query_prop\(\s*"(\w+)"', ALL))
KINDS_OF_DAMAGE = first("damage_types.txt")
STEPS = first("steps.txt", system="quests")
QUESTS = set(re.findall(r'set_id\(\s*"([^"]+)"', ALL))
TYPE = r"(?:void|int|string|object|mapping|mixed|float|status|closure)"
FUNCTIONS = set(re.findall(r"(?m)^[ \t]*(?:(?:private|varargs|static|nomask|public|protected)\s+)*" + TYPE + r"\s*\*?\s*(\w+)\s*\(", ALL))
ELSEWHERE = "\n".join(t for p, t in WRITTEN.items() if "/quest/" not in p) + "\n".join('"' + x + '"' for _, f in rows("/map/fauna.txt") for x in f)
# the events and questions there are: those that event_d.c tells of, and any that code sends or calls itself
EVENTS = (set(re.findall(r"\b((?:on|may|adjust)_\w+)", read(own("/daemon/event_d.c")) or ""))
          | {"on_" + x for x in re.findall(r'emit\(\s*"(\w+)"', ALL)}
          | {f"{a}_{x}" for a, x in re.findall(r'->(may|adjust)\(\s*"(\w+)"', ALL)}
          | {x.strip('"->') for x in re.findall(r'"(?:on|may|adjust)_\w+"|->(?:on|may|adjust)_\w+', ALL)})
STATES = {"idle", "sleep", "guard", "patrol", "flee"} | first("behaviours.txt", 1, "state")\
         | set(re.findall(r"\b(?:enter|do|leave)_(\w+)\s*\([^()]*\)\s*\{", ALL))
WHENS = {"hurt", "rested", "enemy", "calm", "player_near", "alone"} | first("phases.txt")\
         | first("behaviours.txt", 1, "condition") | set(re.findall(r"\bcond_(\w+)\s*\(", ALL))
ITEM_EFFECTS = first("item_effects.txt")
STYLES = first("tactics.txt")
NUMBERS = first("behaviours.txt", 1, "number")
MOVES = first("behaviours.txt", 1, "move") | set(re.findall(r"\bint move_(\w+)\s*\(", ALL))
TAGS = {t for _, f in rows("/etc/classes.txt") for t in f[8].split(",") if t}
NEVER = {f[0] for _, f in rows("/etc/skill_effects.txt") if len(f) > 4 and "never" in f[4].split(";")}


def each(code, pattern):
    """(line, match) wherever it is in the code"""
    for m in re.finditer(pattern, code): yield code.count("\n", 0, m.start(m.lastindex or 0)) + 1, m


def tactic(at, when, move, score):
    """one thing that a monster may do (a row of tactics.txt, or add_tactic in its code)"""
    word, *w = move.split() or [""]
    # a game with other skills, effects or classes does without the starter's moves that need them
    missing = note if place(at)[0] == "/etc/tactics.txt" else problem
    if when not in ("fight", "sight", "gone"): problem(at, f"'{when}' is not fight, sight or gone")
    if word not in MOVES: problem(at, f"there is no move '{word}' (behaviours.txt has them, or a function move_{word})")
    err = formula_error(score, NUMBERS)
    if err: problem(at, f"{move}: {err}")
    if word == "effect":
        if len(w) != 5: problem(at, f"'{move}' needs: effect WHO WHAT ROUNDS STRENGTH MESSAGE"); return
        if w[1] not in effects: missing(at, f"'{w[1]}' is not an effect of effects.txt")
        if not w[2].isdigit(): problem(at, f"{move}: '{w[2]}' is not a number of rounds")
        if not w[3].isdigit() and w[3] not in NUMBERS: problem(at, f"{move}: the strength '{w[3]}' is not a number, nor one of behaviours.txt")
        if w[4] != "-": message_keys.add((w[4], at))
    elif word == "use":
        if not w or w[0] not in skills: missing(at, f"'{move}': there is no such skill")
        elif w[0] in NEVER: problem(at, f"{move}: skill_effects.txt says that no monster uses it (never)")
    elif word == "say": message_keys.add((w[0] if w else "", at))
    elif word == "target" and (not w or w[0] != "weakest" and w[0] not in TAGS): missing(at, f"'{move}': target weakest, or a tag of classes.txt")
    if word in ("effect", "use") and (w + ["foe", "foe"])[0 if word == "effect" else 1] not in ("foe", "self", "friend"): problem(at, f"{move}: on whom? foe, self or friend")


def tactics():
    """the styles of tactics.txt"""
    for n, f in rows("/etc/tactics.txt"):
        tactic(n, *f[1:4])
        if f[0] in ("off", "default") or "," in f[0] or " " in f[0]: problem(n, f"'{f[0]}' cannot be the name of a style")


def check():
    for path, code in WRITTEN.items():
        paths(path, code)
        names(path, code)
        if path.startswith(("/area/", "/room/", "/game/")): events(path, code)
        monsters(path, code)
        doors(path, code)
        if "/systems/quests" in SYSTEMS and not path.startswith("/systems/quests/"): quests(path, code)


def paths(path, code):
    """files"""
    for n, m in each(code, r'"(/(?:area|room|std|obj|daemon|systems|game)/[\w/.-]*\w)"(?!\s*\+)'):
        # (words that a player reads, what is built in the game, a table that a game may have)
        if re.search(r"\b(?:set_long|set_short|write|say|add_talk|add_topic)\([^;]*$", code[:m.start()][-300:]): continue
        if "/built" in m[1] or path.startswith("/test/") or m[1].startswith("/game/") and m[1].endswith(".txt"): continue
        if not any(os.path.exists(LIB + g + m[1] + x) for g in ("", "/game") for x in ("", ".c", ".h", ".txt")): problem((path, n), f"{m[1]} is not a file")


def names(path, code):
    """functions, properties, settings, classes, kinds of damage, effects"""
    for n, m in each(code, r'(?:call_out|add_action)\(\s*"(\w+)"'):
        if m[1] not in FUNCTIONS: problem((path, n), f"there is no function {m[1]}()")
    for n, m in each(code, r'\b(?:set_use|add_topic|add_choice)\(([^;]*(?:"[^"]*"[^;"]*)*)\);'):
        for x in re.findall(r'(?:"|;\s*)@(\w+)', m[1]):
            if x not in FUNCTIONS: problem((path, n), f"there is no function {x}()")
    for n, m in each(code, r'"/daemon/system_d"->ask\(\s*"(\w+)"\s*,\s*"(\w+)"'):
        its = "\n".join(t for p, t in WRITTEN.items() if "/systems/" in p and p.endswith("/" + m[1] + ".c"))
        if its and not re.search(r"(?m)^[^\s/][^\n(;]*\b%s\(" % m[2], its): problem((path, n), f"{m[1]} has no function {m[2]}()")
    for n, m in each(code, r'set_prop\(\s*"(\w*[a-z])"'):
        if m[1] not in ASKED and path.startswith(("/area/", "/room/", "/game/")): unasked((path, n), "nothing asks for a property", m[1], ASKED)
    for n, m in each(code, r'->(?:tune|price|price_pm)\(\s*"(\w+)"'):
        if m[1] not in rules and path != "/obj/rules.c": unasked((path, n), "rules.txt has no setting", m[1], rules)
    for n, m in each(code, r'\btrain\(\s*"(\w+)"'):
        if m[1] not in classes: problem((path, n), f"train: '{m[1]}' is not a class of classes.txt")
    for n, m in each(code, r'set_(?:resist|damage_type)\(\s*"(\w+)"'):
        if m[1] not in KINDS_OF_DAMAGE: problem((path, n), f"'{m[1]}' is not a kind of damage of damage_types.txt")
    for n, m in each(code, r'\bset_use\(\s*"[^"]*"\s*,\s*"(\w+)"'):
        if m[1] not in ITEM_EFFECTS: problem((path, n), f"'{m[1]}' is not in item_effects.txt")


def events(path, code):
    """functions for events, and questions before them"""
    for n, m in each(code, r"(?m)^[ \t]*(?:\w+[ \t]+)+\*?((?:on|may|adjust)_\w+)\s*\([^()]*\)\s*\{"):
        if m[1] in EVENTS or len(re.findall(r"\b%s\b" % m[1], code)) > 1: continue
        event = "on_" + m[1][4:]
        if m[1].startswith("may_") and event in EVENTS: note((path, n), f"nobody is asked {m[1]}; there is only {event}, when it has happened")
        else: unasked((path, n), "nothing calls a function", m[1], EVENTS)


def monsters(path, code):
    """what a monster does, and how strong it is"""
    for n, m in each(code, r'\bset_state\(\s*"(\w+)"\s*\)'):
        if m[1] not in STATES: unasked((path, n), "a monster does nothing in a state", m[1], STATES)
    for n, m in each(code, r'\badd_transition\(\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"'):
        for x in m[1], m[2]:
            if x != "*" and x not in STATES: unasked((path, n), "a monster does nothing in a state", x, STATES)
        if m[3] not in WHENS: problem((path, n), f"add_transition: '{m[3]}' is not a condition")
    for n, m in each(code, r'\bset_aggro\(\s*"(\w+)"'):
        if m[1] not in ("threat", "first", "weakest", "random", "off", "default"): problem((path, n), f"set_aggro: '{m[1]}' is not threat, first, weakest, random or off")
    for n, m in each(code, r'\bset_tactics\(\s*"([^"]*)"\s*\)'):
        for x in filter(None, (x.strip() for x in m[1].split(","))):
            if x not in STYLES and x != "off": unasked((path, n), "tactics.txt has no style", x, STYLES)
    for n, m in each(code, r'\badd_tactic\(\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"'): tactic((path, n), m[1], m[2], m[3])
    for n, m in each(code, r'\bset_mod\(\s*"(\w+)"\s*,'):
        if m[1] not in ("level", "hp", "damage", "xp", "gold"): problem((path, n), f"set_mod: '{m[1]}' is not level, hp, damage, xp or gold")


def doors(path, code):
    """a door or a hidden way needs an exit (a room that gets its exits from elsewhere too is left alone)"""
    if not re.search(r'\binherit\s+"/?std/', code) or re.search(r'\bexits\b|add_exit\(\s*[^"\s]', code): return
    out = set(re.findall(r'\badd_exit\(\s*"([^"]+)"', code))
    for n, m in each(code, r'(?<!->)\b(?:add_door|hide_exit)\(\s*"([^"]+)"'):
        if out and m[1] not in out: problem((path, n), f"there is no way '{m[1]}' here for a door or to hide")


def quests(path, code):
    """quests that are named, and their steps"""
    for n, m in each(code, r'"quest_d"\s*,\s*"\w+"\s*,\s*\(\{\s*\w+(?:\(\))?\s*,\s*"([^"]+)"|\bset_(?:after|quest)\(\s*"([^"+]+)"'):
        if (m[1] or m[2]) not in QUESTS: problem((path, n), f"there is no quest '{m[1] or m[2]}'")
    for n, m in each(code, r"offers\(\)\s*\{\s*return\s*\(\{([^{}]*)\}\)"):
        for x in re.findall(r'"([^"]+)"', m[1]):
            if x not in QUESTS: problem((path, n), f"there is no quest '{x}'")
    for n, m in each(code, r"add_step\(\s*\(\[(.*?)\]\)\s*\)"): step((path, n), m[1])


def step(at, text):
    """one step of a quest: ([ "text": ..., "type": ..., "target": ... ])"""
    its = dict(re.findall(r'"(\w+)"\s*:\s*("[^"]*"|\w+)', text))
    for word in its:
        if word not in ("text", "type", "target", "need") and f'["{word}"]' not in ALL: problem(at, f"a step has no '{word}' (it has text, type, target and need)")
    if '"text"' not in text or '"type"' not in text: problem(at, "a step needs a text and a type"); return
    kind, target = its["type"].strip('"'), its.get("target", "")
    if its["type"].startswith('"') and kind not in STEPS: problem(at, f"'{kind}' is not a type of steps.txt, so this step can never be done"); return
    if not target.startswith('"') or kind in ("level", "manual"): return
    if kind == "skill":
        if target.strip('"') not in skills: problem(at, f"there is no skill {target}")
        return
    for x in target.strip('"').split(":") if kind == "deliver" else [target.strip('"')]:
        if x and x[0] != "/" and f'"{x}"' not in ELSEWHERE: problem(at, f"nothing in the game is a '{x}', so this step can never be done")
