# Dialog Simulator

A working prototype of the race dialog screen: the real dialog graph, texts from `SC3STR.DAT`, the screen and heads taken from the game itself, choice selection, and race music. It was built as a data test bench and as a live specification of the screen for the Windows port.

```
py Tools\dialog_sim\app.py                     # GUI
py Tools\dialog_sim\app.py --walk --race 8     # walk a chain in the console
py Tools\dialog_sim\app.py --shot out.png --race 8 --node 929   # frame
```

## Screen coordinates (V, from the EXE)

The screen is 640×480, the background is `STAR800.PIC` record 0 (picture id `0x3200000`).

| Item | Value | Source |
|---|---|---|
| Movie window (head) | `set_viewport(0x64, 0x2F)` = **(100, 47)**, 428×320 | `race_dialog_start` 0x56460 |
| Black zone on the picture | x 100..527, y 47..366 (checked against `STAR800_000.png`) | PNG analysis |
| Dialogue line text | `push_text_context(10, 370, 630, 470)` — (x1,y1,x2,y2) | `dialog_say_line` 0x56960 |
| Wrapping | by width `x2 − 2·margin`, margin = 4 (`char_width('M')/2`) | `text_wrap_height` 0x696F0 |
| Line | 12 px (`font_line_height`) | 0x68780 |
| Answer list | same rectangle, items one below another | `ui_choice_list_screen` 0x56DF0 |
| `< Previous >` / `< Next >` | in the game — above the first and below the last visible item (in the simulator — separate lines above/below the rectangle) | `ui_choice_list_screen` 0x56DF0 |
| Colors 0xFC..0xFF | 0xFC (50,50,50) gray — already asked; 0xFD (252,252,0) yellow — selected line; 0xFE white — dialogue line; 0xFF white — quotation | `dialog_palette_restore` 0x56380 |

**Long lists (V).** `ui_choice_list_screen` takes up to **16** items, puts them into an array with heights (`text_wrap_height`), draws only those that fit into the rectangle, and on overflow shows `< Next >` below the last visible item and `< Previous >` above the first one (when scrolled). The "scrolled" pointer is `DAT_000DB964` (first visible), "last visible" is `DAT_000DB966`.

A click on `< Next >` is a **page scroll**: `shift = indent[first] − bottom[last]`, then `db966 += 1; db964 = db966`, that is, the first item becomes the one **immediately after the last visible**. For a short list (10 items with 7–8 visible) this looks like a jump to the tail: one click — and the last items are visible, `< Next >` disappears. `< Previous >` goes up the same way: it accumulates the height of the window and returns to the start. The simulator does the same (`Session.scroll_step`); the one-item scrolling of the first version was removed.

The text variant (the onboard computer ICOM, race 0x0B): background `0x3200001`, rectangle (3,120,597,280).

## Fonts (V)

The `.FNT` format was reconstructed from the `load_font` 0x68290 assembly and verified on all 6 files (the byte sum matches): a 10-byte header → width table (`last+1` bytes if the `0x80` flag is set) → bitmap `bytes_per_row × characters × rows`.

| Font | Glyph | Characters | Widths |
|---|---|---|---|
| STAR000/001/003/004/005 | 16×12 | 33..127 | proportional (`STAR000.FNT`, 2418 bytes) |
| STAR002 | 8×6 | 33..127 | none, fixed (580 bytes) |

Rendering in the simulator is `Tools\dialog_sim\fnt.py`. Known discrepancy: in our renderer the glyph rows are interlaced, in the game they are not (accepted as is; the cause is probably the vertical scale at output time, to be fixed later).

## Dialog graph (V, exported)

`Tools\sc3_formats\dialog_graph.py` parses the tables and writes CSV.

| Table | Address | Records | Record |
|---|---|---|---|
| nodes | `0xCC204` | 3501 | +0 portrait (key), +2 text_id, +4 next, +6 callback |
| choice items | `0xD4214` | 4238 | +0 text_id, +2 target |
| lists | `0xD844C` | 1430 | +0 count, +1 base, +3 callback (id = 0x8000+n) |
| texts | `0xC37B8` | 7297 | `0xF0000000\|seg<<16\|idx` (SC3STR) or a direct pointer to a string in obj2 |

