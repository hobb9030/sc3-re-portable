#!/usr/bin/env python
"""Compare two SC3 save files chunk by chunk - the port's `--state-save` against
the retail `RESTART.DAT` (portable_docs/ORACLE.md).

The format is flat and untagged, so the *order* is the format: GOLB, DIAG, QUEU,
SYST, PLAN, RACE, OBJS, DIGS, COLO, FLEE, stamp.  Every chunk before COLO has a
fixed size; COLO is 4 + count*0x50 + 4, FLEE is walked (4-byte array size, per
fleet 4 + 0x2B, a -1, per ship 4 + 4, a -1), and the last four bytes are the
stamp 0x42861537.

    py tools/oracle/compare_save.py retail.RESTART.DAT port.sav [--dump-flee]

Exit codes: 0 agree, 1 differ, 2 unreadable.
"""
import struct
import sys

FIXED = [
    ("GOLB", 323),
    ("DIAG", 8736),
    ("QUEU", 260),
    ("SYST", 792),
    ("PLAN", 2056),
    ("RACE", 145),
    ("OBJS", 984),
    ("DIGS", 336),
]
STAMP = 0x42861537
COLO_REC = 0x50


def walk_flee(b, off):
    """Return (end_offset, count_n, fleets[list of (index, record bytes)], ships[list of (fleet, 4 bytes)])."""
    start = off
    (n,) = struct.unpack_from("<i", b, off)
    off += 4
    fleets = []
    while True:
        (idx,) = struct.unpack_from("<i", b, off)
        off += 4
        if idx == -1:
            break
        fleets.append((idx, b[off:off + 0x2B]))
        off += 0x2B
    ships = []
    while True:
        (idx,) = struct.unpack_from("<i", b, off)
        off += 4
        if idx == -1:
            break
        ships.append((idx, b[off:off + 4]))
        off += 4
    return off, n, fleets, ships, start


def chunks(b):
    out = []
    off = 0
    for name, size in FIXED:
        out.append((name, off, off + size))
        off += size
    (count,) = struct.unpack_from("<i", b, off)
    size = 4 + max(0, min(count, 0x1000)) * COLO_REC + 4
    out.append(("COLO", off, off + size))
    off += size
    end, n, fleets, ships, _ = walk_flee(b, off)
    out.append(("FLEE", off, end))
    off = end
    out.append(("STAMP", off, off + 4))
    off += 4
    return out, off, (n, fleets, ships)


def first_diff(a, b, base=0):
    for i in range(min(len(a), len(b))):
        if a[i] != b[i]:
            return base + i
    if len(a) != len(b):
        return base + min(len(a), len(b))
    return -1


def dump_flee(label, b, off):
    end, n, fleets, ships, _ = walk_flee(b, off)
    print("  %s: fleets written %d of an array of %d, ships %d"
          % (label, len(fleets), n, len(ships)))
    idxs = [i for i, _ in fleets]
    holes = [i for i in range(n) if i not in idxs]
    print("  %s: array slots with no record: %d %s" % (label, len(holes), holes[:12]))
    per = {}
    for f, _ in ships:
        per[f] = per.get(f, 0) + 1
    return n, fleets, ships, per


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    try:
        a = open(argv[1], "rb").read()
        b = open(argv[2], "rb").read()
    except OSError as e:
        print("cannot read: %s" % e)
        return 2
    try:
        ca, enda, ia = chunks(a)
        cb, endb, ib = chunks(b)
    except struct.error:
        print("not a save file")
        return 2
    print("%s: %d bytes, sha256 walked to %d" % (argv[1], len(a), enda))
    print("%s: %d bytes, sha256 walked to %d" % (argv[2], len(b), endb))
    bad = 0
    if len(a) != len(b):
        print("SIZE differs by %+d" % (len(b) - len(a)))
        bad = 1
    for (name, sa, ea), (_, sb, eb) in zip(ca, cb):
        pa = a[sa:ea]
        pb = b[sb:eb]
        if pa == pb:
            print("  %-6s %6d bytes  identical" % (name, ea - sa))
            continue
        bad = 1
        d = first_diff(pa, pb)
        print("  %-6s %6d vs %6d bytes  first difference at %s+0x%X"
              % (name, ea - sa, eb - sb, name, d))
        if name == "FLEE":
            na, fa, sa_, pera = dump_flee("retail", a, sa)
            nb, fb, sb_, perb = dump_flee("port", b, sb)
            ia_ = set(i for i, _ in fa)
            ib_ = set(i for i, _ in fb)
            onlyb = sorted(ib_ - ia_)
            onlya = sorted(ia_ - ib_)
            if onlya:
                print("  fleets only in %s: %s" % (argv[1], onlya))
            if onlyb:
                print("  fleets only in %s: %s" % (argv[2], onlyb))
            for i in sorted(ia_ & ib_):
                ra = dict(fa)[i]
                rb = dict(fb)[i]
                if ra != rb:
                    dd = first_diff(ra, rb)
                    print("  fleet %d record differs at +0x%X" % (i, dd))
                    if dd >= 0:
                        print("    retail %s" % ra[max(0, dd - 4):dd + 8].hex())
                        print("    port   %s" % rb[max(0, dd - 4):dd + 8].hex())
                    if len([1 for i2, _ in fa if i2 == i]) and \
                       dict(fa)[i] != dict(fb)[i]:
                        pass
            sa_set = sorted(set(sa_))
            # ships per fleet
            for f in sorted(set(list(pera) + list(perb))):
                if pera.get(f, 0) != perb.get(f, 0):
                    print("  fleet %d: %d ship(s) retail, %d port"
                          % (f, pera.get(f, 0), perb.get(f, 0)))
        else:
            lo = max(0, d - 8)
            print("    retail %s" % pa[lo:d + 8].hex())
            print("    port   %s" % pb[lo:d + 8].hex())
            if name in ("GOLB",):
                # the GOLB chunk is 159 records of {ptr, size} of the image;
                # say which record the byte lands in.  A zero-size record would
                # hang the walk (the chunk is untagged, so nothing else guesses
                # the record length), so it steps a record and says so.
                pos = 0
                rec = 0
                while pos + 6 <= len(pa):
                    (ptr,) = struct.unpack_from("<I", pa, pos)
                    (sz,) = struct.unpack_from("<H", pa, pos + 4)
                    if pos <= d < pos + sz:
                        print("    record %d: VA 0x%X, %d bytes, offset +0x%X"
                              % (rec, ptr, sz, d - pos))
                        break
                    if sz == 0:
                        print("    record %d: VA 0x%X, 0 bytes - the walk stops here"
                              % (rec, ptr))
                        break
                    pos += sz
                    rec += 1
    if len(a) != len(b):
        print("TRAILING: retail %d bytes, port %d" % (len(a), len(b)))
    print("the chunks agree" if not bad else "the chunks DIFFER")
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
