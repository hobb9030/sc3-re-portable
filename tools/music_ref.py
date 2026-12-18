"""music_ref.py - the reference for the port's music: the retail code, run in unicorn.

What runs here is not a model of the music path but the two pieces of retail code
it consists of:

* the AIL 3 XMIDI sequencer **of SC3.EXE itself** (32-bit, flat): the MDI driver
  install `0x82B60`, `AIL_allocate_sequence_handle` `0x83480`, `AIL_init_sequence`
  `0x83520`, `AIL_set_sequence_loop_count` `0x83AB0`, `AIL_start_sequence`
  `0x838E0`, the 120 Hz service `0x82280`, `AIL_set_sequence_volume` `0x83B30`,
  `AIL_set_XMIDI_master_volume` `0x83C00`, `AIL_stop_sequence` `0x83920` - loaded
  from the user's SC3.EXE with its fixups (`Tools/rebuild/le.py`), with the DOS/
  DPMI services they call replaced by stubs (memory, timers, `AIL_delay`);
* the **retail MDI driver** named by MDI.INI (16-bit real mode), entered through
  its INT 66h entry exactly as `AIL_call_driver` 0x71003 does (AX = message,
  BX = the handle at image+0x32, CX/DX/SI/DI = words 2..5 of the in-parameters,
  the six result words AX..DI written back).

The two meet at `AIL_call_driver`: the sequencer's own message buffer
(DST+0x100, filled by `0x81230`) is the driver's 0x381, so what the driver sees
is exactly what the retail sequencer handed it, message count in CX.

Output: the same text log the port writes with `--music-regs` (one line per
event): `t N` a service tick, `c MSG cx=N` a driver call (+ `m ..` lines with the
MIDI messages of a 0x502 batch), `w PORT VAL` an OUT to the OPL ports.

Usage (from src_portable_og/, with the repository's venv: unicorn + capstone):
    py tools/music_ref.py ref SEQ OUT.txt [--seconds N] [--driver NAME] [--fade TICK:VOL:MS]...
    py tools/music_ref.py check SEQ --port BIN [--seconds N] [...]   # runs the port, diffs
    py tools/music_ref.py opcodes [--seconds N] [--seqs 0-31]       # the driver's opcode set
"""
from __future__ import annotations

import argparse
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(HERE)
REPO = os.path.dirname(PORT)
sys.path.insert(0, os.path.join(REPO, "Tools", "rebuild"))

from unicorn import (Uc, UcError, UC_ARCH_X86, UC_MODE_16, UC_MODE_32,  # noqa: E402
                     UC_HOOK_CODE, UC_HOOK_INSN, UC_HOOK_INTR)
from unicorn.x86_const import (UC_X86_INS_IN, UC_X86_INS_OUT, UC_X86_REG_AX,  # noqa: E402
                               UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX,
                               UC_X86_REG_SI, UC_X86_REG_DI, UC_X86_REG_SP,
                               UC_X86_REG_SS, UC_X86_REG_CS, UC_X86_REG_DS,
                               UC_X86_REG_ES, UC_X86_REG_BP, UC_X86_REG_EFLAGS,
                               UC_X86_REG_EAX, UC_X86_REG_ESP, UC_X86_REG_EIP,
                               UC_X86_REG_EDX, UC_X86_REG_EBX)

TICK_HZ = 120                 # AIL_set_preference(0x0B, 120): ail_preferences_defaults_reset 0x7EB2B
DRV_SEG = 0x0100              # where the driver image lives (real mode and flat alike)
DRV_LIN = DRV_SEG * 16
RM_STACK_SEG = 0x2000
RM_STACK_TOP = 0xFFF0
RM_RET_OFF = 0xFFF0           # an HLT in the driver's segment past its image: the IRET lands here

