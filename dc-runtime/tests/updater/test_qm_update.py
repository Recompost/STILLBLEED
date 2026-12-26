"""The quick menu's "Update to v<latest>" row in the game, against a local
fake release (a loopback HTTP server; never GitHub).

The game must be built with the updater's test hook (-DDCRT_UPDATER_TEST=ON,
never a release); without it this SKIPs (exit 77).  Each case copies the
game into a temporary release layout (<root>\\game\\<exe> with build.json,
<root>\\<stub>, <root>\\setup\\<setup>), points DCRT_UPDATE_TEST_API
at the server and drives the menus headless (DCRT_OVERLAY_CLICKS):

  offered   Settings > Help "Check for updates" (the player's own check)
            finds 9.9.9: the row is there above Quit game, the list goes
            round past it both ways, the first A only asks, the second
            downloads it (no notice) and, the menu still up, starts the
            install (the fake release's stub is not a program, so the start
            fails and the game runs on)
  no-check  nobody checks: no row, and the server is never asked
  launcher  build.json says a launcher installed it: the check is not
            offered, no row, the server is never asked

  python -I test_qm_update.py --exe <game exe> --bin <1ST_READ.BIN> --work <dir>
         [--product DCGame] [--stub DCGame.exe] [--setup dcgame-setup.exe]
"""
import argparse
import hashlib
import http.server
import io
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import zipfile

SKIP = 77
VERSION = '9.9.9'
REPO = 'test/DCGame'
BASE_ENV = {
    'DCRT_RTC': '1000000000', 'DCRT_INI': 'none', 'DCRT_FAST': '1', 'DCRT_WINDOW': '0',
    'DCRT_AUDIO': 'null', 'DCRT_HOST_INPUT': '0', 'DCRT_OUTPUT_SIZE': '640x480', 'DCRT_PVR_THREADS': '1',
}
SCRIPT = '# the boot, nothing pressed (the menus are driven by DCRT_OVERLAY_CLICKS)\n1500 -\nexit\n'


class Site:
    routes = {}
    hits = []


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        Site.hits.append(self.path)
        r = Site.routes.get(self.path)
        if r is None:
            self.send_response(404)
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        self.send_response(200)
        self.send_header('Content-Length', str(len(r)))
        self.end_headers()
        self.wfile.write(r)


