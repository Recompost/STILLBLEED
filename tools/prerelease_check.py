#!/usr/bin/env python3
"""Pre-release check: play the game headless along the routes a player takes
and assert what a playtest would notice.  One command, PASS or FAIL.

  python -I tools/prerelease_check.py [--exe build/illbleed.exe] [--fast] [--keep] [--release]

--release is the release gate: every stage, in real time; a missing game,
exe or player state (testdata/) fails instead of skipping, and every WARN
(a check not made, or made while other processes kept the host busy) is a
FAIL.  The verdict line counts passes, warnings, failures and skipped stages.

Needs extracted/files/1ST_READ.BIN (run from the repository root).  Every run
is headless (ILLBLEED_WINDOW=0, ILLBLEED_INI=none), one game process at a
time, at below-normal priority, with a fixed clock (ILLBLEED_RTC) and a fresh
VMU, so the routes replay exactly (runs with the host clock free are not
bit-reproducible).  Stdlib only.

Stages (each one game process):
  display   runs test_display (next to the exe, or --display-test; missing is
            a FAIL): the display-mode state machine with fake window
            operations; re-applying the mode in effect must change nothing
            (v0.7.4: black screen).
  logtee    two short runs with stderr a pipe (drained) and ILLBLEED_LOG set:
            the log file gets exactly the bytes of stderr (the tee a
            launcher sees), and the second run keeps the first one's log as
            <name>.prev<ext>.  Every other stage sends stderr to a file.
  intro    boot -> the first controllable scene, skipping every intro with
            Start, 16:9.  Frame dumps (every 2nd vblank) are checked for
            coloured side bars around a single-colour picture and for
            one-frame flashes; the status log for video-off frames after boot.
  graveyard boot -> park -> terrace -> graveyard -> Horror Monitor pickup
            (tools/input_scripts/boot_to_graveyard.txt), 16:9 scale 3, all
            options off; then a walk that starts slow and goes to full tilt
            (must stay a walk: vanilla); saves a state there.
  options   loads that state with the free camera, trap rumble, first-person
            invert, invincibility and Horror Monitor cheats on, switches
            full-tilt run on in the menu (clicks on its checkbox and the
            Close button, ILLBLEED_OVERLAY_CLICKS) and draws the overlay open
            at the frame dumps: the free camera must turn the view (camera
            yaw), the full-tilt walk must become a run and the player must
            really move, stop and turn round; the overlay must render; then a
            save and a load of a state (F5/F9) must come back at the saved
            vblank.
            Both graveyard stages check movement from the position log, not
            only the walk/run state byte (v0.5.1: the state check passed while
            the menu's Close button left the player unable to move).
            Both also use the Horror Monitor twice and set the life to 100
            (a script poke standing in for damage): cheats off, the monitor
            costs adrenaline and the damage stays (vanilla); options (with
            infinite adrenaline and pulse lock 40 on as well), adrenaline,
            life and the pulse (also the HUD's) stay put (v0.5.2: the gauge
            cheats wrote the maximum fields and never acted).
  padback   loads that state; the pad's Back through the input script's
            BACK (v0.7.13; on the press since v0.7.15): Back pressed alone
            opens Settings at once (the game's pad held idle) and holding it
            opens nothing more, again closes it, B closes it; Back+B is a
            chord (Settings closes again at once, the B reaches the game);
            Back + L five times (fast or slow) is a chord only: Settings
            closes again and developer mode never changes (the toggle is
            gone since v0.7.28); no L of the chords reaches the game (the
            recorded pad).
  displaykeep loads that state; a display change waiting for Keep (the
            click test's aspect=<n>): closing Settings keeps it, Revert
            reverts it at once, Keep keeps it; the kept value is saved
            (v0.7.15: it used to revert after Settings had closed).
  notice    loads that state; switching an assist on and closing Settings
            asks once (the gameplay notice): Keep changes saves it, Undo them
            turns it off again and saves nothing new; switching off asks nothing.
  quit      loads that state: Settings > Quit game asks first; Cancel keeps
            Settings and the game; Quit exits (code 0) through the exit handlers.
  title     loads that state: Settings > Title screen asks first; Cancel
            presses nothing; Return closes Settings and presses the game's
            own soft reset (A+B+X+Y, then Start, through the pad path) until
            the game is back at PRESS START BUTTON; there Title screen is
            greyed out, and Enter is Start, never A (the title menu comes up
            and stays: no NEW GAME).  From a cold boot a left click at PRESS
            START opens the menu.  In play Enter is A only.
  quicksave loads that state: seven quick saves (`savestate quick`) keep
            the quick slot plus quicksave.1-5 (renames on the writer thread:
            no longer hold); Shift+F9 (`loadstate quick-backup`) loads
            backup 1, then 2; F9 the newest; Shift+F9 then starts at 1 again
            (ILLBLEED_QUICK_SAVES=1).  With quick saves off (=0, Original) a
            second run's F5, F9 and Shift+F9 only show "Quick saves are off
            (Settings > Saves)": no file written, nothing loaded.
  bugreport (real time with the null audio device; --fast: FAST, underruns
            not checked) loads that state, walks, makes a bug report (the
            script's `bugreport`, as F12), walks on, with an assist on (no
            bleeding: report.txt and settings.txt record it; nothing on
            screen shows assists since v0.7.16): every file in the folder,
            a valid PNG, a valid zip without the save state (opt-in only) and
            under 25 MB, no user name in any text file, the input before the
            report recorded, the session log copied, < 40 ms holding the
            emulation, the report's state loads back at its vblank, and no
            audio underrun around the report.
  attraction boot -> park -> attraction 1 with the free camera on and its
            stick held from the attraction door on: no free camera in the
            attraction's intro, menus or loading, on again in play; every
            cheat on: the same monitor/damage/pulse test in attraction 1;
            saves a state at the gate.
  hb00a     loads that state with the free camera, always-run, spot hints
            and first-person invert on: three pause/resume cycles (not free
            in VISITOR STATUS, free with the free camera turning after each
            resume: v0.7.2 toggled with every pause), a slow push that must
            run, then F9 while the shock trap's rumble runs: the motors stop
            at the load and the game's next rumble still starts.
  monitor   loads the gate state with always-run and the free camera on:
            walks to 30 units of the trap spot obj 9, marks it with the
            Horror Monitor (lens, tilt, A until the search runs: found bit,
            adrenaline cost); free all along, and afterwards free, the free
            camera allowed and a slow push running (v0.7.2: a mark switched
            them off).
  recentre  R3 (the right stick clicked in, the input script's RS) from the
            gate state with the right-stick camera and the first-person free
            look on (v0.7.16): a click clears the free camera's offset and
            gives the game one short L (the recorded pad); Back + R3 is a
            chord (no re-centre, no L); in first person a click brings the
            free look back to where the view opened, with no L.
  mapzoom   the map zoom (map_zoom, v0.7.22), from the attraction 1 state:
            Y opens the map (screen 6); R zooms in (the scale literal
            0x8C075148 leaves 0.6), a state is saved zoomed; L back past
            1x stops there, then to 0.25x, the wheel back up; Y closes and
            the literal is 0.6 again once the screen changes; the zoomed
            state loads with its zoom on the map and 0.6 again after Y.
            Off: the same presses leave the literal at 0.6 and log nothing.
  mappan    the mouse on the map, from the attraction 1 state: mouse=
            pans the map in the stick's direction at 0.5 px a count, the
            game's clamp holds it on the map and it comes straight back; the
            D-pad wins over the mouse; Mouse1 / 3 / 4 do nothing on the map;
            Mouse2 closes it at once (scrolled) and, held into play, is not
            first person; on VISITOR STATUS Mouse1 does nothing, Mouse2
            closes it.
  context  the context binding (Mouse1 by default, v0.7.15): from the
            attraction 1 state (exploring) Mouse1 is A and nothing swings, F
            swings; from --boss-state (a fight, game mode 5) Mouse1 swings.
  hints     spot hints as hot/cold (v0.7.8).  With --hints-state (a player's
            attraction 1 mud-area state, never in the repository; without it
            a WARN): stands on spots and in the gaps of the 5-spot cluster:
            within 10 units >= 110 bpm and >= 0.9 of the peak, 20+ units from
            every spot <= 75 bpm and <= 0.5, smooth, the third pulse beside
            two spots only, strength 0 silent.  From the gate state: a trap
            spot fires; silent through the game's rumble and mute, then a
            fade back in.
  boss      (needs --boss-state: a player's Queen Worm state, never in the
            repository; without it a WARN) one-hit kills, a poke standing in
            for a hit: cheat on, an HP rise and a state load back to a lower
            HP do not fire, the poked hit sets the HP to 0 once and the game's
            own defeat starts; cheat off, the poked HP stays, no defeat.
            With --infinite-state (HB02B, the bar's infinite enemy, max -1):
            cheat on, a poked HP drop does nothing.  With --enemy-state
            (attraction 2 before the id-3 enemies): real X swings; cheat on,
            the enemies are armed at HP 1 and one hit kills; cheat off, no
            writes and the first hit leaves HP above 0.  With --puppet-state
            (attraction 3 before the puppet, id 11): Y swings until HP 0; cheat
            on, armed once, the first hit 1 -> 0 and the game's death follows,
            no re-arm; cheat off, no writes, the first hit leaves HP above 0.
            With --doll-state (attraction 4 before the doll, whose first hit
            only wakes it): Y swings until it wakes; cheat on, armed once, that
            hit 1 -> 0 kills; cheat off, no writes, HP above 0, alive.
            With --rings-state (attraction 6's HT12A before the Toy Hunter,
            a boss of 8 rings whose ENEMY bar is their sum): walk into the
            fight and shoot (R) until every ring is at HP 0; cheat on, all 8
            armed (the bar's own ring too), each first hit 1 -> 0, the game's
            defeat follows; cheat off (3000 vblanks of shots), no writes,
            each ring's first hit leaves HP above 0.
  shop     max money (cheat_money), from --shop-state (the owner's park state
            after attraction 4, $391,320; testdata/attraction4_cleared): walk
            to Bloody Mary's drug store and buy a HASSY ($350).  Cheat on: the
            money is $99,999,999 at the counter and again after the purchase;
            off: untouched until the purchase, then $350 less.
  hm08a     an area without the word 0x8C1A4130 (v0.7.21 play-test: the
            free camera did nothing in attraction 5's HM08A corridor), from
            --hm08a-state (the owner's report state; testdata/
            hm08a_freecam.ilbstate): the player is free there with that word
            0, the right stick turns the camera (fc 1, yaw past -90 degrees)
            and a slow push down the corridor becomes a run (always run).
  minigame  the bonus minigame (X + A on Options after a clear; game mode 7),
            from --minigame-state (the owner's report state with its menu up;
            testdata/minigame_menu.ilbstate): A starts 1 PLAYER; the bird
            (x at 0x8CD8AE14 in this state) moves with the D-pad; the stick
            and WASD do not move it with minigame_stick_dpad off and do with
            it on (8-way, a push inside the dead zone does nothing).
  trueend   the true ending in HH00A.  From --trueend-closeup-state (the
            owner's report state; testdata/trueend_eriko_closeup.ilbstate):
            Eriko's close-up, whose 60 near-clamped shadow volumes per render
            drew black slivers (v0.7.30): ILLBLEED_MV_LOG must count them
            dropped (no receiver in reach), none left as they are, and the
            close-up frames must equal those rendered with ILLBLEED_MODVOL=0
            byte for byte; then the cut into the fight (mode 5, ENEMY max 162).
            From --trueend-boss-state (testdata/trueend_final_boss.ilbstate:
            the first phase alive at HP 0), one-hit kills on: the HP poked to
            100, R until a real hit (the rule sets 0, once), no hit for 60
            vblanks (alive at 0: after 30 frames HP 1, cheats.c), R again: 1 ->
            0 and the game's own death (+0x1A = 2), START into the second phase.
            Neither run may fall back to the interpreter (v0.7.30 reached
            untranslated functions in this fight).
  (all)  bleeding poked to 50: drains life with the assists off, held at
            0 with "No bleeding"; the player-free test is never true with the
            event lock set or no area.
  steady    (real time; --fast: FAST, speed only) boot_to_graveyard, then
            ~30 s of walking in the graveyard with the null audio device, 16:9
            scale 3.  In steady play (from the 'steady play' milestone, after
            the route's loads): zero audio underruns, every 5-s window 59+
            vblank/s from 300 vblanks in, and 59+ on average (FAST: above
            59.94).  Underruns on the route (after vblank 1000) are INFO up to
            ROUTE_UNDERRUN_BASELINE in total, WARN above it whatever the host
            load (busy: "rerun on an idle machine"); anything slow while other processes kept the machine busy is WARN
            (host load), not FAIL: the emulator runs at below-normal priority
            here.  (--release turns every WARN into a FAIL.)
            Hitches (v0.7.14: a 50 ms field every 5 s): stderr is a
            write-through file here, as tools/play.ps1 gives it; from the
            per-vblank frame log, steady play must have at most one field over
            2 fields of work and none over 100 ms, work p99 under one field
            and at most one [spg] "longest interval" over 2 fields (busy host:
            WARN), and the fields at the 5-s statistics lines under 4 ms over
            the median (always a FAIL: v0.7.14 +42 ms, fixed +0.3).
  loaded    (real time; --fast: skipped) tools/perf_check.py in the graveyard
            with two busy threads at normal priority beside the game (its own
            default priority): zero underruns, vblank interval p99 < 20 ms.
Every stage: no fatal errors, no interpreter fallbacks, no unresolved calls,
every scripted milestone reached; a Python error in a stage is that stage's
FAIL and the later stages still run.  --stages names are checked (an unknown
one stops the check), and a run that passed no check at all is a FAIL.  --fast also runs the graveyard stages in
FAST mode only (about a minute in all); the full check takes a few minutes.
"""
import argparse
import ctypes
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPTS = os.path.join(ROOT, 'tools', 'input_scripts')
GAME = os.path.join('extracted', 'files', '1ST_READ.BIN')
BELOW_NORMAL = 0x00004000
# Audio underruns on the steady stage's route (vblank 1000 to steady play,
# area loads included) with the host not busy, that are still INFO.  Recorded
# December 2026 (v0.7.8-v0.7.16 gates): 0-2 per run, nearly all while other
# processes were busy; 0 in the v0.7.16 gate.  More is WARN, FAIL in --release.
ROUTE_UNDERRUN_BASELINE = 3
STAGES = ['display', 'logtee', 'intro', 'graveyard', 'options', 'padback', 'displaykeep', 'notice', 'quit', 'title', 'quicksave', 'bugreport',
          'hudfilter', 'loading', 'attraction', 'hb00a', 'monitor', 'kbm', 'recentre', 'mapzoom', 'mappan', 'context', 'hints', 'boss', 'shop', 'hm08a', 'minigame', 'trueend', 'steady', 'loaded']

BAD = [
    (re.compile(r'\[fatal\]|FATAL'), 'fatal error'),
    (re.compile(r'\[interp\] no translated function'), 'interpreter fallback'),
    (re.compile(r'\[dispatch\] unresolved'), 'unresolved indirect call'),
    (re.compile(r'script stopped|script failed'), 'input script failed (a wait or walk timed out)'),
    (re.compile(r'\[input\] script .*\(ignored\)'), 'input script rejected (parse error)'),
    (re.compile(r'\[vk\] render submission failed'), 'GPU submission failed'),
]


class Result:
    def __init__(self, release=False):
        self.rows = []
        self.release = release   # --release: a WARN (a check not made, or made on a busy host) fails

    def check(self, stage, ok, what, detail=''):
        self.rows.append((stage, 'PASS' if ok else 'FAIL', what, detail))
        return ok

    def warn(self, stage, what, detail=''):
        if self.release:
            self.rows.append((stage, 'FAIL', 'release: ' + what, detail))
        else:
            self.rows.append((stage, 'WARN', what, detail))

    def info(self, stage, what, detail=''):
        """a measurement reported, never a verdict (also with --release): for
        what a run cannot control, e.g. underruns while an area loads"""
        self.rows.append((stage, 'INFO', what, detail))

    def count(self, verdict):
        return sum(1 for r in self.rows if r[1] == verdict)

    def failed(self):
        return any(r[1] == 'FAIL' for r in self.rows)


# ---- host load (Windows): other processes' CPU while a stage runs ----------

class _FT(ctypes.Structure):
    _fields_ = [('lo', ctypes.c_uint32), ('hi', ctypes.c_uint32)]


def _ft(f):
    return (f.hi << 32 | f.lo) / 1e7


class LoadSampler(threading.Thread):
    """Samples (time.perf_counter(), cores busy in other processes) every 0.5 s.
    perf_counter is QueryPerformanceCounter, like the game's `host ... s`."""

    def __init__(self, proc):
        super().__init__(daemon=True)
        self.proc, self.samples, self.stop = proc, [], False

    def run(self):
        if os.name != 'nt':
            return
        k = ctypes.windll.kernel32
        ncpu = os.cpu_count() or 1
        prev = None
        while not self.stop and self.proc.poll() is None:
            idle, kern, user = _FT(), _FT(), _FT()
            c, e, pk, pu = _FT(), _FT(), _FT(), _FT()
            k.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kern), ctypes.byref(user))
            ok = k.GetProcessTimes(ctypes.c_void_p(int(self.proc._handle)), ctypes.byref(c), ctypes.byref(e),
                                   ctypes.byref(pk), ctypes.byref(pu))
            now = time.perf_counter()
            busy = _ft(kern) + _ft(user) - _ft(idle)   # kernel time includes idle
            mine = _ft(pk) + _ft(pu) if ok else 0.0
            if prev:
                dt = now - prev[0]
                if dt > 0:
                    self.samples.append((now, max(0.0, ((busy - prev[1]) - (mine - prev[2])) / dt)))
            prev = (now, busy, mine)
            time.sleep(0.5)
        _ = ncpu

    def other_cores(self, t0, t1):
        v = [c for t, c in self.samples if t0 <= t <= t1]
        return max(v) if v else 0.0


# ---- running the game -------------------------------------------------------

def open_writethrough(path):
    """a file opened as tools/play.ps1's Start-Process -RedirectStandardError
    opens the log: write-through, every WriteFile goes to the disk (about
    40 us).  An unbuffered stderr (v0.7.14's llvm-mingw build: one write per
    character) costs 50 ms per [spg] line on it, 2.5 ms on an ordinary file."""
    if os.name != 'nt':
        return open(path, 'wb')
    import msvcrt
    from ctypes import wintypes
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    k.CreateFileW.restype = wintypes.HANDLE
    k.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID, wintypes.DWORD,
                              wintypes.DWORD, wintypes.HANDLE]
    # GENERIC_WRITE, share read|write, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH
    h = k.CreateFileW(path, 0x40000000, 3, None, 2, 0x80 | 0x80000000, None)
    if h is None or h == wintypes.HANDLE(-1).value:
        raise OSError(f'cannot create {path} (error {ctypes.get_last_error()})')
    return os.fdopen(msvcrt.open_osfhandle(h, os.O_WRONLY), 'wb')


def run_game(exe, tmp, name, script_text, env_extra, timeout, sample=False, writethrough=False):
    d = os.path.join(tmp, name)
    os.makedirs(d, exist_ok=True)
    script = os.path.join(d, 'script.txt')
    with open(script, 'w') as f:
        f.write(script_text)
    env = {k: v for k, v in os.environ.items() if not k.startswith('ILLBLEED_')}
    env.update({
        'ILLBLEED_WINDOW': '0', 'ILLBLEED_INI': 'none', 'ILLBLEED_RTC': '1000000000', 'ILLBLEED_AUDIO': '0',
        'ILLBLEED_LOG_LIMIT': '0',   # every line: the checks count them (the limit itself: test_logfile)
        'ILLBLEED_FAST': '1', 'ILLBLEED_VMU': os.path.join(d, 'vmu.bin'), 'ILLBLEED_INPUT_SCRIPT': script,
        'ILLBLEED_STATUS_LOG': os.path.join(d, 'status.txt'), 'ILLBLEED_INTERP_LOG': os.path.join(d, 'interp.txt'),
    })
    env.update(env_extra)
    if env.get('ILLBLEED_FAST') == '':
        del env['ILLBLEED_FAST']
    log = open_writethrough(os.path.join(d, 'log.txt')) if writethrough else open(os.path.join(d, 'log.txt'), 'w')
    t0 = time.time()
    p = subprocess.Popen([exe, GAME], cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=log,
                         creationflags=BELOW_NORMAL if os.name == 'nt' else 0)
    sampler = LoadSampler(p) if sample else None
    if sampler:
        sampler.start()
    try:
        code = p.wait(timeout)
    except subprocess.TimeoutExpired:
        p.kill()   # this process only
        p.wait()
        code = 'timeout'
    if sampler:
        sampler.stop = True
        sampler.join()
    log.close()
    with open(os.path.join(d, 'log.txt'), errors='replace') as f:
        text = f.read()
    return {'dir': d, 'code': code, 'log': text, 'status': read_status(os.path.join(d, 'status.txt')),
            'secs': time.time() - t0, 'load': sampler}


def read_status(path):
    rows = []
    if not os.path.exists(path):
        return rows
    with open(path) as f:
        head = f.readline().split()
        for line in f:
            p = line.split()
            if len(p) >= len(head):
                rows.append(dict(zip(head, p)))
    return rows


def milestones(log):
    """log text -> {message: vblank} for the scripts' `log` lines"""
    out = {}
    for m in re.finditer(r'\[input\] vblank (\d+): ([^\n]*)', log):
        out.setdefault(m.group(2).strip(), int(m.group(1)))
    return out


def common(res, stage, r, need):
    ok = res.check(stage, r['code'] == 0, 'exit code 0', f"exit {r['code']}, {r['secs']:.0f} s")
    for rx, what in BAD:
        hits = rx.findall(r['log'])
        ok &= res.check(stage, not hits, f'no {what}', f'{len(hits)} line(s)' if hits else '')
    ms = milestones(r['log'])
    for m in need:
        ok &= res.check(stage, m in ms, f'reached: {m}', f'vblank {ms[m]}' if m in ms else 'missing')
    return ms


# ---- frame checks (BMP, stdlib) ---------------------------------------------

def read_bmp(path):
    with open(path, 'rb') as f:
        data = f.read()
    off, = struct.unpack_from('<I', data, 10)
    w, h, _, bpp = struct.unpack_from('<iiHH', data, 18)
    bypp = bpp // 8
    stride = (w * bypp + 3) & ~3
    top_down = h < 0
    h = abs(h)

    def px(x, y):
        row = y if top_down else h - 1 - y
        i = off + row * stride + x * bypp
        return data[i + 2], data[i + 1], data[i]   # BGR(A)
    return w, h, px