# --- SC3.EXE addresses (data/rebuild/functions.csv, src/names.csv) -------------
A_CALL_DRIVER = 0x71003
A_DELAY = 0x71119
A_ALLOC = 0x667E0             # ail_mem_alloc_lock (cdecl size)
A_FREE = 0x66810              # ail_mem_free_lock
A_LOCKS = 0x81070             # the DPMI lock list of the sequencer module
A_GETENV = 0x7CDCA
A_IO_ENV = 0x71B6F            # AIL_get_IO_environment
A_REG_TIMER = 0x714E4
A_TIMER_USER = 0x715CF
A_TIMER_FREQ = 0x71738
A_TIMER_START = 0x71902
A_TIMER_STOP = 0x719D1
A_TIMER_RELEASE = 0x71AA0
A_INSTALL = 0x82B60           # the MDI half of AIL_install_MDI_driver_file
A_ALLOC_SEQ = 0x83480
A_INIT_SEQ = 0x83520
A_LOOP = 0x83AB0
A_START = 0x838E0
A_TICK = 0x82280
A_SET_VOL = 0x83B30
A_MASTER = 0x83C00
A_STOP = 0x83920
A_RELEASE = 0x83500
A_MEMMOVE = 0x6BD6C           # CRT memmove (watcall: eax dst, edx src, ebx n) - it loads ES
A_IN_ISR = 0xDE1AA            # FUN_0007e14e's flag: "inside the timer interrupt"
PREFS = 0x117DE0              # ail_preferences[]

HEAP = 0x00300000
HEAP_SIZE = 0x00100000
STACK_TOP = 0x00500000
RET_MAGIC = 0x00600000        # a page of HLTs: a call returns here


def find_file(directory, name):
    """Case-insensitive lookup, as DOS would open it."""
    p = os.path.join(directory, name)
    if os.path.exists(p):
        return p
    low = name.lower()
    for f in os.listdir(directory):
        if f.lower() == low:
            return os.path.join(directory, f)
    return None


def read_mdi_ini(game):
    """MDI.INI the way FUN_0007e508 reads it: DRIVER, IO_ADDR (hex), IRQ, DMA_8_bit,
    DMA_16_bit (decimal); the IO_PARMS start as 24 bytes of 0xFF."""
    io = [-1, -1, -1, -1]
    driver = None
    p = find_file(game, "MDI.INI")
    if p:
        for line in open(p, "r", encoding="latin-1"):
            s = line.strip()
            if not s or s.startswith(";"):
                continue
            parts = s.split(None, 1)
            key = parts[0].upper()
            val = parts[1].strip() if len(parts) > 1 else ""
            def num(v, base):
                m = re.match(r"[-+]?[0-9A-Fa-f]+" if base == 16 else r"[-+]?[0-9]+", v)
                return int(m.group(0), base) if m else 0
            if key == "DRIVER":
                driver = val
            elif key == "IO_ADDR":
                io[0] = num(val, 16)
            elif key == "IRQ":
                io[1] = num(val, 10)
            elif key == "DMA_8_BIT":
                io[2] = num(val, 10)
            elif key == "DMA_16_BIT":
                io[3] = num(val, 10)
    return driver, io


class OplStatus:
    """The OPL status port as the port models it (game_music_mdi.c): a timer that is
    started and not masked has expired by the next read; register 4 bit 7 clears."""

    def __init__(self):
        self.addr = 0
        self.flags = 0
        self.run = 0
        self.mask = 0

    def write(self, port, val, base):
        off = port - base if base <= port < base + 0x10 else None
        if port in (0x388, 0x38A) or off in (0, 2, 8):
            self.addr = val
        elif port in (0x389, 0x38B) or off in (1, 3, 9):
            if self.addr == 4:
                if val & 0x80:
                    self.flags = 0
                else:
                    self.mask = val & 0x60
                    self.run = val & 0x03
                    self.flags &= ~self.mask & 0xFF

    def read(self, port, base):
        off = port - base if base <= port < base + 0x10 else None
        if port in (0x388, 0x38A) or off in (0, 2, 8):
            if (self.run & 1) and not (self.mask & 0x40):
                self.flags |= 0x40
            if (self.run & 2) and not (self.mask & 0x20):
                self.flags |= 0x20
            st = self.flags & 0x60
            return st | 0x80 if st else 0
        return 0xFF


