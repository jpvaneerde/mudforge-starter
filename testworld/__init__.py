"""The small world the play tests run in, so they do not depend on whatever world your game has.

testworld.install(lib) is called on a test's own copy of lib: it adds the test areas, map and recipes and points
the world settings in /etc/game.txt at them. Change a room here when a test needs it; your own game stays as it is."""
import os, shutil

HERE = os.path.dirname(os.path.abspath(__file__))


def install(lib):
    # these belong to the world as a whole, so the game's own are taken out first; and your own layer (lib/game) with the
    # commands you renamed and the numbers you changed: these tests are about what lies under it
    for part in ("game", "map"):
        shutil.rmtree(os.path.join(lib, part), ignore_errors=True)
    # every area but the staff's hall: yours may sell things of the demo area, or train a class of your own layer
    for area in os.listdir(os.path.join(lib, "area")):
        if area != "wizhall": shutil.rmtree(os.path.join(lib, "area", area), ignore_errors=True)
    for part in ("area", "map", "systems"):
        shutil.copytree(os.path.join(HERE, part), os.path.join(lib, part), dirs_exist_ok=True)
    settings = rows(os.path.join(HERE, "etc", "world.txt"))
    game = os.path.join(lib, "etc", "game.txt")
    out = []
    for line in open(game).read().split("\n"):
        key = line.split("|", 1)[0]
        out.append(f"{key}|{settings.pop(key)}" if "|" in line and key in settings else line)
    out += [f"{k}|{v}" for k, v in settings.items()]
    open(game, "w").write("\n".join(out).rstrip("\n") + "\n")


def no_tutorial(lib):
    """new characters begin in the village"""
    path = os.path.join(lib, "etc", "game.txt")
    lines = ["tutorial_room|" if line.startswith("tutorial_room|") else line for line in open(path).read().split("\n")]
    open(path, "w").write("\n".join(lines))


def rows(path):
    return dict(l.split("|", 1) for l in open(path).read().split("\n") if "|" in l and not l.startswith("#"))
