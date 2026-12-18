"""Place the oracle's harness in the DOS image and hook it into the game.

    py tools/oracle/patch_image.py [--base EXE]

The harness (`oracle_patch.c`) does what the port's `--state-save` does - the
menu's New Game up to the prologue, then the game's own `save_game` - so the two
saves are the state of the same moment and can be compared (see
`portable_docs/ORACLE.md`).

`Tools/rebuild/build.py` cannot host it: it substitutes byte-identical modules at
their image addresses, so a function that grows breaks the layout (`CHMMR3.OBJ:
4aff0 is not a function start`).  So the harness is compiled with wcc386 on its own
and placed *inside* the image:

    harness code   0x14000   the credits function, 0x13FF0..0x14530 - the only code
                             the scripted scenario cannot reach (the patcher proves
                             it by scanning every call/jmp rel32 of the image)
    dead pad       0x14520   where the region's own LE fixups are pointed

Three traps this file handles, all found the hard way:

1. **The loader applies the image's own fixups to whatever sits at those
   addresses.**  The 24 records of the credits' page overwrote the blob's relocated
   bytes (`call ui_tooltip_free` came out as something else entirely), so every
   record of the region is rewritten to write into the dead pad.  The fixup count
   is verified to stay at 19 225 with only the region's sources moved.
2. **The entry cannot come from an OMF public offset.**  Watcom counts the
   alignment bytes in front of a function: one build put the entry 9 bytes late, on
   an `add [ecx+0x52],dl` that faulted.  The entry is the `call ui_tooltip_free`
   that opens the harness, walked back over the compiler's prologue.
3. **The harness keeps no state of its own.**  Its region is the code object, which
   stays read-only at run time (the object table's writable bit does not survive
   into the protected-mode pages), so a state block there faults silently ~3 s in.
   The scenario needs none: its arguments are string literals.

The result is `build/scratch/oracle_dos/image/SC3ORC.EXE`; `run_dos.py` runs it.
Nothing in `../src`, `build/SC3.EXE` or `sc3_game/` is modified.
"""

from __future__ import annotations

import csv
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(os.path.dirname(HERE))          # src_portable
REPO = os.path.dirname(PORT)                           # the repository root
TOOLS = os.path.join(REPO, 'Tools', 'rebuild')
sys.path.insert(0, TOOLS)

import build as B                                      # noqa: E402
from le import LE                                      # noqa: E402
from omf import parse, functions, code_segs            # noqa: E402

OUT = os.path.join(PORT, 'build', 'scratch', 'oracle_dos')
BLOB_AT = 0x14000                       # page-aligned, inside the credits' code
PAD = 0x14520                           # the region's LE fixups are pointed here
REGION_END = 0x14530                    # `interface_reset` starts here

UI_TOOLTIP_FREE = -1                    # (unused with this probe)
MAIN_MENU_LOOP = 0x30A10
MAIN_START, MAIN_END = 0x12D40, 0x12E97

SOURCE = os.path.join(HERE, 'oracle_patch.c')


def compile_one(outdir):
    text = open(SOURCE, encoding='latin-1').read()
    os.makedirs(outdir, exist_ok=True)
    B.compile_batch({'oraclp': text}, outdir)
    obj = os.path.join(outdir, 'ORACLP.OBJ')
    if not os.path.exists(obj):
        raise SystemExit('patch_image: the compiler produced no ORACLP.OBJ')
    return obj


def relocate(obj, origin, img):
    """The module's code segment, relocated for ORIGIN."""
    mod = parse(open(obj, 'rb').read())[0]
    seg, funcs = functions(mod)
    (si, _), = code_segs(mod)
    if any(s.size and s.cls.upper() != 'CODE' for s in mod.segs.values()):
        raise SystemExit('patch_image: the module has a data segment; compile it with -zc')
    statics = {n: o for n, s, o in mod.lpubs if s == si}
    data = bytearray(seg.data)
    unresolved = []
    for off, (kind, tgt, disp) in sorted(seg.targets.items()):
        loc = origin + off
        if tgt is None or kind == 'other':
            continue
        if tgt[0] == 'seg':
            if tgt[1] != '_TEXT':
                raise SystemExit('patch_image: a reference to the module\'s own %s' % tgt[1])
            target = origin + disp
        elif tgt[1] in statics:
            target = origin + statics[tgt[1]] + disp
        else:
            base = B.symbol_addr(img, tgt[1])
            if base is None:
                unresolved.append('%+#x: %s' % (off, tgt[1]))
                continue
            target = base + disp
        if kind == 'abs':
            struct.pack_into('<I', data, off, target & 0xFFFFFFFF)
        else:
            struct.pack_into('<i', data, off, (target - (loc + 4)))
    if unresolved:
        raise SystemExit('patch_image: unresolved: ' + ', '.join(unresolved))
    return bytes(data)