def frame_samples(path, step=8):
    w, h, px = read_bmp(path)
    cw = min(w, h * 4 // 3)
    x0 = (w - cw) // 2
    centre, sides = [], []
    for y in range(step // 2, h, step):
        for x in range(step // 2, w, step):
            (centre if x0 <= x < x0 + cw else sides).append(px(x, y))
    return centre, sides


def uniform(px, tol=10):
    if not px:
        return None
    mid = sorted(px)[len(px) // 2]
    for p in px:
        if max(abs(p[i] - mid[i]) for i in range(3)) > tol:
            return None
    return mid


def mad(a, b):
    n = min(len(a), len(b))
    if not n:
        return 0.0
    return sum(abs(a[i][c] - b[i][c]) for i in range(n) for c in range(3)) / (3 * n)


def check_frames(res, stage, fdir, first):
    files = sorted(f for f in os.listdir(fdir) if f.endswith('_high.bmp'))
    bars, flashes, frames = [], [], []
    for f in files:
        v = int(f[6:12])
        if v < first:
            continue
        centre, sides = frame_samples(os.path.join(fdir, f))
        c = uniform(centre)
        if c is not None and sides:
            s = uniform(sides)
            # bars: the sides one other flat colour (a 3D scene fading in
            # around a dark centre is not a bar)
            if s is not None and max(abs(s[i] - c[i]) for i in range(3)) > 10:
                bars.append(v)
        frames.append((v, centre + sides))
    for i in range(1, len(frames) - 1):
        a, b, c = frames[i - 1][1], frames[i][1], frames[i + 1][1]
        if mad(a, b) > 40 and mad(b, c) > 40 and mad(a, c) < 8:
            flashes.append(frames[i][0])
    res.check(stage, bool(frames), '16:9 frames dumped', f'{len(frames)} frames')
    res.check(stage, not bars, 'no side bars around a single-colour picture', f'vblanks {bars[:10]}' if bars else '')
    res.check(stage, not flashes, 'no one-frame flash', f'vblanks {flashes[:10]}' if flashes else '')


# ---- stages -----------------------------------------------------------------

def inc(name):
    return f'include {os.path.join(SCRIPTS, name)}\n'


def stage_intro(exe, tmp, res):
    fdir = os.path.join(tmp, 'intro', 'f')
    os.makedirs(fdir, exist_ok=True)
    r = run_game(exe, tmp, 'intro', inc('boot_to_gameplay.txt') + '+5 - 1\nexit\n',
                 {'ILLBLEED_ASPECT': '16:9', 'ILLBLEED_SCALE': '1', 'ILLBLEED_DUMP_FRAMES': fdir,
                  'ILLBLEED_DUMP_EVERY': '2', 'ILLBLEED_DUMP_HIGH': '1'}, 600)
    common(res, 'intro', r, ['in game: player in control'])
    shown = [row for row in r['status'] if int(row['v']) > 120]
    off = [int(row['v']) for row in shown if row['show'] == 'B']
    res.check('intro', not off, 'video stays on after boot', f'off at {off[:10]}' if off else '')
    check_frames(res, 'intro', fdir, 120)
    shutil.rmtree(fdir, ignore_errors=True)


SLOW_THEN_FULL = ('walk-to 430 -295 3 40 speed=0.5 push\n'
                  'walk-to 430 -295 3 60 push\n')
# the whole movement test: a slow push going to full tilt (north-east), the
# stick released (the player must stop), then a full push back (south-west)
MOVE = ('log full-tilt test\n' + SLOW_THEN_FULL + 'log full-tilt test done\n'
        '+0 - 1\nwait 40\nlog turn test\nwalk-to 410 -340 3 200\nlog movement done\n')


# Use the Horror Monitor twice (R opens the first-person view and, with the
# monitor owned, its lens: 10 adrenaline for Eriko each time; R again closes
# it), then stand in for damage: Eriko's current life (record 0x8C1A3984 +
# 1 * 0x24, current life at +8: findings skill) is set to 100.
PULSE_CAP = 40
CHEAT_TEST = ('log cheat test\n' + '+0 R 4\n+150 - 1\n+0 R 4\n+60 - 1\n' * 2 +
              'log damage\npokef 0x8C1A39B0 100\n+60 - 1\nlog cheat test done\n')


def check_cheats(res, stage, status, ms, on):
    """Adrenaline, invincibility and the pulse cap must act on the live values
    (v0.5.2 wrote the maximum fields, so the monitor's cost stayed taken);
    with the cheats off the game's own values must move as in vanilla."""
    need = ['cheat test', 'damage', 'cheat test done']
    if not all(m in ms for m in need):
        res.check(stage, False, 'cheat test ran', 'milestones missing')
        return
    a, d, e = (ms[m] for m in need)
    rows = [r for r in status if a <= int(r['v']) <= e]
    uses = sum(1 for p, q in zip(rows, rows[1:]) if p['pst'] != '7' and q['pst'] == '7')
    adr = [float(r['adr']) for r in rows if int(r['v']) < d]
    life = [float(r['life']) for r in rows if int(r['v']) > d]
    res.check(stage, uses == 2 and {r['mon'] for r in rows} == {'1'}, 'Horror Monitor used twice (R, first-person lens)',
              f'{uses} uses')
    if not adr or not life:
        res.check(stage, False, 'cheat test rows', 'no status rows')
        return
    if on:
        res.check(stage, min(adr) == max(adr) == adr[0], 'infinite adrenaline: the monitor costs nothing',
                  f'adrenaline {min(adr):.0f}..{max(adr):.0f}')
        res.check(stage, min(life) > 100.0 and min(life) == max(life), 'invincibility: damage is healed at once',
                  f'life after damage {min(life):.0f}..{max(life):.0f}')
        pulse = [(float(r['pulse']), int(r['hud'])) for r in rows]
        res.check(stage, all(p <= PULSE_CAP and h <= PULSE_CAP for p, h in pulse), f'pulse lock: pulse and HUD <= {PULSE_CAP}',
                  f'max {max(p for p, _ in pulse):.0f} / HUD {max(h for _, h in pulse)}')
    else:
        res.check(stage, adr[-1] <= adr[0] - 15.0 and adr[-1] == min(adr), 'cheats off: the monitor costs adrenaline (vanilla)',
                  f'adrenaline {adr[0]:.0f} -> {adr[-1]:.0f}')
        res.check(stage, all(x == 100.0 for x in life), 'cheats off: damage stays (vanilla)', f'life {life[0]:.0f}')


# Bleeding (Eriko's record +0x14, cc/min) set to 50 by a script poke: vanilla
# drains life while it lasts; with "No bleeding" it is 0 again at the next
# frame and the life stays.
BLEED_TEST = 'log bleed test\npokef 0x8C1A39BC 50\n+240 - 1\nlog bleed test done\n'


def check_bleed(res, stage, status, ms, on):
    if not ('bleed test' in ms and 'bleed test done' in ms):
        res.check(stage, False, 'bleed test ran', 'milestones missing')
        return
    a, b = ms['bleed test'], ms['bleed test done']
    rows = [r for r in status if a + 2 <= int(r['v']) <= b]
    if not rows:
        res.check(stage, False, 'bleed test rows', 'no status rows')
        return
    bleed = [float(r['bleed']) for r in rows]
    life = [float(r['life']) for r in rows]
    if on:
        res.check(stage, max(bleed) == 0.0 and min(life) == max(life), 'no bleeding: the bleed is held at 0, no life drain',
                  f'bleed max {max(bleed):.1f}, life {min(life):.1f}..{max(life):.1f}')
    else:
        res.check(stage, min(bleed) > 0.0 and life[-1] < life[0], 'assist off: bleeding drains life (vanilla)',
                  f'bleed {bleed[0]:.1f} -> {bleed[-1]:.1f}, life {life[0]:.1f} -> {life[-1]:.1f}')


def check_free_invariant(res, stage, status):
    """the player-free test is never true in a menu, event, loading or the
    intro: the event lock 0x8C1A41E8 is 0 and an area is set (its name shows)
    whenever it is.  Not 'tbl' (0x8C1A4130): some areas never set it (HM08A);
    not the stage id either: attraction 1's HB00A is stage 0"""
    bad = [int(r['v']) for r in status if r['free'] == '1' and (r['lock'] != '0' or r['area'] == '-')]
    res.check(stage, not bad, 'player free only with the event lock 0 and an area set', f'at {bad[:6]}' if bad else '')


def walk_states(status, v0, v1):
    return {row['pst'] for row in status if v0 <= int(row['v']) <= v1}


def track(status, v0, v1):
    """[(v, state, x, z)] of the status rows in [v0, v1]"""
    return [(int(r['v']), r['pst'], float(r['x']), float(r['z'])) for r in status if v0 <= int(r['v']) <= v1]


def check_movement(res, stage, status, ms, option_on):
    """The player must really move: the state byte alone passed while the
    v0.5.1 player could not move at all (the menu's Close button left the
    game with an idle pad)."""
    need = ['full-tilt test', 'full-tilt test done', 'turn test', 'movement done']
    if not all(m in ms for m in need):
        res.check(stage, False, 'movement test ran', 'milestones missing')
        return
    a, b, c, d = (ms[m] for m in need)
    full = track(status, a, b)
    slow = [t for t in full if t[1] == '1']
    moved = ((full[-1][2] - full[0][2]) ** 2 + (full[-1][3] - full[0][3]) ** 2) ** 0.5 if full else 0.0
    res.check(stage, len(slow) > 10 and moved > 8.0, 'the stick moves the player (slow push walks, then full tilt)',
              f'{moved:.1f} units in {b - a} vblanks, {len(slow)} walk rows')
    # run speed while running (units per vblank), against the walk speed
    def speed(rows, st):
        sp = [((q[2] - p[2]) ** 2 + (q[3] - p[3]) ** 2) ** 0.5 / (q[0] - p[0])
              for p, q in zip(rows, rows[1:]) if p[1] == st and q[1] == st and q[0] > p[0]]
        return sum(sp) / len(sp) if sp else 0.0
    run_v, walk_v = speed(full, '2'), speed(full, '1')
    if option_on:
        res.check(stage, run_v > 0.6, 'option on: full tilt during a walk runs (moving at run speed)',
                  f'run {run_v:.2f} vs walk {walk_v:.2f} units/vblank')
    else:
        res.check(stage, '2' not in {t[1] for t in full} and walk_v > 0.1,
                  'option off: the slow push stays a walk and moves (vanilla)', f'walk {walk_v:.2f} units/vblank')
    stop = track(status, b + 15, c)
    still = bool(stop) and all(t[1] == '0' for t in stop) and \
        max(abs(t[2] - stop[0][2]) + abs(t[3] - stop[0][3]) for t in stop) < 0.05
    res.check(stage, still, 'stick released: the player stops', f'{len(stop)} rows')
    back = track(status, c, d)
    if full and back:
        v1 = (full[-1][2] - full[0][2], full[-1][3] - full[0][3])
        v2 = (back[-1][2] - back[0][2], back[-1][3] - back[0][3])
        dist = (v2[0] ** 2 + v2[1] ** 2) ** 0.5
        res.check(stage, dist > 20.0 and v1[0] * v2[0] + v1[1] * v2[1] < 0 and '2' in {t[1] for t in back},
                  'turns round: a full push back runs the other way', f'{dist:.1f} units, states {sorted({t[1] for t in back})}')


def stage_graveyard(exe, tmp, res, gstate):
    text = (inc('boot_to_graveyard.txt') + f'savestate {gstate}\n+10 - 1\n' + MOVE + CHEAT_TEST + BLEED_TEST +
            '+10 - 1\nexit\n')
    r = run_game(exe, tmp, 'graveyard', text, {'ILLBLEED_ASPECT': '16:9', 'ILLBLEED_SCALE': '3'}, 600)
    ms = common(res, 'graveyard', r, ['terrace (flicker spot)', 'entered the graveyard (HZ07A)',
                                     'graveyard: player in control', 'Horror Monitor picked up',
                                     'full-tilt test', 'full-tilt test done', 'movement done'])
    mon = [row['mon'] for row in r['status'] if int(row['v']) > ms.get('Horror Monitor picked up', 1 << 40)]
    res.check('graveyard', bool(mon) and all(m == '1' for m in mon), 'Horror Monitor held after the pickup')
    check_movement(res, 'graveyard', r['status'], ms, False)
    check_cheats(res, 'graveyard', r['status'], ms, False)
    check_bleed(res, 'graveyard', r['status'], ms, False)
    check_free_invariant(res, 'graveyard', r['status'])
    gw = [row for row in r['status'] if ms.get('graveyard: player in control', 1 << 40) + 5 <= int(row['v']) <=
          ms.get('at the Horror Monitor', 0)]
    res.check('graveyard', bool(gw) and all(row['free'] == '1' for row in gw), 'player free on the whole walk in',
              f'{sum(row["free"] != "1" for row in gw)} of {len(gw)} rows not free')
    sv = re.search(r'\[savestate\] saved .* at vblank (\d+)', r['log'])
    res.check('graveyard', os.path.exists(gstate) and bool(sv), 'state saved at the pickup')
    return int(sv.group(1)) if sv else None


def stage_options(exe, tmp, res, gstate, v_state):
    fdir = os.path.join(tmp, 'options', 'f')
    os.makedirs(fdir, exist_ok=True)
    s2 = os.path.join(tmp, 'options', 'f5.ilbstate')
    v = v_state + 1
    # full-tilt run is switched on in the menu as a player does it (mouse
    # clicks on the checkbox and on the menu's Close button), the menu open
    # from v+5 to v+15; the free camera's test stick (absolute vblanks) turns
    # the view from v+30 for 90 vblanks; then the movement test
    text = ('+0 - 1\nwait 120\nlog free camera done\n' + MOVE + CHEAT_TEST + BLEED_TEST +
            f'savestate {s2}\n+60 - 1\nlog before load\nloadstate {s2}\n+60 - 1\nlog after load\nexit\n')
    env = {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_ASPECT': '16:9', 'ILLBLEED_SCALE': '3',
           'ILLBLEED_FREECAM': '1', 'ILLBLEED_TRAP_RUMBLE': '1',
           'ILLBLEED_CAM1P_INVERT_X': '1', 'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_CHEAT_MONITOR': '1',
           'ILLBLEED_CHEAT_ADRENALINE': '1', 'ILLBLEED_CHEAT_PULSE': '1', 'ILLBLEED_CHEAT_PULSE_CAP': str(PULSE_CAP),
           'ILLBLEED_CHEAT_NO_BLEED': '1', 'ILLBLEED_DUMP_FRAMES': fdir, 'ILLBLEED_DUMP_EVERY': '100', 'ILLBLEED_OVERLAY_TEST': 'all',
           'ILLBLEED_DEVELOPER_MENU': '1',   # the overlay screenshots include the developer pages
           'ILLBLEED_OVERLAY_CLICKS': f'{v + 5}:open=controls;{v + 10}:click=Always run on full tilt;'
                                      f'{v + 15}:click=Close (F1 / Back)',
           'ILLBLEED_FREECAM_STICK': f'{v + 30}:1,0,90'}
    r = run_game(exe, tmp, 'options', text, env, 300)
    ms = common(res, 'options', r, ['full-tilt test', 'full-tilt test done', 'movement done', 'free camera done',
                                   'before load', 'after load'])
    clicked = re.findall(r'\[overlay\] click test: v\d+ (\S+).*-> menu (\w+), game pad (held idle|live)', r['log'])
    res.check('options', [c[0] for c in clicked] == ['open=controls', 'click=Always', 'click=Close']
              and clicked[-1][1:] == ('closed', 'live') and 'clicked "Always run on full tilt"' in r['log'],
              'menu: option switched on, Close hands the pad back to the game',
              '; '.join(' '.join(c) for c in clicked))
    if 'full-tilt test' in ms and 'full-tilt test done' in ms:
        st = walk_states(r['status'], ms['full-tilt test'], ms['full-tilt test done'])
        res.check('options', '2' in st, 'run full tilt: a slow push becomes a run (control 0 area)',
                  f'player states {sorted(st)}')
    check_movement(res, 'options', r['status'], ms, True)
    check_cheats(res, 'options', r['status'], ms, True)
    check_bleed(res, 'options', r['status'], ms, True)
    check_free_invariant(res, 'options', r['status'])
    rows = [row for row in r['status'] if v + 30 <= int(row['v']) <= v + 130]
    yaws = [float(row['fcyaw']) for row in rows]
    active = [row['fc'] for row in rows]
    res.check('options', bool(yaws) and max(abs(y) for y in yaws) > 20 and '1' in active,
              'free camera turns the view (camera yaw)',
              f'max |yaw| {max(abs(y) for y in yaws):.1f} deg' if yaws else 'no rows')
    life = [float(row['life']) for row in r['status'] if row['life'] not in ('-', '')]
    res.check('options', bool(life) and min(life) >= life[0], 'invincibility: life never drops', f'{life[:1]}')
    mon = {row['mon'] for row in r['status']}
    res.check('options', mon == {'1'}, 'Horror Monitor cheat: monitor held', f'{sorted(mon)}')
    m = re.search(r'\[savestate\] saved .* at vblank (\d+)', r['log'])
    loads = re.findall(r'\[savestate\] loaded: vblank (\d+)', r['log'])
    l = loads[-1] if len(loads) >= 2 else None   # the first load is the stage's start
    res.check('options', bool(m and l and m.group(1) == l), 'F5/F9: the loaded state is the saved one',
              f'saved {m.group(1) if m else "-"}, loaded {l or "-"}')
    menus = [f for f in os.listdir(fdir) if '_menu_' in f and os.path.getsize(os.path.join(fdir, f)) > 1000]
    plain = [f for f in os.listdir(fdir) if re.fullmatch(r'frame_\d+\.bmp', f)]
    res.check('options', bool(menus), 'overlay open renders', f'{len(menus)} menu frames')
    res.check('options', bool(plain), 'overlay closed: plain frames render', f'{len(plain)} frames')
    shutil.rmtree(fdir, ignore_errors=True)


def stage_padback(exe, tmp, res, gstate):
    """The pad's Back (v0.7.13; on the press since v0.7.15), through the input
    script's BACK (the host pad's Back: never sent to the game; the overlay's
    shortcuts see it with 60 vblanks a second as their clock): a clean press
    opens the quick menu (1.1.0; Settings before) at once, on the press, and
    holding it opens nothing more; a second press closes it; B closes it too;
    Back+B is a chord: the menu the press opened closes again at once and the
    B reaches the game; Back + L (five times, fast or slow) is a chord like any
    other: the menu closes again, developer mode does not change (v0.7.28: the
    Back + L x5 toggle is gone; Settings > Help has the switch), and none of
    those L presses reaches the game.  Back + RB with the quick save chord off
    (pad_quick_chord, the default) is a chord like any other: no quick save."""
    d = os.path.join(tmp, 'padback')
    os.makedirs(d, exist_ok=True)
    ini = os.path.join(d, 'illbleed.ini')
    with open(ini, 'w') as f:
        f.write('preset = original\n')
    rec = os.path.join(d, 'record.txt')
    five = ''.join(f'{4 + 10 * i} L 3\n' for i in range(5))
    slow = ''.join(f'{4 + 50 * i} L 3\n' for i in range(5))   # 200 vblanks first to last: 3.3 s
    text = ('+10 - 1\nwait 10\n'
            'log back alone\n0 BACK 30\nwait 5\nlog back held\nwait 60\n'
            'log back again\n0 BACK 6\nwait 60\n'
            'log b closes\n0 BACK 6\nwait 30\n0 B 4\nwait 60\n'
            'log back chord\n0 BACK 14\n4 B 4\nwait 60\n'
            'log back l\n0 BACK 60\n' + five + 'wait 90\n'
            'log back rb\n0 BACK 14\n4 RB 4\nwait 60\n'
            'log slow presses\n0 BACK 240\n' + slow + 'wait 270\n'
            'log done\n+10 - 1\nexit\n')
    r = run_game(exe, tmp, 'padback', text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_INI': ini,
                                              'ILLBLEED_INPUT_RECORD': rec}, 300)
    marks = ['back alone', 'back held', 'back again', 'b closes', 'back chord', 'back l', 'back rb', 'slow presses', 'done']
    ms = common(res, 'padback', r, marks)
    # the overlay's lines between the milestones, in log order, with the vblank of the milestone
    seg, cur = {m: [] for m in marks}, None
    vb = {}
    for line in r['log'].splitlines():
        m = re.match(r'\[input\] vblank (\d+): (.*)', line)
        if m and m.group(2).strip() in seg:
            cur = m.group(2).strip()
            vb[cur] = int(m.group(1))
        elif cur and re.match(r'\[overlay\] (settings (open|closed)|quick menu (open|closed)|developer (menu|mode)|Back \+)', line):
            seg[cur].append(line[len('[overlay] '):])
    show = lambda m: '; '.join(seg[m]) or 'nothing'
    chord = ['quick menu open', 'quick menu closed', 'quick menu closed again: Back was a chord']
    res.check('padback', seg['back alone'] == ['quick menu open'] and seg['back held'] == [],
              'Back pressed alone opens the quick menu on the press; held for 0.5 s and let go: nothing more',
              f"{show('back alone')} | while held / after: {show('back held')}")
    res.check('padback', seg['back again'] == ['quick menu closed'], 'Back again closes it', show('back again'))
    res.check('padback', seg['b closes'] == ['quick menu open', 'quick menu closed'], 'B closes it', show('b closes'))
    res.check('padback', seg['back chord'] == chord, 'Back+B: a chord, the quick menu closes again at once',
              show('back chord'))
    res.check('padback', seg['back l'] == chord, 'Back + L x5: a chord only, the quick menu closed again at the first L',
              show('back l'))
    res.check('padback', seg['back rb'] == chord and 'quick save asked' not in r['log'] and 'Back + RB' not in r['log'],
              'Back + RB with the quick save chord off: a chord only, no quick save', show('back rb'))
    res.check('padback', seg['slow presses'] == chord, 'five slow L presses with Back: the chord only', show('slow presses'))
    saves = len(re.findall(r'\[settings\] developer mode (on|off)', r['log']))
    with open(ini) as f:
        final = f.read()
    res.check('padback', saves == 0 and 'developer_menu = 1' not in final, 'Back + L never switches developer mode',
              f'{saves} switches, ini {"developer_menu = 1" if "developer_menu = 1" in final else "without it on"}')
    lines = []
    if os.path.exists(rec):
        with open(rec) as f:
            lines = [l.strip() for l in f if l.strip() and not l.startswith('#')]
    held_l = [l for l in lines if ' lt=' in l]
    res.check('padback', os.path.exists(rec) and not held_l, 'no L of the combos reaches the game (recorded pad)',
              f'{len(lines)} recorded presses' + (f', with L: {held_l[:3]}' if held_l else ''))
    lo, hi = vb.get('back chord', 0), vb.get('back l', 0)
    res.check('padback', any(l.split()[1] == 'B' and l.split()[0].isdigit() and lo <= int(l.split()[0]) < hi
                             for l in lines if len(l.split()) > 1),
              'Back+B: the B of the chord still reaches the game', f'{len(lines)} recorded presses: {lines[:6]}')


def stage_displaykeep(exe, tmp, res, gstate, v_state):
    """A display change waiting for Keep (v0.7.15; v0.7.14 play-test: an
    exclusive mode chosen in Settings switched back to borderless ~5 s after
    Settings had been closed without Keep).  Closing Settings keeps the
    change; Revert reverts it at once; Keep keeps it.  Headless, so the aspect
    (the click test's aspect=<n>, the combo's own path) stands in for the
    display mode, which needs a window; both use the same confirm-or-revert
    state."""
    d = os.path.join(tmp, 'displaykeep')
    os.makedirs(d, exist_ok=True)
    ini = os.path.join(d, 'illbleed.ini')
    with open(ini, 'w') as f:
        f.write('preset = original\naspect = 4:3\n')
    v = v_state + 1
    clicks = (f'{v + 10}:open=display;{v + 12}:aspect=1;{v + 20}:close;'           # closed: kept
              f'{v + 40}:open=display;{v + 42}:aspect=2;{v + 50}:click=Revert;{v + 60}:close;'   # reverted to 16:9
              f'{v + 80}:open=display;{v + 82}:aspect=3;{v + 90}:click=Keep;{v + 100}:close')
    text = '+0 - 1\nwait 150\nlog done\nexit\n'
    r = run_game(exe, tmp, 'displaykeep', text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_INI': ini,
                                                  'ILLBLEED_OVERLAY_CLICKS': clicks}, 300)
    common(res, 'displaykeep', r, ['done'])
    log = r['log']
    steps = re.findall(r'\[overlay\] click test: v\d+ (\S+) -> menu (\w+).*aspect (\d+)( \(waiting for Keep\))?', log)
    show = '; '.join(f'{a} -> {m} {asp}{"*" if w else ""}' for a, m, asp, w in steps)
    kept_close = log.count('[overlay] display change kept (Settings closed)')
    kept_keep = log.count('[overlay] display change kept (Keep)')
    reverted = log.count('[overlay] display change reverted (not kept)')
    want = [('open=display', 'open', '0', ''), ('aspect=1', 'open', '1', ' (waiting for Keep)'), ('close', 'closed', '1', ''),
            ('open=display', 'open', '1', ''), ('aspect=2', 'open', '2', ' (waiting for Keep)'),
            ('click=Revert', 'open', '1', ''), ('close', 'closed', '1', ''),
            ('open=display', 'open', '1', ''), ('aspect=3', 'open', '3', ' (waiting for Keep)'),
            ('click=Keep', 'open', '3', ''), ('close', 'closed', '3', '')]
    res.check('displaykeep', steps == want, 'closing Settings keeps a pending display change; Revert reverts; Keep keeps',
              show or 'no click-test lines')
    res.check('displaykeep', (kept_close, kept_keep, reverted) == (1, 1, 1),
              'one kept by closing, one by Keep, one reverted (and nothing reverted later)',
              f'{kept_close} closed, {kept_keep} Keep, {reverted} reverted')
    with open(ini) as f:
        final = f.read()
    res.check('displaykeep', re.search(r'^aspect = 21:9$', final, re.M) is not None, 'the kept aspect is saved',
              ''.join(l for l in final.splitlines(True) if l.startswith('aspect')).strip())


def stage_notice(exe, tmp, res, gstate, v_state):
    """The gameplay notice (1.0 Settings): closing Settings after switching an
    assist on asks once.  Keep changes keeps it and saves it; Undo them turns
    off what was switched on in that visit and saves nothing new; a visit that
    switches nothing on closes without asking."""
    d = os.path.join(tmp, 'notice')
    os.makedirs(d, exist_ok=True)
    ini = os.path.join(d, 'illbleed.ini')
    with open(ini, 'w') as f:
        f.write('preset = original\n')
    v = v_state + 1
    clicks = (f'{v + 10}:open=access;{v + 12}:click=Invincibility;{v + 20}:close;'          # the notice
              f'{v + 24}:click=Keep changes##confirm;'                                     # kept, saved
              f'{v + 40}:open=access;{v + 42}:click=No bleeding;{v + 50}:close;'           # the notice again
              f'{v + 54}:click=Undo them##confirm;'                                        # undone, nothing saved
              f'{v + 70}:open=access;{v + 72}:click=Invincibility;{v + 80}:close')         # switched off: no notice
    text = '+0 - 1\nwait 120\nlog done\nexit\n'
    r = run_game(exe, tmp, 'notice', text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_INI': ini,
                                             'ILLBLEED_OVERLAY_CLICKS': clicks}, 300)
    common(res, 'notice', r, ['done'])
    log = r['log']
    steps = re.findall(r'\[overlay\] click test: v\d+ (\S+(?: \S+)?) -> menu (\w+).*?( \(gameplay notice\))?$', log, re.M)
    show = '; '.join(f'{a} -> {m}{"*" if n else ""}' for a, m, n in steps)
    want = [('open=access', 'open', ''), ('click=Invincibility', 'open', ''), ('close', 'open', ' (gameplay notice)'),
            ('click=Keep changes##confirm', 'closed', ''),
            ('open=access', 'open', ''), ('click=No bleeding', 'open', ''), ('close', 'open', ' (gameplay notice)'),
            ('click=Undo them##confirm', 'closed', ''),
            ('open=access', 'open', ''), ('click=Invincibility', 'open', ''), ('close', 'closed', '')]
    res.check('notice', steps == want, 'an assist switched on: Close asks; Keep and Undo close; switching off asks nothing',
              show or 'no click-test lines')
    answers = re.findall(r'\[overlay\] gameplay notice: (kept|undone)', log)
    saves = log.count('[settings] saved ')
    res.check('notice', answers == ['kept', 'undone'] and saves == 2,
              'Keep saves; Undo saves nothing new (one save each for Keep and the last visit)',
              f'answers {answers}, {saves} saves')
    with open(ini) as f:
        final = f.read()
    res.check('notice', re.search(r'^cheat_invincible = 0$', final, re.M) is not None and
              re.search(r'^cheat_no_bleed = 0$', final, re.M) is not None,
              'the ini ends with both assists off (kept, then switched off; the undone one never saved)',
              ''.join(l for l in final.splitlines(True) if l.startswith('cheat_')).strip())


def stage_quit(exe, tmp, res, gstate, v_state):
    """Settings > Quit game asks first (Cancel selected): Cancel keeps the game
    and Settings; Quit exits as the window's close does (exit code 0, the exit
    handlers run: the [frametime] summary is written at exit)."""
    v = v_state + 1
    for name, answer in (('quit_cancel', 'Cancel##quit'), ('quit_quit', 'Quit##quit')):
        clicks = f'{v + 10}:open=display;{v + 12}:click=Quit game;{v + 16}:click={answer};{v + 20}:close'
        text = '+0 - 1\nwait 90\nlog after the question\nexit\n'
        r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_OVERLAY_CLICKS': clicks}, 300)
        log = r['log']
        steps = re.findall(r'\[overlay\] click test: v\d+ (\S+(?: \S+)?) -> menu (\w+).*?( \(quit question\))?$', log, re.M)
        show = '; '.join(f'{a} -> {m}{"*" if q else ""}' for a, m, q in steps)
        asked = re.findall(r'\[overlay\] quit: (asking|cancelled|quitting)', log)
        if answer.startswith('Cancel'):
            common(res, 'quit', r, ['after the question'])
            want = [('open=display', 'open', ''), ('click=Quit game', 'open', ' (quit question)'),
                    ('click=Cancel##quit', 'open', ''), ('close', 'closed', '')]
            res.check('quit', steps == want and asked == ['asking', 'cancelled'],
                      'Quit game asks; Cancel keeps Settings open and the game running', show or 'no click-test lines')
        else:
            res.check('quit', r['code'] == 0, 'Quit: exit code 0', f"exit {r['code']}")
            res.check('quit', asked == ['asking', 'quitting'] and 'quit: exiting' in log and
                      'after the question' not in milestones(log) and '[frametime]' in log,
                      'Quit exits at once through the exit handlers', show or 'no click-test lines')


TITLE_MODE, TITLE_PHASE = 0x8C1A4FA8, 0x8C1A5C30   # titlereset.h: mode 0 + phase 3 PRESS START, 4 the title menu


def recorded(path):
    """an ILLBLEED_INPUT_RECORD file -> [(vblank, buttons)]"""
    out = []
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                p = line.split()
                if len(p) >= 2 and p[0].isdigit():
                    out.append((int(p[0]), p[1]))
    return out


def stage_title(exe, tmp, res, gstate, v_state):
    """Settings > Title screen (1.0) and the title screen's Enter / left click.
    From the graveyard state: Title screen asks first; Cancel keeps Settings and
    the game; Return closes Settings and presses the game's own soft reset
    (A+B+X+Y, then Start, through the pad path: the recorded pad has it) until
    the game is back at PRESS START BUTTON; there Enter is Start (never A: the
    title menu comes up and stays, no NEW GAME), and Settings greys Title
    screen out (no question).  From a cold boot: a left click at PRESS START
    BUTTON opens the title menu, which stays.  In play Enter is A only."""
    v = v_state + 1
    m, ph = f'0x{TITLE_MODE:08X}', f'0x{TITLE_PHASE:08X}'
    # (a) Cancel: the question goes away, Settings stays, the game is untouched
    clicks = f'{v + 10}:open=display;{v + 12}:click=Title screen;{v + 16}:click=Cancel##title;{v + 20}:close'
    r = run_game(exe, tmp, 'title_cancel', '+0 - 1\nwait 90\nlog after the question\nexit\n',
                 {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_OVERLAY_CLICKS': clicks}, 300)
    common(res, 'title', r, ['after the question'])
    log = r['log']
    steps = re.findall(r'\[overlay\] click test: v\d+ (\S+(?: \S+)?) -> menu (\w+).*?( \(title question\))?$', log, re.M)
    show = '; '.join(f'{a} -> {mm}{"*" if q else ""}' for a, mm, q in steps)
    asked = re.findall(r'\[overlay\] return to title: (asking|cancelled|confirmed)', log)
    want = [('open=display', 'open', ''), ('click=Title screen', 'open', ' (title question)'),
            ('click=Cancel##title', 'open', ''), ('close', 'closed', '')]
    res.check('title', steps == want and asked == ['asking', 'cancelled'] and 'pressing A+B+X+Y' not in log,
              'Title screen asks; Cancel keeps Settings open and presses nothing', show or 'no click-test lines')
    # (b) Return: back to PRESS START through the soft reset; Enter there is Start only
    d = os.path.join(tmp, 'title_return')
    os.makedirs(d, exist_ok=True)
    rec = os.path.join(d, 'pad.txt')
    clicks = (f'{v + 10}:open=display;{v + 12}:click=Title screen;{v + 16}:click=Return##title;'
              f'{v + 300}:open=display;{v + 302}:click=Title screen;{v + 306}:close')   # at PRESS START (~v + 110)
    text = (f'+0 - 1\nwait-mem16 {m} == 0 600\nlog resetting\nwait-mem32 {ph} == 3 600\nlog at PRESS START\n'
            f'wait 260\nlog greyed checked\n+0 - 6 keys=Enter\nwait-mem32 {ph} == 4 120\nlog title menu\n'
            f'wait 120\nwait-mem32 {ph} == 4 1\nwait-mem16 {m} == 0 1\nlog menu stays\nexit\n')
    r = run_game(exe, tmp, 'title_return', text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_OVERLAY_CLICKS': clicks,
                                                  'ILLBLEED_INPUT_RECORD': rec}, 600)
    ms = common(res, 'title', r, ['resetting', 'at PRESS START', 'greyed checked', 'title menu', 'menu stays'])
    log = r['log']
    lines = re.findall(r'\[overlay\] return to title: ([^\n]*)', log)
    ok = (len(lines) >= 5 and lines[0] == 'asking' and lines[1] == 'confirmed' and lines[2].startswith('pressing') and
          lines[3].startswith('the game is resetting') and lines[4].startswith('at the title screen'))
    res.check('title', ok, 'Return: Settings closes, the reset is pressed, the game resets and reaches the title',
              ' | '.join(lines[:5]) or 'no return-to-title lines')
    pad = recorded(rec)
    combo = [b for _, b in pad if set(b.split('+')) >= {'A', 'B', 'X', 'Y'}]
    res.check('title', any('START' in b for b in combo) and combo and combo[0] == 'A+B+X+Y',
              'the pad the game got: A+B+X+Y, then Start with them', ', '.join(b for _, b in pad[:4]))
    res.check('title', 'not available' in ' '.join(lines[5:]) and lines.count('asking') == 1,
              'on the title screen Title screen is greyed out (no question)', ' | '.join(lines[5:]) or 'no line')
    at = ms.get('greyed checked')
    after = [b for vb, b in pad if at is not None and vb >= at]
    res.check('title', bool(after) and all('A' not in b.split('+') for b in after) and any('START' in b for b in after)
              and '[kbm] title screen: a scripted confirm key or click pressed Start' in log,
              'Enter at PRESS START: Start, never A (the menu stays: no NEW GAME)', ', '.join(after[:4]) or 'no press')
    res.check('title', '[hle] game requested BIOS menu' not in log, 'the game never quit to the BIOS menu')
    # (c) cold boot: a left click at PRESS START BUTTON
    text = (f'wait-mem32 {ph} == 3 4000\nlog at PRESS START\n+10 - 6 keys=Mouse1\nwait-mem32 {ph} == 4 120\n'
            f'log title menu\nwait 120\nwait-mem32 {ph} == 4 1\nwait-mem16 {m} == 0 1\nlog menu stays\nexit\n')
    r = run_game(exe, tmp, 'title_click', text, {}, 600)
    common(res, 'title', r, ['at PRESS START', 'title menu', 'menu stays'])
    res.check('title', '[kbm] title screen: a scripted confirm key or click pressed Start' in r['log'],
              'cold boot: a left click at PRESS START opens the title menu')
    # (d) in play Enter is A only
    d = os.path.join(tmp, 'title_play')
    os.makedirs(d, exist_ok=True)
    rec = os.path.join(d, 'pad.txt')
    r = run_game(exe, tmp, 'title_play', '+0 - 1\nwait 20\n+0 - 6 keys=Enter\n+0 - 1\nwait 30\nlog done\nexit\n',
                 {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_INPUT_RECORD': rec}, 300)
    common(res, 'title', r, ['done'])
    pad = recorded(rec)
    res.check('title', [b for _, b in pad] == ['A'] and '[kbm] title screen' not in r['log'],
              'in play Enter is A only', ', '.join(b for _, b in pad) or 'nothing recorded')


QUICK_SAVES = 7


def stage_quicksave(exe, tmp, res, gstate):
    """F5 keeps the previous quick saves (v0.7.4 playtest: the quick save the
    session started from was overwritten by the first F5): seven quick saves
    leave quicksave.1-5 (renames on the writer thread, no longer hold of the
    emulation); Shift+F9 loads backup 1 (the 6th save), then 2 (the 5th);
    F9 the newest; Shift+F9 after it starts at backup 1 again.  Then, with
    the quick_saves option off (Original), the same keys only say so."""
    qd = os.path.join(tmp, 'quicksave', 'slot')
    os.makedirs(qd, exist_ok=True)
    text = '+10 - 1\n' + ''.join(f'log quick save {i}\nsavestate quick\n+30 - 1\nwait 30\n' for i in range(1, QUICK_SAVES + 1))
    for m, item in (('backup 1', 'quick-backup'), ('backup 2', 'quick-backup'), ('quick', 'quick'), ('backup 1 again', 'quick-backup')):
        text += f'log {m}\nloadstate {item}\n+30 - 1\nwait 30\n'
    text += 'exit\n'
    # quick saves on (Enhanced; ILLBLEED_INI=none alone is Original, where they are off)
    r = run_game(exe, tmp, 'quicksave', text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_SAVESTATE_DIR': qd,
                                                'ILLBLEED_QUICK_SAVES': '1'}, 300)
    common(res, 'quicksave', r, [f'quick save {QUICK_SAVES}', 'backup 1 again'])
    log = r['log']
    saved = [int(v) for v in re.findall(r'\[savestate\] saved \S*quicksave\.ilbstate at vblank (\d+)', log)]
    holds = [int(h) for h in re.findall(r'\[savestate\] saved \S*quicksave\.ilbstate .*\((\d+) ms of it holding', log)]
    rot = len(re.findall(r'the previous quick save is now', log))
    # the session log may be beside the states (1.1.0: saves\log.txt is written
    # also when stderr goes to another file, here the stage's own log.txt)
    files = sorted(n for n in os.listdir(qd) if n not in ('log.txt', 'log.prev.txt'))
    # each with its quick menu picture beside it (1.1.0: <state>.thumb, rotated with it)
    want = sorted(n for k in [None] + list(range(1, 6))
                  for n in [('quicksave.ilbstate' if k is None else 'quicksave.%d.ilbstate' % k)]
                  for n in (n, n + '.thumb'))
    res.check('quicksave', len(saved) == QUICK_SAVES and rot == QUICK_SAVES - 1 and files == want,
              'F5 x7: the quick slot plus backups 1-5 (each with its picture), the oldest dropped',
              f'{len(saved)} saves, {rot} rotations, {files}')
    res.check('quicksave', len(holds) == QUICK_SAVES and max(holds[1:]) <= holds[0] + 15,
              'rotation (renames on the writer thread) adds no hold of the emulation', f'held {holds} ms')
    loads = [int(v) for v in re.findall(r'\[savestate\] loaded: vblank (\d+)', log)][1:]   # [0]: the stage start
    exp = [saved[5], saved[4], saved[6], saved[5]] if len(saved) == QUICK_SAVES else []
    res.check('quicksave', loads == exp, 'Shift+F9: backup 1, then the older backup 2; F9 the newest; Shift+F9 starts at 1 again',
              f'loaded {loads}, expected {exp}')
    # v0.7.15: the toasts (overlay_message_short; logged as "[savestate] message: ...")
    saved_msg = re.findall(r'\[savestate\] message: Quick saved \d\d:\d\d:\d\d\n', log)
    loaded_msg = re.findall(r'\[savestate\] message: Quick save loaded\n', log)
    res.check('quicksave', len(saved_msg) == QUICK_SAVES and len(loaded_msg) == 1,
              'messages: "Quick saved <time>" after each F5, "Quick save loaded" after the F9 (not after Shift+F9)',
              f'{len(saved_msg)} saved, {len(loaded_msg)} loaded')
    # v0.7.16: no native (4:3) picture presented after a load in play: the last
    # GPU picture is held until the first one after the load (pvr_display.c)
    held = [int(n) for n in re.findall(r'\[pvr\] after the load: held the last GPU picture for (\d+) vblank', log)]
    lost = re.findall(r'\[pvr\] after the load: no GPU picture after', log)
    if '[vk] Vulkan backend' in log:
        res.check('quicksave', len(held) == 4 and not lost and all(1 <= n < 20 for n in held),
                  'each of the 4 loads holds the last GPU picture until the next one (no native frame presented)',
                  f'held {held}, {len(lost)} without a GPU picture')
    else:
        # a check not made: WARN, so --release fails (review round 2 N13)
        res.warn('quicksave', 'load hold not checked: software renderer (no Vulkan device)')
    # quick saves off (Original): F5, F9 and Shift+F9 only say so; nothing is
    # written or loaded, and the game runs on
    od = os.path.join(tmp, 'quicksave_off', 'slot')
    os.makedirs(od, exist_ok=True)
    text = ('+10 - 1\nlog F5\nsavestate quick\n+30 - 1\nwait 30\nlog F9\nloadstate quick\n+30 - 1\nwait 30\n'
            'log Shift+F9\nloadstate quick-backup\n+30 - 1\nwait 30\nlog done\nexit\n')
    r = run_game(exe, tmp, 'quicksave_off', text, {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_SAVESTATE_DIR': od,
                                                    'ILLBLEED_QUICK_SAVES': '0'}, 300)
    common(res, 'quicksave', r, ['done'])
    log = r['log']
    off_msg = re.findall(r'\[savestate\] message: Quick saves are off \(Settings > Saves\)\n', log)
    acted = re.findall(r'\[savestate\] (?:saved \S*quicksave|loaded: vblank|(?:save|load) \S*quicksave\S* at the next)', log)
    files = [f for f in os.listdir(od) if f.endswith('.ilbstate')]
    res.check('quicksave', len(off_msg) == 3 and len(acted) == 1 and not files,
              'quick saves off: F5, F9 and Shift+F9 each show "Quick saves are off (Settings > Saves)"; no file, no load',
              f'{len(off_msg)} messages, {len(acted) - 1} save/load action(s), files {files}')


def check_png(path):
    """(ok, detail): signature, every chunk's CRC, IHDR, the IDAT stream inflates to the right size"""
    import zlib
    with open(path, 'rb') as f:
        d = f.read()
    if d[:8] != b'\x89PNG\r\n\x1a\n':
        return False, 'no PNG signature'
    i, idat, w = 8, b'', 0
    while i + 12 <= len(d):
        n, = struct.unpack('>I', d[i:i + 4])
        t, body = d[i + 4:i + 8], d[i + 8:i + 8 + n]
        if zlib.crc32(t + body) != struct.unpack('>I', d[i + 8 + n:i + 12 + n])[0]:
            return False, f'bad CRC in {t}'
        if t == b'IHDR':
            w, h, depth, ctype = struct.unpack('>IIBB', body[:10])
        elif t == b'IDAT':
            idat += body
        i += 12 + n
    try:
        raw = zlib.decompress(idat)
    except zlib.error as e:
        return False, f'IDAT: {e}'
    ok = w > 0 and depth == 8 and ctype == 2 and len(raw) == h * (w * 3 + 1)
    return ok, f'{w}x{h}, {len(d)} bytes'


def stage_bugreport(exe, tmp, res, gstate, fast):
    """The bug reporter (F12; here the script's `bugreport`): from the
    graveyard state, walking, in real time with the null audio device: the
    folder has every file, the PNG is valid, the zip is valid and leaves the
    save state out (opt-in only), no text file has the user name, the save
    state loads back at the report's vblank, and the report causes no audio
    underrun."""
    rdir = os.path.join(tmp, 'bugreport', 'reports')
    walk = ''.join('walk-to 410 -340 3 600\nwalk-to 430 -295 3 600\n' for _ in range(2))
    text = '+10 - 1\n' + walk + 'log report\nbugreport\n' + walk + 'log report done\n+60 - 1\nexit\n'
    # an assist on (No bleeding: nothing bleeds on this walk): the report must
    # record it, now that nothing on screen shows it (v0.7.16)
    env = {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_BUGREPORT_DIR': rdir, 'ILLBLEED_ASPECT': '16:9', 'ILLBLEED_SCALE': '3',
           'ILLBLEED_AUDIO': 'null', 'ILLBLEED_CHEAT_NO_BLEED': '1'}
    if not fast:
        env['ILLBLEED_FAST'] = ''
    r = run_game(exe, tmp, 'bugreport', text, env, 600, sample=not fast)
    ms = common(res, 'bugreport', r, ['report', 'report done'])
    log = r['log']
    m = re.search(r'\[bugreport\] saved (.*): state ok \(not in the zip\), log ok, zip ([\d.]+) MB, 0 file error\(s\); '
                  r'(\d+) ms in all, ([\d.]+) ms holding', log)
    res.check('bugreport', bool(m), 'report written: state ok, not in the zip, log ok, no file errors',
              (m.group(0)[:160] if m else next((l for l in log.splitlines() if '[bugreport]' in l), 'no [bugreport] line')))
    if not m:
        return
    d = m.group(1)
    want = ['report.txt', 'system.txt', 'settings.txt', 'input.txt', 'log.txt', 'screenshot.png', 'savestate.ilbstate']
    have = sorted(os.listdir(d)) if os.path.isdir(d) else []
    if not res.check('bugreport', all(f in have for f in want), 'folder has every file', ', '.join(have)):
        return   # the checks below read these files
    if os.path.exists(os.path.join(d, 'screenshot.png')):
        ok, detail = check_png(os.path.join(d, 'screenshot.png'))
        res.check('bugreport', ok, 'screenshot.png is a valid PNG', detail)
    import zipfile
    zpath = d + '.zip'
    try:
        with zipfile.ZipFile(zpath) as zf:
            bad = zf.testzip()
            names = [n.split('/', 1)[-1] for n in zf.namelist()]
        res.check('bugreport', bad is None and all(f in names for f in want if f != 'savestate.ilbstate'),
                  'zip valid, with every file but the state', f'{", ".join(names)}; {os.path.getsize(zpath)} bytes')
        res.check('bugreport', 'savestate.ilbstate' not in names, 'zip leaves the save state out by default (opt-in)')
        res.check('bugreport', os.path.getsize(zpath) <= 25_000_000, "zip under GitHub's 25 MB")
    except (OSError, zipfile.BadZipFile) as e:
        res.check('bugreport', False, 'zip valid', str(e))
    prof = os.environ.get('USERPROFILE', '')
    user = os.path.basename(prof.rstrip('\\/')) if prof else ''
    leaks = []
    for f in have:
        if f.endswith(('.txt', '.ini')):
            with open(os.path.join(d, f), errors='replace') as fh:
                t = fh.read()
            if (prof and prof.lower() in t.lower()) or (user and len(user) >= 3 and user.lower() in t.lower()):
                leaks.append(f)
    with open(os.path.join(d, 'system.txt'), errors='replace') as fh:
        sysinfo = fh.read()
    res.check('bugreport', not leaks and '%USERPROFILE%' in sysinfo, 'no user name in any text file (paths redacted)',
              ', '.join(leaks) if leaks else f'user "{user[:1]}..." not found')
    res.check('bugreport', all(k in sysinfo for k in ('Windows:', 'CPU:', 'RAM:', 'GPU:', 'Displays:', 'Controllers:', 'STILLBLEED:')),
              'system.txt has Windows, CPU, RAM, GPU, displays, controllers, version')
    with open(os.path.join(d, 'report.txt'), errors='replace') as fh:
        rep = fh.read()
    with open(os.path.join(d, 'settings.txt'), errors='replace') as fh:
        sett = fh.read()
    res.check('bugreport', '(assists on)' in rep and re.search(r'^cheat_no_bleed = 1', sett, re.M) is not None,
              'the assists in effect are recorded (report.txt "assists on", settings.txt)',
              f'report {"has" if "(assists on)" in rep else "lacks"} it')
    with open(os.path.join(d, 'input.txt'), errors='replace') as fh:
        presses = [l for l in fh if l[:1].isdigit()]
    res.check('bugreport', len(presses) >= 5, 'input.txt has the walk before the report', f'{len(presses)} lines')
    with open(os.path.join(d, 'log.txt'), errors='replace') as fh:
        rlog = fh.read()
    res.check('bugreport', '[bugreport] input script at vblank' in rlog and '[savestate] saved' in rlog,
              "log.txt is the session log up to the report (with the state's save)")
    hold = float(m.group(4))
    res.check('bugreport', hold < 40, 'report holds the emulation < 40 ms (the state itself is on the writer thread)', f'{hold} ms')
    sv = re.search(r'\[savestate\] saved \S*savestate\.ilbstate at vblank (\d+)', log)
    # the state loads back
    r2 = run_game(exe, tmp, 'bugreport_load', '+30 - 1\nexit\n',
                  {'ILLBLEED_LOADSTATE': os.path.join(d, 'savestate.ilbstate')}, 120)
    ld = re.search(r'\[savestate\] loaded: vblank (\d+)', r2['log'])
    res.check('bugreport', r2['code'] == 0 and bool(sv and ld and sv.group(1) == ld.group(1)),
              "the report's save state loads back at its vblank",
              f'saved {sv.group(1) if sv else "-"}, loaded {ld.group(1) if ld else "-"}')
    if fast:
        res.warn('bugreport', 'audio underruns around the report not checked (--fast)')
        return
    mv = re.search(r'\[bugreport\] input script at vblank (\d+)', log)
    if not res.check('bugreport', bool(mv), "the report's vblank logged", '' if mv else 'no "[bugreport] input script at vblank" line'):
        return
    vb = int(mv.group(1))
    near = []
    for u in re.finditer(r'\[audio\] underrun (\d+) at vblank (\d+) \(host ([\d.]+) s\)', log):
        v, t = int(u.group(2)), float(u.group(3))
        if vb - 30 <= v <= vb + 240:
            other = r['load'].other_cores(t - 2.0, t + 0.5) if r['load'] else 0.0
            near.append((v, other))
    fails = [f'v{v}' for v, o in near if o <= 1.5]
    res.check('bugreport', not fails, 'no audio underrun from the report (vblanks -30..+240)', ', '.join(fails))
    if len(fails) < len(near):
        res.warn('bugreport', 'underrun(s) near the report while other processes were busy',
                 ', '.join(f'v{v} ({o:.1f} cores)' for v, o in near if o > 1.5))


def stage_attraction(exe, tmp, res, astate):
    text = (inc('boot_to_attraction1.txt') + f'savestate {astate}\n' + '+60 - 1\n' + CHEAT_TEST + BLEED_TEST +
            '+60 - 1\nexit\n')
    # from the attraction door on (vblank ~1860 with the fixed clock) the free
    # camera's stick is held: it must stay off until the attraction's play
    r = run_game(exe, tmp, 'attraction', text,
                 {'ILLBLEED_FREECAM': '1', 'ILLBLEED_RUN_FULL_TILT': '1', 'ILLBLEED_TRAP_RUMBLE': '1',
                  'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_CHEAT_MONITOR': '1', 'ILLBLEED_CHEAT_ADRENALINE': '1',
                  'ILLBLEED_CHEAT_PULSE': '1', 'ILLBLEED_CHEAT_PULSE_CAP': str(PULSE_CAP), 'ILLBLEED_CHEAT_NO_BLEED': '1',
                  'ILLBLEED_FREECAM_STICK': '1880:0.5,0,2800'}, 600)
    ms = common(res, 'attraction', r, ['entered The Homerun of Death (HB00A)', 'attraction 1: player in control'])
    vc = ms.get('attraction 1: player in control', 1 << 40)
    # the door prompt, the intro, the menus and the loading: never free
    bad = [int(row['v']) for row in r['status'] if 1880 <= int(row['v']) < vc and
           (row['fc'] == '1' and (row['lock'] != '0' or row['free'] != '1') or row['lock'] != '0' and row['free'] == '1')]
    res.check('attraction', not bad, 'free camera off in the door prompt, intro, menus and loading',
              f'on at {bad[:5]}' if bad else '')
    shut = [int(row['v']) for row in r['status'] if 1900 <= int(row['v']) < 3300 and row['free'] == '1']
    res.check('attraction', not shut, 'player not free between the door and the attraction', f'free at {shut[:5]}' if shut else '')
    on = [row for row in r['status'] if int(row['v']) > vc + 5 and row['fc'] == '1']
    res.check('attraction', bool(on), 'free camera on again in play')
    check_cheats(res, 'attraction', r['status'], ms, True)
    check_bleed(res, 'attraction', r['status'], ms, True)
    check_free_invariant(res, 'attraction', r['status'])
    sv = re.search(r'\[savestate\] saved .* at vblank (\d+)', r['log'])
    res.check('attraction', os.path.exists(astate) and bool(sv), 'state saved at the gate')
    return int(sv.group(1)) if sv else None


# Fast loading (fast_loading = 1, Enhanced): the same route twice, the
# drive's own timing (Original) and fast loading, both FAST host mode, so the
# numbers are guest vblanks (real time at 59.94 Hz).  Measured on v0.7.10:
# boot -> control 950 -> 515 vblanks; attraction 1's loading screen (area
# HB00A set -> unloaded) 127 -> 7; character confirm -> control 190 -> 94.
# Both runs must reach every milestone and put the player at the same spot.
def stage_loading(exe, tmp, res):
    runs = {}
    for name, on in (('loading_off', '0'), ('loading_on', '1')):
        r = run_game(exe, tmp, name, inc('boot_to_attraction1.txt') + '+10 - 1\nexit\n',
                     {'ILLBLEED_FAST_LOADING': on, 'ILLBLEED_LOAD_LOG': '1'}, 600)
        ms = common(res, 'loading', r, ['in game: player in control', 'entered The Homerun of Death (HB00A)',
                                       'choose a character', 'attraction 1: player in control'])
        runs[on] = (r, ms)
    (r0, m0), (r1, m1) = runs['0'], runs['1']
    need = ['in game: player in control', 'entered The Homerun of Death (HB00A)', 'attraction 1: player in control']
    if not all(m in m0 and m in m1 for m in need):
        res.check('loading', False, 'load times measured', 'milestones missing')
        return

    def moon(r, ms):
        """attraction 1's loading screen: the area pointer set (HB00A) until the area unloads"""
        v0, vs = ms['entered The Homerun of Death (HB00A)'], None
        for row in r['status']:
            v = int(row['v'])
            if v <= v0:
                continue
            if vs is None and row['area'] != '-':
                vs = v
            elif vs is not None and row['area'] == '-':
                return v - vs
        return None

    def control_spot(r, ms):
        v = ms['attraction 1: player in control']
        row = next((x for x in r['status'] if int(x['v']) == v), None)
        return (round(float(row['x']), 2), round(float(row['z']), 2)) if row else None
    b0, b1 = m0['in game: player in control'], m1['in game: player in control']
    res.check('loading', b1 <= b0 * 0.7, 'fast loading: boot to control at most 0.7x the drive timing',
              f'{b0} -> {b1} vblanks ({b1 / b0:.2f}x)')
    l0, l1 = moon(r0, m0), moon(r1, m1)
    res.check('loading', l0 is not None and l1 is not None and l1 <= l0 * 0.25,
              "fast loading: attraction 1's loading screen at most 0.25x", f'{l0} -> {l1} vblanks')
    s0 = m0['attraction 1: player in control'] - m0['choose a character']
    s1 = m1['attraction 1: player in control'] - m1['choose a character']
    res.check('loading', s1 < s0 - 60, 'fast loading: character select to control at least 1 s sooner',
              f'{s0} -> {s1} vblanks (menu presses included)')
    # a read still on its way when the script exits (streamed music reads all the time) is not a lost one:
    # only the newest read may be open, and only if it began in the run's last second
    ev = re.findall(r'\[load\] v ([\d.]+) read (id|done id) (\d+)', r1['log'])
    began = {int(i): float(v) for v, k, i in ev if k == 'id'}
    done = [int(i) for _, k, i in ev if k != 'id']
    left = sorted(set(began) - set(done))
    late = left == [max(began)] and began[left[0]] >= int(r1['status'][-1]['v']) - 60 if left else True
    res.check('loading', len(began) > 100 and len(done) == len(set(done)) and set(done) <= set(began) and late,
              'fast loading: every disc read completes (one DMA end each)',
              f'{len(began)} reads' + (f', still open at the end: {[(i, began[i]) for i in left]}' if left else ''))
    p0, p1 = control_spot(r0, m0), control_spot(r1, m1)
    res.check('loading', p0 is not None and p0 == p1, 'same spot at control with and without fast loading', f'{p0} / {p1}')


# HUD filter (hud_filter = sharp, Enhanced): from the graveyard state, the
# Horror Monitor's lens and HUD (R) at scale 3, smooth and sharp.  The frames
# before the HUD fades in (no 2D) must be byte-identical, the 3D inside the lens too; the HUD must
# change and its adrenaline panel must get sharper (gradient energy).
def stage_hudfilter(exe, tmp, res, gstate, v_state):
    text = '+16 - 1\nlog hud\nwait 30\n+0 R 4\n+90 - 1\nlog monitor\nwait 10\nexit\n'
    dirs = {}
    for mode in ('smooth', 'sharp'):
        fdir = os.path.join(tmp, 'hud_' + mode, 'f')
        os.makedirs(fdir, exist_ok=True)
        r = run_game(exe, tmp, 'hud_' + mode, text,
                     {'ILLBLEED_LOADSTATE': gstate, 'ILLBLEED_SCALE': '3', 'ILLBLEED_HUD_FILTER': mode,
                      'ILLBLEED_DUMP_FRAMES': fdir, 'ILLBLEED_DUMP_EVERY': '10', 'ILLBLEED_DUMP_HIGH': '1'}, 300)
        common(res, 'hudfilter', r, ['hud', 'monitor'])
        dirs[mode] = (fdir, milestones(r['log']))
    (fa, ma), (fb, _) = dirs['smooth'], dirs['sharp']
    if 'hud' not in ma or 'monitor' not in ma:
        return
    names = sorted(f for f in os.listdir(fa) if f.endswith('_high.bmp') and os.path.exists(os.path.join(fb, f)))
    plain = [f for f in names if int(f[6:12]) <= ma['hud']]
    hud = [f for f in names if int(f[6:12]) >= ma['monitor']]

    def same(f):
        with open(os.path.join(fa, f), 'rb') as x, open(os.path.join(fb, f), 'rb') as y:
            return x.read() == y.read()
    res.check('hudfilter', bool(plain) and all(same(f) for f in plain), 'frames without 2D: sharp == smooth (byte for byte)',
              f'{len(plain)} frames')
    if not hud:
        res.check('hudfilter', False, 'HUD frames dumped')
        return
    f = hud[-1]
    wa, ha, pa = read_bmp(os.path.join(fa, f))
    _, _, pb = read_bmp(os.path.join(fb, f))
    s = wa // 640

    def rect(px, x0, y0, w, h):
        return [px(x, y) for y in range(y0 * s, (y0 + h) * s) for x in range(x0 * s, (x0 + w) * s)]

    def energy(px, x0, y0, w, h):
        e = 0
        for y in range(y0 * s, (y0 + h) * s):
            prev = px(x0 * s, y)
            for x in range(x0 * s + 1, (x0 + w) * s):
                p = px(x, y)
                e += sum((p[i] - prev[i]) ** 2 for i in range(3))
                prev = p
        return e
    res.check('hudfilter', rect(pa, 260, 260, 120, 60) == rect(pb, 260, 260, 120, 60),
              '3D inside the monitor lens unchanged by the HUD filter', f)
    ea, eb = energy(pa, 35, 335, 140, 50), energy(pb, 35, 335, 140, 50)
    res.check('hudfilter', eb > ea * 1.15, 'sharp HUD: adrenaline panel sharper (gradient energy)',
              f'{eb / max(ea, 1):.2f}x smooth')
    for m in ('smooth', 'sharp'):
        shutil.rmtree(os.path.dirname(dirs[m][0]) + os.sep + 'f', ignore_errors=True)


# v0.7.2 bug: in attraction 1 the play options (free camera, always run,
# first-person invert, spot hints) switched off and on with each pause, after
# trap rumbles and pick-ups: they followed the music's status word (taken for
# a control word).  From the gate state: three pause (Start, VISITOR STATUS)
# / resume cycles with the free camera's stick held, a slow push that must
# become a run, then F9 while the shock trap's rumble runs.
PAUSES = 3


def stage_hb00a(exe, tmp, res, astate, v):
    pre = os.path.join(tmp, 'hb00a', 'pretrap.ilbstate')
    cyc = ''.join(f'log pause {i}\n+0 START 4\nwait 150\nlog resume {i}\n+0 START 4\nwait 150\nlog resumed {i}\n'
                  for i in range(PAUSES))
    text = ('+10 - 1\n' + cyc + 'wait 300\n' + f'savestate {pre}\n+10 - 1\n'
            'log walk test\n+0 - 30 y=-0.4\n+0 - 400 y=-1\nwait-mem32 0x8C16E4C0 != 0 400\nwait 3\n'
            'log F9 while rumbling\n' + f'loadstate {pre}\n' + '+10 - 1\nlog after load\n+0 - 400 y=-1\n'
            'wait-mem32 0x8C16E4C0 != 0 400\nwait 30\nlog done\nexit\n')
    # the free camera's stick is held through the pause cycles (absolute vblanks);
    # released, the view eases back to the game's (follow delay 2 s) before the walk
    env = {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_FREECAM': '1',
           'ILLBLEED_RUN_FULL_TILT': '1', 'ILLBLEED_SPOT_HINTS': 'subtle', 'ILLBLEED_CAM1P_INVERT_Y': '1',
           'ILLBLEED_RUMBLE_LOG': '1', 'ILLBLEED_FREECAM_STICK': f'{v + 10}:0.3,0,{PAUSES * 320}'}
    r = run_game(exe, tmp, 'hb00a', text, env, 300)
    need = [f'resumed {i}' for i in range(PAUSES)] + ['walk test', 'F9 while rumbling', 'after load', 'done']
    ms = common(res, 'hb00a', r, need)
    st = r['status']
    check_free_invariant(res, 'hb00a', st)
    for i in range(PAUSES):
        p, q, z = ms.get(f'pause {i}'), ms.get(f'resume {i}'), ms.get(f'resumed {i}')
        if None in (p, q, z):
            continue
        menu = [row for row in st if p + 30 <= int(row['v']) <= q]
        play = [row for row in st if z - 60 <= int(row['v']) <= z]
        res.check('hb00a', bool(menu) and all(row['free'] == '0' for row in menu), f'pause {i + 1}: not free in VISITOR STATUS')
        res.check('hb00a', bool(play) and all(row['free'] == '1' and row['fc'] == '1' for row in play),
                  f'pause {i + 1}: free again after resuming, free camera turning',
                  f'{sum(row["free"] == "1" for row in play)}/{len(play)} free, '
                  f'{sum(row["fc"] == "1" for row in play)} free-camera rows, music word {sorted({row["ctl"] for row in play})}')
    a, b = ms.get('walk test'), ms.get('F9 while rumbling')
    if a and b:
        walk = [row for row in st if a <= int(row['v']) <= b]
        hit = next((k for k, row in enumerate(walk) if row['pst'] == '8'), len(walk))   # the shock trap's hit
        walk = walk[:max(hit - 2, 0)]   # the trap takes the player a frame before the hit state shows
        res.check('hb00a', '2' in {row['pst'] for row in walk} and all(row['free'] == '1' for row in walk[2:]),
                  'always run: the slow push becomes a run in attraction 1', f'player states {sorted({row["pst"] for row in walk})}')
    log = r['log']
    i = log.find('F9 while rumbling')
    after = log[i:] if i >= 0 else ''
    started = re.search(r'\[rumble\] vblank \d+: level [1-7]', log[:i] if i >= 0 else '')
    stop_at_load = re.search(r'\[savestate\] loaded:.*\n(?:.*\n){0,3}?\[rumble\] state load: motors off', after)
    again = re.search(r'\[rumble\] state load: motors off[\s\S]*\[rumble\] vblank \d+: level [1-7]', after)
    res.check('hb00a', bool(started and stop_at_load), 'F9 while the game rumbles: the motors stop at the load',
              'rumble before F9: %s, stop at load: %s' % (bool(started), bool(stop_at_load)))
    res.check('hb00a', bool(again), "the game's next rumble after the load still starts")


# v0.7.2 report: marking a trap with the Horror Monitor in attraction 1
# switched always-run (and the free camera) off.  From the gate state: walk
# to 30 units north of the trap spot obj 9 (258.5, -494; closer than ~20 it
# fires), face it, open the lens (R), tilt down step by step pressing A until
# the search runs ("NOW SEARCHING": the found bit, 40 more adrenaline), close
# it and walk away from the trap (north) with a slow push going to full
# tilt: it must become a run.
def stage_monitor(exe, tmp, res, astate):
    hints = os.path.join(tmp, 'monitor', 'hints.txt')
    tries = ''.join(f'+0 - 3 y=-1\nwait 10\n+0 A 4\nwait 20\n' for _ in range(10))
    text = ('+10 - 1\nwalk-to 258.5 -458 3 600\n+0 - 1\nwait 20\nwalk-to 258.5 -465 2 200 speed=0.35\n+0 - 1\n'
            'wait 30\nlog open monitor\n+0 R 4\nwait 70\n+0 A 4\nwait 20\n' + tries + 'wait 120\nlog close monitor\n'
            '+0 R 4\nwait 60\nlog walk test\nwalk-to 258.5 -425 3 40 speed=0.5 push\nwalk-to 258.5 -425 3 150\n+0 - 1\nwait 20\nlog done\nexit\n')
    env = {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_RUN_FULL_TILT': '1', 'ILLBLEED_FREECAM': '1',
           'ILLBLEED_SPOT_HINTS': 'subtle', 'ILLBLEED_SPOT_HINTS_LIST': '1', 'ILLBLEED_SPOT_HINTS_LOG': hints}
    os.makedirs(os.path.dirname(hints), exist_ok=True)
    r = run_game(exe, tmp, 'monitor', text, env, 300)
    ms = common(res, 'monitor', r, ['open monitor', 'close monitor', 'walk test', 'done'])
    st = r['status']
    check_free_invariant(res, 'monitor', st)
    found = None
    if os.path.exists(hints):
        with open(hints) as f:
            m = re.search(r'^#L (\d+) id=\w+ obj=9 type=\d+ taken=0 found=1', f.read(), re.M)
            found = int(m.group(1)) if m else None
    o, c, w, e = (ms.get(k) for k in ('open monitor', 'close monitor', 'walk test', 'done'))
    if None in (o, c, w, e):
        return
    adr = [float(row['adr']) for row in st if o <= int(row['v']) <= c]
    res.check('monitor', found is not None and o < found < c and adr and adr[0] - adr[-1] >= 50.0,
              'Horror Monitor marks the trap spot (found bit, lens + search cost)',
              f'found at v{found}, adrenaline {adr[0]:.0f} -> {adr[-1]:.0f}' if adr else 'no rows')
    lens = [row for row in st if o + 5 <= int(row['v']) <= c]
    res.check('monitor', bool(lens) and all(row['free'] == '1' for row in lens),
              'player free in the lens view and through the search', f'{sum(row["free"] != "1" for row in lens)} rows not free')
    after = [row for row in st if c + 40 <= int(row['v']) <= e]
    res.check('monitor', bool(after) and all(row['free'] == '1' and row['fcwhy'] == '-' for row in after),
              'after the mark: player free, free camera allowed',
              f'{sum(row["free"] != "1" for row in after)} not free, reasons {sorted({row["fcwhy"] for row in after})}')
    walk = {row['pst'] for row in st if w <= int(row['v']) <= e}
    res.check('monitor', '2' in walk, 'after the mark: a slow push becomes a run (always run)', f'player states {sorted(walk)}')


# Keyboard and mouse, first-person free look (v0.7.10).  From the gate state,
# with the input script's keys= / mouse= (the key bindings' defaults; scripted
# mouse counts need no capture):
# (a) the walk key (LShift) held with W stays a walk with always-run on, W
#     alone runs, a diagonal (S+D) runs; mouse counts turn the free camera by
#     an angle (600 counts at sensitivity 40: 52.8 degrees);
# (b) the monitor stage's spot obj 9, but the player turned away (south) when
#     the first-person view opens: the free look turns 180 degrees with the
#     mouse (past the game's own 75-degree limit), tilts down step by step
#     sweeping 18 degrees each way, and marks the spot with the Horror
#     Monitor (A = E).  The same script
#     with the free look off (Original) turns nothing and marks nothing.
KB_TURN = 68                       # vblanks of mouse=30,0: 2040 counts = 179.5 degrees
KB_SWEEP = ''.join(f'+0 - 3 mouse=0,20\nwait 10\n' + ''.join(f'+0 - 2 mouse={dx},0\nwait 6\n+0 - 4 keys=E\nwait 24\n'
                                                            for dx in (-102, 34, 34, 34, 34, 34, 34)) + '+0 - 2 mouse=-102,0\nwait 6\n'
                   for _ in range(9))


def kbm_monitor_script():
    return ('+10 - 1\nwalk-to 258.5 -458 3 600\n+0 - 1\nwait 20\nwalk-to 258.5 -465 2 200 speed=0.35\n+0 - 1\nwait 20\n'
            'log turn away\n+0 - 60 y=0.45\n+0 - 1\nwait 40\nlog open monitor\n+0 - 4 keys=Mouse2\nwait 70\n'
            '+0 - 4 keys=E\nwait 20\nlog turn\n' + f'+0 - {KB_TURN} mouse=30,0\nwait 10\nlog search\n' + KB_SWEEP +
            'wait 60\nlog close monitor\n+0 - 4 keys=Mouse2\nwait 60\nlog done\nexit\n')


def yaw_turn(rows, col):
    """the total turn (degrees, unwrapped) of a yaw column over the rows"""
    total, prev = 0.0, None
    for row in rows:
        y = float(row[col])
        if prev is not None:
            total += (y - prev + 180.0) % 360.0 - 180.0
        prev = y
    return total


def found_spot(hints, obj=9):
    if not os.path.exists(hints):
        return None
    with open(hints) as f:
        m = re.search(rf'^#L (\d+) id=\w+ obj={obj} type=\d+ taken=0 found=1', f.read(), re.M)
    return int(m.group(1)) if m else None


def stage_kbm(exe, tmp, res, astate):
    # (a) keys and mouse in third person
    text = ('+10 - 1\nlog walk\n+0 - 60 keys=W+LShift\n+0 - 1\nwait 20\nlog run\n+0 - 50 keys=S\n+0 - 1\nwait 20\n'
            'log diagonal\n+0 - 30 keys=S+D\n+0 - 1\nwait 150\nlog mouse\n+0 - 30 mouse=20,0\nwait 10\nlog done\nexit\n')
    env = {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_RUN_FULL_TILT': '1', 'ILLBLEED_FREECAM': '1'}
    r = run_game(exe, tmp, 'kbm_keys', text, env, 300)
    ms = common(res, 'kbm', r, ['walk', 'run', 'diagonal', 'mouse', 'done'])
    st = r['status']
    w, ru, d, m, e = (ms.get(k) for k in ('walk', 'run', 'diagonal', 'mouse', 'done'))
    if None not in (w, ru, d, m, e):
        walk = [row['pst'] for row in st if w + 15 <= int(row['v']) <= w + 60]
        res.check('kbm', '1' in walk and '2' not in walk, 'W + walk key (LShift) with always-run: a walk',
                  f'player states {sorted(set(walk))}')
        run = [row['pst'] for row in st if ru + 15 <= int(row['v']) <= ru + 50]
        res.check('kbm', '2' in run, 'S alone: a run', f'player states {sorted(set(run))}')
        dia = [row['pst'] for row in st if d + 10 <= int(row['v']) <= d + 30]
        res.check('kbm', '2' in dia, 'S + D (diagonal, normalised): a run', f'player states {sorted(set(dia))}')
        turn = yaw_turn([row for row in st if m <= int(row['v']) <= e], 'roty')
        on = [row for row in st if m + 2 <= int(row['v']) <= m + 30]
        res.check('kbm', bool(on) and all(row['fc'] == '1' for row in on) and -58.0 <= turn <= -48.0,
                  "mouse: 600 counts turn the free camera's view 52.8 degrees right", f'{turn:.1f} degrees')
    # (b) the Horror Monitor from behind
    for look in ('1', '0'):
        name = 'kbm_freelook' if look == '1' else 'kbm_original'
        hints = os.path.join(tmp, name, 'hints.txt')
        os.makedirs(os.path.dirname(hints), exist_ok=True)
        env = {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_RUN_FULL_TILT': '1', 'ILLBLEED_FREECAM': '1',
               'ILLBLEED_CAM1P_FREELOOK': look, 'ILLBLEED_SPOT_HINTS': 'subtle', 'ILLBLEED_SPOT_HINTS_LIST': '1',
               'ILLBLEED_SPOT_HINTS_LOG': hints}
        r = run_game(exe, tmp, name, kbm_monitor_script(), env, 400)
        ms = common(res, name, r, ['turn away', 'open monitor', 'turn', 'search', 'close monitor', 'done'])
        st = r['status']
        check_free_invariant(res, name, st)
        o, t, s, c, e = (ms.get(k) for k in ('open monitor', 'turn', 'search', 'close monitor', 'done'))
        if None in (o, t, s, c, e):
            continue
        found = found_spot(hints)
        swing = abs(yaw_turn([row for row in st if t <= int(row['v']) <= s], 'fly'))
        reb = max((int(row['flreb']) for row in st), default=0)
        if look == '1':
            res.check(name, swing >= 170.0 and reb > 0, 'first person: the mouse turns the view past the 75-degree limit',
                      f'{swing:.0f} degrees, {reb} rebases')
            res.check(name, found is not None and s < found < c, 'Horror Monitor marks the spot behind the player',
                      f'found at v{found}' if found else 'not found')
            back = [row for row in st if c + 40 <= int(row['v']) <= e]
            res.check(name, bool(back) and all(row['cam'] != '4' and row['free'] == '1' for row in back),
                      'leaving first person: third-person camera, player free')
        else:
            res.check(name, swing <= 1.0 and reb == 0, 'free look off: the mouse does not turn the first-person view',
                      f'{swing:.1f} degrees')
            res.check(name, found is None, 'free look off: the spot behind stays unmarked (the vanilla clamp)',
                      f'found at v{found}' if found else '')


def stage_recentre(exe, tmp, res, astate):
    """R3 (the right stick clicked in) re-centres the camera (v0.7.16), through
    the input script's RS (the host pad's R3: never a Dreamcast button).  From
    the gate state, right-stick camera and first-person free look on:
    (a) the mouse turns the free camera, an R3 click clears its offset and the
        game gets one short L (the recorded pad: L for 6 vblanks, as from L);
    (b) Back + R3 is a chord: Settings closes again, no re-centre, no L;
    (c) first person: the mouse turns the look ~180 degrees, an R3 click
        brings it back to where the view opened, and the game gets no L."""
    d = os.path.join(tmp, 'recentre')
    os.makedirs(d, exist_ok=True)
    rec = os.path.join(d, 'record.txt')
    text = ('+10 - 1\nwait 10\nlog turn\n+0 - 20 mouse=30,0\nwait 20\n'
            'log r3 click\n+0 RS 4\nwait 40\n'
            'log back r3\n0 BACK 14\n4 RS 4\nwait 60\n'
            'log open first person\n+0 R 4\nwait 70\nlog fp turn\n' + f'+0 - {KB_TURN} mouse=30,0\nwait 10\n'
            'log fp r3\n+0 RS 4\nwait 60\nlog close\n+0 R 4\nwait 60\nlog done\nexit\n')
    env = {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_FREECAM': '1', 'ILLBLEED_CAM1P_FREELOOK': '1',
           'ILLBLEED_INPUT_RECORD': rec}
    r = run_game(exe, tmp, 'recentre', text, env, 300)
    marks = ['turn', 'r3 click', 'back r3', 'open first person', 'fp turn', 'fp r3', 'close', 'done']
    ms = common(res, 'recentre', r, marks)
    if any(m not in ms for m in marks):
        return
    st = r['status']
    lines = []
    if os.path.exists(rec):
        with open(rec) as f:
            lines = [l.split() for l in f if l.strip() and not l.startswith('#')]
    # the recorded pad: (first vblank, frames) of each press with L pulled
    held_l = [(int(p[0]), int(p[2]) if len(p) > 2 and p[2].isdigit() else 1)
              for p in lines if p and p[0].isdigit() and any(t.startswith('lt=') for t in p)]
    r3_lines = re.findall(r'\[freecam\] R3 at vblank (\d+): (.*)', r['log'])

    def seg(a, b):
        return [x for x in r3_lines if ms[a] <= int(x[0]) < ms[b]], [h for h in held_l if ms[a] <= h[0] < ms[b]]

    def rows(a, b):
        return [row for row in st if a <= int(row['v']) < b]

    # (a) third person
    c, ls = seg('r3 click', 'back r3')
    before = [abs(float(row['fcyaw'])) for row in rows(ms['r3 click'] - 3, ms['r3 click'] + 1)]
    after = [abs(float(row['fcyaw'])) for row in rows(ms['r3 click'] + 12, ms['back r3'])]
    res.check('recentre', bool(before) and max(before) > 10.0 and bool(after) and max(after) < 0.5,
              'R3 click: the right-stick camera offset cleared',
              f'|yaw| {max(before):.1f} -> {max(after):.2f} deg' if before and after else 'no rows')
    res.check('recentre', len(c) == 1 and c[0][1].startswith('re-centre') and len(ls) == 1 and ls[0][1] == 6,
              "R3 click: one re-centre, the game sees one short L (6 vblanks)", f'{c}; L presses {ls}')
    # (b) Back + R3
    c, ls = seg('back r3', 'open first person')
    chord = 'quick menu closed again: Back was a chord' in r['log'][r['log'].find('back r3'):r['log'].find('open first person')]
    res.check('recentre', not c and not ls and chord, 'Back + R3: a chord (the quick menu closes again), no re-centre, no L',
              f'{c}; L presses {ls}; chord {chord}')
    # (c) first person
    c, ls = seg('fp r3', 'close')
    open_rows = rows(ms['fp turn'] - 3, ms['fp turn'] + 1)
    turned = rows(ms['fp r3'] - 3, ms['fp r3'] + 1)
    back = rows(ms['fp r3'] + 30, ms['close'])
    ok = bool(open_rows and turned and back) and all(row['cam'] == '4' for row in open_rows + turned + back)
    if ok:
        fly0, fly1 = float(open_rows[-1]['fly']), float(turned[-1]['fly'])
        diff = lambda a, b: abs((a - b + 180.0) % 360.0 - 180.0)
        far, near = diff(fly1, fly0), max(diff(float(row['fly']), fly0) for row in back)
        res.check('recentre', far > 120.0 and near < 2.0, 'first person: R3 brings the free look back to where the view opened',
                  f'{far:.0f} deg away, then within {near:.1f} deg')
    else:
        res.check('recentre', False, 'first person: R3 brings the free look back to where the view opened',
                  'not in the first-person view at the milestones')
    res.check('recentre', len(c) == 1 and 'first-person look re-centred' in c[0][1] and not ls,
              'first person: R3 re-centres the look, the game sees no L', f'{c}; L presses {ls}')


# Spot hints (v0.7.8): the Subtle heartbeat must work as hot/cold.
# ILLBLEED_SPOT_HINTS_LOG columns: vblank x z state why... dist level bpm left
# right spots entries cluster tri phase.
def read_hints(path):
    rows = []
    if not os.path.exists(path):
        return rows
    with open(path) as f:
        for ln in f:
            if ln.startswith('#'):
                continue
            p = ln.split()
            if len(p) < 15:
                continue
            t = p[-10:]
            rows.append({'v': int(p[0]), 'why': ' '.join(p[4:-10]), 'd': float(t[0]), 'lv': float(t[1]),
                         'bpm': float(t[2]), 'left': int(t[3]), 'tri': int(t[8]), 'ph': int(t[9])})
    return rows


# (a) Attraction 1's mud cluster (5 unmarked spots in a strip about 75 x 26
# units), from a player's state there (--hints-state: the v0.7.7 playtest's
# after_mud_trap; game data, never in the repository; without it a WARN).
# v0.7.7 beat at 103-109 bpm the whole way through.  Standing on spots and in
# the gaps between them: within 10 units >= 110 bpm and >= 0.9 of the peak, 20+
# units from every spot <= 75 bpm and <= 0.5; no step between vblanks over 6
# bpm or 0.06; the cluster's third pulse beside two spots, not beside one; the
# strength 0 setting silent.
# (b) From the gate state: walk onto the trap spot obj 9 until it fires: the
# motors are silent from the game's rumble through its mute, then the beat
# fades back in (first lub 12+ vblanks in, the level at least doubling).
HINT_ROUTE = ('wait 30\nlog at35\nwalk-to 200.6 -659 2 400 push\n+0 - 1\nwait 150\n'
              'log gapB\nwalk-to 182 -664 3 400 push\n+0 - 1\nwait 150\n'
              'log at36-22\nwalk-to 164.5 -666 2 400 push\n+0 - 1\nwait 150\n'
              'log walk east\nwalk-to 237.5 -666 2 800 speed=0.4 push\n+0 - 1\nwait 150\n'
              'log out east\nwalk-to 330 -664 6 800 push\n+0 - 1\nwait 120\nlog done\nexit\n')


MZ_LIT = 0x8C075148
MZ_GAME = 0x3F19999A


def stage_mapzoom(exe, tmp, res, astate):
    s = os.path.join(tmp, 'mapzoom_zoomed.ilbstate')
    lit_zoomed = f'wait-mem32 0x{MZ_LIT:08X} != 0x{MZ_GAME:08X} 5\n'
    lit_game = f'wait-mem32 0x{MZ_LIT:08X} == 0x{MZ_GAME:08X} 300\n'
    text = ('+10 - 1\nlog open\n+0 Y 6\nwait-mem32 0x8C1A41EC == 6 300\n+0 - 60\nlog map\n'
            '+0 R 45\n+0 - 10\nlog zoomed in\n' + lit_zoomed + '+0 - 1\n'
            f'savestate {s}\n+0 - 10\n'
            '+0 L 120\n+0 - 10\nlog detent\n+0 L 90\n+0 - 10\nlog zoomed out\n'
            '+0 - 3 wheel=1\n+0 - 10\nlog wheel\n'
            '+0 Y 6\nwait-mem32 0x8C1A41EC != 6 300\n+0 - 5\nlog closed\n' + lit_game + '+0 - 1\n'
            f'loadstate {s}\n+0 - 30\nlog loaded\n' + lit_zoomed + '+0 - 1\n'
            '+0 Y 6\nwait-mem32 0x8C1A41EC != 6 300\n+0 - 5\n' + lit_game + '+0 - 1\nlog done\n+0 - 1\nexit\n')
    need = ['open', 'map', 'zoomed in', 'detent', 'zoomed out', 'wheel', 'closed', 'loaded', 'done']
    r = run_game(exe, tmp, 'mapzoom', text, {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_MAP_ZOOM': '1'}, 400)
    common(res, 'mapzoom', r, need)
    zooms = [float(z) for z in re.findall(r'\[mapzoom\] vblank \d+: zoom ([0-9.]+)', r['log'])]
    loads = [float(z) for z in re.findall(r'\[mapzoom\] state load: zoom ([0-9.]+)', r['log'])]
    res.check('mapzoom', zooms[:4] == [2.0, 1.0, 0.25, 0.5],
              'R 45 vblanks: 2x; L stops at 1x, then 0.25x; 3 wheel notches up: 0.5x', f'zooms {zooms}')
    res.check('mapzoom', loads == [2.0], 'the state saved zoomed loads with its zoom', f'{loads}')
    # off: the same presses, nothing written
    text = ('+10 - 1\nlog open\n+0 Y 6\nwait-mem32 0x8C1A41EC == 6 300\n+0 - 60\nlog map\n'
            '+0 R 45\n+0 - 10\n+0 L 90\n+0 - 3 wheel=1\n+0 - 10\nlog pressed\n'
            f'wait-mem32 0x{MZ_LIT:08X} == 0x{MZ_GAME:08X} 1\n+0 - 1\n'
            '+0 Y 6\nwait-mem32 0x8C1A41EC != 6 300\n+0 - 30\nlog done\n+0 - 1\nexit\n')
    r = run_game(exe, tmp, 'mapzoom_off', text, {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_MAP_ZOOM': '0'}, 300)
    common(res, 'mapzoom_off', r, ['open', 'map', 'pressed', 'done'])
    res.check('mapzoom_off', '[mapzoom]' not in r['log'], 'off: L, R and the wheel on the map change nothing',
              'the literal stayed 0.6' if '[mapzoom]' not in r['log'] else 'zoom lines logged')

# The mouse on the map (mapzoom.h mappan_poll, kbm.h kbm_pause_mouse): mouse=
# pans the map in the stick's direction (sens 40: 0.5 px a count) and the
# game's clamp holds it on the map; the D-pad wins over the mouse; the left /
# middle / side buttons do nothing; the right button closes the map at once
# (scrolled) and, held into play, is not first person; on VISITOR STATUS the
# left button does nothing and the right closes it.
MP_SX, MP_SY = 0x8C1AF5D8, 0x8C1AF5DC
MP_FADE = 0x8C1A520C
MAPPAN_SCRIPT = (
    # the map up and faded in (the fade is 1 for ~30 vblanks more as it opens: wait past that)
    '+10 - 1\nlog open\n+0 Y 6\nwait-mem32 0x8C1A41EC == 6 300\nwait 40\n'
    f'wait-memf 0x{MP_FADE:08X} >= 1 300\nlog map\n'
    f'wait-memf 0x{MP_SX:08X} == 0 1\n'
    '+0 - 30 mouse=6,0\nwait 10\nlog panned right\n'
    f'wait-memf 0x{MP_SX:08X} < -1 1\n'
    '+0 - 20 mouse=0,-4\nwait 10\nlog panned up\n'
    f'wait-memf 0x{MP_SY:08X} > 1 1\n'
    '+0 - 60 mouse=-40,40\nwait 10\nlog panned far\n'
    '+0 - 30 mouse=40,-40\nwait 10\nlog panned back\n'
    '+0 LEFT 20 mouse=8,0\nwait 10\nlog pad wins\n'
    '+0 - 5 keys=Mouse1+Mouse3+Mouse4\nwait 30\nwait-mem32 0x8C1A41EC == 6 1\nlog other buttons nothing\n'
    # one press held through the close and 100+ vblanks of play: first person (camera
    # mode 0x8C1A397A = 4) would stay on after the release
    '+0 - 160 keys=Mouse2\nwait-mem32 0x8C1A41EC != 6 60\nlog right closed\n'
    'wait-mem32 0x8C1A41E8 != 3 120\nlog in play\nwait 100\nwait-mem8 0x8C1A397A != 4 1\nlog no first person\nwait 60\n'
    '+0 START 6\nwait-mem32 0x8C1A41E8 == 3 300\nwait 150\nlog status\n'
    '+0 - 5 keys=Mouse1\nwait 30\nwait-mem32 0x8C1A41E8 == 3 1\nlog status left nothing\n'
    '+0 - 4 keys=Mouse2\nwait-mem32 0x8C1A41E8 != 3 300\nlog status closed\nwait 10\nlog done\nexit\n')
MAPPAN_NEED = ['open', 'map', 'panned right', 'panned up', 'panned far', 'panned back', 'pad wins',
               'other buttons nothing', 'right closed', 'in play', 'no first person', 'status', 'status left nothing',
               'status closed', 'done']


def mappan_checks(res, stage, r):
    """the [mappan] lines of a MAPPAN_SCRIPT run"""
    pans = [(float(x), float(y)) for x, y in re.findall(r'\[mappan\] vblank \d+: scroll (-?[0-9.]+) (-?[0-9.]+)', r['log'])]
    ok = len(pans) >= 4
    res.check(stage, ok and abs(pans[0][0] + 90) < 0.5 and abs(pans[0][1]) < 0.5,
              'mouse=6,0 x 30 vblanks: the view 90 px right (scroll x -90)', f'{pans[:1]}')
    res.check(stage, ok and abs(pans[1][1] - 40) < 0.5 and abs(pans[1][0] - pans[0][0]) < 0.5,
              'mouse=0,-4 x 20: the view 40 px up (scroll y +40)', f'{pans[1:2]}')
    far = pans[2] if ok else (0, 0)
    res.check(stage, ok and far[0] < 1200 - 90 - 1 and far[1] > 40 - 1200 + 1,
              'mouse=-40,40 x 60 (1200 px): the game clamps the scroll to the map', f'{far}')
    res.check(stage, ok and pans[3][0] < far[0] - 100 and pans[3][1] > far[1] + 100,
              'the clamped pan comes straight back (no saved-up overshoot)', f'{pans[2:4]}')
    # 20 vblanks of the game's 4 px; the mouse alone would have taken it 80 px the other
    # way (one vblank of it may land: the pad and the mouse are read a poll apart)
    pad = pans[4] if len(pans) > 4 else pans[3] if ok else (0, 0)
    res.check(stage, ok and pad[0] - pans[3][0] >= 68 and abs(pad[1] - pans[3][1]) < 0.5,
              'D-pad left with mouse=8,0: the pad wins (the view moves left)', f'{pans[3:5]}')
    res.check(stage, '[mapzoom] vblank' not in r['log'], 'the mouse buttons on the map do not zoom (Mouse2 is no longer R)',
              'no zoom lines' if '[mapzoom] vblank' not in r['log'] else 'zoomed')
    res.check(stage, len(re.findall(r'\[mappan\] vblank \d+: right button: back', r['log'])) == 1,
              'the right button: one Back on the map (VISITOR STATUS is not the map)', '')


def stage_mappan(exe, tmp, res, astate):
    r = run_game(exe, tmp, 'mappan', MAPPAN_SCRIPT, {'ILLBLEED_LOADSTATE': astate, 'ILLBLEED_MAP_ZOOM': '1'}, 400)
    common(res, 'mappan', r, MAPPAN_NEED)
    mappan_checks(res, 'mappan', r)


def stage_hints(exe, tmp, res, astate, hstate):
    env = {'ILLBLEED_SPOT_HINTS': 'subtle', 'ILLBLEED_RUN_FULL_TILT': '1', 'ILLBLEED_SPOT_HINTS_LIST': '1'}
    if not hstate or not os.path.exists(hstate):
        res.warn('hints', 'mud-cluster contrast not checked: no state (--hints-state <attraction 1 mud .ilbstate>)')
    else:
        log = os.path.join(tmp, 'hints', 'hints.txt')
        os.makedirs(os.path.dirname(log), exist_ok=True)
        r = run_game(exe, tmp, 'hints', HINT_ROUTE, dict(env, ILLBLEED_LOADSTATE=hstate, ILLBLEED_SPOT_HINTS_LOG=log), 300)
        common(res, 'hints', r, ['at35', 'gapB', 'at36-22', 'walk east', 'out east', 'done'])
        beat = [row for row in read_hints(log) if row['why'] == 'beat']
        near = [row for row in beat if row['d'] <= 10.0]
        far = [row for row in beat if row['d'] >= 20.0]
        res.check('hints', len(near) >= 60 and all(row['bpm'] >= 110 and row['lv'] >= 0.9 for row in near),
                  'mud cluster: within 10 units of a spot >= 110 bpm, >= 0.9 of the peak',
                  f"{len(near)} vblanks, bpm {min((r_['bpm'] for r_ in near), default=0):.0f}-"
                  f"{max((r_['bpm'] for r_ in near), default=0):.0f}, level >= {min((r_['lv'] for r_ in near), default=0):.2f}")
        res.check('hints', len(far) >= 120 and all(row['bpm'] <= 75 and row['lv'] <= 0.5 for row in far),
                  'mud cluster: 20+ units from every spot <= 75 bpm, <= 0.5 of the peak',
                  f"{len(far)} vblanks, bpm {min((r_['bpm'] for r_ in far), default=0):.0f}-"
                  f"{max((r_['bpm'] for r_ in far), default=0):.0f}, level <= {max((r_['lv'] for r_ in far), default=0):.2f}")
        steps = [(b['v'], abs(b['bpm'] - a['bpm']), abs(b['lv'] - a['lv'])) for a, b in zip(beat, beat[1:])
                 if b['v'] == a['v'] + 1]
        big = [s for s in steps if s[1] > 6 or s[2] > 0.06]
        res.check('hints', bool(steps) and not big, 'mud cluster: smooth (no vblank step over 6 bpm or 0.06 of the peak)',
                  f'{len(big)} step(s), first {big[:3]}' if big else
                  f'max {max(s[1] for s in steps):.0f} bpm, {max(s[2] for s in steps):.3f}' if steps else 'no rows')
        lubs = [row for row in beat if row['ph'] == 0]
        tri = [row for row in lubs if row['tri']]
        single = [row for row in lubs if not row['tri'] and row['d'] <= 10.0]
        res.check('hints', bool(tri) and all(row['d'] < 23.0 for row in tri) and bool(single),
                  'mud cluster: third pulse beside two spots, plain lub-dub beside one',
                  f'{len(tri)} lub-dub-dub beats (nearest {min((r_["d"] for r_ in tri), default=0):.1f}-'
                  f'{max((r_["d"] for r_ in tri), default=0):.1f}), {len(single)} plain beats within 10')
        log0 = os.path.join(tmp, 'hints0', 'hints.txt')
        os.makedirs(os.path.dirname(log0), exist_ok=True)
        r0 = run_game(exe, tmp, 'hints0', 'wait 30\nwalk-to 200.6 -659 2 400 push\n+0 - 1\nwait 120\nlog done\nexit\n',
                      dict(env, ILLBLEED_LOADSTATE=hstate, ILLBLEED_SPOT_HINTS_LOG=log0, ILLBLEED_TRAP_STRENGTH='0'), 300)
        common(res, 'hints0', r0, ['done'])
        b0 = [row for row in read_hints(log0) if row['why'] == 'beat']
        res.check('hints0', bool(b0) and all(row['left'] == 0 for row in b0), 'strength 0: silent beside a spot',
                  f"{len(b0)} beat vblanks, max motor {max((r_['left'] for r_ in b0), default=0)}")
    if not astate or not os.path.exists(astate):
        return
    log = os.path.join(tmp, 'hints_trap', 'hints.txt')
    os.makedirs(os.path.dirname(log), exist_ok=True)
    text = ('+10 - 1\nwalk-to 258.5 -458 3 600 push\n+0 - 1\nwait 60\nlog approach\n'
            'walk-to 258.5 -494 1 400 speed=0.3 push\n+0 - 1\nwait 600\nlog done\nexit\n')
    r = run_game(exe, tmp, 'hints_trap', text, dict(env, ILLBLEED_LOADSTATE=astate, ILLBLEED_SPOT_HINTS_LOG=log,
                                                    ILLBLEED_RUMBLE_LOG='1'), 300)
    ms = common(res, 'hints_trap', r, ['approach', 'done'])
    rows = read_hints(log)
    m = re.search(r'\[rumble\] vblank (\d+): level [1-7]', r['log'])
    if not res.check('hints_trap', bool(m) and bool(rows), "the trap fires (the game's rumble starts)"):
        return
    t0 = int(m.group(1))
    before = [row for row in rows if row['v'] < t0 and row['why'] == 'beat']
    after = [row for row in rows if row['v'] >= t0]
    back = next((k for k, row in enumerate(after) if row['why'] == 'beat'), None)
    quiet = after[:back] if back is not None else after
    res.check('hints_trap', bool(before) and bool(quiet) and all(row['left'] == 0 for row in quiet) and
              any(row['why'] == 'game rumble' for row in quiet) and len(quiet) >= 75,
              "the heartbeat yields to the game's rumble (silent through it and the 75-vblank mute)",
              f'beat before: {bool(before)}, silent {len(quiet)} vblanks ({sorted({row["why"] for row in quiet})})')
    if back is None or len(after) < back + 31:
        res.check('hints_trap', False, 'the heartbeat comes back after the mute', 'no beat after the trap')
        return
    seg = after[back:back + 31]
    first = next((k for k, row in enumerate(seg) if row['left'] > 0), None)
    lv12, lv30 = seg[12]['lv'], seg[30]['lv']
    res.check('hints_trap', first is not None and first >= 12 and lv12 > 0 and lv30 >= 2 * lv12,
              'after the mute the beat fades back in (first lub 12+ vblanks in, level doubling by 0.5 s)',
              f'first motor at +{first}, level {seg[0]["lv"]:.2f} -> {lv12:.2f} (+12) -> {lv30:.2f} (+30)')


# One-hit kills (bosses only): the Queen Worm fight (attraction 2, HC00A),
# from a player's state given with --boss-state (game data: never in the
# repository; without it the stage is a WARN).  The boss object is at the
# pointer in 0x8C1A48D8 (0x8CD25448 in the v0.7.4 playtest's worm saves), its
# s16 HP at +0x30; 0x8C1A41A0 is the ENEMY bar's per-frame copy (-1: no boss).
# A poke stands in for a hit (no scripted attack has connected yet).  Cheat
# on: a rise (a phase or HP reset) and a state load back to a lower HP must not
# fire; the poked "hit" must set the HP to 0 once and the game's own defeat
# must start (the bar becomes -1).  Cheat off: the poked HP stays, no defeat.
BOSS_PTR, BOSS_OBJ_WORM = 0x8C1A48D8, 0x8CD25448
BOSS_HP_ADDR = BOSS_OBJ_WORM + 0x30
BOSS_RAISE, BOSS_HIT = 600, 100


def stage_boss(exe, tmp, res, bstate):
    if not bstate or not os.path.exists(bstate):
        res.warn('boss', 'one-hit kills not checked: no boss state (--boss-state <Queen Worm .ilbstate>)')
        return
    s = os.path.join(tmp, 'boss', 'before.ilbstate')
    os.makedirs(os.path.dirname(s), exist_ok=True)
    text = ('+10 - 1\nwait 30\nlog saved\n' f'savestate {s}\n+10 - 1\nwait 30\n'
            f'log raise\npoke16 {BOSS_HP_ADDR:#x} {BOSS_RAISE}\nwait 60\n'
            f'log reload\nloadstate {s}\n+10 - 1\nwait 60\n'
            f'log hit\npoke16 {BOSS_HP_ADDR:#x} {BOSS_HIT}\nwait 600\nlog done\nexit\n')
    watch = f'{BOSS_HP_ADDR:X}:2,{BOSS_PTR:X},8C1A41A0,8C1A41A4'
    for on in (1, 0):
        name = 'boss_on' if on else 'boss_off'
        r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': bstate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': str(on),
                                             'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_STATUS_WATCH': watch}, 300)
        need = ['saved', 'raise', 'reload', 'hit', 'done']
        ms = common(res, name, r, need)
        if any(m not in ms for m in need):
            continue
        st = r['status']
        first = st[0] if st else {}
        h0 = int(first.get('w0', '0'), 16)
        ptr = int(first.get('w1', '0'), 16)
        mx = int(first.get('w3', '0'), 16)
        if not res.check(name, ptr == BOSS_OBJ_WORM and mx == 641 and BOSS_HIT < h0 < BOSS_RAISE,
                         'the state is the Queen Worm fight (object, maximum 641, HP between the pokes)',
                         f'object {ptr:#x}, max {mx}, HP {h0}'):
            continue
        log = r['log']
        fires = [(m.start(), m.group(1), m.group(2)) for m in
                 re.finditer(r'\[cheats\] one-hit kill: boss HP (-?\d+) -> (-?\d+)', log)]
        mh = re.search(r'\[input\] vblank \d+: hit\n', log)
        hit_at = mh.start() if mh else len(log)
        early = [f for f in fires if f[0] < hit_at]
        res.check(name, not early, 'no kill on the rise (phase reset) or the state load back to a lower HP',
                  '; '.join(f'{a} -> {b}' for _, a, b in early))
        tail = st[-30:]
        bar = [int(row['w2'], 16) for row in tail]
        hp = [int(row['w0'], 16) for row in tail]
        if on:
            late = [f for f in fires if f[0] >= hit_at]
            res.check(name, len(late) == 1 and late[0][1:] == (str(h0), str(BOSS_HIT)),
                      f'the poked hit ({h0} -> {BOSS_HIT}) sets the HP to 0, once',
                      '; '.join(f'{a} -> {b}' for _, a, b in late) or 'no kill')
            res.check(name, bool(bar) and all(b == 0xFFFFFFFF for b in bar),
                      "the game's own defeat starts (ENEMY bar -1 by the end)", f'bar {sorted(set(bar))}, HP {sorted(set(hp))}')
        else:
            res.check(name, not fires, 'cheat off: no kill', f'{len(fires)} line(s)')
            res.check(name, bool(hp) and all(v == BOSS_HIT for v in hp) and all(b == BOSS_HIT for b in bar),
                      f'cheat off: the poked HP stays {BOSS_HIT}, no defeat', f'HP {sorted(set(hp))}, bar {sorted(set(bar))}')


# The context binding (v0.7.15; key_context, Mouse1 by default): A while
# exploring, Y in a fight (the game mode word 0x8C1A41C4 == 5 with the event
# lock 0x8C1A41E8 == 0).  Exploring (attraction 1's state, mode 0): Mouse1 is
# A, the player never reaches player state 3; Space (X: jump / attack, F up to
# v0.7.31) does, so an X would show.  In a fight (the Queen Worm state, mode
# 5): Mouse1 attacks (Y; player state 3 is X's jump).
CTX_WATCH = '8C1A41C4,8C1A41E8'


def ctx_run(exe, tmp, res, name, state, key, before=20):
    text = f'+10 - 1\nwait {before}\nlog press\n+0 - 8 keys={key}\n+0 - 1\nwait 60\nlog done\nexit\n'
    r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': state, 'ILLBLEED_CHEAT_INVINCIBLE': '1',
                                         'ILLBLEED_STATUS_WATCH': CTX_WATCH}, 300)
    ms = common(res, name, r, ['press', 'done'])
    p, e = ms.get('press'), ms.get('done')
    if p is None or e is None:
        return None, None, r
    st = r['status']
    rows = [row for row in st if p <= int(row['v']) <= e]
    mode = sorted({(row['w0'], row['w1']) for row in rows if p <= int(row['v']) <= p + 2})
    return mode, sorted({row['pst'] for row in rows}), r


def stage_context(exe, tmp, res, astate, bstate):
    if astate and os.path.exists(astate):
        mode, pst, r = ctx_run(exe, tmp, res, 'context_explore', astate, 'Mouse1')
        if mode is not None:
            res.check('context', mode == [('0', '0')], 'attraction 1: exploring (mode 0, no event lock)', f'mode, lock {mode}')
            res.check('context', '[kbm] context: action (A)' in r['log'] and '3' not in pst,
                      'Mouse1 exploring: the action button (A), no swing', f'player states {pst}')
        mode, pst, r = ctx_run(exe, tmp, res, 'context_attack', astate, 'Space')
        if mode is not None:
            res.check('context', '3' in pst and '[kbm] context:' not in r['log'], 'Space exploring: X (jump), player state 3',
                      f'player states {pst}')
    if not bstate or not os.path.exists(bstate):
        res.warn('context', 'Mouse1 in a fight not checked: no boss state (--boss-state <Queen Worm .ilbstate>)')
        return
    # the state starts with the player thrown (state 14) until ~vblank 581132
    mode, pst, r = ctx_run(exe, tmp, res, 'context_fight', bstate, 'Mouse1', 160)
    if mode is not None:
        res.check('context', mode == [('5', '0')], 'the Queen Worm state: a fight (mode 5, no event lock)', f'mode, lock {mode}')
        res.check('context', '[kbm] context: attack (Y, in a fight)' in r['log'],
                  'Mouse1 in a fight: attack (Y)', f'player states {pst}')


# The ENEMY bar's pointer also shows regular enemies; an infinite one (HB02B,
# the v0.7.4 playtest's qs_214953: object 0x8CD25048, id 15) has maximum and
# HP -1.  With the cheat on, a poked "drop" of its HP (-1 -> -2) must do
# nothing: no kill, the HP never 0.
INF_OBJ = 0x8CD25048


def stage_boss_infinite(exe, tmp, res, istate):
    if not istate or not os.path.exists(istate):
        res.warn('boss_inf', 'infinite enemy not checked: no state (--infinite-state <HB02B .ilbstate>)')
        return
    text = f'+10 - 1\nwait 30\nlog drop\npoke16 {INF_OBJ + 0x30:#x} 0xFFFE\nwait 120\nlog done\nexit\n'
    watch = f'{INF_OBJ + 0x30:X}:2,{INF_OBJ + 0x32:X}:2,{BOSS_PTR:X}'
    r = run_game(exe, tmp, 'boss_inf', text, {'ILLBLEED_LOADSTATE': istate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': '1',
                                               'ILLBLEED_STATUS_WATCH': watch}, 300)
    ms = common(res, 'boss_inf', r, ['drop', 'done'])
    st = r['status']
    if not st or 'drop' not in ms:
        return
    ok = int(st[0]['w2'], 16) == INF_OBJ and st[0]['w1'] == 'FFFF'
    if not res.check('boss_inf', ok, 'the state shows the infinite enemy (object, maximum -1)',
                     f"object {st[0]['w2']}, max {st[0]['w1']}"):
        return
    fires = re.findall(r'\[cheats\] one-hit kill', r['log'])
    hp = {row['w0'] for row in st}
    res.check('boss_inf', not fires and '0' not in hp, 'cheat on, infinite enemy: a drop does nothing (no kill, HP never 0)',
              f'{len(fires)} kill(s), HP {sorted(hp)}')


# Regular enemies (experimental): from a player's attraction 2 state (the
# v0.7.4 playtest's qs_223338, --enemy-state) walk to the three id-3 enemies
# near (966, -1000) (they spawn on the way: objects 0x8CD24848/A48/C48) and
# swing X at them (invincibility on).  Cheat on: each is armed at HP 1 and the
# first hit that lands kills it (HP 0, it stops moving: the game's own
# death, the same as a kill with the cheat off).  Cheat off: no cheat writes,
# the first hit leaves HP above 0.
EN_OBJS = (0x8CD24848, 0x8CD24A48, 0x8CD24C48)


def _f32(h):
    return struct.unpack('<f', struct.pack('<I', int(h, 16)))[0]


def stage_enemy(exe, tmp, res, estate):
    if not estate or not os.path.exists(estate):
        res.warn('enemy', 'regular-enemy one-hit kills not checked: no state (--enemy-state <attraction 2 .ilbstate>)')
        return
    text = ('+10 - 1\nwalk-to 770 -923 4 4000 push\n+0 - 1\nwalk-to 930 -990 4 2000 push\n+0 - 1\nlog arrived\nwait 200\n'
            'log attack\n' + 'walk-to 962 -972 5 90 push\n+0 - 1\n+0 X 4\nwait 70\n' * 20 + 'log idle\nwait 600\nlog done\nexit\n')
    watch = ','.join(f'{o + 0x30:X}:2,{o:X}' for o in EN_OBJS)
    for on in (1, 0):
        name = 'enemy_on' if on else 'enemy_off'
        r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': estate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': str(on),
                                             'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_STATUS_WATCH': watch}, 300)
        need = ['arrived', 'attack', 'idle', 'done']
        ms = common(res, name, r, need)
        if any(m not in ms for m in need):
            continue
        st = [row for row in r['status'] if int(row['v']) >= ms['attack']]
        armed = {int(m.group(1), 16) for m in re.finditer(r'\[cheats\] one-hit kills: enemy ([0-9A-F]{8}) HP \d+ -> 1 \(armed', r['log'])}
        writes = re.findall(r'\[cheats\] one-hit kill', r['log'])
        hps = {o: [int(row[f'w{2 * k}'], 16) for row in st] for k, o in enumerate(EN_OBJS)}
        first_drop = {}
        for o, seq in hps.items():
            top = seq[0] if seq else 0
            nxt = next((v for v in seq if v < top), None)
            first_drop[o] = (top, nxt)
        if on:
            res.check(name, armed == set(EN_OBJS), 'the three id-3 enemies are armed at HP 1',
                      ', '.join(f'{o:08X}' for o in sorted(armed)) or 'none')
            killed = []
            for k, o in enumerate(EN_OBJS):
                if first_drop[o] == (1, 0):
                    i0 = next(i for i, row in enumerate(st) if int(row[f'w{2 * k}'], 16) == 0)
                    xs = {round(_f32(row[f'w{2 * k + 1}']), 1) for row in st[i0 + 60:]}
                    if len(xs) == 1:
                        killed.append(o)
            res.check(name, bool(killed), 'a single hit kills an armed enemy (HP 1 -> 0, then it stops moving)',
                      ', '.join(f'{o:08X}' for o in killed) or f'first drops {first_drop}')
        else:
            res.check(name, not writes, 'cheat off: no cheat writes', f'{len(writes)} line(s)')
            hit = [o for o in EN_OBJS if first_drop[o][1] is not None]
            res.check(name, bool(hit) and all(first_drop[o][1] > 0 for o in hit),
                      'cheat off: hits land and the first one leaves HP above 0',
                      ', '.join(f'{o:08X} {first_drop[o][0]} -> {first_drop[o][1]}' for o in hit) or 'no hit landed')


# The attraction 3 puppet (v0.7.15 playtest, quicksave at vblank 777201,
# --puppet-state): enemy id 11 spawns in object 0x8CD25848 near (116, -55)
# with a random maximum (50-53).  Walk up to it (walk-to @object), wait 28
# vblanks and swing Y until its HP is 0, then stop pressing: from this state
# that first hit lands in the armoured frames of its attack (bit 3 of +0x24;
# cheats.c), where v0.7.15 left it at HP 0 and alive.  Cheat on: armed at HP 1
# at spawn, the first damaging hit takes it 1 -> 0 and the game's own death
# follows (+0x1A = 2 about 210 vblanks later, with no further hit).  Cheat
# off: no writes, the first hit leaves HP above 0.
PUPPET = 0x8CD25848


def stage_puppet(exe, tmp, res, pstate):
    if not pstate or not os.path.exists(pstate):
        res.warn('puppet', 'attraction 3 puppet one-hit kill not checked: no state '
                 '(--puppet-state, testdata/enemy_puppet_attraction3.ilbstate)')
        return
    text = ('10 - 1\nwalk-to 110 -55 6 2400 push\n+0 - 1\nlog arrived\n'
            f'walk-to @0x{PUPPET:08X} 3 400 push\n+0 - 1\nlog attack\nwait 28\n'
            f'wait-mem16 0x{PUPPET + 0x30:08X} == 0 3000 press=Y every=40\nlog lethal\n'
            'wait 600\nlog done\nexit\n')
    watch = f'{PUPPET + 0x30:X}:2,{PUPPET + 0x18:X}'
    for on in (1, 0):
        name = 'puppet_on' if on else 'puppet_off'
        r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': pstate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': str(on),
                                             'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_STATUS_WATCH': watch}, 300)
        need = ['arrived', 'attack', 'lethal', 'done']
        ms = common(res, name, r, need)
        if any(m not in ms for m in need):
            continue
        st = [row for row in r['status'] if int(row['v']) >= ms['attack']]
        hp = [int(row['w0'], 16) for row in st]
        drops = [(a, b) for a, b in zip(hp, hp[1:]) if b < a]
        dead = next((int(row['v']) for row in st if (int(row['w1'], 16) >> 16) & 0xFF == 2), None)
        writes = re.findall(r'\[cheats\] one-hit kills?: ', r['log'])
        if on:
            armed = re.findall(rf'\[cheats\] one-hit kills: enemy {PUPPET:08X} HP (\d+) -> 1 \(armed', r['log'])
            res.check(name, len(armed) == 1, 'the puppet is armed at HP 1 once', f'{len(armed)} time(s)')
            res.check(name, drops[:1] == [(1, 0)], 'the first hit that lands takes it from 1 to 0',
                      f'HP drops {drops[:3]}')
            res.check(name, dead is not None and dead - ms['lethal'] <= 400, "the game's own death follows (+0x1A = 2)",
                      f'+{dead - ms["lethal"]} vblanks' if dead else 'still alive')
            res.check(name, len(writes) == len(armed), 'no other cheat writes (no re-arm)', f'{len(writes)} line(s)')
        else:
            res.check(name, not writes, 'cheat off: no cheat writes', f'{len(writes)} line(s)')
            res.check(name, bool(drops) and drops[0][1] > 0, 'cheat off: the first hit leaves HP above 0',
                      f'HP drops {drops[:3]}')


