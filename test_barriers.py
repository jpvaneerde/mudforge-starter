"""Doors, gates and a room's own no hold for whoever flees or recalls too, a room can hold on to people, and signing out is no way to be rid of a
wait, a poison or a burnt torch (keep_waits, keep_effects and keep_fuel in rules.txt)."""
import re, socket, sys, time
from testworld.play import Game, Player

P, PORT = "/area/testworld/", 4391


def room(name, *lines, code=""):
    return 'inherit "std/room";\nvoid create() {\n    set_short("%s");\n%s}\n%s' % (name, "".join(f"    {l}\n" for l in lines), code)


def back(name, game):
    """signs in again"""
    p = Player.__new__(Player)
    p.s = socket.create_connection(("127.0.0.1", game.port))
    p.s.settimeout(0.1)
    p.read(0.5)
    p.send(name, 0.5)
    p.hello = p.send("correcthorse", 1.2)
    return p


def world(g):
    g.setting("quit_drop", "none", "/etc/rules.txt")
    g.setting("escape_fails_one_in", "0", "/etc/rules.txt")
    g.put("/game/etc/skills.txt", "flee|*|1|0|0|escape a fight|\nzap|*|1|1|600|a small blow|\npox|*|1|1|1|poison yourself|\nhomeward|*|1|1|1|go home|\n"
          "shine|*|1|1|1|give light|\n")
    g.put("/game/etc/skill_effects.txt", "zap|foe|dmg 1||\npox|self|give poison 300 1||\nhomeward|self|recall||\nshine|self|give light 300 1||\n")
    g.put(P + "mob/ox.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("an ox", "ox", 1); set_mod("hp", 3000); set_mod("damage", 0); }\n')
    g.put(P + "mob/hare.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a hare", "hare", 1); set_mod("hp", 3000); set_mod("damage", 0); flee_below = 1000000; }\n')
    ox, inn = f'add_spawn("{P}mob/ox", 1);', P + "room/inn"
    g.put(P + "room/locked.c", room("Locked", f'add_exit("east", "{inn}");', 'add_door("east", "locked", "k");', ox))
    g.put(P + "room/gated.c", room("Gated", f'add_exit("east", "{inn}");', 'add_gate("east", "villagers", 5000, "The guards say no.");', f'add_spawn("{P}mob/hare", 1);'))
    g.put(P + "room/cell.c", room("Cell", f'add_exit("east", "{inn}");', ox, code='''string may_move(object who, string way, string path) { return "A wall of air."; }
string may_recall(object who, string path) { return "The cell holds you."; }
string may_rest(object who) { return "No bench here."; }
string may_sleep(object who) { return "Far too cold."; }
'''))
    g.put(P + "room/keep.c", room("Keep", code='string may_quit(object who) { return "Not from here."; }\n'))
    g.put(P + "mob/brute.c", 'inherit "std/foe";\nvoid create() { ::create(); setup("a brute", "brute", 1); set_mod("hp", 3000); set_mod("damage", 14); }\n')
    g.put(P + "room/pit.c", room("Pit", f'add_exit("east", "{inn}");', f'add_exit("old mine", "{P}room/trap");', 'add_door("east", "locked", "k");', f'add_spawn("{P}mob/brute", 1);'))
    # one way is shut, the other is open: they always take that one
    g.put(P + "room/two.c", room("Two ways", f'add_exit("east", "{inn}");', f'add_exit("old mine", "{P}room/trap");', 'add_door("east", "closed", 0);', ox,
                                 code='void on_leave(object who, mixed to) { tell_room(this_object(), "LEAVE to " + to + "\\n"); }\n'))
    g.put(P + "room/trap.c", room("Trap", 'set_long("A hole with spikes.\\n");', f'add_exit("back", "{P}room/two");', code='void on_enter(object who, object from) { tell_object(who, "SNAP from " + (from ? file_name(from) : "nowhere") + "\\n"); }\n'))
    g.put(P + "room/dim.c", room("Dim cave", 'set_prop("dark", 1);', f'add_exit("up", "{P}room/trap");'))
    g.put(P + "room/top.c", room("Top", f'add_exit("down", "{P}room/dim");'))
    g.put(P + "item/taper.c", 'inherit "std/torch";\nvoid create() { ::create(); set_short("a taper"); set_ids(({ "taper" })); set_fuel(12); }\n')


