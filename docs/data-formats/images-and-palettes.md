# Images and Palettes

Result of reverse engineering the Star Control 3 graphics pipeline: the `*.PIC` container format, its decompressor, the palette rules per screen, and the inventory of extracted assets with their per-pack palette status. Everything described here is reproducible locally from the reader's own copy of the game with the tools in `Tools\sc3_formats\`; the decoded PNG images and WAV files themselves are **not** published in this repository, so the tables below document *what can be regenerated* rather than shipped artefacts. Evidence markers: `[V]` — verified (code/data/game), `[G]` — inferred, `[U]` — not confirmed visually.

## The `.PIC` container format [V]

Source: decompilation of `open_picture_pack` 0x639B0 and `read_picture_header` 0x63B80, checked against all 170 `sc3_data\STAR*.PIC` files.

```
u16 count
count * record[0x14]:
    +0  u32 offset
    +4  u32 length            (off[k+1] == off[k] + len[k] — holds for every pack)
    +8  u16 flag              (0xFF00 — the record starts with a palette header)
    +10 u16 ?      +12 u16 ?  +18 u16 ?
    +14 u16 width
    +16 u16 height
```

Record payloads come in three shapes:

1. **with a palette header**: `{u16 pal_off, u16 pal_len, palette[pal_len]}` (6 bits per component), followed by the compressed stream. The palette is **partial**: `pal_off` is the offset inside the 768-byte LUT, and only the range `pal_off .. pal_off+pal_len` is overwritten. All other indices are left over from the **previously** loaded palette (implemented in `pic.compose_palette()`, see the section on side findings below);
2. **without a header**: the compressed stream starts immediately (most sprites);
3. **without pixels**: `w = h = 0` — a palette-only record (for example `STAR600.PIC` rec0 with `pal_len=480`, rec1 with `pal_len=768` — these two supply the base palette of the planet surface).

Uncompressed records exist too: `length == width*height` (1 935 of them in total, mostly small 1×1…20×5 icons).

## Decompression: LZ + canonical Huffman [V]

Reconstructed from the functions and **cross-checked with the disassembler** (capstone over VA→file, not over pseudocode): `lz_huff_decompress_chunked` 0x7D1E4 (driver in 0x1000-byte chunks), `FUN_00088D80` (LZ loop), `FUN_0008EB40` (literal/length), `FUN_0008EBF4` (distance), `FUN_0008E920` (code lengths), `FUN_0008EA08` (c_len), `FUN_0008F630` (canonical table), `FUN_000889D8/0x88910` (MSB-first bit stream, 32-bit window).

Block format (structure as in LHA `-lh5-`):

| Field | How it is read |
|-------|----------------|
| `numcodes` | u16 — how many tokens before the trees are rebuilt |
| `pt_len` | 19 lengths of 5 bits each; value 7 is extended with ones (bits are read by **peeking**, `v-3` bits are consumed); after the 3rd length — `u2 skip` (that many lengths stay zero) |
| `c_len` | `u9 n`; if 0 — a constant (`u9`); otherwise n symbols through the pt table: symbol 0 → 1 zero, 1 → `u4+3` zeros, 2 → `u9+0x14` zeros, any other symbol → length = `symbol-2` |
| `dist` | `u4 n`; if 0 — a constant; otherwise n lengths of 4 bits |

Token: `symbol c`: **`c <= 0xFF` is a literal**; otherwise `length = c-0xFD`, then a distance symbol follows: `0 → 0`, otherwise `(1 << (s-1)) + read(s-1)`; `back = value+1`, and the bytes are copied out of a 4-KB ring.

Two bugs found during the cross-check (both fixed and verified):

- the literal test must be `c <= 0xFF` (the first implementation had `< 0xFF`) — with `<` the stream fell apart and the pictures came out as garbage;
- code-length extension is read by **peeking** bits: `peek(3)`, and on `7` count ones up to the first zero, consuming `v-3` bits.

Implementation: `Tools\sc3_formats\lzhuff.py`. The self-check metric is "connectivity" (the share of horizontally adjacent pixels with the same index): real pictures score 60–90 %, garbage scores 5–30 %.

## Where the palettes come from [V]

Palettes inside the packs exist **only for full-screen pictures** (the palette header). Sprites are drawn with the "current" screen palette, which the loaded picture installs. Per the code of `read_picture_header(id)`, where `id = (file<<16) | record`:

