#!/usr/bin/env python3
"""Save-state round trip: proof by determinism (runtime/src/savestate.c).

Run A boots along an input-script route, saves states at the first safe
point from each vblank N (ILLBLEED_SAVESTATE), runs on to vblank M and hashes
the guest state there (runtime/src/statehash.c).  Run B, one per state, starts
from it (ILLBLEED_LOADSTATE), runs to M and hashes.  Every area must match
(fb, the rendered picture in VRAM, included: same renderer both times).
Run A also presses F5, F9 and Shift+F9 (the script's `quick` items) after the
route with quick saves off (no ini = Original): each must only show "Quick
saves are off (Settings > Saves)", with no quick-save file and no load.

  python -I tools/savestate_roundtrip.py [--exe build/illbleed.exe] [--load-exe OTHER.exe]
         [--script tools/input_scripts/boot_to_gameplay.txt] [--at 150,960] [--hash 1100]
         [--keep DIR]

--hash takes ILLBLEED_HASH_AT's forms (n, a-b, a-b/step, comma-separated):
every checkpoint must match.  --load-exe runs B with another build: states
survive updates, so a build with different generated code that computes the
same must continue a state exactly as the build that saved it.

Exit codes: 0 pass, 1 mismatch or failure, 77 skipped (no
extracted/files/1ST_READ.BIN or no executable; ctest treats 77 as skipped).
States hold game RAM: they are written to a temporary directory (or --keep,
which must not be in the repository's tracked files) and never committed.

Isolation: every run is headless with host input off (ILLBLEED_HOST_INPUT=0)
and keeps its VMU, session log, save states, bug reports and Vulkan pipeline
cache in the work directory, so nothing is shared with a game being played
or another test.  The route runs through a wrapper script that keeps the
scripted (idle) pad on port A until after the last hash: when a script ends,
port A reads the host pad, and the v0.7.16 gate saw this test take the
play-tester's controller between vblank 950 (end of the route) and 1100
(the hash) and fail with hashes that changed from run to run.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BINARY = os.path.join(REPO, "extracted", "files", "1ST_READ.BIN")
SCRIPT = os.path.join(REPO, "tools", "input_scripts", "boot_to_gameplay.txt")
BASE_ENV = {
    "ILLBLEED_RTC": "1000000000",   # bit-reproducible runs
    "ILLBLEED_INI": "none",         # ignore a user's illbleed.ini (overlay menu settings, cheats)
    "ILLBLEED_FAST": "1",
    "ILLBLEED_WINDOW": "0",
    "ILLBLEED_AUDIO": "0",
    "ILLBLEED_HOST_INPUT": "0",     # never the real pad or keyboard (also the default when headless)
}
SKIP = 77
HASH = re.compile(r"^\[hash\] (\S+) v=(\d+) (.*)$")
SAVED = re.compile(r"\[savestate\] saved (.+) at vblank (\d+) \(cycle \d+\): ([\d.]+) MiB state, ([\d.]+) MiB file, (\d+) ms")
READ = re.compile(r"\[savestate\] read .* in (\d+) ms")
LOADED = re.compile(r"\[savestate\] loaded: vblank (\d+), .* (\d+) parked fibers? rebuilt, (\d+) ms")


def default_exe():
    for d in ("build", "build-ss"):
        p = os.path.join(REPO, d, "illbleed.exe")
        if os.path.exists(p):
            return p
    return os.path.join(REPO, "build", "illbleed.exe")


def run(exe, work, tag, env_extra, timeout):
    env = {k: v for k, v in os.environ.items() if not k.startswith("ILLBLEED_")}
    env.update(BASE_ENV)
    env.update({   # everything the game writes stays in the work directory
        "ILLBLEED_LOG": os.path.join(work, f"session_{tag}.txt"),
        "ILLBLEED_SAVESTATE_DIR": work,
        "ILLBLEED_BUGREPORT_DIR": os.path.join(work, "bugreports"),
        "ILLBLEED_PIPELINE_CACHE": os.path.join(work, "pipelines.bin"),
        "ILLBLEED_INTERP_LOG": os.path.join(work, f"interp_{tag}.txt"),
    })
    env.update(env_extra)
    env["ILLBLEED_HASH_OUT"] = os.path.join(work, f"hash_{tag}.txt")
    t0 = time.time()
    p = subprocess.run([exe, BINARY], cwd=work, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=timeout)
    log = p.stdout.decode("utf-8", "replace").splitlines()
    with open(os.path.join(work, f"log_{tag}.txt"), "w") as f:
        f.write("\n".join(log) + "\n")
    hashes = {}
    if os.path.exists(env["ILLBLEED_HASH_OUT"]):
        for line in open(env["ILLBLEED_HASH_OUT"]):
            m = HASH.match(line.strip())
            if m:
                hashes[m.group(1)] = (int(m.group(2)), dict(kv.split("=", 1) for kv in m.group(3).split()))
    if p.returncode != 0:
        print(f"[{tag}] exit code {p.returncode}; last output:\n  " + "\n  ".join(log[-12:]))
    return hashes, log, time.time() - t0, p.returncode


def hash_points(spec):
    """the vblanks of an ILLBLEED_HASH_AT value (statehash.c's forms)"""
    out = []
    for part in spec.split(","):
        part = part.strip()
        if not part:
            continue
        rng, _, step = part.partition("/")
        lo, _, hi = rng.partition("-")
        lo = int(lo)
        hi = int(hi) if hi else lo
        out += range(lo, hi + 1, int(step) if step else 1)
    return sorted(set(out))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", default=default_exe())
    ap.add_argument("--script", default=SCRIPT)
    ap.add_argument("--at", default="150,960", help="vblanks N to save at (comma-separated)")
    ap.add_argument("--load-exe", help="executable for the runs from the states (default: --exe)")
    ap.add_argument("--hash", default="1100", help="vblanks M to compare at (after every N): n, a-b, a-b/step, ...")
    ap.add_argument("--keep", help="directory for states, logs and hashes (kept)")
    ap.add_argument("--timeout", type=int, default=1800)
    a = ap.parse_args()
    a.script = os.path.abspath(a.script)   # the runs start in the work directory
    if not os.path.exists(BINARY):
        print(f"SKIP: {BINARY} not found (extract the disc first)")
        return SKIP
    if not os.path.exists(a.exe):
        print(f"SKIP: {a.exe} not found")
        return SKIP
    a.load_exe = a.load_exe or a.exe
    if not os.path.exists(a.load_exe):
        print(f"SKIP: {a.load_exe} not found")
        return SKIP
    ns = [int(x) for x in a.at.split(",") if x.strip()]
    ms = hash_points(a.hash)
    if not ms or any(n >= min(ms) for n in ns):
        print("every --at must be before --hash")
        return 1
    work = a.keep or tempfile.mkdtemp(prefix="ssrt_")
    os.makedirs(work, exist_ok=True)
    # run to a little past M (vblanks at 59.94 Hz), then exit
    exit_after = f"{max(ms) / 59.94 + 1.5:.2f}"
    try:
        # the route, then an idle press after the last hash: the script (not
        # the host pad) drives port A up to every checkpoint.  After the route,
        # F5, F9 and Shift+F9 with quick saves off (ILLBLEED_INI=none is
        # Original): each only says so, writes and loads nothing, and changes
        # no guest state (the hashes after it still match)
        route = os.path.join(work, "route.txt")
        with open(route, "w") as f:
            f.write(f"include {a.script}\nsavestate quick\nloadstate quick\nloadstate quick-backup\n"
                    f"{max(ms) + 30} - 1\n")
        a.script = route
        states = {n: os.path.join(work, f"state_{n}.ilbstate") for n in ns}
        env_a = {
            "ILLBLEED_INPUT_SCRIPT": a.script,
            "ILLBLEED_VMU": os.path.join(work, "vmu_A.bin"),
            "ILLBLEED_SAVESTATE": ";".join(f"{states[n]}@{n}" for n in ns),
            "ILLBLEED_HASH_AT": str(a.hash),
            "ILLBLEED_EXIT_AFTER": exit_after,
        }
        ha, log_a, dt_a, rc = run(a.exe, work, "A", env_a, a.timeout)
        saved = {}
        for line in log_a:
            m = SAVED.search(line)
            if m:
                saved[os.path.normcase(m.group(1))] = (int(m.group(2)), float(m.group(3)), float(m.group(4)), int(m.group(5)))
        labels = [f"v{m:06d}" for m in ms]
        missing = [l for l in labels if l not in ha]
        if missing:
            print(f"FAIL: run A has no hash at {', '.join(missing[:5])} (see {work}/log_A.txt)")
            return 1
        print(f"run A: {dt_a:.0f} s, {len(labels)} checkpoint(s) v={ha[labels[0]][0]}..{ha[labels[-1]][0]}")
        failures = 0
        off = sum(1 for line in log_a if line.endswith("[savestate] message: Quick saves are off (Settings > Saves)"))
        quick = [p for p in os.listdir(work) if p.startswith("quicksave")]
        acted = [line for line in log_a if "quicksave" in line or "[savestate] loaded:" in line]
        if off != 3 or quick or acted:
            print(f"  quick saves off: FAIL, {off} of 3 messages, files {quick}, actions {acted[:3]}")
            failures += 1
        else:
            print("  quick saves off: F5, F9 and Shift+F9 each said so; nothing saved or loaded")
        for n in ns:
            info = saved.get(os.path.normcase(states[n]))
            if not info or not os.path.exists(states[n]):
                print(f"  N={n}: FAIL, no state saved (no safe point before the run ended?)")
                failures += 1
                continue
            env_b = {
                "ILLBLEED_INPUT_SCRIPT": a.script,
                "ILLBLEED_VMU": os.path.join(work, f"vmu_B{n}.bin"),
                "ILLBLEED_LOADSTATE": states[n],
                "ILLBLEED_LOADSTATE_VMU": "1",
                "ILLBLEED_HASH_AT": str(a.hash),
                "ILLBLEED_EXIT_AFTER": exit_after,
            }
            hb, log_b, dt_b, rc = run(a.load_exe, work, f"B{n}", env_b, a.timeout)
            rd = next((int(m.group(1)) for m in map(READ.search, log_b) if m), None)
            ld = next((m for m in map(LOADED.search, log_b) if m), None)
            perf = (f"saved at v={info[0]}: {info[1]:.1f} MiB state, {info[2]:.1f} MiB file, save {info[3]} ms, "
                    f"read {rd} ms, restore {ld.group(3) if ld else '?'} ms, "
                    f"{ld.group(2) if ld else '?'} fibers rebuilt")
            missing = [l for l in labels if l not in hb]
            if missing:
                print(f"  N={n}: FAIL, run B has no hash at {', '.join(missing[:5])} ({perf}; see {work}/log_B{n}.txt)")
                failures += 1
                continue
            bad = None
            for label in labels:   # the first checkpoint that differs
                va, vals_a = ha[label]
                vb, vals_b = hb[label]
                diff = [k for k in sorted(set(vals_a) | set(vals_b)) if vals_a.get(k) != vals_b.get(k)]
                if va != vb:
                    diff.insert(0, "vblank")
                if diff:
                    bad = (label, diff, vals_a, vals_b)
                    break
            if bad:
                label, diff, vals_a, vals_b = bad
                print(f"  N={n}: MISMATCH at {label} in {', '.join(diff)} ({perf})")
                for k in diff:
                    if k != "vblank":
                        print(f"      {k:5s} A {vals_a.get(k)}  B {vals_b.get(k)}")
                failures += 1
            else:
                print(f"  N={n}: identical at {len(labels)} checkpoint(s) "
                      f"v={hb[labels[0]][0]}..{hb[labels[-1]][0]} ({perf})")
        print("PASS" if not failures else f"FAIL ({failures} of {len(ns) + 1} checks)")
        return 1 if failures else 0
    finally:
        if not a.keep:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
