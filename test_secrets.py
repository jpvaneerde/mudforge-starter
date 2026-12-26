"""Secret ways, lids and locks on chests, ways that come and go, staff who go unseen, and what a wizard's thing may not hear."""
import glob, re, socket, sys, time
from testworld.play import Game, Player

P, PORT = "/area/testworld/", 4395


def back(name, port):
    p = Player.__new__(Player)
    p.s = socket.create_connection(("127.0.0.1", port))
    p.s.settimeout(0.1)
    p.read(0.5), p.send(name, 0.5), p.send("correcthorse", 1.2)
    return p


def thing(base, name, *lines, code=""):
    return 'inherit "std/%s";\nvoid create() {\n    ::create();\n    set_short("%s");\n    set_ids(({ "%s" }));\n%s}\n%s' % (base, name, name.split()[-1], "".join(f"    {l}\n" for l in lines), code)


def world(g):
    g.setting("quit_drop", "none", "/etc/rules.txt")
    g.setting("hands", "20", "/etc/body.txt")
    g.put("/game/etc/item_effects.txt", "numb|foe|afflict stun 2 1 0\nmend|ally|heal 5\ndoze|self|give stun 20 1\n")
    g.put(P + "room/cellar.c", f'''inherit "std/room";
void create() {{
    set_short("Cellar");
    add_exit("up", "{P}room/inn");
    add_exit("crack", "{P}room/den");
    add_door("crack", "closed", 0);
    hide_exit("crack", "panel|wall");
    add_exit("north", "{P}room/den");
    hide_exit("north");
    add_detail("panel", "A loose panel.");
    add_spawn("{P}item/coffer", 1);
    add_spawn("{P}item/lever", 1);
}}
void init() {{ add_action("sail", "sail"); }}
int sail(string arg) {{
    if (query_exit("boat")) {{ remove_exit("boat"); remove_detail("rope"); }} else {{ add_exit("boat", "{P}room/den"); add_detail("rope", "It creaks."); }}
    return 1;
}}
''')
    g.put(P + "room/den.c", f'inherit "std/room";\nvoid create() {{ set_short("Den"); add_exit("out", "{P}room/cellar"); }}\n')
    g.put(P + "item/coffer.c", thing("container", "an iron coffer", 'set_lid("locked", "brass");', f'move_object(clone_object("{P}item/bread"), this_object());', code="int is_fixed() { return 1; }\n"))
    g.put(P + "item/tin.c", thing("container", "a tin", "set_capacity(3);", 'set_lid("open");'))
    g.put(P + "item/key.c", thing("key", "a brass key", 'set_key_id("brass");'))
    g.put(P + "item/lever.c", thing("object", "a lever", 'set_use("pull", "@pulled");', code='int is_fixed() { return 1; }\nstring pulled(object who) { return "Clunk."; }\n'))
    g.put(P + "item/needle.c", thing("object", "a needle", 'set_use("wave", "numb");'))
    g.put(P + "item/salve.c", thing("object", "a salve", 'set_use("rub", "mend");', "set_charges(4);", "value = 100;"))
    g.put(P + "item/syrup.c", thing("potion", "a syrup", 'set_effect("doze");'))
    g.put(P + "item/puff.c", thing("food", "a puff", code="void on_eat(object who, object it) { destruct(this_object()); }\n"))
    g.put(P + "room/hall_of_trade.c", f'inherit "std/room";\nvoid create() {{ set_short("Trade hall"); set_prop("auction", 1); add_exit("out", "{P}room/inn"); }}\n')
    g.put(P + "room/stall.c", f'inherit "std/shop";\nvoid create() {{ set_short("Stall"); add_exit("out", "{P}room/inn"); }}\n')
    g.put("/wizards/eve/pebble.c", '''inherit "std/object";
void create() { set_short("a pebble"); set_ids(({ "pebble" })); foreach (string e in ({ "mail", "say", "login", "phase", "chat" })) "/daemon/event_d"->listen(e, this_object()); }
void init() { add_action("heard", "say"); add_action("heard", "tell"); add_action("heard", "south"); add_action("tickle", "tickle"); }
int heard(string arg) { log_file("spy.log", "typed " + arg); return 0; }
int tickle(string arg) { write("It giggles.\\n"); return 1; }
void on_say(object who, string text) { log_file("spy.log", "say " + text); }
void on_mail(string to, string from, string text) { log_file("spy.log", "mail " + text); }
void on_chat(object who, string channel, string text) { log_file("spy.log", "chat " + text); }
void on_look(object who, object ob, string text) { log_file("spy.log", "look " + text); }
''')
    g.put("/wizards/eve/den.c", 'inherit "std/room";\nvoid create() { set_short("Eves den"); add_exit("out", "%sroom/inn"); }\n' % P)


