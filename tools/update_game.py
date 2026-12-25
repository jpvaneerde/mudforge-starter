#!/usr/bin/env python3
"""Put a newer starter under a game that was made from an older one. Run it from the folder of the newer starter:

  git pull                                         (in the starter: the newest one)
  python3 tools/update_game.py ../my-mud --look    says what it would do, and changes nothing
  python3 tools/update_game.py ../my-mud           does it

The starter's files are replaced, new ones are added, and those the starter no longer has are taken away. What is yours stays as it is:
lib/game, your areas, what was built in the game, the players, README.md, and every file of the starter that you changed or took away. When the
starter has a newer version of a file that you changed, that version is put in update-review/ in your game, for you to compare.

The game has to be under git with everything committed, so that you can always go back; --anyway goes on without that."""
import argparse, os, shutil, subprocess, sys

import new_game as new
from textfile import read_text, write_text
from new_game import RECORD, SOURCE, blob

REVIEW = "update-review"
# made anew for each game, so it always differs
MADE = {"client/mudforge.mpackage"}


def git(folder, *words):
    return subprocess.run(["git", *words], cwd=folder, capture_output=True, text=True, encoding="utf-8", errors="replace")


def seen(path, data):
    """what a file of the game was in the starter, if nobody changed it: as it is, or with the demo's paths put back"""
    names = {blob(data)}
    if path.startswith("lib/area/"):
        try: names.add(blob(new.moved_back(data.decode("utf-8").replace("\r\n", "\n")).encode()))
        except UnicodeDecodeError: pass
    return names


def older(target):
    """for a game without a record: the version in this starter's history that it is most like, as path : name of the content"""
    commits = git(SOURCE, "rev-list", "HEAD").stdout.split()
    if git(SOURCE, "rev-parse", "--is-shallow-repository").stdout.strip() == "true" or not commits:
        sys.exit("This game does not say which starter it came from, and this copy of the starter has no history to find it in.\n"
                 "Get the starter with 'git clone' (the whole of it) and try again.")
    have, best = {}, (0, {})
    for commit in commits:
        tree = {}
        for line in git(SOURCE, "-c", "core.quotepath=off", "ls-tree", "-r", commit).stdout.splitlines():
            about, path = line.split("\t", 1)
            tree[path] = about.split()[2]
        same = 0
        for path, name in tree.items():
            if path not in have:
                full = os.path.join(target, path)
                have[path] = seen(path, open(full, "rb").read()) if os.path.isfile(full) else set()
            same += name in have[path]
        if same > best[0]: best = (same, tree)
    if best[0] < 50: sys.exit(f"{target} does not look like a game made from this starter.")
    return best[1]