Transitions (`choice_follow`): `<0x8000` — node, `0x8000..0xBFFF` — list, `0xC000..` — dynamic handler (667, table 0x9A9E8), `0xFFFF` — end. There are no broken transitions (0 on 3501 nodes and 4238 items).

**Node names** — `SC3_analysis\notes\dialog_node_names.csv` (columns `race,node,name,text`): semantic labels collected during the analysis. So far Chmmr: `0x088` First_meeting, `0x087` Meeting_not_on_capital_planet, `0xd2d` Chmmr_bifurcated, `0x0b4` Chmmr_exclusion_from_league, `0x08f/0x08d/0x08c` — "rants" (weak arms / space trauma / mycons), `0x08b` want to be assisted. The binding is verified against the text in the `text` column; the simulator shows the name in the log and in `--walk` (`node 0x88 First_meeting`). New names can be added without touching the code — the file is read at start (`data.py: node_names`, `node_label`).

Convergence check: clip 143 of race 8 → node 2 → text_id 5 → "We are well pleased, my bright and shining one…", which matches the text in `clips_dialog.csv`. The whole chain of race 8 (slot 8) is traversed: `0x3A1` "What do you want?" → 3 answers → `0x3A2` "Ahhh… you waste our valuable time. Begone." → 2 answers → …

## Head clips (a corrected understanding)

In the clip table `0xDA1BC` the fields are not dialog nodes but **portrait keys**: record = (race, `+1` u16 from, `+3` u16 to, `+5` variant, `+6` u16 asset, `+8` u16 weight). The head for a node is taken by the node's portrait key (`+0`; 0 = the one saved for the race).

**How the game picks a clip (V).** `dialog_clip_find` 0x57D80 is a **weighted random choice** by (race, from, to, variant): it walks the table, accumulates weights and returns the first record whose accumulated sum is `>= rand()%100` (in every group the weights sum to 100; if the sum is not reached there is no clip, in the game `-1`). `dialog_say_line` 0x56960 calls it in three cases:

| when | call | meaning |
|---|---|---|
| the pose changed | `(race, old→new, variant 0)` | **transition clip**, once, then a static portrait is drawn |
| voice-over is playing | `(race, key→key, variant 1)` in a loop | **"speech"**: when the clip finishes, a **new random** one is taken |
| no voice-over (pause > 2.5 s) | `(race, key→key, variant 0)` | **"idle"**: one clip, then again |

Example (Harika, race 8): `2→2` variant 0 — clips 129–134 (weights 20,20,15,15,15,15), `2→2` variant 1 — 139–146, transitions `2→4` = 147 and `4→2` = 148. That is why in the game the head shows a **different** mouth movie on different lines.

**In the simulator (`data.py: clip_pick`, `app.py: Session.prepare_anim/anim_step`)** it is the same: `prepare_anim` takes the transition clip when the pose changes, otherwise "speech" (if a WAV is playing) or "idle"; at the end of a clip `anim_step` re-picks a clip of the same type. If there are no clips for the pose, the race portrait is displayed (`dialog_draw_portrait`, table `0xDA048`); if that is missing too, the previous head remains.

**Head animation (V).** Clip frames are played in a loop at the rate taken from the `.Q` header (`fps` = byte +0x10; for all 519 files 10 → 100 ms per frame, like `q_movie_wait_ticks`) until a click. Important: **frame `op 9` is never displayed by the game** — it is the base for the next frame, so all chunks except it go into the animation (`q_decode.displayed_indices`). Frames are assembled by `Tools\sc3_formats\q_decode.py anim`: the `.Q` decoder plus the race portrait (cropping from column 0; portrait 430×320 against a frame of 428×320), and **index 0 in a frame is transparent** — that is how the frame looks in the game. The cache is `sc3_assets\q_anim\<CLIP>\<CLIP>_NN.png` (489 clips, 13 002 frames); if a clip is not there, the simulator assembles it on first display (~1.5 s, written to the log), and `q_decode.py anim-all` assembles all clips at once.

## What the prototype does

