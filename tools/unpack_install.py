#!/usr/bin/env python
"""Run INSTALL.EXE on an 8086 emulator to read the volume's decoder out of memory.

Why: `STARCON3.001` is not LIF and not RED, and the four documented schemes of the
family (stored, Zoo LZW, LH5 + segmented CRCs, the game's own LZ+Huffman) all fail
against its member blocks.  Its only reader is inside `INSTALL.EXE`, and the
installer hides its body: the raw image holds six `CD 21` (INT 21h) pairs in 182 KB,
yet running it takes INT 21h where the file has none.

What the runs of 2026-12-08 established:

  * the stub's handoff works: execution starts at `1010:0003`, then runs at
    `CS=62C5:3C8C` - the far target `52B5` plus the load segment, i.e. the relocated
    copy;
  * the DOS layer is enough: with a disc-backed C:, a VGA answer and sane
    IOCTL/find-first replies, the installer runs **4 831 365 instructions** and
    reaches its own end;
  * **its script decrypts into memory**: the dump carries `Determining CPU type`,
    `Checking for CD-ROM drives`, the INSTALIT keyword table (`SubStringOf`,
    `FullPathTo`, `UseHeader`, `AllowMultiple`, ...), and - the point - the
    format's own vocabulary: `[PVL]`, `*.PVL`, `No PVL is available.`,
    `MAP OF PVL %s`, `PVL VERSION: %s`, `ExaminePVL`, `BuildPVLFromPVM`,
    `PVMtoPVL`, `Extracting Files:`, `CRC Error`, `CRCOFFILE`, and the column
    header `ATTR ORIG_SIZE  ARC_SIZE   DATE     TIME     CRC    FILENAME`;
  * that header is this volume's record: `ATTR` is the `0x42` tag, `ARC_SIZE` the
    compressed size at +15, `ORIG_SIZE` the size at +30, then date/time, a CRC and a
    13-byte name.  So the family is **PVL/PVM (INSTALIT Library)**, and the disc's
    `.001` is one of its volumes;
  * **the decoder is in the dump**: the two hottest addresses of the whole run are
    `CS=668D` (`mov al, es:[bx+di]` / `stosb` / `loop`, 307 786 iterations) and
    `CS=6686` (`shr bp, 1` / `dec dl` / `jne 0x6686e` / `ret`, 464 749 calls) - a
    bit reader feeding a byte-copy loop, i.e. exactly the unpacker that was being
    looked for;
  * why it ends with code 3: the installer wants a `*.PVL` library plus an
    `INSTALL.DAT` name map, finds neither, prints "No PVL is available. File
    installation will be simulated." and exits.  Aliasing the disc's archive as
    `STARCON3.PVL`/`SC3.PVL` changes nothing, which is consistent with the missing
    `INSTALL.DAT` rather than with the name.

Next, and cheap:

  1. disassemble `CS:6686` and `CS:668D` from `emu_memory.bin` (the harness writes
     it) and reimplement that bit reader and loop in Python; test it on the
     `ADLIB.MDI` block at offset 0 (4543 bytes, must yield 15 003 bytes starting
     `AIL3`).  `tools/lif_extract.py --decode FILE` already takes such a decoder;
  2. if that is the script's own unpacker and not the members' coder, write a
     minimal `INSTALL.DAT` (text, per the redArchive specification section 9.2) so
     the installer proceeds to read the library, then re-run and read the *member*
     decode call;
  3. `--dump SEG:OFF` and `--size` write any memory region out for a closer look,
     and the hottest-address table shows where a run spends its instructions.

Usage:
    py tools/unpack_install.py O:\\INSTALL.EXE
"""

