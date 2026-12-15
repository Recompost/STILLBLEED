#!/usr/bin/env python3
"""The crash report (runtime/src/logfile.c, from a sibling recomp): an access violation
forced with ILLBLEED_TEST_CRASH_AT=<vblank> (spg.c) must leave in the log
a "[crash] exception 0xC0000005 at illbleed.exe+0x... (writing 0x10)" line,
then a "[crash] stack ..." line with several frames starting there,
and a minidump <log>.crash.dmp; with ILLBLEED_CRASH_DUMP=0 no minidump.
A stack overflow (ILLBLEED_TEST_CRASH_KIND=overflow: endless recursion where
the vblank runs) must leave the fixed line "[crash] exception 0xC00000FD
(stack overflow) at 0x<address>", the log's last lines before it, and then
"[crash] stack overflow at illbleed.exe+0x...: no stack walk, no minidump".
ILLBLEED_TEST_CRASH_KIND=overflow_fiber does the same on one of the game's
host fibers (fiber.c); both must report a 64 KiB stack guarantee where the
overflow happened (SetThreadStackGuarantee is per fiber).

  python -I tools/crash_report_check.py --exe build/illbleed.exe [--binary extracted/files/1ST_READ.BIN]

Exit 0 pass, 1 failure (also a crash, or no log, without the test's crash
line: the log was lost), 77 SKIP (no executable or boot file, or the game
ended normally before the vblank).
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


def run(exe, binary, d, dump, kind=""):
    os.makedirs(d, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("ILLBLEED_") or k == "ILLBLEED_GDI"}
    env.update({"ILLBLEED_RTC": "1000000000", "ILLBLEED_INI": "none", "ILLBLEED_FAST": "1", "ILLBLEED_WINDOW": "0",
                "ILLBLEED_AUDIO": "null", "ILLBLEED_HOST_INPUT": "0", "ILLBLEED_TEST_CRASH_AT": "200",
                "ILLBLEED_LOG": os.path.join(d, "log.txt"), "ILLBLEED_VMU": os.path.join(d, "vmu.bin"),
                "ILLBLEED_SAVESTATE_DIR": d, "ILLBLEED_BUGREPORT_DIR": os.path.join(d, "reports"),
                "ILLBLEED_CRASH_DUMP": "1" if dump else "0"})
    if kind:
        env["ILLBLEED_TEST_CRASH_KIND"] = kind
    p = subprocess.run([exe, binary], cwd=d, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       timeout=600, creationflags=0x4000 if os.name == "nt" else 0)
    has_log = os.path.exists(os.path.join(d, "log.txt"))
    log = open(os.path.join(d, "log.txt"), encoding="utf-8", errors="replace").read() if has_log else ""
    return p.returncode & 0xFFFFFFFF, log, has_log


def lost(tag, code, log, has_log, test_line):
    """None when the test's own line is in the log; else 1 (a crash, or no log: the
    log lost its last lines) or SKIP (the game ended normally before vblank 200)"""
    if test_line in log:
        return None
    if code >= 0xC0000000 or not has_log:
        print(f"FAIL  {tag}: exit 0x{code:08X}, "
              f"{'the log is missing' if not has_log else 'the log lost its last lines'} (no test crash line)")
        return 1
    print(f"SKIP: the game never reached vblank 200 (exit 0x{code:08X}; no disc image?)")
    return SKIP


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
        tag = "dump" if dump else "nodump"
        d = os.path.join(work, tag)
        code, log, has_log = run(a.exe, a.binary, d, dump)
        r = lost(tag, code, log, has_log, "test: a crash at vblank")
        if r is not None:
            return r
        # the first line goes out (and the log is flushed) before the stack is walked
        m = re.search(r"^\[crash\] exception 0xC0000005 at (\S+) \(writing 0x10\)$", log, re.M)
        s = re.search(r"^\[crash\] stack(( \S+)+)$", log, re.M)
        frames = s.group(1).split() if s else []
        ok = code == 0xC0000005 and m is not None and len(frames) >= 4 and frames[0] == m.group(1)
        print(("ok    " if ok else "FAIL  ") + f"{tag}: exit 0x{code:08X}, [crash] lines "
              f"{'with %d frames' % len(frames) if m and s else 'missing'}")
        fails += not ok
        dmp = os.path.join(d, "log.txt.crash.dmp")
        has = os.path.exists(dmp) and os.path.getsize(dmp) > 4096
        with open(dmp, "rb") if has else open(os.devnull, "rb") as f:
            magic = f.read(4)
        ok = (has and magic == b"MDMP" and "[crash] minidump written to" in log) if dump else not os.path.exists(dmp)
        print(("ok    " if ok else "FAIL  ") + (f"minidump {os.path.getsize(dmp) if has else 0} bytes" if dump
                                               else "no minidump with ILLBLEED_CRASH_DUMP=0"))
        fails += not ok

    # a stack overflow: the fixed first line, the log before it, where it was;
    # overflow_fiber: the same on one of the game's host fibers (fiber.c), whose
    # 64 KiB stack guarantee is set per fiber (fiber_main)
    for kind in ("overflow", "overflow_fiber"):
        d = os.path.join(work, kind)
        code, log, has_log = run(a.exe, a.binary, d, 1, kind)
        r = lost(kind, code, log, has_log, "test: a stack overflow at vblank")
        if r is not None:
            return r
        first = re.search(r"^\[crash\] exception 0xC00000FD \(stack overflow\) at 0x[0-9A-F]{16}$", log, re.M)
        where = re.search(r"^\[crash\] stack overflow at (\S+): no stack walk, no minidump$", log, re.M)
        ok = code == 0xC00000FD and first is not None and where is not None and where.start() > first.start()
        print(("ok    " if ok else "FAIL  ") + f"{kind}: exit 0x{code:08X}, fixed line {'there' if first else 'MISSING'}, "
              f"where line {'there' if where else 'MISSING'}")
        fails += not ok
        t = re.search(r"test: a stack overflow at vblank \d+ on host fiber (\d+), stack guarantee (\d+)", log)
        fib, guar = (int(t.group(1)), int(t.group(2))) if t else (-1, 0)
        ok = guar >= 65536 and (fib > 0 if kind == "overflow_fiber" else fib >= 0)
        print(("ok    " if ok else "FAIL  ") + f"{kind}: on host fiber {fib}, stack guarantee {guar} (64 KiB wanted)")
        fails += not ok
        ok = not os.path.exists(os.path.join(d, "log.txt.crash.dmp"))
        print(("ok    " if ok else "FAIL  ") + f"{kind}: no minidump")
        fails += not ok

    print(f"crash_report_check: {'FAIL' if fails else 'all passed'}")
    if not fails:
        shutil.rmtree(work, ignore_errors=True)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
