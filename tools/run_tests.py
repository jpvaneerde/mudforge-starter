#!/usr/bin/env python3
"""Runs play tests, a few at a time, and says which passed and how long each took.
Usage: tools/run_tests.py [-j N] [--list] test_a.py test_b.py ...   (no names: every test_*.py)
Each test starts its own game on its own port, so they can run side by side."""
import glob, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

def run(name):
    start = time.time()
    try:
        r = subprocess.run([sys.executable, name], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=600)
        code, out = r.returncode, r.stdout + r.stderr
    except subprocess.TimeoutExpired as e:
        code, out = 124, "TIMED OUT\n" + (e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else "TIMED OUT\n"
    return name, code, time.time() - start, out

def shared_ports():
    """Two tests on one port break each other when they run side by side; say so before anything runs."""
    owner, clashes = {}, []
    for name in sorted(glob.glob("test_*.py")):
        for port in set(re.findall(r"127\.0\.0\.1[\"',: ]+(\d{4,5})", open(name, encoding="utf-8").read())):
            if port in owner and owner[port] != name:
                clashes.append(f"port {port} is used by both {owner[port]} and {name}")
            owner.setdefault(port, name)
    return clashes

def main(argv):
    clashes = shared_ports()
    if clashes:
        print("\n".join(clashes))
        return 2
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
