"""The tables of the optional systems: factions, crafting, vanity."""
import re

from .files import *

def factions():
    """groups, kinds of creatures and ranks"""
    groups = first("factions.txt", 1, "group", "factions")
    for n, f in table_of("factions", "factions.txt"):
        if f[0] not in ("group", "kind"): problem(n, f"row type '{f[0]}' is not group or kind")
        if f[0] == "kind":
            for g in f[2::2]:
                if g not in groups: problem(n, f"group '{g}' is not defined")
            for change in f[3::2]:
                if not is_number(change): problem(n, f"the change '{change}' is not a whole number")
            if len(f) % 2: problem(n, f"group '{f[-1]}' has no change behind it")
    for n, f in table_of("factions", "ranks.txt"):
        if len(f) > 3 and f[3] not in ("yes", "no", ""): problem(n, f"'{f[3]}' is not yes (or empty)")
    sf = rules.get("shop_faction", "none")
    if sf != "none" and "/systems/factions" in SYSTEMS and sf not in groups:
        problem("/etc/rules.txt", f"shop_faction '{sf}' is not a group in factions.txt")


def crafting():
    """professions and recipes"""
    professions, recipes = first("professions.txt", system="crafting"), table_of("crafting", "recipes.txt")
    stations = {f[4] for _, f in recipes if in_code(f[4])}
    for n, f in recipes:
        if not in_code(f[4]): unasked(n, f"{f[0]}: no room is a", f[4], stations)
        for x in re.findall(r"([^,=]+)=", f[2]):
            if not in_code(x): note(n, f"{f[0]}: nothing in the game is a '{x}'")
        if not exists_c(f[5]): problem(n, f"{f[0]} makes {f[5]}, which is not a file")
        if len(f) > 6 and f[6] and f[6] not in professions: problem(n, f"{f[0]}: '{f[6]}' is not a profession of professions.txt")
    for n, f in table_of("crafting", "professions.txt"):
        levels = f[2].split(",") if f[2] else []
        if not all(map(is_number, levels)) or [int(x) for x in levels] != sorted({int(x) for x in levels}):
            problem(n, f"{f[0]}: '{f[2]}' is not a list of whole numbers that go up")
        for how in f[4].split(",") if len(f) > 4 and f[4] else []:
            if how.split(":")[0] not in ("gather", "craft") and not in_code(how):
                problem(n, f"{f[0]}: '{how}' is not gather, gather:<material> or craft")


def vanity():
    """titles and colours for sale"""
    for n, f in table_of("vanity", "vanity.txt"):
        if f[0] not in ("title", "colour"): problem(n, f"'{f[0]}' is not title or colour")
        elif f[0] == "title" and not (is_number(f[2]) and int(f[2]) >= 0): problem(n, f"{f[1]}: the price '{f[2]}' is not a whole number")


def texts():
    """a word_like_this is the key of a message; other words are shown as they are"""
    for system, table, col in (("crafting", "professions.txt", 1), ("factions", "ranks.txt", 0), ("pets", "kinds.txt", 1)):
        for n, f in table_of(system, table):
            message_keys.update((x, n) for x in f[col].split(",") if re.fullmatch(r"[a-z0-9]+(_[a-z0-9]+)+", x))