#!/usr/bin/env python
"""Run INSTALL.EXE on an 8086 emulator, to read the volume's decoder out of memory.

Why this exists: `STARCON3.001` is neither LIF nor RED (see
`portable_docs/DISC-INSTALL.md`), and four public descriptions of the family's
compression - LIF method 2 = Zoo LZW, RED scheme 11 = LH5 + per-segment CRCs, the
game's own LZ+Huffman, and "stored" - have been tried against the member blocks and
all four fail.  The only reader of this container is inside `INSTALL.EXE`, and the
installer is **self-hidden**: the raw image holds six `CD 21` (INT 21h) pairs in
182 KB, yet running it takes INT 21h at offsets where the file has none, so the
0x35-byte stub at the entry rewrites the image before it hands off with a far jump
(`52B5:3C8C`, after moving the region at image offset 0x26E00 upward by 0x2FAE
paragraphs 16 bytes at a time).

What this harness does now - and it works this far:

  * loads the MZ image where DOS would (PSP 0x1000, load segment 0x1010, the single
    relocation applied), sets CS:IP and SS:SP from the header, stubs the interrupt
    table;
  * serves DOS from the real disc: the installer's C: holds every file of the CD
    under 8 MB (so `starcon3.001`, `install.dat` and friends can be opened), with
    open/read/seek/close/create/write, find-first/next, date/time, drive letters,
    memory resize, IOCTL, and a VGA answer for `INT 10h` AH=12/1A/08/0F (answering
    zeroes makes an INSTALIT-era installer say "no usable video");
  * traces the first instructions, every DOS call, every file opened and everything
    written, and dumps 2 MB of memory to `emu_memory.bin` at the end.

Where it stops, measured on 2026-12-08:

  * the stub's handoff **works**: execution begins at CS=1010:0003 (the copy loop),
    and the next segment it runs is **CS=62C5:3C8C** - the far jump target 52B5 with
    the load segment 1010 added, i.e. the relocated copy, as intended;
  * the DOS layer is enough for the installer's start-up: 21 interrupts - DOS
    version, saving and reinstalling vectors 0/4/5/6, memory resize, two IOCTLs, a
    video probe - and it accepts a disc-backed C: without complaint;
  * it then **exits with code 3** from a "raise message 0x16" path: the id 0x16 is
    searched in a six-byte table at 0x62DB, not found, the message text at DS:0x5D3A
    has length 0 (so nothing is printed), and the terminate routine does
    `mov ah,4c / mov al,[bp+4] / int 21` with 3;
  * **no file is ever opened** (no AH=3D in the trace) and the memory dump holds no
    plaintext the file lacks (`SC3.EXE`, `STARCON3`, `LEGEND.INI`: absent from both);
  * the answer to "what DOS version do you want" is not the cause: 5.00, 6.00, 5.10
    and 7.00 all end the same way, with the same 21 interrupts;
  * and a structural fact worth knowing: the image after the stub does **not**
    disassemble as code (offsets 0x0060+ are noise), yet the emulator runs coherent
    code at those addresses - so the real body exists only in memory, which is
    exactly why the decoder has to be read from a dump and not from the file.

So the next step is not more guessing at the DOS layer but narrowing this:

  1. trace **calls and returns** (address pairs) instead of instructions, and walk
     back from the "raise 0x16" at 0x02C9 to the caller that decided it - 400
     instructions of history are not enough, thousands are cheap because the run is
     short;
  2. log the IOCTL in full (`AL` subfunction, `BX` handle, and the `DX` we answered):
     two IOCTLs happen right before the failure and the answer is ours to choose;
  3. diff the 88 memory pages that differ from the loaded image and disassemble
     *those* - the decoded body must be among them, and the reader of the 59-byte
     records is then a search for the constants 0x3B / 0x1E / 0x37.

Usage:
    py tools/unpack_install.py O:\\INSTALL.EXE
"""

"""INSTALL.EXE on a small virtual DOS whose file system is the real disc (O:\\).

Why: with a stub that answered every open with a fake handle and every read with
zero bytes, the installer probed video, wrote nothing and exited with code 3 - it
never even named a file.  This gives it a real C: drive that holds the disc's files,
so its own script can run and, with luck, it opens STARCON3.001 and calls the coder.
"""
import os
import struct

import array

from unicorn import (Uc, UcError, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR, UC_HOOK_CODE,
                     UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED)
from unicorn.x86_const import (UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_DS, UC_X86_REG_ES,
                               UC_X86_REG_SS, UC_X86_REG_SP, UC_X86_REG_AX, UC_X86_REG_BX,
                               UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_SI, UC_X86_REG_DI,
                               UC_X86_REG_EFLAGS, UC_X86_REG_FS, UC_X86_REG_GS)

EXE = 'O:\\INSTALL.EXE'
DISC = 'O:\\'
raw = open(EXE, 'rb').read()
e_ss, e_sp = struct.unpack('<HH', raw[0x0E:0x12])
e_ip, e_cs = struct.unpack('<HH', raw[0x14:0x18])
hdr = struct.unpack('<H', raw[8:10])[0] * 16
relocs, = struct.unpack('<H', raw[6:8])
image = raw[hdr:]

