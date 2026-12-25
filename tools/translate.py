#!/usr/bin/env python3
"""Start or update a translation of what the game says.

  tools/translate.py nl --name Nederlands

makes lib/lang/nl/messages.txt (lib/game/lang/nl/ in a game that has a lib/game) with every message still in the first language, behind
a "# ". Translate a line and take the "# " away; what stays behind it is shown in the first language. Run it again after the
game's messages changed: your lines are kept, new messages are added at the end, and those that are gone are named.
Keep %1, %2 and the {tags}; tools/check_data.py checks them. Two more files are read from the same folder if they are there:
  commands.txt    command|words      look|kijk,k       what players may type for a command, a direction or a skill
  help/<page>.txt                                       a help page in that language"""
import argparse, glob, os, re, sys

from textfile import read_text

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def rows(path):
    if not os.path.exists(path):
        return {}
    return dict(l.split("|", 1) for l in read_text(path).split("\n") if "|" in l and l[0] not in "#-")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("code")
    ap.add_argument("--name", help="what the language calls itself")
    ap.add_argument("--lib", default=ROOT + "/lib")
    args = ap.parse_args()
    if not re.fullmatch(r"[a-z]{2,8}", args.code):
        sys.exit("The code is a few small letters, such as nl or sv.")
    lib = args.lib
    said = {}
    for path in sorted(glob.glob(lib + "/systems/*/messages.txt") + glob.glob(lib + "/game/systems/*/messages.txt")):
        said.update(rows(path))
    said.update(rows(lib + "/etc/messages.txt"))
    said.update(rows(lib + "/game/etc/messages.txt"))
    folder = f"{lib}/game/lang/{args.code}" if os.path.isdir(lib + "/game") else f"{lib}/lang/{args.code}"
    path = folder + "/messages.txt"
    mine = rows(path)
    if args.name or "language_name" not in mine:
        mine["language_name"] = args.name or args.code
    gone = [k for k in mine if k not in said]
    todo = [k for k in said if k not in mine]
    os.makedirs(folder, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# key|text. Lines behind a # are not translated yet; see tools/translate.py\n")
        f.writelines(f"{k}|{v}\n" for k, v in mine.items() if k not in gone)
        f.writelines(f"# {k}|{said[k]}\n" for k in todo)
    print(f"{path}: {len(mine) - len(gone)} translated, {len(todo)} to go.")
    if gone:
        print("Left out, because the game no longer says them: " + ", ".join(gone))


if __name__ == "__main__":
    main()
