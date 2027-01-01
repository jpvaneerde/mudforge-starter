#!/usr/bin/env python3
"""Which play tests does a change need, and how to split them over CI jobs.

  tools/select_tests.py --base <sha>            tests for the files changed since <sha>, as JSON shards
  tools/select_tests.py --all                   every test
  tools/select_tests.py --files a b c           tests for those files (for trying it out)
Options: --shards N (default 4); --github prints just the workflow matrix. Prints {"shards":[["test_a.py",...],...],"count":n,"reason":"..."}.
A file that matches no rule below runs everything: better slow than a missed regression."""
import glob, json, re, subprocess, sys

ALL = sorted(glob.glob("test_*.py"))
# rough seconds per test, used only to split the work evenly
WEIGHT = {'test_accounts.py': 84, 'test_admin.py': 56, 'test_attributes.py': 8, 'test_barriers.py': 180, 'test_basics.py': 56, 'test_things.py': 130, 'test_own.py': 60, 'test_secrets.py': 110, 'test_builders.py': 20, 'test_classes.py': 64, 'test_combat.py': 45, 'test_directions.py': 15, 'test_effects.py': 11, 'test_events.py': 92, 'test_features.py': 48, 'test_fog.py': 9, 'test_typing.py': 110, 'test_rent.py': 60, 'test_large.py': 70, 'test_leaving.py': 80, 'test_language.py': 60, 'test_letters.py': 30, 'test_update.py': 40, 'test_housing.py': 82, 'test_inn.py': 36, 'test_lpc.py': 187, 'test_mail.py': 127, 'test_map_editor.py': 15, 'test_market.py': 40, 'test_modifiers.py': 16, 'test_modular.py': 60, 'test_security.py': 30, 'test_oidc.py': 30, 'test_olc.py': 25, 'test_overland.py': 42, 'test_protocols.py': 30, 'test_redis.py': 150, 'test_onestep.py': 150, 'test_company.py': 40, 'test_tactics.py': 90, 'test_robust.py': 34, 'test_sandbox.py': 54, 'test_scaling.py': 19, 'test_staff.py': 25, 'test_caravans.py': 60, 'test_timelimit.py': 5, 'test_walk.py': 223, 'test_web.py': 30, 'test_world.py': 40, 'test_world_mechanics.py': 16}

# content and docs: the room check is enough
NONE = [r"^lib/area/", r"^lib/room/[^/]*\.c$", r"\.md$", r"^docs/", r"^client/", r"^\.gitignore$",
        r"^tools/(pack_content|wipe_characters|make_mudlet_package|check_rooms)\."]
# (pattern, tests that cover it)
RULES = [
    (r"^lib/obj/rules\.c$", ["test_classes.py", "test_scaling.py", "test_basics.py", "test_attributes.py", "test_core_rules.py"]),
    (r"^lib/help/", ["test_language.py", "test_staff.py", "test_attributes.py", "test_world_mechanics.py", "test_basics.py"]),
    (r"^lib/map/", ["test_overland.py", "test_walk.py", "test_fog.py", "test_caravans.py", "test_directions.py"]),
    (r"^tools/(balance_sim|check_data)\.|^tools/checks/", ["test_typing.py", "test_modular.py", "test_plugins.py", "test_update.py", "test_renamed.py"]),
    (r"^tools/map_editor\.", ["test_map_editor.py"]),
    (r"^tools/(new_game|update_game)\.", ["test_new_game.py", "test_update.py"]),
    (r"^lib/obj/(login|accounts)\.c$|^lib/daemon/acct_d\.c$|^src/mail\.rs$", ["test_accounts.py", "test_login.py", "test_mail.py", "test_oidc.py", "test_robust.py", "test_security.py", "test_staff.py"]),
    (r"^lib/obj/(builder|olc)\.c$|^lib/systems/quests/qedit\.c$", ["test_builders.py", "test_olc.py", "test_staff.py", "test_modular.py"]),
    (r"^lib/daemon/(time|map|qol)_d\.c$|^lib/std/(overland|monster|tactics|foe|wayfarer|torch|food|key)\.c$|^lib/systems/(factions|quests)/",
        ["test_effects.py", "test_events.py", "test_fog.py", "test_world_mechanics.py", "test_overland.py", "test_builders.py", "test_basics.py", "test_caravans.py", "test_modular.py", "test_tactics.py"]),
    (r"^lib/systems/(caravans|smith)/", ["test_caravans.py", "test_overland.py", "test_world.py", "test_basics.py"]),
    (r"^tools/(run_tests|select_tests)\.py$", ["test_lpc.py"]),
]
# these always mean everything
# (every other path is treated as core too; this list is only for reading)
CORE = [r"^src/", r"^web/", r"^Cargo", r"^lib/master\.c$", r"^lib/std/", r"^lib/daemon/", r"^lib/obj/", r"^\.github/", r"^Dockerfile"]

def pick(files):
    chosen, why = set(), []
    for f in files:
        if re.match(r"^test_[a-z_]+\.py$", f):
            if f in ALL: chosen.add(f)
            continue
        if any(re.search(p, f) for p in NONE):
            continue
        hit = [t for p, ts in RULES if re.search(p, f) for t in ts]
        if hit:
            chosen.update(hit); continue
        return ALL, f"{f} is core code: everything runs"
    return sorted(t for t in chosen if t in ALL), f"{len(files)} files changed"

def shards(tests, n):
    out = [[] for _ in range(n)]; load = [0] * n
    for t in sorted(tests, key=lambda t: -WEIGHT.get(t, 60)):
        i = load.index(min(load)); out[i].append(t); load[i] += WEIGHT.get(t, 60)
    return [s for s in out if s]

def main(a):
    n = int(a[a.index("--shards") + 1]) if "--shards" in a else 4
    if "--all" in a:
        tests, why = ALL, "all tests"
    elif "--files" in a:
        tests, why = pick(a[a.index("--files") + 1:])
    else:
        base = a[a.index("--base") + 1] if "--base" in a else ""
        try:
            files = subprocess.run(["git", "diff", "--name-only", base, "HEAD"], capture_output=True, text=True, check=True).stdout.split()
            tests, why = pick(files)
        except Exception:
            tests, why = ALL, "could not tell what changed: everything runs"
    parts = shards(tests, n)
    if "--github" in a:
        # for a workflow matrix
        print(json.dumps({"include": [{"shard": i + 1, "tests": " ".join(t)} for i, t in enumerate(parts)]}))
        return
    print(json.dumps({"shards": parts, "count": len(tests), "reason": why}))

main(sys.argv[1:])
