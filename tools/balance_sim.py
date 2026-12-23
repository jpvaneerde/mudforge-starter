#!/usr/bin/env python3
"""Rough Monte Carlo of solo fights, mirroring the numbers in lib/std/skills.c and lib/std/living.c.
One beat is two seconds. Each beat a player uses at most one skill (when ready and affordable) and
also swings; the monster swings. Reports, per class and level, how long a kill takes, how much health it costs,
and how many fights in a row a player survives before they would have to rest (health under 50%)."""
import random, sys, statistics

CLASSES = {  # base hp, per level, base mana, per level
    "guardian": (65,14,20,3), "duelist": (55,12,25,4), "rogue": (50,11,25,4), "mage": (37,8,40,8),
    "healer": (45,10,35,7), "seer": (45,10,35,7), "ranger": (55,12,25,4), "bard": (46,11,35,6),
}
RACES = {"human": (0,0,{}), "nomad": (5,0,{"fire":15}), "stonekin": (20,-15,{"physical":10}), "islander": (0,10,{"cold":15}), "marshfolk": (-10,10,{})}

def beats(seconds): return (seconds + 1) // 2

class Foe:
    def __init__(s, level, kind, elite):
        s.level = level; s.hp = s.max = int((12 + 9*level) * (1.4 if elite else 1)); s.fx = {}; s.kind = kind; s.elite = elite
        s.weapon = 7
    def swing(s):
        d = 1 + random.randrange(s.weapon) + s.level - 1
        if s.elite: d = int(d * 1.3)
        if s.kind == "caster": d = int(d * 1.3)
        if "disarm" in s.fx: d = (d + 1)//2
        if "hex" in s.fx: d = d * (100 - s.fx["hex"][1]) // 100
        if random.randrange(10) == 0: d *= 2
        return d

class Player:
    def __init__(s, cls, level, race="human"):
        s.cls = cls; s.level = level; s.race = race
        b = CLASSES[cls]; rp = RACES[race]
        s.max_hp = (b[0] + (level-1)*b[1]) * (100 + rp[0]) // 100
        s.max_mana = (b[2] + (level-1)*b[3]) * (100 + rp[1]) // 100
        s.resist = dict(rp[2]); s.hp = s.max_hp; s.mana = s.max_mana
        s.fx = {}; s.ready = {}; s.armour = 1 + level//3 + (1 + level//8 if cls in ("guardian","duelist") else 0)
        s.weapon = 7; s.t = 0
    def swing_damage(s):
        d = 1 + random.randrange(s.weapon) + s.level - 1 + (s.fx["bless"][1] if "bless" in s.fx else 0)
        if "pack" in s.fx: d += 2 + s.level//4
        if "hex" in s.fx: d = d * (100 - s.fx["hex"][1]) // 100
        return d
    def take(s, dmg, typ, foe):
        if "foresee" in s.fx: del s.fx["foresee"]; return
        if "dodge" in s.fx and random.randrange(100) < 50: return
        if "parry" in s.fx and random.randrange(100) < 25 + 15*s.fx["parry"][1]:
            foe.hp -= s.swing_damage() * s.fx["parry"][1]; return
        if typ == "physical": dmg -= s.armour + (s.fx["wall"][1] if "wall" in s.fx else 0)
        r = s.resist.get(typ, 0)
        if typ != "physical" and "warding" in s.fx: r += s.fx["warding"][1]
        dmg = dmg * (100 - min(r,75)) // 100
        if "block" in s.fx: dmg //= 2
        if "firm" in s.fx: dmg = dmg * (100 - s.fx["firm"][1]) // 100
        if "pack" in s.fx: dmg = dmg * 3 // 4
        if "exposed" in s.fx: dmg = dmg * (100 + s.fx["exposed"][1]) // 100
        dmg = max(dmg, 1)
        if "ward" in s.fx:
            ab = min(s.fx["ward"][1], dmg); s.fx["ward"][1] -= ab; dmg -= ab
            if s.fx["ward"][1] <= 0: del s.fx["ward"]
        s.hp -= dmg
        if s.hp <= 0 and "undying" in s.fx: s.hp = 1
    def can(s, sk, cost, cd):
        return s.ready.get(sk, 0) <= s.t and s.mana >= s.cost(sk, cost)
    def cost(s, sk, c):
        if s.race == "islander" and sk in ("frost","shatter","gale","storm","mend","heal"): return c*8//10
        return c
    def use(s, sk, cost, cd):
        s.mana -= s.cost(sk, cost); s.ready[sk] = s.t + beats(cd)

def afflict(foe, name, dur, strength): foe.fx[name] = [dur, strength]
def hit(p, foe, dmg, typ="physical"):
    if "hex" in p.fx: dmg = dmg * (100 - p.fx["hex"][1]) // 100
    r = 0
    if "exposed" in foe.fx: dmg = dmg * (100 + foe.fx["exposed"][1]) // 100
    foe.hp -= max(dmg, 0)