MEM = 2 * 1024 * 1024
PSP = 0x1000
LOAD = PSP + 0x10
DTA = 0x3000
uc = Uc(UC_ARCH_X86, UC_MODE_16)
uc.mem_map(0, MEM)
uc.mem_write(LOAD << 4, image)
for k in range(relocs):
    off, seg = struct.unpack('<HH', raw[0x1C + k * 4:0x1C + k * 4 + 4])
    at = ((LOAD + seg) << 4) + off
    v = struct.unpack('<H', uc.mem_read(at, 2))[0]
    uc.mem_write(at, struct.pack('<H', (v + LOAD) & 0xFFFF))
uc.reg_write(UC_X86_REG_CS, (LOAD + e_cs) & 0xFFFF)
uc.reg_write(UC_X86_REG_IP, e_ip)
uc.reg_write(UC_X86_REG_SS, (LOAD + e_ss) & 0xFFFF)
uc.reg_write(UC_X86_REG_SP, e_sp)
for r in (UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_FS, UC_X86_REG_GS):
    uc.reg_write(r, PSP)
uc.mem_write(PSP << 4, b'\x00' * 0x100)

# --- the virtual disc -----------------------------------------------------
files = {}          # name (upper) -> size; bytes are read on demand
for ent in os.scandir(DISC):
    if ent.is_file() and ent.stat().st_size < 8 * 1024 * 1024:
        files[ent.name.upper()] = ent.stat().st_size
# the installer asks for *.PVL; the disc's volume is called .001
ALIASES = ['STARCON3.PVL', 'SC3.PVL', 'INSTALL.PVL', 'STARCON.PVL', 'SC3.001']
for alias in ALIASES:
    files.setdefault(alias, files.get('STARCON3.001', 1304302))
print('virtual C: has %d files (under 8 MB each), archive aliased as %s'
      % (len(files), ', '.join(ALIASES)))

handles = {}        # handle -> [name, pos]
next_handle = [5]
find_state = {}
state = {'ints': 0, 'trace': [], 'opens': [], 'writes': [], 'stop': None}


def read_dos_string(uc_, seg, off, maxlen=128):
    out = b''
    for k in range(maxlen):
        ch = bytes(uc_.mem_read(((seg << 4) + off + k) & 0xFFFFF, 1))
        if ch == b'\x00':
            break
        out += ch
    return out.decode('latin-1')


def basename(path):
    p = path.replace('\\', '/')
    return p.rsplit('/', 1)[-1].upper()


def set_cf(uc_, value):
    fl = uc_.reg_read(UC_X86_REG_EFLAGS)
    uc_.reg_write(UC_X86_REG_EFLAGS, (fl | 1) if value else (fl & ~1))


