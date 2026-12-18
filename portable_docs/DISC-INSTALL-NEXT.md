# The disc's volume: handover to the next session

**Read this first if the session is about `STARCON3.001`.**  Everything else about the
launcher and the pre-game menu is in [`LAUNCHER.md`](LAUNCHER.md); the measurements
behind every claim here are in [`DISC-INSTALL.md`](DISC-INSTALL.md).

## 1. The objective is met: the coder is raw DEFLATE

The game half of the retail CD (2 177 025 bytes in 46 files: `SC3.EXE`,
`SC3STR.DAT`, the six `*.FNT`, `GM.XMI`, the Miles driver set, `SETSOUND.*`,
`SC3.ICO`, `SC3.PIF`, the pristine `LEGEND.INI`) lives in `O:\STARCON3.001`, and
**every member block of that volume is a raw DEFLATE stream** - `zlib`'s
`decompressobj(-15)`, no zlib header, no trailer, no per-member header at all:

```python
import zlib
plain = zlib.decompressobj(-15).decompress(block)     # block = volume[end-clen:end]
```

The four bytes that every earlier attempt read as "coder state"
(`EC 5B 0B 74`, `EC 57 0F 74`, `ED 7B 7B 74`, `D5 55 5F 6C`, ...) **are the stream's
first bytes**: each one is a DEFLATE block header, `BFINAL` in bit 0 and `BTYPE` in
bits 1..2.  Measured over all 48 members: 47 start with `BTYPE = 10b` ("dynamic
Huffman") and the 48th (`LEGEND.INI`, 49 bytes) with `BTYPE = 01b` ("fixed Huffman"),
which is exactly what a deflate encoder emits for a tiny input.  There is no
compression scheme of the LIF/RED family in this volume, and no "Reduce": the
container is INSTALIT's, the *coder* is PKWARE's deflate.

`tools/lif_extract.py` uses it by default now (`--decode FILE` still overrides it).

## 2. The numbers (2026-12-09, against the retail disc)

| check | result |
|---|---|
| members decoded | **48 of 48** |
| decoded size equals the record's size at +30 | **48 of 48** |
| decoded plaintext's CRC-32 equals the record's u32 at +23 | **48 of 48** |
| block bytes consumed by the deflate stream | **exactly the block, all 48** (no spare byte, no header) |
| byte-identical to a played installed tree | 46 of 48 |
| the two that differ | `LEGEND.INI` (the volume holds the pristine 49-byte file, the played tree the 206-byte one the game wrote) and `SC3.EXE` (the installed copy is patched; the volume's copy is byte-identical to the installed **`SC3.EFE`**) |

`py tools/lif_extract.py O:\STARCON3.001 --out game/ --check <an installed tree>`
prints that table; the run needs no installed tree at all, because the record's own
CRC-32 is the oracle.

## 3. What is left to do

1. ~~Port the reader to C~~ - **done**: `src_portable_og/src/format/sc3_pvl.c` and
   `include/sc3/sc3_pvl.h` hold the 59-byte record walk plus a raw inflate written
   from RFC 1951 (the tree has no zlib and `SOURCES.md` does not allow borrowing
   source).  `test_pvl` in `src/core/sc3_selftest.c` decodes the **whole retail
   volume** against the record CRC-32s - 48 of 48 - whenever the volume sits beside
   the game tree, and its data-free half (three deflate streams zlib produced, one of
   them a Huffman block followed by a stored one, plus a stored block built inside
   the test) runs everywhere.  The gate with it: **3404 checks / 0 failures,
   ctest 3/3, 0 warnings**, the start-up save still the retail `RESTART.DAT` byte for
   byte.
2. ~~The launcher's one-time unpack~~ - **done**: the launcher has an `Unpack`
   button and `--unpack-volume`, and both write the game half into the folder
   `sc3_portable.exe` is in (46 files, 2 177 025 bytes; 48 records, two of them
   naming one file twice).  Verified against the record CRC-32 of every member,
   idempotent (a second run writes nothing), atomic per file, `LEGEND.INI` only
   ever created, and a folder that does not take files falls back to
   `%LOCALAPPDATA%\sc3_portable\game`.  The rules are
   [`LAUNCHER.md`](LAUNCHER.md) section 8 and the pinned checks are
   `test_pvl_unpack` in `src/core/sc3_selftest.c`.
3. Everything else on this task is now bookkeeping: no port work is blocked, and the
   "double-click and play" goal is one launcher step away.

## 4. The container, as it now stands

`STARCON3.001`, 1 304 302 bytes:

| region | contents |
|---|---|
| `0x00000 .. 0x13D80A` | the members' DEFLATE streams, contiguous, in directory order |
| `0x13D80A .. 0x13D815` | a five-byte prologue (`1C 00 00 00 00`) |
| `0x13D815 .. 0x13E325` | the directory: 48 records of 59 bytes |
| `0x13E325 .. EOF` | a 969-byte trailer (see `DISC-INSTALL.md`) |

A record:

```
+0   0x42 'B'    tag: a file member
+1   name        13 bytes, ASCII, NUL padded
+14  0x20        padding
+15  u32         compressed size   <- the block's length
+19  u16         the packer's time (DOS format: 0x20F1 is 04:15:34)
+21  u16         the packer's date
+23  u32         CRC-32 of the PLAINTEXT, little-endian   <- verified, 48/48
+27  00 01 01 00 constant
+30  u32         uncompressed size
+33  ...         constant flag bytes
+55  u32         END of the member's data = offset + compressed size
```

The block is `volume[end - compressed : end]`, and the members are contiguous in
directory order (each one starts where the previous ended).

The CRC-32 field is the single most useful measurement of this session: it makes a
member checkable on its own, without any installed tree, and it is also the value the
installer's own `CRC Error` / `CRCOFFILE` checks refer to.

## 5. Do not repeat these - and now we know why they failed

Every entry below was tried faithfully and failed; the reason is one and the same:
**the stream is Huffman-coded end to end, with no flag bits and no literal bytes.**

| scheme, as implemented | why it could not work |
|---|---|
| 16 generic LZSS variants (flag bits per token, literals stored raw) | no raw literal byte appears in any block - measured: **0 of 3996** four-byte windows of `ADLIB.MDI`'s plaintext occur in its block |
| Zoo LZW (LIF method 2), LZW classic | different code space entirely |
| RED scheme 11 = LH5 + per-segment CRC | LH5's table header is not deflate's (which begins with `BFINAL`/`BTYPE`, not a block-size byte) |
| the game's own LZ+Huffman (`lzhuff.py` / `sc3_lzhuff.c`) | same reason: a *different* Huffman header, and `numcodes` read from the prelude is impossible |
| stored, and CRC-16/IBM-3740 in the record | the record carries a CRC-32 at +23, not a CRC-16 |

And the container is still **not** LIF and **not** RED (no `RR` header, no ASCII-hex
member header): it is a third variant of the family, as `DISC-INSTALL.md` says.

## 6. The installer emulator: three corrections

`tools/unpack_install.py` printed that the installer "never opens a file" and exits 3
because `INSTALL.DAT` is missing.  That conclusion was wrong in its mechanism, and the
reason is worth keeping because each defect hid the next:

1. **the PSP's top-of-memory word was zero.**  The C runtime's start-up reads it
   (`1010:000C mov bp,[2]`), sizes its DOS block from it, and with it zero the program
   shrinks its block to its own end and then owns a **heap of exactly zero bytes**.
   The far heap's `sbrk` (`0x129D0`) refuses, `main` is never reached, and the runtime
   exits **3** - the "raise message 0x16" path with an empty message.  Filling in a
   real PSP (`CD 20`, top of memory `0x9FFF`, an environment segment) makes the
   installer run **4 900 000 instructions**, print its own text, and open files.
2. **`AH=42h` (seek) needs a SIGNED dword.**  The installer seeks "end - 2048" as
   `CX:DX = 0xFFFF:F800`; read as unsigned, the position lands past EOF, the following
   read returns nothing, and the installer reports `Error Code 2229`.
3. **the memory services have to be honest**: `AH=48h`/`49h`/`4Ah` over a paragraph
   break, with `CF` and `BX` set the way DOS sets them.

With those fixed the installer opens the (empty-named) file it wants, reads the **last
2048 bytes**, and scans them **backwards** for the ASCII decimal string
**`934730434875`** - a constant in `INSTALL.EXE` at two offsets, next to the
`[SCRIPT]`, `[PVL]`, `[PVM]`, `[IML`, `Encrypted`, `InCase`, `EndInCase` keyword table.
The file it wants is its install script, and **this disc does not carry one**: there is
no `*.DAT`, `*.PVL`, `*.PVM` or `*.IML` anywhere on the CD, root or subdirectory.  So
the installer still cannot install from the disc alone - **and it does not have to**:
the volume's coder is solved without it.

Two facts about the unpacked body that a future session will want: the body's data
segment is **`0x5C1B`** at runtime (so a string at linear `0x602EE` is `DS:0x413E`),
and the PVL vocabulary is used by the function at **`0x4574E`** (the
`Extracting Files:` / `CRC Error` loop) - `tools/peek_unpacked.py --at` reads it out
of the dump.

## 7. Environment traps (each cost time once)

* **The gate needs two variables**: `SC3_ROOT=<game root>` *and*
  `SC3_INI_HOME=<a directory holding the reference 100-byte LEGEND.INI>`, otherwise the
  test process writes `LEGEND.INI` into the game directory and rewrites the reference.
  Green at the last run (2026-12-09): 3404 checks / 0 failures, `ctest` 3/3,
  the start-up save byte-identical to the retail `RESTART.DAT`.
* **the test suite finds the game tree by a path relative to the working directory**,
  not through `SC3_ROOT` alone (`..\..\..\..\..\sc3_game` from `build\win32`), so a
  run started from a sandbox that cannot write there reports a handful of
  fleet-file failures that are not real - ctest, started with the tree's own access,
  is the authoritative run.
* `python` in PATH is a Microsoft Store stub - use `py`.  `capstone` and `unicorn` are
  installed; `lzhuff.py` lives in `Tools/sc3_formats/`.
* **PowerShell 5.1** mangles heredocs and here-strings, and
  `Set-Content -Encoding utf8` writes a **BOM**, which breaks Python files.  Patch
  files with the editor or with a small `py` script, and strip BOMs afterwards.
* **Ghidra** needs the JDK path in `<Ghidra>\support\launch.properties`
  (`JAVA_HOME_OVERRIDE=<JDK 21>`), or it asks for the JDK interactively and a
  headless run cannot answer.

## 8. State of the branch

`feature/sc3-menu`, on top of `0d44392`; the player opens **one** PR, so do not split
it.  Code of this work: `src_portable_og/src/format/sc3_pvl.c` (+ its header) and the
`test_pvl` section of `src/core/sc3_selftest.c`.  Tools: `tools/lif_probe.py` (reads
the volume's directory and the CRC-32 of every member), `tools/lif_extract.py` (cuts
the blocks and decodes them with raw DEFLATE - the coder is built in now),
`tools/unpack_install.py` (the emulator: MZ loader, disc-backed C:, DOS services, VGA,
tracing, memory dump, hottest-address table), and `tools/peek_unpacked.py` (strings,
xrefs and disassembly over a dump).
