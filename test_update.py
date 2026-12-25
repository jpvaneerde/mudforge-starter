"""tools/update_game.py: a newer starter goes under a game, and what is the game's own stays. And tools/check_data.py: it finds settings
and messages that nothing asks for, and words a setting can't be."""
import json, os, shutil, subprocess, sys, tempfile

tmp = tempfile.mkdtemp(); old, game = tmp + "/starter", tmp + "/game"
failed = []
def check(what, ok, seen=""):
    print(("ok - " if ok else "FAIL - ") + what)
    if not ok: failed.append(what); print("   saw:", repr(str(seen)[-900:]))
def run(*words, cwd=None):
    r = subprocess.run(words, cwd=cwd, capture_output=True, text=True); return r.returncode, r.stdout + r.stderr
def git(folder, *words): return run("git", "-c", "user.name=t", "-c", "user.email=t@t", *words, cwd=folder)
def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path, "w", encoding="utf-8").write(text)
def text(path): return open(path, encoding="utf-8").read() if os.path.isfile(path) else ""
def commit(folder, what): git(folder, "add", "-A"); return git(folder, "commit", "-qm", what)

# an older starter: this one, but for a few files
shutil.copytree(".", old, ignore=shutil.ignore_patterns(".git", "target", "__pycache__", "data", "wizards", "built", "game"))
put(old + "/lib/std/torch.c", "// an older torch\n" + text("lib/std/torch.c")); put(old + "/lib/std/food.c", "// older food\n" + text("lib/std/food.c"))
put(old + "/lib/area/tutorial/room/gate.c", "// an older gate\n" + text("lib/area/tutorial/room/gate.c"))
put(old + "/lib/std/abacus.c", "// the starter has none now\n"); os.remove(old + "/lib/std/key.c"); os.remove(old + "/lib/help/pvp.txt")
git(old, "init", "-q", "-b", "main"); commit(old, "older")
code, out = run(sys.executable, old + "/tools/new_game.py", game, "--name", "Star Dust"); check("a game from the older starter", code == 0, out)
git(game, "init", "-q", "-b", "main"); commit(game, "new")
# what its owner did
put(game + "/lib/std/food.c", text(game + "/lib/std/food.c") + "// mine\n"); put(game + "/lib/std/light.c", "// mine too\n"); put(game + "/lib/help/magic.txt", "My magic.\n")
put(game + "/lib/area/start/room/moon.c", 'inherit "std/room";\n'); put(game + "/lib/game/etc/rules.txt", "max_level|40\n"); put(game + "/README.md", "Mine.\n")
shutil.rmtree(game + "/lib/systems/pets"); put(game + "/lib/data/save.o", "x")
# the starter goes on
for f in ("lib/std/torch.c", "lib/std/food.c", "lib/std/key.c", "lib/help/pvp.txt", "lib/area/tutorial/room/gate.c"): shutil.copy(f, old + "/" + f)
os.remove(old + "/lib/std/abacus.c"); put(old + "/lib/systems/pets/new.txt", "x\n"); put(old + "/lib/std/light.c", "// the starter's own light\n")
put(old + "/lib/systems/crafting/recipes.txt", text(old + "/lib/systems/crafting/recipes.txt").rstrip("\n") + "\nnew brew|1|herb=1|1|alchemy|/area/demo/item/healing_potion|alchemist\n")
commit(old, "newer"); tool = old + "/tools/update_game.py"