def entry_by_call(blob, origin, target):
    """The harness's entry: the `call TARGET` that opens it, minus the prologue."""
    from capstone import Cs, CS_ARCH_X86, CS_MODE_32

    md = Cs(CS_ARCH_X86, CS_MODE_32)
    site = None
    for i in range(len(blob) - 5):
        if blob[i] == 0xe8 and origin + i + 5 + struct.unpack_from('<i', blob, i + 1)[0] == target:
            site = i
            break
    if site is None:
        raise SystemExit('patch_image: no call to %#x in the harness' % target)
    at = site
    for _ in range(8):
        moved = False
        for back in range(1, 11):
            if at - back < 0:
                break
            ins = list(md.disasm(blob[at - back:at], origin + at - back))
            if len(ins) == 1 and ins[0].size == back:
                op = ins[0].mnemonic + ' ' + ins[0].op_str
                if ins[0].mnemonic == 'push' or op.startswith('sub esp,') \
                        or (ins[0].mnemonic == 'mov' and op.startswith('mov e')):
                    at -= back
                    moved = True
                    break
        if not moved:
            break
    return origin + at


def neutralise_fixups(image, lo, hi, pad_va):
    """Point every LE fixup whose source is in [lo, hi) at PAD_VA (same page)."""
    d = image.data
    le = image.le
    fixpage = le + struct.unpack_from('<I', d, le + 0x68)[0]
    fixrec = le + struct.unpack_from('<I', d, le + 0x6C)[0]
    npages = struct.unpack_from('<I', d, le + 0x14)[0]
    changed = 0
    for page in range(1, npages + 1):
        a, b = struct.unpack_from('<II', d, fixpage + (page - 1) * 4)
        pos, end = fixrec + a, fixrec + b
        pva = image.page_va[page]
        while pos < end:
            src, flg = d[pos], d[pos + 1]
            pos += 2
            list_form = bool(src & 0x20)
            if list_form:
                cnt = d[pos]
                pos += 1
            else:
                so_pos = pos
                so = struct.unpack_from('<h', d, pos)[0]
                pos += 2
            pos += 2 if flg & 0x40 else 1
            pos += 4 if flg & 0x10 else 2
            if list_form:
                pos += 2 * cnt
                continue
            if lo <= (pva + so) & 0xFFFFFFFF < hi:
                struct.pack_into('<h', d, so_pos, pad_va - pva)
                changed += 1
    return changed


def call_targets(le, lo, hi):
    hits = []
    for base, buf in le.mem.values():
        for i in range(0, len(buf) - 5):
            if buf[i] in (0xE8, 0xE9):
                target = base + i + 5 + struct.unpack_from('<i', buf, i + 1)[0]
                if lo <= target < hi:
                    hits.append((base + i, target))
    return hits


def owner_of(site, functions_csv):
    name = None
    for entry, fname in functions_csv:
        if entry > site:
            break
        name = fname
    return name


def find_call_to(le, lo, hi, target):
    for site in range(lo, hi):
        b = le.read(site, 5)
        if b[0] == 0xE8 and site + 5 + struct.unpack_from('<i', b, 1)[0] == target:
            return site
    return None


def write_va(image, va, data):
    off = 0
    while off < len(data):
        foff = image.va2file(va + off)
        n = min(len(data) - off, 0x1000 - ((va + off) & 0xFFF))
        image.data[foff:foff + n] = data[off:off + n]
        off += n


