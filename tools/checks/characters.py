"""Classes, peoples, skills, bodies, effects and damage."""
import glob, re

from .files import *
from .formulas import formula_error

# ---- the words that the engine of skills and effects knows by itself; tables may add to them
HOOKS = {"avoid", "counter", "consume", "taken", "absorb", "share", "survive", "dealt", "strike_pct", "strike_add", "no_weapon", "armour", "resist",
         "skip", "slow", "no_magic", "hidden", "light", "immune", "hold", "tick_hurt", "tick_heal", "none"}
FORMULAS_OF = {"avoid": 1, "counter": 2, "taken": 1, "dealt": 1, "strike_pct": 1, "strike_add": 1, "armour": 1, "resist": 1, "hold": 1,
               "tick_hurt": 1, "tick_heal": 1, "share": 1}
OWN_NAMES = {"level", "hp", "max_hp", "mana", "max_mana", "strike", "hidden", "t_hp", "t_max_hp", "t_level"}
# step : how many plain words come after it; "f1": one, and then a formula; "t": any text
STEPS = {"pool": "f1", "hit": 3, "dmg": "f0", "hits": "f1", "splash": "f1", "afflict": 4, "give": "f2", "self": "f2", "buff": 4, "buffdiv": 4,
         "restore": 2, "heal": "f0", "cleanse": 0, "calm": 0, "taunt": 0, "disarm": 0, "revive": 0, "flee": 0, "unfight": 0, "recall": 0, "scan": 0,
         "helped": 1, "note": 1, "msg": "t", "msgself": "t", "tell": "t", "telloth": "t"}
TARGETS = {"foe", "area", "ally", "other", "self", "party", "fallen"}
NEEDS = {"shield", "weapon", "exits", "hurt", "fresh", "unseen", "hidden"}
NPC = {"never", "hurt", "no", "foe_no", "shield", "weapon", "foe_weapon", "foe_hurt", "foe_caster"}


def check_perks(n, who, text, tags):
    """cost:fireball=-20,cooldown:magic=10: what a class, a people or a discipline does better or worse"""
    for part in filter(None, text.split(",")):
        key = part.split("=")[0]
        kind, _, target = key.partition(":")
        if kind not in ("cost", "cooldown", "power", "xp", "amount"):
            problem(n, f"{who}: perk kind '{kind}' is unknown"); continue
        if kind == "xp" and target: problem(n, f"{who}: xp perks take no target")
        if kind != "xp" and not target: problem(n, f"{who}: perk '{key}' needs a skill or tag after the colon")
        if target and target not in skills and target not in tags:
            problem(n, f"{who}: '{target}' is neither a skill nor a tag")


def people():
    """classes, peoples and disciplines"""
    class_tags = {tag for _, f in rows("/etc/classes.txt") for tag in f[8].split(",") if tag}
    tags = class_tags | {tag for _, f in rows("/etc/skills.txt") if len(f) > 6 for tag in f[6].split(",") if tag}
    for n, f in rows("/etc/skills.txt"):
        if f[1] != "*":
            for c in f[1].split(","):
                if c not in classes: problem(n, f"{f[0]}: class '{c}' is not in classes.txt")
    for n, f in rows("/etc/races.txt"):
        for c in filter(None, f[5].split(",")):
            if c not in classes: problem(n, f"{f[0]}: class '{c}' is not in classes.txt")
        if f[7] and not exists_c(f[7]): problem(n, f"{f[0]}: start room {f[7]} is not a file")
    if "discipline" in class_tags and not rows("/etc/disciplines.txt"):
        problem("/etc/disciplines.txt", "a class has the discipline tag but there are no disciplines")
    for n, f in rows("/etc/classes.txt"): check_perks(n, f[0], f[10] if len(f) > 10 else "", tags)
    for n, f in rows("/etc/races.txt"): check_perks(n, f[0], f[8] if len(f) > 8 else "", tags)
    for n, f in rows("/etc/disciplines.txt"): check_perks(n, f[0], f[3], tags)

    for n, f in rows("/etc/classes.txt"):
        if int(f[2]) < 1 or int(f[3]) < 0: problem(n, f"{f[0]}: health has to be 1 or more, and cannot shrink with the level")
        if int(f[4]) < 0 or int(f[5]) < 0: problem(n, f"{f[0]}: mana cannot be less than 0")