| Screen | Function | id → palette source | Sprite pack | Verdict |
|--------|----------|---------------------|-------------|---------|
| Menu | `ui_main_menu_draw` 0x30910 / `main_menu_loop` 0x30A10 | `2` → `STAR000` rec2 (`#1`≡`#2`) | `STAR000` rec 1–5 (built-in), icons 6–139 | **menu icons use `STAR000#3`** `[G]`, chosen in `reviewed_menu` |
| Battle (2D and ISO) | `melee_battle_background_setup` 0x3DFA0 (loads no palette of its own — it inherits) | `STAR000#3` | `STAR001–029`, `STAR100–129` | `[G]` (via `STAR010_Kohra_G`; afterwards every ship became G) |
| Galaxy map | `galaxy_map_open` 0x1F940 | `0xDC0000` → `STAR220` rec0 | `STAR220` | `[G]` (perfect) |
| System screen | `system_view_open` 0x211C0 | `0x1910000` → `STAR401` rec0 | `STAR400`, **`STAR401–500`** (planet rotation frames) | `[G]` (planets — after the fix described below) |
| Orbit / relics | — | `STAR600#0(p0)` | `STAR200` (relics/artifacts) | `[G]` (perfect) |
| Planet surface (orbit) | `plasma_map_build_palette` 0x1E6E0 | `0x2580001` + `0x2580000` → `STAR600` + gradient | `STAR600` rec2/3 | `[G]` (perfect) |
| Colony / build screen | `colony_view_open` 0x18FE0 | `(planet % 0x15) + 0x2CB0015` → `STAR715` rec `21+planet%21` | `STAR700–703`, `STAR720` | `[G]` (code plus two reference captures, see the colony section) |
| Dialogs | `dialog_redraw` 0x56890 / `dialog_draw_portrait` 0x568F0 / `dialog_palette_restore` 0x56380 | `0x3200000` → `STAR800` rec0 (0–47) + the portrait's own palette (48–247) + 4 service text colours (252–255) | `STAR800` | `[G]` after the `pal_off` fix (see below) |
| Tutorial / misc | — | palettes built into the records | `STAR210` | `[G]` |

The palettes of `STAR000.PIC` form two nearly identical groups: `#1`≡`#2` (0 bytes of difference) and `#3`≈`#4`≈`#5` (0–3 bytes); in game the `#3` group turned out to be the correct one.

## The planetary palette [V — reconstructed exactly]

`plasma_map_build_palette` 0x1E6E0 (read in full):

1. `read_picture_header(0x2580001)` → `STAR600` rec1: a **full** palette (768 bytes) into `palette_lut`;
2. a **snapshot** of that palette is copied into the local buffer `uStack_318` (0xC0 dwords);
3. `read_picture_header(0x2580000)` → `STAR600` rec0: **partial** (`pal_len=480`) — it overwrites indices 0–159 (the tail is not zeroed);
4. indices **192–223** are filled with a gradient derived from the **snapshot** (that is, from rec1, not from the resulting base!): `lut[192+k] = snapshot[3·((iVar8·255)/span − iVar10/span)]`, where `iVar8 = tmax − tmin_min`, `span = tmax_max − tmin_min`, `iVar10 += (tmax − tmin)·8` per step, `k = 0…31`;
5. indices **176–181** are hard-wired to markers: `(0,63,0)`, `(0,16,0)`, `(63,63,0)`, `(16,16,0)`, `(63,0,0)`, `(16,0,0)` (6 bits).

### The planet table from the image — everything needed is already static [V]

The key to an exact computation is the planet table inside the `SC3.EXE` data: `0xB5A90`, **1028 records of 0x2C bytes** (`planet_get` 0x2B5E0 checks `index < 0x405`). Fields:

| Offset | Type | Meaning |
|--------|------|---------|
| +0x00 | u32 | flags (bit 0x800000 — "inhabited"/starting planet) |
| **+0x04** | u32 | **picture-id = (pack << 16) \| first frame**; rotation frames are `+0…+31` |
| +0x0C | i32 | mass/size (maximum 35320) |
| **+0x10** | i32 | temperature **min** |
| **+0x14** | i32 | temperature **max** |
| +0x18 | u32 | surface generator seed |

The global bounds computed by `planet_compute_bounds` 0x2B530 are in fact `max(+0x0C) = 35320`, `min(+0x10) = 0`, `max(+0x14) = 254` — exactly as in the code, which confirms the dump.

The dump is taken from an existing Ghidra project: `SC3_analysis\ghidra_scripts\DumpPlanets.java` (`analyzeHeadless ... -process "SC3.EXE" -noanalysis -postScript DumpPlanets.java`) → `SC3_analysis\data\planets.bin`. The palette computation lives in `Tools\sc3_formats\planet_palettes.py`.

What this means: **each `STAR4xx` pack serves up to 16 planets** (512 records = 16 groups of 32 rotation frames), and every planet has its own temperature, hence its own gradient. So "the palette of a pack" does not exist as such — the palette belongs to the **planet** (`planet_palettes.py --info` prints the map "pack → groups → planet → temperatures").

### Where those sprites are drawn [V]

Planet records contain **no palettes at all** (verified: out of 51 504 records in the `STAR400–500` packs only `STAR401` rec0 carries a palette header), and `load_sprite` 0x64160 always calls `read_picture_header(id)` — for records without a palette that changes nothing. Frames are loaded only by `system_view_load_planet_frames` 0x21130 (callers: `system_view_draw_planets` 0x22AD0 and `system_view_close` 0x21290), while the system screen palette is installed by `system_view_open` 0x211C0 → `read_picture_header(0x1910000)` = `STAR401.PIC#0`.

Conclusion: **in the system view all planets are drawn with the `STAR401#0` palette**, and our export with that palette matches the game. The planetary palette above is needed by the orbit screen (which draws the procedural "plasma", not these frames).

### Why the planets were black and how it was fixed [V]