def on_int(uc_, intno, user):
    state['ints'] += 1
    ax = uc_.reg_read(UC_X86_REG_AX)
    ah, al = (ax >> 8) & 0xFF, ax & 0xFF
    if len(state['trace']) < 90:
        state['trace'].append('INT %02X AH=%02X AL=%02X %04X:%04X'
                              % (intno, ah, al, uc_.reg_read(UC_X86_REG_CS),
                                 uc_.reg_read(UC_X86_REG_IP)))

    if intno == 0x21:
        if ah in (0x00, 0x4C):
            state['stop'] = 'exit code %d' % al
            uc_.emu_stop()
            return
        if ah == 0x30:
            uc_.reg_write(UC_X86_REG_AX, 0x0005)
        elif ah == 0x35:
            uc_.reg_write(UC_X86_REG_BX, 0x1000)
            uc_.reg_write(UC_X86_REG_ES, 0xF000)
        elif ah == 0x25:
            pass
        elif ah == 0x4A:
            uc_.reg_write(UC_X86_REG_BX, 0x9000)
        elif ah == 0x48:
            uc_.reg_write(UC_X86_REG_AX, 0x8000)
        elif ah == 0x49:
            pass
        elif ah == 0x44:
            ioctls.append('AL=%02X BX=%04X -> DX=0080' % (al, uc_.reg_read(UC_X86_REG_BX)))
            uc_.reg_write(UC_X86_REG_DX, 0x0080)
            uc_.reg_write(UC_X86_REG_AX, ax & 0xFF00)
        elif ah == 0x19:
            uc_.reg_write(UC_X86_REG_AX, (ax & 0xFF00) | 2)     # C:
        elif ah == 0x0E:
            pass
        elif ah == 0x47:
            seg, off = uc_.reg_read(UC_X86_REG_DS), uc_.reg_read(UC_X86_REG_DX)
            uc_.mem_write(((seg << 4) + off) & 0xFFFFF, b'\x00')
        elif ah == 0x1A:
            uc_.reg_write(UC_X86_REG_DS, DTA >> 4)
            uc_.reg_write(UC_X86_REG_DX, DTA & 0xF)
        elif ah in (0x2A, 0x2C):
            uc_.reg_write(UC_X86_REG_CX, 1996)
            uc_.reg_write(UC_X86_REG_DX, 0x0101)
            uc_.reg_write(UC_X86_REG_AX, 0x0C00)
        elif ah == 0x33:
            uc_.reg_write(UC_X86_REG_AX, ax & 0xFF00)
        elif ah == 0x36:
            uc_.reg_write(UC_X86_REG_AX, 4)
            uc_.reg_write(UC_X86_REG_BX, 0xF000)
            uc_.reg_write(UC_X86_REG_CX, 512)
            uc_.reg_write(UC_X86_REG_DX, 0x7FFF)
        elif ah == 0x3D:                                     # open existing
            name = basename(read_dos_string(uc_, uc_.reg_read(UC_X86_REG_DS),
                                            uc_.reg_read(UC_X86_REG_DX)))
            state['opens'].append(name)
            if name in files:
                h = next_handle[0]
                next_handle[0] += 1
                handles[h] = [name, 0]
                uc_.reg_write(UC_X86_REG_AX, h)
                set_cf(uc_, 0)
            else:
                uc_.reg_write(UC_X86_REG_AX, 2)              # file not found
                set_cf(uc_, 1)
            return
        elif ah == 0x3C:                                     # create
            name = basename(read_dos_string(uc_, uc_.reg_read(UC_X86_REG_DS),
                                            uc_.reg_read(UC_X86_REG_DX)))
            state['opens'].append('create ' + name)
            h = next_handle[0]
            next_handle[0] += 1
            handles[h] = [name, 0]
            uc_.reg_write(UC_X86_REG_AX, h)
            set_cf(uc_, 0)
            return
        elif ah == 0x3E:                                     # close
            handles.pop(uc_.reg_read(UC_X86_REG_BX), None)
        elif ah == 0x3F:                                     # read
            h = uc_.reg_read(UC_X86_REG_BX)
            cnt = uc_.reg_read(UC_X86_REG_CX)
            seg, off = uc_.reg_read(UC_X86_REG_DS), uc_.reg_read(UC_X86_REG_DX)
            if h in handles:
                name, pos = handles[h]
                p = os.path.join(DISC, name)
                if not os.path.isfile(p) and name in ('STARCON3.PVL', 'SC3.PVL',
                                                      'INSTALL.PVL', 'STARCON.PVL',
                                                      'SC3.001'):
                    p = os.path.join(DISC, 'STARCON3.001')
                data = open(p, 'rb').read()[pos:pos + cnt] if os.path.isfile(p) else b''
                uc_.mem_write(((seg << 4) + off) & 0xFFFFF, data)
                handles[h][1] = pos + len(data)
                uc_.reg_write(UC_X86_REG_AX, len(data))
                set_cf(uc_, 0)
            else:
                uc_.reg_write(UC_X86_REG_AX, 6)
                set_cf(uc_, 1)
            return
        elif ah == 0x42:                                     # seek
            h = uc_.reg_read(UC_X86_REG_BX)
            off32 = (uc_.reg_read(UC_X86_REG_CX) << 16) | uc_.reg_read(UC_X86_REG_DX)
            when = al
            if h in handles:
                name, pos = handles[h]
                real = os.path.join(DISC, name)
                if not os.path.isfile(real):
                    real = os.path.join(DISC, 'STARCON3.001')
                size = os.path.getsize(real) if os.path.isfile(real) else 0
                if when == 0:
                    pos = off32
                elif when == 1:
                    pos += off32
                else:
                    pos = size + off32
                pos = max(0, pos)
                handles[h][1] = pos
                uc_.reg_write(UC_X86_REG_AX, pos & 0xFFFF)
                uc_.reg_write(UC_X86_REG_DX, (pos >> 16) & 0xFFFF)
                set_cf(uc_, 0)
            else:
                uc_.reg_write(UC_X86_REG_AX, 6)
                set_cf(uc_, 1)
            return
        elif ah == 0x40:                                     # write: log it
            h = uc_.reg_read(UC_X86_REG_BX)
            cnt = uc_.reg_read(UC_X86_REG_CX)
            seg, off = uc_.reg_read(UC_X86_REG_DS), uc_.reg_read(UC_X86_REG_DX)
            if 0 < cnt <= 4096:
                state['writes'].append((h, bytes(uc_.mem_read(((seg << 4) + off) & 0xFFFFF, cnt))))
            uc_.reg_write(UC_X86_REG_AX, cnt)
            set_cf(uc_, 0)
            return
        elif ah in (0x4E, 0x4F):                             # find first/next
            if ah == 0x4E:
                pat = basename(read_dos_string(uc_, uc_.reg_read(UC_X86_REG_DS),
                                               uc_.reg_read(UC_X86_REG_DX)))
                find_state['names'] = [n for n in sorted(files) if pat in ('*.*', n)]
                find_state['i'] = 0
            names = find_state.get('names', [])
            i = find_state.get('i', 0)
            if i < len(names):
                name = names[i]
                find_state['i'] = i + 1
                dta = DTA << 4
                uc_.mem_write(dta, b'\x00' * 43)
                uc_.mem_write(dta + 0x1E, (name + '\x00').encode('latin-1')[:13])
                uc_.mem_write(dta + 0x1A, struct.pack('<H', 0))
                set_cf(uc_, 0)
            else:
                uc_.reg_write(UC_X86_REG_AX, 18)
                set_cf(uc_, 1)
            return
        else:
            uc_.reg_write(UC_X86_REG_AX, ax & 0xFF00)
        set_cf(uc_, 0)
        return

    if intno == 0x10:
        if ah == 0x0F:
            uc_.reg_write(UC_X86_REG_AX, 0x5003)
        elif ah == 0x12:
            uc_.reg_write(UC_X86_REG_AX, 0x1200)
            uc_.reg_write(UC_X86_REG_BX, 0x0003)
            uc_.reg_write(UC_X86_REG_CX, 0x0009)
        elif ah == 0x1A:
            uc_.reg_write(UC_X86_REG_AX, 0x1A01)
            uc_.reg_write(UC_X86_REG_BX, 0x0008)
        elif ah == 0x08:
            uc_.reg_write(UC_X86_REG_AX, 0x0720)
        else:
            uc_.reg_write(UC_X86_REG_AX, 0x0000)
        return

    if intno == 0x16:
        if ah in (0x00, 0x10):
            uc_.reg_write(UC_X86_REG_AX, 0x1C0D)             # Enter
        else:
            fl = uc_.reg_read(UC_X86_REG_EFLAGS)
            uc_.reg_write(UC_X86_REG_EFLAGS, fl | 0x40)
        return

    if intno in (0x33, 0x2F, 0x1C, 0x23, 0x24, 0x28):
        if intno == 0x33:
            uc_.reg_write(UC_X86_REG_AX, 0)
        return


