#!/usr/bin/env python3
"""Frame-time and audio check in steady play, real time, optionally under an
artificial background load.  One command, PASS or FAIL.

  python -I tools/perf_check.py [--exe build/illbleed.exe] [--scene graveyard|attraction]
                                [--seconds 30] [--load N] [--runs 1] [--fast-only]
  python -I tools/perf_check.py [--exe ...] --state <a save state> [...]

--state: phase 1 is skipped and the timed run starts from a copy of that
state (a player's quick save, any place in the game), the stick going round a
square while the camera turns.

Phase 1 (FAST, cached per executable): boot along the scene's route
(tools/input_scripts/boot_to_graveyard.txt or boot_to_attraction1.txt) and
save a state where the player has control.  Phase 2 (real time, headless,
null audio device, 16:9 at scale 3 unless --aspect/--scale): load the state
and walk back and forth for --seconds while --load busy-loop processes (one
thread each, normal priority) keep that many logical CPUs busy.  The game's
per-vblank host record (ILLBLEED_FRAME_LOG) gives work and interval
percentiles and the split (SH-4, render = list + GPU wait, AICA, vblank);
underruns after the first 2 s are counted.

Exit 0 when steady play had no underruns, emulation work p99 under one field
(16.68 ms, --max-p99) and at most 1% of vblanks more than 2 ms behind the
absolute schedule (--max-late), with --load too.  The interval is reported but
not judged: it is measured before the pacing wait, so it is 16.68 ms plus this
frame's work minus the last one's (work jitter, not a missed vblank).  Exit 1
otherwise, 77 skipped.  The game runs at normal
priority with the default `priority = high` option, as a player's would
(prerelease_check's below-normal runs are a harsher, different test).
"""
import argparse
import hashlib
import multiprocessing
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPTS = os.path.join(ROOT, 'tools', 'input_scripts')
GAME = os.path.join('extracted', 'files', '1ST_READ.BIN')

SCENES = {
    # route, what to do while timing (loops forever; the run is cut by time)
    'graveyard': ('boot_to_graveyard.txt', 'walk-to 410 -340 3 600\nwalk-to 430 -295 3 600\n'),
    'attraction': ('boot_to_attraction1.txt', 'walk-to 368 -352 3 600\nwalk-to 320 -374 3 600\n'),
    # --state: a player's save state, anywhere: the stick round a square,
    # turning the camera
    'state': (None, '+0 - 120 y=-1\n+0 - 90 x=1 mouse=12,0\n+0 - 120 y=1\n+0 - 90 x=-1 mouse=-12,0\n'
                    '+0 - 60 x=0.7 y=-0.7\n+0 - 60 x=-0.7 y=0.7\n'),
}


def busy(stop_at):
    x = 0
    while time.time() < stop_at:
        for _ in range(100000):
            x = (x * 1103515245 + 12345) & 0xFFFFFFFF


def base_env(tmp):
    env = {k: v for k, v in os.environ.items() if not k.startswith('ILLBLEED_')}
    # host input off: a run never reads a controller or the keyboard
    env.update({'ILLBLEED_WINDOW': '0', 'ILLBLEED_HOST_INPUT': '0', 'ILLBLEED_INI': 'none', 'ILLBLEED_RTC': '1000000000',
                'ILLBLEED_VMU': os.path.join(tmp, 'vmu.bin')})
    return env


