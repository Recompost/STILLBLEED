#!/usr/bin/env python3
"""The assists are listed three times: Settings' Assists page (overlay.cpp
page_s_access), the gameplay notice's k_assists / k_assist_names (overlay.cpp)
and the game descriptor's k_assists (game_illbleed.c, the quick menu's Assists
column and "Assists · On").  An assist added to one list and not the others gives
a wrong "Assists · On" or a notice that misses it: this reads the three from
the sources and checks they name the same assists, by label and option, in the
same order.  Static (no build needed).

  python -I tools/assists_lists_check.py

Exit 0 pass, 1 failure.
"""
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    with open(os.path.join(REPO, rel), encoding="utf-8") as f:
        return f.read()


def body(text, start, end_pat):
    i = text.find(start)
    if i < 0:
        return ""
    j = re.compile(end_pat, re.M).search(text, i)
    return text[i:j.start() if j else len(text)]


def main():
    ov = read("runtime/src/overlay.cpp")
    gi = read("runtime/src/game_illbleed.c")

    # Settings' page: opt_toggle("<label>", &o-><field>, "<key>", ...
    page = body(ov, "static void page_s_access()", r"^}")
    settings = [(m.group(1), m.group(2)) for m in
                re.finditer(r'opt_toggle\(\s*"([^"]+)",\s*&o->(\w+),\s*"(?:\w+)"', page)]
    for m in re.finditer(r'opt_toggle\(\s*"[^"]+",\s*&o->(\w+),\s*"(\w+)"', page):
        if m.group(1) != m.group(2):
            print(f"FAIL  Settings: the option {m.group(1)} is saved as {m.group(2)}")
            return 1

    # the notice: k_assists (pointers) and k_assist_names, side by side
    ptrs = re.findall(r"&g_hostopt\.(\w+)", body(ov, "static int *const k_assists[]", r";"))
    names = re.findall(r'"([^"]+)"', body(ov, "static const char *const k_assist_names[]", r";"))
    notice = list(zip(names, ptrs)) if len(names) == len(ptrs) else None

    # the descriptor: {"<label>", "<key>", ..., &g_hostopt.<field>, 0},
    table = body(gi, "static const game_assist k_assists[]", r"^};")
    desc = []
    for m in re.finditer(r'\{\s*"([^"]+)",\s*"(\w+)",.*?&g_hostopt\.(\w+)\s*,', table, re.S):
        if m.group(2) != m.group(3):
            print(f"FAIL  game_illbleed.c: \"{m.group(1)}\" has the key {m.group(2)} for the option {m.group(3)}")
            return 1
        desc.append((m.group(1), m.group(3)))

    print(f"Settings' Assists page: {settings}")
    print(f"the gameplay notice:    {notice}")
    print(f"game_illbleed.c:        {desc}")
    ok = bool(settings) and notice == settings and desc == settings
    if notice is None:
        print("FAIL  the notice's k_assists and k_assist_names differ in length")
    print("assists_lists_check: " + ("all three agree" if ok else "FAIL: the lists differ"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
