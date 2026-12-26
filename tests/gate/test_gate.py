"""test_gate: tools/gate.py's and tools/make_release.py's own checks, without a build.

    python -I tests/gate/test_gate.py --work <scratch folder> [--cmake <cmake.exe>]

Everything is written under --work (removed first).  Covers review 4:
  A-7  the gate's disc: an .sbd (given, or named by disc_image.txt) is refused
  A-8  dc-runtime's cmake/version.cmake records the commit passed as COMMIT, with no git;
       make_release's check of the commit in the reference exe
  A-9  each junction removed on its own at the end of a run, the hint always
       printed; promote writes the record and sums before the rename;
       make_release refuses a release folder with gate-record.json (or a file
       it did not write) before it builds anything
and the game's icon: make_release's locator, .ico reader and icon scan (the
package and the repository) on a made-up icon; the PE resource reader of
gate.py and make_release.py agree; make_release's check that the profile has
records for the hot static functions.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import types
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import gate  # noqa: E402
import make_release  # noqa: E402

FAILS = []


def check(cond, what):
    print(('ok    ' if cond else 'FAIL  ') + what)
    if not cond:
        FAILS.append(what)


def touch(p, data=b'x'):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'wb') as f:
        f.write(data)


class FakeGate:
    def __init__(self):
        self.lines = []

    def say(self, msg):
        print('      | ' + msg)
        self.lines.append(msg)


def test_choose_disc(work):
    d = os.path.join(work, 'disc')
    data = os.path.join(d, 'game', 'data')
    touch(os.path.join(data, 'illbleed.sbd'))
    touch(os.path.join(d, 'img', 'disc.gdi'))
    touch(os.path.join(d, 'img', 'disc.CHD'))
    dt = os.path.join(data, 'disc_image.txt')
    with open(dt, 'w', encoding='utf-8') as f:
        f.write('illbleed.sbd\n')
    disc, why = gate.choose_disc('', dt)
    check(disc is None and why and 'illbleed.sbd' in why and '--disc' in why,
          'A-7 disc_image.txt naming the installed game data is refused: %s' % why)
    disc, why = gate.choose_disc(os.path.join(data, 'illbleed.sbd'), dt)
    check(disc is None and why and 'not a disc image' in why, 'A-7 --disc <.sbd> is refused')
    g = os.path.join(d, 'img', 'disc.gdi')
    disc, why = gate.choose_disc(g, dt)
    check(disc == g and why is None, 'A-7 --disc <.gdi> is used')
    disc, why = gate.choose_disc(os.path.join(d, 'img', 'disc.CHD'), dt)
    check(disc is not None and why is None, 'A-7 a .CHD (any case) is used')
    with open(dt, 'w', encoding='utf-8') as f:
        f.write(g + '\n')
    disc, why = gate.choose_disc('', dt)
    check(disc == g, 'A-7 disc_image.txt naming an image in place is used')
    disc, why = gate.choose_disc(os.path.join(d, 'img', 'gone.cue'), dt)
    check(disc is None and 'does not exist' in why, 'A-7 a missing image is refused')
    disc, why = gate.choose_disc('', os.path.join(d, 'no-such', 'disc_image.txt'))
    check(disc is None and 'no disc image' in why, 'A-7 no disc at all is refused')


def junction(link, target):
    return subprocess.run(['cmd', '/c', 'mklink', '/J', link, target], capture_output=True).returncode == 0


def test_remove_links(work):
    d = os.path.join(work, 'links')
    target = os.path.join(d, 'target')
    touch(os.path.join(target, 'precious.txt'))
    tree = os.path.join(d, 'tree')
    os.makedirs(tree)
    links = [os.path.join(tree, n) for n in gate.LINK_NAMES]
    ok = all(junction(l, target) for l in links)
    check(ok, 'A-9 two junctions made for the test')
    real = gate.unjunction
    calls = []

    def failing_first(link):
        calls.append(link)
        if len(calls) == 1:
            raise PermissionError(5, 'Access is denied', link)
        real(link)

    gate.unjunction = failing_first
    try:
        fg = FakeGate()
        r = gate.remove_links(fg, links, 'python -I tools/gate.py --cleanup X')
    finally:
        gate.unjunction = real
    check(r is False and len(calls) == 2, 'A-9 a failed removal does not stop the next one')
    check(gate.is_junction(links[0]) and not os.path.exists(links[1]),
          'A-9 the first link stays (it failed), the second is gone')
    check(any('could not remove the junction' in x for x in fg.lines) and
          any('--cleanup' in x and 'stays for inspection' in x for x in fg.lines),
          'A-9 the failure is reported and the closing hint printed')
    check(os.path.isfile(os.path.join(target, 'precious.txt')), 'A-9 the target is untouched')
    fg = FakeGate()
    check(gate.remove_links(fg, links, 'X') is True and not gate.is_junction(links[0]),
          'A-9 a second run removes what is left')
    check(os.path.isfile(os.path.join(target, 'precious.txt')), 'A-9 the target is still untouched')


def sha(p):
    with open(p, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def candidate(rel):
    os.makedirs(rel, exist_ok=True)
    zp = os.path.join(rel, 'STILLBLEED-v9.9.9-Windows-x64-candidate.zip')
    with zipfile.ZipFile(zp, 'w') as z:
        z.writestr('STILLBLEED/readme.txt', 'test')
    touch(zp[:-4] + '.files.sha256', b'0  STILLBLEED/readme.txt\n')
    touch(os.path.join(rel, 'recomplauncher.json'), b'{}')
    return zp


def test_promote(work):
    a = types.SimpleNamespace(tag='v9.9.9')
    # a run stopped at the rename: the record and the sums are already there,
    # under the final names, and the zip is still a candidate
    rel = os.path.join(work, 'promote1')
    zp = candidate(rel)
    zsha = sha(zp)
    real = os.replace

    def stop(src, dst):
        raise KeyboardInterrupt('stopped at the rename')

    os.replace = stop
    try:
        try:
            gate.promote(FakeGate(), rel, zp, a, 'c' * 40, [])
            stopped = False
        except KeyboardInterrupt:
            stopped = True
    finally:
        os.replace = real
    rec = json.load(open(os.path.join(rel, 'gate-record.json')))
    check(stopped and os.path.isfile(zp) and rec['zip'] == 'STILLBLEED-v9.9.9-Windows-x64.zip' and
          rec['zip_sha256'] == zsha,
          'A-9 promote writes gate-record.json before the rename (a stopped run leaves a candidate with its record)')
    sums = open(os.path.join(rel, 'SHA256SUMS.txt')).read()
    check('STILLBLEED-v9.9.9-Windows-x64.zip' in sums and '-candidate' not in sums,
          'A-9 SHA256SUMS.txt is written under the final names')
    # a whole promote
    rel = os.path.join(work, 'promote2')
    zp = candidate(rel)
    gate.promote(FakeGate(), rel, zp, a, 'c' * 40, [])
    fz = os.path.join(rel, 'STILLBLEED-v9.9.9-Windows-x64.zip')
    check(os.path.isfile(fz) and not os.path.exists(zp) and os.path.isfile(fz[:-4] + '.files.sha256'),
          'A-9 promote renames the zip and its file list')
    lines = [x.split('  ', 1) for x in open(os.path.join(rel, 'SHA256SUMS.txt')).read().splitlines()]
    check(len(lines) == 4 and all(os.path.isfile(os.path.join(rel, n)) and sha(os.path.join(rel, n)) == h
                                  for h, n in lines),
          'A-9 every line of SHA256SUMS.txt matches a file the folder holds (%d lines)' % len(lines))
    rec = json.load(open(os.path.join(rel, 'gate-record.json')))
    check(rec['zip_sha256'] == sha(fz) and rec['commit'] == 'c' * 40, 'A-9 the record names the renamed zip')
    return rel


def test_release_dir(work, gated):
    def refused(rel):
        try:
            make_release.check_release_dir(rel)
            return None
        except SystemExit as e:
            return str(e)

    why = refused(gated)
    check(why is not None and 'gate-record.json' in why, 'A-9 make_release refuses a gated release folder: %s' % why)
    rel = os.path.join(work, 'rel-earlier')
    touch(os.path.join(rel, 'STILLBLEED-v9.9.9-Windows-x64-UNGATED-candidate.zip'))
    touch(os.path.join(rel, 'SHA256SUMS.txt'))
    check(refused(rel) is None, 'A-9 an earlier ungated run\'s files are accepted (step 5 replaces them)')
    touch(os.path.join(rel, 'notes-of-mine.txt'))
    why = refused(rel)
    check(why is not None and 'notes-of-mine.txt' in why, 'A-9 a file make_release did not write stops it up front')
    check(refused(os.path.join(work, 'no-such-dir')) is None, 'A-9 a new release folder is fine')


def test_commit(work, cmake, script):
    c = '0123456789abcdef0123456789abcdef01234567'
    check(make_release.commit_in_exe(b'xx 0.7.21, commit 0123456789\0yy', c), 'A-8 the commit is found in the exe')
    check(not make_release.commit_in_exe(b'xx 0.7.21\0yy', c), 'A-8 an exe without the commit is refused')
    check(not make_release.commit_in_exe(b'commit ', ''), 'A-8 no commit given is never a match')
    if not cmake:
        check(False, 'A-8 version.cmake: no cmake given (--cmake)')
        return
    src = os.path.join(work, 'nogit-src')
    os.makedirs(src, exist_ok=True)
    out = os.path.join(work, 'version.c')
    env = dict(os.environ)
    env['PATH'] = os.path.dirname(cmake)   # no git on the PATH: like make_release's reduced PATH
    # the script is the shared runtime's (CMakeLists.txt: ${RT}/cmake/version.cmake, passed as --version-cmake)
    check(os.path.isfile(script), 'A-8 version.cmake is where the build runs it: %s' % script)
    r = subprocess.run([cmake, '-DSRC=' + src, '-DOUT=' + out, '-DOVERRIDE=9.9.9', '-DCOMMIT=' + c, '-P',
                        script], capture_output=True, text=True, env=env)
    text = open(out).read() if os.path.isfile(out) else ''
    check(r.returncode == 0 and '"9.9.9, commit 0123456789"' in text,
          'A-8 version.cmake records COMMIT with no git on the PATH: %s%s'
          % (text.strip().splitlines()[-1:], '' if r.returncode == 0 else ' (cmake: %s)' % r.stderr.strip()[-300:]))


def test_icon_scan(work, cmake):
    """make_release's icon checks on a made-up icon (no game data)"""
    pal = bytes([0, 0, 0x00, 0xFF, 0xF0, 0x80, 0xFF, 0xFF] + [0] * 24)
    frame = bytes(((x * 3 + y) & 3) << 4 | ((x * 3 + y + 1) & 3) for y in range(32) for x in range(16))
    icon = pal + frame
    boot = bytearray(0x4000)
    for i in range(len(boot)):
        boot[i] = (i * 7 + 3) & 255
    at = 0x2004
    boot[0x300:0x30d] = b'ILLBLEED.SAV\0'   # a copy with no icon in front
    boot[at:at + len(icon)] = icon
    boot[at + len(icon):at + len(icon) + 13] = b'ILLBLEED.SAV\0'
    load = make_release.VMUICON_LOAD
    boot[0x1000:0x1008] = (load + at).to_bytes(4, 'little') + (load + at + 32).to_bytes(4, 'little')
    check(make_release.vmu_icon(bytes(boot)) == icon, 'icon: vmu_icon finds the made-up icon by its literal pool')
    nopool = bytearray(boot)
    nopool[0x1004:0x1008] = b'\0\0\0\0'
    check(make_release.vmu_icon(bytes(nopool)) is None, 'icon: without the literal pool, no icon')
    # a made-up .ico: two "images"
    img1, img2 = b'\x28' + bytes(range(256)) * 2, b'\x89PNG' + bytes(300)
    ico = (b'\0\0\1\0\2\0' + bytes([16, 16, 0, 0, 1, 0, 32, 0]) + len(img1).to_bytes(4, 'little') +
           (38).to_bytes(4, 'little') + bytes([0, 0, 0, 0, 1, 0, 32, 0]) + len(img2).to_bytes(4, 'little') +
           (38 + len(img1)).to_bytes(4, 'little') + img1 + img2)
    check(make_release.ico_images(ico) == [img1, img2], 'icon: ico_images reads the .ico directory')
    needles = make_release.icon_needles(bytes(boot), ico)
    check(len(needles) == 5, 'icon: 5 forms (raw, bitmap, .ico, 2 images): %d' % len(needles))
    pkg = os.path.join(work, 'icon-pkg')
    touch(os.path.join(pkg, 'README.md'), b'clean')
    touch(os.path.join(pkg, 'setup', 'x.bin'), b'xx' + frame + b'yy')
    touch(os.path.join(pkg, 'setup', 'y.dat'), b'..' + img2 + b'..')
    touch(os.path.join(pkg, 'game.ico'), b'not even an icon')
    bad = dict(make_release.icon_scan(make_release.package_files(pkg), needles))
    check(set(bad) == {os.path.join('setup', 'x.bin'), os.path.join('setup', 'y.dat'), 'game.ico'} and
          'README.md' not in bad, 'icon: the scan flags the bitmap, an .ico image and an .ico file: %s' % bad)
    check(any(n.endswith('.ico') for n in make_release.DENY_NAMES) and
          make_release.deny_scan(pkg, {}) and any(r == 'game.ico' for r, _ in make_release.deny_scan(pkg, {})),
          'icon: the deny-list refuses .ico files by name')
    check(not make_release.icon_scan(make_release.tracked_files(), needles),
          'icon: no file in git holds the made-up icon (the scan runs over the repository)')
    # the owner's own setup icon is allowed by its exact path only, and still
    # scanned for the game's icon
    own = os.path.join(work, 'own.ico')
    touch(own, b'owner artwork')
    check(not make_release.icon_scan([('dc-runtime/tools/setup/setup.ico', own)], needles) and
          make_release.icon_scan([('tools/other/setup.ico', own)], needles) and
          make_release.icon_scan([('setup.ico', own)], needles),
          'icon: only dc-runtime/tools/setup/setup.ico is allowed as an .ico')
    touch(own, b'..' + img2 + b'..')
    check(make_release.icon_scan([('dc-runtime/tools/setup/setup.ico', own)], needles),
          'icon: the allowed path holding the game icon is still flagged')
    check(make_release.pe_resource_types(b'not a PE file') == set() and gate.pe_resource_types(b'MZ') == set(),
          'icon: pe_resource_types of something that is not a PE file')
    for exe in (cmake, sys.executable):
        try:
            data = open(exe, 'rb').read()
        except OSError:
            continue
        check(make_release.pe_resource_types(data) == gate.pe_resource_types(data),
              'icon: gate.py and make_release.py read the same resource types from %s: %s'
              % (os.path.basename(exe), sorted(gate.pe_resource_types(data))))