def act(p, f, L, state):
    """one skill per beat; returns True if one was used."""
    c = p.cls; fraction = p.hp * 100 // p.max_hp
    def go(sk, cost, cd): p.use(sk, cost, cd); return True
    def ok(sk, cost, cd): return p.can(sk, cost, cd)
    foe_hp_pct = f.hp * 100 // f.max
    if c == "guardian":
        if L >= 25 and fraction < 25 and ok("unbreakable",20,300): p.fx["undying"] = [4,1]; return go("unbreakable",20,300)
        if L >= 18 and "firm" not in p.fx and ok("steadfast",12,60): p.fx["firm"] = [6,40]; return go("steadfast",12,60)
        if "block" not in p.fx and ok("block",3,15): p.fx["block"] = [5,1]; return go("block",3,15)
        if L >= 12 and fraction < 55 and ok("rally",10,60): p.hp = min(p.max_hp, p.hp + 10 + p.max_hp//5); return go("rally",10,60)
        if "disarm" not in f.fx and ok("disarm",6,20): afflict(f,"disarm",8,1); return go("disarm",6,20)
        if L >= 14 and ok("shieldbash",8,15): afflict(f,"stun",1,1); hit(p,f,5+L*2); return go("shieldbash",8,15)
        if ok("charge",5,15) and state["opening"]: afflict(f,"stun",1,1); hit(p,f,5+L*2); return go("charge",5,15)
        if ok("bash",4,6): hit(p,f,4+L*2+random.randrange(4)); return go("bash",4,6)
        if L >= 8 and ok("whirlwind",10,15): hit(p,f,p.swing_damage()+L); return go("whirlwind",10,15)
    elif c == "duelist":
        if "parry" not in p.fx and ok("riposte",4,15): p.fx["parry"] = [5,2]; return go("riposte",4,15)
        if L >= 10 and "bless" not in p.fx and ok("focus",6,40): p.fx["bless"] = [12,3+L//3]; return go("focus",6,40)
        if L >= 25 and ok("perfectcut",18,40): hit(p,f,20+L*8+random.randrange(6)); return go("perfectcut",18,40)
        if L >= 15 and ok("bladedance",14,25):
            for _ in range(4): hit(p,f,1+p.swing_damage()//2)
            p.fx["dodge"] = [3,1]; return go("bladedance",14,25)
        if "exposed" not in f.fx and ok("feint",5,12): afflict(f,"exposed",4,40); return go("feint",5,12)
        if L >= 6 and foe_hp_pct <= 30 and ok("execute",8,12): hit(p,f,15+L*5); return go("execute",8,12)
        if "disarm" not in f.fx and ok("disarm",6,20): afflict(f,"disarm",8,1); return go("disarm",6,20)
        if ok("lunge",4,6):
            m = 150 if ("stun" in f.fx or "slow" in f.fx) else 100
            hit(p,f,(6+L*3+random.randrange(4))*m//100); return go("lunge",4,6)
    elif c == "rogue":
        if state["opening"] and L >= 25 and ok("assassinate",14,60): hit(p,f,15+L*6+random.randrange(6)); return go("assassinate",14,60)
        if state["opening"] and ok("backstab",4,6): hit(p,f,10+L*3+random.randrange(4)); return go("backstab",4,6)
        if "dodge" not in p.fx and ok("dodge",3,15): p.fx["dodge"] = [5,1]; return go("dodge",3,15)
        if L >= 9 and ok("cheapshot",6,15): afflict(f,"stun",1,1); hit(p,f,2+L*2); return go("cheapshot",6,15)
        if "poison" not in f.fx and ok("poison",6,12): afflict(f,"poison",6,2+L//2); return go("poison",6,12)
        if L >= 6 and "bleed" not in f.fx and ok("bleed",6,12): afflict(f,"bleed",4,3+L//2); hit(p,f,2+L); return go("bleed",6,12)
        if L >= 5 and ok("flurry",7,10):
            for _ in range(3): hit(p,f,1+p.swing_damage()//2)
            return go("flurry",7,10)
        if L >= 5 and "parry" not in p.fx and ok("parry",4,20): p.fx["parry"] = [5,1]; return go("parry",4,20)
        if L >= 3 and ok("trip",4,10): afflict(f,"stun",1,1); hit(p,f,2+L); return go("trip",4,10)
    elif c == "mage":
        if "ward" not in p.fx and L >= 3 and ok("aegis",8,20): p.fx["ward"] = [15,12+L*3]; return go("aegis",8,20)
        if L >= 25 and ok("sunburst",40,90): hit(p,f,20+L*5,"fire"); return go("sunburst",40,90)
        if L >= 20 and ok("rend",25,20): hit(p,f,25+L*5+random.randrange(10),"lightning"); return go("rend",25,20)
        if "slow" not in f.fx and ok("frost",8,10): afflict(f,"slow",6,1); hit(p,f,5+L*2,"cold"); return go("frost",8,10)
        if L >= 15 and "slow" in f.fx and ok("shatter",14,10): hit(p,f,(10+L*4+random.randrange(6))*2,"cold"); return go("shatter",14,10)
        if L >= 4 and "burn" not in f.fx and ok("burn",8,10): afflict(f,"burn",3,4+L//2); return go("burn",8,10)
        if L >= 5 and ok("lightning",14,12): hit(p,f,10+L*3,"lightning"); return go("lightning",14,12)
        if ok("fireball",8,6): hit(p,f,10+L*3+random.randrange(8),"fire"); return go("fireball",8,6)
    elif c == "healer":
        path = state.get("discipline")
        def heal_amt(base): return base*125//100 if path == "yellow" else base
        if L >= 25 and fraction < 45 and ok("lifeweave",40,120): p.hp = min(p.max_hp, p.hp+heal_amt(20+L*4)); return go("lifeweave",40,120)
        if fraction < 55 and ok("heal",10,10): p.hp = min(p.max_hp, p.hp+heal_amt(12+L*2)); return go("heal",10,10)
        if "ward" not in p.fx and ok("shield",8,15): p.fx["ward"] = [15, (10+L*3)*140//100 if path == "grey" else 10+L*3]; return go("shield",8,15)
        if "bless" not in p.fx and ok("bless",8,20): p.fx["bless"] = [15,2+L//2]; return go("bless",8,20)
        if L >= 20 and ok("radiance",20,25): hit(p,f,(8+L*3)*(120 if path=="green" else 100)//100,"holy"); return go("radiance",20,25)
        if ok("smite",6,8): hit(p,f,(8+L*3+random.randrange(6))*(120 if path=="green" else 100)//100,"holy"); return go("smite",6,8)
    elif c == "seer":
        if "foresee" not in p.fx and ok("foresee",5,16): p.fx["foresee"] = [20,1]; return go("foresee",5,16)
        if L >= 3 and "hex" not in f.fx and ok("hex",6,15): afflict(f,"hex",15,25); return go("hex",6,15)
        if L >= 5 and fraction < 60 and ok("calm",6,20):
            afflict(f,"stun",3 if p.race == "marshfolk" else 2,1); state["calm"] = 3 if p.race == "marshfolk" else 2; return go("calm",6,20)
        if L >= 4 and "regen" not in p.fx and fraction < 85 and ok("mend",6,15): p.fx["regen"] = [8,2+L//2]; return go("mend",6,15)
        if L >= 25 and ok("storm",35,90): hit(p,f,12+L*4,"lightning"); return go("storm",35,90)
        if L >= 12 and ok("gale",10,12): afflict(f,"stun",1,1); hit(p,f,6+L*2+random.randrange(4)); return go("gale",10,12)
        if "poison" not in f.fx and ok("thorn",4,6): afflict(f,"poison",8,3+L//2); return go("thorn",4,6)
        if L >= 10 and f.kind == "caster" and "warding" not in p.fx and ok("warding",12,40): p.fx["warding"] = [15,40]; return go("warding",14,45)
    elif c == "ranger":
        if L >= 7 and "pack" not in p.fx and ok("bond",12,60): p.fx["pack"] = [40,1]; return go("bond",12,60)
        if L >= 2 and "slow" not in f.fx and ok("snare",5,12): afflict(f,"slow",6,1); hit(p,f,2+L); return go("snare",5,12)
        if L >= 5 and "exposed" not in f.fx and ok("mark",4,12): afflict(f,"exposed",10,25); return go("mark",4,12)
        if L >= 25 and ok("killshot",20,30): hit(p,f,(20+L*6)*(2 if foe_hp_pct < 35 else 1)); return go("killshot",20,30)
        if L >= 15 and ok("howl",14,60): afflict(f,"slow",4,1); afflict(f,"stun",1,1); return go("howl",14,60)
        if L >= 20 and ok("volley",16,20): hit(p,f,5+L*2); return go("volley",16,20)
        if L >= 9 and ok("aimedshot",8,10): hit(p,f,8+L*3+random.randrange(5)); return go("aimedshot",8,10)
        if ok("shoot",3,4): hit(p,f,3+L*3+random.randrange(3)); return go("shoot",3,4)
    elif c == "bard":
        if L >= 2 and "bless" not in p.fx and ok("courage",8,30): p.fx["bless"] = [15,2+L//3]; return go("courage",8,30)
        if L >= 8 and "ward" not in p.fx and ok("ballad",16,45): p.fx["ward"] = [15,8+L*2]; return go("ballad",16,45)
        if L >= 25 and fraction < 60 and ok("anthem",35,120):
            p.hp = min(p.max_hp, p.hp+20+L*3); p.fx["ward"] = [15,10+L*2]; p.fx["bless"] = [15,2+L//3]; return go("anthem",35,120)
        if L >= 4 and fraction < 70 and ok("lullaby",10,25): afflict(f,"stun",3,1); state["calm"] = 3; return go("lullaby",10,25)
        if L >= 5 and "regen" not in p.fx and fraction < 85 and ok("soothe",12,40): p.fx["regen"] = [10,3+L//2]; return go("soothe",12,40)
        if L >= 10 and "slow" not in f.fx and ok("dazzle",12,30): afflict(f,"slow",6,1); return go("dazzle",12,30)
        if L >= 22 and ok("requiem",22,25): hit(p,f,8+L*3,"shadow"); return go("requiem",22,25)
        if L >= 6 and ok("discord",10,20): afflict(f,"silence",6,1); hit(p,f,2+L); return go("discord",10,20)
        if ok("jeer",3,5): hit(p,f,2+L*3+random.randrange(3)); return go("jeer",3,5)
    return False

def fight(p, L, kind, elite, rng_state):
    f = Foe(L, kind, elite); state = {"opening": True, "calm": 0}
    beats_taken = 0
    while f.hp > 0 and p.hp > 0 and beats_taken < 400:
        beats_taken += 1; p.t += 1
        calm = state["calm"] > 0
        if calm:
            # nobody swings; out of a fight the player recovers
            state["calm"] -= 1
            p.hp = min(p.max_hp, p.hp + (1 + p.max_hp//50)); p.mana = min(p.max_mana, p.mana + 1 + p.max_mana//50)
            for d in (p.fx, f.fx):
                for k in list(d):
                    d[k][0] -= 1
                    if d[k][0] <= 0: del d[k]
            if "regen" in p.fx: p.hp = min(p.max_hp, p.hp + p.fx["regen"][1])
            continue
        used = act(p, f, p.level, state); state["opening"] = False
        if state["calm"] > 0:
            continue
        # player heart beat
        if "regen" in p.fx: p.hp = min(p.max_hp, p.hp + p.fx["regen"][1])
        if p.mana < p.max_mana: p.mana = min(p.max_mana, p.mana + 1 + p.max_mana//50)
        if "stun" not in p.fx:
            d = p.swing_damage()
            if random.randrange(10) == 0: d *= 2
            hit(p, f, d)
        # foe: damage over time then swing
        for name in ("poison","bleed","burn"):
            if name in f.fx: f.hp -= f.fx[name][1]
        if f.hp <= 0: break
        if "stun" in f.fx or ("slow" in f.fx and beats_taken % 2): pass
        else:
            typ = "fire" if f.kind == "caster" else "physical"
            p.take(f.swing(), typ, f)
        for d in (p.fx, f.fx):
            for k in list(d):
                d[k][0] -= 1
                if d[k][0] <= 0: del d[k]
    return f.hp <= 0 and p.hp > 0, beats_taken

def endurance(cls, level, race, kind, elite, runs=150, discipline=None):
    kills_list, hp_lost, secs, deaths = [], [], [], 0
    for _ in range(runs):
        p = Player(cls, level, race); kills = 0
        while True:
            before = p.hp
            p.fx = {}; p.ready = {k: v for k, v in p.ready.items() if v > p.t}
            win, t = fight(p, level, kind, elite, None)
            if not win: deaths += 1; break
            kills += 1; hp_lost.append((before - p.hp) * 100 / p.max_hp); secs.append(t*2)
            if p.hp * 100 < 50 * p.max_hp or kills >= 40: break
        kills_list.append(kills)
    return statistics.mean(kills_list), statistics.mean(hp_lost) if hp_lost else 100, statistics.mean(secs) if secs else 0, deaths*100/runs

if __name__ == "__main__":
    random.seed(7)
    kind = sys.argv[1] if len(sys.argv) > 1 else "melee"
    elite = len(sys.argv) > 2 and sys.argv[2] == "elite"
    race = sys.argv[3] if len(sys.argv) > 3 else "human"
    print(f"foe: level-equal {kind}{' elite' if elite else ''}; race {race}; kills in a row before resting (health under 50%), health lost per kill, seconds per kill, deaths %")
    print(f"{'class':12}" + "".join(f"  L{L:<2} kills/hp%/sec/dead" for L in (5,10,15,20,25)))
    for cls in CLASSES:
        row = ""
        for L in (5,10,15,20,25):
            k, h, s, d = endurance(cls, L, race, kind, elite)
            row += f"  {k:4.1f}/{h:4.0f}/{s:3.0f}/{d:3.0f}  "
        print(f"{cls:12}{row}")