- **Settings screen:** race selection (28 slots; the music track is in the caption), selection of the starting rule from the `dialog_slotNN_topic` chain (158 rules / 25 slots), flag checkboxes (race flag bits, globals, "item already asked", "no meeting", race class) — collected from the conditions of the selected race; "Start dialog" and "Auto-start by flags" (evaluates the conditions and takes the first triggered node).
- **Dialog screen:** background `STAR800_000`, the clip head at (100,47), text at (14,370) with wrapping, a click — the next line; then the answer list (gray — already asked (tracked per "list, item" pair), yellow — the line **under the cursor**, the highlight is removed when the cursor leaves), a click — transition.
- **Long lists:** if the items do not fit into the rectangle (up to 16 in the game, the data contains lists of 10–21 items), `< Previous >` / `< Next >` lines appear above/below; a click scrolls **a page** — as in the game, the first item becomes the one after the last visible (for 10 items this is immediately the tail of the list), so that "farewell" answers (Goodbye/Farewell) are not lost.
- **Dialog end:** on an item with target `0xFFFF`, on a dynamic transition `0xC000+` (not handled yet) and on a "farewell" line (heuristic `[G]`: goodbye/begone/carry on/… — in the game the end is set by the transition handlers). After the end "DIALOG ENDED" is drawn and the dialog can be started again; there is a "Force exit" button for debugging.
- **Voice-over:** the voice-id of the line comes from the race hooks (see below), the WAV from `sc3_assets\voice` via winsound; while the voice plays, the OPL3 music is paused and then restored (a single wave channel), MIDI via MCI plays in parallel.
- **Music:** two modes — **OPL3 (Nuked-OPL3)**: the track is rendered to WAV (`Tools\opl3\opl_player.py`, once, ~10 s, 32 MB per track) and played in a loop; **MIDI (MCI)**: a fast variant via the system synthesizer.
- **Debugging:** "Force exit", the log (node, list, item, text id, clip, callback), error display.

## Limitations (honestly)

- **Voice-over does not play yet:** the voice-id of the line is not mapped yet (race hooks `0xDB980`/`0xD44E4`… are queued); this is marked TODO in the log.
- **Callbacks are not executed** — they are only written to the log (index): effects like "set a flag / give an item" will appear after the callbacks are exported (M2).
- **Dynamic transitions (0xC000+)** and 5 "dynamic texts" end the dialog with a marker; which of them "continue" and which "exit" is decided by game state in the 0x9A9E8 handlers (not analyzed).
- Ending on a "farewell" line is a heuristic on the text (in the data the items have no 0xFFFF targets at all).
- **The head is animated:** clip frames loop at 10 fps (the rate from the `.Q` header), the "head animation" checkbox turns them off; the frame number is visible below the screen and in the log (once the cycle has been passed). `op 3/4` movies (a frame with a sub-rect) are not supported yet — head clips contain no such chunks.
- The inventory is a stub (absent), flags work only within the selected checkboxes (not a full world model).

## Voice-over (V)

`dialog_voice_id` 0x57C90: if the race has a hook (field `+0xD` of table 0xDB780), it is called with (node, variant). The hooks (6 races in total) are tables in the image:

| Slot | Hook | Table | Records |
|---|---|---|---|
| 2 | `dialog_slot02_voice` | "no voice-over" 0xDB974 + table 0xDB980 | 3 + 23 |
| 4 | `dialog_slot04_voice` | 0xDB9DC | 17 |
| 6 | `dialog_slot06_voice` | 0xDBA3C | 3 |
| 7 | `dialog_slot07_voice` | 0xDBA48 | 7 |
| 8 | `dialog_slot08_voice` | **no table**: 4 special nodes (see below) + `choice_is_valid` | — |
| 27 | `dialog_slot27_voice` | 0xDBC04 (0xFFFF = no voice) | 8 |

Slot 8 (`dialog_slot08_voice` 0x59AE0) is not a constant: `0x3EB → 0xE72 + (DAT_000b48cf == 0)`, `0x42C → 0x3EC`, `0x3ED → 0x3B9`, `0x3BD → 0x3A2`, otherwise the common path `choice_is_valid` (that is, the node id). The simulator implements this verbatim (`data.py: voice_for`).