The "black planets" turned out to be an **exporter bug, not original artwork** (correctly pointed out: the game had no black planets). The planet packs were missing from the `MAP` table, so their palette was chosen by the "smoothness" metric (`palettes.score_palette`). That metric is easy to fool: an all-zero palette makes every pair of neighbouring pixels black, the picture becomes "perfectly smooth", and such a palette wins.

Correlation check against the author's annotation matched one hundred percent:

| Annotation status | Number of packs | Palette the metric picked |
|-------------------|-----------------|---------------------------|
| `G` | 9 | `STAR210.PIC#4` — byte-for-byte identical to `STAR401.PIC#0` (the system palette) |
| `A` | 55 | `STAR210.PIC#4` |
| `U` | 13 | `STAR210.PIC#4` |
| `B` | 23 | `STAR800.PIC#0(p0)` (20 packs) and `STAR600.PIC#0(p0)` (3) — palettes that define only indices 0–47 / 0–79, everything else black |

So the "black" planets are exactly those packs that received a nearly empty palette; the "pleasant" ones (`G`/`A`) are those where the metric happened to pick the correct system palette.

Fixed with two changes:

1. all 100 `STAR401–500` packs were added to `MAP` → `STAR401.PIC#0` (the system screen palette, proven by the code above);
2. `covers()` / `image_indices()` were added to `palettes.py`, and `export_all.pick_palette` now rejects palettes that do not define a colour for every index in use.

**51 503 records** were re-exported (all planet packs plus `STAR400`): their `index.jsonl` entries now say `STAR401.PIC#0`.

**The result was verified in the game:** all 23 packs previously tagged `_B` look correct and were renamed to `_G`. The `G/A/U` statuses of the remaining packs did not change — their palette is the same (`STAR210#4` ≡ `STAR401#0`) and the pictures are unchanged.

### Locating a planet in the game: pack → planet → system [V]

To check a pack in the game you need to know the system, and that is also computed statically: `Tools\sc3_formats\planet_map.py` (data from `planets.bin` plus the `systems.bin` dump and the string pool `obj2_A0000.bin`, script `ghidra_scripts\DumpSystems.java`).

A planet's in-game caption comes from `planet_format_name` 0x2B750: `"%s %d%c"` = system name, ordinal number of the visible planet (hidden planets with flag `0x80` are not counted) and a letter.

```
py Tools\sc3_formats\planet_map.py                 # the whole map (1028 planets)
py Tools\sc3_formats\planet_map.py --status G      # only confirmed packs
py Tools\sc3_formats\planet_map.py --csv map.csv
```

The result is stored in `Tools\sc3_formats\planet_map.csv`. Examples (these are exactly the ones used to check the former `B` packs, now `G`):

| Pack | Where to look in the game |
|------|---------------------------|
| `STAR414` | Alioth, planet #4 |
| `STAR419` | Besta #2 (or Chloris #1) |
| `STAR423` | Anshar #5 (Enlil #2) |
| `STAR424` | Eumenides #5 (Lapita #1) |
| `STAR427` | Goshen #7 |
| `STAR428` | Hanuman #2 (Helios #4) |
| `STAR430` | Adapa #8 (Alkes #5) |
| `STAR433` | Alkes #2 (Ashur #3) |

## The colony palette (`STAR700–703`, `STAR720`, `STAR715`) — [V] + [G]

The question "which palette does the colony screen use" is settled by the code, without guesswork.

`colony_view_open` 0x18FE0, final lines:

```c
colony_load_facility_icons();
read_picture_header((int)DAT_000b4852 % 0x15 + 0x2cb0015);   /* 0x2cb = 715, rec 21+planet%21 */
FUN_00015040(0xff,0xff);                                     /* brightness tables in RAM only */
colony_view_redraw();
```

while `colony_view_redraw` 0x18950 draws the background as
`get_cached_picture((int)DAT_000b4852 % 0x15 + 0x2cb0000, 1)`, i.e. **`STAR715` rec `planet % 21`**.

Two conclusions follow:

1. **the colony screen palette is `STAR715`, record `21 + planet%21`** (records 21–41);
2. `FUN_00015040` is not a palette: it builds three brightness tables `DAT_000e0680/0780/0880` (`(param_1·((r+g+b)/3 >> 2) + param_2·(10−param_1))/10 + 0x10`) used to highlight and shade the frames around sliders (`FUN_00015170`/`FUN_00015210` in `colony_view_redraw`).

### Why `STAR715` is built "twice"

The pack contains 21 landscapes of 640×480 **twice**: records **0–20** are a plain LZHuff stream with no palette, records **21–41** are the very same pixels but with a palette header `{pal_off=0, pal_len=768}` (verified: bit-for-bit identical 307 200-byte arrays for all 21 pairs; only the palettes differ). So the `remark.txt` note "rec 21–41 look pleasant, rec 0–20 look odd" is about exactly the same pictures, where the first group simply has the palette embedded. Pairs: `i ↔ i+21`.

All 21 palettes differ only in indices **181** and **208–254** (sky/clouds and one marker). The sprites of `STAR700–703` and `STAR720` **never use those indices at all** (verified across all 368 records), so which record you pick does not affect colour — the exporter takes `#21`.

### Verification against reference captures

