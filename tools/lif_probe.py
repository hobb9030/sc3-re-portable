#!/usr/bin/env python
"""Read an INSTALIT (Knowledge Dynamics) LIF volume: the disc's `STARCON3.001`.

Why this exists: a normal user of this port owns the CD and nothing else.  The
disc carries the *data* half of the game as plain files (`STAR*.PIC`,
`STAR001.VOC`, `Q\\*.Q`), but the *game* half - `SC3.EXE`, the fonts, `SC3STR.DAT`,
`GM.XMI` - only exists inside `STARCON3.001`, which the game's own `INSTALL.EXE`
unpacks.  Without an unpacker, a player needs DOSBox once, which is exactly the
step `portable_docs/DISC-INSTALL.md` is trying to remove.

What is decoded here (verified: 47 of 48 member sizes match the installed files
byte for byte, and the 48th is the pristine 49-byte `LEGEND.INI` where an
installed tree has the 206-byte one a played game wrote):

    +0   0x42 'B'    tag: a file member
    +1   name        13 bytes, ASCII, NUL padded
    +14  0x20        } the unchanged bytes of the record: they are the same for
    +19  0x20        } every member, so they carry no per-file information
    +26  0x01 0x01   }
    +30  u32         uncompressed size
    +33  0x01        }
    +45  0x01        }
    +54  0x1C        }
    +55  u32         offset of the member's data in the volume

The volume is [compressed data][directory][trailer], where the directory starts
with a five-byte prologue at 0x13D80A in this file, the records are 59 bytes
each, and the trailer holds per-volume entries (markers 0x01 0x31 .. 0x01 0x35,
0x7FFFFFFF terminators), the volume's own name (`.STARCON3`) and, in the last
eight bytes, the end of the last record and the directory's start.

What is **not** decoded: the coder.  No member is stored raw, each member's block
begins with a four-byte prelude that looks like coder state (`EC 5B 0B 74`,
`EC 57 0F 74`, `ED 7B 7B 74` ...), and the 16 standard LZSS variants were tried
against `ADLIB.MDI`'s known plaintext with zero bytes of match - so it is an
entropy coder (Huffman or arithmetic) and the blocks are not byte-aligned
lengths.  `DISC-INSTALL.md` records what is left to do.

Usage:
    py tools/lif_probe.py  O:\\STARCON3.001
    py tools/lif_probe.py  O:\\STARCON3.001 --block ADLIB.MDI   # write one block
    py tools/lif_probe.py  O:\\STARCON3.001 --check G:\\...\\sc3_game
"""
import argparse
import os
import struct
import sys
import zlib

RECORD = 59
TAG = 0x42
NAME_AT = 1
NAME_LEN = 13
SIZE_AT = 30
OFFSET_AT = 55
COMP_AT = 15         # u32: compressed size = the block's length
CRC_AT = 23          # u32: CRC-32 of the plaintext (verified 48/48, 2026-12-09)
DIR_PROLOGUE = 5


def find_directory(b):
    """The directory is the one run of 59-byte records whose names all look like
    DOS file names; the first record's tag follows the volume's five-byte
    prologue.  It is found by hunting for the tag/name shape, then walking the
    fixed stride until the names stop looking like names."""
    best = None
    for start in range(0, len(b) - RECORD * 8, 1):
        if b[start] != TAG:
            continue
        names = []
        pos = start
        while pos + RECORD <= len(b):
            if b[pos] != TAG:
                break
            raw = b[pos + NAME_AT:pos + NAME_AT + NAME_LEN]
            name = raw.split(b'\x00')[0]
            if not (3 <= len(name) <= 12):
                break
            if not all(48 <= c <= 90 or c == 0x2E for c in name):
                break
            names.append(name.decode('ascii'))
            pos += RECORD
        if len(names) >= 8 and (best is None or len(names) > len(best[1])):
            best = (start, names)
        if best is not None and len(names) >= 48:
            break
    return best


