#!/usr/bin/env python3
"""A route with expectations on its log: run an input script headless and
read what the runtime and the script say (the quick menu's click tests, say:
ILLBLEED_OVERLAY_CLICKS).

  python -I tools/route_check.py --exe build/illbleed.exe --script ROUTE
         [--expect [N:]REGEX ...] [--reject REGEX ...] [--env NAME=VALUE ...]
         [--keep DIR] [--timeout SECONDS]

The run must end with exit code 0 (a `wait-mem` that times out ends a
headless run with exit code 3, so a route's waits are its assertions on the
game's state).  Every --expect must match a log line (N: at least N lines,
=N: exactly N), no --reject may match one, and nothing may run untranslated
("[interp] no translated function").  Every run is headless with host input
off, null audio, no settings file, and keeps its memory card, settings and
logs in a temporary directory (or --keep).

Exit 0 pass, 1 failure, 77 SKIP (no executable or no extracted 1ST_READ.BIN).
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BINARY = os.path.join(REPO, "extracted", "files", "1ST_READ.BIN")
BASE_ENV = {
    "ILLBLEED_RTC": "1000000000",   # bit-reproducible runs
    "ILLBLEED_INI": "none",         # no user settings
    "ILLBLEED_FAST": "1",
    "ILLBLEED_WINDOW": "0",
    "ILLBLEED_AUDIO": "null",
    "ILLBLEED_HOST_INPUT": "0",     # never the real pad or keyboard
    "ILLBLEED_OUTPUT_SIZE": "640x480",
}
SKIP = 77
INTERP = "[interp] no translated function"


def expect_spec(e):
    """an --expect: (count, exact, regex) from N:REGEX (at least N), =N:REGEX
    (exactly N) or REGEX (at least 1)"""
    m = re.match(r"(=?)(\d+):(.*)", e)
    return (int(m.group(2)), m.group(1) == "=", m.group(3)) if m else (1, False, e)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--script", required=True)
    ap.add_argument("--expect", action="append", default=[])
    ap.add_argument("--reject", action="append", default=[])
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--keep")
    ap.add_argument("--timeout", type=int, default=600)
    a = ap.parse_args()
    if not os.path.exists(a.exe) or not os.path.exists(BINARY):
        print("SKIP: no executable or no extracted 1ST_READ.BIN")
        return SKIP
    work = a.keep or tempfile.mkdtemp(prefix="routecheck_")
    os.makedirs(work, exist_ok=True)
    try:
        env = {k: v for k, v in os.environ.items() if not k.startswith("ILLBLEED_") or k == "ILLBLEED_GDI"}
        env.update(BASE_ENV)
        env.update({"ILLBLEED_INPUT_SCRIPT": os.path.abspath(a.script), "ILLBLEED_VMU": os.path.join(work, "vmu.bin"),
                    "ILLBLEED_SAVESTATE_DIR": work, "ILLBLEED_BUGREPORT_DIR": os.path.join(work, "bugreports"),
                    "ILLBLEED_PIPELINE_CACHE": os.path.join(work, "pipelines.bin")})
        env.update(dict(kv.split("=", 1) for kv in a.env))
        flags = 0x4000 if os.name == "nt" else 0   # BELOW_NORMAL_PRIORITY_CLASS
        try:
            p = subprocess.run([a.exe, BINARY], cwd=work, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=a.timeout, creationflags=flags)
            out, code = p.stdout, p.returncode
        except subprocess.TimeoutExpired as e:   # subprocess.run has ended the process
            out, code = e.stdout or b"", None
        log = out.decode("utf-8", "replace").splitlines()
        with open(os.path.join(work, "run.log"), "w", encoding="utf-8") as f:
            f.write("\n".join(log) + "\n")
        ok = True
        if code != 0:
            print("FAIL: the run ended with exit code %s:\n  %s" % (code, "\n  ".join(log[-12:])))
            ok = False
        for e in a.expect:
            n, exact, rx = expect_spec(e)
            got = sum(1 for ln in log if re.search(rx, ln))
            good = got == n if exact else got >= n
            print("%s  expect %s%s: %d line(s)" % ("ok  " if good else "FAIL", "=%d:" % n if exact else
                                                  ("%d:" % n if n > 1 else ""), rx, got))
            ok &= good
        for rx in a.reject:
            hits = [ln for ln in log if re.search(rx, ln)]
            print("%s  reject %s%s" % ("ok  " if not hits else "FAIL", rx, (": " + hits[0]) if hits else ""))
            ok &= not hits
        interp = [ln for ln in log if INTERP in ln]
        if interp:
            print("FAIL  untranslated code ran: " + interp[0])
            ok = False
        print("route_check: " + ("PASS" if ok else "FAIL") + ("" if not a.keep else " (log in %s)" % work))
        return 0 if ok else 1
    finally:
        if not a.keep:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
