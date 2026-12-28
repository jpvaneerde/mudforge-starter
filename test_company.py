"""Walking behind someone (asleep, resting, past a guard), how fast rest works, the words for doors, what a list of games hears, and
whose address counts behind a proxy."""
import re, socket, sys, time
from websockets.sync.client import connect
from testworld.play import Game

R = "/area/testworld/room/"
with Game(5698) as g:
    g.put(R + "gated.c", 'inherit "std/room";\nvoid create() { set_short("Gate"); set_long("A gate."); add_exit("north", "%syard"); add_exit("south", "%syard"); add_gate("north", "goblins", 100, "The guard blocks the way."); }\n' % (R, R))
    g.put(R + "yard.c", 'inherit "std/room";\nvoid create() { set_short("Yard"); set_long("A yard."); add_exit("south", "%sgated"); add_exit("east", "%sgated"); add_door("east", "closed", 0); }\n' % (R, R))
    # anna is well thought of by whoever guards the gate
    path = "/systems/factions/faction_d.c"; g.put(path, g.read(path).replace("int points(string who, string faction) {", 'int points(string who, string faction) { if (who == "anna") return 500;', 1))
    g.setting("rest_speed", "5", "/etc/rules.txt")
    for key, text in (("door_open", "öppna"), ("door_opens", "öppnar"), ("door_closed", "stängd")): g.setting(key, text, "/etc/messages.txt")
    # a class of the game's own, beside the starter's
    rows = [l for l in g.read("/etc/classes.txt").split("\n") if l and l[0] not in "#-!"]
    g.put("/game/etc/classes.txt", rows[0].replace(rows[0].split("|")[0] + "|", "reeve|", 1) + "\n")
    g.start(MUD_WEB_BIND="127.0.0.1:5699", MUD_WEB_TRUST_PROXY="1", MUD_IP_CONNECTIONS="6")
    b, a, c = g.player("boss"), g.player("anna"), g.player("carl")
    b.send(f"goto {R}gated"); b.send("summon anna"); b.send("summon carl"); a.send("invite carl"); c.send("join anna"); c.send("follow anna")

    a.send("north"); out = c.read(0.5) + c.send("look")
    g.check("a guard who lets the leader through stops who follows", "The guard blocks the way" in out and "Gate" in out, out)
    a.send("south"); c.read(0.3); c.send("sleep"); a.send("south"); out = c.read(0.5)
    g.check("who sleeps does not walk along", "asleep" in out and "Yard" not in out, out)
    a.send("south"); c.read(0.3); c.send("wake"); out = c.send("rest")
    g.check("how fast rest works is a setting, and is said", "5 times as fast" in out, out)
    a.send("south"); out = c.read(0.5); g.check("who rests gets up to follow", "You get up" in out and "Yard" in out, out)
    c.send("rest"); g.check("and is on their feet then", "sit down" in c.send("rest") or "already resting" in c.send("rest"))
    c.send("stand"); out = c.send("look") + c.send("open east") + a.read(0.4)
    g.check("the words for doors are texts of the game", "stängd" in out and "öppna" in out and "Carl öppnar" in out, out)

    s = socket.create_connection(("127.0.0.1", g.port)); time.sleep(0.4); s.sendall(bytes([255, 253, 70])); time.sleep(0.6)
    many = re.findall(rb"CLASSES\x02(\d+)", s.recv(65536)); s.close()
    g.check("a list of games hears of every class", many == [str(len(rows) + 1).encode()], f"{many} of {len(rows) + 1}")
    held = []
    for i in range(9):
        try: held.append(connect("ws://127.0.0.1:5699/play/ws", additional_headers=[("X-Forwarded-For", f"10.0.0.{i}"), ("X-Forwarded-For", "203.0.113.9")]))
        except Exception: break
    g.check("the address is the one that the proxy added last, also on a line of its own", len(held) == 6, str(len(held)))
    for w in held: w.close()
    sys.exit(g.finish())
