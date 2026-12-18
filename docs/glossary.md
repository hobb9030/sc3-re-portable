# Glossary: LE, fixups, string pools and data formats

Project terminology in one place, using the project's own evidence markers: `[V]` — verified (checked in code or data), `[G]` — inferred guess, `[U]` — unknown, not recovered. All identifiers, race and file names, offsets and numbers are given exactly as they appear elsewhere in the documentation; for the LE/loader side of the format see [`reverse-engineering/le-executable-and-loader.md`](reverse-engineering/le-executable-and-loader.md).

## 1. EXE format

| Term | Meaning |
|------|---------|
| **MZ** | 16-bit DOS header at the start of the EXE (`MZ`). In SC3 it is a DOS/4GW loader |
| **LE / LX** | Linear Executable (32-bit DOS/OS/2). The standard for games built on DOS/4GW, DOS/32A, PMODE/W. The SC3 game binary is LE |
| **DOS/4G BW-bound** | An EXE built "bound": MZ DOS/4G loader → `BW` chain → nested MZ → LE image. LE offsets are counted from the **nested** MZ |
| **BWP** | DOS/4GW Professional overlay container (`BWP\0`, with `VMM.EXP` inside). In SC3 it starts at `0xF474` |
| **object** | A segment of the LE image (in SC3: `obj1` code `0x10000`, `obj2` data `0xA0000`) |
| **page** | A 4 KB block (`0x1000`); in the SC3 file pages start at `0x60CA4` |
| **VSIZE / object flags** | Size in memory and access rights (`0x2045` ≈ r-x for code, `0x2043` ≈ rw for data) |
| **BSS** | The part of an object beyond the file-backed pages (takes no space in the file) |
| **EIP** | Entry point; in SC3 object 1 + `0x56A8C` → VA `0x66A8C` |
| **fixup** | A relocation record: a location in code/data plus a target (object + offset). Without fixups there are no references to strings/data. In SC3 ≈19 224 |
| **fixup retargeting** | Editing a fixup record to point at a new target |

## 2. Addresses

| Term | Meaning |
|------|---------|
| **VA** (virtual address) | The address Ghidra / the decompiler works with |
| **file offset** | Offset in the file |
| **SC3 conversion** | code: `VA = 0x10000 + (file − 0x60CA4)`; data: `VA = 0xA0000 + (file − 0xE2CA4)` |
| **WRONGBASE** | Suffix on the old slices (`*_WRONGBASE.bin`) extracted from the wrong base — do not use |

## 3. Tool and analysis

| Term | Meaning |
|------|---------|
| **retrokit** | The reverse-engineering toolkit: headless Ghidra + LE/LX loader + Watcom cspec + export + MCP |
| **cspec** | Compiler specification for Ghidra; the correct Watcom variant is required (`stack`/`register`) |
| **`__watcall` / `__watcall_stack`** | Watcom calling conventions: registers (callee cleanup, `RET n`) and stack (`ADD ESP,n`); the choice decides whether the decompiler sees the arguments |
| **workspace** | The `*_analysis\` directory: `retrokit.json`, `decomp\`, `notes\`, `ghidra_project\`, `logs\` |
| **decomp export** | `*_decompiled.c`, `functions.csv`, `calls.txt`, `strings.txt`, `fixups.txt`, `memory_blocks.txt` |
| **MCP** | Model Context Protocol — the `retrokit mcp <workspace>` server for agents |
| **signatures** | Byte "fingerprints" of library functions (Watcom RTL and others) used for automatic naming |
| **pinned / movable string** | A string copied into the code at a constant length (`movs`, cannot be lengthened) / an ordinary string addressed through a fixup (can be relocated) |
| **slot / NUL slot** | The space reserved for a string in the pool, including `NUL` padding; within a slot a string can be changed in place |

## 4. Data and formats

| Term | Meaning |
|------|---------|
| **text pool** | The block of strings in `obj2` (file `0xE2E68–0xEE894`): `PRELOAD`, service strings, dialogs |
| **SC3STR.DAT** | Compressed table of texts: segments, `mtab` (code tree), `otab`/`strtab` (dictionary), string stream; CP866 encoding |
| **mtab** | Decoding table (Huffman-like tree) in `SC3STR.DAT`; `mtab = 1` ⇒ the file is uncompressed |
| **Q container** | Video + sound container (magic `0x6839`, segment stream: 8 — RIFF header, 0 — audio) |
| **VOC** | Creative Voice File (CD voice-over); `unvoc.py`/`devoc.exe`/`sc3devoc.py` unpack/repack it |
| **XMIDI / MDI / DIG** | Miles AIL formats: music (XMIDI `GM.XMI`), MIDI drivers (`*.MDI`), digital drivers (`*.DIG`) |
| **CP866** | The DOS Cyrillic code page; the encoding of the text table (in the EXE and in `sc3str.dat`) |

## 5. Other

| Term | Meaning |
|------|---------|
| **`[V]` / `[G]` / `[U]`** | "verified" / "inferred" / "unknown" — the project's standard evidence markers, used in every document |
| **MD5** | File checksum; used in this project to identify builds |
| **headless** | Running Ghidra without a GUI (`analyzeHeadless`) |
| **`LEGEND.INI`** | Game path configuration: `PICDATA`, `VOCDATA`, `QDATA`, `SAVEDATA` |
