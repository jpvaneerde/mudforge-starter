"""A player's name, save and secrets are no business of a wizard's code; mistakes in it are found in its own file; staff who go unseen cannot be
found by name; what the staff changes is saved at once; and in the dark there is nothing to read."""
import glob, re, socket, sys, time
from testworld.play import Game, Player

P, PORT = "/area/testworld/", 4397
CALLS = [("hash", 'write("GOT " + dump_value(p->query_save()) + "\\n")'), ("name", 'p->set_short("Boss")'), ("ids", 'p->set_ids(({ "boss" }))'), ("looks", 'p->set_long("The administrator.")'),
         ("use", 'p->set_use("say", "@x")'), ("rot", "p->lie(1)"), ("potion", 'p->potion_used("x", "y")'), ("effect", 'p->add_effect("wall", "x", 3, 0)'), ("weapon", 'p->set_weapon("a sword")'),
         ("number", "p->set_short(5)"), ("bless", 'p->add_effect("wall", 50, 3, 0)'), ("heal", "p->restore_health(5)"), ("list", 'p->set_ids("boss")'), ("room", '"/daemon/message_d"->send_room("/wizards/eve/rooms/home", "use_seen", ({ "Eve", "a bell" }), 0)'), ("chat", '"/obj/chat"->query_channels()'),
         ("gift", 'p->receive(clone_object("/wizards/eve/gift"))'), ("steal", 'this_player()->receive(present("torch", p))')]


def back(name, port):
    p = Player.__new__(Player)
    p.s = socket.create_connection(("127.0.0.1", port))
    p.s.settimeout(0.1)
    p.read(0.5), p.send(name, 0.5)
    p.hello = p.send("correcthorse", 1.2)
    return p


