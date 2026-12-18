# Game and binaries: the `sc3_game\` folder and `SC3.EXE`

The English installation of Star Control 3 (1996) — the folder that holds the **target file of the project, `SC3.EXE`**, the binary to be reconstructed and studied. Markers: V — verified (by a command or by parsing the file), G — guess. There is **no CD data** in the folder: pictures, levels and voice-over live on the disc and their paths are set in `LEGEND.INI` (`PICDATA`, `VOCDATA`, `QDATA` → `D:\`). Only the EXE, the texts and the fonts can be studied from the folder alone; running the game requires a mounted CD image and a correct `LEGEND.INI`.

## 1. Folder contents

| Group | Files | Purpose |
|-------|-------|---------|
| Executables | `SC3.EXE` (1 189 325 B), `SETSOUND.EXE` (119 408 B), `MSSW95.EXE` (8 029 B) | the game; sound setup (Miles); helper for launching sound under Win95 |
| Texts | `SC3STR.DAT` (316 927 B) | packed table of all in-game texts (see below) |
| Fonts | `STAR000.FNT`, `STAR001.FNT`, `STAR003.FNT`, `STAR004.FNT`, `STAR005.FNT` (2 418 B each), `STAR002.FNT` (580 B) | interface font sets (V: sizes) |
| Music | `GM.XMI` (208 978 B) | General MIDI music bank (XMIDI, Miles/AIL) — the only music file in the folder (V) |
| Miles drivers (MIDI) | `*.MDI`: ADLIB, ADLIBG, ESFM, MPU401, MT32MPU, OPL3, PAS, PASPLUS, SBAWE32, SBLASTER, SBPRO1, SBPRO2, SNDSCAPE, ULTRA, IWAV, NVMPU | MIDI synthesizer devices (V: ~16 files) |
| Miles drivers (DIG/digital sound) | `*.DIG`: ADRV688, IWAV, JAMMER, NVDIG, PROAUDIO, RAP10, SB16, SBLASTER, SBPRO, SNDSCAPE, SNDSYS, ULTRA | digital devices (V: 12 files) |
| Misc | `SAMPLE.AD`, `SAMPLE.OPL` (3 622 B each), `MSSDRVR.LST` (19 800 B) | Miles driver samples/lists |
| Icon/PIF | `SC3.ICO` (3 310 B), `SC3.PIF`, `SETSOUND.PIF` (967 B each) | shortcuts for Windows 3.x/95 |
| Settings | `LEGEND.INI` (52 B), `MDI.INI` (200 B), `DIG.INI` (199 B), `LEGEND.03` (49 B) | data paths and sound device selection |

## 2. Anatomy of `SC3.EXE` (V)

The full picture lives in the LE/loader notes (`docs/reverse-engineering/le-executable-and-loader.md`); this is a condensed summary for navigation.

| Layer | Offsets | Meaning |
|-------|---------|---------|
| DOS MZ loader | `0x0–0xF474` (62 580 B) | DOS/4GW Professional launcher |
| BWP overlay | `@0xF474`, magic `BWP\0`, `VMM.EXP` at `0xF4E4` | DOS/4GW wrapper; the nested MZ lives inside it |
| Nested MZ | `0x352A4` (e_lfanew `0x2998`) | the image the LE offsets are bound to |
| LE header | `0x37C3C` | cpu `2` (i386), os `1` (DOS), 194 pages of `0x1000`, the last one `0x929` |
| Page data | **`0x60CA4`** | the content of the objects; LE offsets are counted from `0x352A4`, not from the header |
| Object 1 — code | VA `0x10000`, `0x81935` B (130 pages) | x86-32 game code (Watcom) |
| Object 2 — data | VA `0xA0000`, `0x7DAB0` B (64 pages of 4 KB, the last one `0x929`) | data; **the text pool sits at the start of the object** |
| BSS of object 2 | VA `0xE0000–0x11DAB0` (V, the `obj2_bss` block of the legacy `SC3Prep.java`) | uninitialized data past the file-backed pages |
| Entry | VA `0x66A8C` (EIP `0x56A8C` in object 1) | entry point |
| Fixups | ≈19 224 records | relocations: without them the code has no references to strings/data |

Addressing rules (V, confirmed by checking the fixups):

- pages start in the file at `0x60CA4`, LE offsets are relative to the nested MZ `0x352A4`;
- `VA = 0x10000 + (file − 0x60CA4)` for code, `VA = 0xA0000 + (file − 0xE2CA4)` for data;
- 19 223/19 223 32-bit fixup sources already contain their target offset — that was the proof of the correct base.

The text pool (V):

- file `0xE2E68–0xEE894` ≈ 47 660 B → VA `0xA01C4–0xABBF0`, at the start of object 2;
- it begins with the `PRELOAD` block / output data and service strings (`ERROR: No space for text %d + %d >= %d` at `0xE2E47`);
- strings are C strings with binary tags between the records; careful — some strings are "pinned" (copied into the code, the length cannot change) and some are addressed through a fixup.

## 3. `SC3STR.DAT` — the text table

The format is fully worked out in `Tools\Qtool\Sc3_Qtool\src\main\java\ru\yarm\sample\strings\SC3STRUnpacker.java` (class `SC3STR`). Verified by parsing that file:

| Field | Value in the ENG version |
|-------|--------------------------|
| Segments | 1 |
| Strings in the segment | 6 249 |
| Size of the compressed segment data | 301 000 B |
| Huffman table `mtab` | 510 records (`0x30DA`) |
| `otab` table / `strtab` dictionary | 256 / 1 883 B |
| Text encoding | CP866 (ASCII in ENG) |

Why it matters: the interface/dialog strings in `SC3STR.DAT` are **compressed** (a proprietary scheme with the `mtab` tree) and do not only live in the EXE. `Qtool` is used to read and rebuild them (see `docs/data-formats/text-strings.md`). The table also has an **unpacked** variant (`mtab = 1`, empty dictionary).

Note (V): the EXE also has its own text pool (see above) — part of the text lives in the EXE, part is loaded from `SC3STR.DAT` and external text files; race dialogs, according to the notes, are absent from the EXE and are loaded separately.

The loader (V, primary decompilation — see `docs/toolchain.md`):

- `FUN_000130b0` — initialization: opens `SC3STR.DAT`, reads the segment table into `DAT_000dfe40`, computes the maximum string length, sets the buffer limit `DAT_000e0564 = 0xC00` (3072 B) with degradation in `0x100` steps when memory runs short, and allocates the buffers (`No memory for text data`);
- `FUN_000136c0` — reads records with a `used + need >= limit` check (`DAT_000e0562` / `DAT_000e0564` — BSS variables of object 2 at VA `0xE0562`/`0xE0564`);
- `PRELOAD` (`0xA01C4`) is addressed as DATA from `FUN_00013af0`.

## 4. Fonts and sound

- The fonts `STAR00x.FNT` are 2 418 B each (except `STAR002.FNT`, 580 B).
- Sound is Miles Sound System (AIL): `*.MDI`/`*.DIG` drivers, the device list `MSSDRVR.LST`, music `GM.XMI` (XMIDI). `retrokit info` confirms the libraries: Watcom RTL 1994, Miles AIL, DIGPAK/MIDPAK, VESA/UniVBE (V).
- Voice-over is stored separately in banks on the CD (`VOCDATA`; they are not in the folder). Inside a bank there is a directory of 50-byte records and **RIFF WAVE** data (IMA ADPCM compression) rather than classic VOC blocks; the game plays them as a stream with double buffering (`voice_play` 0x65E60). Unpacking — `Tools\voc_extractor` and `Tools\vox_extractor2\sc3devoc.py` (see `docs/data-formats/text-strings.md`, which refines the format from the decompilation).

## 5. What this means for the work

1. The **target** is exactly this `SC3.EXE` (ENG, 2 LE objects).
2. Reverse-engineering first needs a full Ghidra analysis with `retrokit` — see `docs/toolchain.md`.
3. Texts have to be touched in two places: the pool in the EXE (fixup/pinned, see `docs/reverse-engineering/le-executable-and-loader.md`) and `SC3STR.DAT` (see `docs/data-formats/text-strings.md`).
4. The English `SC3.EXE` is the reference for cross-checking: any edit or build is verified against it byte by byte.

## 6. How to re-verify

```powershell
cd retrokit
$env:GHIDRA_INSTALL_DIR = '<Ghidra installation>'
py -m retrokit info ..\sc3_game\SC3.EXE          # LE, DOS/4G BW-bound, Watcom, libraries
Get-FileHash ..\sc3_game\SC3.EXE -Algorithm MD5  # 33C3EED1C80033C75EDEBF759366A7C2
```

Sources: the LE/loader notes (`docs/reverse-engineering/le-executable-and-loader.md`), the string-pool analysis, and `Tools\Qtool\Sc3_Qtool\src\main\java\ru\yarm\sample\strings\SC3STRUnpacker.java`.