For races **without a hook** the voice id = the node id (`choice_is_valid` returns the id itself). **File numbering is shifted by 1:** the record name = `id + 1`. The game builds the directory `DAT_000DC118` by reading `count*4` bytes right after the u16 counter (`FUN_00066ED0` reads 2 bytes and does not rewind the file), so `dir[0]` is the first record of `STAR001.VOC`, and `voice_extract.py` numbers it as 1. Therefore node 929 corresponds to `STAR001.0930.wav`; this was verified by correlating "text length ↔ record duration": at shift `+1` r = 0.95…0.99, at shift 0 — 0.32 (and 0 for slot 8, where a constant used to be). Table export is `Tools\sc3_formats\voice_map.py` → `SC3_analysis\notes\voice_map.csv` (it holds the **game** ids; the shift is applied when looking up the file).

**Playback order (V, a bug fix).** `winsound` holds only one sound at a time, so the race track is started **before** the first line: previously the music started after the voice and the first phrase was inaudible (the voice-over appeared from the second line). Now the music is ducked on a line (`MusicPlayer.duck`), the voice plays, and the music returns after the WAV duration + 80 ms. In MIDI mode the music goes through MCI — there is no conflict there.

## OPL3 music (V)

The "player: OPL3 (driver)" mode uses an **authentic render by the real driver**: `sc3_assets\music\opl\driver\seq_NN_driver.wav` (a performance of `SBLASTER.MDI` in an emulator, the bank from the track's TIMB, tick 1/120 s, 49 716 Hz — see `docs/data-formats/audio.md`). If the file is absent it is built on the spot by `Tools\opl3\driver_render.py` (~10 s), and only if that fails the older approximation `Tools\opl3\opl_player.py` (`seq_NN_opl.wav`) is used. The log shows which source is playing.

The numbers (track 22, the game recording `fill22_fixed.wav`, bands 100 Hz…16 kHz): for the driver render the **spectrum shape matches within 0.31 dB** (max 2.10), for the approximation — 22.7 dB; attack density 158 against 151 and 91 respectively. Earlier the "cacophony" had two causes: the approximation was playing, and MIDI messages were glued into a single call `0x502` (the driver restarted the sounding voices because of that — 3113 key-ons for 1145 notes; now 1145, see `docs/data-formats/audio.md`).

The fallback path is `Tools\opl3\sc3opl.c` (a wrapper over Nuked-OPL3, LGPL-2.1, `refs\Nuked-OPL3`), built into `sc3opl.dll` with MSVC; `opl_player.py` is the player:

- 9 OPL2 channels (2 operators, offsets `0x00/0x03, 0x01/0x04, …`), notes distributed to the free/oldest channel;
- patches — `SAMPLE.OPL` (11 OPL2 registers: op1 + FB/CNT + op2), the program is GM;
- the XMI tick = 1/120 s, 367.5 samples per tick at 44100 Hz (see `docs/data-formats/audio.md`);
- `fnum = f·2^(20−block)/49716`, key-on/off, channel volume (CC7) and velocity attenuate TL;
- drums (MIDI channel 9) are skipped for now — the drum kit has not been analyzed.

Verified: track 22 (race 8) — 193.3 s rendered in 8.4 s, RMS by section 216–388 (the music plays all the time), WAV 32.5 MB (44100 Hz, 16 bit, stereo).

## Files

```
Tools\dialog_sim\fnt.py        .FNT font (loading/rendering)
Tools\dialog_sim\data.py       data (graph, clips, races, music, frames)
Tools\dialog_sim\flags.py      flag state + evaluation of topic conditions
Tools\dialog_sim\render.py     layout of the 640x480 frame
Tools\dialog_sim\app.py        GUI/console modes
Tools\sc3_formats\dialog_graph.py   graph decoder -> notes\dialog_*.csv
SC3_analysis\notes\dialog_nodes.csv  3501 nodes (+ text, transitions, callbacks)
SC3_analysis\notes\dialog_lists.csv  1430 lists
SC3_analysis\notes\dialog_items.csv  4238 items (+ targets)
SC3_analysis\dialog_proto\     test frames (shot_*.png)
Tools\sc3_formats\voice_map.py     voice-id tables -> notes\voice_map.csv
Tools\opl3\sc3opl.c (+ .dll)      Nuked-OPL3 wrapper
Tools\opl3\opl_player.py          XMI -> OPL3 -> WAV (music rendering)
sc3_assets\music\opl\seq_NN_opl.wav  cache of OPL3 renders
refs\Nuked-OPL3\                 emulator sources (LGPL-2.1)
```
