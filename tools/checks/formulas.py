"""Formulas in the tables: the same grammar as /daemon/formula_d."""
import re

FUNCS = {"min": 2, "max": 2, "abs": 1, "floor": 1, "sqrt": 1, "random": 1, "clamp": 3, "if": 3}


def formula_error(text, names):
    """'' when the formula is fine, otherwise what is wrong; names are the variables it may use"""
    toks = re.findall(r"\d+(?:\.\d*)?|[a-z_]+|<=|>=|==|!=|[-+*/(),<>]|\S", text)
    if "".join(toks) != re.sub(r"\s+", "", text):
        return f"cannot read '{text}'"
    pos = [0]
    def peek(): return toks[pos[0]] if pos[0] < len(toks) else ""
    def take(): pos[0] += 1; return toks[pos[0] - 1]
    def primary():
        t = peek()
        if t == "": return "the formula ends too soon"
        if t in "-+": take(); return primary()
        if t == "(":
            take(); e = cmp()
            if e: return e
            if peek() != ")": return "missing )"
            take(); return ""
        if re.fullmatch(r"\d+(\.\d*)?", t): take(); return ""
        if re.fullmatch(r"[a-z_]+", t):
            take()
            if peek() == "(":
                if t not in FUNCS: return f"unknown function {t}"
                take()
                for i in range(FUNCS[t]):
                    if i:
                        if peek() != ",": return f"{t} needs {FUNCS[t]} numbers"
                        take()
                    e = cmp()
                    if e: return e
                if peek() != ")": return "missing )"
                take(); return ""
            return "" if t in names else f"unknown name {t}"
        return f"unexpected '{t}'"
    def level(sub, ops):
        def f():
            e = sub()
            while not e and peek() in ops:
                take(); e = sub()
            return e
        return f
    term = level(primary, ("*", "/")); total = level(term, ("+", "-"))
    def cmp():
        e = total()
        if not e and peek() in ("<", ">", "<=", ">=", "==", "!="):
            take(); e = total()
        return e
    e = cmp()
    if not e and pos[0] < len(toks): e = f"unexpected '{peek()}'"
    return e


class Known(dict):
    def __missing__(self, name): return 0       # as in the game: a name nobody gives is 0


def figure(text, **names):
    """what a formula that formula_error found nothing wrong with comes to (random gives its least)"""
    if not re.fullmatch(r"[\w\s.+\-*/(),<>=!]*", text): return 0
    own = {"min": min, "max": max, "abs": abs, "floor": lambda n: n // 1, "sqrt": lambda n: max(n, 0) ** .5, "random": lambda n: 0,
           "clamp": lambda n, low, high: max(low, min(n, high)), "if_": lambda test, a, b: a if test else b}
    try: return int(eval(re.sub(r"\bif\s*\(", "if_(", text.strip()), {"__builtins__": {}}, Known(own | names)))
    except ZeroDivisionError: return 0