| Our render | Reference capture | Match |
|------------|-------------------|-------|
| `STAR703_010.png` (98×85) | `STAR703_010_croped.png` | **95.9 %** of pixels colour-for-colour (excluding transparent); the differences are only the screenshot's anti-aliased pixels |
| `STAR701_000.png` (82×70) | `col701_pl00_composed.png` | the histogram matches colour-for-colour across all 64 colours; per-pixel it is lower (68 %) because the crop was not aligned precisely |

Comparison images (ours on the left, the reference on the right, ×3): `Tools\sc3_formats\out_compare\`. **Visual confirmation was obtained**: `cmp_STAR701_000.png` and `cmp_STAR703_010.png` were compared side by side and the colony palette was confirmed correct. This is the first case where the palette of the `STAR700–703/720` packs was confirmed by eye rather than only by a metric.

Additional finding: **index 255 in the palette is blue `(0,0,255)`, but it means transparency** — in the reference captures that spot is a white background. In the old export this index produced the "black-blue" pictures.

Before the fix the same sprites with the `STAR600`/`STAR000#3` palette gave dark blue colours (`(0,199,251)`); afterwards they give warm olive-sand (`(190,154,69)`, `(130,109,52)`, `(117,142,81)`).

### Side finding: `pal_off` in `STAR800` (race faces) [V]

The same investigation uncovered a long-standing exporter bug that "spoiled" the race faces.

Record format: the palette is placed at address `pal_off`, not at zero. In `STAR800`:

| Record | What it is | Palette |
|--------|------------|---------|
| rec 0 | dialog background 640×480 | `pal_off=0, pal_len=144` → indices **0–47** |
| rec 1, 22 | full screens 640×480 | `pal_off=0, pal_len=768` (full) |
| rec 2–53 | portraits 430×320 | `pal_off=144, pal_len=600` → indices **48–247** |

In the game: `dialog_redraw` 0x56890 loads the background `0x3200000` (rec 0) → palette 0–47, then `dialog_draw_portrait` 0x568F0 calls `read_picture_header(id)` for the portrait → 48–247 are overwritten, and `dialog_palette_restore` 0x56380 adds 4 service text colours at 252–255.

The old export placed the portrait's 600 palette bytes **at offset 0**, shifting the whole palette by 48 indices — hence the "spoiled faces" while rec 0/1/22 looked right (they have `pal_off=0`).

Check with the smoothness metric (`palettes.neighbor_cost`, lower = more natural):

| rec | before (shifted) | after (respecting `pal_off`) |
|-----|------------------|-----------------------------|
| 2 | 74.8 | **10.6** |
| 10 | 78.7 | **24.4** |
| 30 | 64.6 | **13.9** |
| 40 | 104.5 | **22.3** |
| 50 | 124.1 | **22.4** |
| 22 | 13.8 | 13.8 (unchanged — the palette is full) |

A 3–6× improvement, and the only unchanged record is exactly the one already marked "good". The `STAR800` palettes were re-exported; after checking, the folder was renamed to `STAR800_Mixed_Race_faces_G` — **the race faces are confirmed visually**.

Partial palettes exist in only two packs in the game: `STAR600` (the planet) and `STAR800` (the faces) — in the other 168 packs the palettes are full.

## Pack inventory and palette status

`sc3_assets\packs.json` — 171 folders with `pack`, `name`, `palette_status`, `note`. The status comes from the **folder name**, which is annotated by hand. The scale (definitions used by the project):

| Status | Tag in the folder name | Meaning |
|--------|------------------------|---------|
| `[G]` | `_G`, `_Good`, `_better`, `_Best` | palette is ideal (checked against the game) — **currently every one of the 171 folders** |
| **A** | *no tag* | acceptable, most likely good, natural colours — never checked against the game (the parser supports it, currently unused) |
| `[U]` | `_U` | unknown: the palette looks mostly pleasant but was not verified (supported, currently unused) |
| **B** | `_B`, `_Bad` | bad: the silhouette is visible but the palette is wrong, part of the pixels are black/black-blue (supported, currently unused) |
| **M** | `Mixed`, `Combined` | the pack contains both good and bad records (supported, currently unused) |

Name parsing lives in `Tools\sc3_formats\pack_names.py` (the token is searched from the end, so `_G_better` also works). **Current annotation total: G = 171 folders (170 packs) — every folder has status `G`, no other statuses remain.**

How it got there (annotation chronology):

- all 23 packs tagged `_B` were "black" because of the exporter bug (the metric picked a nearly empty palette); after the fix they were re-checked in the game and renamed to `_G` — see the "black planets" section above;
- folders that had no tag (`A`, "acceptable but unverified") and folders tagged `_U` (55 + 13 planet packs) were also moved to `_G`: their palette is the same proven one (`STAR401.PIC#0`, ≡ `STAR210#4`), so their rendering cannot differ from the confirmed packs;
- no folder is left with `B` or `M`.

What the 170 packs cover: the menu, 27 2D ships and 27 isometric ones (`STAR007`/`STAR107` are absent from the data), explosions, battle planets, relics, tutorial, toolbar, planet side, panels, colony, landscape, mini-icons, race faces and all 100 planet packs `STAR401–500`.

Every planet pack is exported with the proven system palette `STAR401.PIC#0`; not a single pack is left on a "metric guess". The rules used to achieve this are recorded as a milestone in [rendering-rules.md](rendering-rules.md).

