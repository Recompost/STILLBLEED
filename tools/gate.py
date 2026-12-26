#!/usr/bin/env python3
"""The release gate: the one command that says whether a tag can ship.

  python -I tools/gate.py --tag v0.7.17 --toolchain-zip <trim.zip> --profile <file.profdata>
         --python-zip <python-3.11.9-embed-amd64.zip> [--disc <image>]
         [--work <empty folder>] [--jobs 3] [--allow-placeholders]
  python -I tools/gate.py --cleanup <work>
         (after a run, also a killed one: removes the worktree's junctions,
         then the worktree; never `git worktree remove` by hand)

Every input can also come from the environment: STILLBLEED_TOOLCHAIN_ZIP,
STILLBLEED_PROFILE, STILLBLEED_PYTHON_ZIP, STILLBLEED_DISC.  Without
--disc, the first line of build-ship/game/data/disc_image.txt (read only;
a relative line is relative to that data folder).  The disc must be a .gdi,
.cue or .chd: installed game data (illbleed.sbd) is refused, so the install
step always goes through setup's image readers.  Nothing under build/,
build-ship/ or build-pgo/ is written.

Steps (each one's output in <work>/logs/, each with a timeout that ends the
step's whole process tree; the first failure stops the gate):
  1. a clean detached worktree of the tag in <work>/tree, with extracted/ and
     testdata/ as junctions to this repository's (read only: the gate never
     writes into them, and removes only the junctions afterwards)
  2. the translator and the plain clang-cl Release build (build-plain)
  3. ctest --no-tests=error: FAILS on any failed, skipped (exit 77) or
     not-run test, so a tree without the game files cannot pass
  4. tools/golden.py --release on the plain exe
  5. tests/difftest/run_difftest.py --n 3000 --seed 1 --cc both (clang-cl and
     the release's llvm-mingw, always unpacked from --toolchain-zip after its
     SHA-256 is checked against make_release's pin; STILLBLEED_MINGW is
     ignored)
  6. tools/make_release.py (from the tree: the tag, the version, the reference
     install with golden, the Fast variant, the deny-list and privacy
     scans); it writes a -candidate zip.  --prerelease-in-gate: its own
     prerelease check is skipped, as step 10 runs it on the install, which
     step 9 requires to be byte-identical to that reference (~12 min saved)
  7. the unit tests on the release's own runtime build (llvm-mingw, PGO,
     ThinLTO: make_release's build-rt), with the same ctest rules as step 3
  8. without --allow-placeholders: make_release --verify-toolchain-url on the
     candidate (the compiled-in download URL must serve the pinned zip)
  9. the package installed with its own stillbleed-setup (console) from the
     disc into a non-ASCII folder under <work>/install, at another job count
     than make_release's reference build; its illbleed.exe must be
     byte-identical to the official SHA-256 make_release recorded in
     setup/expected.json (reproducible builds), and setup must have said so
 10. tools/prerelease_check.py --release --exe on the installed exe
 11. only when every step passed: gate-record.json (tag, commit, zip
     SHA-256) written and SHA256SUMS.txt rewritten, then the candidate
     renamed to the release name; a summary (also <work>/summary.txt): every
     step's verdict, the hitch and underrun lines, and the SHA-256 of the
     plain exe, the zip, the installed exe and the installed game folder

Game runs are headless (ILLBLEED_WINDOW=0, ILLBLEED_AUDIO=null, a scratch
ILLBLEED_INI) at below-normal priority.  Exit 0 only if every step passed.
--allow-placeholders passes through to make_release (the zip is then named
-UNGATED), skips step 8, and the run ends "GATE PASSED (UNGATED:
placeholders)": for a repository that is not published yet.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BELOW_NORMAL = 0x00004000
INSTALL_NAME = 'Spieler-\u00dcn\u00efc\u00f8d\u00e9-\u0442\u0435\u0441\u0442'   # a non-ASCII player folder
CANDIDATE_SUFFIX = '-candidate'   # = tools/make_release.py
LINK_NAMES = ('extracted', 'testdata')   # the worktree's junctions to this repository's folders
# every step's limit in seconds (R3-3: a hung step must not hold the junctions forever)
TIMEOUTS = {'worktree': 600, 'recomp': 1800, 'configure': 600, 'build': 3600, 'ctest': 3600, 'golden': 3600,
            'difftest': 3 * 3600, 'make_release': 5 * 3600, 'build_mingw': 3600, 'ctest_mingw': 3600,
            'toolchain_url': 900, 'install': 3 * 3600, 'prerelease_installed': 3600}


class Gate:
    def __init__(self, work):
        self.work = work
        self.logs = os.path.join(work, 'logs')
        os.makedirs(self.logs, exist_ok=True)
        self.lines = []
        self.failed = False

    def say(self, msg):
        line = f'[{time.strftime("%H:%M:%S")}] {msg}'
        print(line, flush=True)
        self.lines.append(line)
        with open(os.path.join(self.work, 'summary.txt'), 'a', encoding='utf-8') as f:
            f.write(line + '\n')

    def run(self, name, cmd, cwd, env, timeout=None):
        """run cmd, its output to logs/<name>.txt; (exit code, output).  Every
        step has a limit (TIMEOUTS by the step's name); past it the step's
        whole process tree is ended (a hung game under ctest, a compiler
        under cmake) and the step fails."""
        timeout = timeout or TIMEOUTS.get(name) or 3600
        log = os.path.join(self.logs, name + '.txt')
        t0 = time.time()
        with open(log, 'w', encoding='utf-8', errors='replace') as f:
            f.write('$ ' + ' '.join(cmd) + '\n')
            f.flush()
            try:
                p = subprocess.Popen(cmd, cwd=cwd, env=env, stdout=f, stderr=subprocess.STDOUT,
                                     creationflags=BELOW_NORMAL if os.name == 'nt' else 0)
                try:
                    code = p.wait(timeout=timeout)
                except subprocess.TimeoutExpired:
                    kill_tree(p)
                    code = -1
                    f.write(f'\n[gate] timed out after {timeout} s: the process tree was ended\n')
            except OSError as e:
                code = -2
                f.write(f'\n[gate] cannot run: {e}\n')
        with open(log, encoding='utf-8', errors='replace') as f:
            out = f.read()
        self.say(f'{name}: exit {code} ({time.time() - t0:.0f} s), log {log}')
        return code, out

    def verdict(self, name, ok, detail=''):
        self.say(f'{"PASS" if ok else "FAIL"}  {name}{": " + detail if detail else ""}')
        if not ok:
            self.failed = True
        return ok


def kill_tree(p):
    """ends p and every process it started"""
    if os.name == 'nt':
        subprocess.run(['taskkill', '/T', '/F', '/PID', str(p.pid)], capture_output=True)
    try:
        p.kill()
    except OSError:
        pass
    try:
        p.wait(timeout=60)
    except subprocess.TimeoutExpired:
        pass


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def pe_resource_types(data):
    """the top-level resource types of a PE file (3 RT_ICON, 14 RT_GROUP_ICON,
    24 RT_MANIFEST); = tools/make_release.py (the gate runs on its own)"""
    try:
        if data[:2] != b'MZ':
            return set()
        pe = int.from_bytes(data[0x3c:0x40], 'little')
        if data[pe:pe + 4] != b'PE\0\0':
            return set()
        nsec = int.from_bytes(data[pe + 6:pe + 8], 'little')
        optsz = int.from_bytes(data[pe + 20:pe + 22], 'little')
        opt = pe + 24
        ddir = opt + (112 if data[opt:opt + 2] == b'\x0b\x02' else 96)
        rva = int.from_bytes(data[ddir + 16:ddir + 20], 'little')   # data directory 2: resources
        if not rva:
            return set()
        for k in range(nsec):
            s = opt + optsz + 40 * k
            vsize, vaddr, rawsize, rawptr = (int.from_bytes(data[s + 8 + 4 * m:s + 12 + 4 * m], 'little')
                                             for m in range(4))
            if vaddr <= rva < vaddr + max(vsize, rawsize):
                off = rawptr + rva - vaddr
                named = int.from_bytes(data[off + 12:off + 14], 'little')
                ids = int.from_bytes(data[off + 14:off + 16], 'little')
                return {n for n in (int.from_bytes(data[off + 16 + 8 * m:off + 20 + 8 * m], 'little')
                                    for m in range(named + ids)) if not n & 0x80000000}
    except (IndexError, ValueError):
        pass
    return set()


def walk_no_links(top):
    """(files, reparse points) under top, never entering a junction or a
    symbolic link (Python 3.11's os.walk enters junctions)"""
    files, links, todo = [], [], [top]
    while todo:
        d = todo.pop()
        with os.scandir(d) as it:
            for e in it:
                if is_junction(e.path) or e.is_symlink():
                    links.append(e.path)
                elif e.is_dir(follow_symlinks=False):
                    todo.append(e.path)
                else:
                    files.append(e.path)
    return files, links


def sha256_tree(top):
    """one hash for a folder: every file's relative path (/-separated) and SHA-256, sorted"""
    files, links = walk_no_links(top)
    rows = [os.path.relpath(p, top).replace(os.sep, '/') + '\0' + sha256_file(p) for p in files]
    rows += [os.path.relpath(p, top).replace(os.sep, '/') + '\0link' for p in links]
    rows.sort()
    return hashlib.sha256('\n'.join(rows).encode('utf-8')).hexdigest(), len(rows)


def is_junction(p):
    try:
        st = os.lstat(p)
    except OSError:
        return False
    return bool(getattr(st, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def cleanup(work):
    """review 3 R3-3: after a gate run, also one that was killed before its
    own cleanup ran.  The worktree's extracted/ and testdata/ are junctions
    to this repository's folders (not in git): they are removed as links
    first, then nothing in the tree may be a link, and only then does git
    remove the worktree."""
    work = os.path.abspath(work)
    tree = os.path.join(work, 'tree')
    if not os.path.isdir(tree):
        print(f'gate --cleanup: no worktree at {tree}')
        subprocess.run(['git', '-C', ROOT, 'worktree', 'prune'])
        return 0
    for n in LINK_NAMES:
        p = os.path.join(tree, n)
        if is_junction(p):
            os.rmdir(p)   # the link only
            print(f'removed the junction {p}')
    _, links = walk_no_links(tree)
    if links:
        print('gate --cleanup: links remain in the worktree, so it is NOT removed (remove each link with rmdir, '
              'then run this again):')
        for p in links:
            print('  ' + p)
        return 1
    r = subprocess.run(['git', '-C', ROOT, 'worktree', 'remove', '--force', tree])
    if r.returncode != 0:
        print('gate --cleanup: git worktree remove failed')
        return 1
    print(f'removed the worktree {tree}; the rest of {work} (logs, dist, install) stays')
    return 0


def junction(link, target):
    if os.path.exists(link) or is_junction(link):
        return is_junction(link)
    return subprocess.run(['cmd', '/c', 'mklink', '/J', link, target], capture_output=True).returncode == 0


def unjunction(link):
    """removes the link only (never the folder it points to)"""
    if is_junction(link):
        os.rmdir(link)


def remove_links(g, links, cleanup_cmd):
    """review 4 A-9: the end of every run, also a failed one.  Each link is
    removed on its own (one that cannot be removed must not leave the next in
    place), a failure is reported, and the closing hint is always printed."""
    left = []
    for l in links:
        try:
            unjunction(l)
        except OSError as e:
            left.append(l)
            g.say(f'WARNING: could not remove the junction {l} ({e})')
    if left:
        g.say(f'junctions remain in the worktree: run {cleanup_cmd} before deleting anything there')
    g.say(f'the worktree stays for inspection; when done: {cleanup_cmd}')
    return not left


DISC_KINDS = ('.gdi', '.cue', '.chd')


def choose_disc(given, disc_image_txt):
    """(disc, None) or (None, why).  Review 4 A-7: the gate's install must
    read a real image through setup's GDI / CUE / CHD readers, so the
    installed game data (illbleed.sbd, which disc_image.txt names after an
    install with the game data) is refused, given or by default."""
    disc = given
    src = '--disc'
    if not disc:
        src = disc_image_txt
        if os.path.isfile(disc_image_txt):
            with open(disc_image_txt, encoding='utf-8-sig') as f:
                disc = f.readline().strip()
            if disc and not os.path.isabs(disc):   # relative to data\ (setup's rule)
                disc = os.path.join(os.path.dirname(disc_image_txt), disc)
    if not disc:
        return None, 'no disc image (--disc, or build-ship/game/data/disc_image.txt)'
    if os.path.splitext(disc)[1].lower() not in DISC_KINDS:
        return None, (f'{disc} (from {src}) is not a disc image: the gate installs from a .gdi, .cue or .chd so '
                      'that setup\'s image readers are tested (installed game data, illbleed.sbd, is not one); '
                      'pass --disc <image>')
    if not os.path.isfile(disc):
        return None, f'the disc image {disc} (from {src}) does not exist'
    return disc, None


def msvc_env(base):
    """the environment of vcvars64.bat (clang-cl needs the MSVC libraries and SDK)"""
    pf = os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')
    vswhere = os.path.join(pf, 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    roots = []
    if os.path.exists(vswhere):
        r = subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                            'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'],
                           capture_output=True, text=True)
        roots += [x.strip() for x in r.stdout.splitlines() if x.strip()]
    roots.append(os.path.join(pf, 'Microsoft Visual Studio', '2022', 'BuildTools'))
    for r in roots:
        bat = os.path.join(r, 'VC', 'Auxiliary', 'Build', 'vcvars64.bat')
        if os.path.exists(bat):
            out = subprocess.run(f'cmd /c ""{bat}" >nul 2>nul && set"', capture_output=True, text=True,
                                 env=base, shell=False).stdout
            env = dict(base)
            for line in out.splitlines():
                k, sep, v = line.partition('=')
                if sep and k:
                    env[k] = v
            return env
    return None


def find_llvm_bin(env, given):
    if given:
        return given
    w = shutil.which('clang-cl', path=env.get('PATH', ''))
    if w:
        return os.path.dirname(w)
    scoop = os.path.join(os.path.expanduser('~'), 'scoop', 'apps', 'llvm', 'current', 'bin')
    return scoop if os.path.exists(os.path.join(scoop, 'clang-cl.exe')) else None


def pinned_toolchain_sha(tree):
    """make_release's TOOLCHAIN_SHA256, read from the tree being gated"""
    with open(os.path.join(tree, 'tools', 'make_release.py'), encoding='utf-8') as f:
        m = re.search(r"^TOOLCHAIN_SHA256 = '([0-9a-f]{64})'", f.read(), re.M)
    return m.group(1) if m else None


def install_jobs(jobs):
    """the gate's install runs at another job count than make_release's
    reference build: the exe must not depend on it"""
    return jobs - 1 if jobs > 1 else 2


def official_exe_sha(zp):
    """(the official SHA-256 of the default (lto) build, recorded by
    make_release in the package's setup/expected.json, None) or (None, why)"""
    try:
        with zipfile.ZipFile(zp) as z:
            names = [n for n in z.namelist() if n.lower().endswith('/setup/expected.json')]
            if len(names) != 1:
                return None, f'; no single setup/expected.json in the zip ({names})'
            exp = json.loads(z.read(names[0]).decode('utf-8'))
        key = exp['toolchain']['id'] + '/lto'
        sha = exp.get('exe_sha256', {}).get(key)
        return (sha, None) if sha else (None, f'; expected.json has no exe_sha256 for {key}')
    except (OSError, ValueError, KeyError, zipfile.BadZipFile) as e:
        return None, f'; expected.json unreadable: {e}'


def unpack_mingw(gate, zip_path):
    """the llvm-mingw players get, from the zip whose SHA-256 the caller
    checked (R3-5: never a compiler named by the environment)"""
    dest = os.path.join(gate.work, 'toolchain')
    if not os.path.isdir(dest):
        with zipfile.ZipFile(zip_path) as z:
            z.extractall(dest)
    for d, _, files in os.walk(dest):
        if 'clang.exe' in files and os.path.basename(d) == 'bin':
            return os.path.dirname(d)
    return None


def ctest_verdict(g, what, code, out):
    """every test ran and passed: a skip (exit 77) or a test not run fails"""
    skipped = re.findall(r'^\s*\d+/\d+ Test\s+#\d+: (\S+) .*\*\*\*(?:Skipped|Not Run)', out, re.M)
    notrun = 'did not run' in out or 'Not Run' in out
    # "100% tests passed out of 25" (CMake 3.29+) or "100% tests passed, 0 tests failed out of 25"
    m = re.search(r'(\d+)% tests passed(?:, (\d+) tests? failed)? out of (\d+)', out)
    return g.verdict(f'{what}: every test ran and passed (a skip is a failure)', code == 0 and m is not None and
                     m.group(1) == '100' and (m.group(2) or '0') == '0' and not skipped and not notrun,
                     (m.group(0) if m else 'no summary') + (f'; skipped: {", ".join(skipped)}' if skipped else ''))


def promote(g, rel_dir, zp, a, commit, ungated):
    """R3-1: the candidate becomes the release only here, after every step
    passed: gate-record.json and SHA256SUMS.txt are written first, under the
    names the files are about to get, and only then is the candidate renamed
    (with its file list).  Review 4 A-9: a run stopped in between leaves a
    candidate with its record, never a release-named zip without one."""
    base = os.path.basename(zp)
    final = base[:-len(CANDIDATE_SUFFIX + '.zip')] + '.zip'
    fz = os.path.join(rel_dir, final)
    lst = zp[:-len('.zip')] + '.files.sha256'
    renames = [(zp, fz)]
    if os.path.isfile(lst):
        renames.append((lst, fz[:-len('.zip')] + '.files.sha256'))
    after = {os.path.basename(s): os.path.basename(d) for s, d in renames}
    zsha = sha256_file(zp)
    rec = {'tag': a.tag, 'commit': commit, 'zip': final, 'zip_sha256': zsha,
           # what every install of this release builds (the gate's own install did)
           'illbleed_exe_sha256': getattr(g, 'official_exe', None),
           'gated': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), 'ungated': ungated}
    with open(os.path.join(rel_dir, 'gate-record.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(rec, f, indent=1)
        f.write('\n')
    assets = sorted((after.get(x, x), x) for x in os.listdir(rel_dir)
                    if x != 'SHA256SUMS.txt' and not x.endswith('.part'))
    with open(os.path.join(rel_dir, 'SHA256SUMS.txt'), 'w', newline='\n') as f:
        for name, now in assets:
            f.write(f'{sha256_file(os.path.join(rel_dir, now))}  {name}\n')
    for s, d in renames:
        os.replace(s, d)
    g.say(f'release {final}: sha256 {zsha}, commit {commit} (gate-record.json, SHA256SUMS.txt)')


def main():
    # the install folder's name is not ASCII: a redirected stdout is cp1252 on
    # Windows, where printing it raised UnicodeEncodeError and ended the gate
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding='utf-8', errors='replace')
        except (AttributeError, ValueError):
            pass
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--tag', help='the tag to gate, e.g. v0.7.17')
    ap.add_argument('--cleanup', metavar='WORK', help="remove a run's worktree safely (its junctions first)")
    ap.add_argument('--toolchain-zip', default=os.environ.get('STILLBLEED_TOOLCHAIN_ZIP', ''))
    ap.add_argument('--profile', default=os.environ.get('STILLBLEED_PROFILE', ''))
    ap.add_argument('--python-zip', default=os.environ.get('STILLBLEED_PYTHON_ZIP', ''))
    ap.add_argument('--disc', default=os.environ.get('STILLBLEED_DISC', ''))
    ap.add_argument('--llvm-bin', default='', help='folder with clang-cl.exe (default: PATH, then scoop)')
    ap.add_argument('--work', default='', help='an empty or new folder (default: a new temporary one)')
    ap.add_argument('--jobs', type=int, default=3)
    ap.add_argument('--test-jobs', type=int, default=2, help='tests at once: most of them run the game (default 2)')
    ap.add_argument('--allow-placeholders', action='store_true')
    a = ap.parse_args()
    if a.cleanup:
        return cleanup(a.cleanup)
    if not a.tag:
        ap.error('--tag is required (or --cleanup <work>)')
    if os.environ.get('STILLBLEED_MINGW'):
        print('gate: STILLBLEED_MINGW is ignored: the difftest uses the llvm-mingw of --toolchain-zip, the one '
              'players get (review 3 R3-5)')

    missing = [n for n, v in (('--toolchain-zip', a.toolchain_zip), ('--profile', a.profile),
                              ('--python-zip', a.python_zip)) if not v or not os.path.isfile(v)]
    if missing:
        print('gate: missing or not a file: ' + ', '.join(missing))
        return 2
    disc, why = choose_disc(a.disc, os.path.join(ROOT, 'build-ship', 'game', 'data', 'disc_image.txt'))
    if why:
        print('gate: ' + why)
        return 2
    version = a.tag[1:] if a.tag.startswith('v') else a.tag
    r = subprocess.run(['git', '-C', ROOT, 'rev-parse', '--verify', '--quiet', f'refs/tags/{a.tag}^{{commit}}'],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print(f'gate: no tag {a.tag}')
        return 2
    commit = r.stdout.strip()
    work = os.path.abspath(a.work) if a.work else tempfile.mkdtemp(prefix='stillbleed_gate_')
    os.makedirs(work, exist_ok=True)
    if os.listdir(work):
        print(f'gate: {work} is not empty')
        return 2
    g = Gate(work)
    g.say(f'gate {a.tag} ({commit[:12]}) in {work}')
    tree = os.path.join(work, 'tree')
    links = [os.path.join(tree, n) for n in LINK_NAMES]
    cleanup_cmd = f'python -I tools/gate.py --cleanup "{work}"'
    # R3-3: if this run is killed, the finally below does not run
    g.say(f'NOTE: {tree} gets junctions to this repository\'s extracted\\ and testdata\\ (not in git). If this run '
          f'is killed, remove them with: {cleanup_cmd}  (never git worktree remove: it may delete through them)')
    try:
        return run_gate(g, a, version, disc, tree, links, commit)
    finally:
        remove_links(g, links, cleanup_cmd)


def run_gate(g, a, version, disc, tree, links, commit):
    code, _ = g.run('worktree', ['git', '-C', ROOT, 'worktree', 'add', '--detach', tree, a.tag], ROOT, os.environ)
    if not g.verdict('a clean worktree of the tag', code == 0):
        return 1
    for l, t in zip(links, (os.path.join(ROOT, 'extracted'), os.path.join(ROOT, 'testdata'))):
        if not g.verdict(f'junction {os.path.basename(l)}', os.path.isdir(t) and junction(l, t), t):
            return 1
    env = msvc_env(dict(os.environ))
    if not g.verdict('the MSVC environment (vcvars64.bat)', env is not None):
        return 1
    llvm = find_llvm_bin(env, a.llvm_bin)
    if not g.verdict('clang-cl', bool(llvm), llvm or 'not found (--llvm-bin)'):
        return 1
    env['PATH'] = llvm + os.pathsep + env.get('PATH', '')
    ini = os.path.join(g.work, 'gate.ini')
    open(ini, 'w').close()
    env.update({'ILLBLEED_WINDOW': '0', 'ILLBLEED_AUDIO': 'null', 'ILLBLEED_INI': ini})
    py = sys.executable
    j = str(a.jobs)

    code, _ = g.run('recomp', [py, '-I', 'dc-runtime/recomp/recomp.py', 'extracted/files/1ST_READ.BIN', 'build-gen'], tree, env)
    if not g.verdict('the translator', code == 0):
        return 1
    gen = os.path.join(tree, 'build-gen').replace('\\', '/')
    code, _ = g.run('configure', ['cmake', '-S', '.', '-B', 'build-plain', '-G', 'Ninja', '-DCMAKE_C_COMPILER=clang-cl',
                                  '-DCMAKE_BUILD_TYPE=Release', f'-DGEN_DIR={gen}',
                                  # the updater's test hook, for qm_update_row; the package's build never has it
                                  '-DDCRT_UPDATER_TEST=ON'], tree, env)
    if not g.verdict('configure (clang-cl, Release)', code == 0):
        return 1
    code, _ = g.run('build', ['cmake', '--build', 'build-plain', '-j', j], tree, env)
    plain = os.path.join(tree, 'build-plain', 'illbleed.exe')
    if not g.verdict('the plain build', code == 0 and os.path.isfile(plain)):
        return 1
    g.say(f'plain exe sha256 {sha256_file(plain)}')

    code, out = g.run('ctest', ['ctest', '--no-tests=error', '-j', str(a.test_jobs)], os.path.join(tree, 'build-plain'), env)
    ctest_verdict(g, 'ctest (clang-cl)', code, out)

    code, out = g.run('golden', [py, '-I', 'tools/golden.py', '--release', '--exe', plain], tree, env)
    g.verdict('golden --release', code == 0, (out.strip().splitlines() or [''])[-1])

    pin = pinned_toolchain_sha(tree)
    zsha = sha256_file(a.toolchain_zip)
    mingw = None
    if g.verdict('--toolchain-zip is the pinned toolchain', bool(pin) and zsha == pin,
                 f'SHA-256 {zsha[:16]}..., make_release pins {(pin or "nothing")[:16]}...'):
        mingw = unpack_mingw(g, a.toolchain_zip)
    if g.verdict('llvm-mingw for the difftest (from the pinned zip)', bool(mingw) and os.path.isdir(mingw),
                 mingw or 'not in the zip'):
        code, out = g.run('difftest', [py, '-I', 'dc-runtime/tests/difftest/run_difftest.py', '--n', '3000', '--seed', '1',
                                       '--cc', 'both', '--mingw', mingw], tree, env)
        diffs = re.findall(r'^.*(?:mismatch|differ|diverg).*$', out, re.M | re.I)
        g.verdict('difftest --cc both', code == 0, '; '.join(x.strip() for x in diffs[-2:]))

    if g.failed:
        g.say('the checks of the tree failed: no package')
        return 1

    dist, mrw = os.path.join(g.work, 'dist'), os.path.join(g.work, 'make_release')
    cmd = [py, '-I', 'tools/make_release.py', '--disc', disc, '--toolchain-zip', a.toolchain_zip, '--profile', a.profile,
           '--python-zip', a.python_zip, '--version', version, '--jobs', j, '--out', dist, '--work', mrw,
           '--prerelease-in-gate']   # run once, below, on the install (checked byte-identical to the reference)
    if a.allow_placeholders:
        cmd.append('--allow-placeholders')
    code, out = g.run('make_release', cmd, tree, env)
    for line in out.splitlines():
        if re.search(r'release gate|WARN|placeholder|deny-list|privacy|prerelease check:|default: ', line):
            g.say('  make_release: ' + line.strip()[:240])
    zips = []
    vd = os.path.join(dist, version)
    if os.path.isdir(vd):
        zips = [os.path.join(vd, n) for n in os.listdir(vd) if n.startswith('STILLBLEED-') and n.endswith('.zip')]
    if not g.verdict('make_release (a -candidate zip)', code == 0 and len(zips) == 1 and
                     zips[0].endswith(CANDIDATE_SUFFIX + '.zip'), zips[0] if zips else 'no zip'):
        return 1
    zp = zips[0]
    g.say(f'candidate {os.path.basename(zp)} sha256 {sha256_file(zp)}')

    # R3-5: the unit tests on the compiler and flags players get (make_release's
    # runtime build: llvm-mingw, PGO, ThinLTO), not only on clang-cl
    brt = os.path.join(mrw, 'build-rt')
    code, _ = g.run('build_mingw', ['cmake', '--build', brt, '-j', j], tree, env)
    if g.verdict('the unit tests built with the release runtime (llvm-mingw)', code == 0):
        code, out = g.run('ctest_mingw', ['ctest', '--no-tests=error', '-j', str(a.test_jobs)], brt, env)
        ctest_verdict(g, 'ctest (llvm-mingw, the release runtime)', code, out)

    # R3-2: the download every player starts with
    ungated = []
    if a.allow_placeholders:
        ungated.append('placeholders')
        g.say('SKIP  the toolchain URL check (--allow-placeholders: the URL is a placeholder): UNGATED')
    else:
        code, out = g.run('toolchain_url', [py, '-I', 'tools/make_release.py', '--verify-toolchain-url', zp], tree,
                          env)
        g.verdict('the compiled-in toolchain URL serves the pinned zip', code == 0,
                  (out.strip().splitlines() or [''])[-1])
    if g.failed:
        g.say('GATE FAILED for ' + a.tag)
        return 1

    inst = os.path.join(g.work, 'install', INSTALL_NAME)
    os.makedirs(inst, exist_ok=True)
    with zipfile.ZipFile(zp) as z:
        z.extractall(inst)
    setup = os.path.join(inst, 'STILLBLEED', 'setup', 'stillbleed-setup.exe')
    game = os.path.join(inst, 'STILLBLEED', 'game')
    # a second, independent build of the reference: another folder (not
    # ASCII), its own cache, another time and another job count
    ij = install_jobs(a.jobs)
    code, out = g.run('install', [setup, '--disc', disc, '--out', game, '--cache', os.path.join(inst, 'cache'),
                                  '--toolchain', a.toolchain_zip, '--jobs', str(ij)], inst, env, timeout=3 * 3600)
    exe = os.path.join(game, 'illbleed.exe')
    last = [x for x in out.splitlines() if x.strip() and not x.startswith('progress')][-3:]
    if not g.verdict('the install (stillbleed-setup, console, non-ASCII folder)', code == 0 and os.path.isfile(exe),
                     ' | '.join(last)):
        return 1
    # the game's icon: made from the disc by setup, embedded in the installed
    # exe; never in the shipped zip
    with open(exe, 'rb') as f:
        rtypes = pe_resource_types(f.read())
    g.verdict('the installed exe has the game\'s icon from the disc (RT_ICON, RT_GROUP_ICON)',
              {3, 14} <= rtypes, f'resource types {sorted(rtypes)}')
    with zipfile.ZipFile(zp) as z:
        icos = [n for n in z.namelist() if n.lower().endswith(('.ico', '.res')) or 'illbleed_icon' in n.lower()]
    g.verdict('the shipped zip holds no icon file', not icos, ', '.join(icos[:5]))
    # reproducible: the install's exe is byte for byte the reference build
    # make_release recorded in expected.json (the SHA-256 a release publishes)
    esha = sha256_file(exe)
    official, why = official_exe_sha(zp)
    g.official_exe = official if official == esha else None
    g.verdict(f'the installed exe is byte-identical to the official build (expected.json; reference -j{a.jobs}, '
              f'install -j{ij}, other folders and caches)', official is not None and esha == official,
              f'SHA-256 {esha}' + (f', official {official}' if official and official != esha else '') + (why or ''))
    try:
        with open(os.path.join(game, 'build.json'), encoding='utf-8') as f:
            matched = json.load(f).get('exe_matches_official')
    except (OSError, ValueError):
        matched = None
    g.verdict('setup reported the match (build.json exe_matches_official, "matches the official build exactly")',
              matched is True and 'Your build matches the official build exactly' in out,
              f'exe_matches_official {matched}')
    th, nfiles = sha256_tree(game)
    g.say(f'installed exe sha256 {esha}')
    g.say(f'installed game folder sha256 {th} ({nfiles} files, right after the install)')

    test_display = os.path.join(tree, 'build-plain', 'test_display.exe')
    code, out = g.run('prerelease_installed', [py, '-I', 'tools/prerelease_check.py', '--release', '--exe', exe,
                                               '--display-test', test_display], tree, env, timeout=3600)
    for line in out.splitlines():
        if re.search(r'hitch|statistics lines|underrun|prerelease check:', line):
            g.say('  prerelease: ' + line.strip()[:240])
    g.verdict('prerelease_check --release on the installed exe', code == 0)

    if g.failed:
        g.say(f'GATE FAILED for {a.tag}: {os.path.basename(zp)} stays a candidate')
        return 1
    promote(g, vd, zp, a, commit, ungated)
    g.say(f'GATE PASSED for {a.tag}' + (f' (UNGATED: {", ".join(ungated)})' if ungated else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