def make_state(exe, scene, cache):
    h = hashlib.sha1(open(exe, 'rb').read()).hexdigest()[:12]
    path = os.path.join(cache, f'{scene}_{h}.ilbstate')
    if os.path.exists(path):
        return path
    os.makedirs(cache, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix='perf_state_')
    try:
        script = os.path.join(tmp, 'route.txt')
        with open(script, 'w') as f:
            f.write(f'include {os.path.join(SCRIPTS, SCENES[scene][0])}\n+30 - 1\nwait 30\nsavestate {path}\n+10 - 1\nexit\n')
        env = base_env(tmp)
        env.update({'ILLBLEED_FAST': '1', 'ILLBLEED_AUDIO': '0', 'ILLBLEED_INPUT_SCRIPT': script,
                    'ILLBLEED_ASPECT': '16:9', 'ILLBLEED_SCALE': '1'})
        p = subprocess.run([exe, GAME], cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=900)
        if not os.path.exists(path):
            sys.stderr.write(p.stderr.decode('utf-8', 'replace')[-3000:])
            die(f'could not save the {scene} state')
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return path


def die(msg):
    """a run that did not happen (exit 2), as opposed to a slow one (exit 1)"""
    print(msg, file=sys.stderr, flush=True)
    sys.exit(2)


def pct(v, p):
    if not v:
        return 0.0
    v = sorted(v)
    return v[min(len(v) - 1, int(p * (len(v) - 1) + 0.5))]