# The attraction 4 doll (v0.7.19 playtest, quick save qs_1845_17 at vblank
# 1139127, --doll-state): the player's own inputs through the door (the
# first 100 vblanks of the bug report's input), then the doll ambushes in
# object 0x8CD25848 (max 196 in the owner's run, 186 with ILLBLEED_RTC).  Its on-hit handler 0x8C0169A4
# only wakes it on its first hit (+0xA1 0 -> 1) whatever the HP, so v0.7.19
# left an armed doll at HP 0 and alive until a later hit (cheats.c).  Walk up
# to it and swing Y until +0xA1 is set (the first hit that does damage), then
# stop pressing.  Cheat on: armed at HP 1 once, that hit takes it 1 -> 0 and
# the game's own death follows (+0x1A = 2, about 260 vblanks).  Cheat off: no
# writes, the first hit leaves HP above 0 and the doll alive (with the gate's
# fixed clock it rolls max 186 and its first three hits land in armoured
# frames, which do damage but do not wake it).
DOLL = 0x8CD25848
DOLL_DOOR = ('44 - 1 y=-0.0859\n45 - 1 x=-0.0078 y=-0.2188\n46 - 1 x=-0.0078 y=-0.3281\n'
             '47 - 1 x=-0.0078 y=-0.3359\n48 - 1 x=-0.0078 y=-0.2500\n49 - 1 y=-0.0781\n53 A 7\n'
             '85 - 1 x=-0.1094 y=-0.0469\n86 - 1 x=-0.4922 y=-0.2422\n87 - 1 x=-0.8125 y=-0.4219\n'
             '88 - 1 x=-0.8750 y=-0.4688\n89 - 1 x=-0.8984 y=-0.4219\n90 - 1 x=-0.9375 y=-0.3438\n99 A 6\n')