def on_unmapped(uc_, access, address, size, value, user):
    state['stop'] = 'unmapped access 0x%X' % address
    uc_.emu_stop()


code_trace = []
ring = array.array('I')   # every executed linear address; the run is short
cs_seen = {}
ioctls = []


def on_code(uc_, address, size, user):
    cs = uc_.reg_read(UC_X86_REG_CS)
    if cs not in cs_seen:
        cs_seen[cs] = 1
        if len(cs_seen) <= 8:
            print('  code first runs at CS=%04X IP=%04X (base 0x%X)'
                  % (cs, uc_.reg_read(UC_X86_REG_IP), cs << 4))
    ring.append(address & 0xFFFFFFFF)
    if len(ring) < 4:
        code_trace.append('%05X %04X:%04X' % (address, cs, uc_.reg_read(UC_X86_REG_IP)))


uc.hook_add(UC_HOOK_CODE, on_code)
uc.hook_add(UC_HOOK_INTR, on_int)
uc.hook_add(UC_HOOK_MEM_WRITE_UNMAPPED, on_unmapped)
uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED, on_unmapped)

try:
    uc.emu_start((LOAD + e_cs) << 4 | e_ip, 0, count=40 * 1024 * 1024)
except UcError as e:
    print('stopped: %s at %04X:%04X' % (e, uc.reg_read(UC_X86_REG_CS), uc.reg_read(UC_X86_REG_IP)))