def run_once(exe, scene, state, a, tag):
    tmp = tempfile.mkdtemp(prefix='perf_run_')
    try:
        script = os.path.join(tmp, 'play.txt')
        with open(script, 'w') as f:
            f.write('+0 - 1\n' + SCENES[scene][1] * 200)
        log = os.path.join(tmp, 'frames.csv')
        env = base_env(tmp)
        env.update({'ILLBLEED_AUDIO': 'null', 'ILLBLEED_LOADSTATE': state, 'ILLBLEED_INPUT_SCRIPT': script,
                    'ILLBLEED_ASPECT': a.aspect, 'ILLBLEED_SCALE': str(a.scale), 'ILLBLEED_FRAME_LOG': log,
                    'ILLBLEED_STATUS_LOG': os.path.join(tmp, 'status.txt'),
                    'ILLBLEED_EXIT_AFTER_VBLANKS': str(int(120 + a.seconds * 59.94))})
        for kv in a.env or []:
            k, _, v = kv.partition('=')
            env[k] = v
        procs = []
        stop_at = time.time() + 3 * a.seconds + 30
        for _ in range(a.load):
            pr = multiprocessing.Process(target=busy, args=(stop_at,))
            pr.start()
            procs.append(pr)
        errf = open(os.path.join(tmp, 'stderr.txt'), 'w')
        p = subprocess.Popen([exe, GAME], cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=errf)
        try:
            p.wait(3 * a.seconds + 30)
        except subprocess.TimeoutExpired:
            p.kill()   # this process only
            p.wait()
        errf.close()
        with open(os.path.join(tmp, 'stderr.txt'), errors='replace') as f:
            err = f.read()
        for pr in procs:
            pr.terminate()
        if 'script failed' in err or 'script stopped' in err:
            die(f'{tag}: the walking script failed (see --keep log)')
        rows = []
        with open(log) as f:
            head = f.readline().strip().split(',')
            for line in f:
                q = line.strip().split(',')
                if len(q) == len(head):
                    rows.append(dict(zip(head, (float(x) for x in q))))
        if a.keep:
            shutil.copy(log, os.path.join(a.keep, f'{tag}.csv'))
            with open(os.path.join(a.keep, f'{tag}.log'), 'w') as f:
                f.write(err)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if len(rows) < 240:
        die(f'{tag}: only {len(rows)} vblanks logged')
    rows = rows[120:]   # the load's first 2 s (texture refills, audio re-buffering)
    ur = rows[-1]['underruns'] - rows[0]['underruns']
    out = {'n': len(rows), 'underruns': int(ur),
           'rate': len(rows) / max(1e-6, sum(r['interval'] for r in rows) / 1000.0)}
    for k in ('work', 'interval'):
        v = [r[k] for r in rows]
        out[k] = (pct(v, .5), pct(v, .95), pct(v, .99), max(v))
    out['late'] = sum(1 for r in rows if r['lag'] > 2.0)   # behind the absolute vblank schedule
    for k in ('sh4', 'render', 'rlist', 'gpu', 'aica', 'vblank_ms', 'gd'):
        out['m_' + k] = sum(r[k] for r in rows) / len(rows)
    out['err'] = err
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--exe', default=os.path.join(ROOT, 'build', 'illbleed.exe'))
    ap.add_argument('--scene', default='graveyard', choices=sorted(SCENES))
    ap.add_argument('--state', help='time steady play from this save state (a copy is used; scene "state")')
    ap.add_argument('--seconds', type=float, default=30)
    ap.add_argument('--load', type=int, default=0, help='busy-loop processes running meanwhile')
    ap.add_argument('--runs', type=int, default=1)
    # fixed 16:9, not the Enhanced preset's Auto: headless, Auto takes the
    # primary display's mode, so results would depend on the machine's
    # monitor; Auto on a 16:9 monitor is 16:9 (--aspect auto to measure it)
    ap.add_argument('--aspect', default='16:9')
    ap.add_argument('--scale', type=int, default=3)
    ap.add_argument('--env', action='append', metavar='K=V', help='extra environment for the timed run')
    ap.add_argument('--cache', default=os.path.join(tempfile.gettempdir(), 'illbleed_perf_states'))
    ap.add_argument('--keep', help='directory to keep the frame logs and stderr in')
    ap.add_argument('--max-p99', type=float, default=16.68, help='work p99 budget (ms); default one NTSC field')
    ap.add_argument('--max-late', type=float, default=1.0, help='%% of vblanks allowed > 2 ms behind schedule')
    a = ap.parse_args()
    if not os.path.exists(os.path.join(ROOT, GAME)):
        print(f'SKIP: {GAME} not found')
        return 77
    exe = os.path.abspath(a.exe)
    if not os.path.exists(exe):
        print(f'SKIP: {exe} not found')
        return 77
    if a.keep:
        os.makedirs(a.keep, exist_ok=True)
    if a.state:
        if not os.path.isfile(a.state):
            print(f'SKIP: {a.state} not found')
            return 77
        a.scene = 'state'
        os.makedirs(a.cache, exist_ok=True)
        state = os.path.join(a.cache, 'given_' + os.path.basename(a.state))
        shutil.copyfile(a.state, state)   # a copy: never the player's file
    elif a.scene == 'state':
        ap.error('--scene state needs --state <file>')
    else:
        state = make_state(exe, a.scene, a.cache)
    fail = False
    for i in range(a.runs):
        r = run_once(exe, a.scene, state, a, f'{a.scene}_load{a.load}_{i}')
        w, iv = r['work'], r['interval']
        late_pct = 100.0 * r['late'] / r['n']
        ok = r['underruns'] == 0 and w[2] < a.max_p99 and late_pct <= a.max_late
        fail |= not ok
        print(f"{a.scene} load={a.load} run {i + 1}: {r['n']} vblanks, {r['rate']:.2f} vblank/s, "
              f"underruns {r['underruns']}, late {late_pct:.1f}% | work p50 {w[0]:.2f} p95 {w[1]:.2f} p99 {w[2]:.2f} max {w[3]:.2f} ms | "
              f"interval p50 {iv[0]:.2f} p95 {iv[1]:.2f} p99 {iv[2]:.2f} max {iv[3]:.2f} ms | mean sh4 {r['m_sh4']:.2f} "
              f"render {r['m_render']:.2f} (list {r['m_rlist']:.2f} gpu {r['m_gpu']:.2f}) aica {r['m_aica']:.2f} "
              f"vblank {r['m_vblank_ms']:.2f} disc {r['m_gd']:.2f} -> {'PASS' if ok else 'FAIL'}", flush=True)
    print(f"perf check: {'FAIL' if fail else 'PASS'}")
    return 1 if fail else 0


if __name__ == '__main__':
    sys.exit(main())
