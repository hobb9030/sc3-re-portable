#!/usr/bin/env python
"""Extract the members of `STARCON3.001` - the disc's INSTALIT PVL volume.

The coder is settled: **every member block is a raw DEFLATE stream** (`zlib`'s
`decompressobj(-15)`: no zlib header, no trailer, no per-member header of any kind).
The block's length is exactly the DEFLATE stream's length - all 48 members are
consumed to the last byte - so the four bytes that looked like a coder prelude
(`EC 5B 0B 74`, `EC 57 0F 74`, ...) are simply the stream's first bytes: each one
decodes as a DEFLATE block header with BFINAL = 0 or 1 and BTYPE = 10b ("dynamic
Huffman"), which is why every earlier attempt at an LZSS/LZW/LH5/DCL reading failed.

The record also carries the plaintext's **CRC-32** (little-endian u32 at +23), so a
member can be judged without any installed tree:

    +0   0x42         tag: a file member
    +1   name         13 bytes, ASCII, NUL padded
    +15  u32          compressed size = the block's length
    +23  u32          CRC-32 of the plaintext (zlib polynomial, little-endian)
    +30  u32          uncompressed size
    +55  u32          END of the member's data in the volume

and the block is `volume[end - compressed : end]`.

Measured 2026-12-09 against the retail disc: 48 of 48 members decode to exactly
their recorded size, 48 of 48 match the record's CRC-32, 46 are byte-identical to a
played installed tree, and the two that differ are exactly the documented ones -
`LEGEND.INI` (the volume holds the pristine 49-byte file, an installed tree the
206-byte one the game wrote) and `SC3.EXE` (the installed copy is patched; the
volume's copy is byte-identical to the installed `SC3.EFE`).

Usage:
    py tools/lif_extract.py O:\\STARCON3.001 --out game/ --check <installed tree>
    py tools/lif_extract.py O:\\STARCON3.001 --out blocks/ --raw        # blocks only
    py tools/lif_extract.py O:\\STARCON3.001 --out x/ --decode mine.py  # another coder

`--decode` still takes a Python file defining

    def decompress(data: bytes, out_size: int) -> bytes

so an alternative coder can be dropped in without touching this file.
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
CLEN_AT = 15          # compressed size of this member's block
CRC_AT = 23           # u32: CRC-32 of the plaintext
SIZE_AT = 30          # uncompressed size
END_AT = 55           # end of the member's data = offset + compressed size
FIRST_RECORD = 0x13D815   # found by lif_probe.py; kept as the default


def inflate(data, out_size):
    """The volume's coder: a raw DEFLATE stream, exactly the block's length."""
    d = zlib.decompressobj(-15)
    out = d.decompress(data)
    out += d.flush()
    return out


def crc16_ibm3740(data, init=0xFFFF, poly=0x1021):
    """The family's older checksum (LIF/RED); kept because a record may use it."""
    crc = init
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ poly) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def read_directory(b, first):
    """The named records: 59 bytes each, from `first`, until the names stop
    looking like DOS names (the trailer's unnamed records share the same grid)."""
    out = []
    pos = first
    while pos + RECORD <= len(b):
        if b[pos] != TAG:
            break
        name = b[pos + NAME_AT:pos + NAME_AT + NAME_LEN].split(b'\x00')[0]
        if not (3 <= len(name) <= 12) or not all(48 <= c <= 90 or c == 0x2E for c in name):
            break
        clen = struct.unpack('<I', b[pos + CLEN_AT:pos + CLEN_AT + 4])[0]
        crc32 = struct.unpack('<I', b[pos + CRC_AT:pos + CRC_AT + 4])[0]
        size = struct.unpack('<I', b[pos + SIZE_AT:pos + SIZE_AT + 4])[0]
        end = struct.unpack('<I', b[pos + END_AT:pos + END_AT + 4])[0]
        out.append({'name': name.decode('ascii'), 'clen': clen, 'size': size,
                    'crc32': crc32, 'end': end, 'off': end - clen, 'pos': pos})
        pos += RECORD
    return out


