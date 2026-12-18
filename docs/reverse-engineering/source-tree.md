# Reconstructed Source Tree (`src_reconstructed`)

**Purpose.** We are building a model of SC3 that can be reproduced: formats + behaviour + a
verifiable Python implementation (`Tools\*`) + the specification
(`docs/data-formats/rendering-rules.md`, `docs/data-formats/audio.md`, `docs/subsystems/dialogs.md`,
`SC3_analysis\notes\*`). The `src_reconstructed` tree is the evidence base of that model: "this is
exactly where the game decides it this way". It **does not build into the game** (it is not a
bit-exact Watcom reconstruction) and it **does not replace** the notes: function bodies are verbatim
Ghidra decompiler output, but every function lies in its own file, with a signature, an address, our
comment and a prototype in a header.

Introduced in M2.5.

## How it came about

```
SC3_analysis\decomp\sc3_decompiled.c   (3.5 MB, 2894 functions)
        │  Tools\srcgen\gen_sources.py
        ▼
src_reconstructed\                     (1380 files, 4.2 MB)
```

The generator splits the monolith by headers `// <name> @ <address>  size=… callers=… callees=…`,
takes names/comments from `SC3_analysis\notes\names_*.csv`, takes the module from the prefix table
and from the `names_*.csv` file in which we recorded the name, and lays everything out:

| directory | what |
|---|---|
| `game\dialog\` | dialogs: node, answer list, head clip, voice (`names_diplomacy`, `names_qdialog`) |
| `game\qvideo\` | decoder for `.Q` frames and for the cutscenes (`names_qvideo`, `names_qdecode`) |
| `game\video\` | screen modes, pages, sprites, palettes, `.PIC` |
| `game\screens\` | screens: orbit, hyperspace, fleet setup, colony, widget buttons |
| `game\ui\` | interface, fonts, mouse/joystick, text |
| `game\melee\` | melee combat (isometric, grid, weapons, ships, fleet) |
| `game\world\` | galaxy map, systems, planets, dig sites, artifacts |
| `game\net\` | IPX, serial port, modem |
| `game\audio\` | music, effects, voice-over, ADPCM/RIFF bank |
| `game\core\` | event queue, startup, main loop, Watcom thunks |
| `game\saveload\` | saves and chunks |
| `game\misc\` | unnamed `FUN_*` in batches of 25 — not yet worked out |
| `lib\ail\` | Miles AIL 3.03 (sound and MIDI), including unnamed statics — **not published** |
| `lib\runtime\` | Watcom CRT 1994: printf, float emulation, malloc, locale — **not published** |
| `include\` | `sc3.h` → `sc3_types.h`, `sc3_globals.h`, one header per module with prototypes |
| `INDEX.md`, `INDEX_FULL.md` | table of contents and the full "address → name → file" list |

Publication scope: only `src_reconstructed\game\`, `src_reconstructed\include\` and the index files
are published; `lib\ail` (Miles AIL 3.03) and `lib\runtime` (Watcom CRT) are decompiled third-party
code and are not included.

Library boundaries are given by windows backed by evidence (`LIB_WINDOWS` in the generator):

* `0x0707DF..0x075E22` — AIL (58 `AIL_*` functions with usage strings + neighbouring statics);
* `0x080000..0x091934` — Watcom CRT (`__*`: printf, float, malloc, locale).

The remaining library pieces are caught by name: `_cstart`, `_exit`, `__prtf`, `memset` and the
like (signatures in `notes\sigs\names_sigs.csv`).

## Working rules

1. **Files that are not in `curated.manifest` get overwritten by the generator.** If you want to
   improve a function — add its path (or a mask such as `game\dialog\*`) to
   `src_reconstructed\curated.manifest` and edit freely: the next run will skip that file.
2. **New knowledge about the code** goes the usual way: a name and a comment in
   `SC3_analysis\notes\names_<module>.csv` → `py -m retrokit reexport SC3_analysis --names
   SC3_analysis\notes` → `py Tools\srcgen\gen_sources.py`. The name moves into the tree by itself,
   the `game\misc\…` file falls apart into individual functions, `include\*.h` is refreshed.
3. `gen_sources.py --report` shows the layout without writing anything;
   `gen_sources.py --check` compares the tree against the export and reports manual edits outside
   the manifest.
4. `sc3_decompiled.c`, `fixups.txt`, `calls.txt`, `strings.txt`, `q_decoder.asm` stay in
   `SC3_analysis\decomp\` as primary artifacts; the generator only reads them.
5. After touching the tree, refresh the published index: `py harness\make_docs_index.py`
   writes [`function-index.csv`](function-index.csv) from the per-file headers
   (`--check` reports drift without writing). The call graph is published as
   [`calls.txt`](calls.txt) — addresses and names only, copied from the export.

## Verified [V]

* **2894/2894**: every address from `functions.csv` occurs in the tree in exactly one file, and the
  body of every function is present verbatim (checked by script, 2026-08);
* **2894 prototypes** in 14 headers; 6 duplicate names (`free`, `caseD_0`, `read_handle`,
  `close_handle`, `filelength`, `__sys_init_387_emulator`) are marked with a comment "same name as
  @ …" — this is not a layout error but different addresses sharing one name in Ghidra;
* `gen_sources.py --check` after a run: 0 new, 0 missing, 0 changed — generation is idempotent;
* `include\sc3_globals.h` — 101 globals with our names and types from the export
  (`dialog_choice_count` `undefined4[4]` and the like); labels inside functions (`q_dispatch_main`,
  `q_rle_*` with type `?`) do not get there.

## What comes next (enrichment)

The order follows what we need to know more precisely:

1. `game\qvideo\` — `struct QHeader`, decoder state, expand `CONCAT*` into frame fields
   (we know this code best, `notes\video.md`);
2. `game\dialog\` — node/list/answer (`+2/+3/+6/+7` → struct fields), clip, voice;
3. `game\video\`, `game\ui\` — pages, palettes, widgets;
4. then `game\screens\`, `game\melee\`, `game\world\`.

In every function taken up: a struct instead of bare offsets, human parameter names
(`param_1` → `node`), expanded `CONCAT`, a reference to a `docs\` section. All of this goes into the
curated file, so that a repeated generator run does not overwrite it.

Check the tree's usefulness in practice: `grep -rn "callers=0"` (dead code),
`grep -rn "dialog_clip_find"` (who uses the function), `INDEX_FULL.md` (address → file).
