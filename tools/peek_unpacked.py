#!/usr/bin/env python
"""Peek into the unpacked installer: find strings, their code references, disassemble.

`tools/unpack_install.py` runs INSTALL.EXE on an emulator and writes the machine's
memory to `emu_memory.bin`.  The installer's whole body is in there in clear - its
script, the INSTALIT keyword table and the PVL vocabulary - because the stub decodes
it before handing control over.  This tool is the reading end of that: it locates the
strings, finds the code that addresses them, and disassembles wherever asked.

Typical use:

    py tools/peek_unpacked.py --dump emu_memory.bin --strings PVL
    py tools/peek_unpacked.py --dump emu_memory.bin --find "Extracting Files:"
    py tools/peek_unpacked.py --dump emu_memory.bin --xref 0x602EE
    py tools/peek_unpacked.py --dump emu_memory.bin --at 0x554C:0x0004 --count 40

`--at`.

Known anchors in a run made on 2026-12-08 (they move when the loader's segment
changes, so re-derive them rather than trusting the numbers):

    "Extracting Files:"  0x602EE   referenced from CS=554D, which then does
                                   `lcall 0x205B:0x03EF`
    "CRC Error"          0x60326   the check that runs right after a member decode
    "CRCOFFILE"          0xFF83   offset form
    "MAP OF PVL %s"      0x5F880
    "No PVL is available."  0x5F829
"""
import argparse
import re
import sys


def load(path):
    data = open(path, 'rb').read()
    print('%s: %d bytes' % (path, len(data)))
    return data


def do_strings(data, needle):
    text = needle.encode('latin-1')
    print('\n== printable strings containing %r ==' % needle)
    for m in re.finditer(rb'[\x20-\x7E]{5,}', data):
        if text.lower() in m.group().lower():
            print('  0x%06X  %s' % (m.start(), m.group().decode('ascii', 'replace')))


def do_find(data, needle):
    hits = [m.start() for m in re.finditer(re.escape(needle.encode('latin-1')), data)]
    print('\n== %r: %d hit(s) ==' % (needle, len(hits)))
    for h in hits:
        print('  0x%06X  (offset 0x%04X, segment form 0x%04X)' % (h, h & 0xFFFF, (h >> 4) & 0xFFFF))
    return hits


def do_xref(data, addr):
    lo = addr & 0xFFFF
    pat = lo.to_bytes(2, 'little')
    hits = [m.start() for m in re.finditer(re.escape(pat), data)]
    print('\n== code that can address 0x%X (offset 0x%04X): %d hit(s) =='
          % (addr, lo, len(hits)))
    try:
        from capstone import Cs, CS_ARCH_X86, CS_MODE_16
        md = Cs(CS_ARCH_X86, CS_MODE_16)
    except ImportError:
        print('  capstone missing: offsets only')
        for h in hits[:20]:
            print('    0x%06X' % h)
        return
    shown = 0
    for h in hits:
        if h == 0:
            continue
        start = max(0, h - 20)
        print('\n  -- around 0x%X --' % h)
        for ins in md.disasm(data[start:h + 12], start):
            print('     %04X:%04X  %-8s %s' % (ins.address >> 4, ins.address & 0xF,
                                               ins.mnemonic, ins.op_str))
        shown += 1
        if shown >= 6:
            print('  ... %d more' % (len(hits) - shown))
            break


def do_at(data, spec, count):
    seg_s, off_s = spec.split(':')
    seg, off = int(seg_s, 16), int(off_s, 16)
    linear = (seg << 4) + off
    print('\n== disassembly at %04X:%04X (linear 0x%X) ==' % (seg, off, linear))
    try:
        from capstone import Cs, CS_ARCH_X86, CS_MODE_16
    except ImportError:
        sys.exit('capstone is needed for --at')
    md = Cs(CS_ARCH_X86, CS_MODE_16)
    n = 0
    for ins in md.disasm(data[linear:linear + 16 * count], linear):
        print('  %04X:%04X  %-8s %s' % (ins.address >> 4, ins.address & 0xF,
                                        ins.mnemonic, ins.op_str))
        n += 1
        if n >= count:
            break


def main(argv):
    ap = argparse.ArgumentParser(description='read the unpacked installer out of a memory dump')
    ap.add_argument('--dump', default='emu_memory.bin')
    ap.add_argument('--strings', help='list printable strings containing this')
    ap.add_argument('--find', help='locate this exact string and print its offsets')
    ap.add_argument('--xref', help='find code addressing this linear address (0x...)')
    ap.add_argument('--at', help='disassemble at SEG:OFF')
    ap.add_argument('--count', type=int, default=32)
    args = ap.parse_args(argv[1:])

    data = load(args.dump)
    if args.strings:
        do_strings(data, args.strings)
    if args.find:
        do_find(data, args.find)
    if args.xref:
        do_xref(data, int(args.xref, 0))
    if args.at:
        do_at(data, args.at, args.count)
    if not any((args.strings, args.find, args.xref, args.at)):
        print('\nNothing asked for.  Try --strings PVL, or --find "Extracting Files:".')
        print('The dump comes from:  py tools/unpack_install.py O:\\\\INSTALL.EXE')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
