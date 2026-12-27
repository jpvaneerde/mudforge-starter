"""The game's own layer (lib/game): files that nothing reads, and how files are saved."""
import difflib, glob, os, re

from textfile import is_utf8

from .files import *

FOLDERS = {"etc", "help", "lang", "map", "std", "systems", "web", "area", "daemon", "obj", "room"}
PLAIN = {"schema.txt", "game.txt", "rules.txt"} | set(re.findall(r"/etc/([\w-]+\.(?:txt|csv))\"", CODE))      # read by name, not as a table


def tables(folder):
    return {os.path.basename(p) for p in schema if p.startswith(folder)}


def unread(folder, among):
    """files in a folder that are none of the ones the game reads there"""
    for p in sorted(glob.glob(LIB + folder + "*")):
        name = os.path.basename(p)
        # code and pages are found by others; what an editor leaves behind does no harm
        if not os.path.isfile(p) or name in among or name.endswith((".c", ".h", ".md", "~", ".bak", ".orig", ".swp", ".tmp", ".old")): continue
        close = [x for x in among if x.lower() == name.lower() or x == name + ".txt" or name == x + ".txt"]
        if not close:       # (without the end of the name: that is alike anyway)
            stem = {x.rsplit(".", 1)[0]: x for x in among}
            close = [stem[x] for x in difflib.get_close_matches(name.rsplit(".", 1)[0], sorted(stem), 1, 0.75)]
        home = [os.path.dirname(x) for x in schema if os.path.basename(x) == name]
        if close: problem(folder + name, f"nothing reads a file '{name}' (is it {close[0]}?)")
        elif home: problem(folder + name, f"nothing reads it here: it belongs in /game{home[0]}/")
        else: note(folder + name, f"nothing reads a file '{name}'")


def unread_files():
    """a name that is misspelled leaves out everything in the file"""
    if not os.path.isdir(LIB + "/game"): return
    unread("/game/etc/", tables("/etc/") | PLAIN)
    for base in MAPS: unread("/game" + base, tables("/map/") | {"terrain.txt", "zonemap.txt", "terrain_text.txt"})
    known = {os.path.basename(p) for p in schema}
    named = {x for x in re.findall(r"([\w-]+\.(?:txt|csv))\"", CODE) if x not in known}
    for d in SYSTEMS:
        mine = LIB + "/game" + d
        unread("/game" + d + "/", tables("/etc/") | tables(d + "/") | PLAIN | named | {"system.txt"})
        if os.path.isdir(mine) and not os.path.isdir(LIB + d) and not glob.glob(mine + "/*.c") and not os.path.isfile(mine + "/system.txt"):
            unasked("/game" + d + "/", "there is no system", d[9:], {x[9:] for x in SYSTEMS if x != d})
    for p in sorted(glob.glob(LIB + "/game/*")):
        near("/game/" + os.path.basename(p), "nothing reads", os.path.basename(p), FOLDERS, 0.6)


def encoding():
    """files that an editor saved in another way: the game reads them, but letters may be wrong, and other tools stumble"""
    for path in glob.glob(LIB + "/**/*", recursive=True):
        if path.endswith((".c", ".txt", ".csv", ".h")) and os.path.isfile(path) and not path.startswith(LIB + "/data/") and not is_utf8(path):
            problem(path[len(LIB):].replace(os.sep, "/"), "is not saved as UTF-8: open it in your editor and save it as UTF-8")