def body():
    """attributes, slots, hands"""
    for n, f in rows("/etc/body.txt"):
        if f[0] == "hands" and (not f[1].isdigit() or int(f[1]) < 1): problem(n, "hands needs a number from 1")
        if f[0] not in ("attribute", "slot", "hands"): problem(n, f"'{f[0]}' is not attribute, slot or hands")
    if not slots: problem("/etc/body.txt", "no slots")
    for path in glob.glob(LIB + "/**/*.c", recursive=True):
        for i, line in enumerate(read_text(path).split("\n"), 1):
            m = re.match(r'\s*slot\s*=\s*"([^"]*)"', line)
            if m and m.group(1) not in slots:
                problem((path[len(LIB):], i), f"slot '{m.group(1)}' is not in /etc/body.txt")


def has_function(n, path, fn):
    """a table names a function: is it there?"""
    if path.startswith("/game/"): problem(n, f"write {path[5:]}: files under /game go by their name without it"); return
    code = read(own(path + ".c"))
    if code is None: problem(n, f"{path} is not a file")
    elif not re.search(r"\b%s\(" % re.escape(fn), code): problem(n, f"{path} has no function {fn}")


def effect_table():
    """what lies on a creature (effects.txt)"""
    hooks = set(HOOKS)
    for n, f in rows("/etc/effect_words.txt"):
        if f[1] not in ("taken", "dealt", "round", "attack", "start", "end", "mark"): problem(n, f"when '{f[1]}' is unknown")
        if f[0] in hooks: problem(n, f"'{f[0]}' is built in")
        hooks.add(f[0])
        if f[1] != "mark": has_function(n, f[2], f[3])
    for n, f in rows("/etc/effects.txt"):
        for clause in f[1].split(";"):
            clause = clause.strip()
            if not clause: continue
            word, _, rest = clause.partition(" ")
            if word not in hooks:
                problem(n, f"{f[0]}: '{word}' is not a hook"); continue
            pieces = [x.strip() for x in rest.split("=>")] if rest else []
            want_formulas = FORMULAS_OF.get(word, 0)
            for text in pieces[:want_formulas]:
                err = formula_error(text, {"s", "level", "dmg", "strike"})
                if err: problem(n, f"{f[0]}: {word} '{text}': {err}")
            if word in ("avoid", "counter"):
                msg = pieces[-1] if len(pieces) > want_formulas else ""
                if not msg: problem(n, f"{f[0]}: {word} needs '=> message_key'")
                else: message_keys.add((msg, n))


def skill_steps():
    """what a skill or a thing does (skill_effects.txt, item_effects.txt)"""
    targets, needed, npcs = set(TARGETS), set(NEEDS), set(NPC)
    words_of = {"target": targets, "step": set(), "need": needed, "npc": npcs}     # a table may add to each of them
    for n, f in rows("/etc/skill_words.txt"):
        if f[0] not in words_of: problem(n, f"kind '{f[0]}' is not target, step, need or npc"); continue
        words_of[f[0]].add(f[1])
        has_function(n, f[2], f[3])
    for n, f in rows("/etc/behaviours.txt"):
        if f[0] not in ("state", "condition", "move", "number"): problem(n, f"kind '{f[0]}' is not state, condition, move or number")
        has_function(n, f[2], f[3])
    for n, f in rows("/etc/blow.txt"):
        f = f + ["", ""]
        if f[1]: has_function(n, f[1], f[2])
        elif f[0] not in ("avoid", "slip", "guard", "asleep", "armour", "resist", "taken", "adjust", "least", "absorb"):
            problem(n, f"step '{f[0]}' is unknown and names no object")
    formula_names = OWN_NAMES | set(pools) | {"max_" + p for p in pools} | set(attributes) | {f"me_{e}" for e in effects} | {f"t_{e}" for e in effects}
    for n, f in rows("/etc/skill_effects.txt"):
        if f[0] not in skills: problem(n, f"{f[0]} is not a skill in skills.txt")
    for n, f in rows("/etc/skill_effects.txt") + rows("/etc/item_effects.txt"):
        name, target, steps = f[0], f[1], f[2]
        needs = [x.strip() for x in f[3].split(";") if x.strip()] if len(f) > 3 else []
        npc = [x.strip() for x in f[4].split(";") if x.strip()] if len(f) > 4 else []
        base = target.split(":")[0]
        if base not in targets or (":" in target and (base != "area" or not target.split(":")[1].isdigit())):
            problem(n, f"{name}: target '{target}' is unknown")
        for need in needs:
            word = need.split(":")[0]
            if word not in needed: problem(n, f"{name}: need '{need}' is unknown")
            if word == "hurt" and not need.partition(":")[2].isdigit(): problem(n, f"{name}: 'hurt' needs a percent: hurt:30")
        for cond in npc:
            word, _, what = cond.partition(":")
            if word not in npcs: problem(n, f"{name}: npc condition '{cond}' is unknown")
            if word in ("no", "foe_no") and what not in effects: problem(n, f"{name}: '{cond}': '{what}' is not an effect")
        for step in steps.split(";"):
            w = step.split()
            if not w or w[0] in words_of["step"]: continue
            if w[0] not in STEPS:
                problem(n, f"{name}: step '{w[0]}' is unknown"); continue
            kind = STEPS[w[0]]
            if kind == "t": continue
            words = len(w) - 1
            if isinstance(kind, str):
                lead = int(kind[1:])
                if words <= lead: problem(n, f"{name}: '{step.strip()}' needs a formula")
                else:
                    err = formula_error(" ".join(w[1 + lead:]), formula_names)
                    if err: problem(n, f"{name}: '{step.strip()}': {err}")
            elif words < kind and not (w[0] == "hit" and words >= 3):
                problem(n, f"{name}: '{step.strip()}' needs {kind} words")
            if w[0] in ("afflict", "buff", "buffdiv", "give", "self") and len(w) > 1 and w[1] not in effects:
                problem(n, f"{name}: '{w[1]}' is not an effect of effects.txt")
            if w[0] == "note" and len(w) > 1: message_keys.add((w[1], n))
            if w[0] == "hit" and len(w) > 5 and w[5] not in effects:
                problem(n, f"{name}: '{w[5]}' is not an effect")


