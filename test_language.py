"""The language as docs/functions.md describes it: small pieces of LPC with their answers, errors that name the line, and every
function of the engine in that page. Also: pools for one class, quitting in a fight, halls of any group, help that follows the switches."""
import glob, re, time
from testworld.play import Game

CASES = {   # code: what sprintf("%O") makes of the answer
    "return filter(({ 1, 2, 3 }), (: $1 > $2 :), 1);": "({ 2, 3, })", "return map(({ 1, 2 }), (: $1 * $2 + $3 :), 10, 5);": "({ 15, 25, })",
    'return map(({ 1, 2 }), "twice", this_object(), 5);': "({ 7, 9, })", 'return filter(([ "a": 1, "b": 2 ]), (: $2 > $3 :), 1)["b"];': "2",
    "return min(3, 2, 1);": "1", "return max(1, 2.5, 2);": "2.5", "return max(({ 1, 5, 2 }));": "5", "return max(0, -4);": "0",
    "return to_int(7.9);": "7", "return to_int(-7.9);": "-7", 'return to_int("12");': "12", 'return to_int("12abc");': "0", "return floor(3.7);": "3.0",
    "return member(\"abc\", 'b');": "1", 'return member("abc", "c");': "2", 'return member("abc", "x");': "-1", "return strsrch(\"abc\", 'c');": "2", "return member(({ 4, 5 }), 5);": "1",
    'int t; foreach (int i, string s in ({ "a", "b" })) t += i * 10 + strlen(s); return t;': "12", 'int t; foreach (string k, int v in ([ "a": 1, "b": 2 ])) t += v; return t;': "3",
    "int t; foreach (int i in 1..4) t += i; return t;": "10", "int a, b; for (a = 0, b = 5; a < b; a++, b--) ; return a;": "3",
    'return later(3);': "6", 'return sizeof(({ 1, 2, 3, 4 })[1..<2]);': "2", 'return "abc"[0];': "97", 'return sscanf("get 5 apples", "%*s %d", int_n) * 10 + int_n;': "15",
    'return sprintf("%-4s|%3d|%05d|%.2f", "a", 5, 6, 3.456);': "a   |  5|00006|3.46", 'return sort_array(({ 3, 1, 2 }), (: $2 - $1 :));': "({ 3, 2, 1, })",
    'mixed f = (: $1 * 2 :); return (*f)(3) + evaluate(f, 1);': "8", 'int k = 3; mixed f = (: $1 * k :); k = 9; return evaluate(f, 2);': "6",
    "switch (5) { case 1..4: return 1; case 5..9: return 2; }": "2", 'string e = catch(error("x")); return e != 0;': "1",
}
with Game(5931) as g:
    for i, code in enumerate(CASES):
        g.put(f"/wizards/mallory/t{i}.c", "int int_n;\nint twice(mixed a, mixed b) { return a * 2 + b; }\nint later(int n);\nmixed go() { " + code + " }\nint later(int n) { return n * 2; }\n")
    g.put("/wizards/mallory/base.c", 'inherit "std/room";\n\nmapping gone;\nvoid deep() {\n    gone = 0;\n    write(gone["a"]["b"]);\n}\n')
    g.put("/wizards/mallory/lab.c", 'inherit "/wizards/mallory/base";\nvoid create() { set_short("Lab"); }\nvoid init() { add_action("all", "all"); add_action("bad", "bad"); add_action("deeper", "deeper"); }\n'
          'int all(string x) { for (int i = 0; i < ' + str(len(CASES)) + '; i++) { mixed r; string e = catch(r = ("/wizards/mallory/t" + i)->go()); write("#" + i + "=" + (e ? "ERROR " + e : sprintf("%O", r)) + "#\\n"); } return 1; }\n'
          'int bad(string x) {\n    int n = 1;\n    if (n)\n        foreach (int i in 1..3)\n            n = 5 /\n                (i - 2);\n    return 1;\n}\nint deeper(string x) { deep(); return 1; }\n')
    # a pool for one class only, as pools.txt suggests, and a group of its own with a hall
    g.put("/game/etc/pools.txt", "rage|rage|rp|empty|100|if(fighting, 0, -3)|8|5|guardian\n")
    g.put("/game/systems/crews/system.txt", "about|crews\nversion|1\nuses|housing\n")
    g.put("/game/systems/crews/commands.txt", "crew||/systems/crews/crew_d|command|wa||\n")
    g.put("/game/systems/crews/crew_d.c", '''mapping crew = ([ ]);
string command(object who, string arg) {
    if (arg == "join") crew[who->query_name()] = "crew:red";
    if (arg == "hall") return ("/daemon/system_d"->first("buy_hall", ({ who, "crew:red" })) || "") + "\\n";
    if (arg == "info") return "/daemon/system_d"->first("hall_info", ({ "crew:red" }));
    return "ok\\n";
}
string group_of(string name) { return crew[name]; }
string group_title(string id) { return id == "crew:red" ? "the Red Crew" : 0; }
string group_kind(string id) { return id == "crew:red" ? "crew" : 0; }
string group_leader(string id) { return id == "crew:red" ? "anna" : 0; }
int group_treasury(string id) { return id == "crew:red" ? 1000 : 0; }
int group_charge(string id, int n) { return id == "crew:red"; }
void group_notify(string id, string text) { if (id == "crew:red") foreach (string name in keys(crew)) if (find_player(name)) tell_object(find_player(name), text + "\\n"); }
''')
    g.data_ok()
    g.start(MUD_IP_CONNECTIONS="60", MUD_IP_PER_MINUTE="500")
    boss, mallory, anna = g.player("boss"), g.player("mallory"), g.player("anna")
    boss.send("promote mallory"); mallory.send("goto /wizards/mallory/lab"); out = mallory.send("all", 3)
    got = dict(re.findall(r"#(\d+)=(.*?)#", out, re.S))
    for i, (code, want) in enumerate(CASES.items()):
        g.check(code, got.get(str(i)) == want, str(got.get(str(i))) + " instead of " + want)
    g.check("nothing went wrong so far", g.errors() == "", g.errors())
    mallory.send("bad"); mallory.send("deeper"); out = g.errors()
    g.check("an error names the line of the statement", "division by zero in /wizards/mallory/lab->bad() (line 9)" in out, out)
    g.check("and the file when the function is an inherited one", "cannot index that in /wizards/mallory/lab->deep() (/wizards/mallory/base.c line 6)" in out, out)

    names = set()
    for m in re.finditer(r'^\s+((?:"[a-z_]+"\s*(?:\|\s*)?)+)(?:if [^=]*)?=>', "".join(open(p).read() for p in glob.glob("src/driver/efun/*.rs")), re.M): names |= set(re.findall(r'"([a-z_]+)"', m.group(1)))
    page = open("docs/functions.md").read(); missing = sorted(n for n in names - {"bold", "red", "magenta", "width", "height", "mtts", "eor", "xterm"} if not re.search(r"\b" + n + r"\b", page))
    g.check("docs/functions.md has every function of the engine", len(names) > 100 and not missing, str(missing))

    # ----- a pool of one class -----
    out = anna.send("score"); g.check("a pool for one class shows in the score", "rage 0/100" in out, out)

    # ----- fights -----
    boss.send("goto /area/testworld/room/wolf_den"); boss.send("summon anna"); anna.send("kill wolf")
    out = anna.send("quit"); g.check("nobody quits in the middle of a fight", "middle of a fight" in out and "Goodbye" not in out, out)
    out = anna.send("quit anyway"); g.check("not anyway either", "middle of a fight" in out, out)

    # ----- halls -----
    boss.send("goto /area/testworld/room/estate_office"); boss.send("summon anna"); boss.send("setgold anna 90000000")
    out = anna.send("hall"); g.check("no hall yet", "no hall to go to" in out, out)
    anna.send("crew join"); out = anna.send("crew hall"); g.check("a crew rents a hall in its own words", "The crew rents a hall" in out and "clan" not in out.lower(), out)
    anna.send("clan create Wolves"); anna.send("clan deposit 9000000"); out = anna.send("clan hall"); g.check("a clan reads how to rent one", "The clan has no hall" in out and "clan hall buy" in out, out)
    anna.send("clan hall buy")
    out = anna.send("hall wolves"); g.check("someone in two groups goes to the one they name", "Wolves Clan Hall" in out and "the clan gathers" in out, out)
    anna.send("south"); out = anna.send("hall red"); g.check("or the other", "The Red Crew Hall" in out and "the crew gathers" in out, out)
    anna.send("south"); out = anna.send("hall xyz"); g.check("and hears which there are", "Wolves" in out and "the Red Crew" in out, out)
    out = anna.send("help newbie"); g.check("the help numbers its lines", "  3. Choose a class" in out and "{" not in out, out)
    failed = list(g.failed)