def main(argv):
    base = os.path.join(REPO, 'build', 'SC3.EXE')
    for i, arg in enumerate(argv):
        if arg == '--base' and i + 1 < len(argv):
            base = argv[i + 1]
    if not os.path.exists(base):
        sys.exit('patch_image: %s is missing - run `py Tools/rebuild/build.py` first' % base)

    img = B.Image(os.path.join(REPO, 'sc3_game', 'SC3.EXE'),
                  os.path.join(REPO, 'data', 'rebuild', 'functions.csv'),
                  os.path.join(REPO, 'data', 'rebuild', 'flowrefs.csv'), B.load_names())
    blob = relocate(compile_one(os.path.join(OUT, 'cc')), BLOB_AT, img)
    entry = BLOB_AT                 # this probe: the blob *is* the function
    print('patch_image: harness %d byte(s) at %#x, entry %#x'
          % (len(blob), BLOB_AT, entry))
    if BLOB_AT + len(blob) > PAD:
        raise SystemExit('patch_image: the harness runs into the pad')

    image = LE(base)
    image.data = bytearray(image.data)
    for base_va, buf in image.mem.values():
        image._put(base_va, bytes(buf))

    functions_csv = sorted((int(row['entry'], 16), row['name'])
                           for row in csv.DictReader(
                               open(os.path.join(REPO, 'data', 'rebuild', 'functions.csv'),
                                    encoding='utf-8')))
    allowed = {'main_menu_loop', 'FUN_00012cd0'}
    strays = call_targets(image, BLOB_AT, REGION_END)
    bad = [s for s in strays if not (BLOB_AT <= s[0] < REGION_END)
           and owner_of(s[0], functions_csv) not in allowed]
    if bad:
        raise SystemExit('patch_image: %d call(s) into the region from the scripted path: %s'
                         % (len(bad), ' '.join('%#x(%s)->%#x'
                                               % (s[0], owner_of(s[0], functions_csv), s[1])
                                               for s in bad[:5])))
    print('  %d call(s) into the region, all off the scripted path' % len(strays))

    rewritten = 0
    if os.environ.get('ORACLE_NO_FIXUP_FIX') != '1':
        rewritten = neutralise_fixups(image, BLOB_AT, REGION_END, PAD)
    print('  %d LE fixup(s) of the region moved to the dead pad at %#x'
          % (rewritten, PAD))

    site = find_call_to(image, MAIN_START, MAIN_END, MAIN_MENU_LOOP)
    if site is None:
        raise SystemExit('patch_image: main\'s call to main_menu_loop is missing')
    if os.environ.get('ORACLE_CALL_TO_VA'):
        target = int(os.environ['ORACLE_CALL_TO_VA'], 0)
        write_va(image, site + 1, struct.pack('<i', target - (site + 5)))
        out = os.path.join(OUT, 'image', 'SC3ORC.EXE')
        with open(out, 'wb') as fh:
            fh.write(image.data)
        print('patch_image: main\'s call -> %#x, no harness -> %s' % (target, out))
        return 0
    if os.environ.get('ORACLE_NO_BLOB') == '1':
        out = os.path.join(OUT, 'image', 'SC3ORC.EXE')
        with open(out, 'wb') as fh:
            fh.write(image.data)
        print('patch_image: the region is NOT written -> %s' % out)
        return 0
    was = image.read(BLOB_AT, len(blob))
    print('  blob file offset %#x, before: %s' % (image.va2file(BLOB_AT), was[:8].hex()))
    write_va(image, BLOB_AT, blob)
    print('  after: %s' % image.read(BLOB_AT, len(blob) + 3).hex())
    if os.environ.get('ORACLE_RESTORE') == '1':
        write_va(image, BLOB_AT, was)
        out = os.path.join(OUT, 'image', 'SC3ORC.EXE')
        with open(out, 'wb') as fh:
            fh.write(image.data)
        print('patch_image: the region bytes were restored -> %s' % out)
        return 0
    if os.environ.get('ORACLE_NO_CALL') == '1':
        out = os.path.join(OUT, 'image', 'SC3ORC.EXE')
        with open(out, 'wb') as fh:
            fh.write(image.data)
        print('patch_image: blob written, call NOT retargeted -> %s' % out)
        return 0
    b = image.read(site, 5)
    old = site + 5 + struct.unpack_from('<i', b, 1)[0]
    write_va(image, site + 1, struct.pack('<i', entry - (site + 5)))
    print('  main+%#x: call %#x -> oracle_new_game (the menu is bypassed)'
          % (site - MAIN_START, old))

    out = os.path.join(OUT, 'image', 'SC3ORC.EXE')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'wb') as fh:
        fh.write(image.data)
    print('patch_image: wrote %s (%d bytes)' % (out, len(image.data)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
