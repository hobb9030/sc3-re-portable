# Save Files and the Decodable Data Formats

This document covers what can be decoded out of Star Control 3's data files and how the save games are
laid out: the voice-over banks (`VOCDATA`), the `*.Q` movie container, the compressed text file
`SC3STR.DAT`, and — the core of the document — the `*.SAV` / `RESTART.DAT` save format, its block
order and sizes, the field map of every block, the absolute offsets taken from the SC3ED save editor,
and the byte-exact cross-check of both against a real save file.
Evidence markers: `[V]` — verified against code/files, `[G]` — concluded from indirect evidence,
`[U]` — still to be checked against a real file.

## Voice-over (VOCDATA)

- Inside the banks the payload is **RIFF WAVE**, not classic Creative VOC blocks: the record catalog
  uses **50-byte** entries, inside them are `fmt `/`data` chunks; compressed records are **IMA ADPCM**
  (`adpcm_decode_block` 0x78F80, streaming decoder 0x78BE0).
- The game plays them **streamed** with double buffering (`voice_play` 0x65E60 → `voice_stream_refill`
  0x65FC0, buffer size from the `VBUFSIZE` key) instead of loading them whole into memory.
- Tools: `Tools\voc_extractor` (`unvoc.py` — unpack a bank into files, `devoc.exe` — decode to WAV)
  and `Tools\vox_extractor2\sc3devoc.py` (`extract`/`create`, DeaDDooMER/flexpack); `create` assembles
  an uncompressed VOC (not verified in game).

## Compressed text `SC3STR.DAT`

- Format: segments → per-segment (line count, size) → line lengths → decoding table `mtab`
  (Huffman-like tree) → dictionary `otab`/`strtab` → the string stream. Full description —
  `Tools\Qtool\Sc3_Qtool\src\main\java\ru\yarm\sample\strings\SC3STRUnpacker.java` (class `SC3STR`).
- In the EXE the same algorithm is implemented by `text_decompress` 0x13560 (bit walk over the tree +
  copy from the dictionary), called from `text_get` 0x136C0; record buffer limit is
  `DAT_000e0564 = 0xC00`.
- Tools: `SC3STRUnpacker` (unpack into uncompressed form), `StarControlTextUtil` (validators
  `0x0008–0x30D9`, texts from `0x30E5`).
- The ENG file is compressed (`mtab` = 510); an unpacked variant is `mtab` = 1.

## Video `*.Q` (cutscenes)

Container `[V]`, verified both in the code of `q_movie_open` 0x60450 **and** in QTool:

| Offset | Field |
|--------|-------|
| 0x00 | `u16` magic **0x6839** |
| 0x02 | `u8` major, `u8` minor |
| 0x04 | `u16` width, `u16` height |
| 0x08 | `u8` scale_x, `u8` scale_y |
| 0x0A | `u16` u0 |
| 0x0C | `i32` vidpos |
| 0x10 | `u8` fps (0 → 5), `u8` u1 |
| 0x12 | `u16` size, `u16` u2, `u16` sndlen, `u16` u3 |
| 0x1A | segment stream: `op=8` — a 44-byte RIFF/WAV header, `op=0` — audio data, `op=1/2/5/9/11` — video/other, `op=10` — align to 0x8000, `op=-1` — end |

- **Audio from `.Q` can be extracted** (QTool: `Export WAV from Q`; reinsertion is only possible if the
  new WAV is not longer than the original).