with Game(5933) as g:
    path = g.lib + "/etc/game.txt"; text = open(path).read(); open(path, "w").write(re.sub(r"(?m)^(feature_\w+)\|on", r"\1|off", text))
    g.setting("quit_in_fight", "on", "/etc/rules.txt")
    g.start(MUD_IP_CONNECTIONS="60", MUD_IP_PER_MINUTE="500")
    boss, anna = g.player("boss"), g.player("anna"); boss.send("giveitem anna /area/testworld/item/torch")
    out = anna.send("help newbie"); g.check("help without classes, peoples, shops and channels", "  2. Look around" in out and "class" not in out and "shops" not in out and "channel" not in out, out)
    out = anna.send("help basics") + anna.send("quit"); g.check("nor a word about lockers", "left behind" in out and "inn" not in out.replace("innkeeper", ""), out)
    out = anna.send("finger boss"); g.check("finger without levels", "Adventurer." in out and "Level" not in out, out)
    boss.send("goto /area/testworld/room/wolf_den"); boss.send("summon anna"); anna.send("kill wolf"); out = anna.send("quit anyway")
    g.check("a game may let them quit in a fight", "Goodbye" in out, out)
    out = [l for l in g.errors().split("\n") if l and "system caravans stays off" not in l]; g.check("no errors along the way", not out, str(out))
    failed += g.failed
print("FAILED:" if failed else "ALL PASSED", failed or "")
raise SystemExit(1 if failed else 0)
