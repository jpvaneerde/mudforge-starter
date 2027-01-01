"""Monsters that think (tactics.txt): they surround, call and fetch others, chase and go home again, flee, remember, keep their distance, heal
and protect each other, and pick the weak one of a party; a taunt and a safe place still count. And what the staff and the checker make of it."""
import subprocess, sys, time
from testworld.play import Game

R, M = "/area/testworld/room/", "/area/testworld/mob/"

with Game(5715) as g:
    def room(name, exits, extra=""):
        g.put(f"{R}{name}.c", f'inherit "std/room";\nvoid create() {{ set_short("{name.title()}"); set_long("A room."); {extra} ' + " ".join(f'add_exit("{d}", "{R}{to}");' for d, to in exits.items()) + " }\n")
    def mob(name, word, code, hp=(400, 400)):
        g.put(f"{M}{name}.c", f'inherit "std/foe";\nvoid create() {{ ::create(); setup("a {name}", "{word}", 5); set_ids(({{ "{name}", "{word}" }})); max_hp = {hp[1]}; hp = {hp[0]}; {code} set_mod("damage", 20); }}\n')
    spawn = lambda name, n=1: f'add_spawn("{M}{name}", {n});'
    room("one", {"east": "two", "up": "chapel"}, spawn("warg", 2))
    room("two", {"west": "one", "east": "three"}); room("three", {"west": "two", "east": "four"}); room("four", {"west": "three"})
    room("chapel", {"down": "one"}, 'set_prop("no_combat", 1);')
    room("camp", {"north": "path"}, spawn("sneak")); room("path", {"south": "camp", "north": "fort"}); room("fort", {"south": "path"}, spawn("brute", 3))
    room("yard", {"out": "lane"}, spawn("thug", 3)); room("lane", {"in": "yard"})
    room("nook", {"out": "lane"}, spawn("mouse")); room("den", {"out": "lane"}, spawn("bear"))
    room("tower", {"out": "lane"}, spawn("witch")); room("ward", {"out": "lane"}, spawn("priest") + spawn("soldier") + spawn("squire"))
    room("hall", {"out": "lane"}, spawn("captain")); room("plain", {"out": "lane"}, spawn("sheep")); room("wool", {"out": "lane"}, spawn("goat")); room("nest", {"out": "lane"}, spawn("harpy"))
    mob("warg", "warg", 'pack = "wargs"; set_tactics("pack");')
    mob("sneak", "sneak", 'set_kin("goblins"); set_tactics("coward");', (200, 400)); mob("brute", "brute", 'set_kin("goblins");')
    mob("thug", "thug", 'set_tactics("gang");', (200, 400)); mob("mouse", "mouse", 'set_tactics("coward");', (400, 4000))
    mob("bear", "bear", 'set_tactics("grudge"); set_aggro("off");'); mob("witch", "witch", 'set_tactics("caster");')
    mob("priest", "priest", 'pack = "church"; set_tactics("healer"); max_mana = 200; mana = 200;'); mob("soldier", "soldier", 'pack = "church";', (400, 1200))
    mob("squire", "squire", 'pack = "church"; set_tactics("protector");')
    mob("captain", "captain", 'set_tactics("cunning");'); mob("sheep", "sheep", ""); mob("goat", "goat", "")
    g.put(f"{M}harpy.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a harpy", "harpy", 5); max_hp = 900; hp = 900; add_tactic("fight", "screech loud", "if(rounds > 1, 60, 0)", 600); }\n'
          'int move_screech(object foe, string how) { tell_room(environment(), "The harpy screeches " + how + "!\\n"); return 1; }\n')
    # a style, a move and a number of the game's own
    g.put("/game/etc/tactics.txt", "-gang|fight|target weakest\nshowoff|fight|dance|if(moon, 90, 0)|600\n")
    g.put("/game/etc/behaviours.txt", "move|dance|/game_moves|dance|dances\nnumber|moon|/game_moves|moon|1 when the moon is out\n".replace("/game_moves", "/daemon/moves_d"))
    g.put("/daemon/moves_d.c", 'int dance(object m, object foe, string rest) { tell_room(environment(m), capitalize(m->short()) + " dances.\\n"); return 2; }\nint moon(object m, object foe) { return 1; }\n')
    for k, v in (("tactics_step_seconds", 1), ("tactics_hide_seconds", 3), ("escape_fails_one_in", 0), ("npc_skill_damage_percent", 0), ("critical_one_in", 0)): g.setting(k, v, "/etc/rules.txt")
    g.setting("round_ms", 500)
    g.data_ok()
    g.start()
    b = g.player("boss"); b.send("advance boss 25")
    go = lambda name: b.send(f"goto {R}{name}")
    def wait(who, text, secs=12, out=""):
        end = time.time() + secs
        while time.time() < end and text not in out: out += who.read(0.3)
        return out

    go("one"); out = wait(b, "close in", out=b.send("kill warg"))
    g.check("two of a pack surround their foe", "circles round behind" in out, out)
    def walk(way, name):        # (they hold on to you now and then)
        for _ in range(40):
            b.send(way, 0.3)
            if name in b.send("look", 0.3): return
    walk("east", "Two"); out = wait(b, "has come after")
    g.check("who runs away is followed", "hurries in" in out and "has come after Boss" in out, out)
    walk("east", "Three"); walk("east", "Four")
    wait(b, "nothing", 3); go("lane"); time.sleep(9)
    out = go("one"); g.check("but not for ever: they are home again", out.lower().count("warg") >= 2, out)
    go("one"); b.send("kill warg"); wait(b, "close in", 4)
    walk("up", "Chapel")
    out = b.read(4); g.check("nobody is followed into a safe place", "has come after" not in out and "warg" not in b.send("look").lower(), out)

    for name in ("fort", "path"): go(name)
    go("camp"); out = wait(b, "runs for help", out=b.send("kill sneak"))
    g.check("a coward that is hurt runs for help", "turns and runs for help" in out, out)
    out = wait(b, "a brute hits you", 15) + b.read(2); g.check("and comes back with two others", out.lower().count("brute has come after") == 2, out)
    b.send("advance boss 25"); go("yard"); out = wait(b, "joins the fight", out=b.send("kill thug"))
    g.check("a call brings who stands by, as many as the row says", "calls for help" in out and out.count("joins the fight") == 1, out)

    go("nook"); out = wait(b, "flees", out=b.send("kill mouse"))
    g.check("one that loses flees", "flees" in out and "mouse" not in b.send("look").lower(), out)
    go("den"); b.send("kill bear"); b.read(1); go("four"); time.sleep(3)
    out = wait(b, "attacks you", out=go("den")); g.check("one that bears a grudge knows you again", "has not forgotten" in out and "attacks you" in out, out)
    go("tower"); out = wait(b, "out of reach", out=b.send("kill witch")) + b.send("tactics witch")
    g.check("a caster steps back", "steps back, out of reach" in out, out)
    g.check("the staff see what each move is worth", "fight effect self apart" in out and "65" in out and "not for" in out, out)
    go("ward"); out = wait(b, "uses heal", out=b.send("kill soldier"))
    g.check("a healer heals its own", "priest uses heal" in out, out)
    g.check("and a protector stands before them", "steps in front of a soldier" in wait(b, "steps in front", out=out), out)

    # a party: the mage is the one to hit, until the guardian taunts
    c = g.player("mia", cls="mage"); b.send("summon mia"); go("hall"); b.send("summon mia")
    b.send("kill captain"); c.send("kill captain"); out = wait(b, "turns on Mia"); g.check("a cunning one goes for the caster", "turns on Mia" in out, out)
    time.sleep(1); out = b.send("taunt captain") + wait(b, "turns on Boss", 3); g.check("but a taunt works", "turns on Boss" in out, out)
    c.send("out")

    go("nest"); out = wait(b, "screeches", out=b.send("kill harpy")); g.check("a monster may have a move of its own", "screeches loud!" in out, out)
    go("plain"); out = b.send("tactics sheep"); g.check("one without a style says so", "no style of its own" in out and "cunning" in out, out)
    out = b.send("tactics sheep showof"); g.check("a style must be there", "The styles are" in out, out)
    b.send("tactics sheep showoff"); out = wait(b, "dances", out=b.send("kill sheep")); g.check("styles, moves and numbers of the game's own work", "sheep dances" in out, out)
    d = g.player("gus"); b.send("advance gus 10"); go("wool"); b.send("summon gus"); b.send("guard gus"); out = d.send("guard boss") + d.send("kill goat", 5)
    g.check("two who guard each other each take a share, once", out.count("takes half of the blow") >= 2 and "goat hits you" in out, out)
    d.send("quit")
    b.send("medit new rook"); out = b.send("medit rook tactics pack, grudge"); g.check("the monster editor knows them", "Done" in out or "done" in out.lower(), out)
    g.check("and writes them", 'set_tactics("pack,grudge");' in g.read("/area/built/mob/rook.c"), g.read("/area/built/mob/rook.c"))
    g.check("but only styles that there are", "The styles are" in b.send("medit rook tactics pakc"))

    g.setting("tactics", "off", "/etc/rules.txt"); b.send("update /obj/rules"); b.send("advance boss 25"); go("tower")
    g.check("one setting switches it all off", "no style of its own" in b.send("tactics witch"))

    # what the checker says
    g.put("/game/etc/tactics.txt", "a|fite|flee|60|0\na|fight|fly|60|0\na|fight|flee|if(hpp, 1, 0)|0\na|fight|effect foe sadness 3 1 -|60|0\na|fight|say no_such_text|60|0\na|fight|use taunt foe|60|0\n")
    mob("wrong", "wrong", 'set_tactics("grudgee"); add_tactic("fight", "use nothing foe", "60", 1);')
    out = subprocess.run([sys.executable, "tools/check_data.py", g.lib], capture_output=True, text=True).stdout
    for text in ("'fite' is not fight", "no move 'fly'", "unknown name hpp", "'sadness' is not an effect", "no_such_text", "no monster uses it", "is it grudge?", "no such skill"): g.check(f"the checker: {text}", text in out, out)
    code = g.finish()
sys.exit(code)