def publish(base, product, stub, setup):
    b = io.BytesIO()
    with zipfile.ZipFile(b, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, data in [(f'{product}/', b''), (f'{product}/{stub}', b'MZ not really a program'),
                           (f'{product}/setup/', b''), (f'{product}/setup/{setup}', b'MZ not really setup either'),
                           (f'{product}/setup/expected.json', json.dumps({'version': VERSION}).encode())]:
            z.writestr(name, data)
    zb = b.getvalue()
    zname = f'{product}-v{VERSION}-Windows-x64.zip'
    dl = f'/{REPO}/releases/download/v{VERSION}/'
    sums = f'{hashlib.sha256(zb).hexdigest()}  {zname}\n'.encode()
    rel = {'tag_name': f'v{VERSION}', 'name': f'{product} {VERSION}', 'draft': False, 'prerelease': False,
           'html_url': f'{base}/{REPO}/releases/tag/v{VERSION}', 'body': '## Fixed\n\n- A test release.',
           'assets': [{'name': zname, 'size': len(zb), 'browser_download_url': f'{base}{dl}{zname}'},
                      {'name': 'SHA256SUMS.txt', 'size': len(sums), 'browser_download_url': f'{base}{dl}SHA256SUMS.txt'}]}
    Site.routes = {f'/repos/{REPO}/releases/latest': json.dumps(rel).encode(), dl + 'SHA256SUMS.txt': sums,
                   dl + zname: zb}


def layout(root, exe, stub, setup, launcher):
    game = os.path.join(root, 'game')
    os.makedirs(os.path.join(root, 'setup'))
    os.makedirs(game)
    shutil.copy2(exe, os.path.join(game, os.path.basename(exe)))
    with open(os.path.join(game, 'build.json'), 'w') as f:
        json.dump({'version': '1.0.0', 'launcher': launcher}, f)
    for p in (os.path.join(root, stub), os.path.join(root, 'setup', setup)):
        with open(p, 'wb') as f:
            f.write(b'MZ placeholder')
    return os.path.join(game, os.path.basename(exe))


def run(name, a, base, clicks, launcher, expect, reject):
    root = os.path.join(a.work, name)
    exe = layout(root, a.exe, a.stub, a.setup, launcher)
    work = os.path.join(root, 'run')
    os.makedirs(work)
    script = os.path.join(work, 'script.txt')
    with open(script, 'w') as f:
        f.write(SCRIPT)
    env = {k: v for k, v in os.environ.items() if not k.startswith(('DCRT_', 'ILLBLEED_', 'STILLBLEED_'))}
    env.update(BASE_ENV)
    env.update({'DCRT_INPUT_SCRIPT': script, 'DCRT_VMU': os.path.join(work, 'vmu.bin'),
                'DCRT_SAVESTATE_DIR': work, 'DCRT_BUGREPORT_DIR': os.path.join(work, 'bugreports'),
                'DCRT_PIPELINE_CACHE': os.path.join(work, 'pipelines.bin'), 'DCRT_OVERLAY_CLICKS': clicks,
                'DCRT_UPDATE_TEST_API': base, 'DCRT_UPDATE_TEST_REPO': REPO})
    Site.hits = []
    flags = 0x40 if os.name == 'nt' else 0   # IDLE_PRIORITY_CLASS
    try:
        p = subprocess.run([exe, a.bin], cwd=work, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=a.timeout, creationflags=flags)
        out, code = p.stdout, p.returncode
    except subprocess.TimeoutExpired as e:
        out, code = e.stdout or b'', None
    log = out.decode('utf-8', 'replace').splitlines()
    with open(os.path.join(work, 'run.log'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(log) + '\n')
    why = []
    if code != 0:
        why.append(f'exit code {code}')
    for rx in expect:
        if not any(re.search(rx, ln) for ln in log):
            why.append(f'no line matches {rx!r}')
    for rx in reject:
        hit = next((ln for ln in log if re.search(rx, ln)), None)
        if hit:
            why.append(f'unwanted line: {hit}')
    if not launcher and name == 'offered':
        if f'/repos/{REPO}/releases/latest' not in Site.hits:
            why.append('the check never reached the server')
        if not any(h.endswith('.zip') for h in Site.hits):
            why.append('the release was not downloaded')
    elif Site.hits:
        why.append(f'the server was asked: {Site.hits}')
    staged = os.path.isfile(os.path.join(root, 'update', 'staging', '.stillbleed-update'))
    if staged != (name == 'offered'):
        why.append('staged' if staged else 'not staged')
    print(f'{"PASS" if not why else "FAIL"}  {name}' + ('' if not why else ': ' + '; '.join(why)))
    if why:
        print('      ' + '\n      '.join([ln for ln in log if '[overlay]' in ln or '[update]' in ln][-40:]))
    return not why


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', required=True)
    ap.add_argument('--bin', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--product', default='DCGame')
    ap.add_argument('--stub', default='DCGame.exe')
    ap.add_argument('--setup', default='dcgame-setup.exe')
    ap.add_argument('--timeout', type=int, default=600)
    a = ap.parse_args()
    if not os.path.isfile(a.exe) or not os.path.isfile(a.bin):
        print('SKIP: no game or no extracted 1ST_READ.BIN')
        return SKIP
    with open(a.exe, 'rb') as f:
        if b'DCRT_UPDATE_TEST_API' not in f.read():
            print('SKIP: the game has no updater test hook (configure with -DDCRT_UPDATER_TEST=ON)')
            return SKIP
    if os.path.isdir(a.work):
        shutil.rmtree(a.work)
    os.makedirs(a.work)
    srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    base = f'http://127.0.0.1:{srv.server_address[1]}'
    publish(base, a.product, a.stub, a.setup)
    def row(v, label):
        return r'v%d quick menu row "%s"' % (v, label)
    ok = True
    # the player's own check, then the list: Up from Resume goes round to Quit
    # game, Update is above it, and Down past Quit game goes back round to Resume
    ok &= run('offered', a, base,
              '600:open=help;601:click=Check for updates;602:close;'
              '900:quick;901:key=Up;902:key=Up;903:key=Down;904:key=Down;905:qmfocus=Update;906:key=Enter;'
              '910:key=Enter;1450:close', False,
              [r'clicked "Check for updates"', row(901, 'Quit game'), row(902, 'Update'), row(903, 'Quit game'),
               row(904, 'Resume'), row(906, 'Update'), r'Update to 9\.9\.9: again to confirm',
               r'Update to 9\.9\.9: confirmed \(downloading\)',
               r'Update to 9\.9\.9: the install did not start \(The installer could not be started'],
              [r'no quick menu row "Update"'])
    # nobody checks: no row (Up twice from Resume: Quit game, Title screen)
    ok &= run('no-check', a, base, '900:quick;901:key=Up;902:key=Up;903:qmfocus=Update;1450:close', False,
              [row(901, 'Quit game'), row(902, 'Title screen'), r'no quick menu row "Update"'], [r'Update to '])
    ok &= run('launcher', a, base,
              '600:open=help;601:click=Check for updates;602:close;900:quick;901:key=Up;902:key=Up;903:qmfocus=Update;'
              '1450:close', True,
              [r'"Check for updates" not on the page', row(901, 'Quit game'), row(902, 'Title screen'),
               r'no quick menu row "Update"'],
              [r'Update to '])
    srv.shutdown()
    print('test_qm_update: ' + ('PASS' if ok else 'FAIL'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
