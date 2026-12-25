"""Things to use (set_use, set_effect, item_effects.txt), what players do as events, questions that are asked once, and a nought that is a nought."""
import re, socket, sys, time
from testworld.play import Game, Player

P, PORT = "/area/testworld/", 4393


def room(name, *lines, code=""):
    return 'inherit "std/room";\nvoid create() {\n    set_short("%s");\n%s}\n%s' % (name, "".join(f"    {l}\n" for l in lines), code)


def thing(base, name, *lines, code=""):
    word = name.split()[-1]
    return 'inherit "std/%s";\nvoid create() {\n    ::create();\n    set_short("%s");\n    set_ids(({ "%s" }));\n%s}\n%s' % (base, name, word, "".join(f"    {l}\n" for l in lines), code)


def mob(name, *lines):
    return 'inherit "std/foe";\nvoid create() {\n    ::create();\n    setup("%s", "%s", 1);\n%s}\n' % (name, name.split()[-1], "".join(f"    {l}\n" for l in lines))


HEARD = ["say", "emote", "social", "open", "close", "lock", "unlock", "light", "douse", "eat", "drink", "rest", "stand", "sleep", "wake", "look", "put", "remove", "wear", "use", "ask"]


def world(g):
    g.setting("quit_drop", "none", "/etc/rules.txt")
    g.setting("escape_fails_one_in", "0", "/etc/rules.txt")
    g.setting("auction_fee_percent", "0", "/systems/auction/rules.txt" if "auction_fee_percent" in g.read("/systems/auction/rules.txt") else "/etc/rules.txt")
    g.put("/game/etc/skills.txt", "flee|*|1|0|0|escape a fight|\nfreebie|*|1|0|0|costs nothing|\nhomeward2|*|1|5|0|go home|\n")
    g.put("/game/etc/skill_effects.txt", "freebie|self|msgself Free as air.||\nhomeward2|self|recall||\n")
    g.put("/game/etc/item_effects.txt", "bang|foe|dmg 7\nruns|self|msgself Your feet itch.; flee\n")
    g.setting("hands", "20", "/etc/body.txt")
    inn = P + "room/inn"
    g.put(P + "room/ear.c", room("Ear", f'add_exit("east", "{inn}");', 'add_door("east", "closed", 0);', 'add_detail("sign", "A sign.");', 'set_prop("town", 1);',
                                 f'add_spawn("{P}mob/dove", 1);', code="".join(f'void on_{e}(object who, mixed a, mixed b) {{ tell_room(this_object(), "<{e} " + (objectp(a) ? a->short() : a) + (b ? " " + (objectp(b) ? b->short() : b) : "") + ">\\n"); }}\n' for e in HEARD)))
    g.put(P + "room/hush.c", room("Hush", code="".join(f'string may_{e}(object who, mixed a, mixed b) {{ return "NOT {e}."; }}\n' for e in HEARD if e not in ("stand", "wake", "look", "ask"))
                                  + f'void more() {{ add_exit("east", "{inn}"); add_door("east", "closed", 0); }}\n').replace('set_short("Hush");', 'set_short("Hush"); call_out("more", 0);'))
    g.put(P + "room/toll.c", room("Toll", f'add_exit("east", "{P}room/ear");', f'add_exit("west", "{P}room/ear");', f'add_spawn("{P}mob/dove", 1);', code='''int asked;
string may_move(object who, string way, string path) { if (!who->pay(5)) return "Pay."; return 0; }
string may_recall(object who, string path) { asked += 1; tell_room(this_object(), "<asked " + asked + ">\\n"); return "Held."; }
'''))
    g.put(P + "room/shop.c", f'inherit "std/shop";\nvoid create() {{ set_short("Shop"); set_prop("auction", 1); add_exit("east", "{inn}"); add_stock("{P}item/gift"); add_stock("{P}item/torch"); }}\n')
    g.put(P + "room/hall.c", room("Hall", f'add_spawn("{P}mob/ox", 1);', f'add_spawn("{P}item/lever", 1);', f'add_exit("east", "{P}room/ear");'))
    g.put(P + "mob/dove.c", mob("a dove", 'set_mod("damage", 0);', 'set_mod("xp", 0);', 'set_mod("gold", 0);', "set_long(\"White.\");"))
    g.put(P + "mob/ox.c", mob("an ox", 'set_mod("hp", 1000);', "hp = 5000;", "max_hp = 5000;", 'set_mod("damage", 0);'))
    g.put(P + "item/gift.c", thing("object", "a gift"))
    g.put(P + "item/scroll.c", thing("object", "a scroll", 'set_use("read", "bang");', "set_charges(2);"))
    g.put(P + "item/lever.c", thing("object", "a lever", 'set_use("pull,push", "@pulled");', "set_use_wait(600);", code='int is_fixed() { return 1; }\nstring pulled(object who, object at, string words) { return "Clunk, " + who->query_name() + "."; }\n'))
    g.put(P + "item/wand.c", thing("weapon", "a wand", 'set_use("wave", "bang");', "set_charges(1, 1);", "set_damage(1);"))
    g.put(P + "item/tonic.c", thing("potion", "a tonic", 'set_effect("strength");'))
    g.put(P + "item/cordial.c", thing("potion", "a cordial", 'set_effect("antidote");'))
    g.put(P + "item/cake.c", thing("food", "a cake", 'set_effect("strength");'))
    g.put(P + "item/shoes.c", thing("object", "winged shoes", 'set_use("use", "runs");'))
    g.put(P + "item/ring.c", thing("armour", "a cursed hat", 'slot = "head";', code='void on_wear(object who, object it) { if (it == this_object()) tell_object(who, "It tightens.\\n"); }\nstring may_remove(object who, object it) { return it == this_object() ? "It will not come off." : 0; }\n'))
    g.put("/wizards/eve/wscroll.c", thing("object", "a wscroll", 'set_use("read", "bang");'))


