#!/usr/bin/env python3
"""A quick load on the save screen's page with the three slots (ctest card_quickload).

  python -I tools/card_quickload_check.py <illbleed.exe> <1ST_READ.BIN> [--keep DIR]

A quick save with that page open, the game saved in slot 1, the quick save
loaded, RIGHT and A at once.  1.2.0 went on with the page of before, all
three slots empty, and slot 2's save took slot 1's away.  Since then every
quick load has the memory card out for a moment (dc-runtime maple_vmu.c
vmu_state_io): the game goes back to "Please select Port." by itself and reads
the card again; there RIGHT and A are the empty port B and do nothing.  Then a
save in slot 3.  Slots 1 and 3 must be on the card, and not 2.  Exit 0 pass, 1 not, 77 SKIP.
"""
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from vmucards_check import card_files   # noqa: E402

SCRIPTS = os.path.join(ROOT, 'tools', 'input_scripts').replace('\\', '/')
OPEN = ['+40 A', '+200 A', '+200 -']   # the port, the card: the page with the slots


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    exe, binf = os.path.abspath(argv[1]), os.path.abspath(argv[2])
    if not os.path.exists(binf):
        print('card_quickload_check: SKIP (no %s)' % binf)
        return 77
    tmp = os.path.abspath(argv[argv.index('--keep') + 1]) if '--keep' in argv else tempfile.mkdtemp(prefix='ilb_cardql_')
    os.makedirs(tmp, exist_ok=True)
    card = os.path.join(tmp, 'vmu_a1.bin')
    if os.path.exists(card):
        os.remove(card)
    walk = open(os.path.join(SCRIPTS, 'park_save_card_b1.txt'), encoding='utf-8').read()
    walk = walk.split('# Save screen')[0].replace('include ', 'include %s/' % SCRIPTS)
    steps = ['+200 -'] + OPEN + ['savestate slots.ilbstate', '+30 A', '+400 -', 'log slot 1 saved',
                                 'loadstate slots.ilbstate', 'wait 300']
    steps += ['+0 RIGHT', '+60 A', '+400 LEFT'] + OPEN + ['+0 RIGHT', '+40 RIGHT', '+60 A', '+400 -', 'log slot 3 saved', 'exit 0']
    script = os.path.join(tmp, 'script.txt')
    with open(script, 'w', newline='\n') as f:
        f.write(walk + '\n'.join(steps) + '\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith(('ILLBLEED_', 'DCRT_'))}
    env.update({'DCRT_WINDOW': '0', 'DCRT_AUDIO': 'null', 'DCRT_INI': 'none', 'DCRT_FAST': '1', 'DCRT_RTC': '1000000000',
                'DCRT_HOST_INPUT': '0', 'DCRT_INPUT_SCRIPT': script, 'DCRT_VMU': card, 'DCRT_SAVESTATE_DIR': tmp,
                'DCRT_BUGREPORT_DIR': tmp})
    log = os.path.join(tmp, 'stderr.log')
    with open(log, 'w') as err:
        try:
            code = subprocess.run([exe, binf], cwd=tmp, env=env, stdout=subprocess.DEVNULL, stderr=err, timeout=900,
                                  creationflags=0x4000 if os.name == 'nt' else 0).returncode
        except subprocess.TimeoutExpired:
            code = 'timeout'
    text = open(log, errors='replace').read()
    fails = []
    if code != 0:
        fails.append('the run ended with %s' % code)
    if '[savestate] loaded:' not in text or 'slot 3 saved' not in text:
        fails.append('the script did not reach its end')
    sav = [f for f in card_files(card) or [] if f[0] == 'ILLBLEED.SAV']
    if not sav:
        fails.append('no sound card with an ILLBLEED.SAV')
    else:
        data = sav[0][2]
        slots = data[0x80 + 0x200 * struct.unpack_from('<H', data, 0x40)[0] + 8:][:3]
        if slots != b'\1\0\1':
            fails.append('slots in use: %s, not 1 and 3' % [i + 1 for i in range(3) if slots[i]])
    for f in fails:
        print('FAIL: %s' % f)
    print('card_quickload_check: %s (log %s)' % ('FAIL' if fails else 'PASS', log))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