def stage_doll(exe, tmp, res, dstate):
    if not dstate or not os.path.exists(dstate):
        res.warn('doll', 'attraction 4 doll one-hit kill not checked: no state '
                 '(--doll-state, testdata/enemy_doll_attraction4.ilbstate)')
        return
    text = (DOLL_DOOR + f'wait-mem8 0x{DOLL + 0x1A:08X} == 1 2000\nlog spawn\n'
            f'walk-to @0x{DOLL:08X} 3 600 push\n+0 - 1\nlog attack\n'
            f'wait-mem8 0x{DOLL + 0xA1:08X} != 0 3000 press=Y every=40\nlog woken\n'
            'wait 600\nlog done\nexit\n')
    watch = f'{DOLL + 0x30:X}:2,{DOLL + 0x18:X}'
    for on in (1, 0):
        name = 'doll_on' if on else 'doll_off'
        r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': dstate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': str(on),
                                             'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_STATUS_WATCH': watch}, 300)
        need = ['spawn', 'attack', 'woken', 'done']
        ms = common(res, name, r, need)
        if any(m not in ms for m in need):
            continue
        st = [row for row in r['status'] if int(row['v']) >= ms['spawn']]
        hp = [int(row['w0'], 16) for row in st]
        drops = [(a, b) for a, b in zip(hp, hp[1:]) if b < a]
        dead = next((int(row['v']) for row in st if (int(row['w1'], 16) >> 16) & 0xFF == 2), None)
        writes = re.findall(r'\[cheats\] one-hit kills?: ', r['log'])
        if on:
            armed = re.findall(rf'\[cheats\] one-hit kills: enemy {DOLL:08X} HP (\d+) -> 1 \(armed', r['log'])
            woke = re.findall(rf'\[cheats\] one-hit kills: enemy {DOLL:08X} hit before it woke', r['log'])
            res.check(name, len(armed) == 1 and len(woke) == 1, 'the doll is armed at HP 1 once, its first hit kills',
                      f'armed {len(armed)}, woken {len(woke)} time(s)')
            res.check(name, drops[:1] == [(1, 0)], 'the first hit that lands takes it from 1 to 0', f'HP drops {drops[:3]}')
            res.check(name, dead is not None and dead - ms['woken'] <= 400, "the game's own death follows (+0x1A = 2)",
                      f'+{dead - ms["woken"]} vblanks' if dead else 'still alive')
            res.check(name, len(writes) == 2, 'no other cheat writes', f'{len(writes)} line(s)')
        else:
            res.check(name, not writes, 'cheat off: no cheat writes', f'{len(writes)} line(s)')
            # hits in its armoured frames do damage without waking it, so
            # there can be several before +0xA1 is set
            res.check(name, bool(drops) and drops[0][1] > 0 and dead is None,
                      'cheat off: the first hit leaves HP above 0, the doll lives on', f'HP drops {drops[:4]}, '
                      f'{"dead at " + str(dead) if dead else "alive"}')