def main():
    with Game(PORT) as g:
        world(g)
        g.data_ok()
        g.start(MUD_IP_PER_MINUTE="900")
        boss, anna = g.player("boss"), g.player("anna")

        def to(where, *things):
            boss.send(f"goto {P}room/{where}", 0.3), boss.send("summon anna", 0.4)
            for t in things:
                boss.send(f"giveitem anna {P}item/{t}", 0.3)
            anna.read(0.4)

        def says(what, line, *words, secs=0.6, but=()):
            saw = anna.send(line, secs)
            g.check(what, all(w in saw for w in words) and not any(b in saw for b in but), saw)
            return saw

        # ---------- and refused ----------
        to("hush", "torch", "bread", "tonic", "scroll")
        for line, event in (("say hi", "say"), ("emote hums", "emote"), ("bow", "social"), ("open east", "open"), ("light torch", "light"), ("eat bread", "eat"), ("drink tonic", "drink"), ("rest", "rest"),
                            ("read scroll", "use")):
            says(f"'{line}' can be refused", line, f"NOT {event}.")

        # ---------- things to use ----------
        to("hall", "wand", "cake", "shoes", "tonic", "torch")
        says("a lever on the wall", "pull lever", "Clunk, anna.")
        says("which wants a rest", "push lever", "use that again in", but=("Clunk",))
        says("a scroll wants a target", "read scroll", "on what")
        says("a scroll read at someone", "read scroll at ox", "A scroll hits an ox for 7")
        says("it is used up after its last charge", "read scroll at ox", "hits an ox", "used up")
        says("and gone", "read scroll", but=("hits", "used up"))
        says("a weapon can have a use too", "wave wand at ox", "A wand hits an ox", but=("used up",))
        says("an empty one stays", "wave wand at ox", "is spent")
        saw = anna.send("inventory")
        g.check("and is still carried", "a wand" in saw, saw)
        says("food with an effect", "eat cake", "feel like oak")
        says("a wait on a strong drink", "drink tonic", "feel like oak")
        boss.send(f"giveitem anna {P}item/tonic"), boss.send(f"giveitem anna {P}item/cordial"), anna.read(0.3)
        says("the next one has to wait, whatever else can be drunk", "drink tonic", "can't drink another strength")
        says("a thing can make you flee", "use shoes", "itch", "You flee east to Ear")
        boss.send("clone /wizards/eve/wscroll"), boss.send("give wscroll to anna"), anna.read(0.3)
        says("a wizard's scroll is a toy outside its rooms", "read wscroll", but=("hits",))
        says("nothing by that name", "use xyzzy", "nothing here to do that with")
        saw = boss.send("oedit new whistle usable") + boss.send("oedit whistle word blow") + boss.send("oedit whistle effect nonsense")
        g.check("oedit knows the effects", "strength" in saw, saw)
        saw = boss.send("oedit whistle effect strength") + boss.send("oedit whistle charges 0") + boss.send("clone /area/built/item/whistle") + boss.send("get whistle") + boss.send("blow whistle")
        g.check("a whistle made with oedit works", "feel like oak" in saw, saw)

        # ---------- what players do can be heard ----------
        to("ear", "torch", "bread", "cordial", "leather_bag", "ring")
        for line, event in (("say open sesame", "<say open sesame>"), ("emote dances", "<emote dances>"), ("bow", "<social bow>"), ("bow dove", "<social bow a dove>"), ("open east", "<open east>"),
                            ("close east", "<close east>"), ("look sign", "<look 0 sign>"), ("look dove", "<look a dove dove>"), ("light torch", "<light a pitch torch"), ("douse torch", "<douse a pitch torch"),
                            ("put torch in bag", "<put a pitch torch a leather bag>"), ("eat bread", "<eat a loaf of bread>"), ("drink cordial", "<drink a cordial>"), ("rest", "<rest"), ("stand", "<stand"),
                            ("sleep", "<sleep"), ("wake", "<wake")):
            says(f"'{line}' is heard", line, event)
        says("a thing hears what is done with it", "wear hat", "It tightens.", "<wear")
        says("and may refuse", "remove hat", "It will not come off.", but=("<remove",))
        # ---------- asked once ----------
        boss.send("setgold anna 100")
        to("toll", "torch")
        saw = anna.send("drop torch", 2) + anna.send("get torch", 2)
        g.check("a save asks nothing", "<asked" not in saw, saw)
        anna.send("kill dove")
        says("fleeing", "flee", "You flee")
        says("pays the toll once", "score", "gold 95")
        to("toll")
        says("recall is asked once", "homeward2", "Held.", "<asked 1>", but=("<asked 2>",))
        says("and what was refused cost nothing", "score", "mana 20/20")
        anna.send("quit", 1)
        anna = Player.__new__(Player)
        anna.s = socket.create_connection(("127.0.0.1", g.port))
        anna.s.settimeout(0.1)
        anna.read(0.5), anna.send("anna", 0.5)
        saw = anna.send("correcthorse", 1.2)
        g.check("who signs out there comes back there", "Toll" in saw, saw)
        # home is no way out either
        boss.send("setgold anna 90000000")
        to("estate_office"), anna.send("house buy")
        to("ear")
        says("home works from a town", "home", "House")
        g.put(P + "room/cell.c", room("Cell", 'set_prop("town", 1);', code='string may_recall(object who, string path) { return "The cell holds you."; }\n'))
        to("cell")
        says("but not from a room that holds on to people", "home", "The cell holds you.")

        # ---------- nought is nought ----------
        says("a skill that costs nothing", "freebie", "Free as air.")
        says("is free", "score", "mana 20/20")
        to("ear")
        anna.send("kill dove", 0.3)
        saw = anna.read(1)
        while "dies" not in saw and len(saw) < 5000:
            saw += anna.read(1) or "."
        g.check("a dove that does no damage never strikes, and pays nothing", "hits you" not in saw and "You gain" not in saw, saw)
        to("shop")
        says("a gift is free", "list", "free: a gift", "gold: a pitch torch")
        before = re.search(r"gold ([\d,.]+)", anna.send("score")).group(1)
        says("and costs nothing", "buy gift", "You buy a gift")
        g.check("not a coin", before == re.search(r"gold ([\d,.]+)", anna.send("score")).group(1))
        says("an auction without a fee", "auction sell gift 5", but=("costs", "went wrong"))
        g.check("takes none", before == re.search(r"gold ([\d,.]+)", anna.send("score")).group(1))
        return g.finish()


sys.exit(main())