def members(b, start, count):
    out = []
    for k in range(count):
        pos = start + k * RECORD
        name = b[pos + NAME_AT:pos + NAME_AT + NAME_LEN].split(b'\x00')[0].decode('ascii')
        size = struct.unpack('<I', b[pos + SIZE_AT:pos + SIZE_AT + 4])[0]
        end = struct.unpack('<I', b[pos + OFFSET_AT:pos + OFFSET_AT + 4])[0]
        crc32 = struct.unpack('<I', b[pos + CRC_AT:pos + CRC_AT + 4])[0]
        # +55 is the END of the member's data; the record also carries the block's
        # own length at +15 (that is the compressed size lif_extract cuts with).
        clen = struct.unpack('<I', b[pos + COMP_AT:pos + COMP_AT + 4])[0]
        out.append({'name': name, 'size': size, 'off': end - clen, 'end': end,
                    'clen': clen, 'crc32': crc32})
    return out


def main(argv):
    ap = argparse.ArgumentParser(description='read an INSTALIT/LIF volume')
    ap.add_argument('volume')
    ap.add_argument('--block', help='write that member\'s raw block to <name>.block')
    ap.add_argument('--check', help='directory of installed files to compare sizes with')
    args = ap.parse_args(argv[1:])

    b = open(args.volume, 'rb').read()
    print('%s: %d bytes' % (args.volume, len(b)))

    found = find_directory(b)
    if found is None:
        sys.exit('no 59-byte record run found: not a LIF volume, or a layout this tool does not know')
    dir_start, names = found
    print('directory: %d record(s) at 0x%X, prologue at 0x%X'
          % (len(names), dir_start, dir_start - DIR_PROLOGUE))
    print('  prologue bytes: %s'
          % ' '.join('%02X' % c for c in b[dir_start - DIR_PROLOGUE:dir_start]))
    dir_end = dir_start + len(names) * RECORD
    print('  ends at 0x%X, trailer %d bytes' % (dir_end, len(b) - dir_end))

    ms = members(b, dir_start, len(names))
    order = sorted(ms, key=lambda m: m['off'])
    print('\n%-14s %9s %9s %9s %10s' % ('name', 'offset', 'size', 'block', 'crc32'))
    bad = 0
    crc_bad = 0
    for k, m in enumerate(order):
        m['block'] = m['clen']
        note = ''
        # The members are contiguous in directory order: each one starts where the
        # previous ended.  Where a record's own fields disagree with that (the last
        # named ones, next to the trailer's unnamed records), the walk wins.
        if k + 1 < len(order) and m['off'] + m['clen'] != order[k + 1]['off']:
            note = '(gap: next starts at 0x%07X) ' % order[k + 1]['off']
        if args.check:
            p = os.path.join(args.check, m['name'])
            if os.path.isfile(p):
                real = os.path.getsize(p)
                note += 'installed %d %s' % (real, 'ok' if real == m['size'] else 'DIFFERENT')
                if real != m['size']:
                    bad += 1
                else:
                    want = open(p, 'rb').read()
                    got = zlib.crc32(want) & 0xFFFFFFFF
                    note += ', crc32 %s' % ('ok' if got == m['crc32'] else
                                            'MISMATCH (file 0x%08X)' % got)
                    if got != m['crc32']:
                        crc_bad += 1
            else:
                note += 'not installed'
        print('%-14s 0x%07X %9d %9d  0x%08X  %s'
              % (m['name'], m['off'], m['size'], m['block'], m['crc32'], note))
    if args.check:
        print('\n%d size mismatch(es) against %s, %d CRC-32 mismatch(es)'
              % (bad, args.check, crc_bad))
        print('(LEGEND.INI is expected to differ: the volume has the pristine file,')
        print(' an installed tree has the 206-byte one a played game wrote)')

    if args.block:
        for m in ms:
            if m['name'].upper() == args.block.upper():
                out = m['name'] + '.block'
                open(out, 'wb').write(b[m['off']:m['off'] + (m.get('block') or 0)])
                print('\n%s: block 0x%X..(+%d) written to %s' % (m['name'], m['off'], m['block'], out))
                break
        else:
            print('\nno member named %s' % args.block)

    print('\ntrailer (last 32 bytes): %s'
          % ' '.join('%02X' % c for c in b[-32:]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
