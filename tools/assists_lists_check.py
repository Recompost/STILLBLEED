#!/usr/bin/env python3
"""The assists are listed in more than one place: each game's table
(game_<game>.c `static const game_assist k_...[]`, which Settings' Assists page
and the quick menu's Assists column both draw, and "Assists · On" reads),
Settings' own list for a game without a table (overlay.cpp page_s_access,
after the table branch), and the gameplay notice, which names the running
game's own assists: a table's entries, or else k_assists / k_assist_names
(overlay.cpp notice_build).  An assist added to one and not the others gives a
notice that misses it or names it wrongly (STILLBLEED 1.1.1 review C-4).  This
reads them from the sources and checks:

  - Settings' own list and the notice's k_assists / k_assist_names are the
    same assists, by label and option, in the same order;
  - the notice takes a game's table, labels included, when it has one
    (notice_build calls game_assists and uses the entries' labels);
  - every entry of every game's table has its option's name as its ini key.

Static (no build needed).

  python -I tools/assists_lists_check.py [<the runtime's overlay.cpp>]
  (default: dc-runtime/runtime/src/overlay.cpp in this tree)

Exit 0 pass, 1 failure.
"""
import glob
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def body(text, start, end_pat):
    i = text.find(start)
    if i < 0:
        return ""
    j = re.compile(end_pat, re.M).search(text, i)
    return text[i:j.start() if j else len(text)]


def settings_list(ov):
    """Settings' own Assists list: opt_toggle("<label>", &o-><field>, "<key>", ...
    after the game table's branch; (list, problems)"""
    page = body(ov, "static void page_s_access()", r"^}")
    i = page.find("game_assists(")
    if i >= 0:   # the table's branch returns: the list after it
        j = page.find("return;", i)
        page = page[j:] if j >= 0 else page
    out, bad = [], []
    for m in re.finditer(r'opt_toggle\(\s*"([^"]+)",\s*&o->(\w+),\s*"(\w+)"', page):
        out.append((m.group(1), m.group(2)))
        if m.group(2) != m.group(3):
            bad.append(f"Settings: the option {m.group(2)} is saved as {m.group(3)}")
    return out, bad


def notice_list(ov):
    ptrs = re.findall(r"&g_hostopt\.(\w+)", body(ov, "static int *const k_assists[]", r";"))
    names = re.findall(r'"([^"]+)"', body(ov, "static const char *const k_assist_names[]", r";"))
    return list(zip(names, ptrs)) if len(names) == len(ptrs) and ptrs else None


def game_tables(src_dir):
    """{file: [(label, option)]} for each game_*.c with a game_assist table; problems"""
    out, bad = {}, []
    for path in sorted(glob.glob(os.path.join(src_dir, "game_*.c"))):
        text = read(path)
        m = re.search(r"static const game_assist \w+\[\]\s*=\s*\{", text)
        if not m:
            continue
        table = body(text, m.group(0), r"^};")
        rows = []
        for r in re.finditer(r'\{\s*"([^"]+)",\s*"(\w+)",.*?&g_hostopt\.(\w+)\s*,', table, re.S):
            rows.append((r.group(1), r.group(3)))
            if r.group(2) != r.group(3):
                bad.append(f"{os.path.basename(path)}: \"{r.group(1)}\" has the key {r.group(2)} for the option {r.group(3)}")
        out[os.path.basename(path)] = rows
    return out, bad


def check(ov, src_dir):
    """the problems found (empty: the lists agree) and what was read"""
    settings, bad = settings_list(ov)
    notice = notice_list(ov)
    tables, bad2 = game_tables(src_dir)
    bad += bad2
    if notice is None:
        bad.append("the notice's k_assists and k_assist_names differ in length (or are missing)")
        return bad, settings, notice, tables
    if not settings:
        bad.append("Settings' own Assists list not found (page_s_access)")
    if notice != settings:
        bad.append("Settings' own list and the notice's k_assists / k_assist_names differ")
    build = body(ov, "static void notice_build()", r"^}")
    if "game_assists(" not in build or ".label" not in build:
        bad.append("the notice does not take a game's own table (notice_build: game_assists and its labels)")
    return bad, settings, notice, tables


def main():
    # overlay.cpp is the runtime's (dc-runtime), the game_*.c tables the game's
    src = os.path.join(REPO, "runtime", "src")
    ov = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "dc-runtime", "runtime", "src", "overlay.cpp")
    bad, settings, notice, tables = check(read(ov), src)
    print(f"Settings' own Assists list: {settings}")
    print(f"the notice without a table: {notice}")
    for f, rows in tables.items():
        print(f"{f + ':':27} {rows}")
    for b in bad:
        print("FAIL  " + b)
    print("assists_lists_check: " + ("the lists agree" if not bad else "FAIL: the lists differ"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