code, out = run(sys.executable, tool, game); check("not over changes that are not committed", code != 0 and "not committed" in out and "older torch" in text(game + "/lib/std/torch.c"), out)
commit(game, "mine")
code, out = run(sys.executable, tool, game, "--look"); check("--look tells and changes nothing", code == 0 and "lib/std/food.c" in out and "Nothing was changed" in out and git(game, "status", "--porcelain")[1] == "", out)
shutil.copytree(game, tmp + "/unrecorded"); os.remove(tmp + "/unrecorded/.starter.json"); commit(tmp + "/unrecorded", "from before the record")
for folder, what in ((game, ""), (tmp + "/unrecorded", " (a game without a record)")):
    code, out = run(sys.executable, tool, folder); its = lambda p: text(folder + "/" + p)
    check("it runs" + what, code == 0, out)
    check("files of the starter are replaced, added and taken away" + what, "older torch" not in its("lib/std/torch.c") and its("lib/std/key.c") != "" and its("lib/help/pvp.txt") != "" and not os.path.exists(folder + "/lib/std/abacus.c"), out)
    check("a file that both changed stays, with the newer one beside it" + what, "// mine" in its("lib/std/food.c") and its("update-review/lib/std/food.c") == text("lib/std/food.c") and its("lib/std/light.c") == "// mine too\n" and "own light" in its("update-review/lib/std/light.c"), out)
    check("one that only the owner changed stays" + what, its("lib/help/magic.txt") == "My magic.\n" and not os.path.exists(folder + "/update-review/lib/help/magic.txt"), out)
    check("what is the game's own is not touched" + what, its("README.md") == "Mine.\n" and its("lib/game/etc/rules.txt") == "max_level|40\n" and its("lib/data/save.o") == "x" and its("lib/area/start/room/moon.c") != "", out)
    check("a system that was taken out stays out" + what, not os.path.exists(folder + "/lib/systems/pets"), out)
    check("the tutorial leads into the game's own area" + what, "older gate" not in its("lib/area/tutorial/room/gate.c") and "/area/start/" in its("lib/area/tutorial/room/gate.c") and "/area/demo/" not in its("lib/area/tutorial/room/gate.c"), out)
    check("a new row about the demo gets a place in the game" + what, "new brew|1|herb=1|1|alchemy|/area/start/item/healing_potion" in its("lib/game/systems/crafting/recipes.txt") and not os.path.exists(folder + "/lib/area/demo"), out)
    commit(folder, "updated"); code, out = run(sys.executable, tool, folder)
    check("a second time there is nothing to do" + what, code == 0 and "0 files replaced, 0 added, 0 taken away" in out and not os.path.exists(folder + "/update-review"), out)
code, out = run(sys.executable, tool, old); check("not over the starter itself", code != 0 and "starter itself" in out, out)
os.makedirs(tmp + "/else/lib"); put(tmp + "/else/lib/master.c", "x"); code, out = run(sys.executable, tool, tmp + "/else"); check("nor over a folder without git", code != 0 and "no way back" in out, out)

# ---- slips of the pen in a game's own files
def says(file, line):
    path = game + "/lib/game/" + file; had = text(path); put(path, had + line + "\n")
    out = run(sys.executable, "tools/check_data.py", game + "/lib")[1]; put(path, had); return out
sound = run(sys.executable, "tools/check_data.py", game + "/lib"); check("the game is sound before", "nothing" not in sound[1] and "is not one of" not in sound[1], sound[1])
for file, line, want in (("etc/rules.txt", "quit_dorp|none", "nothing asks for a setting 'quit_dorp' (is it quit_drop?)"), ("etc/rules.txt", "quit_drop|nothing", "quit_drop: 'nothing' is not one of all, carried, none"),
                         ("etc/game.txt", "tutorial_rom|/x", "nothing asks for a setting 'tutorial_rom' (is it tutorial_room?)"), ("etc/game.txt", "feature_bank|of", "feature_bank: 'of' is not one of on, off"),
                         ("etc/messages.txt", "player_quit_leave|x", "nothing says a message 'player_quit_leave' (is it player_quit_leaves?)"), ("systems/clans/messages.txt", "clan_wrod|x", "nothing says a message 'clan_wrod'"),
                         ("etc/rules.txt", "zzz_unknown|3", "note: /game/etc/rules.txt:2: nothing asks for a setting 'zzz_unknown'"), ("etc/names.txt", "bob|hole", "bob: 'hole' is not whole, part or free"), ("etc/messages.txt", "word_from|{place:bnk}", "there is no place_bnk in game.txt")):
    out = says(file, line); check(f"{file}: {line}", want in out, out)
for file, line in (("etc/rules.txt", "quit_drop|none"), ("etc/game.txt", "feature_bank|no"), ("etc/game.txt", "place_moon|on the moon")):
    out = says(file, line); check(f"{file}: {line} is fine", "nothing asks" not in out and "is not one of" not in out, out)
shutil.rmtree(tmp)
print("FAILED:" if failed else "ALL PASSED", failed or ""); sys.exit(1 if failed else 0)
