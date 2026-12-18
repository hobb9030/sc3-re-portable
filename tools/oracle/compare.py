"""Compare two traces of the game's state and report where they part.

    py tools/oracle/compare.py A.trace B.trace [--fields] [--limit N]

A trace is what `sc3_portable.exe --trace FILE` writes (see
`portable_docs/ORACLE.md`): a header, then one line per frame or per event,

    F 12 mode=0 day=3 time=1700 rng=12345 colonies=26
    M 1352 mframe=1352 loop=1352 rng=... objs=34 hash=09169fd8 ...
    O+ live=35 name=LASER

The comparer walks the two files side by side, line by line, and stops at the
first line that differs.  When both lines carry `key=value` fields it says
*which field* differs (that is how the first real divergence of this port was
found: an object count, then the ship's `keys`, then the collision's inputs -
`melee_ray_hit_test` reading past a sprite's pixels).  When the lines are of
different kinds or the files end at different points it says that instead.

Exit codes: 0 the traces agree, 1 they differ, 2 the files cannot be read.

Why line-by-line and not "compare the final state": the first differing line is
the frame where two runs stop being the same game, and everything after it is a
consequence.  A comparer that only looked at the end would say "different" and
nothing else.
"""

from __future__ import annotations

import sys


def read_trace(path):
    """[(line number, tag, fields dict, raw text)] - comments and blanks dropped."""
    out = []
    with open(path, encoding='utf-8', errors='replace') as fh:
        for number, raw in enumerate(fh, start=1):
            text = raw.rstrip('\n')
            if not text or text.startswith('#'):
                continue
            parts = text.split()
            tag = parts[0] if parts else ''
            fields = {}
            for part in parts[1:]:
                if '=' in part:
                    key, _, value = part.partition('=')
                    fields[key] = value
                elif 'index' not in fields and fields:
                    # `M 1352 ...`: the trailing frame number, keep it as `n`
                    fields.setdefault('n', part)
            out.append((number, tag, fields, text))
    return out


def first_difference(a, b):
    """(index, a_entry, b_entry) of the first differing line, or None."""
    for i in range(min(len(a), len(b))):
        if a[i][3] != b[i][3]:
            return i, a[i], b[i]
    if len(a) != len(b):
        i = min(len(a), len(b))
        return i, (a[i] if i < len(a) else None), (b[i] if i < len(b) else None)
    return None


def describe(entry):
    if entry is None:
        return '<the file ends here>'
    number, tag, _fields, text = entry
    return 'line %d: %s' % (number, text)


def field_differences(a_fields, b_fields):
    """[(key, a value, b value)] for the keys whose values differ."""
    keys = []
    for key in list(a_fields.keys()) + list(b_fields.keys()):
        if key not in keys:
            keys.append(key)
    out = []
    for key in keys:
        if a_fields.get(key) != b_fields.get(key):
            out.append((key, a_fields.get(key), b_fields.get(key)))
    return out


def token_differences(a_text, b_text):
    """[(index, a token, b token)] - the positional records (`A 2,168,12,1 ...`)
    carry no key=value pairs, so a plain token walk is what is left."""
    a = a_text.split()
    b = b_text.split()
    out = []
    for i in range(min(len(a), len(b))):
        if a[i] != b[i]:
            out.append((i, a[i], b[i]))
    if len(a) != len(b):
        out.append((min(len(a), len(b)),
                    a[min(len(a), len(b))] if len(a) > min(len(a), len(b)) else '<end>',
                    b[min(len(a), len(b))] if len(b) > min(len(a), len(b)) else '<end>'))
    return out


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    paths = [argv[1], argv[2]]
    want_fields = False
    limit = 0
    for arg in argv[3:]:
        if arg == '--fields':
            want_fields = True
        elif arg == '--limit' and argv.index(arg) + 1 < len(argv):
            limit = int(argv[argv.index(arg) + 1])
        elif arg.startswith('--limit='):
            limit = int(arg.split('=', 1)[1])
    traces = []
    for path in paths:
        try:
            traces.append(read_trace(path))
        except OSError as exc:
            print('compare: %s: %s' % (path, exc))
            return 2
    a, b = traces
    print('%s: %d line(s)' % (paths[0], len(a)))
    print('%s: %d line(s)' % (paths[1], len(b)))
    if limit:
        a, b = a[:limit], b[:limit]

    diff = first_difference(a, b)
    if diff is None:
        print('the traces agree (%d line(s) compared)' % len(a))
        return 0

    index, ea, eb = diff
    print('first difference at record %d' % (index + 1))
    print('  A: %s' % describe(ea))
    print('  B: %s' % describe(eb if eb is not None else None))
    if ea is not None and eb is not None:
        if ea[1] != eb[1]:
            print('  the records are of different kinds: %r vs %r' % (ea[1], eb[1]))
        differing = field_differences(ea[2], eb[2])
        for key, va, vb in differing:
            print('  %-10s A=%s  B=%s' % (key, va, vb))
        if not differing:
            tokens = token_differences(ea[3], eb[3])
            for index_, ta, tb in tokens[:8]:
                print('  token %-3d A=%s  B=%s' % (index_, ta, tb))
        if want_fields and differing:
            print('  (fields A: %s)' % ' '.join('%s=%s' % kv for kv in ea[2].items()))
            print('  (fields B: %s)' % ' '.join('%s=%s' % kv for kv in eb[2].items()))
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