class RealModeDriver:
    """The retail .MDI in unicorn, 16-bit: INT 66h entry, INT 21h file services."""

    def __init__(self, path, game, log, trace_ops=None):
        self.image = open(path, "rb").read()
        assert self.image[:7] == b"AIL3MDI", "not an AIL3MDI driver: %s" % path
        self.game = game
        self.log = log
        self.files = {}
        self.base = 0x220
        self.status = OplStatus()
        self.fault = None
        u = Uc(UC_ARCH_X86, UC_MODE_16)
        self.u = u
        u.mem_map(0, 0x110000)
        u.mem_write(DRV_LIN, self.image)
        u.mem_write(DRV_LIN + RM_RET_OFF, b"\xF4")
        u.hook_add(UC_HOOK_INSN, self._out, None, 1, 0, UC_X86_INS_OUT)
        u.hook_add(UC_HOOK_INSN, self._in, None, 1, 0, UC_X86_INS_IN)
        u.hook_add(UC_HOOK_INTR, self._int, None)
        self.trace_ops = trace_ops
        if trace_ops is not None:
            u.hook_add(UC_HOOK_CODE, self._trace, None, 1, 0)

    def _trace(self, uc, address, size, _):
        b = bytes(uc.mem_read(address, min(size, 6)))
        i = 0
        pre = []
        while i < len(b) and b[i] in (0x26, 0x2E, 0x36, 0x3E, 0xF2, 0xF3, 0x66, 0x67, 0xF0):
            pre.append(b[i])
            i += 1
        op = b[i] if i < len(b) else None
        key = ("".join("%02x" % p for p in pre) + ":" if pre else "") + ("%02x" % op)
        if op == 0x0F and i + 1 < len(b):
            key += "%02x" % b[i + 1]
        elif op in (0x80, 0x81, 0x83, 0xC0, 0xC1, 0xD0, 0xD1, 0xD2, 0xD3, 0xF6, 0xF7,
                    0xFE, 0xFF, 0x8F, 0xC6, 0xC7) and i + 1 < len(b):
            key += "/%d" % ((b[i + 1] >> 3) & 7)
        self.trace_ops[key] = self.trace_ops.get(key, 0) + 1

    def _out(self, uc, port, size, value, _):
        port &= 0xFFFF
        value &= 0xFF
        self.status.write(port, value, self.base)
        self.log.append("w %03x %02x" % (port, value))

    def _in(self, uc, port, size, _):
        return self.status.read(port & 0xFFFF, self.base)

    def _int(self, uc, intno, _):
        """unicorn (16-bit) does not go through the IVT: what the hook leaves in the
        registers is what the driver sees after the INT."""
        ax = uc.reg_read(UC_X86_REG_AX)
        bx = uc.reg_read(UC_X86_REG_BX)
        cx = uc.reg_read(UC_X86_REG_CX)
        dx = uc.reg_read(UC_X86_REG_DX)
        ds = uc.reg_read(UC_X86_REG_DS)
        fl = uc.reg_read(UC_X86_REG_EFLAGS)
        if intno != 0x21:
            raise RuntimeError("driver INT %02x AX=%04x" % (intno, ax))
        ah, al = ax >> 8, ax & 0xFF
        res, cf = 0, 0
        if ah == 0x3D:                                   # open DS:DX
            raw = bytes(uc.mem_read(ds * 16 + dx, 128)).split(b"\0")[0].decode("latin-1")
            p = find_file(self.game, raw)
            if p is None:
                res, cf = 2, 1
            else:
                h = 5
                while h in self.files:
                    h += 1
                self.files[h] = open(p, "rb")
                res = h
        elif ah == 0x3E:                                 # close BX
            f = self.files.pop(bx, None)
            if f is None:
                res, cf = 6, 1
            else:
                f.close()
        elif ah == 0x3F:                                 # read BX, CX bytes to DS:DX
            f = self.files.get(bx)
            if f is None:
                res, cf = 6, 1
            else:
                data = f.read(cx)
                uc.mem_write(ds * 16 + dx, data)
                res = len(data)
        elif ah == 0x42:                                 # lseek BX, CX:DX, AL whence
            f = self.files.get(bx)
            if f is None:
                res, cf = 6, 1
            else:
                off = (cx << 16) | dx
                if off & 0x80000000:
                    off -= 1 << 32
                size = os.fstat(f.fileno()).st_size
                pos = {0: 0, 1: f.tell(), 2: size}.get(al, 0) + off
                if pos < 0:
                    res, cf = 0x19, 1
                else:
                    f.seek(pos)
                    res = pos & 0xFFFF
                    uc.reg_write(UC_X86_REG_DX, (pos >> 16) & 0xFFFF)
        else:
            raise RuntimeError("driver INT 21h AH=%02x" % ah)
        uc.reg_write(UC_X86_REG_AX, res & 0xFFFF)
        uc.reg_write(UC_X86_REG_EFLAGS, (fl | 1) if cf else (fl & ~1))

    def call(self, ax, bx, cx, dx, si, di):
        u = self.u
        entry = struct.unpack_from("<H", bytes(u.mem_read(DRV_LIN + 0x34, 2)))[0]
        sp = RM_STACK_TOP
        for w in (0x0202, DRV_SEG, RM_RET_OFF):          # the INT frame: flags, cs, ip
            sp -= 2
            u.mem_write(RM_STACK_SEG * 16 + sp, struct.pack("<H", w))
        for reg, v in ((UC_X86_REG_SS, RM_STACK_SEG), (UC_X86_REG_SP, sp),
                       (UC_X86_REG_DS, 0), (UC_X86_REG_ES, 0), (UC_X86_REG_BP, 0),
                       (UC_X86_REG_AX, ax), (UC_X86_REG_BX, bx), (UC_X86_REG_CX, cx),
                       (UC_X86_REG_DX, dx), (UC_X86_REG_SI, si), (UC_X86_REG_DI, di)):
            u.reg_write(reg, v & 0xFFFF)
        u.reg_write(UC_X86_REG_CS, DRV_SEG)
        try:
            u.emu_start(DRV_LIN + entry, DRV_LIN + RM_RET_OFF, 0, 50_000_000)
        except UcError as e:
            self.fault = "%s at %04x:%04x" % (e, u.reg_read(UC_X86_REG_CS), 0)
            raise
        return [u.reg_read(r) & 0xFFFF for r in (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX,
                                                 UC_X86_REG_DX, UC_X86_REG_SI, UC_X86_REG_DI)]