def main():
    with Game(PORT) as g:
        g.setting("quit_drop", "none", "/etc/rules.txt")
        g.put("/wizards/eve/probe.c", 'inherit "std/object";\nvoid create() { set_short("a probe"); set_ids(({ "probe" })); }\nvoid init() { add_action("go", "probe"); }\nint go(string a) {\n    object p = find_player("anna");\n'
              '    string e;\n    switch (a) {\n' + "".join(f'    case "{n}": e = catch({c}); break;\n' for n, c in CALLS) + '    case "loud": p->potion_used("x", "y"); break;\n    }\n    write((e || "done") + "\\n");\n    return 1;\n}\n')
        g.put("/wizards/eve/gift.c", 'inherit "std/object";\nvoid create() { set_short("a pebble"); set_ids(({ "pebble" })); }\n')
        g.put(P + "room/murk.c", f'inherit "std/room";\nvoid create() {{ set_short("Murk"); set_prop("dark", 1); add_detail("sign", "Keep out."); add_exit("up", "{P}room/inn"); add_exit("crack", "{P}room/inn"); hide_exit("crack", "sign"); }}\n')
        # slips in the tables that the game itself tells of
        g.put("/game/systems/vanity/vanity.txt", "title|Wanderer|x8\n"), g.put("/game/systems/factions/factions.txt", "kind|rat|village|much\n")
        g.put("/game/etc/directions.txt", "north|suoth|n|0|-1\n"), g.put("/game/systems/crafting/recipes.txt", "healing potion|1|herb=2|1|alchemy|/area/demo/item/healing_potion|brewing\n")
        g.start(MUD_IP_PER_MINUTE="900")
        boss, anna, carl, eve = g.player("boss"), g.player("anna"), g.player("carl"), g.player("eve")

        def says(p, what, line, *words, but=(), secs=0.6):
            saw = p.send(line, secs)
            g.check(what, all(w in saw for w in words) and not any(b in saw for b in but), saw)
            return saw

        boss.send("vanity list"), boss.send("recipes"), boss.send("reputation")
        says(boss, "'errors' names the file and the line of a slip in a table", "errors", "/game/systems/vanity/vanity.txt:1: Wanderer: the price 'x8'", "/game/etc/directions.txt:1: north: its opposite 'suoth'",
             "/game/systems/crafting/recipes.txt:1: healing potion: 'brewing' is not a profession", "/game/systems/factions/factions.txt:1: rat: the change 'much'")
        says(boss, "and such a title is not sold for next to nothing", "vanity list", but=("Wanderer",))
        # ---------- a promotion outlives a crash ----------
        boss.send("promote eve wizard"), boss.send("setgold anna 321"), boss.send(f"giveitem anna {P}item/torch", 1)
        time.sleep(1)
        g.process.kill(), g.process.wait()
        g.start(MUD_IP_PER_MINUTE="900")
        boss, anna, carl, eve = [back(n, g.port) for n in ("boss", "anna", "carl", "eve")]
        says(eve, "a promotion outlives a crash", "goto home", "Workshop")
        says(anna, "so does what the staff gave", "score", "gold 321")

        # ---------- a wizard's code and a player, in the wizard's own room ----------
        eve.send("clone /wizards/eve/probe")
        boss.send("goto /wizards/eve/rooms/home"), boss.send("summon anna"), eve.read(0.3)
        says(eve, "nothing of a player's save", "probe hash", "GOT ([ ])", but=("argon",))
        for name in ("name", "ids", "looks", "use", "rot"):
            says(eve, f"who a player is cannot be changed ({name})", "probe " + name, "cannot change who a player is")
        for name, words in (("potion", "argument 2 of potion_used() should be a number"), ("effect", "argument 2 of add_effect() should be a number"), ("weapon", "argument 1 of set_weapon() should be an object"),
                            ("number", "argument 1 of set_short() should be a text"), ("list", "argument 1 of set_ids() should be an array")):
            says(eve, f"a wrong kind of value is refused ({name})", "probe " + name, words)
        says(eve, "what is allowed still works", "probe bless", "done")
        says(eve, "and healing", "probe heal", "done")
        says(eve, "a room can be given by its path", "probe room", "Eve uses a bell.", "done")
        says(eve, "the channels do not mind who is first", "probe chat", "done")
        says(eve, "a thing of the wizard's own is handed over", "probe gift", "done")
        says(anna, "and arrives", "inventory", "a pebble", "torch")
        says(eve, "a thing of a player's is not", "probe steal", but=("done",))
        says(anna, "it is where it was", "inventory", "torch")
        eve.send("probe loud")
        saw = boss.send("errors")
        g.check("the staff read whose code it was, and the line", "/wizards/eve/probe" in saw and "potion_used" in saw, saw)
        boss.send(f"goto {P}room/village_square"), boss.send("summon anna"), boss.send("summon carl"), carl.read(0.3)
        says(eve, "outside the wizard's rooms nothing is handed over", "probe gift", but=("done",))
        says(carl, "she is still herself", "look", "Anna")
        saw = anna.send("quit", 1)
        g.check("and can be saved", "Goodbye" in saw, saw)
        anna = back("anna", g.port)

        # ---------- unseen staff ----------
        boss.send("invis"), boss.send(f"goto {P}room/village_square"), boss.send("summon anna"), carl.read(0.3)
        for line in ("look boss", "kill boss", "consider boss", "invite boss", "trade boss", "bow boss", "tell boss hi", "give torch to boss"):
            says(carl, f"'{line}' finds nobody", line, but=("Nothing special", "pvp", "your level", "You invite", "You ask", "You bow", "Sent"))
        says(carl, "finger tells no more than of anyone who is away", "finger boss", but=("online now",))
        boss.send("tell carl psst"), carl.read(0.3)
        says(carl, "who is spoken to can answer", "reply yes?", "Sent")
        saw = boss.read(0.4)
        g.check("and it arrives", "Carl tells you: yes?" in saw, saw)
        saw = eve.send("finger boss")
        g.check("the staff see who is there", "online now" in saw, saw)
        boss.send("vis")
        says(carl, "seen again", "consider boss", "your level")

        # ---------- the dark ----------
        boss.send(f"goto {P}room/murk"), boss.send("summon anna"), anna.read(0.3)
        says(anna, "nothing to read in the dark", "look sign", "dark", but=("Keep out", "You find"))
        says(anna, "but what you carry", "look torch", but=("pitch dark",))
        anna.send("light torch")
        says(anna, "with a light there is", "look sign", "Keep out.", "You find a way: crack.")
        # ---------- a wizard sees what went wrong in their own code, and only that ----------
        # (eve's probe has failed above; carl is no wizard)
        saw = eve.send("errors")
        g.check("a wizard sees the errors of their own code", "/wizards/eve/" in saw or "wizard eve was at work" in saw, saw)
        boss.send("promote anna wizard"), anna.read(0.4)
        saw = anna.send("errors")
        g.check("and not those of another", "eve" not in saw and "No problems" in saw, saw)
        says(carl, "a player has no such command", "errors", "What?")
        errors = [l for l in g.errors().split("\n") if l and "/wizards/eve/probe" not in l and "/daemon/data_d: /game/" not in l]
        g.check("no other errors", not errors, "\n".join(errors))
        print("FAILED:" if g.failed else "ALL PASSED", g.failed or "")
        return 1 if g.failed else 0


sys.exit(main())
