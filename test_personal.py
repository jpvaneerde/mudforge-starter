"""What players shape for themselves: shortcuts, the prompt, the score, colours, a description and the language."""
import re, subprocess, sys, time
from testworld.play import Game

NL = {"player_says": "%1 zegt: %2", "movement_leaves": "%1 vertrekt naar %2.", "player_drop_what": "Wat laat je vallen?", "player_you_drop": "Je laat %1 vallen.",
      "score_full": "Gezondheid %h van %H.\\n%s", "player_you_fall": "Je valt neer. %1", "player_release_hint": "Typ '{cmd:release}' om op te staan.",
      "movement_room_descriptions_are_shortened": "Korte beschrijvingen. '{cmd:look}' toont alles."}


def raw(player, line, secs=0.6):
    player.s.sendall(line.encode() + b"\r\n")
    got, end = "", time.time() + secs
    while time.time() < end:
        try: got += player.s.recv(65536).decode(errors="replace")
        except OSError: pass
    return got


with Game(5540) as g:
    r = subprocess.run([sys.executable, "tools/translate.py", "nl", "--name", "Nederlands", "--lib", g.lib], capture_output=True, text=True)
    text = g.read("/lang/nl/messages.txt")
    g.check("translate.py starts a language with everything still to do", r.returncode == 0 and "language_name|Nederlands" in text and "\n# player_drop_what|" in text, r.stdout + r.stderr)
    for key, words in NL.items():
        text = re.sub(rf"(?m)^# {key}\|.*$", lambda _: f"{key}|{words}", text)
    g.put("/lang/nl/messages.txt", text + "no_such_message|weg\n")
    r = subprocess.run([sys.executable, "tools/translate.py", "nl", "--lib", g.lib], capture_output=True, text=True)
    text = g.read("/lang/nl/messages.txt")
    g.check("run again it keeps yours and names what is gone", "player_drop_what|Wat laat" in text and "no_such_message" in r.stdout and "no_such_message" not in text and "Nederlands" in text, r.stdout)
    g.put("/lang/nl/commands.txt", "look|kijk\nrelease|opstaan\nnorth|noord\n")
    g.put("/lang/nl/help/basics.txt", "Zo werkt het: typ '{cmd:look}'.\n")
    g.data_ok()
    g.start()
    a, b = g.player("boss"), g.player("wim")
    # ----- shortcuts
    out = a.send("alias k kill $*"); g.check("a shortcut", "k now stands for: kill $*" in out, out)
    out = a.send("k zzz"); g.check("is the command it stands for", "Kill what?" in out, out)
    a.send("alias bye say goodbye $2 and $1; score short"); out = a.send("bye ann bob")
    g.check("with parts and more than one command", "goodbye bob and ann" in out and "Boss: level 1" in out, out)
    a.send("alias look say mine"); out = a.send("look"); g.check("it may take the place of a command", "mine" in out, out)
    a.send("unalias look"); out = a.send("look"); g.check("until it is gone", "Square" in out, out)
    out = a.send("alias unalias say no"); g.check("but not of the commands for shortcuts", "A shortcut is one word" in out, out)
    a.send("alias loop loop; loop"); out = a.send("loop"); g.check("a shortcut does not call itself", out.count("What?") == 2, out)
    out = a.send("alias x a;b;c;d;e;f"); g.check("there is a limit", "at most 5" in out, out)
    # ----- prompt and score
    a.send("prompt %h of %H in %r >"); out = a.send("wake"); g.check("a prompt of your own", re.search(r"\d+ of \d+ in Village Square > $", out) is not None, out)
    out = a.send("prompt {nonsense}x"); g.check("a wrong colour is refused", "{nonsense} is not a colour" in out, out)
    a.send("prompt off")
    out = a.send("score bars"); g.check("another layout", "health" in out and "of level 1" in out, out)
    out = a.send("score"); g.check("is remembered", "of level 1" in out, out)
    a.send("score own I am %n, %k, %{health} left"); out = a.send("score"); g.check("one of your own", re.search(r"I am Boss, Human Guardian, \d+ left", out) is not None, out)
    out = a.send("score zzz"); g.check("the layouts are listed", "full, short, bars, own" in out, out)
    a.send("score full")
    # ----- colours
    out = raw(a, "look"); g.check("the usual colour", "\x1b[1;36mVillage Square" in out, out)
    a.send("colour notice underline green"); out = raw(a, "look"); g.check("your own", "\x1b[4;32mVillage Square" in out, out)
    out = raw(b, "look"); g.check("others keep theirs", "\x1b[1;36mVillage Square" in out, out)
    a.send("colour notice plain"); out = raw(a, "look"); g.check("or none", "\x1b[0mVillage Square" in out, out)
    a.send("colour chat bold red"); out = raw(a, "chat hi"); g.check("channels too", "\x1b[1;31m[chat]" in out, out)
    out = a.send("colour notice purple"); g.check("a style must exist", "not a style" in out, out)
    a.send("colour off"); out = raw(a, "look"); g.check("off is off", "\x1b[" not in out, out)
    a.send("colour on")
    # ----- description
    b.send("description A thin man with a {danger}red{/} hat."); out = a.send("look wim"); g.check("a description", "A thin man with a {danger}red{/} hat." in out, out)
    out = b.send("description " + "x" * 401); g.check("not too long", "too long" in out, out)
    a.send("description clear wim"); out = a.send("look wim"); g.check("the staff can take it away", "hat" not in out, out)
    # ----- language
    b.read(0.5); out = b.send("language"); g.check("the languages are listed", "nl (Nederlands)" in out and "en (English)" in out, out)
    out = b.send("language nl"); g.check("and chosen", "Nederlands" in out, out)
    out = b.send("drop"); g.check("what the game says to you", "Wat laat je vallen?" in out, out)
    out = b.send("score"); g.check("and a layout", "Gezondheid" in out, out)
    a.send("say hello"); out = b.read(0.6); g.check("what others do, in your language", "Boss zegt: hello" in out, out)
    b.send("say hoi"); out = a.read(0.6); g.check("and yours in theirs", "Wim says: hoi" in out or 'Wim says' in out, out)
    out = b.send("kijk"); g.check("its words for commands", "Village Square" in out, out)
    out = b.send("look"); g.check("the usual ones still work", "Village Square" in out, out)
    b.send("brief"); out = b.send("brief") + b.send("brief"); g.check("and texts name them", "'kijk'" in out, out)
    out = b.send("help basics"); g.check("a help page", "Zo werkt het: typ 'kijk'." in out, out)
    out = b.send("noord", 1); g.check("a direction", "Forest" in out, out)
    # ----- it lasts
    a.send("quit"); a.s.close(); b.send("quit"); b.s.close(); time.sleep(1)
    from testworld.play import Player
    b = Player.__new__(Player); import socket
    b.s = socket.create_connection(("127.0.0.1", 5540)); b.s.settimeout(0.1)
    out = b.read(1); g.check("the sign-in names the languages", "nl Nederlands" in out, out)
    b.send("wim", 1); b.send("correcthorse", 2); out = b.send("drop"); g.check("the choice is saved", "Wat laat je vallen?" in out, out)
    a = Player.__new__(Player); a.s = socket.create_connection(("127.0.0.1", 5540)); a.s.settimeout(0.1)
    a.read(1); a.send("boss", 1); a.send("correcthorse", 2); out = a.send("k zzz"); g.check("so are shortcuts", "Kill what?" in out, out)
    out = raw(a, "chat hi"); g.check("and colours", "\x1b[1;31m[chat]" in out, out)
    code = g.finish()
sys.exit(code)
