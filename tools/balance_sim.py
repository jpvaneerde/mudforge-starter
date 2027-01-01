#!/usr/bin/env python3
"""Plays solo fights by the thousand to compare the classes, from the game's own tables: classes, races, skills, skill_effects, effects,
rules, disciplines, damage_types and pools (.txt), with what the systems and /game change in them.

    python3 tools/balance_sim.py [melee|caster] [elite] [a race] [a discipline]

One beat is two seconds. Each beat the player uses at most one skill, whichever looks best at that moment, and also swings; the monster
swings. Reports, per class and level, how many fights in a row a player wins before resting (health under 50%; a caster also with mana
under a quarter), how much health a kill costs, how long it takes, and how often the player dies. A simulated player has middling gear and trained no attributes."""
import glob, os, random, re, statistics, sys

from textfile import read_text

LIB = os.environ.get("MUD_LIB") or os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + "/lib"
WEAPON = 7                                                # the damage number of everyone's weapon
def armour_at(level): return 1 + level // 3               # what is worn at a level
def shield_at(level): return 1 + level // 8               # and what a shield adds, for a class with skills that need one

# ---- the tables
def table(name, keys=1):
    """the rows of a table: what the systems add, the starter's, and the game's changes, laid over each other"""
    out = {}
    systems = sorted({os.path.basename(d) for g in ("", "/game") for d in glob.glob(f"{LIB}{g}/systems/*") if os.path.isdir(d)})
    for path in [f"{g}/systems/{d}/{name}.txt" for d in systems for g in ("", "/game")] + [f"/etc/{name}.txt", f"/game/etc/{name}.txt"]:
        if not os.path.isfile(LIB + path):
            continue
        for line in read_text(LIB + path).split("\n"):
            if line == "!replace":
                out = {}
            elif line.startswith("-") and line[1:2] != "|":
                out.pop(line[1:].strip(), None)
            elif line and line[0] != "#":
                f = [x.strip() for x in line.split("|")]
                out["|".join(f[:keys])] = f + [""] * 12
    return out

def pairs(text): return {k: int(v) for k, v in (p.split("=") for p in text.split(",") if "=" in p)}
def names(text): return [x.strip() for x in text.split(",") if x.strip()]

RULES = {k: re.sub(r"\s+#.*", "", f[1]) for k, f in table("rules").items()}
def rule(key, usual):
    try: return int(RULES.get(key) or usual)
    except ValueError: return usual

