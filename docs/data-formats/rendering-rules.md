# Rendering Rules: Fixed Approaches (Milestone)

**Status: milestone.** Every decision below was checked against the full data set and confirmed by
comparison with the game running. They can be relied on as a contract: if a new screen or pack is
processed by these rules, its palette will be correct. The rules cover the whole `.PIC` rendering
pipeline — how the palette of a pack is located in the code of its screen (R1–R9), how partial embedded
palettes are composed into the screen LUT (R3), and how `palette_lut` behaves as screen state that is
changed by picture loading rather than by drawing (R10).

State of the data set at the moment of freezing:

| Metric | Value |
|------------|-------|
| PNG extracted | **60 271** in 171 folders (170 packs `*.PIC`, `STAR600` split into two folders) |
| Pack palettes | **G = 170 packs (171 folders)** — no other statuses remain |
| Packs whose palette is chosen "by metric" | **0** — every one of them has a proven source |
| Packs resolved through the `MAP` table | 166 |
| Packs with palettes embedded in the records | 8 (`STAR000`, `STAR210`, `STAR600`, `STAR715`, `STAR800`, …) |

Drafts and the current state of every pack live in `docs/data-formats/images-and-palettes.md`; this
document fixes the **rules** by which the result was obtained.

## Pipeline

```
*.PIC  →  record index (u16 count + count × 0x14)
       →  record: {u16 pal_off, u16 pal_len, palette[pal_len]}? + LZ+Huffman stream
       →  palette: MAP(pack) | embedded (by pal_off, over a base) | palette of the screen
       →  LZ+Huffman decompression (Tools\sc3_formats\lzhuff.py)
       →  8-bit palettized PNG + a line in index.jsonl
```

The record format and the decompression algorithm are described in
`docs/data-formats/images-and-palettes.md`.

## Rules (R1–R10)

### R1. The palette belongs to the screen, not to the pack

Sprites in a `.PIC` almost never carry a palette: they are drawn with the screen's "current" palette.
So the source of a palette is looked for **in the code of the screen**, not in the pack: the screen-open
function calls `read_picture_header((file<<16) | record)`, and that installs the palette. Once such a
call is found, you have the answer for a whole group of packs.

How to search: `grep` for `read_picture_header(` in the decompilation next to the `*_open`/`*_redraw` of
the screen in question; the id is decoded as `file = id >> 16`, `record = id & 0xFFFF`.

### R2. The "screen → palette" table (current)

The "reference" column is how many colors of the record's palette match the palette of the reference
screenshot from `Pics\Screens\`. Those reference screenshots are not published as part of the project:
contributors capture their own from their own copy of the game, and the metric values below are
recorded so the comparison can be repeated.

| Screen | Source function | Palette | Packs | Reference |
|-------|------------------|---------|------|--------|
| Menu | `ui_main_menu_draw` 0x30910, palette `STAR000#1` = `#2` | `STAR000.PIC#2` | `STAR000` rec 6–139, icons | 256/256 |
| Battle (2D and isometric) | `melee_battle_background_setup` 0x3DFA0 (inherits) | `STAR000.PIC#3`(=`#5`) | `STAR001–029`, `STAR100–129`, `STAR101` | 255/256 (pre-battle 254/256) |
| Galaxy map | `galaxy_map_open` 0x1F940 → `0xDC0000` | `STAR220.PIC#0` | `STAR220` | 256/256 |
| System screen | `system_view_open` 0x211C0 → `0x1910000` | `STAR401.PIC#0` | `STAR400`, **`STAR401–500`** (planet frames) | 256/256 |
| Orbit / relics | — | `STAR600.PIC#0(p0)` | `STAR200`, `STAR600` rec 2–3 | — |
| Planet surface (orbit) | `plasma_map_build_palette` 0x1E6E0 | `STAR600` rec1 + rec0 + gradient (see `docs/data-formats/images-and-palettes.md`) | — (procedural) | 224/256 (`STAR210#13`) |
| Colony / construction | `colony_view_open` 0x18FE0 → `(planet%0x15)+0x2CB0015` | `STAR715.PIC#21` (rec `21+planet%21`) | `STAR700–703`, `STAR720`, `STAR715` | 256/256 (`#41`) |
| Dialogs (race faces) | `dialog_redraw` 0x56890 + `dialog_draw_portrait` 0x568F0 | `STAR800#0(p0)` (0–47) + the portrait's own palette (48–247) + service colors 252–255 | `STAR800` | ICOM: 253/256 (`#1`), 252/256 (`#22`) |
| Tutorial / other | palettes embedded in the records | `embedded` | `STAR210` | `STAR210#0`/`#4` = the palettes of the map/system |

