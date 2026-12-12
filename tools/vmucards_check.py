"""Two memory cards: with vmu_cards = 2 the game's own save screen offers the
card in port B, and saving to it writes vmu_b1.bin (ctest vmucards_save_b1).

  python -I tools/vmucards_check.py <illbleed.exe> <1ST_READ.BIN> [--keep <dir>]

Runs tools/input_scripts/park_save_card_b1.txt headless (ILLBLEED_WINDOW=0,
ILLBLEED_AUDIO=null, a scratch ini with vmu_cards = 2, fixed RTC, a fresh
folder for the cards) and checks: the log has port B's controller and card,
vmu_b1.bin holds ILLBLEED.SAV with save 1 used, vmu_a1.bin holds no file
(the game wrote the card that was picked), both are sound filesystems.
Exit 0 = PASS, 1 = FAIL, 77 = skipped (no game file).
"""
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B = 512


def card_files(path):
    """[(name, blocks, data)] of a VMU image, or None when it is not one"""
    try:
        img = open(path, 'rb').read()
    except OSError:
        return None
    if len(img) != 256 * B or img[255 * B:255 * B + 16] != b'\x55' * 16:
        return None
    s = img[255 * B:]
    fat_b, dir_b, dir_n = struct.unpack_from('<H', s, 0x46)[0], struct.unpack_from('<H', s, 0x4A)[0], \
        struct.unpack_from('<H', s, 0x4C)[0]
    fat = struct.unpack_from('<256H', img, fat_b * B)
    out = []
    for i in range(dir_n):
        blk = img[(dir_b - i) * B:(dir_b - i + 1) * B]
        for e in range(16):
            d = blk[e * 32:(e + 1) * 32]
            if d[0] == 0:
                continue
            first, = struct.unpack_from('<H', d, 2)
            size, = struct.unpack_from('<H', d, 0x18)
            data, b = b'', first
            for _ in range(size):
                if b >= 256:
                    return None
                data += img[b * B:(b + 1) * B]
                b = fat[b]
            if b != 0xFFFA:
                return None
            out.append((d[4:16].decode('ascii', 'replace').rstrip(), size, data))
    return out


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    exe, binf = argv[1], argv[2]
    if not os.path.exists(binf):
        print('vmucards_check: SKIP (no %s)' % binf)
        return 77
    tmp = argv[argv.index('--keep') + 1] if '--keep' in argv else tempfile.mkdtemp(prefix='ilb_vmucards_')
    os.makedirs(tmp, exist_ok=True)
    cards = os.path.join(tmp, 'cards')
    os.makedirs(cards, exist_ok=True)
    for n in ('vmu_a1.bin', 'vmu_b1.bin'):
        if os.path.exists(os.path.join(cards, n)):
            os.remove(os.path.join(cards, n))
    ini = os.path.join(tmp, 'illbleed.ini')
    with open(ini, 'w') as f:
        f.write('preset = custom\nvmu_cards = 2\n')
    env = dict(os.environ)
    for k in list(env):
        if k.startswith('ILLBLEED_'):
            del env[k]
    env.update({'ILLBLEED_WINDOW': '0', 'ILLBLEED_AUDIO': 'null', 'ILLBLEED_INI': ini, 'ILLBLEED_FAST': '1',
                'ILLBLEED_RTC': '1000000000', 'ILLBLEED_HOST_INPUT': '0',
                'ILLBLEED_INPUT_SCRIPT': os.path.join(ROOT, 'tools', 'input_scripts', 'park_save_card_b1.txt'),
                'ILLBLEED_VMU': os.path.join(cards, 'vmu_a1.bin')})
    log = os.path.join(tmp, 'stderr.log')
    with open(log, 'w') as err:
        try:
            r = subprocess.run([exe, binf], env=env, stdout=subprocess.DEVNULL, stderr=err, timeout=900,
                               creationflags=0x00004000)   # BELOW_NORMAL_PRIORITY_CLASS
            code = r.returncode
        except subprocess.TimeoutExpired:
            code = 'timeout'
    text = open(log, errors='replace').read()
    fails = []
    if code != 0:
        fails.append('the run ended with %s' % code)
    if 'port B: controller + VMU' not in text or 'vmu_b1.bin' not in text:
        fails.append('no card B1 in the log')
    if 'saved to B1' not in text:
        fails.append('the script did not reach the save')
    b1 = card_files(os.path.join(cards, 'vmu_b1.bin'))
    a1 = card_files(os.path.join(cards, 'vmu_a1.bin'))
    if b1 is None:
        fails.append('vmu_b1.bin is missing or not a sound card')
    else:
        sav = [f for f in b1 if f[0] == 'ILLBLEED.SAV']
        if not sav:
            fails.append('vmu_b1.bin has no ILLBLEED.SAV (files: %s)' % [f[0] for f in b1])
        else:
            data = sav[0][2]
            icons, = struct.unpack_from('<H', data, 0x40)
            body = data[0x80 + 0x200 * icons:]
            if body[:8] != b'ILLBLEED' or body[8] != 1:
                fails.append('ILLBLEED.SAV on B1 has no save in slot 1')
    if a1 is None:
        fails.append('vmu_a1.bin is missing or not a sound card')
    elif a1:
        fails.append('vmu_a1.bin was written too: %s' % [f[0] for f in a1])
    for f in fails:
        print('FAIL: %s' % f)
    print('vmucards_check: %s (log %s)' % ('FAIL' if fails else 'PASS', log))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