# The attraction 6 boss, the Toy Hunter (v0.7.23 play-test, quick save at
# vblank 1726916 in HT12A, --rings-state): 8 ring objects 0x8CD25C48 ..
# 0x8CD26A48 (stride 0x200, maxima 22-23 with the fixed clock); the ENEMY bar's
# maximum is their sum (179) and its pointer names one ring, 0x8CD25C48.  The
# boss rule wants the object's maximum to equal the bar's, so v0.7.23 left
# that ring to normal damage (4 shots) while the other 7 were armed
# (cheats.c, cheats_boss_rule_owns).  Walk to HT12A's exit to HT13A
# (ENTEXIT record (1299.5, -832.1)), west down the corridor until the fight
# starts (the bar's maximum set), then shoot (R) until each ring's HP is 0.
# A ring at HP 0 keeps +0x1A = 1 until the boss's defeat sets all eight to 2.
RINGS = tuple(0x8CD25C48 + 0x200 * k for k in range(8))


def stage_rings(exe, tmp, res, rstate):
    if not rstate or not os.path.exists(rstate):
        res.warn('rings', 'attraction 6 Toy Hunter rings not checked: no state '
                 '(--rings-state, testdata/attraction6_boss.ilbstate)')
        return
    route = ('+10 - 1\nwalk-to 1299.5 -832.1 8 4000 push\n+0 - 1\n'
             'wait-mem32 0x8C1A3968 == 0x30D 1500 press=- every=30 x=-1\nwait 60\n'
             'walk-to 0 -271 10 1500 push\n+0 - 1\n'
             'wait-mem32 0x8C1A41A4 != 0xFFFFFFFF 3000\nlog fight\n')
    # cheat on: until every ring is at HP 0.  Off: 3000 vblanks of shots (a
    # full fight at 6 HP a shot outlasts the fight's own course)
    texts = {1: route + ''.join(f'wait-mem16 0x{o + 0x30:08X} == 0 30000 press=R every=10\n' for o in RINGS) +
             'log rings\nwait 900\nlog done\nexit\n',
             0: route + '+0 - 4 rt=255\nwait 6\n' * 300 + 'log rings\nwait 60\nlog done\nexit\n'}
    watch = ','.join([f'{o + 0x30:X}:2' for o in RINGS] + [f'{o + 0x18:X}' for o in RINGS])
    for on in (1, 0):
        name = 'rings_on' if on else 'rings_off'
        r = run_game(exe, tmp, name, texts[on], {'ILLBLEED_LOADSTATE': rstate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': str(on),
                                                  'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_STATUS_WATCH': watch}, 900)
        need = ['fight', 'rings', 'done']
        ms = common(res, name, r, need)
        if any(m not in ms for m in need):
            continue
        st = [row for row in r['status'] if int(row['v']) >= ms['fight']]
        hp = {o: [struct.unpack('<h', struct.pack('<H', int(row[f'w{k}'], 16)))[0] for row in st]
              for k, o in enumerate(RINGS)}
        first = {}
        for o, seq in hp.items():
            first[o] = next(((a, b) for a, b in zip(seq, seq[1:]) if b < a), None)
        dead = [int(row['v']) for row in st if all((int(row[f'w{8 + k}'], 16) >> 16) & 0xFF == 2 for k in range(8))]
        writes = re.findall(r'\[cheats\] one-hit kills?: ', r['log'])
        if on:
            armed = {int(m.group(1), 16) for m in
                     re.finditer(r'\[cheats\] one-hit kills: enemy ([0-9A-F]{8}) HP \d+ -> 1 \(armed', r['log'])}
            res.check(name, armed == set(RINGS), 'all 8 rings armed at HP 1 (the ENEMY bar\'s ring too)',
                      ', '.join(f'{o:08X}' for o in sorted(armed)) or 'none')
            res.check(name, all(first[o] == (1, 0) for o in RINGS), "each ring's first hit takes it from 1 to 0",
                      ', '.join(f'{o:08X} {first[o]}' for o in RINGS if first[o] != (1, 0)))
            res.check(name, bool(dead) and dead[0] - ms['rings'] <= 900, "the game's own defeat follows (+0x1A = 2)",
                      f'+{dead[0] - ms["rings"]} vblanks' if dead else 'still alive')
            res.check(name, len(writes) == 8, 'no other cheat writes', f'{len(writes)} line(s)')
        else:
            res.check(name, not writes, 'cheat off: no cheat writes', f'{len(writes)} line(s)')
            hit = [o for o in RINGS if first[o] is not None]
            res.check(name, bool(hit) and all(first[o][1] > 0 for o in hit),
                      'cheat off: shots land and each ring\'s first hit leaves HP above 0',
                      ', '.join(f'{o:08X} {first[o][0]} -> {first[o][1]}' for o in hit) or 'no hit landed')


