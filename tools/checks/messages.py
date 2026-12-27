"""The texts of the game (messages.txt and its translations), and the places in the code that say them."""
import os, re

from .files import *
from .page import style_ok


def parts_used(text):
    """the highest %n in a message"""
    return max([0] + [int(n) for n in re.findall(r"%(\d+)|", text) + re.findall(r"\{\$(\d+)\}", text) if n])


messages = {f[0]: parts_used(f[1]) for _, f in rows("/etc/messages.txt")}      # key : the highest %n it uses
uses = 0        # how many places in the code were looked at


def tag_error(inside):
    """what is wrong with {this}, when it is no colour; "" when it is fine"""
    kind, _, name = inside.partition(":")
    if kind == "place" and re.fullmatch(r"[a-z_]+", name): return "" if "place_" + name in game else f"there is no place_{name} in game.txt"
    if kind == "rule" and ":" in inside: return "" if name in rules else f"there is no rule '{name}' in rules.txt"
    if inside.startswith("%"):
        choice = re.fullmatch(r"%\d+[|?](.*)", inside)
        return "" if choice and choice[1].count("|") == 1 else f"'{{{inside}}}' is not a choice: {{%1|one|many}} or {{%1?yes|no}}"
    if inside.startswith("cmd:") or inside in ("coin", "Coin") or re.fullmatch(r"\$\d+", inside): return ""
    return f"'{{{inside}}}' is not a colour of colours.txt, nor a style"


def markup(n, key, text):
    """the {tags} of one message"""
    if re.search(r"\{%\d+[|?][^{}]*\{", text): problem(n, f"{key}: in a choice ({{%1|one|many}}) there is no place for other braces; make two messages of it")
    depth = 0
    for inside in re.findall(r"\{([^{}]*)\}", text):
        if inside == "/":
            if depth == 0: problem(n, f"{key}: {{/}} closes nothing")
            depth = max(depth - 1, 0)
        elif not re.match(r"cmd:|place:|rule:|%|\$|[cC]oin$", inside) and style_ok(inside):
            if depth: problem(n, f"{key}: colours do not nest ('{{{inside}}}' inside another)")
            depth += 1
        elif tag_error(inside): problem(n, f"{key}: {tag_error(inside)}")
    if depth: problem(n, f"{key}: a colour is not closed with {{/}}")


def texts():
    """the messages and their translations"""
    for n, f in rows("/etc/messages.txt"): markup(n, f[0], f[1])
    for code in LANGS:
        for n, f in rows(f"/lang/{code}/messages.txt"):
            markup(n, f[0], f[1])
            top = parts_used(f[1])
            if f[0] not in messages: problem(n, f"'{f[0]}' is not a message of messages.txt (any more)")
            elif top > messages[f[0]]: problem(n, f"'{f[0]}' uses %{top}, but the message has only {messages[f[0]]} part(s)")


def own_messages():
    """a message of this game's own that nothing says: misspelled, or the starter has given it another name"""
    files = ["/etc/messages.txt"] + [d + "/messages.txt" for d in SYSTEMS]
    starters = {f[0] for p in files if read(p) is not None for _, f in read_rows(p, "/etc/messages.txt")}
    for p in files:
        for n, f in read_rows("/game" + p, "/etc/messages.txt") if read("/game" + p) is not None else []:
            if f[0] not in starters and not re.search(r"\b" + re.escape(f[0]) + r"\b", CODE + TABLES): unasked(n, "nothing says a message", f[0], starters)


def named_in_tables():
    """keys that the other checks found in tables; so they come first"""
    for key, n in sorted(message_keys):
        if key not in messages: problem(n, f"message key '{key}' is not in messages.txt")


def split_args(text):
    """the top-level pieces of an argument list, ignoring commas inside brackets and strings"""
    out, depth, cur, q, i = [], 0, "", None, 0
    while i < len(text):
        ch = text[i]
        if q:
            cur += ch
            if ch == "\\": cur += text[i + 1]; i += 1
            elif ch == q: q = None
        elif ch in "\"'":
            q = ch; cur += ch
        elif ch in "([{": depth += 1; cur += ch
        elif ch in ")]}": depth -= 1; cur += ch
        elif ch == "," and depth == 0: out.append(cur); cur = ""
        else: cur += ch
        i += 1
    if cur.strip(): out.append(cur)
    return out


def balanced(text, start):
    """the text between the bracket at `start` and its match"""
    depth, q, i = 0, None, start
    while i < len(text):
        ch = text[i]
        if q:
            if ch == "\\": i += 1
            elif ch == q: q = None
        elif ch in "\"'": q = ch
        elif ch == "(": depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0: return text[start + 1:i]
        i += 1
    return None


def said_in_code():
    """every message that the code says: does it exist, and does it get as many parts as it uses?"""
    global uses
    for folder, _, names in os.walk(LIB):
        for name in names:
            if not name.endswith(".c"): continue
            where, code = os.path.relpath(folder + "/" + name, LIB), read_text(folder + "/" + name)
            for m in re.finditer(r'message_d"->(text_for|text|later|say|send_room|send_tinted|send)\(', code):
                inner = balanced(code, m.end() - 1)
                parts = split_args(inner) if inner is not None else []
                at = 0 if m[1] in ("text", "later", "say") else 1
                if len(parts) <= at + 1: continue
                line = code.count("\n", 0, m.start()) + 1
                uses += one_call((where, line), parts[at], parts[at + 1].strip())


def one_call(at, key, args):
    """one call that says a message; gives how many keys it may be about"""
    count = len(split_args(args[2:-2])) if args.startswith("({") and args.endswith("})") else None
    found = re.findall(r'"(\w+)"', key.split("?", 1)[-1])       # a condition before ? is not a key
    for k in found:
        if k in messages:
            if count is not None and messages[k] > count: problem(at, f"message '{k}' uses %{messages[k]} but the call gives {count} part(s)")
        # a key built in code ("staff_burst_" + type + "_self") is checked by its start and end only when it is spelled out
        elif not re.search(r'"%s"\s*\+|\+\s*"%s"' % (re.escape(k), re.escape(k)), key): problem(at, f"message key '{k}' is not in messages.txt")
    return len(found)