class Ail:
    """SC3.EXE's AIL sequencer in unicorn (32-bit flat), joined to the driver."""

    def __init__(self, exe, game, driver_name=None, trace_ops=None):
        import le
        self.log = []
        self.game = game
        ini_driver, self.io = read_mdi_ini(game)
        name = driver_name or ini_driver
        path = find_file(game, name) if name else None
        if path is None:
            for alt in ("OPL3.MDI", "SBLASTER.MDI"):
                path = find_file(game, alt)
                if path:
                    break
        self.driver_name = os.path.basename(path)
        self.rm = RealModeDriver(path, game, self.log, trace_ops)
        if self.io[0] > 0:
            self.rm.base = self.io[0]
        img = le.LE(exe)
        u = Uc(UC_ARCH_X86, UC_MODE_32)
        self.u = u
        u.mem_map(0, 0x10000)                            # the driver image (flat = real mode)
        u.mem_map(0x10000, 0x120000 - 0x10000)
        for _obj, (base, buf) in img.mem.items():
            u.mem_write(base, bytes(buf))
        u.mem_map(HEAP, HEAP_SIZE)
        u.mem_map(STACK_TOP - 0x10000, 0x10000)
        u.mem_map(RET_MAGIC, 0x1000)
        u.mem_write(RET_MAGIC, b"\xF4" * 0x1000)
        u.mem_write(DRV_LIN, self.rm.image)
        # AIL_startup's ail_preferences_defaults_reset 0x7EB2B (AIL_set_preference(n, v)
        # stores ail_preferences[n], 0x117DE0), then init_audio's AIL_set_preference(0xD, 0x7F)
        for n, v in enumerate((200, 1, 0x8000, 100, 0x10, 100, 0x28F, 0, 0, 1, 0, 0x78, 8,
                               0x7F, 1, 0, 2, 1, 1)):
            u.mem_write(PREFS + 4 * n, struct.pack("<i", v))
        u.mem_write(PREFS + 4 * 0xD, struct.pack("<i", 0x7F))
        self.heap = HEAP
        self.stubs = {
            A_CALL_DRIVER: self._call_driver,
            A_DELAY: lambda a: 0,
            A_ALLOC: self._alloc,
            A_FREE: lambda a: 0,
            A_LOCKS: lambda a: 0,
            A_GETENV: lambda a: 0,
            A_IO_ENV: lambda a: 0,
            A_REG_TIMER: lambda a: 1,
            A_TIMER_USER: lambda a: 0,
            A_TIMER_FREQ: lambda a: 0,
            A_TIMER_START: lambda a: 0,
            A_TIMER_STOP: lambda a: 0,
            A_TIMER_RELEASE: lambda a: 0,
            A_MEMMOVE: self._memmove,
        }
        for addr in self.stubs:
            u.hook_add(UC_HOOK_CODE, self._stub, None, addr, addr)
        self.drv = None
        self.mdi = None

    # --- plumbing --------------------------------------------------------
    def r32(self, a):
        return struct.unpack("<I", bytes(self.u.mem_read(a, 4)))[0]

    def w32(self, a, v):
        self.u.mem_write(a, struct.pack("<I", v & 0xFFFFFFFF))

    def r16(self, a):
        return struct.unpack("<H", bytes(self.u.mem_read(a, 2)))[0]

    def arg(self, i):
        return self.r32(self.u.reg_read(UC_X86_REG_ESP) + 4 + 4 * i)

    def _stub(self, uc, address, size, _):
        fn = self.stubs[address]
        ret = fn(address)
        esp = uc.reg_read(UC_X86_REG_ESP)
        uc.reg_write(UC_X86_REG_EIP, self.r32(esp))
        uc.reg_write(UC_X86_REG_ESP, esp + 4)
        uc.reg_write(UC_X86_REG_EAX, (ret or 0) & 0xFFFFFFFF)

    def _memmove(self, _a):
        u = self.u
        dst, src, n = (u.reg_read(r) for r in (UC_X86_REG_EAX, UC_X86_REG_EDX, UC_X86_REG_EBX))
        u.mem_write(dst, bytes(u.mem_read(src, n)))
        return dst

    def _alloc(self, _a):
        n = (self.arg(0) + 15) & ~15
        p = self.heap
        self.heap += n
        assert self.heap < HEAP + HEAP_SIZE
        self.u.mem_write(p, b"\0" * n)
        return p

    def alloc_bytes(self, data):
        p = self.heap
        self.heap += (len(data) + 15) & ~15
        self.u.mem_write(p, bytes(data))
        return p

    def call(self, addr, *args):
        u = self.u
        sp = STACK_TOP - 0x100
        frame = struct.pack("<I", RET_MAGIC) + b"".join(struct.pack("<I", a & 0xFFFFFFFF)
                                                          for a in args)
        sp -= len(frame)
        u.mem_write(sp, frame)
        u.reg_write(UC_X86_REG_ESP, sp)
        u.emu_start(addr, RET_MAGIC, 0, 20_000_000)
        return u.reg_read(UC_X86_REG_EAX)

    # --- the bridge ------------------------------------------------------
    def driver_call(self, ax, cx=0, dx=0, si=0, di=0):
        """FUN_0007e037: AX = message, BX = image[0x32], CX..DI from the in-parameters."""
        size = len(self.rm.image)
        bx = self.r16(DRV_LIN + 0x32)
        self.rm.u.mem_write(DRV_LIN, bytes(self.u.mem_read(DRV_LIN, size)))
        self.log.append("c %04x cx=%d" % (ax, cx))
        if ax == 0x502:
            buf = bytes(self.u.mem_read(DRV_LIN + 0x381, 0x200))
            self.log.extend(midi_lines(buf, cx))
        out = self.rm.call(ax, bx, cx, dx, si, di)
        self.u.mem_write(DRV_LIN, bytes(self.rm.u.mem_read(DRV_LIN, size)))
        return out

    def _call_driver(self, _a):
        drv, msg, inp, outp = self.arg(0), self.arg(1), self.arg(2), self.arg(3)
        assert self.r32(drv + 8) == DRV_LIN
        cx = dx = si = di = 0
        if inp:
            cx, dx, si, di = (self.r16(inp + 4), self.r16(inp + 6), self.r16(inp + 8),
                              self.r16(inp + 10))
        out = self.driver_call(msg & 0xFFFF, cx, dx, si, di)
        if outp:
            self.u.mem_write(outp, struct.pack("<6H", *out))
        ax = out[0]
        return ax - 0x10000 if ax & 0x8000 else ax

    # --- the scenario ----------------------------------------------------
    def install(self):
        """AIL_install_driver (FUN_0007e7e9) then the MDI install 0x82B60."""
        drv = self.alloc_bytes(b"\0" * 0x2C)
        self.w32(drv + 0, DRV_SEG << 16)                # real-mode far pointer of the image
        self.w32(drv + 8, DRV_LIN)                      # its linear address
        self.w32(drv + 0xC, len(self.rm.image))
        self.w32(drv + 0x10, DRV_LIN)
        self.w32(drv + 0x14, 1)                         # AIL3MDI
        self.w32(drv + 0x1C, 0xFFFFFFFF)
        self.u.mem_write(DRV_LIN + 0x30, b"\0\0")       # busy
        self.u.mem_write(DRV_LIN + 0x32, b"\0\0")       # handle 0: the first driver installed
        self.u.mem_write(DRV_LIN + 0x36, b"\0\0\0\0")   # the old INT 66h vector
        self.driver_call(0x300)
        if struct.unpack("<h", bytes(self.u.mem_read(DRV_LIN + 0x2E, 2)))[0] >= 1:
            raise SystemExit("the driver asks for its own timer: not modelled")
        parms = self.alloc_bytes(struct.pack("<4h4i", *(self.io + [-1, -1, -1, -1])))
        self.drv = drv
        self.mdi = self.call(A_INSTALL, drv, parms)
        if not self.mdi:
            raise SystemExit("the MDI install failed: %r" %
                             bytes(self.u.mem_read(0x117CDC, 64)).split(b"\0")[0])
        return self.mdi

    def start(self, data, loops=0):
        seq = self.call(A_ALLOC_SEQ, self.mdi)
        p = self.alloc_bytes(data + b"\0" * 0x200)
        r = self.call(A_INIT_SEQ, seq, p, 0)
        if r != 1:
            raise SystemExit("AIL_init_sequence -> %d" % r)
        self.call(A_LOOP, seq, loops)
        self.call(A_START, seq)
        return seq

    def tick(self, n):
        self.log.append("t %d" % n)
        self.w32(A_IN_ISR, 1)
        self.call(A_TICK, self.mdi)
        self.w32(A_IN_ISR, 0)


