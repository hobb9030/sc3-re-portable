# The disc, the installer, and `STARCON3.001`

Why this page exists: a player of this port owns the CD and nothing else.  The
retail flow is "run `INSTALL.EXE` under DOS, then play", and the second half of
that is what this repository replaces - but the *first* half is still a DOS step,
and nothing in the port can read the packed volume yet.  This is what is known
about the disc, what was measured, and what is left.

> **The coder is solved (2026-12-09): every member of `STARCON3.001` is a raw
> DEFLATE stream**, and the volume's records carry the plaintext's CRC-32.  Jump to
> ["The coder: raw DEFLATE"](#the-coder-raw-deflate-solved-2026-12-09) for the
> numbers; the sections between here and there are the measurements that led to it
> and, in their "not solved" parts, the record of what does *not* work and why.
> The handover for the work that is left is
> [`DISC-INSTALL-NEXT.md`](DISC-INSTALL-NEXT.md).

## What the disc carries (measured, 2026-12-08; corrected 2026-12-09)

The volume of the retail CD (`O:\` in the session that measured it):

| on the disc, as plain files | only inside `STARCON3.001` |
|---|---|
| `STAR000.PIC` … `STAR800.PIC` - **170 pictures** (the data half) | `SC3.EXE` (1 189 325 B) |
| `STAR001.VOC` - the sound bank, 276 MB | `SC3STR.DAT` (316 927 B) |
| `Q\` - **519** `STAR*.Q` movies | `STAR000..005.FNT` (the fonts) |
| `INSTALL.EXE`, `LAUNCHER.EXE`, `GO.EXE`, `SC3MENU.BMP`, `README.TXT`, `HELP.ME`, `ENGLISH.LRM`, `MANUAL\`, `ACROBAT\`, `UNIVBE\` | `GM.XMI` (208 978 B) |
| the small `.BAT`/`.PIF` launch set, `SEQUENCE` | the `*.MDI` / `*.DIG` / `*.LST` Miles driver set, `SETSOUND.EXE/PIF` |
| `STARCON3.001` - **1 304 302 B**, the packed game half | `SC3.ICO`, `SC3.PIF`, `LEGEND.INI`, `RESTART.DAT` |

**The two columns do not overlap at all** - measured 2026-12-09 over the disc's 738
files: not one of the volume's 46 names appears anywhere on the CD, root or
subdirectory.  (This corrects the earlier table, which put the Miles drivers and
`SETSOUND.EXE` on the disc as plain files; they are inside the container.)

So the *data* half needs no installation at all - 170 pictures, the 276 MB sound
bank and 519 movies, read where they lie - and the *game* half (2 177 025 bytes in
46 files) has to come out of the container once: `Unpack` on the launcher, or
`tools/lif_extract.py`, or `--unpack-volume` (see "The coder: raw DEFLATE" and
[`LAUNCHER.md`](LAUNCHER.md) §8).

## What `STARCON3.001` is

`INSTALL.EXE` contains the string "INSTALIT Multilingual": both are
**INSTALIT** (Knowledge Dynamics), and its volumes are the **LIF** format
([LIF (Knowledge Dynamics)](http://fileformats.archiveteam.org/wiki/LIF_%28Knowledge_Dynamics%29)).

Measured layout of the file:

| region | contents |
|---|---|
| `0x00000 .. 0x13D80A` | the members' packed data |
| `0x13D810 .. 0x13D815` | a five-byte prologue (`1C 00 00 00 00`) |
| `0x13D815 .. 0x13E325` | the directory: **48 records of 59 bytes** |
| `0x13E325 .. EOF` | the trailer (969 bytes): a second, unnamed record array, per-volume markers `01 31`..`01 35` with `0x7FFFFFFF` terminators, the volume's own name `.STARCON3`, and in the last eight bytes the end of the last record (`0x13E320`) and the directory's start (`0x13D80A`) |

A named record:

```
+0   0x42 'B'          tag: a file member
+1   name              13 bytes, ASCII, NUL padded
+14  0x20              a flag byte
+15  u32               compressed size          <- the block's length
+19  u16               the packer's DOS time (0x20F1 = 04:15:34)
+21  u16               the packer's DOS date (0x20A2 = 1996-05-02)
+23  u32               CRC-32 of the PLAINTEXT, little-endian  <- verified 48/48
+27  00 01 01 00       constant
+30  u32               uncompressed size        <- verified against the files
+33  ...               flag bytes (constant)
+55  u32               END of the member's data  <- offset + compressed size
```

The CRC-32 at +23 was found on 2026-12-09 and is the strongest oracle the volume
offers: a member can be checked without any installed tree.  Measured over all 48:
the decoded plaintext's CRC-32 equals this field in **all 48** members, and
`SC3.EXE`'s equals the *installed* `SC3.EFE` - i.e. the volume carries the pristine
executable, where a played tree has a patched one.  It is also the value the
installer's own `CRC Error` / `CRCOFFILE` checks are about.

The block is therefore `volume[end - compressed : end]`, and the members are laid
out contiguously in directory order: each one starts where the previous ended
(checked for all 48; `SC3.PIF`, the last named record, is the one whose own fields
are misaligned - the trailer's unnamed records share the same 59-byte grid - and it
takes its offset from where the previous member ended, which decodes correctly).

Reading +55 as the *start* of the block was the mistake that made a handful of
members look impossible (`ESFM.MDI` "81901 bytes for 15896"); with the corrected
model every member's ratio is between 18% and 95% and nothing contradicts.

**Verification.** `tools/lif_probe.py` reads the table from any volume,
`tools/lif_extract.py` cuts every member's block out of it and decodes it with the
volume's coder (built in: raw DEFLATE, see below), and compares both against the
record's CRC-32 and, with `--check`, against an installed tree:

```
py tools\lif_extract.py O:\STARCON3.001 --out game/ --check <a folder where the game was installed>
    ...
    ADLIB.MDI      off 0x0000000 comp     4543 size    15003 crc32 ok, identical to ADLIB.MDI
    SC3.EXE        off 0x0051530 comp   671094 size  1189325 crc32 ok, DIFFERS from SC3.EXE (1189325 bytes there)
    SC3STR.DAT     off 0x00F5799 comp   295025 size   316927 crc32 ok, identical to SC3STR.DAT

    members 48
    decoded 48, failed 0, record CRC-32 matched 48
    byte-identical to <tree>: 46
```

47 of 48 sizes match the installed files exactly, the 48th is `LEGEND.INI` (below),
and the decoded bytes match too - 46 of 48, the two exceptions being exactly the
documented ones:

* `LEGEND.INI`: the volume holds the **pristine 49-byte file**, while an installed
  tree that has been played holds the 206-byte one the game wrote into it - which is
  the `docs/82` В§82.6 defect, seen from the other side;
* `SC3.EXE`: the installed copy has been patched (70 738 bytes differ), and the
  volume's decoded copy is byte-identical to the installed **`SC3.EFE`**.

A parsed table that reproduces 47 real file sizes, 48 CRC-32s and 46 file bodies
cannot be an accident, so the directory decode is settled.

The members are exactly the game half: `SC3.EXE`, `SC3STR.DAT`, six `*.FNT`,
`GM.XMI`, the driver set (`ADLIB.MDI` вЂ¦ `ULTRA.MDI`, `*.DIG`, `MSSDRVR.LST`),
`SETSOUND.EXE/PIF`, `SC3.ICO`, `SC3.PIF`, `LEGEND.INI` - 2 177 025 bytes in 46
distinct names (`SAMPLE.AD` and `SAMPLE.OPL` are two records over identical bytes).

## The coder: raw DEFLATE (solved 2026-12-09)

**Every member block is a raw DEFLATE stream**: zlib's `decompressobj(-15)` - no
zlib header, no trailer, no per-member header of any kind:

```python
import zlib
plain = zlib.decompressobj(-15).decompress(volume[end - clen:end])
```

The four bytes every earlier reading took for "coder state" (`EC 5B 0B 74`,
`EC 57 0F 74`, `ED 7B 7B 74`, `D5 55 5F 6C`, ...) **are the stream's first bytes**:
in DEFLATE the first byte is a block header - `BFINAL` in bit 0, `BTYPE` in bits
1..2.  Measured over all 48 members: 47 begin with `BTYPE = 10b` ("dynamic Huffman")
and the 48th (`LEGEND.INI`, 49 bytes) with `BTYPE = 01b` ("fixed Huffman"), which is
precisely what a deflate encoder emits for an input that small.  And every block is
consumed to its last byte - the recorded compressed size *is* the stream's length,
in all 48 members, with no header to skip and no spare byte.

What this retroactively explains about the list below: no raw literal byte appears in
a block because DEFLATE Huffman-codes its literals (measured: 0 of 3996 four-byte
windows of `ADLIB.MDI`'s plaintext occur in its block); the "litter of four-byte
preludes" looked like coder state because it *is* coder state - the first bits of a
Huffman block header; and every LZSS/LZW/LH5/DCL family member failed because
DEFLATE is none of them.

## What was not solved at the time: the coder (kept as the record of the search)

* No member is stored raw (each one's first bytes differ from the file it must
  become).
* Each member's block starts with a four-byte prelude that looks like coder
  state: `EC 5B 0B 74`, `EC 57 0F 74`, `ED 7B 7B 74`, `EC 5A 5B 73`,
  `ED 96 6D 6C` (`E?` at +0, `74`/`73`/`6C` at +3).
* **Sixteen standard LZSS variants were tested** against `ADLIB.MDI`'s known
  plaintext (length/offset splits 4/12, 5/11, 8/8, 3/13; both bit orders; both
  flag polarities): zero bytes of match.  LZSS is ruled out.
* **The game's own codec was tried too**: `Tools/sc3_formats/lzhuff.py`, the
  verified LHA `-lh5-`-style LZ + canonical Huffman decoder this port uses for
  `.PIC` (and the C port of it in `src/format/sc3_lzhuff.c`).  Run on the exact
  member blocks with the real plaintext it fails at once (`huffman: no code
  matched`) at every byte offset 0..7.  So the volume is **not** compressed with
  the game's own codec either - the two are different packers, which is worth
  knowing before spending time on the wrong one.
* **LZW was swept too**, because the family says so (В§"The specification says").
  Five initial code widths (8..12) x both bit orders x both widening rules (at
  `1<<width` and one early, as Zoo does) x nine start offsets: **not one byte** of
  `ADLIB.MDI` came back.  Plain LZW in any of those shapes is out as well.
* `INSTALL.EXE` is **self-packed**: the entry stub relocates 0x26E1 paragraphs and
  the image's entropy is 7.8 bits/byte, so its unpack routine cannot be read
  without unpacking the installer first.
* **The blocks are self-contained and deterministic** - which is the good news,
  and it was measured inside the volume alone: `SAMPLE.AD` is listed twice (two
  targets), both entries say 3622 bytes, and their blocks at 0x23D31 and 0x50B6D
  are **byte-identical** (2466 bytes each).  Two different inputs producing 2466
  identical bytes is not something a general-purpose coder does, so a member can
  be decoded on its own, without the ones before it.
* Nothing "does not tile" any more: the block lengths come from the compressed
  size at +15 and the end offset at +55 (above), every ratio lands between 18% and
  93%, and the members are contiguous.  The one record still to place is
  `SC3.PIF` at the end of the named records, where the trailer's unnamed entries
  begin.

## The specifications say

The two pages the maintainer quoted ([LIF](http://fileformats.archiveteam.org/wiki/LIF_%28Knowledge_Dynamics%29),
[RED](http://fileformats.archiveteam.org/wiki/RED_%28Knowledge_Dynamics%29)) describe two formats of
this family.  Both were checked against the disc, and **the volume matches
neither** - which is itself the most useful thing known about it, because it means
the INSTALIT installer on this CD writes a third variant of the family's container.

**LIF** (the predecessor): a member is a 54-byte header that *starts with 34 bytes
of ASCII-encoded hex digits* - date, compressed size, original size, two CRCs,
method, name.  Our volume has binary 59-byte records and not one ASCII hex digit.

**RED** (the successor, `.001` extensions - and RED is short for *Reduce*, the
company's own compression algorithm): a member is a 41-byte header beginning
`52 52 01 29` ("RR", header size 0x29), holding DOS time/date, compressed size,
decompressed size, CRC of both, fragment number, "last fragment" flag, a
compression scheme word, the name, and a CRC of the header; the data follows at
+41.  **Scheme 1 is stored, scheme 11 is LHA "lh5" segmented into 4094-byte pieces
with a 2-byte CRC appended to each segment**, and the CRC algorithm is
CRC-16/IBM-3740 (poly 0x1021, init 0xFFFF; some fields big-endian).

Measured against the disc:

| check | result |
|---|---|
| any `52 52 01 29` header in `STARCON3.001` | **none** - and the nearest "RR" is at 0x47389, inside compressed data |
| the LIF ASCII-hex header | absent (the file starts `EC 5B 0B 74`) |
| scheme 11 applied to our blocks: strip a 2-byte CRC every 4094 bytes, then lh5 | 9 skips x 7 segment sizes (0, 4094, 4096, 2048, 1024, 512, 255): **not one byte** of `ADLIB.MDI` recovered |
| as a plain lh5 stream, the block's first two bytes read as `numcodes` = 60507 | impossible (a block may hold at most 510 codes) |
| CRC-16/IBM-3740 of each member's plaintext, and of its compressed block, sought in its 59-byte record (both endians, 14 members) | **not present** |

So the coder on this disc is a scheme the pages do not name - either the LIF
family's "method 3, observed but unidentified", or the INSTALIT installer's own.

What the pages still give us, and what is worth keeping:

* the family's compressor is called **Reduce**, so a search for that name (or for
  tools that implement it) is aimed at the right thing;
* the RED page points at two implementations: **Deark** (Jason Summers' open-source
  file-format extractor, which lists RED support) and `vibeExtract:redArchive`,
  the reverse-engineered spec the page itself is based on.  Deark's source is the
  cheapest next step that does not require unpacking the installer - if its RED
  reader is close to this volume, the coder is a solved problem;
* CRC-16/IBM-3740 is the family's checksum, so a candidate decoder can be judged
  without the plaintext at all.

## Deark 1.7.3, read (2026-12-08)

Deark's `modules/kdc.c` is the Knowledge Dynamics module, and it carries both
documented schemes exactly.  What it settles, and what it does not:

* **RED** is identified by `u32be(0) == 0x52520129` and members are 41-byte
  headers; scheme 11 is lh5 **with the 4 KB history pre-filled with `0x20`**
  (`history_fill_val = 0x20`) and a zero-codes block treated as an error, and the
  compressed stream is cut into **4096-byte segments that include their 2-byte
  CRC** (`blksize = min(remaining, 4096)`, `copy blksize - 2`), the CRC being
  CRC-16/IBM-3740 written **big-endian** (`dbuf_writeu16be`).
* **LIF** (the old format) is identified by its ASCII-hex header: 17 hex-encoded
  bytes (DOS date/time, compressed length, original length, two CRCs, method),
  a 12-byte name, 54-byte header.  Method 1 is stored and **method 2 is
  `DE_LZWFMT_ZOOLZD`** - Zoo's LZW: LSB-first bit order, 9 bits growing to 13,
  codes 0..255 literals, 256 = clear, 257 = stop, first dynamic code 258.
  **Method 3 exists in the family and Deark rejects it as unsupported.**

Both were tried faithfully on this volume's member blocks, with the plaintext of
every member as the oracle:

| scheme, as Deark implements it | result on `STARCON3.001` |
|---|---|
| RED scheme 11: strip the 2-byte CRC every 4096 bytes, decode lh5 with the `0x20`-filled history | no byte recovered (the stream does not even begin with a valid lh5 block header: its first two bytes read as `numcodes` = 60507) |
| LIF method 2: Zoo-LZW, every bit offset 0..72, both dictionary-widening rules | no byte recovered |
| the 4-byte prelude of a block as a CRC-32/Adler-32 of the plaintext (so the stream would start at +4) | it is neither |

And the container itself is not one of Deark's: `de_identify_lif_kdc` requires the
ASCII-hex header and `de_identify_red` the `RR` signature, and the tree contains
**no mention of an INSTALIT volume** (59-byte records, tag `0x42`, a trailer
holding `.STARCON3`).  So the disc's container is a **third** Knowledge Dynamics
variant, and its coder is neither of the two schemes the public record describes -
which is consistent with the family's own "method 3, observed but unidentified".

What is left, therefore, is not guessing: it is either a tool that knows this
variant (the `vibeExtract:redArchive` spec the wiki cites, or `dexvert`'s
`archive/redArchive` module, neither of which is part of this repository), or the
installer's own decoder read out of memory - `tools/unpack_install.py`, which needs
the DOS layer described below.

## The redArchive specification, read (2026-12-08)

The `vibeExtract` text the wiki cites (16 943 bytes, plus its Python reader) was
obtained and read.  It is a thorough description of **RED** - and it confirms, in
more detail, everything `modules/kdc.c` said, while adding two useful things:

* scheme 11's "compressed size" field **includes** the per-segment CRCs; the CRC of
  the *header itself* sits big-endian at offset 39 and covers bytes 2..38; the
  compressed-data CRC is 0xFFFF for scheme 11 and meaningful for scheme 1;
* archives produced by INSTALL are accompanied by an **`INSTALL.DAT`** text script
  that maps entry names to output filenames - the 13-byte name field is only an
  identifier.

It also states plainly that its own multi-volume truncation case is **unsolved** -
the same wall this investigation hit from the other side.

And it does not describe this disc's container: a RED archive begins with
`52 52 01 29` and is a bare sequence of 41-byte member records, with no directory
and no trailer; `STARCON3.001` begins `EC 5B 0B 74`, carries 48 records of 59 bytes
in a directory *at the end*, and ends with a 969-byte trailer naming the volume
(`.STARCON3`).

One more loophole was closed with it.  The spec names LH5 as LHA's `-lh5-` - an
8192-byte window - while the decoder this port uses for `.PIC` has a **4096-byte**
history ring, so every earlier "not lh5" verdict had been reached with a window
half the documented size.  Re-run with the ring widened to 8192, on the member
blocks, both plain and with the scheme-11 framing (drop a 2-byte CRC every 4096
bytes): still `huffman: no code matched`, i.e. the failure is at the Huffman-table
stage, which the window size cannot explain.  The blocks are not LH5 streams.

So four independent descriptions/implementations have now been tried faithfully and
all four fail on this volume: LIF method 2 (Zoo LZW, dearK), RED scheme 11 (LH5 +
segmented CRCs, as implemented by Deark *and* by redArchive.py), stored, and the
game's own LZ+Huffman.  What the disc carries is an INSTALIT container whose reader
only exists inside `INSTALL.EXE`.

## Where the PVL reader is (2026-12-08, for the next session)

> **Corrected 2026-12-09.**  The first bullet below was wrong, and the reason is
> instructive: the installer *does* open files, and it exits 3 **before `main`** - in
> the C runtime's start-up - because the emulator left the PSP's **top-of-memory word
> at zero**, so the program shrank its DOS block to its own end and owned a heap of
> exactly zero bytes.  The far heap's `sbrk` (`0x129D0`) refuses, and the runtime's
> "raise message 0x16" path exits 3 with an empty message.  With a real PSP
> (`CD 20`, top of memory `0x9FFF`, an environment segment) the same run executes
> 4 900 000 instructions, prints its own text and opens files; and `AH=42h` must
> sign-extend the seek offset (`CX:DX = 0xFFFF:F800` is "end - 2048", not a position
> past EOF - read as unsigned it makes the following read return nothing and the
> installer report `Error Code 2229`).  What the installer then does: it opens the
> file whose name it built (empty on this disc), reads the **last 2048 bytes**, and
> scans them **backwards** for the ASCII string **`934730434875`** - a constant at two
> offsets in `INSTALL.EXE`, next to its `[SCRIPT]`/`[PVL]`/`[PVM]`/`[IML`/`Encrypted`
> keyword table.  So it is looking for its **install script**, and this CD carries
> none: no `*.DAT`, `*.PVL`, `*.PVM` or `*.IML` exists anywhere on it.  The coder was
> settled without the installer (see "The coder: raw DEFLATE"), so this no longer
> blocks anything - but a future session reading that body should not repeat the
> "it never opens a file" conclusion.  The body's data segment is **`0x5C1B`** at
> runtime (a string at linear `0x602EE` is `DS:0x413E`), and the
> `Extracting Files:`/`CRC Error` loop lives at **`0x4574E`**.

Two more measurements, both from the same emulator run:

* **the installer never asks for a file at all.**  Aliasing the disc's volume as
  `STARCON3.PVL`, `SC3.PVL`, `INSTALL.PVL` and answering *any* `*.PVL`/`*.PVM`
  request with its bytes changes nothing: there is no `AH=3D` in the whole run.  It
  needs the **`INSTALL.DAT` script** (the thing that lists groups and libraries), and
  without it the PVL references are never constructed - "No PVL is available. File
  installation will be simulated." is exactly that path.  Writing a valid
  `INSTALL.DAT` means writing a program in INSTALIT's script language, whose keyword
  table is *in the dump* (`SubStringOf`, `FullPathTo`, `UseHeader`, `AllowMultiple`,
  `ConfirmIfNone`, `PreselectAll`, `NoThermometer`, ...) but whose syntax is not
  documented anywhere we have.
* **the reader is nevertheless in memory and findable**, because the stub decrypted
  the whole body.  The strings sit at 0x5C000..0x60700 and the code that uses them is
  reachable by their 16-bit offsets.  First hit: `"Extracting Files:"` (offset 0x02EE)
  is referenced at `CS=554D`:

  ```
  554D:000B  mov  dx, 0x2EE        ; "Extracting Files:"
  554D:000F  push dx
  554E:0000  lcall 0x205B:0x03EF   ; the library/member loop lives out there
  ```

  so the member loop is entered through `CS=554C..554E`, and the call that decodes one
  member is within a few instructions of it.  `"CRC Error"` (0x0326), `"CRCOFFILE"`
  (0xFF83) and `"CRCOFLIBRARYFILE"` (0xFF92) are the other anchors worth following -
  the CRC check runs right after a decode, which is exactly the place to look.

## Ghidra (headless import)

Ghidra cannot find the JDK by itself - it looks for a saved `java_home.save` in
`%APPDATA%\ghidra\ghidra_<version>_PUBLIC\` and, failing that, asks interactively,
which headless cannot answer.  The fix is one line in
`<Ghidra>\support\launch.properties`:

```
JAVA_HOME_OVERRIDE=<JDK 21 installation>
```

With that, importing the decrypted body works:

```
py tools/unpack_install.py <INSTALL.EXE>                   # -> emu_memory.bin
py -c "d=open('emu_memory.bin','rb').read(); open('body.bin','wb').write(d[0x10000:0x96000])"
mkdir ghproj
<Ghidra>\support\analyzeHeadless.bat ghproj body -import body.bin ^
    -processor "x86:LE:16:Real Mode" -loader BinaryLoader ^
    -loader-baseAddr 0x10000 -deleteProject
```

One thing learned the hard way, so the next session does not repeat it: a 548 KB raw
blob with no entry points makes the auto-analyser invent hundreds of
functions and spend minutes decompiling noise (`Unable to resolve constructor at
6000:1164` and friends).  Import a *cut* region - the runtime at 0x10000..0x30000
and the body at 0x50000..0x96000 are the two that matter - or turn analysis off and
disassemble only the ranges the emulator actually executed.

The addresses in the dump are Ghidra addresses (16-bit real mode, flat): the LZSS bit
reader found by emulation is segment 0x6686 offset 0x0003, i.e. 0x66863.

## How to continue (the reading end)

`tools/unpack_install.py` produces the memory dump; `tools/peek_unpacked.py` reads it:

```
py tools/unpack_install.py <INSTALL.EXE>           # writes emu_memory.bin
py tools/peek_unpacked.py --strings PVL
py tools/peek_unpacked.py --find "Extracting Files:"
py tools/peek_unpacked.py --xref 0x602EE
py tools/peek_unpacked.py --at 0x554C:0x0004 --count 40
```

`--xref` matches the string's offset as a 16-bit immediate, so it also reports
coincidences - the surrounding disassembly is printed to tell them apart.  This is
also the moment where **Ghidra earns its keep**: import the dump region
(0x10000..0x96000 is the decoded body) as `x86:LE:16:Real Mode` with base 0x10100, and
its cross-references do what `--xref` does by hand.  Nothing in the *file* is worth
giving to a decompiler - the file is packed; only the dump is.

The one unknown left for the member coder is its **framing**: the member blocks begin
`EC 5B 0B 74`, which is not the DCL-style header the installer's own unpacker takes.
The place to look is the member loop, entered from `CS=554D` through
`lcall 0x205B:0x03EF`, next to the `"CRC Error"` / `"CRCOFFILE"` checks.

*(Answered 2026-12-09, and it was not a framing question at all: there is no framing -
the block starts with the DEFLATE stream's first byte.  See "The coder: raw
DEFLATE".)*

## The decoded body relocates itself (2026-12-08)

One more piece, from disassembling around the decoder: the code right after it is the
**dynamic relocation of the decoded body**, not more decoder:

```
6692:0006  mov   si, 0x48          ; the body's own relocation table at ds:0048
6692:0009  mov   cx, 0x1B9D        ; 7 069 entries
6692:000C  lodsw ax, [si]
6692:000D  or    ax, ax
6692:000F  js    6693:000A         ; a negative entry is a run marker
6693:0001  add   ax, bp            ; ax = table segment + load segment
6693:0003  mov   es, ax
6693:0005  lodsw ax, [si]
6693:0006  mov   bx, ax
6693:0008  jmp   6694:0000
6694:0000  add   word ptr es:[bx], bp   ; patch the word with the load segment
6694:0003  loop  6692:000C
6694:0007  add   bp, 0x54D7
6694:000B  mov   ss, bp             ; the stack moves to the relocated image
6694:000D  mov   sp, 0x80
```

So the sequence is: decode the body (the DCL-style LZSS of the previous section), then
relocate 7 069 words with the load segment, then move SS/SP.  That is what the 4 831
365 instructions of a run actually do, and it explains why the file's `CD 21` pairs are
not the ones that execute.

Also measured: the bytes *before* the bit reader (0x66800..0x66860) are **data**, not
the routine's entry - they disassemble to noise - so the decoder is entered from a
higher segment and its init (where `si`, `di`, `es` and the length table come from) has
to be found from the caller side.  The anchor for that search is the string reference
found earlier:

```
554D:000B  mov  dx, 0x2EE      ; "Extracting Files:"
554E:0000  lcall 0x205B:0x03EF ; the library/member loop
```

## The installer's own unpacker, read out of memory (2026-12-08)

The emulator's hottest addresses are its decoder, and disassembling them gives the
whole algorithm.  It sits at `CS=6686`/`CS=668D` of the *relocated* copy (linear
0x66860 in the dump), and it is a bit-oriented LZSS:

```
6686:0003  shr bp,1          ; getbit: CF = next bit, LSB of a 16-bit word first
6686:0005  dec dl            ; 16 bits per word
6686:0007  jne 6686:000E
6686:0009  lodsw             ; bp = [ds:si], si += 2
6686:000A  mov bp,ax
6686:000C  mov dl,0x10
6686:000E  ret

668D:007C  call getbit
668D:007F  jae  668D:00E4    ; bit 0 -> a match, bit 1 -> a literal (movsb)
668D:0081  movsb             ; literal byte from ds:si
668D:0084  call getbit       ; match: first bit says "short length or table"
668D:0087  lodsb             ; a byte of the distance
668D:0088  mov bh,0xff / mov bl,al
668D:008C  jb   6686:000F    ; ... and the length code path
668D:008F  call getbit       ; "same distance as last time" flag
668D:0093  cmp bh,bl
668D:0097  call getbit       ; 0x2000-boundary sliding of the window:
668D:009C  mov cl,4          ;   es += di>>4 ; di = (di & 15) + 0x2000
668D:00A5  sub ah,2          ;   the same for ds:si
```

and the length code is the classic two-step shape:

```
6686:0019  mov dh,2 / mov cl,3        ; 3 bits -> lengths 2..4 (sub bh,dh)
6686:002F  mov cl,4 / inc dh (x3)     ; else a 4-bit table index, 3 extra bits,
6686:005C  add dh,9                   ; lengths 9..24
6686:0061  lodsb / mov cl,al          ; or a literal length byte, +0x11
```

That is the **PKWARE DCL "implode" family of LZSS** (1 flag bit per token, a 4 KB/8 KB
window that slides in 16-byte steps across segment boundaries, a length alphabet of
2..4 plus a table plus long lengths, and a "repeat the previous distance"
optimisation) - which is what a 1996 DOS installer would use to pack itself, and it
is why the installer's body exists only after the stub has run.

Two cautions before anyone uses this as *the* member coder:

* the member blocks do **not** start with a DCL header: `ADLIB.MDI`'s block begins
  `EC 5B 0B 74`, where an implode stream starts with 0 or 1 (literal mode) and a
  dictionary-size byte.  So this function unpacks *the installer*, and the PVL
  members are framed differently - either with their tables stored per library, or
  with another of the family's schemes;
* the way to see the members' framing is to get the installer as far as reading the
  library: it stops because `INSTALL.DAT` (the name map) is missing, printing
  "No PVL is available. File installation will be simulated."  Give it a minimal
  `INSTALL.DAT` and the same style of call will appear on a member.

## Unpacking `INSTALL.EXE` (started 2026-12-08)

The installer is **self-hidden**: the raw image holds only **six** `CD 21` pairs
(INT 21h) in 182 KB - far too few for an installer engine - yet running it on an
8086 emulator takes INT 21h at offsets where the file holds no such pair.  So the
0x35-byte stub at the entry rewrites the image before it hands off with a far jump
(`52B5:3C8C`, after moving the region at image offset 0x26E00 upward by 0x2FAE
paragraphs 16 bytes at a time).  The volume's decoder therefore has to be read out
of *memory after the stub has run*, not out of the file.

`tools/unpack_install.py` is that harness: it loads the MZ image where DOS would
(PSP 0x1000, load segment 0x1010, the one relocation applied), stubs the interrupt
table and executes.  In the development run it reached the installer's own start-up
(DOS version, interrupt vectors, memory resize, IOCTL, video mode).  What it still
needs to reach the volume reader is a DOS layer: `AH=4Ch` must stop the run instead
of looping, `AH=3Dh/3Fh/42h/3Eh` must open, read and seek the real `STARCON3.001`,
`AH=44h/48h` must answer sanely, `INT 10h/16h/33h` must be no-ops, and the
installer's prompts have to be answered the way its script expects.  Then the memory
dump (`--dump SEG:OFF`) holds the reader, to be disassembled with capstone and
searched for the 59-byte-record walk (constants 0x3B, 0x1E, 0x37).

## The two routes to a decoder

1. **The specification.**  The LIF page above is the format's own description;
   reading it may name the coder outright.  (The searches done in this session
   returned the page's URL but never its body: the tools at hand cannot fetch a
   page, so this is the one step that wants a browser.  Whatever the page says
   about compression - a named algorithm, a mode flag, even just "no compression
   unless the script asks for it" - decides the next hour of work.)
2. **The installer's code.**  Disassemble `INSTALL.EXE`, but unpack the installer
   first: its stub is a self-relocator with a 16-byte move loop and the payload
   is dense, so either the same LIF coder or an EXE packer has to be undone
   before the volume reader appears.  Then look for the code that walks 59-byte
   records (`mov cx, 3Bh`), compares names, and calls the decoder.
   `capstone` is available in the analysis environment (`py -m pip show capstone`),
   which is enough for a 16-bit real-mode sweep without Ghidra.

Acceptance is already written: decode all 48 members and compare them
byte-for-byte with an installed tree.  Every plaintext exists, so a wrong coder
fails on the first byte.

## What the port does with it (built 2026-12-09)

The launcher knows **three folders** and probes them for both halves:

* the **data** half (`STAR000.PIC`, `Q\`) is read where it lies - the disc, nothing
  copied, 600 MB staying on the CD as the retail game did;
* the **game** half (`SC3.EXE`, `*.FNT`, `SC3STR.DAT`, ...) is written once into the
  folder `sc3_portable.exe` is in, by the launcher's **`Unpack`** button (or
  `--unpack-volume`, or `tools/lif_extract.py`).  `game_dir` defaults to that folder,
  so the executable's own directory *is* the game directory and a player needs no
  notion of two folders at all;
* the **saves** go into the game folder, the way the retail game wrote them there -
  and when that folder does not take files (a disc, Program Files) both the unpack
  and the saves fall back to `%LOCALAPPDATA%\sc3_portable\game` (`sc3_cfg_unpack_dir`,
  `sc3_cfg_home`).

What the unpack guarantees - verification against the record's CRC-32, "write once"
idempotence, `<name>.part` and a rename, and that `LEGEND.INI` is only ever created,
never restored over the player's copy - is [`LAUNCHER.md`](LAUNCHER.md) section 8.  On
the retail disc the numbers are **46 files, 2 177 025 bytes, 48 records** (two of
them name the same file twice), and a second run prints
`unpack: 0 file(s), 0 byte(s), 45 kept, 1 seed(s) left alone`.

So the DOS step is gone: no `INSTALL.EXE`, no DOSBox and no installed tree is
needed - a folder with the executable, and one click on `Unpack`.