# Max money (cheat_money, findings skill "Money"): from the owner's park state
# after attraction 4 (--shop-state, testdata/attraction4_cleared.ilbstate;
# money $391,320, stage 0x00010000 on the terrace) walk to Bloody Mary's drug
# store (HZ02A, stage 0x00010002; its door at (1903.5, -211.4)), up to the
# counter, "Do you want to buy items?" Yes, then HASSY (the first item:
# RECOVERY 0, count byte 0x8C1A3C88, price $350 at its definition 0x8C0B7FF8
# + 8) and "Do you want to buy it?" Yes.  The money is the s32 at 0x8C1A3964
# (every payment goes through sub_8C055D08, clamped to 0..99,999,999).
MONEY, MONEY_MAX = 0x8C1A3964, 99999999
HASSY_COUNT, HASSY_PRICE = 0x8C1A3C88, 0x8C0B7FF8 + 8
SHOP_ROUTE = ('+10 - 1\nwalk-to 1393 -121 4 600 push\nwalk-to 1605 -122 4 1200 push\n'
              'walk-to 1800 -122 4 1200 push\nwalk-to 1903.5 -150 4 1200 push\nwalk-to 1903.5 -211.4 4 1200 push\n'
              'wait-mem32 0x8C1A3968 == 0x10002 600\nlog in store\n+120 - 1\n+0 - 90 y=-1\n+10 A 4\n+40 LEFT 4\n'
              '+10 A 4\n+60 - 1\nlog shop\n+0 A 4\n+40 A 4\n+90 - 1\nlog bought\nexit\n')