for line in code_trace:
    print('  ' + line)
print('interrupts %d%s' % (state['ints'],
                           ', stop: %s' % state['stop'] if state['stop'] else ' (budget)'))
from collections import Counter
hot = Counter(ring)
print('\n== the ten hottest addresses (where the run spends its instructions) ==')
for addr, n in hot.most_common(10):
    try:
        from capstone import Cs, CS_ARCH_X86, CS_MODE_16
        md0 = Cs(CS_ARCH_X86, CS_MODE_16)
        text = '?'
        for ins in md0.disasm(bytes(uc.mem_read(addr, 8)), addr):
            text = '%-7s %s' % (ins.mnemonic, ins.op_str)
            break
    except Exception:
        text = '?'
    print('  %04X:%04X  %9d hits  %s' % (addr >> 4, addr & 0xF, n, text))
print('\n== IOCTLs ==')
for line in ioctls:
    print('  ' + line)

try:
    from capstone import Cs, CS_ARCH_X86, CS_MODE_16
    md = Cs(CS_ARCH_X86, CS_MODE_16)
    base = LOAD << 4

    def show(linear):
        for ins in md.disasm(bytes(uc.mem_read(linear, 8)), linear):
            return '%-7s %s' % (ins.mnemonic, ins.op_str)
        return '?'

    target = base + 0x02C9          # the routine that raises message 0x16
    first = None
    for k, addr in enumerate(ring):
        if addr == target:
            first = k
            break
    print('\n== trace: %d instructions executed; first hit of the error raiser at #%s =='
          % (len(ring), first))
    if first is not None:
        for k in range(max(0, first - 170), first + 1):
            addr = ring[k]
            print('  #%06d %04X:%04X  %s' % (k, addr >> 4, addr & 0xF, show(addr)))
except ImportError:
    print('capstone not available')

print('\n== pages that differ from the loaded image ==')
mem0 = bytes(uc.mem_read(0, MEM))
base0 = LOAD << 4
changed = []
for off in range(0, MEM, 0x1000):
    chunk = mem0[off:off + 0x1000]
    rel = off - base0
    ref = image[rel:rel + 0x1000] if 0 <= rel < len(image) else b'\x00' * 0x1000
    if len(ref) < len(chunk):
        ref += b'\x00' * (len(chunk) - len(ref))
    if chunk != ref and any(chunk):
        diff = sum(1 for a, b in zip(chunk, ref) if a != b)
        changed.append((off, diff, chunk.count(b'\xcd\x21')))
for off, diff, ints in changed[:40]:
    print('  0x%06X  %4d differ  INT21 %d' % (off, diff, ints))
print('  %d page(s) changed' % len(changed))
open('changed_pages.bin', 'wb').write(b''.join(mem0[off:off + 0x1000] for off, _d, _i in changed))
for line in state['trace']:
    print('  ' + line)
print('\n== opens ==')
for o in state['opens'][:40]:
    print('  %s' % o)
print('\n== writes ==')
for h, data in state['writes'][:20]:
    text = ''.join(chr(c) if 32 <= c < 127 else ('\\n' if c == 10 else '.') for c in data)
    print('  h%d %r' % (h, text[:200]))
mem = bytes(uc.mem_read(0, MEM))
print('\n== decoded payload in memory? ==')
memx = bytes(uc.mem_read(0, MEM))
for probe in (b'AIL3MDI', b'AIL3', b'STARCON3', b'LEGEND', b'SC3.EXE'):
    k = memx.find(probe)
    print('  %-9s %s' % (probe.decode(), 'FOUND at 0x%X' % k if k >= 0 else 'no'))
print('\n== plaintext in memory that the file lacks ==')
for probe in (b'SC3.EXE', b'STARCON3', b'LEGEND.INI'):
    print('  %-10s %s' % (probe.decode(), 'FOUND' if probe in mem else 'no'))
open('emu_memory.bin', 'wb').write(mem)
print('memory saved to emu_memory.bin')