def main():
    with Game(PORT) as g:
        world(g)
        g.data_ok()
        g.start(MUD_IP_PER_MINUTE="900")
        boss, anna = g.player("boss"), g.player("anna")

        def to(who, where):
            boss.send(f"goto {P}room/{where}", 0.3)
            boss.send("summon " + who, 0.4)

        # ---------- running away ----------
        for where, way in (("locked", "a locked door"), ("cell", "a room that says no")):
            to("anna", where)
            anna.send("kill ox")
            saw = anna.send("flee")
            g.check("nobody flees through " + way, "nowhere to run" in saw and "You flee" not in saw, saw)
        to("anna", "gated")
        anna.send("kill hare", 5)
        saw = anna.send("flee") + anna.send("look")
        g.check("nor through a gate that is shut to them, and a monster stays too", "You flee" not in saw and "A hare" in saw, saw)
        to("anna", "two")
        anna.send("kill ox")
        boss.read(0.3)
        saw = anna.send("flee")
        g.check("they take the way that is open", "You flee old mine to Trap" in saw, saw)
        g.check("they see where they are, and the room knows they came", "spikes" in saw and saw.count("SNAP from " + P + "room/two") == 1, saw)
        saw = boss.read(0.5)
        g.check("the room they left knows that too", "LEAVE to " + P + "room/trap" in saw, saw)
        to("anna", "pit")
        anna.send("wimpy 50")
        saw = anna.send("kill brute", 0.5)
        while "You flee" not in saw and "fall" not in saw and len(saw) < 4000:
            saw += anna.read(0.5) or "."
        saw += anna.read(0.5)
        g.check("wimpy does the same, on its own", "You flee old mine to Trap" in saw and "spikes" in saw and "SNAP" in saw, saw)
        anna.send("wimpy off")
        boss.send("restore anna")

        # ---------- summoned: who is moved sees the place ----------
        boss.send(f"goto {P}room/trap")
        anna.read(0.3)
        saw = boss.send("summon anna")
        hers = anna.read(0.5)
        g.check("who is called to a room sees it, not who calls", "spikes" in hers and "spikes" not in saw, hers + " BOSS " + saw)

        # ---------- a leader does not lend eyes ----------
        carl = g.player("carl")
        to("anna", "top"), to("carl", "top")
        anna.send("invite carl"), carl.send("join anna"), carl.send("follow anna")
        carl.read(0.3)
        anna.send("down")
        saw = carl.read(0.5)
        g.check("a follower sees no more in the dark than anyone", "You follow" in saw and "Dim cave" not in saw and "dark" in saw.lower(), saw)

        # ---------- a room that holds on to people ----------
        to("anna", "cell")
        for line, said in (("recall", "The cell holds you."), ("homeward", "The cell holds you."), ("rest", "No bench here."), ("sleep", "Far too cold."), ("east", "A wall of air.")):
            saw = anna.send(line)
            g.check(f"a room may refuse '{line}'", said in saw, saw)
        saw = anna.send("look")
        g.check("and they are still there", "Cell" in saw, saw)
        saw = anna.send("quit", 1)
        g.check("they may sign out", "Goodbye" in saw, saw)
        anna = back("anna", g)
        g.check("and come back in the cell", "Cell" in anna.hello, anna.hello)
        to("anna", "keep")
        saw = anna.send("quit", 1)
        g.check("a room may refuse 'quit' too", "Not from here." in saw and "Goodbye" not in saw, saw)
        boss.send("goto " + P + "room/village_square"), boss.send("summon anna")
        saw = anna.send("recall")
        g.check("elsewhere recall works as ever, and the refusal cost no wait", "must wait" not in saw and "holds you" not in saw, saw)
        anna.send("quit", 1)
        anna = back("anna", g)
        g.check("and they come back at home", "Cell" not in anna.hello, anna.hello)

        # ---------- signing out ----------
        to("anna", "locked")
        anna.send("kill ox")
        anna.send("zap")
        saw = anna.send("zap")
        g.check("zap has a wait", "can't use zap" in saw, saw)
        boss.send(f"goto {P}room/dim"), boss.send("summon anna")
        anna.send("shine")
        boss.send(f"giveitem anna {P}item/taper")
        anna.send("light taper", 6)
        anna.send("douse taper")
        anna.send("quit", 1)
        time.sleep(1)
        anna = back("anna", g)
        to("anna", "dim")
        anna.read(0.3)
        saw = anna.send("look")
        g.check("a spell on them goes on after signing in", "Dim cave" in saw, saw)
        start = time.time()
        saw = anna.send("light taper", 0.2)
        while "sputters" not in saw and time.time() - start < 14:
            saw += anna.read(0.2)
        g.check("a taper burns on from where it was", 3 < time.time() - start < 9, f"{time.time() - start} {saw}")
        to("anna", "locked")
        anna.send("kill ox")
        saw = anna.send("zap")
        g.check("a wait goes on after signing in", "can't use zap" in saw, saw)
        failed = g.finish()

    # ---------- a game that wants a fresh start ----------
    with Game(PORT) as g:
        world(g)
        for key in ("keep_waits", "keep_effects", "keep_fuel"):
            g.setting(key, "off", "/etc/rules.txt")
        g.setting("flee_through_doors", "on", "/etc/rules.txt")
        g.data_ok()
        g.start(MUD_IP_PER_MINUTE="900")
        boss, anna = g.player("boss"), g.player("anna")
        boss.send(f"goto {P}room/locked"), boss.send("summon anna")
        anna.send("kill ox"), anna.send("zap"), anna.send("shine")
        boss.send("goto " + P + "room/village_square"), boss.send("summon anna")
        anna.send("quit", 1)
        anna = back("anna", g)
        boss.send(f"goto {P}room/dim"), boss.send("summon anna")
        anna.read(0.3)
        saw = anna.send("look")
        g.check("keep_effects off: the spell is gone", "Dim cave" not in saw, saw)
        boss.send(f"goto {P}room/locked"), boss.send("summon anna")
        anna.send("kill ox")
        saw = anna.send("zap")
        g.check("keep_waits off: no wait", "can't use zap" not in saw, saw)
        saw = anna.send("flee")
        g.check("flee_through_doors on: a locked door is no hindrance", "You flee east" in saw, saw)
        failed |= g.finish()
    return failed


sys.exit(main())
