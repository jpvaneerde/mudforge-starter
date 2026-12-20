#!/usr/bin/env python3
"""Runs play tests, a few at a time, and says which passed and how long each took.
Usage: tools/run_tests.py [-j N] [--list] test_a.py test_b.py ...   (no names: every test_*.py)
Each test starts its own game on its own port, so they can run side by side."""
import glob, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

def run(name):
    start = time.time()
    try:
        r = subprocess.run([sys.executable, name], capture_output=True, text=True, timeout=600)
        code, out = r.returncode, r.stdout + r.stderr
    except subprocess.TimeoutExpired as e:
        code, out = 124, "TIMED OUT\n" + (e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else "TIMED OUT\n"
    return name, code, time.time() - start, out

def main(argv):
    jobs = 2
    if "-j" in argv:
        i = argv.index("-j"); jobs = int(argv[i + 1]); del argv[i:i + 2]
    names = argv or sorted(glob.glob("test_*.py"))
    started = time.time(); bad = 0
    with ThreadPoolExecutor(jobs) as pool:
        for name, code, secs, out in pool.map(run, names):
            print(f"{'ok  ' if code == 0 else 'FAIL'} {name:32s} {secs:6.1f}s", flush=True)
            if code != 0:
                bad += 1
                print("\n".join("     " + l for l in out.splitlines()[-25:]), flush=True)
    print(f"{len(names) - bad}/{len(names)} passed in {time.time() - started:.0f}s")
    return 1 if bad else 0

sys.exit(main(sys.argv[1:]))