def load_decoder(path):
    import importlib.util

    spec = importlib.util.spec_from_file_location('lif_decoder', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    if not hasattr(mod, 'decompress'):
        sys.exit('%s does not define decompress(data, out_size)' % path)
    return mod.decompress


def main(argv):
    ap = argparse.ArgumentParser(description='extract an INSTALIT/PVL volume')
    ap.add_argument('volume')
    ap.add_argument('--out', help='directory for the members (and the raw blocks)')
    ap.add_argument('--first-record', type=lambda s: int(s, 0), default=FIRST_RECORD)
    ap.add_argument('--decode', help='python file with decompress(data, out_size)')
    ap.add_argument('--check', help='installed tree, to compare the members with')
    ap.add_argument('--raw', action='store_true',
                    help='write <name>.block next to the decoded file')
    args = ap.parse_args(argv[1:])

    b = open(args.volume, 'rb').read()
    rows = read_directory(b, args.first_record)
    if not rows:
        sys.exit('no records at 0x%X: wrong volume, or the directory moved' % args.first_record)
    print('%s: %d members' % (args.volume, len(rows)))
    if args.out:
        os.makedirs(args.out, exist_ok=True)
    decompress = load_decoder(args.decode) if args.decode else inflate

    decoded = failed = crc_ok = identical = 0
    # The members are contiguous in directory order, so a record whose own "end"
    # field is unreadable (the last ones, where the trailer's unnamed records
    # begin) takes its offset from where the previous member ended.
    cursor = None
    for r in rows:
        off = r['off']
        if cursor is not None and (off < cursor or off > cursor + 0x10000 or off > len(b)):
            off = cursor
        if off < 0 or off + r['clen'] > len(b):
            off = cursor if cursor is not None else off
        r['off'] = off
        cursor = off + r['clen']
        block = b[r['off']:r['off'] + r['clen']]
        note = ''
        if len(block) != r['clen']:
            note = ' (block %d != recorded %d)' % (len(block), r['clen'])
        if args.out and args.raw:
            open(os.path.join(args.out, r['name'] + '.block'), 'wb').write(block)
        try:
            out = decompress(block, r['size'])
        except Exception as e:                           # noqa: BLE001
            out = None
            note += ' decode: %s' % type(e).__name__
        if out is None:
            failed += 1
            note += ' decode failed'
        elif len(out) != r['size']:
            failed += 1
            note += ' decoded %d of %d' % (len(out), r['size'])
        else:
            decoded += 1
            got = zlib.crc32(out) & 0xFFFFFFFF
            if got == r['crc32']:
                crc_ok += 1
                note += ' crc32 ok'
            else:
                note += ' CRC32 0x%08X != record 0x%08X' % (got, r['crc32'])
            if args.check:
                p = os.path.join(args.check, r['name'])
                if os.path.isfile(p):
                    want = open(p, 'rb').read()
                    if want == out:
                        identical += 1
                        note += ', identical to %s' % r['name']
                    else:
                        note += ', DIFFERS from %s (%d bytes there)' % (r['name'], len(want))
                else:
                    note += ' (no %s to compare)' % r['name']
            if args.out:
                open(os.path.join(args.out, r['name']), 'wb').write(out)
        print('  %-14s off 0x%07X comp %8d size %8d%s' % (r['name'], r['off'], r['clen'],
                                                          r['size'], note))

    print('\nmembers %d' % len(rows))
    print('decoded %d, failed %d, record CRC-32 matched %d' % (decoded, failed, crc_ok))
    if args.check:
        print('byte-identical to %s: %d' % (args.check, identical))
        print('(LEGEND.INI is expected to differ: the volume has the pristine 49-byte')
        print(' file, an installed tree the 206-byte one a played game wrote; and an')
        print(' installed SC3.EXE is patched - the volume\'s copy is the installed SC3.EFE)')
    return 0 if failed == 0 and crc_ok == len(rows) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