def midi_lines(buf, count):
    """The 0x502 batch as the driver's loop at 0x395A walks it: `count` messages,
    F0/F7 with a VLQ length."""
    out = []
    i = 0
    for _ in range(count):
        st = buf[i]
        if st in (0xF0, 0xF7):
            j = i + 1
            n = 0
            while True:
                b = buf[j]
                j += 1
                n = (n << 7) | (b & 0x7F)
                if not b & 0x80:
                    break
            msg = buf[i:j + n]
            i = j + n
        elif st & 0xF0 in (0xC0, 0xD0):
            msg = buf[i:i + 2]
            i += 2
        else:
            msg = buf[i:i + 3]
            i += 3
        out.append("m " + " ".join("%02x" % b for b in msg))
    return out


def xmi_sequence(game, seq):
    """The n-th FORM XMID of GM.XMI: what music_bank_load_sequence hands AIL."""
    buf = open(find_file(game, "GM.XMI"), "rb").read()
    be = lambda o: struct.unpack_from(">I", buf, o)[0]
    pos = 0
    while True:
        if buf[pos:pos + 4] not in (b"FORM", b"CAT "):
            raise SystemExit("not an XMIDI bank")
        if buf[pos + 8:pos + 12] == b"XMID":
            break
        pos += be(pos + 4) + 8
    end = pos + be(pos + 4) + 8
    p = pos + 12
    k = 0
    while p < end:
        ln = be(p + 4)
        if buf[p + 8:p + 12] == b"XMID":
            if k == seq:
                return buf[p:p + 8 + ln]
            k += 1
        p += 8 + ln + (ln & 1)
    raise SystemExit("sequence %d not found" % seq)