def stage_shop(exe, tmp, res, sstate):
    if not sstate or not os.path.exists(sstate):
        res.warn('shop', 'max money not checked: no state (--shop-state, testdata/attraction4_cleared.ilbstate)')
        return
    watch = f'{MONEY:X},{HASSY_COUNT:X}:1,{HASSY_PRICE:X}'
    for on in (1, 0):
        name = 'shop_on' if on else 'shop_off'
        r = run_game(exe, tmp, name, SHOP_ROUTE, {'ILLBLEED_LOADSTATE': sstate, 'ILLBLEED_CHEAT_MONEY': str(on),
                                                  'ILLBLEED_STATUS_WATCH': watch}, 300)
        need = ['in store', 'shop', 'bought']
        ms = common(res, name, r, need)
        if any(m not in ms for m in need):
            continue
        st = r['status']
        rows = [(int(row['v']), int(row['w0'], 16), int(row['w1'], 16), int(row['w2'], 16)) for row in st]
        sign = lambda x: x - (1 << 32) if x >= 1 << 31 else x
        rows = [(v, sign(m), n, p) for v, m, n, p in rows]
        at_shop = [x for x in rows if x[0] <= ms['shop']]
        end = [x for x in rows if x[0] <= ms['bought']]
        if not res.check(name, bool(at_shop) and bool(end), 'money logged', f'{len(rows)} status rows'):
            continue
        m0, n0, price = at_shop[-1][1], at_shop[-1][2], at_shop[-1][3]
        m1, n1 = end[-1][1], end[-1][2]
        res.check(name, n1 == n0 + 1 and price == 350, 'HASSY bought (its count + 1, price $350)',
                  f'count {n0} -> {n1}, price {price}')
        if on:
            res.check(name, m0 == MONEY_MAX, 'cheat on: the money is at $99,999,999 at the counter', f'${m0:,}')
            res.check(name, m1 == MONEY_MAX, 'cheat on: after the purchase the money is still $99,999,999', f'${m1:,}')
            low = min(m for v, m, _, _ in rows if v >= ms['in store'])
            res.check(name, MONEY_MAX - price <= low <= MONEY_MAX, 'cheat on: never below the maximum less the price, '
                      'never above the maximum', f'lowest ${low:,}')
        else:
            first = rows[0][1]
            res.check(name, m0 == first == 391320, 'cheat off: the money untouched before the purchase ($391,320)',
                      f'${first:,} at the load, ${m0:,} at the counter')
            res.check(name, m1 == m0 - price, 'cheat off: the money drops by the price', f'${m0:,} -> ${m1:,}')


# v0.7.21 play-test: the right-stick camera did nothing in attraction 5's
# HM08A (stage 0x508), a straight corridor.  The player-free test required
# 0x8C1A4130 != 0, a word the area loader sub_8C03687E sets only from one
# optional kind of area resource, and HM08A has none.  From the owner's
# report state (Eriko at (172.9, -597.2) facing +z down the corridor): the
# right stick turns the camera; then a slow push forward becomes a run.
HM08A_STAGE = 0x508


def stage_hm08a(exe, tmp, res, state):
    if not state or not os.path.exists(state):
        res.warn('hm08a', 'free camera in HM08A not checked: no state (--hm08a-state, testdata/hm08a_freecam.ilbstate)')
        return
    # the right stick's schedule is in absolute vblanks: the state was saved
    # at vblank 1356964, so 'turn' is about 1356975; full right for 40 vblanks
    text = (f'wait-mem32 0x8C1A3968 == {HM08A_STAGE:#x} 600\n+10 - 1\nlog turn\n+60 - 1\nlog turned\n+60 - 1\n'
            'log walk\n+0 - 30 y=-0.4\n+0 - 150 y=-1\n+0 - 1\nlog done\n+0 - 10\nexit\n')
    env = {'ILLBLEED_LOADSTATE': state, 'ILLBLEED_FREECAM': '1', 'ILLBLEED_FREECAM_FOLLOW_DELAY': '0',
           'ILLBLEED_FREECAM_STICK': '1356980:1,0,40', 'ILLBLEED_RUN_FULL_TILT': '1',
           'ILLBLEED_STATUS_WATCH': '8C1A4130'}
    r = run_game(exe, tmp, 'hm08a', text, env, 300)
    need = ['turn', 'turned', 'walk', 'done']
    ms = common(res, 'hm08a', r, need)
    if any(m not in ms for m in need):
        return
    st = r['status']
    check_free_invariant(res, 'hm08a', st)
    play = [row for row in st if ms['turn'] <= int(row['v']) <= ms['done']]
    res.check('hm08a', bool(play) and all(row['area'] == 'HM08A' and row['w0'] == '0' for row in play),
              'HM08A, with 0x8C1A4130 = 0 (the word the old test needed)',
              f"areas {sorted({row['area'] for row in play})}, w0 {sorted({row['w0'] for row in play})}")
    res.check('hm08a', bool(play) and all(row['free'] == '1' for row in play), 'the player is free in HM08A',
              f"{sum(row['free'] == '1' for row in play)}/{len(play)} free, why off {sorted({row['fcwhy'] for row in play})}")
    turned = [row for row in st if ms['turned'] <= int(row['v']) < ms['walk']]
    yaw = min((float(row['fcyaw']) for row in turned), default=0.0)
    res.check('hm08a', bool(turned) and all(row['fc'] == '1' for row in turned) and yaw < -90.0,
              'the right stick turns the camera in HM08A', f'yaw offset {yaw:.1f} degrees')
    walk = [row for row in st if ms['walk'] <= int(row['v']) <= ms['done']]
    res.check('hm08a', '2' in {row['pst'] for row in walk}, 'always run: the slow push becomes a run in HM08A',
              f"player states {sorted({row['pst'] for row in walk})}")


# The bonus minigame (X + A on Options after a clear): game mode 7 (the s16
# 0x8C1A4FA8), program 0 (0x8C1AF6B4).  Its bird moves from the pad struct's
# `on` word (LEFT / RIGHT) only, so the stick and WASD did nothing there
# (v0.7.24 play-test); minigame_stick_dpad (minigame.c) adds the stick as
# 8-way D-pad bits there.  From the owner's report state (menu up, cursor on
# 1 PLAYER): A starts a game; the bird stands at x 224 and dies after ~170
# vblanks if left alone, so each push comes within that.  The bird's x is the
# float at 0x8CD8AE14 in a game started from this state (+4 a vblank held).
MG_BIRD_X = 0x8CD8AE14


def stage_minigame(exe, tmp, res, state):
    if not state or not os.path.exists(state):
        res.warn('minigame', 'the stick in the bonus minigame not checked: no state (--minigame-state, '
                 'testdata/minigame_menu.ilbstate)')
        return
    for on in (0, 1):
        name = f'minigame_{"on" if on else "off"}'
        d = os.path.join(tmp, name)
        os.makedirs(d, exist_ok=True)
        dumps = [os.path.join(d, f'd{i}.bin') for i in range(6)]
        text = ('wait-mem16 0x8C1A4FA8 == 7 600\nwait 20\nlog start\n+0 A 4\nwait 40\n'
                f'dump-ram {dumps[0]}\n+0 - 6 x=0.2\nwait 8\ndump-ram {dumps[1]}\n+0 - 6 x=-0.7 y=0.7\nwait 8\n'
                f'dump-ram {dumps[2]}\n+0 - 10 x=1\nwait 8\ndump-ram {dumps[3]}\n+0 - 6 keys=A\nwait 8\n'
                f'dump-ram {dumps[4]}\n+0 RIGHT 6\nwait 8\ndump-ram {dumps[5]}\n'
                'log done\nexit\n')
        r = run_game(exe, tmp, name, text, {'ILLBLEED_LOADSTATE': state, 'ILLBLEED_MINIGAME_STICK_DPAD': str(on)}, 300)
        ms = common(res, 'minigame', r, ['start', 'done'])
        if 'done' not in ms:
            continue
        xs = []
        for p in dumps:
            try:
                with open(p, 'rb') as f:
                    f.seek(MG_BIRD_X & 0xFFFFFF)
                    xs.append(struct.unpack('<f', f.read(4))[0])
            except (OSError, struct.error):
                xs.append(float('nan'))
        mv = [b - a for a, b in zip(xs, xs[1:])]
        det = 'x ' + ', '.join(f'{x:.0f}' for x in xs)
        res.check('minigame', xs[0] == 224.0 and mv[4] > 15, 'the bird stands at 224 and the D-pad moves it', det)
        res.check('minigame', mv[0] == 0, 'a push inside the dead zone (0.2) does not move the bird', det)
        if on:
            res.check('minigame', mv[1] < -15 and mv[2] > 30 and mv[3] < -15,
                      'option on: a diagonal (down-left), the stick (right) and WASD (A: left) move the bird', det)
            res.check('minigame', '[minigame] vblank' in r['log'], 'option on: the log says the minigame runs', '')
        else:
            res.check('minigame', mv[1:4] == [0, 0, 0], 'option off: the stick and WASD do not move the bird '
                      '(the game reads only the D-pad)', det)
            res.check('minigame', '[minigame]' not in r['log'], 'option off: nothing logged', '')


# The true ending (owner's v0.7.30 play-test, 2026-12-11), area HH00A.
# Close-up (--trueend-closeup-state, report 20261211-090730, saved at vblank
# 60465): Eriko's in-engine close-up before the final boss.  All 60 of her bone
# shadow volumes per render have both extruded rings behind the camera
# (near-clamped, no direction to rebuild them): until mv-unreachable-drop
# (findings graphics.md "Black slivers in the HH00A close-up") they were "left
# as they are" and drew black wedges at the left, bottom-left and right edges.
# No receiver on screen can be inside any of them, so the right picture is the
# one with no volumes at all: the close-up frames must equal, byte for byte,
# the same frames rendered with ILLBLEED_MODVOL=0.  A third run follows the cut
# into the fight (game mode 0x8C1A41C4 = 5, the ENEMY bar's maximum 162).
# Final boss (--trueend-boss-state, report 20261211-090922, vblank 62713, the
# pause menu up): the first phase (object 0x8CD24648, maximum 162) alive at HP
# 0 after v0.7.30's one-hit kill; its death test runs only in the game's
# damage path.  A state load resets the rule's baseline, so the script raises
# the HP to 100 (a poke: a rise only moves the baseline) and holds R (the gun
# aims itself) until a real hit; the rule sets 0, the boss stays alive at 0,
# and after BOSS_ZERO_FRAMES (30) safe points cheats.c sets HP 1; then R again:
# the hit takes it 1 -> 0 and the game's own death follows (+0x1A = 2); START
# skips the cutscene into the second phase (mode 5 again, another maximum).
# Every run: no interpreter fallback (the fight reached untranslated functions
# in v0.7.30, config/extra_functions.txt).
TE_CLOSEUP_FRAMES = 13   # vblanks dumped after the load: the close-up's renders and the frames that show them
TE_BOSS = 0x8CD24648
TE_BOSS_HP, TE_BOSS_STATE = TE_BOSS + 0x30, TE_BOSS + 0x1A
TE_MODE, TE_BAR_MAX = 0x8C1A41C4, 0x8C1A41A4


def stage_trueend(exe, tmp, res, cstate, bstate):
    if not cstate or not os.path.exists(cstate):
        res.warn('trueend', 'the true ending\'s close-up not checked: no state (--trueend-closeup-state, '
                 'testdata/trueend_eriko_closeup.ilbstate)')
    else:
        trueend_closeup(exe, tmp, res, cstate)
    if not bstate or not os.path.exists(bstate):
        res.warn('trueend', 'the final boss\'s one-hit kill not checked: no state (--trueend-boss-state, '
                 'testdata/trueend_final_boss.ilbstate)')
    else:
        trueend_boss(exe, tmp, res, bstate)


def trueend_closeup(exe, tmp, res, cstate):
    text = f'+1 - 1\nlog close-up\n+{TE_CLOSEUP_FRAMES - 2} - 1\nlog done\nexit\n'
    dirs = {}
    for name, extra in (('trueend_mv', {'ILLBLEED_MV_LOG': '40'}), ('trueend_nomv', {'ILLBLEED_MODVOL': '0'})):
        fdir = os.path.join(tmp, name, 'f')
        os.makedirs(fdir, exist_ok=True)
        env = {'ILLBLEED_LOADSTATE': cstate, 'ILLBLEED_SCALE': '1', 'ILLBLEED_DUMP_FRAMES': fdir,
               'ILLBLEED_DUMP_EVERY': '1', 'ILLBLEED_DUMP_HIGH': '1', 'ILLBLEED_STATUS_WATCH': f'{TE_MODE:X}'}
        env.update(extra)
        r = run_game(exe, tmp, name, text, env, 300)
        dirs[name] = (fdir, r, common(res, 'trueend', r, ['close-up', 'done']))
    fa, r, ms = dirs['trueend_mv']
    fb = dirs['trueend_nomv'][0]
    st = r['status']
    res.check('trueend', bool(st) and st[0]['area'] == 'HH00A', 'the close-up state is in HH00A',
              f"area {st[0]['area'] if st else '?'}")
    mv = [m for m in re.finditer(r'\[mv\] render \d+: .*? volumes (\d+)/(\d+), .*?near-clamped volumes so far: '
                                 r'cut (\d+), dropped \(no receiver in reach\) (\d+), left as they are (\d+)', r['log'])]
    close = sum(1 for m in mv if m.group(1) == '60')
    last = mv[-1] if mv else None
    res.check('trueend', close >= 2 and last is not None and int(last.group(4)) >= 60 * (close - 1),
              "the close-up's near-clamped shadow volumes are dropped (no receiver in reach)",
              f'{close} render(s) with 60 volumes; ' + (f'cut {last.group(3)}, dropped {last.group(4)}, left '
                                                         f'{last.group(5)}' if last else 'no [mv] line with the counts'))
    res.check('trueend', last is not None and int(last.group(5)) == 0, 'none "left as they are" (the black slivers)',
              f'left {last.group(5)}' if last else 'no [mv] line with the counts')
    names = sorted(f for f in os.listdir(fa) if f.endswith('_high.bmp') and os.path.exists(os.path.join(fb, f)))
    diff = []
    for f in names:
        with open(os.path.join(fa, f), 'rb') as x, open(os.path.join(fb, f), 'rb') as y:
            a, b = x.read(), y.read()
        if a != b:
            w, h, pa = read_bmp(os.path.join(fa, f))
            _, _, pb = read_bmp(os.path.join(fb, f))
            n = sum(1 for yy in range(0, h, 2) for xx in range(0, w, 2) if pa(xx, yy) != pb(xx, yy))
            diff.append(f'v{int(f[6:12])}: {n} of {(w // 2) * (h // 2)} sampled pixels')
    res.check('trueend', len(names) >= 3 and not diff,
              'close-up frames identical to the same frames without modifier volumes (no slivers)',
              f'{len(names)} frames' + ('; differ ' + '; '.join(diff[:4]) if diff else ''))
    for name in dirs:
        shutil.rmtree(os.path.join(tmp, name, 'f'), ignore_errors=True)
    # the cut into the fight: the close-up ends after a few seconds
    r = run_game(exe, tmp, 'trueend_cut', '+1 - 1\nlog close-up\n'
                 f'wait-mem32 {TE_MODE:#x} == 5 600\nwait-mem32 {TE_BAR_MAX:#x} == 162 120\nlog fight\nwait 90\nlog done\n'
                 'exit\n', {'ILLBLEED_LOADSTATE': cstate}, 300)
    common(res, 'trueend', r, ['close-up', 'fight', 'done'])


def trueend_boss(exe, tmp, res, bstate):
    text = ('log start\n10 START 8\n+10 - 1\n'
            f'poke16 {TE_BOSS_HP:#x} 100\nlog raised\nwait 10\nlog shoot\n'
            f'wait-mem16 {TE_BOSS_HP:#x} == 0 900 press=R every=4 frames=4\nlog zeroed\nwait 60\nlog shoot again\n'
            f'wait-mem8 {TE_BOSS_STATE:#x} == 2 900 press=R every=4 frames=4\nlog dead\n'
            f'wait-mem32 {TE_MODE:#x} == 0xC 600\nlog cutscene\n'
            f'wait-mem32 {TE_MODE:#x} == 5 3000 press=START every=60\nlog phase 2\nwait 60\nlog done\nexit\n')
    watch = f'{TE_BOSS_HP:X}:2,{TE_BOSS + 0x18:X},{BOSS_PTR:X},{TE_BAR_MAX:X},{TE_MODE:X}'
    r = run_game(exe, tmp, 'trueend_boss', text, {'ILLBLEED_LOADSTATE': bstate, 'ILLBLEED_CHEAT_ONE_HIT_KILL': '1',
                                                   'ILLBLEED_CHEAT_INVINCIBLE': '1', 'ILLBLEED_STATUS_WATCH': watch}, 300)
    need = ['start', 'raised', 'shoot', 'zeroed', 'shoot again', 'dead', 'cutscene', 'phase 2', 'done']
    ms = common(res, 'trueend', r, need)
    st = r['status']
    if not st:
        res.check('trueend', False, 'final boss: status rows', 'none')
        return
    rows = [{'v': int(row['v']), 'hp': struct.unpack('<h', struct.pack('<H', int(row['w0'], 16)))[0],
             'alive': (int(row['w1'], 16) >> 16) & 0xFF, 'ptr': int(row['w2'], 16), 'max': int(row['w3'], 16),
             'mode': int(row['w4'], 16)} for row in st]
    f0 = rows[0]
    if not res.check('trueend', f0['ptr'] == TE_BOSS and f0['max'] == 162 and f0['hp'] == 0 and f0['alive'] == 1,
                     'the boss state is the final boss, first phase, alive at HP 0 (object, maximum 162)',
                     f"object {f0['ptr']:#x}, max {f0['max']}, HP {f0['hp']}, +0x1A {f0['alive']}"):
        return
    if any(m not in ms for m in need[:6]):
        return
    log = r['log']
    zero = re.findall(r'\[cheats\] one-hit kill: boss HP (-?\d+) -> (-?\d+), set to 0 \(max 162\)', log)
    one = re.findall(r'\[cheats\] one-hit kill: boss still alive at HP 0 after \d+ frames; HP set to 1', log)
    res.check('trueend', len(zero) == 1 and zero[0][0] == '100' and 0 < int(zero[0][1]) < 100,
              'a real hit after the raise to 100: the rule sets HP 0, once', '; '.join(f'{a} -> {b}' for a, b in zero) or 'no kill')
    wait = [x for x in rows if ms['zeroed'] <= x['v'] <= ms['shoot again']]
    v1 = next((x['v'] for x in wait if x['hp'] == 1), None)
    held = [x for x in wait if v1 is None or x['v'] < v1]
    res.check('trueend', len(one) == 1 and v1 is not None and v1 - ms['zeroed'] >= 30 and
              all(x['hp'] == 0 and x['alive'] == 1 for x in held),
              'alive at HP 0 with no further hit: after 30 frames HP 1 (cheats.c), once',
              f"{len(one)} line(s); HP 0 and alive from v{ms['zeroed']}, " +
              (f'HP 1 at +{v1 - ms["zeroed"]}' if v1 else f"never 1 (HP {sorted({x['hp'] for x in wait})})"))
    after = [x for x in rows if x['v'] >= ms['shoot again']]
    hp = [x['hp'] for x in after]
    drops = [(a, b) for a, b in zip(hp, hp[1:]) if b < a]
    dead = next((x['v'] for x in after if x['alive'] == 2), None)
    res.check('trueend', drops[:1] == [(1, 0)], 'the next hit takes it from 1 to 0', f'HP drops {drops[:3]}')
    res.check('trueend', dead is not None and dead - ms['shoot again'] <= 600, "the game's own death follows (+0x1A = 2)",
              f"+{dead - ms['shoot again']} vblanks" if dead else 'still alive')
    p2 = [x for x in rows if x['v'] >= ms.get('phase 2', 1 << 40)]
    res.check('trueend', bool(p2) and p2[-1]['mode'] == 5 and 162 < p2[-1]['max'] < 32768,
              'the second phase starts (a fight again, a new ENEMY bar maximum)',
              f"mode {p2[-1]['mode']}, max {p2[-1]['max']}" if p2 else 'not reached')


FIELD_MS = 1000.0 / 59.94