- **Video stream**: in game code it is decoded by `q_movie_render_frame` 0x60740 `[G]` — a frame from
  the RLE table/buffer `DAT_000dbc9c`, the palette and the fill; the extended container variant
  (`size == 0x8000 && sndlen != 0`) reads 0x7FE6 bytes into `DAT_000fa218`. **There is no ready
  video decoder for `.Q` in `Tools\`** (QTool parses the segments but only skips video segments) — if
  one is needed, it is written after 0x60740.

## Save files `*.SAV` / `RESTART.DAT`

**Format `[V]`, from `save_game` 0x17FC0 / `load_game` 0x180D0:**

- A save is a **flat concatenation of blocks in a fixed order**, without tags: `save_register_chunk`
  0x181F0 / `load_register_chunk` 0x18210 simply call the passed writer/reader (the tag argument is
  unused).
- Order: `header` (0x50 bytes) → `GOLB` → `DIAG` → `QUEU` → `SYST` → `PLAN` → `RACE` → `OBJS`
  → `DIGS` → `COLO` → `FLEE` → **a 4-byte stamp `0x42861537` at the end of the file**.
- `load_game` checks the stamp and prints `WARNING: BAD SAVE DATA` on a mismatch.

Block sizes `[V]`, counted from the bodies of the writers:

| Block | Contents | Size |
|------|-----------|--------|
| `header` | 0x50 bytes; at the start — the save name (plus date/time) | 80 |
| `GOLB` | 159 `{ptr,len}` pairs — the saved globals (clock, day, and others) | variable |
| `DIAG` | dialog flags: nodes 0xDAD + items 0xEDD + lists 0x596 | 8 736 |
| `QUEU` | 4 bytes + 32 records `{ptr→offset, u32}` of 8 bytes each | 260 |
| `SYST` | 132 records × 6 bytes (three `u16`) | 792 |
| `PLAN` | 1028 records × 2 bytes (flags) | 2 056 |
| `RACE` | 29 records × 5 bytes | 145 |
| `OBJS` | 121 records × 8 bytes | 968 |
| `DIGS` | 28 records × 12 bytes (`+0` u16 planet, `+2`/`+4` u16 x/y) | 336 |
| `COLO` | 4 + N × 0x50 + 4 | variable |
| `FLEE` | 4 + fleet records (0x30 bytes each + ships) | variable |

### Verified layout in a real file `[V]`

`sc3_game\RESTART.DAT` (22 390 bytes). Note that the game data directory is not part of the published
repository — copy the file out of your own installation.

| Block | Offset | Contents |
|---|---|---|
| `header` | 0x0000 | 80 bytes (save name, date) |
| `GOLB` | 0x0050 | **243 bytes** — the sum of the sizes of the 159 globals (table `{u32 ptr; u16 size}` in the EXE at `0x28AFC`) |
| `DIAG` | 0x0143 | 8 736 |
| `QUEU` | 0x2363 | 260 |
| `SYST` | 0x2467 | 792 |
| `PLAN` | 0x278F | 2 056 |
| `RACE` | 0x2F97 | 145 |
| `OBJS` | 0x3028 | 968 (121 × 8) |
| `DIGS` | **0x33F0** | 336 (28 × 12; ends exactly at 0x3540 = `COLO`) |
| `COLO` | **0x3540** | `u32 26` + 26 × 0x50 + `u32` |
| `FLEE` | **0x3D68** | `u32 128` (fleet count) + **98** records × 0x2F up to `u32 -1` + ships + `u32 -1` |
| stamp | EOF−4 | `0x42861537` |

> Correction `[V]`, from `RESTART.DAT`: `DIGS` starts at **0x33F0**, not at 0x3400 — otherwise the last
> "record" is read out of the `COLO` block and yields a phantom dig site on planet 461 (that is exactly
> how an artifact on Helios-3 appeared in the prototype). Records: `+0` planet, `+2`/`+4` x/y, planet
> = 0 for empty entries; in the starting save the dig sites sit on planets 57…122 (not in Helios).

### Block records

- **colony** (`0x50`): `+0` u16 planet, `+2` u16 population, `+8` u8 class (0 — own, 1 — neutral,
  2 — enemy), `+9` u8 race;
- **fleet** (`0x2F`): `+0` u32 id, `+4` s16 system, `+6` s16 planet (−1 — in flight), `+8/+9` two
  flag bytes, `+0xA` s32 target (fleet id), `+0xE/+0x12` position as 16.16 (the radar offset!),
  `+0x16/+0x1A` velocity, `+0x1E` arrival time, `+0x22` time of the last step, `+0x26` s8 class;
- **ships**: pairs `{u32 fleet; u8 race; u8 type; u8; u8}` up to `u32 -1` (in `RESTART.DAT` —
  256 records).

Cross-check: 26 colonies (the first — planet 461, race 10 "Human", class 0), 98 fleets with ids 0…97;
in the Helios system three fleets — 0 (in flight, radar (91, 66)), 71 (at planet 461, class 0),
72 (at planet 463, class 2). This **matched the reference frame** `Pics\Screens\StarSystem_Helios.png`
(the icons on the radar) — see `docs/subsystems/system-screen.md`. The reference screenshots
themselves are not published: contributors capture their own from their own copy of the game.

## Cross-check against the SC3ED save editor

**[SC3ED](https://github.com/JHGuitarFreak/SC3ED)** is a save editor (Serosis, GPLv3, C#/.NET). A
local clone is kept in `refs\SC3ED` (not part of the published tree). It contains **empirical absolute
offsets** into the save file:

| What | Offset |
|-----|----------|
| save name | 0 |
| clock (`u16`) / day (`u16`) / current star | 80 / 82 / 88 |
| crew by race (26 races, stride 8, `u32`) | 12 396 … 12 604 |
| landers / RU / fuel | 12 828 / 12 964 / 12 972 |
| devices (2 bytes each, stride 8) | 12 832 … 13 202 |
| artifacts (2nd byte: 04 = not researched, 24/36 = researched) | 13 208 … 13 370 |
| colony fleet ships (5 bytes) | 20 418 … 20 422 |
| visited stars | 9 399 / 792 / 5 (three values in `Vars`) |

Besides the offsets, SC3ED is useful for its system table: **132 stars with hex codes** (`0x00..0x83`,
Acubens … Highpoint), including "Q-Space Portal F/G/M" — which matches the record count of `SYST`.

## Decodability summary

| Data | Status |
|--------|--------|
| Voice-over VOCDATA | **yes** (Tools: `unvoc.py`/`devoc.exe`/`sc3devoc.py`; code: RIFF+IMA ADPCM) |
| Text SC3STR.DAT | **yes** (Qtool `SC3STRUnpacker`; code: `text_decompress` 0x13560) |
| Audio from `.Q` | **yes** (Qtool: `Export WAV from Q`) |
| Video stream `.Q` | **no ready tool**; the container is decoded, the in-game decoder is `q_movie_render_frame` 0x60740 |
| Saves | format decoded from the code; absolute offsets — from SC3ED (`refs\SC3ED`); cross-check against a real file was `[U]` when this table was written and is done in "Verified layout in a real file" above `[V]` |
| **`.PIC` (sprites/backgrounds)** | **index and decoder implemented** (`Tools\sc3_formats\pic.py`, `lzhuff.py`); some "mixed" records remain |

The `.PIC` record format, the LZ+Huffman decompressor, the palette of every screen, the pack naming and
the open questions about images are documented in `docs/data-formats/images-and-palettes.md`.