def _vlq(v):
    out = [v & 0x7F]
    v >>= 7
    while v:
        out.append(0x80 | (v & 0x7F))
        v >>= 7
    return bytes(reversed(out))


def _form_xmid(timb, evnt, rbrn=None):
    def chunk(tag, data):
        return tag + struct.pack(">I", len(data)) + data + (b"\0" if len(data) & 1 else b"")
    body = b"XMID" + chunk(b"TIMB", struct.pack("<H", len(timb)) + b"".join(
        struct.pack("<BB", p, b) for b, p in timb))
    if rbrn is not None:
        body += chunk(b"RBRN", struct.pack("<H", len(rbrn)) + b"".join(
            struct.pack("<HI", mid, off) for mid, off in rbrn))
    body += chunk(b"EVNT", evnt)
    return b"FORM" + struct.pack(">I", len(body)) + body


def synth_sequences():
    """Sequences that use what GM.XMI does not: AIL's controllers 107..119, the
    FOR/NEXT loop, the channel lock, sysex, a time signature, a branch, the
    sustain/protect state that AIL_stop_sequence undoes, and the 32-note queue."""
    def note(ch, key, vel, dur):
        return bytes([0x90 | ch, key, vel]) + _vlq(dur)

    def cc(ch, c, v):
        return bytes([0xB0 | ch, c, v])
    ev = bytearray()
    ev += bytes([0xC0, 0x05]) + bytes([0xC1, 0x30]) + cc(0, 7, 100) + cc(0, 10, 0x30)
    ev += bytes([0xE0, 0x00, 0x50]) + cc(0, 0x72, 0) + cc(1, 7, 90)
    ev += bytes([0xF0, 0x05, 0x7E, 0x7F, 0x09, 0x01, 0xF7])          # sysex: one message
    ev += b"\xff\x58\x04\x03\x02\x18\x08" + b"\xff\x51\x03\x07\xa1\x20"
    ev += cc(0, 0x74, 2)                                            # FOR 2
    ev += note(0, 60, 100, 8) + bytes([10])
    ev += note(0, 62, 100, 8) + bytes([10])
    ev += cc(0, 0x75, 0x7F) + bytes([4])                            # NEXT
    ev += cc(0, 0x6E, 0x7F) + note(0, 64, 90, 30) + note(1, 48, 80, 40) + bytes([20])   # lock
    ev += cc(0, 0x6E, 0x00) + bytes([3])                            # unlock
    ev += cc(2, 0x6F, 0x7F) + cc(2, 0x70, 0x7F) + cc(2, 0x40, 0x7F) + bytes([0xC2, 0x28])
    ev += note(2, 67, 90, 6) + bytes([6])
    ev += cc(0, 0x6B, 0x7F) + note(0, 69, 100, 5) + bytes([5])      # muted note
    ev += cc(0, 0x6B, 0x00) + cc(0, 0x76, 0) + cc(0, 0x06, 12) + bytes([2])
    ev += cc(0, 0x77, 9) + cc(0, 0x6C, 1) + cc(3, 0x73, 5) + cc(3, 7, 120) + bytes([3])
    ev += cc(1, 0x40, 0x7F) + note(1, 50, 70, 12) + bytes([5])
    ev += cc(0, 0x6D, 1) + bytes([1])                               # branch to marker 1
    ev += note(0, 30, 127, 3) + bytes([3])                          # (skipped by the branch)
    mark = len(ev)
    ev += note(0, 72, 100, 9) + bytes([0x7F, 0x7F, 0x20])           # a long gap, 3 bytes
    ev += cc(2, 0x6F, 0x00) + note(2, 60, 64, 4) + bytes([8])
    ev += bytes([0xFF, 0x2F, 0x00])
    controllers = _form_xmid([(0, 5), (0, 0x30), (0, 0x28), (0x7F, 0x2A)], bytes(ev),
                             [(1, mark)])
    q = bytearray()
    for k in range(34):                                             # 34 notes at once
        q += note(k % 9, 40 + k, 90, 200)
    q += bytes([10]) + bytes([0xFF, 0x2F, 0x00])
    overflow = _form_xmid([(0, 0)], bytes(q))
    once = _form_xmid([(0, 0)], cc(0, 7, 100) + note(0, 60, 100, 20) + bytes([30])
                      + bytes([0xFF, 0x2F, 0x00]))
    return {"controllers": controllers, "overflow": overflow, "end": once}


