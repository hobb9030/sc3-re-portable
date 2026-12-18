"""Dump bytes of the game image at a virtual address (scratch helper).

    py src_portable/tools/dump_va.py VA COUNT [EXE]
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "Tools", "rebuild"))
import le  # noqa: E402


def main(argv):
    va = int(argv[1], 0)
    n = int(argv[2], 0) if len(argv) > 2 else 0x40
    exe = argv[3] if len(argv) > 3 else os.path.join(ROOT, "sc3_game", "SC3.EXE")
    img = le.LE(exe)
    data = img.read(va, n)
    for row in range(0, len(data), 16):
        chunk = data[row:row + 16]
        print("%08X: %s  %s" % (va + row, " ".join("%02x" % b for b in chunk),
                                "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)))


if __name__ == "__main__":
    main(sys.argv)
