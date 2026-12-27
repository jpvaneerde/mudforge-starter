"""What is typed, and the texts that tell of it: commands, help, and the commands that are named in a text."""
import glob, os, re

from .files import *

# a command a game has taken out may still be named; one that never was is a slip of the pen
STARTERS = glob.glob(ROOT + "/lib/etc/commands.txt") + glob.glob(ROOT + "/lib/systems/*/commands.txt")
EXPLAINED = first("help_commands.txt") | {w for f in STARTERS for w in re.findall(r"(?m)^([a-z]+)\|", read_text(f))}
PROMPT = set("hHmMpPxXlgarntwfTNskW%")      # the letters after % in the prompt and in score.txt


def code_behind(handler):
    """the code in which the function of a command is looked for: the game's own version, and the starter's"""
    if handler != "self": return "\n".join(read(p) or "" for p in dict.fromkeys([own(handler + ".c"), handler + ".c"]))
    parts = ["/obj/player.c", "/std/skills.c", "/std/wizard.c"] + [p[len(LIB):] for p in glob.glob(LIB + "/std/player/*.c")]
    return "\n".join(read(g + p) or "" for g in ("", "/game") for p in parts)


def command_table():
    """commands.txt"""
    words = {}
    for n, f in commands.values():
        name, also, handler, fn, args, feature, after = f[:7]
        for word in (also or name).split(",") if also != "-" else []:
            if word in words: problem(n, f"the word '{word}' is typed for {words[word]} and for {name}")
            words[word] = name
        if after not in ("", "settle", "staff"): problem(n, f"{name}: '{after}' is not settle or staff (or empty)")
        if feature and feature not in FEATURES: problem(n, f"feature '{feature}' is unknown")
        if handler == "object": continue
        if handler != "self":
            if not exists_c(handler): problem(n, f"{handler} is not a file"); continue
            if not re.fullmatch(r"[wvaslh]+", args): problem(n, f"arguments '{args}' may only use w v a s l h")
        fn = fn.replace("*", name)
        if not re.search(r"^\S[^\n(]*\b%s\(" % re.escape(fn), code_behind(handler), re.M): problem(n, f"{handler} has no function {fn}")
    # (a skill that is typed like a command or a direction never gets its turn)
    for n, f in rows("/etc/skills.txt"):
        if f[0] in words: problem(n, f"the skill '{f[0]}' can never be used: that word is the command '{words[f[0]]}'")
        elif f[0] in ways | first("directions.txt", 2): problem(n, f"the skill '{f[0]}' can never be used: that word is a direction")


def other_tables():
    """subcommands, the words of a translation, the score and the prompt"""
    for n, f in rows("/etc/subcommands.txt"):
        if len(f[0].split(" ")) != 2 or f[0].split(" ")[0] not in commands: problem(n, f"'{f[0]}' is not a command and the word after it")
    for code in LANGS:
        for n, f in rows(f"/lang/{code}/commands.txt"):
            if f[0].split(" ")[0] not in commands and f[0] not in ways | skills: problem(n, f"'{f[0]}' is not a command, a direction or a skill")
    prompts = [(n, ["prompt", f[1]]) for n, f in rows("/etc/messages.txt") if f[0] == "prompt_default"]
    for n, f in rows("/etc/score.txt") + prompts:
        for t in re.findall(r"%(\{[a-z_]+\}|.)", f[1]):
            if len(t) == 1 and t not in PROMPT: problem(n, f"{f[0]}: '%{t}' means nothing (see the head of score.txt)")
    if game.get("language", "en") not in ["en", ""] + LANGS: problem("/etc/game.txt", f"language: there is no folder /lang/{game['language']}")


def named(at, text):
    """a command named in a text is written {cmd:look}, so that it follows commands.txt"""
    for name in re.findall(r"\{cmd:([^}]*)\}", text):
        if name not in commands and name not in EXPLAINED: problem(at, f"'{{cmd:{name}}}' is not a command of commands.txt")
    for name in re.findall(r"(?<![A-Za-z>}\\])'([a-z]+)(?=[ '])(?=[^'\n]*')", text):
        if name in commands: problem(at, f"names the command '{name}': write '{{cmd:{name}}}, so that it follows a rename")


def help_pages():
    """the topics, and what the pages and messages name"""
    for n, f in rows("/etc/help_topics.txt"):
        for t in f[1].split(","):
            if t != "classes" and not any(os.path.isfile(LIB + own(f"{d}/help/{t}.txt")) for d in [""] + SYSTEMS):   # "classes" is made from classes.txt
                problem(n, f"topic file help/{t}.txt is missing")
    for n, f in rows("/etc/help_commands.txt"): named(n, f[3])
    for n, f in rows("/etc/messages.txt"):
        if not f[0].startswith("login_"): named(n, f[1])
    of_systems = {l.split("|")[0]: d[9:] for d in SYSTEMS for l in (read(d + "/commands.txt") or "").split("\n") if "|" in l and l[0] not in "#-"}
    for path in glob.glob(LIB + "/help/*.txt") + glob.glob(LIB + "/systems/*/help/*.txt") + glob.glob(LIB + "/game/**/help/*.txt", recursive=True):
        for n, line in enumerate(read_text(path).split("\n"), 1):
            at = (path[len(LIB):], n)
            named(at, line)
            for switches in re.findall(r"\{(?:on|off):([^}]*)\}", line):
                for f in switches.split(","):
                    if f.strip() not in FEATURES: problem(at, f"there is no switch 'feature_{f.strip()}' in game.txt")
            for rule in re.findall(r"\{rule:([^}]*)\}", line):
                if rule not in rules: problem(at, f"there is no rule '{rule}' in rules.txt")
            # a page of the core that explains a system's command would still be there when the system is not
            for c in re.findall(r"\{cmd:(\w+)\}", line) if at[0].startswith("/help/") else []:
                if c in of_systems: problem(at, f"explains '{c}', a command of the system {of_systems[c]}: that belongs in its own help folder")
