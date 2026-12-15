#!/usr/bin/env python3
"""The quick menu driven by keys, headless (overlay.cpp's click test: key=, qmsel=,
qmslide=).  Each case is a bug that the mouse-driven tests did not see:

  run 1, the boot route, then the quick menu over the game (volume 33 in the ini):
    title   "Title screen" chosen with Space asks its question, which stays up
            (it answered itself, Cancel, in the same frame); Space again cancels
    quit    "Quit game" chosen with Enter: the same
    devkey  Shift+F1 over the menu with developer mode off: the menu stays and
            the game's controls stay with it (the menu went, the controls
            stayed dead); closing it gives the game its pad back
    slider  a click on the Volume slider with the volume off the 5-step grid
            (33) sets 50 at once (it stepped 38, 33, 38, ... for ever: a hang)
  run 2, no route (a quick save at the title), the save folder unwritable:
    saving  the menu's Quick save that fails stops saying "Saving..." (the row
            stayed on it)
  runs 3 and 4, no route, each with its own illbleed.ini:
    assist  the Assists row opened with Enter, Down, Enter switches "No
            bleeding" on: the row reads "Assists · On", the ini has
            cheat_no_bleed = 1
    assist off  from an ini with it on, Right opens the column, Down, Left
            switches it off: the row reads "Assists", the ini has
            cheat_no_bleed = 0; qmassist=1 (the click test's switch) then
            turns it on and off again the same way
  run 5, no route, its own illbleed.ini:
    assist lr  Left on an assist that is off goes back (the column closes)
            and does not switch it on; a held Right switches it on once and a
            held Left off once (no key repeat); Left again goes back
  run 6, no route, pad_quick_chord on:
    chord   Back held, LB, then RB added and LB let go: one quick load and
            no quick save (it fired again for RB, and the save replaced the
            load still waiting)

  python -I tools/quickmenu_keys_check.py [--exe build/illbleed.exe] [--keep DIR]

Exit codes: 0 pass, 1 failure, 77 skipped (no extracted 1ST_READ.BIN or no
executable).  Everything a run writes stays in the work directory (a
temporary one unless --keep).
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
ROUTE = os.path.join(REPO, "tools", "input_scripts", "boot_to_gameplay.txt")
BASE_ENV = {
    "ILLBLEED_RTC": "1000000000",
    "ILLBLEED_INI": "none",
    "ILLBLEED_FAST": "1",
    "ILLBLEED_WINDOW": "0",
    "ILLBLEED_AUDIO": "null",
    "ILLBLEED_HOST_INPUT": "0",
    "ILLBLEED_QUICK_SAVES": "1",
}
SKIP = 77


def default_exe():
    for d in ("build", "build-ss"):
        p = os.path.join(REPO, d, "illbleed.exe")
        if os.path.exists(p):
            return p
    return os.path.join(REPO, "build", "illbleed.exe")


def run(exe, work, tag, env_extra, timeout):
    d = os.path.join(work, tag)
    os.makedirs(d, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("ILLBLEED_") or k == "ILLBLEED_GDI"}
    env.update(BASE_ENV)
    env.update({
        "ILLBLEED_LOG": os.path.join(d, "session.txt"),
        "ILLBLEED_SAVESTATE_DIR": d,
        "ILLBLEED_VMU": os.path.join(d, "vmu.bin"),
        "ILLBLEED_BUGREPORT_DIR": os.path.join(d, "bugreports"),
        "ILLBLEED_PIPELINE_CACHE": os.path.join(work, "pipelines.bin"),
    })
    env.update(env_extra)
    flags = 0x4000 if os.name == "nt" else 0   # BELOW_NORMAL_PRIORITY_CLASS
    try:
        p = subprocess.run([exe, BINARY], cwd=d, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=timeout, creationflags=flags)
        out, code = p.stdout, p.returncode
    except subprocess.TimeoutExpired as e:   # subprocess.run has ended the process
        out, code = e.stdout or b"", None
    text = out.decode("utf-8", "replace")
    with open(os.path.join(d, "log.txt"), "w", encoding="utf-8") as f:
        f.write(text)
    return text, code


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", default=default_exe())
    ap.add_argument("--keep")
    ap.add_argument("--timeout", type=int, default=300)
    a = ap.parse_args()
    if not os.path.exists(BINARY):
        print(f"SKIP: {BINARY} not found (extract the disc first)")
        return SKIP
    if not os.path.exists(a.exe):
        print(f"SKIP: {a.exe} not found")
        return SKIP
    work = a.keep or tempfile.mkdtemp(prefix="qmkeys_")
    os.makedirs(work, exist_ok=True)
    fails = []

    def check(ok, what):
        print(f"  {'ok  ' if ok else 'FAIL'} {what}")
        if not ok:
            fails.append(what)

    def step(text, v, act):   # the click test's line for that step
        m = re.search(rf"^\[overlay\] click test: v{v} {re.escape(act)} -> (.*)$", text, re.M)
        return m.group(1) if m else ""

    try:
        s_route = os.path.join(work, "route.txt")
        with open(s_route, "w") as f:
            f.write(f"include {ROUTE}\n1060 - 1\n")
        s_idle = os.path.join(work, "idle.txt")
        with open(s_idle, "w") as f:
            f.write("420 - 1\n")

        clicks = ("1000:quick;1000:qmsel=Title screen;1001:key=Space;1003:key=Space;"
                  "1004:qmsel=Quit game;1005:key=Enter;1007:key=Enter;"
                  "1008:key=Shift+F1;1009:qmslide=Volume,0.5;1010:close")
        text, code = run(a.exe, work, "keys", {"ILLBLEED_INPUT_SCRIPT": s_route, "ILLBLEED_OVERLAY_CLICKS": clicks,
                                              "ILLBLEED_VOLUME": "33", "ILLBLEED_EXIT_AFTER": "18"}, a.timeout)
        print(f"run 1 (route, keys): exit {code}")
        check(code == 0, "run 1 ended by itself (no hang)")
        check("[overlay] return to title: asking" in text and "(title question)" in step(text, 1001, "key=Space"),
              "title: Space on the row asks, and the question stays up")
        check("return to title: cancelled" in text and
              text.find("return to title: cancelled") > text.find("click test: v1001 key=Space"),
              "title: Space again answers it (Cancel)")
        check("[overlay] quit: asking" in text and "(quit question)" in step(text, 1005, "key=Enter"),
              "quit: Enter on the row asks, and the question stays up")
        check("[overlay] quit: cancelled" in text and
              text.find("[overlay] quit: cancelled") > text.find("click test: v1005 key=Enter"),
              "quit: Enter again answers it (Cancel)")
        check("developer menu: developer mode is off" in text and
              step(text, 1008, "key=Shift+F1").startswith("menu quick, game pad held idle"),
              "devkey: Shift+F1 (developer mode off) leaves the quick menu up, the pad with it")
        check("[overlay] click test: Volume slider at 50" in text, "slider: a click from 33 sets 50")
        check(step(text, 1010, "close").startswith("menu closed, game pad live"), "close: the game's pad live again")

        d_s = os.path.join(work, "saving")
        os.makedirs(os.path.join(d_s, "quicksave.ilbstate.tmp"), exist_ok=True)   # the write cannot open its file
        text, code = run(a.exe, work, "saving", {"ILLBLEED_INPUT_SCRIPT": s_idle, "ILLBLEED_EXIT_AFTER": "7",
                                                "ILLBLEED_OVERLAY_CLICKS": "300:quick;300:qm=Quick save;"
                                                                          "330:qmsel=Resume;332:close"}, a.timeout)
        print(f"run 2 (a quick save that fails): exit {code}")
        check(code == 0, "run 2 ended by itself")
        check("[overlay] quick menu: quick save asked for" in text and "[savestate] cannot write" in text,
              "saving: the menu's quick save was asked for and not written")
        check("[overlay] quick menu: the quick save ended without a result" in text,
              "saving: the row stops saying Saving")

        def ini_value(tag, key):
            p = os.path.join(work, tag, "illbleed.ini")
            if not os.path.exists(p):
                return None
            for ln in open(p, encoding="utf-8"):
                m = re.match(r"\s*([a-z0-9_]+)\s*=\s*(.*?)\s*$", ln)
                if m and m.group(1) == key:
                    return m.group(2)
            return None

        def assist_lines(text):
            return [ln for ln in text.splitlines() if ln.startswith("[overlay] quick menu: assist ")]

        def assist_run(tag, ini_text, clicks):
            d = os.path.join(work, tag)
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, "illbleed.ini"), "w", encoding="utf-8") as f:
                f.write(ini_text)
            return run(a.exe, work, tag, {"ILLBLEED_INPUT_SCRIPT": s_idle, "ILLBLEED_EXIT_AFTER": "7",
                                          "ILLBLEED_INI": os.path.join(d, "illbleed.ini"),
                                          "ILLBLEED_OVERLAY_CLICKS": clicks}, a.timeout)

        text, code = assist_run("assist", "preset = enhanced\n",
                                "300:quick;300:qmsel=Assists;301:key=Enter;303:key=Down;305:key=Enter;307:close")
        print(f"run 3 (an assist switched on with keys): exit {code}")
        check(code == 0, "run 3 ended by itself")
        lines = assist_lines(text)
        check(len(lines) == 1 and '"No bleeding" on (cheat_no_bleed = 1), row "Assists · On"' in lines[0],
              'assist: Enter, Down, Enter switch "No bleeding" on and the row says On')
        check(ini_value("assist", "cheat_no_bleed") == "1", "assist: illbleed.ini has cheat_no_bleed = 1")
        check(ini_value("assist", "cheat_invincible") in (None, "0"), "assist: the row above it stays off")

        text, code = assist_run("assist_off", "preset = enhanced\ncheat_no_bleed = 1\n",
                                "300:quick;300:qmsel=Assists;301:key=Right;303:key=Down;305:key=Left;"
                                "307:qmassist=1;309:qmassist=1;311:close")
        print(f"run 4 (switched off with keys, then the click test's switch): exit {code}")
        check(code == 0, "run 4 ended by itself")
        lines = assist_lines(text)
        check(len(lines) == 3 and '"No bleeding" off (cheat_no_bleed = 0), row "Assists"' in lines[0],
              'assist off: Right, Down, Left switch it off and the row reads "Assists"')
        check(len(lines) == 3 and 'on (cheat_no_bleed = 1), row "Assists · On"' in lines[1] and
              'off (cheat_no_bleed = 0), row "Assists"' in lines[2], "assist off: qmassist=1 switches it on, then off")
        check(ini_value("assist_off", "cheat_no_bleed") == "0", "assist off: illbleed.ini has cheat_no_bleed = 0")

        def column(text, v):   # the quick menu's open column after step v (3: Assists, 0: none)
            m = re.search(rf"^\[overlay\] click test: v{v} quick menu column (\d+)$", text, re.M)
            return int(m.group(1)) if m else None

        text, code = assist_run("assist_lr", "preset = enhanced\n",
                                "300:quick;300:qmsel=Assists;301:key=Right;303:key=Left;305:key=Right;"
                                "307:keyhold=Right,60;309:keyhold=Left,60;311:keyhold=Left,60;313:close")
        print(f"run 5 (Left / Right in the Assists column, a held key): exit {code}")
        check(code == 0, "run 5 ended by itself")
        lines = assist_lines(text)
        check(column(text, 301) == 3 and column(text, 303) == 0 and column(text, 305) == 3,
              "assist lr: Left on an assist that is off goes back (the column closes)")
        check(len(lines) == 2 and '"Invincibility" on' in lines[0] and '"Invincibility" off' in lines[1],
              "assist lr: Left on an off assist does not switch it on; a held Right switches it on once, "
              f"a held Left off once ({len(lines)} switch(es))")
        check(column(text, 307) == 3 and column(text, 309) == 3 and column(text, 311) == 0,
              "assist lr: Left that switched it off stays in the column; Left again goes back")
        check(ini_value("assist_lr", "cheat_invincible") in (None, "0"), "assist lr: illbleed.ini has it off")

        # Back + LB, then RB added and LB let go while Back stays down: one quick
        # load, no quick save (the chord fired on every change and the save replaced
        # the load still waiting)
        d_c = os.path.join(work, "chord")
        os.makedirs(d_c, exist_ok=True)
        s_chord = os.path.join(d_c, "chord.txt")
        with open(s_chord, "w") as f:
            f.write("300 BACK 30\n302 LB 6\n305 RB 10\n420 - 1\n")
        with open(os.path.join(d_c, "illbleed.ini"), "w", encoding="utf-8") as f:
            f.write("preset = enhanced\npad_quick_chord = 1\n")
        text, code = run(a.exe, work, "chord", {"ILLBLEED_INPUT_SCRIPT": s_chord, "ILLBLEED_EXIT_AFTER": "7",
                                                "ILLBLEED_INI": os.path.join(d_c, "illbleed.ini")}, a.timeout)
        print(f"run 6 (Back + LB, then RB, Back held): exit {code}")
        check(code == 0, "run 6 ended by itself")
        loads = text.count("[overlay] Back + LB: quick load")
        saves = text.count("[overlay] Back + RB: quick save")
        check(loads == 1 and saves == 0, f"chord: one quick load and no quick save ({loads} load(s), {saves} save(s))")
        print("PASS" if not fails else f"FAIL ({len(fails)}: {'; '.join(fails)})")
        return 1 if fails else 0
    finally:
        if not a.keep:
            shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