Key pack names (the author's annotation): `STAR000_Menu_Good_All`, `STAR001_Planets_BottomsTexture_G_better`, `STAR002_Chmmr_G`…`STAR029_Harolds_G` (2D ships), `STAR100_Explosion_battle_G`, `STAR101_Planets_FrontTexture_G_Better`, `STAR102–129_*ISO_G` (the same ships in isometric view), `STAR200_Relics_Artifacts_G`, `STAR210_Tutorial_G`, `STAR220_ToolBarRight_G`, `STAR400_PlanetSide_G`, `STAR401–500` (planets), `STAR600_Panels_G`/`STAR600_SpacePanel_G`, `STAR700–703_ColonyBuildings_TypeA–D_Good`, `STAR715_LandScape_Mixed_G`, `STAR720_Building_MiniIcons_G`, `STAR800_Mixed_Race_faces_G`. **ISO = isometric view.**

## Tooling and reproduction

```
Tools\sc3_formats\
  lzhuff.py        LZ+Huffman decoder (BitReader, canonical Huffman, decompress())
  pic.py           .PIC indexing, record-variant selection, compose_palette (pal_off), PNG output
  palettes.py      palette catalogue (full/partial), smoothness metric, planet_palette()
  export_all.py    bulk pack export (MAP: pack -> palette, record_palette) + index.jsonl
  reexport_packs.py  re-export individual packs into an existing tree + patch index.jsonl
  pack_names.py    rebuild packs.json from the actual folder names (status taken from the name)
  sync_index.py    repair the folder field in index.jsonl after manual folder renames
  planet_palettes.py  planetary palette from the code + planet table (--info / --pack/--group)
  planet_palette_probe.py  which palette describes a pack best (smoothness metric)
  planet_map.py    "pack -> planet -> system" map (--status G/A/U, --csv)
  q_movie.py       Legend Q container: inventory, chunks, clip map, sound
  q_frames_report.py  frame summary from q_frames (race, clips, sizes)
SC3_analysis\
  data\planets.bin             planet table dump (1028×0x2C) from Ghidra
  data\systems.bin             system table dump (132×0x1A)
  data\obj1_code.bin           .object1 code dump (0x10000..0x91934) for capstone
  data\obj2_full.bin           .object2 data dump (0xA0000..0x11DAAF)
  ghidra_scripts\DumpPlanets.java, DumpSystems.java, DumpCode.java, DumpData.java  table dumps
  ghidra_scripts\DecodeQ.java  Legend Q frame decoder (emulation of q_frame_decode)
q_frames\                      519 frames (.png) + masks (.mask) + index.csv
q_frames\composed\             489 frames composited over the race portrait
sc3_assets\
  png\<PACK_with_name>\*.png   60 271 PNG (171 folders)
  index.jsonl                  60 271 lines: pack, folder, rec, w, h, file, palette
  packs.json                   171 folders: name, palette status, note
```

Commands:

```
py Tools\sc3_formats\pic.py list STAR101.PIC
py Tools\sc3_formats\pic.py dump STAR101.PIC OUTDIR --max 50 --palette SC3MENU.BMP
py Tools\sc3_formats\export_all.py [--only PACK] [--resume]
py Tools\sc3_formats\reexport_packs.py STAR700 STAR701 STAR702 STAR703 STAR715 STAR720
py Tools\sc3_formats\pack_names.py     # after renaming folders by hand
py Tools\sc3_formats\sync_index.py     # after renaming — repair folder in the index
py Tools\sc3_formats\planet_palettes.py --info
py Tools\sc3_formats\planet_palette_probe.py --step 41 --out planet_probe.csv
py Tools\sc3_formats\planet_map.py --csv planet_map.csv
py Tools\sc3_formats\q_movie.py list            # inventory of all .Q + q_index.csv
py Tools\sc3_formats\q_movie.py clips           # clip map race -> STAR###.Q
py Tools\sc3_formats\q_frames_report.py --csv q_frames\index.csv
```

Decoding the Legend Q frames (a Ghidra emulator that executes the real `q_frame_decode`):

```
<Ghidra>\support\analyzeHeadless.bat <...>\ghidra_project Game -process "SC3.EXE" -noanalysis ^
    -scriptPath <...>\SC3_analysis\ghidra_scripts -postScript DecodeQ.java ^
    batch <...>\sc3_data\Q <...>\q_frames
```

Order of operations after manually renaming folders: `pack_names.py` (rebuilds `packs.json` from the new names) → `sync_index.py` (fixes the paths in `index.jsonl`; 795 + 15 872 + 11 776 lines were repaired this way across three passes).

Dumping the tables from the image (needed once; Ghidra has already analysed `SC3.EXE`):

```
set APPDATA=...\SC3_analysis\.ghidra_home\roaming
<Ghidra>\support\analyzeHeadless.bat <...>\ghidra_project Game ^
    -process "SC3.EXE" -noanalysis -scriptPath <...>\SC3_analysis\ghidra_scripts ^
    -postScript DumpPlanets.java        (or DumpSystems.java)
```

## Talking heads: the animation lives in `.Q`, not in `.PIC` [V]

The static faces are in `STAR800` (portraits 430×320, see the `pal_off` section), while **all animation** (mouth opening, blinking, nodding) consists of separate short **Q clips** that the game overlays on the portrait. It is neither SMK nor separate `.PIC` records.

How the code proves it:

- `build_asset_path` 0x66E20 builds the name `%s%03d.%s` (base "STAR"), with the extension taken from table `0xDC2E4` → strings at `0xAC1E4`: `[0]=PIC [1]=RGN [2]=FNT [3]=VOC` **`[4]=Q`** `[5]=SAV`;
- `dialog_clip_open` 0x57ED0 → `build_asset_path(4, id)` + `q_movie_open` 0x60450;
- the id comes from the clip-table record at `0xDA1BC` (557 records of 10 bytes): `+0 race, +1 u16 from, +3 u16 to, +5 variant, +6 u16 asset-id, +8 u16 weight`; in code this appears as `*(ushort *)(&DAT_000da1c2 + i*10)`;
- clip selection is `dialog_clip_find` 0x57D80 (race + dialog node + variant + weight), playback is `dialog_clip_frame` 0x57F70 (`q_movie_render_frame` 0x60740 under `draw_begin/end`).

Inventory (all 519 files `sc3_data\Q\STAR*.Q`, `Tools\sc3_formats\q_movie.py list`):

| Item | Value |
|------|-------|
| Heads | **495 files**, blocks 107×80 → frame **428×320** |
| Movies | 24 files: 11 at 160×120 (640×480), 11 at 160×80 (640×320), 2 others |
| Frames per clip | 3 to 316 (median 28), 17 403 in total |
| Container parse | matched byte-for-byte in **519 of 519** files |

Container: a 26-byte header (magic `0x6839`, width/height **in 4×4 blocks**, frame count, fps), then a stream of chunks `{u16 op; u16 len_lo; u16 len_hi}` (length = `len_hi<<16|len_lo`). Opcodes: `1` — 768-byte palette (exactly one per file), `5` — pattern table (256 bytes = 128 16-bit patterns, loaded into `0x102218`), `9` — the first full frame, `11` — delta frames (15 182 of them), `0`+`10` — pairs of sound blocks (inside movies, as RIFF/WAVE), `2`, `8`, `0xFFFF` — end.

### Frame format [V — verified against a portrait]

A frame is a grid of **4×4 blocks** (`w × h` blocks = 428×320 or 640×480 pixels). The ordinary cell command is 3 bytes: `A` (colour 0), `B` (colour 1), `P` (pattern index). A pixel is `A` if the pattern bit is clear, otherwise `B`. Pattern `P` is taken from table `0x102218` as 16 bits: the **high** byte holds rows 0–1, the **low** byte holds rows 2–3; inside a byte `0x102218` yields the row with bit 7 = leftmost pixel, while the second row of the pair uses bit 3 = leftmost pixel (both mask tables were checked: 256/256 values agreed with this rule). Other variants: `B == A` — fill the whole cell with one colour (2 bytes); flag `0x800000` — patterns are given as raw bytes, without the table. A byte ≥ `0xF8` is an RLE command (8 variants), including "skip N cells" and "copy N cells from already drawn ones" (cell addresses come from table `0x102318`, built by `q_cell_table_build` 0x602A0: `table[i] = base + (i/w)·0xa00 + (i%w)·4`).

**The decoder was built and verified.** Instead of hand-porting 2 846 bytes of optimised assembly (8 RLE variants plus jump tables patched on the fly), a Ghidra emulator is used: the script `SC3_analysis\ghidra_scripts\DecodeQ.java` prepares memory the way the game does (patterns, cell table, header at `0x114f48`, counters `0x114f18/0x114f1c`, frame buffer) and **executes the real `FUN_00075e60`**. Verification: the keyframe of clip `STAR629.Q` (the Syreen race) matched portrait `STAR800_025.png` with a correlation of **0.986** — so the decoding is correct.

What has been exported so far: keyframes of every clip into `q_frames\<file>.png` (495 heads at 428×320 plus 24 movie frames). Delta frames (`op 11`) are not decoded yet: they are not parsed directly but through the `q_movie_render_frame` dispatcher (accumulation into buffer `DAT_000dbc84` plus a separate commit command), which has not been reproduced in the emulation yet — that is the next step, after which full animations (mouth/eyes) become available as PNG/GIF sequences. Symptom: a 16 355-byte delta chunk "consumes" 285 707 bytes of source, so it is not a standalone frame but an update of a sub-rectangle.

### What was wrong with the frames and how it was fixed [V]

The first export produced only half of each correct frame: **every 4 rows out of 8 were black** ("interlacing"), and the game has nothing like it. Emulation showed the cause:

- a clip frame is not a standalone picture but a **delta over the race portrait**: the game draws the portrait from `STAR800` first, and the `.Q` frame only sets the cells where something changes;
- roughly **half the cells (4 273 of 8 560)** are set not by pixel commands but by a "copy/fill" command (the `0xF9`/`0xF8` family, handler 0x75FD0: `count` cells of 4 rows each); our emulation does not reproduce its source, so those cells came out as zeros;
- precisely those cells are the **odd rows** of the frame — hence the stripes.

Check against reference captures: `q_frames_Experiense\Harika_original.png` (a crop from the game) turned out to be byte-for-byte **portrait `STAR800` rec 17** (correlation **1.000**); our frame before the fix matched it at 0.922, after compositing over the portrait at **0.978**, and the stripes disappeared completely.

That is why a mandatory compositing step exists — `Tools\sc3_formats\q_compose.py`:

1. the race portrait is looked up in table `0xDA048` (53 records × 7 bytes) → `STAR800` record;
2. the decoder (`DecodeQ.java`) writes `<frame>.mask` alongside the frame — a mask of the cells that the "copy/fill" command set;
3. the portrait is substituted into those cells (and into every zero pixel).

The result is `q_frames\composed\<STAR###.png>`: a complete face without stripes; cells that were set explicitly still come from the clip.

What is still open: the exact semantics of the "copy/fill" command (which source it reads in the game) and the `op 11` delta frames — without them the mouth/eye animation cannot be assembled yet.

### Verification against talking-head frames [V]

Additional reference captures `q_frames_Experiense\Harika_talk1.png` and `Harika_talk2.png` (430×320, indexed; the palette **matches `STAR800` rec 18 completely** — all 256 entries) produced three important facts:

1. **the portrait for a dialog is selected by a key, not as "the race's first"**: race 8 has key 2 (`STAR800` rec 17) and key 4 (rec 18); clip `STAR158` is tagged with node 4 and the game shows **rec 18**. The rule "key taken from the clip's `from`/`to` fields" was added to `q_compose.py`.
2. The differences between the reference and portrait rec 18 are concentrated in row blocks ≈19–21, 27, 32–39 — exactly the eyes and the mouth, so the animation really does come from the clip deltas.
3. Metric over 4×4 blocks (lower = closer): the "raw" frame scores **121**, the composite over the portrait **21.5**, and the portrait itself 21.2. Structurally we now match the game; the remainder is the dithering difference in the cells set by the still-unparsed "copy/fill" command: in our frame they create stripes with a 4-px period (**100 %**), while in the game the figure is ~28 %, as in ordinary dithering. After compositing ours is also 21–28 % and there are no stripes.

**Visual confirmation (obtained):** the `q_frames\composed\` directory was reviewed — no stripes, high detail, varied frames, and the poses and behaviour of the muzzle match the game. This directory (rather than `q_frames\` with the "raw" decode) is the definitive talking-head export; the "raw" frames and masks are kept as working material for further analysis.

Export summary (`q_frames\index.csv`, `Tools\sc3_formats\q_frames_report.py`):

| Metric | Value |
|--------|-------|
| Frames | **519** (one per `.Q` file), 13.1 MB |
| Composited over the portrait | **489** in `q_frames\composed\` — this is the definitive head export |
| Unique images | 99 — clips of one race share the same neutral frame |
| Heads | 495 files at 428×320 |
| Movies | 24 files: 11× 640×480, 11× 640×320, one each 640×312 and 640×200 (no compositing needed — these are full frames) |
| Not bound to any clip | 6 files (`STAR206`, `434`, `443`, `466`, `496`, `646` — they do not appear in the clip table) |
| Races with clips | 25 (races 0, 1, 2, 4–10, 12–20, 22–28; races 3, 11, 21 have no clips) |

Cross-check against the race portraits (`STAR800`): the correlation of a clip's keyframe with the portrait of its own race is **0.986–0.992** on every race checked, so the frame decodes correctly.

### Clip → line → voice: how animation and dialogue are linked [V]

The whole chain was worked out (tools `Tools\sc3_formats\sc3str.py` and `dialog_map.py`, output `sc3_data\Q\clips_dialog.csv`, 557 rows):

| Link | Where it lives | What it gives |
|------|----------------|---------------|
| clip | clip table `0xDA1BC` (557 × 10 bytes) | race, **portrait key** (`+1`), **dialog node** (`+3`), variant (`+5`), `STAR###.Q` (`+6`), weight (`+8`) |
| dialog node | table `0xCC204`, 8 bytes per node | `+2` — text id, `+4` — transition (`0x8000` series = exit), `+6` — callback |
| text | `SC3STR.DAT` (6249 strings) | the line itself; unpacking in `sc3str.py` (Huffman + dictionary, CP866) |
| portrait | table `0xDA048` (53 × 7) | key → `STAR800` record |

Field clarification: in the clip table `+1` is the **portrait key** and `+3` is the **dialog node** (that is the order in which `dialog_clip_find(race, key, node, variant)` passes them). Worked example: `STAR158.Q` → race 8, key 4 → portrait `STAR800` rec 18, node 4 → text 7 ("The human mind is so direct. Although such behavior might be viewed as impolite…") — that is Harika's line, and it plays with portrait rec 18, which was confirmed visually.

Important observation: **the race number in the dialog tables does not match the number of the ship pack** (Harika is race 8, while its ship pack is `STAR020`). That is why race names in the tables are filled in only for verified numbers (8 — Harika); the rest are labelled "race N".

All 557 clips have text, and a portrait was found for 550 (7 clips reference keys that are absent from the portrait table). The clips use only **11 distinct nodes** — so the animations are tied to a small set of line "scenarios" (greeting, answer, question, etc.).

### Voice-over: `STAR001.VOC` [V]

The voice bank is `sc3_data\STAR001.VOC` (276 MB). Format (from the existing utility `Tools\vox_extractor2\sc3devoc.py` and from the game code): `u16 count`, then `count-1` × `u32 offset` (id = 1..count-1); at the offset — `u16 frame`, `u32 csize`, a 44-byte RIFF/WAVE header and then either raw samples (`frame == 0`) or ADPCM (`csize` bytes, decoder `sc3devoc.decompress`). Game side: `voice_dir_lookup(id)` returns the offset from the same table (`DAT_000dc118`), so **the voice id equals the bank record number**.

Bank inventory: **3 592 records** (id 1…3878), 3 442 of them compressed; after decompression — **729.7 MB** (22 050 Hz, mono, 8 bit). A full decompression with the original utility takes a long time; for selective extraction there is a wrapper `Tools\sc3_formats\voice_extract.py` (`list`, `get <id…>`, `all`) which extracts on demand, about 1 s per record, writing `sc3_assets\voice\STAR001.NNNN.wav`.

How the game picks a voice for a line: `dialog_voice_id(node, variant)` → the race hook (field `+0xD` in the race table `0xDB780`) → a slot table of the form `{u16 node, u16 voice-id}` (e.g. `dialog_slot02_voice`: table `0xDB980`, 23 records, plus the "no voice-over" list `0xDB974`), otherwise `choice_is_valid`. Such tables were found in the data (for example `0x0D44E4`, `0x0D451C`, `0x0D456C`, `0x0D45CC`) — **the "table → race slot" binding still has to be finished**, after which `clips_dialog.csv` will gain a voice-id column and a WAV reference.

### Related engines: Death Gate [V — verified]

Two open-source tools for **Death Gate** (Legend, 1995) — the previous generation of the same engine — were examined: [Risca/dgate_resource_manager](https://github.com/Risca/dgate_resource_manager) and [Risca/display_8bit_dgate_data](https://github.com/Risca/display_8bit_dgate_data) (both cloned into `refs\`).

The main result is **negative but important**: in Death Gate the `.Q` files (`DGATE000.Q`…) are ordinary **FLIC** movies played by the `flic` library (aseprite/flic), and honest `*.FLI` files sit next to them. So the `.Q` extension in Legend games was reused for different containers: in SC3 it is **its own format** (magic `0x6839`, block-based RLE), not FLIC/SMK. There is no SC3-Q codec in those repositories — the "Q = FLIC/Smacker" hypothesis can be closed for good.

What the comparison did confirm (and it matches the rules used here and in `rendering-rules.md`):

| Technique in Death Gate | How it looks in SC3 |
|-------------------------|---------------------|
| Palette is 768 bytes, values are 6-bit, conversion `(r<<2)\|(r>>4)` | `pic.palette_6bit` — the same formula |
| The palette sits **before** the picture; if a picture has none, the previously loaded one is used (the tool even hardcodes "picture 36") | the "screen palette is inherited" rule — see the palette table above and rule R3 |
| An overlay record carries a coordinate flag: `u16 x, u16 y` at the start of the data | our reading that the 8-byte chunk header of `op 3/4` is a rectangle {x, y, w, h} for deltas |
| Transparency = **XOR of indices** with the already drawn pixel (`FlagTransparent`, `index ^= dst`) | the Q cell: `(mask & (A^B)) ^ A` — the same dithering trick |
| Text resources are Huffman-compressed (`models\text.cpp`) | in SC3 `.PIC` it is LZ + canonical Huffman (`lzhuff.py`) |

Conclusion: the family relationship between the engines is supported by shared techniques, which backs the interpretation of the delta frames as updates of a rectangular sub-rectangle; but the SC3-Q decoder itself remains ours (disassembly plus emulation).

Clip map: `sc3_data\Q\clips.csv` (557 records: race, from, to, variant, file, whether the file exists — 489 of the 490 unique ids are present) and `sc3_data\Q\q_index.csv` (inventory of every file). Race portraits: table `0xDA048` (53 records × 7 bytes) gives `race → picture-id` in `STAR800` (for example race 13 — Syreen — records 24–27). The format is known outside this project as [Legend Entertainment Q](https://wiki.multimedia.cx/index.php?title=Legend_Entertainment_Q), with support in nihav (`nihav-game`).

## What remains open

The rendering rules behind the whole extracted set are recorded as a milestone in [rendering-rules.md](rendering-rules.md). The items below are what that milestone does not cover.

| Question | How to close it |
|----------|-----------------|
| Planetary palette on the orbit screen | dump the palette on the orbit screen: `BP 1E6E0` + `MEMDUMPBIN 11501c 300 pal.bin` — and compare against the `planet_palettes.py` computation |
| Planets `STAR401–409`, `STAR481–484` | look them up in the game with the `planet_map.py` map; the palette is already proven, only a visual check is missing |
| Q-animation frames: delta frames (`op 11`) | reproduce the `q_movie_render_frame` dispatcher in the emulation (accumulation into `DAT_000dbc84` plus the commit command) — then full mouth/eye animations become available; keyframes are already exported |
| Records still not exported | `STAR000` 1, `STAR120` 6, `STAR400` 1, `STAR600` 2 (palette-only), `STAR700` 1 |
