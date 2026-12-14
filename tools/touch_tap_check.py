#!/usr/bin/env python3
"""Touch: a tap works as a click in the menus (1.1.0 handheld pass).  Windows
hands a touch screen's tap to the game as mouse messages that ImGui's backend
marks as touch, with no hover before it and the move, press and release
arriving together; the overlay's click test sends exactly that with
ILLBLEED_OVERLAY_CLICKS tap=<label>.  Each case starts the game headless with a
fresh illbleed.ini path and checks what the tap changed.

  python -I tools/touch_tap_check.py --exe build/illbleed.exe [--binary 1ST_READ.BIN] [--keep DIR]

Cases:
  prompt   the first-launch question: a tap on Enhanced picks it
  toggle   Settings > Gameplay: a tap on Fast loading switches it on, a tap
           on Close closes Settings (and saves)

Exit 0 all passed, 1 a failure, 77 SKIP (no executable or boot file).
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
SKIP = 77


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--binary", default=BINARY)
    ap.add_argument("--keep")
    ap.add_argument("--timeout", type=int, default=240)
    a = ap.parse_args()
    if not os.path.exists(a.exe) or not os.path.exists(a.binary):
        print("SKIP: no executable or boot file")
        return SKIP
    work = a.keep or tempfile.mkdtemp(prefix="touch_tap_")
    os.makedirs(work, exist_ok=True)
    fails = []

    def case(name, clicks, want_ini, want_log):
        d = os.path.join(work, name)
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
        ini = os.path.join(d, "illbleed.ini")
        env = {k: v for k, v in os.environ.items() if not k.startswith("ILLBLEED_") or k == "ILLBLEED_GDI"}
        env.update({"ILLBLEED_RTC": "1000000000", "ILLBLEED_WINDOW": "0", "ILLBLEED_AUDIO": "null",
                    "ILLBLEED_HOST_INPUT": "0", "ILLBLEED_INI": ini, "ILLBLEED_VMU": os.path.join(d, "vmu.bin"),
                    "ILLBLEED_SAVESTATE_DIR": d, "ILLBLEED_BUGREPORT_DIR": d, "ILLBLEED_LOG": os.path.join(d, "log.txt"),
                    "ILLBLEED_OVERLAY_CLICKS": clicks, "ILLBLEED_EXIT_AFTER_VBLANKS": "90"})
        p = subprocess.run([a.exe, a.binary], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                           timeout=a.timeout, creationflags=0x4000 if os.name == "nt" else 0)
        log = open(os.path.join(d, "log.txt"), encoding="utf-8", errors="replace").read() \
            if os.path.exists(os.path.join(d, "log.txt")) else ""
        text = open(ini, encoding="utf-8", errors="replace").read() if os.path.exists(ini) else ""
        checks = [(p.returncode == 0, f"exit code {p.returncode}")]
        checks += [(re.search(rx, text, re.M) is not None, f"illbleed.ini has /{rx}/") for rx in want_ini]
        checks += [(re.search(rx, log, re.M) is not None, f"log has /{rx}/") for rx in want_log]
        for ok, what in checks:
            print(("ok    " if ok else "FAIL  ") + f"{name}: {what}")
            if not ok:
                fails.append(name)

    case("prompt", "40:prompt;42:tap=Enhanced##prompt", [r"^preset = enhanced$"],
         [r'click test: tapped "Enhanced##prompt"', r"first launch: enhanced chosen"])
    case("toggle", "40:open=gameplay;42:tap=Fast loading;44:tap=Close (F1 / Back)", [r"^fast_loading = 1$"],
         [r'click test: tapped "Fast loading"', r'click test: tapped "Close \(F1 / Back\)"',
          r"click test: v44 tap=Close \(F1 / Back\) -> menu closed"])
    print(f"touch_tap_check: {'FAIL ' + ', '.join(sorted(set(fails))) if fails else 'all passed'} ({work})")
    if not a.keep and not fails:
        shutil.rmtree(work, ignore_errors=True)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