def costs():
    """resource pools, and what skills cost"""
    for n, f in rows("/etc/skills.txt"):
        price = f[3].split()
        if not price or not price[0].isdigit() or len(price) > 2 or (len(price) == 2 and price[1] not in pools + ["mana"]):
            problem(n, f"{f[0]}: cost '{f[3]}' is not a number, or a number and a pool of pools.txt")
    if "health" not in first("pools.txt"): problem("/etc/pools.txt", "there is no health: every game has it (mana may go)")
    for n, f in rows("/etc/pools.txt"):
        f = f + [""] * 9
        if f[3] not in ("full", "empty"): problem(n, f"{f[0]}: start is full or empty")
        for text, names in ((f[4], {"level", "base"}), (f[5], {"level", "max", "fighting"}), (f[6], {"level", "max", "damage"}), (f[7], {"level", "max", "damage"})):
            if text:
                err = formula_error(text, names | set(attributes))
                if err: problem(n, f"{f[0]}: '{text}': {err}")
        for c in filter(None, f[8].split(",")):
            if c not in classes: problem(n, f"{f[0]}: class '{c}' is not in classes.txt")
    for name in sorted(skills - first("skill_effects.txt")):
        problem("/etc/skill_effects.txt", f"skill {name} has no row (every skill needs one)")


def damage():
    """kinds of damage"""
    for n, f in rows("/etc/damage_types.txt"):
        if len(f) > 2 and f[2] not in ("", "armour"): problem(n, f"{f[0]}: '{f[2]}' is not armour (or empty)")
        for s in f[1].split(","):
            if s and s not in skills: near(n, f"{f[0]}: there is no skill", s, skills, 0.85)


def item_tables():
    """what the item editor can make (item_kinds.txt, item_fields.txt)"""
    kinds = first("item_kinds.txt")
    for n, f in rows("/etc/item_kinds.txt"):
        if not exists_c("/" + f[1].lstrip("/")): problem(n, f"{f[1]} is not a file")
    for n, f in rows("/etc/item_fields.txt"):
        if f[0] not in kinds: problem(n, f"'{f[0]}' is not a kind of item_kinds.txt")
        if f[2] not in ("number", "text", "slot", "damage_type", "item_effect", "resists"): problem(n, f"type '{f[2]}' is unknown")
        f = f + [""] * (6 - len(f))
        if f[2] == "number":
            for what, value in (("start", f[3]), ("least", f[4]), ("most", f[5])):
                if not is_number(value) and not (what == "most" and value == "hands"):
                    problem(n, f"{f[0]} {f[1]}: the {what} '{value}' is not a whole number")
