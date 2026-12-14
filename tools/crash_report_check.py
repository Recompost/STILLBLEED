#!/usr/bin/env python3
"""The crash report (runtime/src/logfile.c, from a sibling recomp): an access violation
forced with ILLBLEED_TEST_CRASH_AT=<vblank> (spg.c) must leave in the log
a "[crash] exception 0xC0000005 at illbleed.exe+0x... (writing 0x10); stack
..." line whose stack has several frames,
and a minidump <log>.crash.dmp; with ILLBLEED_CRASH_DUMP=0 no minidump.

  python -I tools/crash_report_check.py --exe build/illbleed.exe [--binary extracted/files/1ST_READ.BIN]

Exit 0 pass, 1 failure, 77 SKIP (no executable or boot file, or the game
never reached the vblank).
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP = 77


def run(exe, binary, d, dump):
    os.makedirs(d, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("ILLBLEED_") or k == "ILLBLEED_GDI"}
    env.update({"ILLBLEED_RTC": "1000000000", "ILLBLEED_INI": "none", "ILLBLEED_FAST": "1", "ILLBLEED_WINDOW": "0",
                "ILLBLEED_AUDIO": "null", "ILLBLEED_HOST_INPUT": "0", "ILLBLEED_TEST_CRASH_AT": "200",
                "ILLBLEED_LOG": os.path.join(d, "log.txt"), "ILLBLEED_VMU": os.path.join(d, "vmu.bin"),
                "ILLBLEED_SAVESTATE_DIR": d, "ILLBLEED_BUGREPORT_DIR": os.path.join(d, "reports"),
                "ILLBLEED_CRASH_DUMP": "1" if dump else "0"})
    p = subprocess.run([exe, binary], cwd=d, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       timeout=600, creationflags=0x4000 if os.name == "nt" else 0)
    log = open(os.path.join(d, "log.txt"), encoding="utf-8", errors="replace").read() if os.path.exists(
        os.path.join(d, "log.txt")) else ""
    return p.returncode & 0xFFFFFFFF, log


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--binary", default=os.path.join(REPO, "extracted", "files", "1ST_READ.BIN"))
    a = ap.parse_args()
    if os.name != "nt" or not os.path.exists(a.exe) or not os.path.exists(a.binary):
        print("SKIP: no executable or boot file (or not Windows)")
        return SKIP
    work = tempfile.mkdtemp(prefix="crash_report_")
    fails = 0
    for dump in (1, 0):
        d = os.path.join(work, "dump" if dump else "nodump")
        code, log = run(a.exe, a.binary, d, dump)
        if "test: a crash at vblank" not in log:
            print(f"SKIP: the game never reached vblank 200 (exit 0x{code:08X}; no disc image?)")
            return SKIP
        m = re.search(r"^\[crash\] exception 0xC0000005 at (\S+) \(writing 0x10\); stack(( \S+)+)$", log, re.M)
        frames = m.group(2).split() if m else []
        ok = code == 0xC0000005 and m is not None and len(frames) >= 4 and frames[0] == m.group(1)
        print(("ok    " if ok else "FAIL  ") + f"{'dump' if dump else 'nodump'}: exit 0x{code:08X}, [crash] line "
              f"{'with %d frames' % len(frames) if m else 'missing'}")
        fails += not ok
        dmp = os.path.join(d, "log.txt.crash.dmp")
        has = os.path.exists(dmp) and os.path.getsize(dmp) > 4096
        with open(dmp, "rb") if has else open(os.devnull, "rb") as f:
            magic = f.read(4)
        ok = (has and magic == b"MDMP" and "[crash] minidump written to" in log) if dump else not os.path.exists(dmp)
        print(("ok    " if ok else "FAIL  ") + (f"minidump {os.path.getsize(dmp) if has else 0} bytes" if dump
                                               else "no minidump with ILLBLEED_CRASH_DUMP=0"))
        fails += not ok
    print(f"crash_report_check: {'FAIL' if fails else 'all passed'}")
    if not fails:
        shutil.rmtree(work, ignore_errors=True)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
