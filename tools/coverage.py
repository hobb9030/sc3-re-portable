"""How much of ../src the portable port already covers (rough but measured).

Counts function definitions in ../src/*.c (+ ../src/wip), then looks through
src_portable for mentions of each ../src module file name ("orbview.c" and so
on), because every ported function carries the name of the file it came from in
its comment.  Prints a per-group summary.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "..", "src")
WIP = os.path.join(SRC, "wip")
PORT = os.path.join(ROOT, "src")

DEF = re.compile(r"^[A-Za-z_][A-Za-z0-9_ \t\*]*?\**\s*\**([A-Za-z_][A-Za-z0-9_]*)\s*\([^;]*\)\s*$")
NOTNAMES = {"if", "for", "while", "switch", "return", "sizeof", "case", "do", "else"}


def count_defs(path):
    n = 0
    with open(path, encoding="utf-8", errors="replace") as fh:
        pending = False
        for line in fh:
            s = line.rstrip()
            if pending:
                if s.strip() == "{":
                    n += 1
                    pending = False
                elif s.strip() == "":
                    continue
                else:
                    pending = False
                continue
            m = DEF.match(s)
            if m and m.group(1) not in NOTNAMES and not s.lstrip().startswith("#"):
                pending = True
        return n


GROUPS = [
    ("melee (battle)", lambda f: f.startswith(("mship", "mcoll", "mpix", "w4", "w5", "m4", "m5", "mhit", "mdraw"))),
    ("audio (AIL / sfx)", lambda f: f.startswith(("ail", "snd", "mus", "opl", "digi", "voc", "sfx", "sound"))),
    ("video clips (VQA)", lambda f: f.startswith(("q_", "vqa", "movie"))),
    ("screens: galaxy/system", lambda f: f.startswith(("gal", "system", "sv", "star"))),
    ("screens: colony/ui/menu", lambda f: f.startswith(("col", "ui", "menu", "iface", "ifk", "ithing"))),
    ("screens: orbit", lambda f: f.startswith(("orb", "planet", "plan"))),
    ("dialogue", lambda f: f.startswith(("dlg", "choice", "dialog"))),
    ("world/economy/fleet", lambda f: f.startswith(("race", "colony", "fleet", "objects", "dig", "ship", "res"))),
    ("graphics/text base", lambda f: f.startswith(("gfx", "vid", "sprite", "spr", "font", "tctx", "text", "draw", "fill", "circ", "blit", "pic", "mem", "video"))),
    ("saves/net/serial", lambda f: f.startswith(("save", "load", "ipx", "modem", "serial", "net"))),
]


def group_of(name):
    for title, test in GROUPS:
        if test(name):
            return title
    return "other"


def main():
    modules = {}
    for base in (SRC, WIP):
        if not os.path.isdir(base):
            continue
        for name in sorted(os.listdir(base)):
            if not name.endswith(".c"):
                continue
            n = count_defs(os.path.join(base, name))
            if n:
                prev = modules.get(name, 0)
                modules[name] = max(prev, n)

    port_text = []
    for root, _dirs, files in os.walk(PORT):
        for name in files:
            if name.endswith((".c", ".h")):
                with open(os.path.join(root, name), encoding="utf-8", errors="replace") as fh:
                    port_text.append(fh.read())
    blob = "\n".join(port_text)
    mentioned = set(re.findall(r"([A-Za-z0-9_]+\.c)\b", blob))

    print("%-26s %6s %6s %7s" % ("group", "funcs", "ported", "%"))
    totals = {}
    for name, n in modules.items():
        g = group_of(name)
        t = totals.setdefault(g, [0, 0])
        t[0] += n
        if name in mentioned:
            t[1] += n
    grand = [0, 0]
    for g in sorted(totals, key=lambda k: -totals[k][0]):
        n, p = totals[g]
        grand[0] += n
        grand[1] += p
        print("%-26s %6d %6d %6.0f%%" % (g, n, p, 100.0 * p / n if n else 0))
    print("%-26s %6d %6d %6.0f%%" % ("TOTAL", grand[0], grand[1],
                                     100.0 * grand[1] / grand[0] if grand[0] else 0))
    print()
    print("modules never mentioned in src_portable (%d of %d):" % (
        len([m for m in modules if m not in mentioned]), len(modules)))
    missing = sorted((n, m) for m, n in modules.items() if m not in mentioned)
    for n, m in reversed(missing):
        print("  %4d  %s" % (n, m))


if __name__ == "__main__":
    main()