def test_profile_records():
    """make_release refuses a profile without records for the hot statics
    (one trained before they were renamed)"""
    def show(names):
        return 'Counters:\n' + ''.join('  %s:\n    Hash: 0x0000000000000018\n    Counters: 1\n    Function count: %d\n'
                                       % (n, c) for n, c in names) + 'Instrumentation level: Front-end\n'
    hot = make_release.PROFILE_HOT_STATICS
    counts = make_release.profile_counts(show([(n, 1000 + i) for i, n in enumerate(hot)] + [('sub_8C145472', 7)]))
    check(counts.get(hot[0]) == 1000 and counts.get('sub_8C145472') == 7, 'profile: show output parsed: %s' % counts)
    check(make_release.profile_missing_hot(counts) == [], 'profile: all hot statics present')
    old = make_release.profile_counts(show([('aica_voice.c:fetch', 5)] + [(n, 9) for n in hot[1:]]))
    check(make_release.profile_missing_hot(old) == [hot[0]], 'profile: a record under the old name is missing')
    zero = make_release.profile_counts(show([(hot[0], 0)] + [(n, 9) for n in hot[1:]]))
    check(make_release.profile_missing_hot(zero) == [hot[0]], 'profile: a zero count counts as missing')
    check(make_release.profile_unwanted(counts) == [], 'profile: no dropped record')
    kept = make_release.profile_counts(show([(n, 9) for n in hot] + [(make_release.PROFILE_DROPPED[0], 3)]))
    check(make_release.profile_unwanted(kept) == [make_release.PROFILE_DROPPED[0]],
          'profile: a record DROP_RECORDS leaves out is refused')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--work', required=True)
    ap.add_argument('--cmake', default='')
    ap.add_argument('--version-cmake', default=os.path.join(ROOT, 'dc-runtime', 'cmake', 'version.cmake'))
    a = ap.parse_args()
    work = os.path.abspath(a.work)
    if os.path.isdir(work):
        for n in gate.LINK_NAMES:   # links first, never through them
            p = os.path.join(work, 'links', 'tree', n)
            if gate.is_junction(p):
                os.rmdir(p)
        shutil.rmtree(work)
    os.makedirs(work)
    test_choose_disc(work)
    test_remove_links(work)
    gated = test_promote(work)
    test_release_dir(work, gated)
    test_commit(work, a.cmake, a.version_cmake)
    test_icon_scan(work, a.cmake)
    test_profile_records()
    for n in gate.LINK_NAMES:
        p = os.path.join(work, 'links', 'tree', n)
        if gate.is_junction(p):
            os.rmdir(p)
    shutil.rmtree(work, ignore_errors=True)
    print('%s: %d failure(s)' % ('FAIL' if FAILS else 'PASS', len(FAILS)))
    return 1 if FAILS else 0


if __name__ == '__main__':
    sys.exit(main())