def parse_events(specs):
    """--fade TICK:VOL:MS, --master TICK:VOL, --stop TICK."""
    ev = []
    for s in specs.get("fade") or []:
        t, v, ms = (int(x, 0) for x in s.split(":"))
        ev.append((t, "fade", v, ms))
    for s in specs.get("master") or []:
        t, v = (int(x, 0) for x in s.split(":"))
        ev.append((t, "master", v, 0))
    for s in specs.get("stop") or []:
        ev.append((int(s, 0), "stop", 0, 0))
    ev.sort(key=lambda e: e[0])
    return ev


def run_ref(exe, game, seq, ticks, events, driver=None, trace_ops=None, xmi=None, loops=0):
    a = Ail(exe, game, driver, trace_ops)
    a.log.append("# sc3 music log v1 seq=%d ticks=%d" % (seq, ticks))
    a.install()
    a.log.append("d %s" % a.driver_name.upper())
    a.log.append("s %d" % seq)
    h = a.start(open(xmi, "rb").read() if xmi else xmi_sequence(game, seq), loops)
    for t in range(ticks):
        for et, kind, v, ms in events:
            if et != t:
                continue
            a.log.append("e %s %d %d" % (kind, v, ms))
            if kind == "fade":
                a.call(A_SET_VOL, h, v, ms)
            elif kind == "master":
                a.call(A_MASTER, a.mdi, v)
            elif kind == "stop":
                a.call(A_STOP, h)
        a.tick(t)
    return a.log


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--exe", default=os.path.join(REPO, "sc3_game", "SC3.EXE"))
    ap.add_argument("--game-dir", default=os.path.join(REPO, "sc3_game"))
    ap.add_argument("--driver", default=None)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("ref", "check"):
        s = sub.add_parser(name)
        s.add_argument("seq", type=int)
        if name == "ref":
            s.add_argument("out")
        else:
            s.add_argument("--port", required=True, help="the sc3_portable binary")
            s.add_argument("--port-args", default="", help="extra arguments (--data ...)")
            s.add_argument("--keep", default=None, help="directory to keep both logs in")
        s.add_argument("--seconds", type=float, default=10.0)
        s.add_argument("--xmi", default=None, help="a FORM XMID file instead of GM.XMI's track")
        s.add_argument("--loops", type=int, default=0, help="AIL_set_sequence_loop_count")
        s.add_argument("--fade", action="append")
        s.add_argument("--master", action="append")
        s.add_argument("--stop", action="append")
    s = sub.add_parser("synth", help="write the synthetic sequences of the AIL controllers")
    s.add_argument("outdir")
    s = sub.add_parser("opcodes")
    s.add_argument("--seconds", type=float, default=0)
    s.add_argument("--seqs", default="0-31")
    args = ap.parse_args()

    if args.cmd == "synth":
        os.makedirs(args.outdir, exist_ok=True)
        for name, data in synth_sequences().items():
            with open(os.path.join(args.outdir, name + ".xmi"), "wb") as f:
                f.write(data)
            print("%s: %d bytes" % (name, len(data)))
        return 0
    if args.cmd == "opcodes":
        ops = {}
        lo, hi = (int(x) for x in args.seqs.split("-"))
        for sq in range(lo, hi + 1):
            secs = args.seconds or 200.0
            run_ref(args.exe, args.game_dir, sq, int(secs * TICK_HZ), [], args.driver, ops)
            print("seq %d: %d distinct opcodes so far" % (sq, len(ops)), file=sys.stderr)
        for k in sorted(ops):
            print("%-12s %d" % (k, ops[k]))
        return 0

    ticks = int(args.seconds * TICK_HZ)
    events = parse_events(vars(args))
    log = run_ref(args.exe, args.game_dir, args.seq, ticks, events, args.driver, xmi=args.xmi,
                  loops=args.loops)
    if args.cmd == "ref":
        with open(args.out, "w") as f:
            f.write("\n".join(log) + "\n")
        print("%s: %d lines, %d OPL writes" % (args.out, len(log),
                                                sum(1 for x in log if x.startswith("w "))))
        return 0

    # check: the port's own log of the same scenario
    import tempfile
    tmp = args.keep or tempfile.mkdtemp(prefix="sc3mus")
    os.makedirs(tmp, exist_ok=True)
    port_log = os.path.join(tmp, "port_%02d.txt" % args.seq)
    ref_log = os.path.join(tmp, "ref_%02d.txt" % args.seq)
    with open(ref_log, "w") as f:
        f.write("\n".join(log) + "\n")
    cmd = [args.port, "--music-regs", str(args.seq), port_log, "--seconds", str(args.seconds)]
    for e in args.fade or []:
        cmd += ["--music-fade", e]
    for e in args.master or []:
        cmd += ["--music-master", e]
    for e in args.stop or []:
        cmd += ["--music-stop", e]
    if args.driver:
        cmd += ["--music-driver", args.driver]
    if args.xmi:
        cmd += ["--music-xmi", args.xmi]
    if args.loops:
        cmd += ["--music-loops", str(args.loops)]
    cmd += args.port_args.split()
    subprocess.run(cmd, check=True)
    mine = open(port_log).read().splitlines()
    return diff(log, mine)


def diff(ref, mine):
    n = min(len(ref), len(mine))
    tick = "-"
    for i in range(n):
        if ref[i].startswith("t "):
            tick = ref[i][2:]
        if ref[i] != mine[i]:
            print("DIFF at line %d (tick %s): ref %r, port %r" % (i + 1, tick, ref[i], mine[i]))
            return 1
    if len(ref) != len(mine):
        print("DIFF: lengths %d (ref) vs %d (port)" % (len(ref), len(mine)))
        return 1
    print("EQUAL: %d lines, %d OPL writes, %d driver calls, %d ticks" % (
        len(ref), sum(1 for x in ref if x.startswith("w ")),
        sum(1 for x in ref if x.startswith("c ")), sum(1 for x in ref if x.startswith("t "))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
