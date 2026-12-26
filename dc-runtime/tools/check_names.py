#!/usr/bin/env python3
"""The runtime names no game: ctest names_neutral.

  python -I tools/check_names.py [<file or folder>...]     (default: this repository's runtime, tools and cmake)

Fails on
- a switch or build setting by an old name (ILLBLEED_X, STILLBLEED_X) outside
  the two files that keep the old names working (runtime/include/dcrt_env.h,
  cmake/dcrt_names.cmake), their tests, and the lines marked below;
- a switch read with plain getenv / _wgetenv("DCRT_X"): its old name would
  stop working (use dcrt_getenv / dcrt_wgetenv);
- a game's name in a string of the runtime or the installer (tests left out):
  what a player sees or a file is called comes from the game's descriptor
  (gamedesc.h game_text, the package.json).  Comments may name a game.
ALLOWED lists what stays, with the reason."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OLD = re.compile(r'\b(?:c)?(?:ST)?ILLBLEED_[A-Z0-9]\w*')
PLAIN = re.compile(r'(?<![\w])_?w?getenv\s*\(\s*L?"(?:DCRT|(?:ST)?ILLBLEED)_')
GAME = re.compile(r'illbleed', re.I)
STR = re.compile(r'"(?:[^"\\\n]|\\.)*"')
OLD_FILES = {'runtime/include/dcrt_env.h', 'cmake/dcrt_names.cmake', 'runtime/tests/test_env.c', 'tests/cmake/test_names.cmake',
             'tools/check_names.py'}
# (file, text in the line, why)
OLD_LINES = [
    ('cmake/dcrt.cmake', ' OLD ', 'the old name of a build setting'),
    ('cmake/dcrt.cmake', 'HEADLESS_ENV', 'the tests\' defaults, by the names that count less'),
    ('tests/', 'startswith', 'an environment without any of the switches'),
]
ALLOWED = [
    # names on players' disks since the first release: never renamed
    ('runtime/include/gamedesc.h', 'GAME_FIRST_', 'the first names, taken over by a game with its own (oldnames.c)'),
    ('tools/setup/product.h', 'PRODUCT_FIRST_', 'the same, in the installer'),
    ('tools/setup/', '.stillbleed-toolchain"', 'setup\'s mark in a toolchain folder of the build cache'),
    ('tools/setup/', '.stillbleed-work"', 'setup\'s mark in the cache\'s work folder'),
    ('tools/setup/', '.stillbleed-update"', 'the mark of a downloaded update'),
    ('runtime/src/updater.c', '.stillbleed-update"', 'the mark of a downloaded update'),
    ('tools/setup/cacheclean.c', 'illbleed_pipelines.probe', 'a file older versions could leave'),
    ('tools/setup/setup.c', 'illbleed.ico', 'files of the build cache\'s work folder'),
    ('tools/setup/setup.c', 'illbleed_icon.', 'files of the build cache\'s work folder'),
    ('tools/setup/product.h', '"Recompost/stillbleed-toolchain"', 'where the shared compiler package is'),
    ('tools/setup/setup.c', 'TOOLCHAIN_AT("Recompost/stillbleed-toolchain")', 'where the shared compiler package is'),
    # a card's contents, not a name of ours (docs/RUNTIME_SPLIT.md "Still shared and game-specific")
    ('runtime/src/vmufs.c', '"ILLBLEED', 'a known save file on a memory card'),
    ('tools/setup/vmuicon.c', '"ILLBLEED.SAV"', 'vmuicon_locate, the icon beside that save name'),
    ('runtime/src/overlay_saves.cpp', "Illbleed's save file", 'a known save file on a memory card'),
]


def files(args):
    for a in args:
        if os.path.isfile(a):
            yield a
            continue
        for d, dn, fn in os.walk(a):
            dn[:] = sorted(x for x in dn if x not in ('results', '__pycache__', 'third_party'))
            for f in sorted(fn):
                if f.endswith(('.c', '.h', '.cpp', '.hpp', '.rc', '.manifest', '.cmake', '.py', '.txt', '.ps1')):
                    yield os.path.join(d, f)


def strip_comments(text):
    """comments blanked, strings and line numbers kept"""
    def rep(m):
        s = m.group(0)
        return s if s[0] in '"\'' else re.sub(r'[^\n]', ' ', s)
    return re.sub(r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|/\*.*?\*/|//[^\n]*', rep, text, flags=re.S)


def main():
    args = sys.argv[1:] or [os.path.join(ROOT, x) for x in ('runtime', 'tools', 'cmake', 'tests', 'recomp', 'CMakeLists.txt')]
    bad, n, used = [], 0, set()
    for p in files(args):
        rel = os.path.relpath(p, ROOT).replace('\\', '/')
        n += 1
        with open(p, encoding='utf-8', errors='replace') as f:
            text = f.read()
        lines = text.splitlines()
        for i, ln in enumerate(lines, 1):
            m = OLD.search(ln)
            if m and rel not in OLD_FILES and not any(rel.startswith(a) and b in ln for a, b, _ in OLD_LINES):
                bad.append('%s:%d: %s: the old name of a switch or setting (DCRT_...)' % (rel, i, m.group(0)))
            if rel not in OLD_FILES and PLAIN.search(ln):
                bad.append('%s:%d: getenv: use dcrt_getenv, or the old name stops working' % (rel, i))
        shared = rel.startswith(('runtime/src/', 'runtime/include/', 'runtime/nogame/')) or \
            (rel.startswith('tools/setup/') and not os.path.basename(rel).startswith('test_')) or not rel.startswith(
                ('runtime/', 'tools/', 'cmake/', 'tests/', 'recomp/', 'CMakeLists'))
        if not shared or rel in OLD_FILES or not rel.endswith(('.c', '.h', '.cpp', '.rc', '.manifest')):
            continue
        code = text if rel.endswith('.manifest') else strip_comments(text)
        for i, ln in enumerate(code.splitlines(), 1):
            if ln.lstrip().startswith('#include'):
                continue
            for s in STR.findall(ln):
                if not GAME.search(s):
                    continue
                for k, (a, b, _) in enumerate(ALLOWED):
                    if rel.startswith(a) and b in ln:
                        used.add(k)
                        break
                else:
                    bad.append('%s:%d: %s names a game: it belongs in the game\'s descriptor' % (rel, i, s[:80]))
    if not sys.argv[1:]:
        for k, (a, b, why) in enumerate(ALLOWED):
            if k not in used:
                bad.append('tools/check_names.py: ALLOWED %r in %s is not needed any more (%s)' % (b, a, why))
    for b in bad:
        print(b)
    print('check_names: %d files, %d finding(s)' % (n, len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
