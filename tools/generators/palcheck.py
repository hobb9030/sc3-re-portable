"""Read-only check: the palette chunks of STAR800 records 0, 1 and 22.

Measured for the open ICOM report (STATUS.md "Next" item 0 /
HYBRID-RECOVERY-PLAN.md section 15): `../src/dlgeng.c:23` restores the dialogue
screen's low 0..0x2F entries only when `dialog_picture == 0x3200000` (STAR800#0),
while the port tests `dialog_picture != 0` and so also restores them for the
ICOM screen (`dialog_picture = 0x3200001`, STAR800#1).  This prints the numbers
that decision has to be made from: how many of the 48 low entries differ between
#0 and #1, and what 0xFC..0xFF hold in each.

    py src_portable\build\scratch\palcheck.py ..\sc3_data\STAR800.PIC 0 1 22
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(REPO, "Tools", "sc3_formats"))

import pic  # noqa: E402


def record_palette(data, recs, idx):
    """The record's palette chunk as 768 bytes of 0..63 DAC values, or None."""
    off = recs[idx]["offset"]
    pal_off, pal_len = struct.unpack_from("<HH", data, off)
    if not (0 < pal_len <= 768):
        return None, pal_off, pal_len
    raw = data[off + 4:off + 4 + pal_len]
    return pic.palette_6bit(raw), pal_off, pal_len


def main(argv):
    path = argv[1]
    want = [int(a, 0) for a in argv[2:]] or [0, 1, 22]
    data = open(path, "rb").read()
    recs = pic.read_index(data)
    print("%s: %d records" % (os.path.basename(path), len(recs)))
    pals = {}
    for i in want:
        pal, pal_off, pal_len = record_palette(data, recs, i)
        pals[i] = pal
        r = recs[i]
        print("#%-3d %3dx%-3d flag 0x%04X  pal_off %d pal_len %d"
              % (i, r["w"], r["h"], r["flag"], pal_off, pal_len))
        if pal is not None:
            print("      0xFC..0xFF = %s" % " ".join(
                "(%3d,%3d,%3d)" % tuple(pal[k * 3:k * 3 + 3]) for k in range(0xFC, 0x100)))
            print("      low sum (0..0x2F, 144 bytes) = %d" % sum(pal[0:0x90]))
    if 0 in pals and 1 in pals and pals[0] and pals[1]:
        diff = [k for k in range(0x30) if pals[0][k * 3:k * 3 + 3] != pals[1][k * 3:k * 3 + 3]]
        print("\n#0 vs #1 in 0..0x2F: %d of 48 entries differ%s"
              % (len(diff), (": " + ", ".join("0x%02X" % k for k in diff[:12]) +
                             (" ..." if len(diff) > 12 else "")) if diff else ""))
        bad = sum(1 for k in range(0x30) if pals[1][k * 3:k * 3 + 3] == (0, 0, 0))
        print("#1's 0..0x2F: %d of 48 entries are (0,0,0)" % bad)
        bad0 = sum(1 for k in range(0x30) if pals[0][k * 3:k * 3 + 3] == (0, 0, 0))
        print("#0's 0..0x2F: %d of 48 entries are (0,0,0)" % bad0)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