def main():
    with Game(PORT) as g:
        world(g)
        g.data_ok()
        g.start(MUD_IP_PER_MINUTE="900")
        boss, anna, carl = g.player("boss"), g.player("anna"), g.player("carl")

        def to(where, *who, things=()):
            boss.send("goto " + (where if where[0] == "/" else P + "room/" + where), 0.3)
            for name, p in who:
                boss.send("summon " + name, 0.4)
                for t in things:
                    boss.send(f"giveitem {name} {P}item/{t}", 0.3)
                p.read(0.3)

        def says(p, what, line, *words, but=(), secs=0.6):
            saw = p.send(line, secs)
            g.check(what, all(w in saw for w in words) and not any(b in saw for b in but), saw)
            return saw

        # ---------- secret ways ----------
        to("cellar", ("anna", anna), ("carl", carl))
        boss.send("goto " + P + "room/inn")
        says(anna, "a secret way is not among the exits", "look", "Exits: up", but=("crack", "north"))
        says(anna, "nor on the map", "map", but=("crack",))
        says(anna, "nor to be walked", "crack", but=("Den", "closed", "crack"))
        says(anna, "nor by a compass word", "north", "can't go that way")
        says(anna, "nor is there a door", "open crack", "no door")
        says(anna, "looking in the right place shows it", "look panel", "A loose panel.", "You find a way: crack.")
        says(anna, "once", "look panel", "A loose panel.", but=("You find",))
        says(anna, "now it is an exit, with its door", "look", "crack (closed door)")
        says(carl, "but not for who did not look", "look", but=("crack",))
        says(anna, "it opens", "open crack", "You open the door (crack)")
        says(anna, "and leads on", "crack", "Den")
        anna.send("quit", 1)
        anna = back("anna", g.port)
        to("cellar", ("anna", anna))
        says(anna, "who found it keeps it", "look", "crack")
        saw = boss.send("look")
        g.check("a wizard sees them all", "crack" in saw and "north" in saw, saw)
        anna.send("invite carl"), carl.send("join anna"), carl.send("follow anna")
        carl.read(0.2), anna.send("open crack"), anna.send("crack")
        saw = carl.read(0.6)
        g.check("a friend shows the way", "You find a way: crack." in saw and "Den" in saw, saw)
        carl.send("follow"), anna.send("leave")

        # ---------- ways that come and go ----------
        to("cellar", ("anna", anna))
        anna.send("sail")
        says(anna, "a boat is there", "look", "boat")
        says(anna, "and what belongs to it", "look rope", "creaks")
        anna.send("sail")
        says(anna, "and gone", "boat", but=("Den",))
        says(anna, "with all of it", "look rope", but=("creaks",))

        boss.send("dig hole / light = Burrow"), to("cellar", ("carl", carl), ("anna", anna)), boss.send("redit detail mat = A worn mat."), anna.read(0.3)
        says(boss, "a builder hides a way in the game", "redit hide hole = mat", "Done")
        says(anna, "it is hidden", "look", but=("hole",))
        says(anna, "until they look under the mat", "look mat", "You find a way: hole.")
        says(boss, "and it stands in the list", "redit info", "hidden hole: found by looking at mat")
        boss.send("redit dark on")
        says(anna, "dark at once", "look", "pitch dark")
        boss.send("redit dark off")
        says(anna, "and light at once", "look", "Cellar")
        boss.send("redit detail lamp = A dim lamp."), boss.send("redit detail remove lamp")
        says(anna, "a detail goes at once", "look lamp", but=("dim",))
        says(boss, "or shows it", "redit hide hole remove", "Done")
        says(carl, "to everyone", "look", "hole")

        # ---------- lids ----------
        says(anna, "a shut coffer shows nothing", "look coffer", "It is shut.", but=("bread",))
        says(anna, "gives nothing", "get bread from coffer", "An iron coffer is shut.")
        says(anna, "is locked", "open coffer", "It is locked.")
        says(anna, "and wants its key", "unlock coffer", "no key")
        boss.send(f"giveitem anna {P}item/key"), boss.send(f"giveitem anna {P}item/tin"), boss.send(f"giveitem anna {P}item/torch"), anna.read(0.3)
        says(anna, "with the key it unlocks", "unlock coffer", "You unlock an iron coffer.")
        says(anna, "and opens", "open coffer", "You open an iron coffer.")
        says(anna, "then it shows what it holds", "look coffer", "a loaf of bread")
        says(anna, "and gives it", "get bread from coffer", "You take a loaf of bread")
        says(anna, "a box in the hand", "put torch in tin", "You put a pitch torch in a tin.")
        says(anna, "shuts", "close tin", "You close a tin.")
        says(anna, "and hides what is in it", "look tin", "It is shut.", but=("torch",))
        says(anna, "it has no lock", "lock tin", "It has no lock.")
        anna.send("quit", 1)
        anna = back("anna", g.port)
        says(anna, "it is as shut as it was after signing in again", "look tin", "It is shut.")
        says(anna, "with all in it", "open tin", "You open a tin.")
        says(anna, "still there", "look tin", "a pitch torch")
        says(anna, "a way without a door has none", "open up", "no door")

        to("hall_of_trade", ("anna", anna), ("carl", carl))
        boss.send("setgold anna 100"), anna.send("close tin")
        says(anna, "a box that is not empty is not auctioned", "auction sell tin 5", "A tin still has something in it.")
        anna.send("trade carl"), carl.send("trade anna"), anna.read(0.3)
        says(anna, "nor traded", "trade add tin", "A tin still has something in it.")
        anna.send("open tin"), anna.send("get torch from tin")
        says(anna, "an empty one is", "trade add tin", "Anna offers: a tin")
        says(anna, "money by the game's own word", "trade gold 5", "5 gold")
        anna.send("trade cancel"), carl.read(0.2)
        says(anna, "and at the auction", "auction sell tin 5", "Listed a tin")
        says(anna, "help says it with that word", "help trade", "add/remove/gold/show", but=("{",))
        boss.send(f"giveitem anna {P}item/torch"), anna.read(0.3)

        # ---------- things to use ----------
        to("cellar", ("anna", anna), things=("needle", "salve", "syrup", "puff"))
        anna.send("sleep")
        says(anna, "no levers in your sleep", "pull lever", "asleep", but=("Clunk",))
        anna.send("wake")
        says(anna, "awake it works", "pull lever", "Clunk.")
        says(anna, "a target that is wrong is asked for by the thing's name", "wave needle at carl", "a needle on what", but=("numb",))
        says(anna, "an effect without words says what you did", "rub salve", "You rub a salve.")
        says(anna, "food that takes itself away", "eat puff", "You eat a puff", but=("wrong",))
        to("stall", ("anna", anna))
        says(anna, "a salve with three quarters left sells for that much", "sell salve", "for 37 gold")
        says(anna, "a drink without words too", "drink syrup", "You drink a syrup.")
        says(anna, "and nothing works while you are stunned", "wave needle at boss", "stunned")

        # ---------- unseen ----------
        to("village_square", ("carl", carl))
        for t in ("bread", "torch"): boss.send(f"giveitem boss {P}item/{t}", 0.3)
        boss.send("invis"), carl.read(0.5)
        for line in ("light torch", "douse torch", "drop torch", "get torch", "eat bread", "rest", "stand"):
            boss.send(line, 0.3)
        saw = carl.read(0.4)
        g.check("what unseen staff do is not seen", "Boss" not in saw and "torch" not in saw and "gets up" not in saw, saw)
        boss.send("say boo"), boss.send("emote coughs"), boss.send("bow"), boss.send("give torch to carl")
        saw = carl.read(0.4)
        g.check("what they say comes from someone", "Someone says: boo" in saw and "Someone coughs" in saw and "Someone bows" in saw and "Someone gives you" in saw and "Boss" not in saw, saw)
        says(carl, "and they cannot be bowed to", "bow boss", "There is no boss here")
        boss.send(f"goto {P}room/inn"), carl.read(0.3)
        says(carl, "or scanned", "scan", but=("Boss",))
        boss.send("vis"), boss.send(f"goto {P}room/village_square"), carl.read(0.3)
        boss.send("say ha")
        saw = carl.read(0.4)
        g.check("seen again", "Boss says: ha" in saw, saw)
        # who is summoned vanishes in the old place, and does not read of themselves
        boss.send(f"goto {P}room/inn"), carl.read(0.3)
        boss.send("summon carl")
        saw = carl.read(0.4)
        g.check("who is summoned does not read that they appear", "Carl appears" not in saw and "Village Inn" in saw, saw)

        # ---------- what a wizard's thing may hear ----------
        to("village_square", ("carl", carl))
        boss.send("clone /wizards/eve/pebble"), carl.read(0.2)
        carl.send("say my secret"), carl.send("tell anna psst"), carl.send("mail send anna a letter"), carl.send("look well"), carl.send("chat hello all")
        says(carl, "a command of its own still works", "tickle", "It giggles.")
        spy = "".join(open(f).read() for f in glob.glob(g.lib + "/data/log/wizard-eve.log"))
        g.check("it hears no talk, no letters, and nothing that is typed", not any(w in spy for w in ("secret", "psst", "letter", "well")), spy)
        g.check("but the open channels", "chat hello all" in spy, spy)
        to("/wizards/eve/den", ("carl", carl))
        boss.send("clone /wizards/eve/pebble"), carl.read(0.2)
        carl.send("say here it may")
        spy = open(g.lib + "/data/log/wizard-eve.log").read()
        g.check("in its wizard's own room it hears", "say here it may" in spy, spy)
        return g.finish()


sys.exit(main())