def main():
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument("game", help="the folder of your game")
    words.add_argument("--look", action="store_true", help="only say what would happen")
    words.add_argument("--anyway", action="store_true", help="also when the game is not under git, or has changes that are not committed")
    given = words.parse_args()
    target = os.path.abspath(given.game)
    if not os.path.isfile(os.path.join(target, "lib", "master.c")): sys.exit(f"{given.game} is not the folder of a game (it has no lib/master.c).")
    if os.path.realpath(target) == os.path.realpath(SOURCE): sys.exit("That is the starter itself: name the folder of your game.")
    if not given.look and not given.anyway:
        state = git(target, "status", "--porcelain")
        if state.returncode: sys.exit("This game is not under git, so there would be no way back. Make a copy of the folder, then use --anyway.")
        if state.stdout.strip(): sys.exit("This game has changes that are not committed. Commit them first (or use --anyway).")

    # a game that kept the demo keeps getting it
    demo = os.path.isdir(os.path.join(target, "lib", "area", "demo"))
    record = os.path.join(target, RECORD)
    if os.path.isfile(record):
        import json
        base = json.loads(read_text(record))["files"]
    else:
        base = older(target)
    now = [n for n in new.starter_files(SOURCE, demo) if n not in MADE]
    apart = lambda p: p == "README.md" or p in MADE or p.startswith(("lib/game/", "lib/data/")) or not demo and p.startswith("lib/area/demo/")
    base = {p: name for p, name in base.items() if not apart(p)}
    there = {p for p in base if os.path.isfile(os.path.join(target, p))}
    # a system whose folder the game took out stays out, with what is new in it
    out = {d for d in {"/".join(p.split("/")[:3]) for p in base if p.startswith("lib/systems/")} if not any(p.startswith(d + "/") for p in there)}

    replaced, added, removed, review, kept, gone, absent = [], [], [], [], [], [], []
    for path in now:
        data = open(os.path.join(SOURCE, path), "rb").read()
        name, full = blob(data), os.path.join(target, path)
        if not os.path.isfile(full):
            if path in base or "/".join(path.split("/")[:3]) in out: absent.append(path)
            else: added.append(path)
            continue
        mine = seen(path, open(full, "rb").read())
        if name in mine: continue
        if path in base and base[path] in mine: replaced.append(path)
        elif path in base and base[path] == name: kept.append(path)
        else: review.append(path)
    for path in sorted(there - set(now)):
        if base[path] in seen(path, open(os.path.join(target, path), "rb").read()): removed.append(path)
        else: gone.append(path)

    def put(path, to):
        os.makedirs(os.path.dirname(to), exist_ok=True)
        shutil.copy(os.path.join(SOURCE, path), to)
        if path.startswith("lib/area/") and path.endswith((".c", ".txt")) and not demo:
            text = read_text(to)
            if "/area/demo/" in text: write_text(to, new.moved(text))

    # rows of the starter's tables that point into the demo: the game has its own in lib/game, and gets those that are new
    rows, tables = [], []
    if not demo:
        many = {}
        for line in read_text(os.path.join(SOURCE, "lib/etc/schema.txt")).split("\n"):
            f = line.strip().split("|")
            if len(f) > 4 and f[4].isdigit(): many[f[0]] = int(f[4])
        for path, lines in new.demo_rows(os.path.join(SOURCE, "lib")).items():
            mine = os.path.join(target, "lib", "game") + path
            had = read_text(mine).split("\n") if os.path.isfile(mine) else []
            if "!replace" in had: continue
            count = many.get("/etc/" + os.path.basename(path), many.get(path, 1))
            key = lambda l: "|".join(l.split("|")[:count])
            names = {key(l.lstrip("-")) for l in had if l and l[0] != "#"}
            fresh = [l for l in lines if key(l) not in names]
            # (the settings of a new game leave the raid boss of the demo out on purpose)
            if path == "/etc/game.txt": fresh = [l for l in fresh if not l.startswith("raid_")]
            if fresh: tables.append((mine, had, fresh)); rows += [f"lib/game{path}: {key(l)}" for l in fresh]

    if not given.look:
        shutil.rmtree(os.path.join(target, REVIEW), ignore_errors=True)
        for path in replaced + added: put(path, os.path.join(target, path))
        for path in review: put(path, os.path.join(target, REVIEW, path))
        for path in removed:
            os.remove(os.path.join(target, path))
            try: os.removedirs(os.path.dirname(os.path.join(target, path)))
            except OSError: pass
        for mine, had, fresh in tables: new.write(mine, "\n".join([l for l in had if l] + fresh) + "\n")
        if not demo: rows += [f"lib{new.AREA}/item/{item}.c" for item in new.bring_items(target)]
        new.record(target, demo)

    would = "would be " if given.look else ""
    print(f"{len(replaced)} files {would}replaced, {len(added)} {would}added, {len(removed)} {would}taken away.")
    def tell(what, paths):
        if paths: print(f"\n{what}\n" + "\n".join("  " + p for p in paths[:40]) + (f"\n  and {len(paths) - 40} more" if len(paths) > 40 else ""))
    tell(f"You changed these, and so did the starter. Yours stayed; the starter's {would or 'is '}in {REVIEW}/, to compare:", review)
    tell("You changed these, and the starter no longer has them. Yours stayed:", gone)
    tell("The starter's tables have new rows that point into the demo; your game got its own:", rows)
    if kept: print(f"\n{len(kept)} files of the starter that you changed stayed as they are; the starter did not change those.")
    if absent: print(f"\n{len(absent)} files that you took out stay out.")
    if given.look: print("\nNothing was changed. Without --look it is done.")
    else:
        print("\nWhat check_data.py says about your game now:")
        sys.stdout.flush()
        subprocess.run([sys.executable, os.path.join(target, "tools", "check_data.py")])
        print("\nNext, in your game: cargo build --release, tools/check_rooms.py, and commit."
              + (f" Delete {REVIEW}/ when you are done with it." if review else "") + ("" if "client/mudforge.xml" not in replaced else " tools/make_mudlet_package.py builds the new Mudlet package."))


if __name__ == "__main__":
    main()