MAX, DESIGN = max(rule("max_level", 25), 1), max(rule("design_max_level", 25), 2)
# as /obj/rules does it: level 1 stays level 1; a weapon is as written at level 1, and stretched like the levels at the top
def scale_level(n): return max(1 + ((n - 1) * (MAX - 1) + (DESIGN - 1) // 2) // (DESIGN - 1), 1)
def scaled(n, level):
    top = max((n * MAX + DESIGN // 2) // DESIGN, 1)
    return top if MAX < 2 or level >= MAX else n + int((top - n) * (level - 1) / (MAX - 1))
CLASSES, RACES, SKILLS, DISCIPLINES = table("classes"), table("races"), table("skills"), table("disciplines")
STEPS = {k: (f[1], [s.split() for s in f[2].split(";") if s.strip()], [n.strip() for n in f[3].split(";") if n.strip()]) for k, f in table("skill_effects").items()}
EFFECTS = {k: [c.strip() for c in f[1].split(";") if c.strip()] for k, f in table("effects").items()}
KINDS = table("damage_types")
ATTRIBUTES = [f[1] for f in table("body", 2).values() if f[0] == "attribute"]
POOLS = table("pools")
missing = set()                                           # what is in the tables, and not in here

def damage_kind(how): return next((k for k, f in KINDS.items() if how == k or how in names(f[1])), "physical")
def armoured(kind): return "armour" in KINDS.get(kind, []) or kind == "physical"

# ---- formulas, as /daemon/formula_d works them out
AVERAGE = False                                           # while weighing a skill, chance gives its average
def dice(n): return max(n - 1, 0) / 2 if AVERAGE else random.randrange(int(n)) if n >= 1 else 0
FUNCS = {"min": min, "max": max, "abs": abs, "floor": lambda n: n // 1, "sqrt": lambda n: max(n, 0) ** .5, "random": dice,
         "clamp": lambda n, low, high: max(low, min(n, high)), "if_": lambda test, a, b: a if test else b, "__builtins__": {}}
class Names(dict):
    def __missing__(s, key): return 0
_ready = {}
def calc(text, **values):
    code = _ready.get(text)
    if code is None:
        fine = re.fullmatch(r"[\w\s.+\-*/(),<>=!]*", text) and not re.search(r"__|\*\*|//|\.\s*[A-Za-z_]", text)
        try: code = compile(re.sub(r"\bif\s*\(", "if_(", text.strip()), text, "eval") if fine else 0
        except SyntaxError: code = 0
        if not code: missing.add(f"the formula '{text}'")
        _ready[text] = code
    if not code: return 0
    values = Names(values); values.update(FUNCS)
    try: n = eval(code, {"__builtins__": {}}, values)
    except (ZeroDivisionError, TypeError, ValueError, OverflowError): return 0
    return int(n + .5) if n >= 0 else -int(-n + .5)
def percent(n, by): return int(n * (100 + by) / 100)

# ---- who fights
class Fighter:
    level, armour, kind, elite, player = 1, 0, "melee", False, False
    def __init__(s): s.fx, s.resist, s.attr, s.t = {}, {}, {a: rule("attr_base", 10) for a in ATTRIBUTES}, 0
    def clauses(s, word):
        """(effect, the parts of the clause, its strength) of every effect with this word, in the order of effects.txt"""
        return [(e, c.split(None, 1)[1].split("=>") if " " in c else [], s.fx[e][1]) for e in EFFECTS if e in s.fx for c in EFFECTS[e] if c.split()[0] == word] if s.fx else []
    def total(s, word): return sum(calc(c[0], s=n, level=s.level) for _, c, n in s.clauses(word))
    def changed(s, word, n):
        for _, c, strength in s.clauses(word): n = percent(n, calc(c[0], s=strength, level=s.level, dmg=n))
        return n
    def figure(s, key, usual): return calc(RULES.get(key) or usual, level=s.level, **s.attr)
    def strike(s):
        w = rule("unarmed_damage", 3) if s.clauses("no_weapon") else WEAPON if s.level is None else s.weapon
        n = calc(RULES.get("base_damage") or "1 + random(weapon) + level - 1", weapon=w, level=s.level, **s.attr) + s.total("strike_add")
        n = max(s.changed("dealt", s.changed("strike_pct", n)), 0) * s.figure("attr_strike_percent", "100") // 100
        if not s.player: n = n * (130 if s.elite else 100) // 100 * (130 if s.kind == "caster" else 100) // 100
        return n
    def resisted(s, n, kind):
        r = s.resist.get(kind, 0) + (0 if armoured(kind) else s.total("resist"))
        return n * (100 - max(rule("resist_min", -100), min(r, rule("resist_max", 75)))) // 100
    def struck(s, n, kind, by, avoidable=True):
        for e, c, strength in s.clauses("avoid") + s.clauses("counter") if avoidable else []:
            if random.randrange(100) < calc(c[0], s=strength, level=s.level):
                if len(c) > 2: by.struck(calc(c[1], s=strength, level=s.level, strike=s.strike()), "physical", s, False)
                if "consume" in EFFECTS[e]: del s.fx[e]
                return
        if armoured(kind):
            if avoidable and s.player and random.randrange(100) < s.figure("attr_slip_percent", "0"): return
            armour = s.armour + s.total("armour")
            n = calc(RULES.get("armour_damage") or "damage - armour", damage=n, armour=armour, level=s.level)
        n = max(s.changed("taken", s.resisted(n, kind)), 1)
        for e, _, strength in s.clauses("absorb"):
            took = min(strength, n); n -= took; s.fx[e][1] -= took
            if s.fx[e][1] <= 0: del s.fx[e]
        s.hp -= n
        if s.hp <= 0 and s.clauses("survive"): s.hp = 1
    def swing(s, foe):
        if s.clauses("skip") or s.clauses("slow") and s.t % 2: return
        if random.randrange(100) >= calc(RULES.get("hit_percent") or "100", level=s.level, t_level=foe.level, **s.attr): return
        n, one_in = s.strike(), rule("critical_one_in", 10)
        if one_in > 0 and not random.randrange(one_in): n = n * rule("critical_percent", 200) // 100
        foe.struck(n, "fire" if s.kind == "caster" and not s.player else "physical", s)
    def beat(s):
        """what the effects do in a round"""
        s.t += 1
        for e, c, strength in s.clauses("tick_hurt"): s.hp -= s.resisted(calc(c[0], s=strength, level=s.level), damage_kind(e)) if e != "bleed" else calc(c[0], s=strength, level=s.level)
        if s.hp > 0: s.hp = min(s.max_hp, s.hp + s.total("tick_heal"))
    def wear_off(s):
        for e in list(s.fx):
            s.fx[e][0] -= 1
            if s.fx[e][0] <= 0: del s.fx[e]
    def afflicted(s, e, turns, strength):
        if any(c[0].strip() == e for _, c, _ in s.clauses("immune")): return
        s.fx[e] = [turns, strength]

class Foe(Fighter):
    def __init__(s, level, kind, elite):
        super().__init__()
        s.level, s.kind, s.elite, s.weapon = level, kind, elite, scaled(WEAPON, level)
        s.hp = s.max_hp = calc(RULES.get("monster_health") or "12 + 9 * level", level=level) * (14 if elite else 10) // 10

class Player(Fighter):
    player = True
    def __init__(s, cls, level, race, discipline):
        super().__init__()
        c, r = CLASSES[cls], RACES.get(race) or [""] * 12
        s.level, s.weapon, s.ready, s.opening = level, scaled(WEAPON, level), {}, True
        for a, n in list(pairs(c[7]).items()) + list(pairs(r[6]).items()): s.attr[a] = s.attr.get(a, 0) + n
        s.resist, s.tags = pairs(r[4]), names(c[8])
        s.perks = [pairs(c[10]), pairs(r[8])]
        if discipline and "discipline" in s.tags and level >= rule("discipline_level", 10): s.perks.append(pairs(DISCIPLINES[discipline][3]))
        like = max(level * DESIGN // MAX, 1)
        s.armour = scaled(armour_at(like), level)
        s.skills = {}
        for k, f in SKILLS.items():
            learned = scale_level(int(f[2]))
            if k not in STEPS or learned > level or not {"*", cls} & set(names(f[1])): continue
            cost = f[3].split(); tags = [k] + names(f[6])
            pool = cost[1] if len(cost) > 1 else "mana"
            if pool == "mana" and "mana" not in POOLS: cost = ["0"]       # a game without mana: they are free
            s.skills[k] = (max(int(cost[0]) * (100 + s.perk("cost", tags)) // 100, 1) if int(cost[0]) else 0, pool, int(f[4]) * (100 + s.perk("cooldown", tags)) // 100, tags)
        s.shield = any("shield" in STEPS[k][2] for k in s.skills)
        if s.shield: s.armour += scaled(shield_at(like), level)
        s.pools = {}
        for k, f in POOLS.items():
            if f[8] and cls not in names(f[8]): continue
            per = {"health": (1, 2, "attr_hp_percent", 0), "mana": (3, 4, "attr_mana_percent", 1)}.get(k)
            most = int(c[1 + per[0]]) + (level - 1) * int(c[1 + per[1]]) if per else 0
            if f[4]: most = calc(f[4], base=most, level=level, **s.attr)
            if per: most = most * s.figure(per[2], "100") // 100 * (100 + int(r[2 + per[3]] or 0)) // 100
            s.pools[k] = [most if f[3] != "empty" else 0, max(most, 1), f]
        s.hp = s.max_hp = s.pools["health"][1]
    def perk(s, kind, tags): return sum(p.get(f"{kind}:{t}", 0) for p in s.perks for t in tags)
    def gain(s, column, **values):
        for k, p in s.pools.items():
            if k != "health" and p[2][column]:
                n = calc(p[2][column], max=p[1], level=s.level, fighting=1, **values)
                p[0] = max(0, min(p[1], p[0] + n))

    # ---- skills
    def values(s, foe, subject):
        v = dict(s.attr, level=s.level, hp=s.hp, max_hp=s.max_hp, strike=s.strike(), hidden=int(bool(s.clauses("hidden")) or s.opening), t_hp=subject.hp, t_max_hp=subject.max_hp, t_level=subject.level)
        for k, p in s.pools.items():
            if k != "health": v[k], v["max_" + k] = p[0], p[1]
        for e in s.fx: v["me_" + e] = s.fx[e][1]
        for e in subject.fx: v["t_" + e] = subject.fx[e][1]
        return v
    def outcome(s, skill, foe):
        """what a skill does now: (what, on whom, numbers...)"""
        target, steps, _ = STEPS[skill]
        tags, out = s.skills[skill][3], []
        on = foe if target.split(":")[0] in ("foe", "area") else s
        more, longer = s.perk("amount", tags), s.perk("power", tags)
        for w, *a in steps:
            rest = " ".join(a)
            if w == "hit":
                n = int(a[0]) + int(a[1]) * s.level + dice(int(a[2]))
                if len(a) > 4 and a[4] in on.fx: n *= int(a[3][1:])
                out.append(("hurt", on, percent(s.changed("dealt", int(n)), more)))
            elif w == "dmg": out.append(("hurt", on, percent(s.changed("dealt", calc(rest, **s.values(foe, on))), more)))
            elif w == "hits":
                for _ in range(int(a[0])): out.append(("hurt", on, percent(s.changed("dealt", calc(" ".join(a[1:]), **s.values(foe, on))), more)))
            elif w == "afflict": out.append(("effect", on, a[0], int(a[1]) + longer, int(a[2]) + (s.level // int(a[3]) if int(a[3]) else 0)))
            elif w == "buff": out.append(("effect", on, a[0], int(a[1]), percent(int(a[2]) + int(a[3]) * s.level, more)))
            elif w == "buffdiv": out.append(("effect", on, a[0], int(a[1]), percent(int(a[2]) + s.level // max(int(a[3]), 1), more)))
            elif w in ("give", "self"): out.append(("effect", on if w == "give" else s, a[0], int(a[1]) + longer, calc(" ".join(a[2:]), **s.values(foe, on))))
            elif w == "restore": out.append(("heal", on, percent(int(a[0]) + int(a[1]) * s.level, more)))
            elif w == "heal": out.append(("heal", on, percent(calc(rest, **s.values(foe, on)), more)))
            elif w == "pool" and a[0] in s.pools: out.append(("pool", s, a[0], calc(" ".join(a[1:]), **s.values(foe, on))))
            elif w in ("flee", "recall", "revive"): return []             # no use to someone who is here to win
            elif w not in ("msg", "msgself", "tell", "telloth", "note", "helped", "calm", "taunt", "unfight", "scan", "splash", "cleanse", "disarm"):
                missing.add(f"the step '{w}'")
        return out
    def allowed(s, skill, foe):
        cost, pool, _, tags = s.skills[skill]
        if s.ready.get(skill, 0) > s.t or cost > (s.hp - 1 if pool == "health" else s.pools.get(pool, [0])[0]): return False
        if "magic" in tags and s.clauses("no_magic"): return False
        if STEPS[skill][0] in ("other", "fallen"): return False
        for need in STEPS[skill][2]:
            word, _, n = need.partition(":")
            if word == "hurt" and foe.hp * 100 > foe.max_hp * int(n) or word in ("fresh", "hidden", "unseen") and not s.opening and not s.clauses("hidden"): return False
            if word not in ("shield", "weapon", "exits", "hurt", "fresh", "unseen", "hidden"): missing.add(f"the need '{word}'")
        return True
    def worth(s, skill, foe, mine, theirs):
        """how much health a skill saves, about: a point of damage shortens the fight, an effect works for as long as it or the fight lasts"""
        rate, left, sum_ = theirs / mine, foe.hp / mine, 0
        physical = foe.kind != "caster"
        for what, on, *a in s.outcome(skill, foe):
            if what == "hurt": sum_ += min(foe.resisted(a[0], damage_kind(skill)), foe.hp) * rate
            elif what == "heal": sum_ += min(a[0], s.max_hp - s.hp) * (1 if s.hp * 100 < 60 * s.max_hp else .3)
            elif what == "effect" and a[0] not in on.fx:
                e, turns, n = a
                turns, own = min(turns, left), on is s
                for c in EFFECTS.get(e, []):
                    w, _, rest = c.partition(" ")
                    p = [calc(x, s=n, level=on.level, strike=mine) for x in rest.split("=>")[:2]] if rest and w not in ("immune",) else [0]
                    blows = (theirs if own else mine * rate) * turns       # the blows aimed at whoever bears it
                    sign = 1 if own else -1
                    if w == "avoid": sum_ += sign * p[0] / 100 * (theirs if "consume" in EFFECTS[e] else blows)
                    elif w == "counter": sum_ += sign * p[0] / 100 * (blows + p[1] * turns * rate)
                    elif w == "taken": sum_ -= sign * p[0] / 100 * blows
                    elif w == "absorb": sum_ += sign * min(n, blows)
                    elif w == "armour" and physical: sum_ += sign * min(p[0] * turns, blows)
                    elif w == "resist" and not physical: sum_ += sign * p[0] / 100 * blows
                    elif w in ("dealt", "strike_pct"): sum_ += sign * p[0] / 100 * (mine * rate if own else theirs) * turns
                    elif w == "strike_add": sum_ += sign * p[0] * turns * rate
                    elif w == "tick_hurt": sum_ -= sign * p[0] * turns * (1 if own else rate)
                    elif w == "tick_heal" and own: sum_ += min(p[0] * turns, s.max_hp - s.hp) * .7
                    elif w == "skip": sum_ -= sign * (theirs if not own else mine * rate) * turns
                    elif w == "slow": sum_ -= sign * (theirs if not own else mine * rate) * turns / 2
                    elif w == "survive" and own and s.hp < 2 * theirs: sum_ += theirs * turns
                    elif w not in ("avoid", "counter", "taken", "consume", "absorb", "armour", "resist", "hold", "survive", "share", "no_weapon", "no_magic", "hidden", "light", "immune", "none", "tick_heal", "skip", "slow"):
                        missing.add(f"the effect word '{w}'")
        return sum_
    def act(s, foe):
        """at most one skill"""
        global AVERAGE
        ready = [k for k in s.skills if s.allowed(k, foe)]
        if not ready: return
        AVERAGE = True
        mine, theirs = max(foe.resisted(s.strike(), "physical"), 1) * 1.7, foe.strike()
        theirs = max(s.resisted(theirs, "fire") if foe.kind == "caster" else theirs - s.armour, 1)
        best, most = None, 0
        for k in ready:
            cost, pool, _, _ = s.skills[k]
            # what it costs has to be won back too; a pool that fills by fighting is there to be spent
            price = cost * s.max_hp / s.pools[pool][1] * .5 if pool == "mana" and cost else cost if pool == "health" else 0
            n = s.worth(k, foe, mine, theirs) - price
            if n > most: best, most = k, n
        AVERAGE = False
        if not best: return
        cost, pool, wait, _ = s.skills[best]
        if pool == "health": s.hp -= cost
        elif cost: s.pools[pool][0] -= cost
        s.ready[best] = s.t + (wait + 1) // 2
        struck = False
        for what, on, *a in s.outcome(best, foe):
            if what == "hurt": foe.struck(a[0], damage_kind(best), s); struck = True
            elif what == "heal": s.hp = min(s.max_hp, s.hp + a[0])
            elif what == "pool": s.pools[a[0]][0] = max(0, min(s.pools[a[0]][1], s.pools[a[0]][0] + a[1]))
            else: on.afflicted(*a)
        if struck: s.unhide()
    def unhide(s):
        for e, _, _ in s.clauses("hidden"): s.fx.pop(e, None)

def fight(p, kind, elite):
    f, beats = Foe(p.level, kind, elite), 0
    p.opening = True
    while f.hp > 0 and p.hp > 0 and beats < 400:
        beats += 1
        p.beat(); f.beat()
        if p.hp <= 0 or f.hp <= 0: break
        p.gain(5)
        if not p.clauses("skip"): p.act(f)
        p.opening = False
        if f.hp > 0:
            before = f.hp; p.swing(f); p.unhide()
            if f.hp < before: p.gain(6, damage=before - f.hp)
        if f.hp > 0:
            before = p.hp; f.swing(p)
            if p.hp < before: p.gain(7, damage=before - p.hp)
        p.wear_off(); f.wear_off()
    return f.hp <= 0 and p.hp > 0, beats

def endurance(cls, level, race, kind, elite, discipline, runs=150):
    wins, lost, secs, deaths = [], [], [], 0
    for _ in range(runs):
        p, kills = Player(cls, level, race, discipline), 0
        while True:
            before = p.hp; p.fx = {}
            won, beats = fight(p, kind, elite)
            if not won: deaths += p.hp <= 0; break
            kills += 1; lost.append((before - p.hp) * 100 / p.max_hp); secs.append(beats * 2)
            if p.hp * 100 < 50 * p.max_hp or kills >= 40 or "caster" in p.tags and p.pools.get("mana", [1, 1])[0] * 4 < p.pools.get("mana", [1, 1])[1]: break
        wins.append(kills)
    return statistics.mean(wins), statistics.mean(lost) if lost else 100, statistics.mean(secs) if secs else 0, deaths * 100 / runs

def main():
    random.seed(7)
    kind, elite, race, discipline = "melee", False, None, None
    for word in sys.argv[1:]:
        if word in ("melee", "caster"): kind = word
        elif word == "elite": elite = True
        elif word in RACES: race = word
        elif word in DISCIPLINES: discipline = word
        else: sys.exit(f"'{word}' is not melee, caster, elite, a race ({', '.join(RACES)}) or a discipline ({', '.join(DISCIPLINES)})")
    race = race or next(iter(RACES), None)
    levels = sorted({max(MAX * i // 5, 1) for i in range(1, 6)})
    print(f"foe: level-equal {kind}{' elite' if elite else ''}; race {race or 'none'}; {discipline or 'no discipline'}; "
          "kills in a row before resting, health lost per kill, seconds per kill, deaths %")
    print(f"{'class':12}" + "".join(f"  L{L:<3}kills/hp%/sec/dead" for L in levels))
    for cls in CLASSES:
        if race and names(RACES[race][5]) and cls not in names(RACES[race][5]):
            print(f"{cls:12}  not for a {race}"); continue
        print(f"{cls:12}" + "".join("  {:5.1f}/{:4.0f}/{:3.0f}/{:3.0f}    ".format(*endurance(cls, L, race, kind, elite, discipline)) for L in levels))
    lost = [k for k in SKILLS if k not in STEPS]
    if lost: print("Skills without a row in skill_effects.txt, left out: " + ", ".join(lost))
    if missing: print("In the tables, but not simulated: " + ", ".join(sorted(missing)))

if __name__ == "__main__":
    try: main()
    except (ValueError, IndexError, KeyError) as e:
        sys.exit(f"A row of the tables cannot be read ({e}). tools/check_data.py says which.")