def check_hitches(res, r, v0, v1, fast):
    """Steady play's per-vblank host work (ILLBLEED_FRAME_LOG; work = the
    emulation thread's time from the end of one pacing wait to the next
    vblank, so a field's work over one field is a late frame on screen) and
    the [spg] lines' "longest interval" (the longest work of each 5-s window).
    v0.7.14 shipped a 40-60 ms field after every statistics line (the
    llvm-mingw build's unbuffered stderr: one write per character), a hitch
    every 5 s that every speed and underrun check above passed.  Fails on a
    recurring hitch (2+ fields over 2 fields of work, or 2+ windows whose
    longest is), any field over 100 ms, or a work p99 over one field (on a
    busy host, other processes over 1.5 cores: WARN), and on statistics lines
    that cost 4+ ms (median over the windows; always)."""
    rows = []
    try:
        with open(os.path.join(r['dir'], 'frames.csv')) as f:
            head = f.readline().strip().split(',')
            iv, iw = head.index('vblank'), head.index('work')
            for line in f:
                p = line.strip().split(',')
                if len(p) == len(head) and v0 + 60 <= int(p[iv]) <= v1:
                    rows.append((int(p[iv]), float(p[iw])))
    except (OSError, ValueError) as e:
        res.check('steady', False, 'frame log (ILLBLEED_FRAME_LOG) readable', f'{type(e).__name__}: {e}'[:160])
        return
    if not res.check('steady', len(rows) >= 600, 'frame log: 600+ vblanks of steady play', f'{len(rows)} vblanks'):
        return
    busy = r['load'].other_cores(0.0, float('inf')) if r['load'] else 0.0

    def verdict(ok, what, detail):
        if not ok and busy > 1.5:
            res.warn('steady', what + ' (other processes busy)', detail + f'; other processes up to {busy:.1f} cores')
        else:
            res.check('steady', ok, what, detail)

    work = sorted(w for _, w in rows)
    p99 = work[int(0.99 * (len(work) - 1) + 0.5)]
    long = [(v, w) for v, w in rows if w > 2 * FIELD_MS]
    worst = max(rows, key=lambda x: x[1])
    gaps = sorted({b[0] - a[0] for a, b in zip(long, long[1:])})
    verdict(len(long) < 2 and worst[1] < 100.0,
            'no recurring hitch: at most one steady-play field over 2 fields (33.4 ms) of work, none over 100 ms',
            f'{len(long)} of {len(rows)} fields over 33.4 ms' + (f' (every {gaps[0]}-{gaps[-1]} vblanks)' if gaps else '') +
            f', longest {worst[1]:.1f} ms at v{worst[0]}' + (': ' + ', '.join(f'v{v} {w:.0f}' for v, w in long[:6]) if long else ''))
    p50 = work[len(work) // 2]
    spikes = sum(1 for _, w in rows if w > p50 + 10.0)   # reported: host load makes these on its own
    verdict(p99 < FIELD_MS, 'steady-play work p99 under one field (16.68 ms)',
            f'p50 {p50:.2f}, p99 {p99:.2f}, max {work[-1]:.2f} ms over {len(work)} fields; '
            f'{spikes} field(s) 10+ ms over the median')
    # the [spg] statistics lines: each window wholly in steady play
    spg = [(int(m.group(1)), float(m.group(2))) for m in
           re.finditer(r'\[spg\] [\d.]+ vblank/s .*?vblanks=(\d+) .*?\| longest interval ([\d.]+) ms', r['log'])]
    # the statistics path itself: the [spg] line is printed at the end of
    # field N, the [aica] line about then; fields N and N+1 cost what any
    # field costs
    byv = dict(rows)
    extra = sorted(max(byv[v], byv[v + 1]) - p50 for v, _ in spg if v in byv and v + 1 in byv)
    if extra:
        med = extra[len(extra) // 2]
        # a hard check even on a busy host: other processes do not land on the
        # same field of every window, so the median stays put
        res.check('steady', med < 4.0, 'the 5-s statistics lines cost under 4 ms (median over the steady windows)',
                f'fields at the [spg] lines {med:.1f} ms over the median (' + ', '.join(f'{x:+.1f}' for x in extra) + ')')
    else:   # a check not made: WARN, so --release fails (review round 2 N13)
        res.warn('steady', 'the 5-s statistics lines\' cost not checked',
                 f'no [spg] statistics line falls on a frame-log row ({len(spg)} line(s), {len(rows)} rows)')
    wins = [cur[1] for prev, cur in zip(spg, spg[1:]) if prev[0] >= v0 and cur[0] <= v1]
    over = [x for x in wins if x > 2 * FIELD_MS]
    if res.check('steady', len(wins) >= 3, '[spg] statistics: 3+ 5-s windows in steady play', f'{len(wins)} window(s)'):
        verdict(len(over) < 2 and max(wins) < 100.0,
                '[spg] "longest interval" of the steady 5-s windows: at most one over 2 fields, none over 100 ms',
                ', '.join(f'{x:.1f}' for x in wins) + ' ms')


def stage_steady(exe, tmp, res, fast):
    loop = ''.join('walk-to 410 -340 3 600\nwalk-to 430 -295 3 600\n' for _ in range(12))
    text = inc('boot_to_graveyard.txt') + 'log steady play\n' + loop + 'log steady done\nexit\n'
    env = {'ILLBLEED_ASPECT': '16:9', 'ILLBLEED_SCALE': '3', 'ILLBLEED_AUDIO': 'null',
           'ILLBLEED_FRAME_LOG': os.path.join(tmp, 'steady', 'frames.csv')}
    if not fast:
        env['ILLBLEED_FAST'] = ''
    r = run_game(exe, tmp, 'steady', text, env, 900, sample=not fast, writethrough=True)
    ms = common(res, 'steady', r, ['graveyard: player in control', 'steady play', 'steady done'])
    v0 = ms.get('steady play', 1 << 40)   # steady play: after the route's boot, loads and pick-up
    check_hitches(res, r, v0, ms.get('steady done', 1 << 40), fast)
    # emulation speed: the [spg] rate lines (every 5 s of host time) in steady
    # play; FAST must outrun real time, real time must keep it (59.94 Hz)
    rates = [float(m.group(1)) for m in re.finditer(r'\[spg\] ([\d.]+) vblank/s .*?vblanks=(\d+)', r['log'])
             if int(m.group(2)) > v0]
    if not rates:
        res.check('steady', False, 'emulation speed', 'no [spg] rate line in steady play')
    else:
        mean = sum(rates) / len(rates)
        want = 59.94 if fast else 59.0
        detail = f'{mean:.1f} vblank/s over {len(rates)} 5-s window(s), {mean / 59.94:.2f}x real time'
        busy = r['load'].other_cores(0.0, float('inf')) if r['load'] else 0.0
        if mean < want and not fast and busy > 1.5:
            res.warn('steady', 'emulation speed under 59 vblank/s while other processes were busy', detail)
        else:
            res.check('steady', mean >= want, 'emulation speed (FAST: above real time)' if fast else
                      'emulation speed: 59+ vblank/s on average', detail)
    if fast:
        res.warn('steady', 'audio underruns and pacing not checked (--fast)')
        return
    fails, warns, route, route_quiet = [], [], [], []
    for m in re.finditer(r'\[audio\] underrun (\d+) at vblank (\d+) \(host ([\d.]+) s\)', r['log']):
        vb, t = int(m.group(2)), float(m.group(3))
        other = r['load'].other_cores(t - 2.0, t + 0.5) if r['load'] else 0.0
        note = f'v{vb} (other processes {other:.1f} cores)'
        if vb < v0:
            if vb >= 1000:
                route.append(note)
                if other <= 1.5:
                    route_quiet.append(note)
        else:
            (warns if other > 1.5 else fails).append(note)
    res.check('steady', not fails, 'no audio underruns in steady play (host not busy)', '; '.join(fails[:6]))
    if warns:
        res.warn('steady', f'{len(warns)} steady-play underrun(s) while other processes were busy', '; '.join(warns[:6]))
    # The route (area loads, the walk in): the game loads areas synchronously,
    # so a short underrun while one loads happens on many runs.  Up to the
    # recorded baseline it is INFO; more with the host not busy is WARN (FAIL
    # with --release): a regression that makes loads drop audio far more
    # often must not pass as "INFO 40 underruns" (review round 2 N4).
    # More than the baseline in total is WARN too when the host was busy
    # (review round 3 R3-4): a busy host must not hide that regression, so
    # the check asks for a rerun on an idle machine instead of passing.
    if len(route_quiet) > ROUTE_UNDERRUN_BASELINE:
        res.warn('steady', f'{len(route_quiet)} route underrun(s) with the host not busy: more than the baseline '
                 f'of {ROUTE_UNDERRUN_BASELINE}', '; '.join(route_quiet[:6]))
    elif len(route) > ROUTE_UNDERRUN_BASELINE:
        res.warn('steady', f'{len(route)} route underrun(s), more than the baseline of {ROUTE_UNDERRUN_BASELINE}, '
                 f'{len(route) - len(route_quiet)} of them while other processes were busy: rerun on an idle machine',
                 '; '.join(route[:6]))
    elif route:
        res.info('steady', f'{len(route)} underrun(s) on the route after boot (area loads, the walk in; '
                 f'{len(route_quiet)} with the host not busy, baseline {ROUTE_UNDERRUN_BASELINE})',
                 '; '.join(route[:6]))
    slow = []
    for m in re.finditer(r'\[spg\] ([\d.]+) vblank/s .*?vblanks=(\d+)', r['log']):
        if int(m.group(2)) > v0 + 300 and float(m.group(1)) < 59.0:
            slow.append(f'{m.group(1)} at v{m.group(2)}')
    busy = r['load'].other_cores(0.0, float('inf')) if r['load'] else 0.0
    if slow and busy > 1.5:   # the [spg] lines carry no host time: the run's peak load decides
        res.warn('steady', 'frame pacing under 59 vblank/s while other processes were busy',
                 '; '.join(slow[:6]) + f' (other processes up to {busy:.1f} cores)')
    else:
        res.check('steady', not slow, 'frame pacing: 59+ vblank/s in steady play', '; '.join(slow[:6]))


def stage_loaded(exe, res, fast):
    """tools/perf_check.py in the graveyard with two busy threads beside the
    game (normal priority, as a player's machine with a download or a build
    running): no underruns, vblank interval p99 under 20 ms."""
    if fast:
        res.warn('loaded', 'not run (--fast)')
        return
    cmd = [sys.executable, '-I', os.path.join(ROOT, 'tools', 'perf_check.py'), '--exe', exe, '--scene', 'graveyard',
           '--seconds', '30', '--load', '2']
    p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=1800)
    line = next((l for l in p.stdout.splitlines() if ' run 1: ' in l), p.stdout.strip()[-300:])
    ur = re.search(r'underruns (\d+), late ([\d.]+)%', line)
    p99 = re.search(r'work p50 [\d.]+ p95 [\d.]+ p99 ([\d.]+)', line)
    res.check('loaded', ur is not None and int(ur.group(1)) == 0, 'no audio underruns with 2 busy threads',
              line.split(': ', 1)[-1][:170])
    res.check('loaded', p99 is not None and ur is not None and float(p99.group(1)) < 16.68 and float(ur.group(2)) <= 1.0,
              'work p99 < 16.68 ms and <= 1% of vblanks late, 2 busy threads',
              f'work p99 {p99.group(1)} ms, late {ur.group(2)}%' if p99 and ur else 'no result')


def guarded(res, stage, fn, *args):
    """a stage's Python error (a missing file, an unexpected log) is that
    stage's FAIL; the later stages still run"""
    try:
        return fn(*args)
    except Exception as e:   # noqa: BLE001 - reported as a FAIL row
        res.check(stage, False, 'stage ran without a Python error', f'{type(e).__name__}: {e}'[:200])
        return None


def stage_logtee(exe, tmp, res):
    """The session log's tee (runtime/src/logfile.c), the path a launcher
    takes: every other stage sends the error output to a file, which the log
    then simply is.  Here stderr is a pipe (drained) and ILLBLEED_LOG names a
    file: both must get the same bytes; a second run keeps the first one's
    file as <name>.prev<ext>."""
    d = os.path.join(tmp, 'logtee')
    os.makedirs(d, exist_ok=True)
    script = os.path.join(d, 'script.txt')
    with open(script, 'w') as f:
        f.write('+30 - 1\nlog tee test\n+10 - 1\nexit\n')
    logf, prevf = os.path.join(d, 'session.log'), os.path.join(d, 'session.prev.log')
    env = {k: v for k, v in os.environ.items() if not k.startswith('ILLBLEED_')}
    env.update({'ILLBLEED_WINDOW': '0', 'ILLBLEED_INI': 'none', 'ILLBLEED_RTC': '1000000000', 'ILLBLEED_AUDIO': '0',
                'ILLBLEED_LOG_LIMIT': '0',   # the file's limit on repeated lines is on purpose (test_logfile)
                'ILLBLEED_FAST': '1', 'ILLBLEED_VMU': os.path.join(d, 'vmu.bin'), 'ILLBLEED_INPUT_SCRIPT': script,
                'ILLBLEED_LOG': logf})
    outs = []
    for i in range(2):
        p = subprocess.Popen([exe, GAME], cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                             creationflags=BELOW_NORMAL if os.name == 'nt' else 0)
        try:
            _, err = p.communicate(timeout=180)   # drains the pipe while the game runs
            code = p.returncode
        except subprocess.TimeoutExpired:
            p.kill()
            _, err = p.communicate()
            code = 'timeout'
        try:
            with open(logf, 'rb') as f:
                filed = f.read()
        except OSError:
            filed = b''
        outs.append(err)
        res.check('logtee', code == 0 and b'[input] vblank' in err and b'tee test' in err,
                  f'run {i + 1}: exit 0, the script ran (stderr a pipe)', f'exit {code}, {len(err)} bytes on stderr')
        res.check('logtee', filed == err and len(err) > 0, f'run {i + 1}: the log file has exactly the bytes of stderr',
                  f'file {len(filed)} bytes, stderr {len(err)} bytes')
    try:
        with open(prevf, 'rb') as f:
            prev = f.read()
    except OSError:
        prev = None
    res.check('logtee', prev is not None and prev == outs[0], "second run: the first run's log kept as session.prev.log",
              'missing' if prev is None else f'{len(prev)} bytes, first run {len(outs[0])}')


def stage_display(exe, res, test=None):
    """The display-mode state machine with fake window operations
    (runtime/tests/test_display.c): a headless run never changes the display,
    so this is how the check covers it.  v0.7.4 BUG A: Enhanced picked while
    already borderless re-placed the window over itself (black until
    alt-tab); re-applying the mode in effect must touch nothing.
    The test_display beside the exe (the same build), or --display-test; no
    other fallback (build/ may be another tree).  Missing: FAIL (leave
    'display' out of --stages to skip it, e.g. SH4RT_PREBUILT builds)."""
    name = 'test_display.exe' if os.name == 'nt' else 'test_display'
    test = os.path.abspath(test) if test else os.path.join(os.path.dirname(exe), name)
    if not os.path.exists(test):
        res.check('display', False, 'test_display present', f'{test} not found: build it beside the exe, '
                  "pass --display-test, or leave 'display' out of --stages")
        return
    p = subprocess.run([test], capture_output=True, text=True, timeout=120)
    fails = [l for l in (p.stdout + p.stderr).splitlines() if l.startswith('FAIL')]
    res.check('display', p.returncode == 0 and 'test_display: OK' in p.stdout,
              'display modes: re-applying the mode in effect changes nothing (BUG A), exclusive/alt-tab rules',
              '; '.join(fails[:3]) or os.path.relpath(test, ROOT))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--exe', default=os.path.join(ROOT, 'build', 'illbleed.exe'))
    ap.add_argument('--fast', action='store_true', help='FAST mode only (no real-time stage)')
    ap.add_argument('--keep', action='store_true', help='keep the run directories (logs, status logs)')
    ap.add_argument('--stages', default=','.join(STAGES), help='comma-separated, of: ' + ' '.join(STAGES))
    ap.add_argument('--display-test', help='the test_display to run (default: the one beside --exe)')
    ap.add_argument('--release', action='store_true',
                    help='release gate: every stage runs (no --fast, no --stages subset), a missing game, exe or '
                         'player state fails instead of skipping, and every WARN is a FAIL')
    ap.add_argument('--hints-state', default=os.environ.get('ILLBLEED_PRERELEASE_HINTS_STATE', ''),
                    help="an attraction 1 mud-area state with the 5 unmarked spots (the v0.7.7 playtest's after_mud_trap) "
                         'for the hints stage; default $ILLBLEED_PRERELEASE_HINTS_STATE')
    ap.add_argument('--boss-state', default=os.environ.get('ILLBLEED_PRERELEASE_BOSS_STATE', ''),
                    help='a Queen Worm fight state (HP 101-599) for the boss stage; default $ILLBLEED_PRERELEASE_BOSS_STATE')
    ap.add_argument('--infinite-state', default=os.environ.get('ILLBLEED_PRERELEASE_INFINITE_STATE', ''),
                    help='an HB02B state with the infinite enemy on the ENEMY bar (object 0x8CD25048) for the boss '
                         'stage; default $ILLBLEED_PRERELEASE_INFINITE_STATE')
    ap.add_argument('--enemy-state', default=os.environ.get('ILLBLEED_PRERELEASE_ENEMY_STATE', ''),
                    help='an attraction 2 state before the id-3 enemies near (966, -1000) (the v0.7.4 playtest qs_223338) '
                         'for the boss stage; default $ILLBLEED_PRERELEASE_ENEMY_STATE')
    ap.add_argument('--puppet-state', default=os.environ.get('ILLBLEED_PRERELEASE_PUPPET_STATE', ''),
                    help='an attraction 3 state before the puppet near (116, -55) (the v0.7.15 playtest quicksave at '
                         'vblank 777201) for the boss stage; default $ILLBLEED_PRERELEASE_PUPPET_STATE')
    ap.add_argument('--doll-state', default=os.environ.get('ILLBLEED_PRERELEASE_DOLL_STATE', ''),
                    help='an attraction 4 (HK) state before the doll (the v0.7.19 playtest quick save qs_1845_17 at '
                         'vblank 1139127) for the boss stage; default $ILLBLEED_PRERELEASE_DOLL_STATE')
    ap.add_argument('--rings-state', default=os.environ.get('ILLBLEED_PRERELEASE_RINGS_STATE', ''),
                    help="attraction 6's HT12A before the Toy Hunter (the v0.7.23 play-test quick save at vblank "
                         '1726916) for the boss stage; default $ILLBLEED_PRERELEASE_RINGS_STATE')
    ap.add_argument('--shop-state',default=os.environ.get('ILLBLEED_PRERELEASE_SHOP_STATE', ''),
                    help="a park state on the terrace near (1352, -122) with $391,320 (the owner's attraction4_cleared) "
                         'for the shop stage; default $ILLBLEED_PRERELEASE_SHOP_STATE')
    ap.add_argument('--hm08a-state', default=os.environ.get('ILLBLEED_PRERELEASE_HM08A_STATE', ''),
                    help="attraction 5's HM08A corridor at (172.9, -597.2), saved at vblank 1356964 (the owner's "
                         'v0.7.21 report 20261209-232039) for the hm08a stage; default $ILLBLEED_PRERELEASE_HM08A_STATE')
    ap.add_argument('--minigame-state', default=os.environ.get('ILLBLEED_PRERELEASE_MINIGAME_STATE', ''),
                    help="the bonus minigame with its menu up on 1 PLAYER, saved at vblank 1828685 (the owner's "
                         'v0.7.24 report 20261210-143615) for the minigame stage; default '
                         '$ILLBLEED_PRERELEASE_MINIGAME_STATE')
    ap.add_argument('--trueend-closeup-state', default=os.environ.get('ILLBLEED_PRERELEASE_TRUEEND_CLOSEUP_STATE', ''),
                    help="the true ending's close-up of Eriko in HH00A, saved at vblank 60465 (the owner's report "
                         '20261211-090730) for the trueend stage; default $ILLBLEED_PRERELEASE_TRUEEND_CLOSEUP_STATE')
    ap.add_argument('--trueend-boss-state', default=os.environ.get('ILLBLEED_PRERELEASE_TRUEEND_BOSS_STATE', ''),
                    help="the final boss's first phase alive at HP 0, saved at vblank 62713 (the owner's report "
                         '20261211-090922) for the trueend stage; default $ILLBLEED_PRERELEASE_TRUEEND_BOSS_STATE')
    a = ap.parse_args()
    stages = [s.strip() for s in a.stages.split(',') if s.strip()]
    unknown = [s for s in stages if s not in STAGES]
    if unknown or not stages:
        print(f"FAIL: unknown stage(s) {', '.join(unknown) or '(none given)'}; stages are: {' '.join(STAGES)}")
        return 2
    if a.release and (a.fast or set(stages) != set(STAGES)):
        print('FAIL: --release runs every stage in real time (no --fast, no --stages subset)')
        return 2
    skip = 1 if a.release else 77
    # Player states kept locally in testdata/ (gitignored: game memory, never committed)
    # are the defaults when neither the option nor the environment names one.
    for attr, name in (('hints_state', 'hints_mud_cluster.ilbstate'), ('boss_state', 'boss_queen_worm.ilbstate'),
                       ('infinite_state', 'infinite_hb02b.ilbstate'), ('enemy_state', 'enemy_attraction2.ilbstate'),
                       ('puppet_state', 'enemy_puppet_attraction3.ilbstate'),
                       ('doll_state', 'enemy_doll_attraction4.ilbstate'), ('rings_state', 'attraction6_boss.ilbstate'),
                       ('shop_state', 'attraction4_cleared.ilbstate'),
                       ('hm08a_state', 'hm08a_freecam.ilbstate'),
                       ('minigame_state', 'minigame_menu.ilbstate'),
                       ('trueend_closeup_state', 'trueend_eriko_closeup.ilbstate'),
                       ('trueend_boss_state', 'trueend_final_boss.ilbstate')):
        local = os.path.join(ROOT, 'testdata', name)
        if not getattr(a, attr) and os.path.exists(local):
            setattr(a, attr, local)
    word = 'FAIL' if a.release else 'SKIP'
    if not os.path.exists(os.path.join(ROOT, GAME)):
        print(f'{word}: {GAME} not found')
        return skip
    exe = os.path.abspath(a.exe)
    if not os.path.exists(exe):
        print(f'{word}: {exe} not found')
        return skip
    tmp = tempfile.mkdtemp(prefix='illbleed_prerelease_')
    res = Result(a.release)
    t0 = time.time()
    gstate = os.path.join(tmp, 'graveyard.ilbstate')
    try:
        if 'display' in stages:
            guarded(res, 'display', stage_display, exe, res, a.display_test)
        if 'logtee' in stages:
            guarded(res, 'logtee', stage_logtee, exe, tmp, res)
        if 'intro' in stages:
            guarded(res, 'intro', stage_intro, exe, tmp, res)
        v_state = None
        if 'graveyard' in stages or 'options' in stages or 'quicksave' in stages or 'bugreport' in stages or \
                'hudfilter' in stages or 'padback' in stages or 'displaykeep' in stages or 'notice' in stages or 'quit' in stages or \
                'title' in stages:
            v_state = guarded(res, 'graveyard', stage_graveyard, exe, tmp, res, gstate)
        if 'options' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'options', stage_options, exe, tmp, res, gstate, v_state)
        if 'padback' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'padback', stage_padback, exe, tmp, res, gstate)
        if 'displaykeep' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'displaykeep', stage_displaykeep, exe, tmp, res, gstate, v_state)
        if 'notice' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'notice', stage_notice, exe, tmp, res, gstate, v_state)
        if 'quit' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'quit', stage_quit, exe, tmp, res, gstate, v_state)
        if 'title' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'title', stage_title, exe, tmp, res, gstate, v_state)
        if 'quicksave' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'quicksave', stage_quicksave, exe, tmp, res, gstate)
        if 'bugreport' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'bugreport', stage_bugreport, exe, tmp, res, gstate, a.fast)
        if 'hudfilter' in stages and v_state and os.path.exists(gstate):
            guarded(res, 'hudfilter', stage_hudfilter, exe, tmp, res, gstate, v_state)
        if 'loading' in stages:
            guarded(res, 'loading', stage_loading, exe, tmp, res)
        astate = os.path.join(tmp, 'attraction1.ilbstate')
        v_a = None
        if 'attraction' in stages or 'hb00a' in stages or 'monitor' in stages or 'kbm' in stages or 'hints' in stages or \
                'context' in stages or 'recentre' in stages or 'mapzoom' in stages or 'mappan' in stages:
            v_a = guarded(res, 'attraction', stage_attraction, exe, tmp, res, astate)
        if 'hb00a' in stages and v_a and os.path.exists(astate):
            guarded(res, 'hb00a', stage_hb00a, exe, tmp, res, astate, v_a + 1)
        if 'monitor' in stages and v_a and os.path.exists(astate):
            guarded(res, 'monitor', stage_monitor, exe, tmp, res, astate)
        if 'kbm' in stages and v_a and os.path.exists(astate):
            guarded(res, 'kbm', stage_kbm, exe, tmp, res, astate)
        if 'recentre' in stages and v_a and os.path.exists(astate):
            guarded(res, 'recentre', stage_recentre, exe, tmp, res, astate)
        if 'mapzoom' in stages and v_a and os.path.exists(astate):
            guarded(res, 'mapzoom', stage_mapzoom, exe, tmp, res, astate)
        if 'mappan' in stages and v_a and os.path.exists(astate):
            guarded(res, 'mappan', stage_mappan, exe, tmp, res, astate)
        if 'context' in stages:
            guarded(res, 'context', stage_context, exe, tmp, res, astate if v_a else '', a.boss_state)
        if 'hints' in stages:
            guarded(res, 'hints', stage_hints, exe, tmp, res, astate if v_a else '', a.hints_state)
        if 'boss' in stages:
            guarded(res, 'boss', stage_boss, exe, tmp, res, a.boss_state)
            guarded(res, 'boss_infinite', stage_boss_infinite, exe, tmp, res, a.infinite_state)
            guarded(res, 'enemy', stage_enemy, exe, tmp, res, a.enemy_state)
            guarded(res, 'puppet', stage_puppet, exe, tmp, res, a.puppet_state)
            guarded(res, 'doll', stage_doll, exe, tmp, res, a.doll_state)
            guarded(res, 'rings', stage_rings, exe, tmp, res, a.rings_state)
        if 'shop' in stages:
            guarded(res, 'shop', stage_shop, exe, tmp, res, a.shop_state)
        if 'hm08a' in stages:
            guarded(res, 'hm08a', stage_hm08a, exe, tmp, res, a.hm08a_state)
        if 'minigame' in stages:
            guarded(res, 'minigame', stage_minigame, exe, tmp, res, a.minigame_state)
        if 'trueend' in stages:
            guarded(res, 'trueend', stage_trueend, exe, tmp, res, a.trueend_closeup_state, a.trueend_boss_state)
        if 'steady' in stages:
            guarded(res, 'steady', stage_steady, exe, tmp, res, a.fast)
        if 'loaded' in stages:
            guarded(res, 'loaded', stage_loaded, exe, res, a.fast)
    finally:
        w = max((len(r[2]) for r in res.rows), default=10)
        for stage, verdict, what, detail in res.rows:
            print(f'{verdict:4}  {stage:10}  {what:{w}}  {detail}')
        if a.keep:
            print(f'runs kept in {tmp}')
        else:
            shutil.rmtree(tmp, ignore_errors=True)
    failed = res.failed() or not any(r[1] == 'PASS' for r in res.rows)   # nothing checked is not a pass
    verdict = 'FAIL' if failed else 'PASS'
    skipped = [s for s in STAGES if s not in stages]
    print(f'\nprerelease check: {verdict} ({len(res.rows)} checks: {res.count("PASS")} pass, {res.count("WARN")} warn, '
          f'{res.count("FAIL")} fail, {res.count("INFO")} info; {len(skipped)} stage(s) skipped{" (" + ", ".join(skipped) + ")" if skipped else ""}; '
          f'{time.time() - t0:.0f} s{", fast" if a.fast else ""}{", release" if a.release else ""})')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