### R3. An embedded palette is applied at `pal_off`, not from zero

The record header is `{u16 pal_off, u16 pal_len, palette[pal_len]}`; the colors land in the LUT **at
address `pal_off`** and overwrite only their own range. All other indices stay as they were from the
previously loaded screen palette — they must be taken from the base, not left as zeros.

Implementation: `pic.compose_palette(pal_off, palette, base)`; the base is set in
`export_all.SCREEN_BASE` (for dialogs — `STAR800.PIC#0(p0)`).

Violating exactly this rule produced the "corrupted race faces": the portrait palette
(`pal_off=144`) was applied from zero, i.e. it shifted by 48 indices. After the fix — `STAR800_..._G`.

### R4. One data set can sit in a pack twice

`STAR715` stores 21 landscapes of 640×480 in records **0–20** (no palette) and **21–41** (the same
pixels + the full palette). The pairs are linked as `i ↔ i+21`: the background from record `i` needs the
palette of record `i+21`. Implementation — `export_all.record_palette`.

General rule: if two ranges of records give identical pixels with different headers, look for the pair
by offset and do not treat the second range as "masks".

### R5. Records without a palette inherit the screen palette — this is the norm, not a reason to guess

The planet frames `STAR401–500` contain no palettes at all (out of 51 504 records only `STAR401` rec0
has one); they are loaded by `system_view_load_planet_frames` 0x21130 and drawn by
`system_view_draw_planets` 0x22AD0 on the system screen → the palette `STAR401#0` for **all** planets.

### R6. Transparency is a separate index and must not be confused with black

In the colony palette index **255** is blue `(0,0,255)`, but semantically it is transparency (in the
reference screenshots the background shows through there). For planets the background is index **0**
(black). In the PNGs both are left as they are, but when comparing against a reference they must be
excluded from the match count, otherwise the metric lies.

### R7. The "smoothness" metric is a last resort, and only with a coverage check

`palettes.score_palette` (the average color jump between neighboring pixels) is useful when the code
gives no answer, but it has a trap: **an all-zero palette makes the image "perfectly smooth"** and wins.
That is how the "black planets" appeared.

Rule: before scoring, discard palettes that do not define a color for every used index
(`palettes.covers` + `palettes.image_indices`), and never treat the metric as proof — only as a hint.

Verified: before the fix the metric chose `STAR800#0(p0)`/`STAR600#0(p0)` for exactly 23 packs, and
those were exactly the 23 marked `B`; after the fix not a single pack is "by metric".

### R8. The result is verified on three levels, and the status is written into the folder name

1. **Code** — the screen's `read_picture_header` is found and `pal_off`/duplicates are decoded;
2. **Numbers** — smoothness metric, index coverage, pixel-by-pixel/histogram comparison against the
   reference (example: colony `STAR703#10` — 95.9 % of pixels color-exact, transparent ones excluded);
3. **Eyes** — comparison with the game, and its outcome is encoded as a mark in the folder name:
   `_G`/`_Good`/`_better` — perfect, no mark — acceptable (`A`), `_U` — unknown, `_B` — bad.

The status in `packs.json` is derived from the folder name, not a separately entered field. Current
state: **all 170 packs (171 folders) are marked `G`**, no other statuses exist; the `A`/`U`/`B`
gradation stays in the parser in case of new findings.

### R9. Metadata is always rebuilt from the names, and the index is synchronized

After any manual renaming of folders:

```
py Tools\sc3_formats\pack_names.py     # packs.json: status from the folder name
py Tools\sc3_formats\sync_index.py     # index.jsonl: repair the folder field
```

`sync_index.py` locates every PNG by file name, so it survives any renaming (in practice: 795 + 15 872
+ 11 776 corrected lines over three passes).

### R10. The palette is screen state: it is changed by loading a picture, not by drawing

`palette_lut` (768 bytes) lives **between screens** and changes only where a picture is read:

| Function | What it does to the palette |
|---|---|
| `read_picture_header` 0x63B80 | reads `{u16 pal_off, u16 pal_len}` and places the colors **at address `pal_off`** in `palette_lut`; sets the "palette changed" flag `DAT_000dc0e0 = 1` |
| `get_cached_picture` 0x6E540 | on a cache hit **restores** the record's palette into `palette_lut` (the cache entry has its own `pal_off`/`pal_len`) and also sets the flag |
| `load_sprite` 0x64160 | calls `read_picture_header` before decompressing — "loading a sprite" can change the palette too |
| `draw_sprite` / `draw_sprite_at` | do **not** touch the palette |
| `set_palette` 0x62DE0 | `set_palette_range(lut, 0, 0xFF)` — hands the LUT to the DAC (called from `draw_end`) |

Consequences: (1) records **without** a palette (no `0xFF00` flag) do not change colors — the planet
frames `STAR401–500` are drawn with the palette of the system screen `STAR401#0`; (2) if any of the
drawn records carries a palette, **the drawing order affects the colors**; (3) a screen that does not
call `read_picture_header` inherits the palette of the previous screen.

It was on (2) that the `Tools\game_sim` prototype broke (it applied the palette on every draw, and the
menu panel recolored the planets). The verified binding of palettes to reference screenshots is the
table in R2 above.

## Checklist for a new screen or pack

1. Find the screen: `*_open`/`*_redraw`/`*_draw_*` in the decompilation, and the `read_picture_header`
   calls it makes.
2. Decode the id: `file = id >> 16`, `record = id & 0xFFFF`; check that this record really carries a
   palette (`u16 pal_off/pal_len` at the start of the record).
3. Look at which other packs are loaded nearby (`load_sprite`, `get_cached_picture`) — they receive the
   same palette.
4. Record the "pack → palette" pair in `export_all.MAP` (or `SCREEN_BASE` if the palette is partial).
5. Export (`reexport_packs.py`), compare with the game, mark the folder (`_G`/`_U`/`_B`/no mark).
6. Rebuild `packs.json` and `index.jsonl` (R9), update the palette notes and this table.

## What is out of guarantee

- **The planet palette of the orbit screen** (`plasma_map_build_palette` 0x1E6E0) — computed exactly
  (`Tools\sc3_formats\planet_palettes.py`, planet table `SC3_analysis\data\planets.bin`) but not applied
  to the PNG export: the orbit draws a procedural "plasma", not frames from `STAR4xx`.
- **The service text colors** of the dialog (indices 252–255) are set by code
  (`dialog_palette_restore` 0x56380), not by a picture — in the PNGs they are filled in as constants.
- **Q animations and cutscenes** (`STAR###.Q`, the Legend Q format) — the container is decoded, the key
  frames are extracted and **composed over the race portrait** (`q_frames\composed\`, 489 files); it was
  visually confirmed that these are the correct heads without banding; the decoder `q_frame_decode`
  0x75E60 is executed by the Ghidra emulator (`SC3_analysis\ghidra_scripts\DecodeQ.java`). Not done:
  **delta frames** (`op 11`, mouth/eye animation) — that needs the sub-area rectangle from the header of
  chunks `op 3/4`; and the exact semantics of the "copy/fill" command (right now its cells are taken
  from the portrait by mask). Audio is a separate matter.
- Records not yet extracted: `STAR000` 1, `STAR120` 6, `STAR400` 1, `STAR600` 2 (palette-bearing),
  `STAR700` 1.

## Tools

```
Tools\sc3_formats\
  lzhuff.py             LZ+Huffman: BitReader, canonical Huffman, decompress()
  pic.py                .PIC index, decode_record, compose_palette (pal_off), write_png
  palettes.py           palette catalog, score_palette, covers/image_indices (metric protection)
  export_all.py         MAP (pack → palette), record_palette, SCREEN_BASE, embedded_palette
  reexport_packs.py     re-export specific packs + patch index.jsonl
  pack_names.py         packs.json from folder names (G/A/U/B/M)
  sync_index.py         repair folder in index.jsonl after renames
  planet_palettes.py    planet palette from the code (--info, --pack/--group)
  planet_palette_probe.py  palette fitting by metric with a report
  planet_map.py         "pack → planet → system" map (--status, --csv)
  q_movie.py            Legend Q container: inventory, chunks, race → STAR###.Q clip map
  q_frames_report.py    summary of the extracted q_frames (race, clips, sizes)
SC3_analysis\
  data\planets.bin, data\systems.bin, data\obj2_A0000.bin   table dumps
  ghidra_scripts\DumpPlanets.java, DumpSystems.java         scripts that produced them
```
