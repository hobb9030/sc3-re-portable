# src_portable — portable Star Control 3 core (C11 + SDL3)

The portable code base: everything needed to build a native executable that runs
the game's logic on Windows, Linux and macOS instead of DOS. It exists because
the reconstruction in the companion `sc3re-dos` repository is byte exact for *a 1994
Watcom/DOS target*, which is worthless outside DOS — but its **logic** is plain
C with 32-bit ints and 16.16 fixed point, and that logic ports.

**Where the code may come from: [`SOURCES.md`](SOURCES.md).**  One page, and it
comes before any other rule in this directory: bodies are copied from `../src`
(byte identical) or `../src/wip` (`equiv.py`-verified), addresses and layouts from
`src/names.csv` + `Tools/rebuild/disasm.py`, and the decompilation under
`sc3analysis/` is **not** a source — not for a body, not for an address.

**Build status: Windows x86 builds and passes its tests.** Linux and other systems
are optional and untested so far.

## What works today

```
src_portable/
  build_win32.bat                            the build (Debug, Release, test)
  portable_docs/                             these documents (SOURCES.md first: where the code comes from)
  src/, include/, tests/, tools/, cmake/     the port
  build/win32/bin/Release/sc3_portable.exe   the executable
  build/win32/bin/Release/sc3_tests.exe      the self tests (also run by ctest)
  build/scratch/                             scratch output; nothing temp goes beside the build files
```

| part | state |
|---|---|
| Value model of the original (32-bit `int`, **unsigned** `char`, `#pragma pack`) | enforced at compile time, `sc3_types.h` |
| 16.16 fixed point (`fixmul`, `fixdiv`, `fixsqrt`, `fsin`, `fcos`) | done, checked against the original instruction sequences |
| 8-bit surfaces, clipping blit, palettes, fade | done, tested |
| 100 Hz clock and the 25 fps frame pacing | done, tested |
| Input model in **PC scan code set 1** (what the game's tables read) | done; Win32 and SDL3 report it |
| `SC3.EXE` loader (LE + 19 225 fixups) → every `dat_0XXXXXX` resolves | done; **byte identical** to `Tools/rebuild/le.py` |
| Backends: `null` (headless), `win32` (GDI + DIB), `sdl3` | all three work; frames are byte identical between them |
| **LZ + Huffman decoder** (`lz_huff_decompress_chunked`) | done; output is byte identical to the Python reference on the game's own data |
| **`.PIC` picture packs** | done: index + records + per-record palette; **real game screens render** |
| **Sprites and sequences** | done: `load_sprite`, `load_sprite_sequence`, `draw_sprite`, the 3-deep pack cache, the asset-file layer |
| **Fonts and text** | done: the font cache, `load_font` from `.FNT`, metrics, colours, `draw_text`/`draw_glyph`, outline and shadow, the text cursor |
| **Keyboard, mouse, UI events** (kbd.c, mousedrw.c, uievent.c) | done: the key tables of the image, shift/ctrl/alt/caps, the auto repeat and the 16-key buffer, the event queue, ui_get_event, poll_event, and the mouse over the backend |
| **Text contexts** (`tctx*.c`) | done: the 10 context windows, word wrap, tabs, margins, indentation, buffered output, `- MORE -` paging, `text_wrap_height`, `text_printf`, and the region lists that paint a context's panel |
| **Dialogue tree** (`choice.c`, `dlgtree.c`, `dlgclip.c`, `dlgeng.c`) | done: the 3501 dialogue nodes, 1430 answer lists and 7297 text records bound from the image, the transitions, the flag bytes, the per-race/portrait/clip tables, `dialog_run_tree` and the spoken line - a whole conversation of the game walks itself (`--dialog`) |
| **`SC3STR.DAT`** | done: the database loader, the Huffman text unpacker, `text_get` with the game's 0xC00-byte cache — **all 6 249 strings verified identical to the Python reader** |
| **World model** | done: 29 races, 132 star systems, 1028 planets bound to the game's own tables; accessors, names ("Acubens 2a"), bounds, the id remap |
| **Colonies and economy** | done: the 26 starting colonies, the 12 actions, priorities, rates, costs, the production tick and its four phase orders |
| **Fleets and ships** | done: the 47 starting fleets + three ships at every colony (73 fleets, 231 ships), the 4000-ship pool, split/transfer/remove, the tally per side and system |
| **Artifacts, resources, dig sites** | done: the 123-object table, the kind maps, the resource pool / research / RU counters, `res_dispatch` with the per-class crews, and the 28 dig sites with begin/advance/collect |
| **Composed screen** | a demo that puts the pieces together: a real `.PIC` background, a bevelled panel, wrapped text from `SC3STR.DAT` and a sprite, all through the ported layers (`--screen`) |
| **The game's own video + drawing layer** | **ported: 40 functions** (see below) |
| **The interface shell and the four screens' events** | **done**: `interface_redraw` (the mode dispatcher), `interface_key_handler` (the keys every mode sees, the game-speed slider), `game_interface_loop` (0x14940), the mode-6 menu, the four `*_handle_event`, **the orbit view's nine dialogs**, **the 75 artifact verbs**, **the save file**, **the save and load dialogs**, **the start-up menu**, **the whole plot** (`../src/story.c` … `story8.c`), **the encounters** (`fleet_arrive`, `fleet_meet`, the melee's own data tables) and **the sound** (the AIL surface over a mixer, the `VOCDATA` and `GM.XMI` banks, the voice); **`--play` runs the game** from its menu on (see below) |
| **The battle (HyperMelee)** | **done** (P4 + P5): the object model and the arena's wrap-around, the camera and the projection, the starfield, the scene renderer and the HUD, the 93 sprite sets, the ships (crew, energy, thrust, turning, the ion trail, the warp in and out, damage, the death sequence, the launch), the collisions, **the twenty-seven classes' weapons and AI** (286 functions generated from `../src` by `build/scratch/genweapons.py`) and the round loop; `--melee --autoplay 3000 --fleet 2 --seed 1234` fights to a winner, twice the same. **P6 has its loop, its ship-select screen and its menu bar**: `game_melee_loop.c` (the game's own wrapper), `game_melee_fleet.c` (the 25 fleet slots, taking and removing a ship, and `melee_ship_select_screen`) and `game_melee_menubar.c` (HyperMelee's twelve-button bar, its tooltips and submenus, the whole-bar redraw, and the keyboard's and the mouse's device functions). **P6 is complete**: with the fleet editor, HyperMelee's screen and its device dialogs ported, a meeting's "fight" now runs the battle view too (`encounter_run_melee`), so the menu and the adventure fight through the same code |
| **The endings and the start-up's settings** | **done** (P7): the game over screen (`gameover.c`: the 22 texts, the black palette, picture 1, the text context), the credits (`wip/halfswip.c` + `halfspr.c`: the 0x110-entry table with its corner pictures and colon lines), LEGEND.INI (`ini.c`: the parser, the reader and the writer, `game_ini.c`) and the help screens (`uihelp*.c`: the 174 pages of the eight lists, `game_uihelp.c`); the volume screen and the player configs are what P7 still owns |

### Ported so far: the video and drawing layer

40 functions of the game, running on the host:

| file | functions |
|---|---|
| `src/game/game_video.c` | `create_surface`, `init_surface`, `release_surface_pixels`, `fill_surface`, `set_clip_rect`, `clear_screen`, `get_pixel_addr`, `set_draw_surface`, `bind_primary_surface`, `mark_dirty_rows` (+ the port's binding) |
| `src/game/game_draw.c` | `draw_line`, `fill_rect_engine`, `fill_rect`, `draw_box`, `draw_box_ex`, `draw_circle`, `xor_rect`, `replace_color_rect`, `scroll_rect_up`, `put_pixel`, `put_pixel_noclip`, `get_pixel`, `set_color`, `get_color`, `set_draw_mode`, `move_to`, `line_to`, `set_box_colors`, `reset_box_colors` |
| `src/game/game_blit.c` | `blit_engine` (modes 0 copy, 3 xor, 4/5 transparent), `blit_clipped`, `blit_surface_raw`, `blit_raw`, `scroll_rect` |
| `src/game/game_mem.c` | `mem_alloc`, `mem_free`, `mem_lock`, `mem_unlock`, `mem_set_owner`, `memxor`, `memxor2` |

The demo frame is now drawn **entirely by this ported code** (`clear_screen`,
`put_pixel`, `draw_line`, `draw_box`, `fill_rect`, `draw_circle`), and the frame
is verifiable pixel by pixel: the panel's light edge is colour 15, its dark edge
6, the interior `box_face` 10, the circle 12 — exactly what
`../src/drawbox.c`/`drawcirc.c` imply.

Not ported yet in this layer: nothing — `decompress_surface` now uses the ported
LZ+Huffman decoder, so packed surfaces work too.

### Ported: the picture path

| file | what |
|---|---|
| `src/format/sc3_lzhuff.c` | the LZ + canonical Huffman decompressor (`lz_huff_decompress_chunked`, 0x7D1E4). Port of `Tools/sc3_formats/lzhuff.py`, which was restored from the decompilation |
| `src/game/game_pic.c` | the `.PIC` container: the record index (`open_picture_pack`, `read_picture_header`), the per-record palette block, raw and compressed records |

Real screens of the game now render through the ported code path — container →
decompressor → `init_surface` → `blit_engine` → the platform backend:

```bat
bin\Release\sc3_portable.exe --show-pic ..\..\sc3_data\STAR210.PIC --index 4
bin\Release\sc3_portable.exe --show-pic ..\..\sc3_data\STAR000.PIC --index 1 --dump screen.ppm
```

`STAR210.PIC` record 4 is a 640x480 story screen (216 colours, 58 % of the frame
drawn), `STAR000.PIC` record 1 another one. A record without its own palette
(`STAR715.PIC` record 0) uses the fallback ramp, exactly as documented: in the
game the missing range comes from the previously loaded picture
(`read_picture_header` overwrites only the range it names).

### Ported: sprites and sequences

| file | what |
|---|---|
| `src/game/game_files.c` | the asset layer of `../src/files2.c` on memory instead of DOS handles: `open_asset_file`, `file_read`, `read_handle`, `seek_asset`, `file_close`. Tries `<dir>/210.PIC` (the game's `%s%03d.%s`) and `<dir>/STAR210.PIC` (how the CD data is named) |
| `src/game/game_sprite.c` | `open_picture_pack` (the 3-deep pack cache), `read_picture_header`, `sprite_init`, `load_sprite`, `load_sprite_unpacked/packed`, `load_sprite_sequence`, `sprite_free`, `sprite_array_free`, `sprite_blit_into`, `next_sprite_frame`, `sprite_get_rect`, `set_sprite_xy`, `draw_sprite`, `draw_sprite_at`, `capture_rect`, `clone_sprite` |

A picture id is the game's encoding `pack << 16 | record`, so `210 << 16 | 4` is
record 4 of `STAR210.PIC`. Packed records go through the ported LZ+Huffman
decoder; records with a palette update `palette_lut` the way
`read_picture_header` does (only the range they name).

```bat
:: one sprite: record 0 of STAR006.PIC (74x79, transparent blit, mode 4)
bin\Release\sc3_portable.exe --show-sprite 6 --index 0 --data ..\..\sc3_data

:: a 17-frame sequence: STAR210.PIC, every record (640x480 story frames)
bin\Release\sc3_portable.exe --show-sprite 210 --index 0 --count 17 --data ..\..\sc3_data

:: headless, with a picture of the last frame
bin\Release\sc3_portable.exe --backend null --show-sprite 210 --count 17 ^
    --data ..\..\sc3_data --frames 17 --dump anim.ppm
```

The animation is the game's own code: `draw_sprite` calls `next_sprite_frame`
(which advances `cur`), then `blit_clipped` with the record's blit mode. After 17
frames the screen checksum equals the hash of record 16's pixels
(`d2b575fa0e1888c3`), which is the same value the Python decoder produces for that
record — the sprite path is verified end to end.

### Ported: fonts and text

| file | what |
|---|---|
| `src/game/game_font.c` | `init_text_system`, the 2-slot font cache (`load_font`, `font_cache_free_slot`, `font_cache_lru_slot`), `load_font_palette`, `font_line_height`, `char_width`, `text_width`, colours/position/outline, `draw_text`, `draw_text_shadowed`, `draw_glyph` (from the verified draft), `text_cursor_invert`, `text_cursor_set_visible` |

A `.FNT` asset (kind 2) is read exactly as `load_font` does: a 10-byte header
(`f5 f6 row_bytes first last height leading width gap fe`), then - when
`width < 0` - the width table, - when `gap < 0` - the kerning table, then the
glyph bitmap of `(last-first+1) * row_bytes * leading` bytes. Fonts live in the
game's own directory, pictures on the CD, so the asset layer now searches both
(`--game-dir`, or the directory of `SC3.EXE`).

```bat
bin\Release\sc3_portable.exe --show-text "Star Control 3 - reversed from the original code"
bin\Release\sc3_portable.exe --show-text "@2"          :: record 2 of SC3STR.DAT
bin\Release\sc3_portable.exe --show-text "@0" --dump text.ppm
bin\Release\sc3_portable.exe --tctx --index 0          :: the text band of the orbit screen
bin\Release\sc3_portable.exe --dialog --index 0 --race 0   :: walk a whole conversation
bin\Release\sc3_portable.exe --dump-strings all.txt    :: every string of the DAT
```

The demo draws the same string four ways - plain, with an outline colour, with a
shadow, and with the second (fixed-width, 4 px) font - which exercises `char_width`,
the width table, the outline and the shadow paths of `draw_glyph`.

### Ported: the text contexts

`src/game/game_tctx.c` is the text context layer of `tctx*.c`: the ten windows the
game writes text into, and the region lists at `0x079A00`-`0x079F40` that paint
their panels.

| file | what |
|---|---|
| `src/game/game_tctx.c` | `tctx.c` (`text_contexts_reset`), `tctxpush.c` (`push_text_context`), `tctxsel.c` (colours, frame, close, restore/activate, origin, cursor, indent, select, the dirty flag, flush, `- MORE -`, margins), `tctxrng.c` (`draw_text_range`, `text_width_range`), `tctxputc.c`, the drafts `wip/tctxwip.c` (`text_context_newline`) and `wip/txtwip2.c` (`text_context_write`, `text_printf`), `wip/tctxout.c` (`text_wrap_height`) - **25 functions** - plus the region lists of `0x079A00`/`0x079A70`/`0x079A80`/`0x079B80`/`0x079CC0`/`0x079F40` and the UI-list bookkeeping of `0x07B420` (**7 more**) |

What that buys is the difference between "a string drawn at a position" and "a
paragraph in a window": a word that does not fit the right margin moves to the
next line, a word wider than the window is cut at the edge, a tab goes to the
next tab stop, `\n` and `\v` break the line, and a line that falls off the bottom
scrolls the window or raises the `- MORE -` pause. The panel itself comes from
`push_text_context`: the interior is filled in the region colour (15 unless a
restore or activate changed it) and a one-pixel border is drawn in colour 0, so a
context is visible the moment it exists.

```bat
:: the orbit screen's text band, 3,180-597,231 (../src/orbvbld.c), record 0 of SC3STR.DAT
bin\Release\sc3_portable.exe --tctx --index 0 --backend win32

:: headless, with the frame of the last page
bin\Release\sc3_portable.exe --backend null --tctx --index 0 --frames 2 --dump tctx.ppm
```

```
text context 0: 237 cells, cursor 88,30, regions 1, page breaks 1
```

`--screen` uses the same layer now: its panel text is wrapped by
`text_context_write` instead of a wrapper in the demo code.

The self tests pin the state a push leaves behind, the cursor advance against
`text_width`, the line breaks against `text_wrap_height` (a second function with
the same rules, from another file), tabs, margins and indentation, the buffered
unfinished word and its flush, the `- MORE -` pause (the stand-in for the event
pump counts it), `text_printf`'s layout and its `%5d` / `%-6s` padding, the
panel's border and interior pixels, and `activate`'s repaint. The strings the
layer draws (`- MORE -`, `" "`, `"<NULL>\n"`, `""`, `"cdiouxXps"`) are literals in
the port; the tests read them out of the player's `SC3.EXE` and compare, so a
wrong literal fails the tests.

Three behaviours of the original that the port keeps: the word scan cuts the
string with a NUL **in place** (so `text_context_write` needs a writable buffer,
exactly as in DOS), `text_context_write`'s buffer for an unfinished word is 128
bytes on the stack and the original concatenates into it without a bound, and
`text_printf`'s `%-Ns` leaves its index at `-2` so that the next character of the
format lands two bytes *before* its output buffer. The port keeps the visible
results and stops at the buffer edges instead of reproducing the overflow.

Not ported yet in this layer: the text boxes (`text_box_open`, `text_box_close`,
`text_msgbox`) and the line input (`text_input_line`) - the status bar they draw in
is not ported; `poll_event`/`poll_key` themselves are the port's (`game_input.c`),
so a headless run can drive the paging path.

### Ported: the keyboard, the mouse and the events

src/game/game_input.c brings the first *interactive* layer of the game: kbd.c's state
machine without the interrupt handler (the four scan code tables are the image's own, at
`0x0DBD92`/`0x0DBE94`/`0x0DBF46`/`0x0DBFF8`), the 16-key ring buffer with the auto
repeat window, `key_pressed`/`key_get`/`key_unget`/`poll_key`/`poll_input_event`, the
mouse of mousedrw.c over `sc3_input` and the event queue of uievent.c with
`ui_post_event`/`ui_get_event`/`ui_wait_event`, plus `poll_event` of pcxshot.c.

Two things had to be invented, and both are small: the IRQ became `input_frame` (the
embedder hands the backend's `sc3_input` over once per frame) and the waiting loops got a
pump (`input_set_pump`: poll the backend, present the frame), because a ported loop like
`while (!poll_event());` has to service the window.  The game's *software* cursor is not
drawn - the window's cursor is - so `set_cursor_*` stay no-ops and the frames of the
backends stay byte identical.

### Ported: the dialogue tree

`src/game/game_dialog.c` is the dialogue engine up to the screen: what the game
says, in which order, and where each answer leads.

| file | what |
|---|---|
| `src/game/game_dialog.c`, `src/game/game_piccache.c`, `src/game/game_input.c` | `choice.c` (`choice_kind`, the node/list/item getters, `choice_follow`, the three flag arrays, `choice_get_text_id`, the texts - 22 functions), the data queries of `dlgclip.c` (`dialog_race_slot`, `dialog_portrait_index`, `dialog_clip_find`, `dialog_voice_id`, the end helpers, the position conversions, the list hit test - 13), `dlgtree.c` (`dialog_run_tree`, `save_chunk_diag`, `load_chunk_diag`), and `dlgeng.c` (`dialog_text_mode_get/set`, `race_dialog_start`, `dialog_say_line`) - **42 functions** |

The tables are the image's, bound by `dialog_init(&data)`: 3501 nodes of 8 bytes
(portrait, text id, next, callback index), 4238 answers of 4, 1430 lists of 5 and
7297 text values at `0x0C37B8`, which are either text ids for `SC3STR.DAT` or
32-bit addresses of strings inside the data object (524 of them - resolved through
`sc3_data_at`, never cast). A transition below `0x8000` is a node, `0x8000`-`0xBFFF`
an answer list, `0xC000`+ a dynamic handler, `0xFFFF` the end.

```bat
:: the Arilou's first contact, walked to the end
bin\Release\sc3_portable.exe --dialog --index 0 --race 0 --backend win32

:: headless, and a different conversation (the Harika's cure)
bin\Release\sc3_portable.exe --backend null --dialog --index 1003 --race 5
```

```
race 0, starting at node 0
node    0 (portrait  0): I offer you greetings, my shining one. We Arilou are so pleased to behold you again! ...
node    1 (portrait  0): Or so long ago, depending on your proximity to *time*. ...
  [list 0x8000: 3 answer(s)]
     1. Well, thanks, Arilou. Good to see you, too.
     2. Shining one? YOUR shining one? I think you've mistaken me for someone else.
     3. I have a lot of questions for you, my erstwhile ally.
  > takes answer 1
...
node   50 (portrait  0): I wish you good fortune, shining one. We shall meet again.
end: 50 line(s) said, 28 answer list(s) asked, 17 callback(s) that need the per-race slots
```

Everything in that walk is the game's own code and data: `dialog_run_tree` loops
over `choice_follow`, `dialog_say_line` draws each line through the text contexts
of `game_tctx.c` (font 1, the dialog's `0xFE`/`0xFF` colours, the quoted-line
check), and every string is a record of `SC3STR.DAT`. Only the *answer list* is a
stand-in: the widget layer of the dialog screen is not ported, so the walk takes
the first answer that has not been asked yet (`ui_choice_list_screen`, which is
where a ported screen will plug in).

Not ported, and each with a counting stand-in in `game_hooks.c` so a test can see
**The GUI engine has begun** (`src/game/game_widget.c`: the event dispatcher, the group stack and widgets of kind 2 - the hot rectangles the orbit view uses), and **twenty-seven of the twenty-eight dialogue slots are ported** (all but slot 3, which `../src` does not contain) (`src/game/game_dialog_slots.c`: race 0 from
`../src/dlg00.c` - its `topic` (node 0x84), its `sub_058000` state builder, which
answers the race may offer from its own race/system/object flags, `run`, and all ten of its
callbacks - found in the image's node and list callback tables by their original address, so
the port knows the index each one is named by; a function can sit at several indexes, and
all of them are registered - that is how the shared "the conversation ends here" sentinel
`dialog_end` (entry 11, 12, 389 and 618 of the dynamic table) resolves), so
`--dialog --index -1 --race N` starts where the game starts the conversation for that race
(`--race 9` is the Eternal Ones' warning, `--race 12` the Kohr-Ah), and the rest of the
slots follow the same shape.
Not ported yet:
the **other 27 slots**
content: 550 functions of `topic`/`run`/`voice` per race, whose code pointers sit in
`race_dialog_table`), the **667 dynamic handlers** at `0x0CA9E8` and the computed
texts at `0x0CA9C0`, the **voice** (AIL), the **clips** (the VQA movie player), the
**portrait cache** and the **screen** itself. `race_dialog_start` therefore sets the
screen state for a race and returns without a `topic()`/`run()` call - the seam the
slots will attach to.

Two things about the data that are easy to get wrong: the flag bytes of the retail
image are **1**, not 0 (a new game says every line and has asked nothing), and an
answer index can exceed the 3805-byte flag array the save chunk covers, which the
original does not check and the port bounds.

*(Historical note: the paragraph above "Not ported yet" is how the dialogue
stood at W5.  Since then the 27 slots, the dynamic handlers, the voice and the
clips are in - the voice through the sound bank (`dialog_say_line`'s
`../src/dlgeng.c:255-278` branch), the clips through the movie player
(`dialog_clip_open` opens the `.Q`), and the screen itself is `game_dialog.c`'s
`dialog_run_tree`.  `STATUS.md` is the current state; the built exe's
`--play`/`--dialog` runs are the other half.)*

### Ported: the world model

| file | what |
|---|---|
| `src/game/game_world.c` | `race.c` (get/count/class/flags), the system part of `system2.c` (`system_get`, planet counts, first planet, flags, `system_name`), `planet.c`, `planname.c` (`planet_format_name`), `planbnd.c` (`planet_compute_bounds`), `planvis.c` (moving the visited flag) and the draft `wip/planwip.c` (`planet_ordinal_in_system`) |

The tables are **not copied**: `world_init(&data)` binds them inside the image
loaded from the player's `SC3.EXE` (`race_table` at `0x0B3640`, 29 Г— 0x15;
`planet_table` at `0x0B5A90`, 1028 Г— 0x2C; `star_system_table` at `0x0B3AE8`,
132 Г— 0x1A). A pointer stored in the data (`struct star_system.name`) holds a
32-bit virtual address of the original image, so it goes through `world_at()`
instead of a cast — that conversion is what makes names like `Acubens` resolve.

```bat
bin\Release\sc3_portable.exe --world
```

prints the 29 races (class, dialog node, environment, temperature range), the
first systems with their planet counts and coordinates, the computed planet
bounds and the first planets with their names — all from the game's own data:

```
races: 29
  race  0: class 1, dialog node   2, flags 000000, env  50  50  10  10, temp 50..150
  race  5: class 2, dialog node   2, flags 000000, env  75 125  20  20, temp 25..125
star systems: 132
  system   0: Acubens        11 planets, first planet   0, at  -240,  41,  62
  system   2: Adonis          9 planets, first planet  22, at   -38,-125, 201
planet bounds: max_x 35320, min_y 0, max_z 254
  planet    2: Acubens 2a         system   0, x  15484, moon 1
```

Every value in that listing is checked by the self tests against numbers read
independently out of the same `SC3.EXE` (with `Tools/rebuild/le.py`), including
the race table entries, the system names, the moon bit of a planet, the
`planet_format_name` chain and the 1028-planet bounds scan.

### Ported: fleets and ships

| file | what |
|---|---|
| `src/game/game_fleet.c` | `ship.c` (the pool of 4000 8-byte records, add/move/split/remove/walk, the tally), `fleet.c` (the scenario, the four hooks), `fltcreat.c`, `fleetget.c`, `fleetdup.c`, `fleetspd.c`, `fleetstr.c`, `fleethst.c`, `fltfind.c`, `fltside.c`, `fltupd.c` (`fleet_update_all`), `vecmath.c` (`vec_length`), `fltmeet.c` (`fleet_meet`) and `wip/fleetwip.c` (`fleet_enter_system`, `fleet_set_destination`, `fleet_transfer_ships`, `fleet_arrive`) |
| `src/game/game_encounter.c` | `encount.c`, `encdlg.c`, `encmelee.c`, `encmele2.c` and `wip/encmewip.c` - the encounter pair, the melee's data tables and the roster builder (see "Ported: the encounters" below) |

A fleet is a 0x30-byte record in an array that starts at 64 entries and grows by
32; the galaxy position lives in the planet and system records (`gx`/`gy` at +0x22
and +0x16), which is why this layer needs `world_init` first.  One quirk is worth
knowing: `fleets_init_scenario` reads the colony through `struct fleet_colony`,
whose `side` field is at +9 - the colony's **race** - so the three ships at a
colony carry the race, not the side.

```bat
bin\Release\sc3_portable.exe --fleets
```

```
fleets in use: 73 of 96 slots, ships: 231
ships per side: 0(you) 28, 1 43, 2 160, 3 0
  fleet   1: side 2, at Highpoint 1     ships  1, first ship race 21, pos -11,14
  fleet   2: side 1, at QSM 1           ships  6, first ship race 17, pos -9,-17
  fleet   3: side 2, at Zosma 6         ships  3, first ship race  4, pos -52,-31
```

The movement is ported: `fleet_set_destination` computes the velocity and the arrival
time, `fleet_update_all` moves every fleet each time step and calls `fleet_arrive` -
which is the real arrival now (the section below), so a fleet that gets somewhere
does something there.

### Ported: the encounters and the melee's data

`src/game/game_encounter.c` + `.h` is `../src/encount.c` + `encdlg.c` + `encmelee.c` +
`encmele2.c` and the drafts `wip/fleetwip.c`/`wip/encmewip.c`: the pair of globals
(`encounter_fleet`, `encounter_flag`) the image's own code writes, the seven
`encounter_*` queries, the colony's first contact, `sector_view_reset`, the roster
builder and the battle. `fleet_arrive`/`fleet_meet` live in `game_fleet.c`.

| function | origin | what it does |
|---|---|---|
| `fleet_arrive` | `wip/fleetwip.c` (0x2C4xx) | the fleet is at its planet: `orbit_enter_planet` for the player's, every fleet there tallied by side, the meetings in order (the other side's `on_meet`, this one's, then `fleet_hook_c`), then `on_arrive`, `fleet_hook_d`, the colony's first contact, or the encounter dialog of the last fleet met - and, once the plot's second half has begun, an automatic battle |
| `fleet_meet` | `fltmeet.c` (0x2C6A0) | two fleets of the same side merge through `fleet_transfer_ships`; two hostile sides meet the same way `fleet_arrive` lets them |
| `sub_014d80` | `wip/encmewip.c` | the two fleets' live ships become `melee_rosters[2][25]` with their classes, and the score |
| `sub_014ee0` | `encmele2.c` | the rosters are synced back: a ship without crew leaves its fleet, an empty fleet is destroyed |
| `encounter_run_melee` | `encmele2.c` (0x14FD0) | the battle.  With `0x0AEF62` ("skip the battles", the original's own LEGEND.INI option) it resolves instantly through `sub_014fb0` - the loser's ships are destroyed, exactly as the real battle would |
| `first_contact_colony` | `encdlg.c` | a colony of a race the player has not met is marked as contact made (planet flag 2) and its race speaks |
| `sector_view_reset` | `encmelee.c` | the melee's bookkeeping, cleared where the image clears it (the per-class counts, *not* the ship count) |

The melee's globals are **host arrays bound where the image's own code reads them**
(`0x14CD0`/`0x14D80`/`0x14EE0`/`0x14FD0` name `melee_device` 0x0C1284,
`melee_player` 0x0C1288, `melee_menu_hidden` 0x0C15F0, `melee_names` 0x0C162C, the
sides 0x0C1690, the score 0x0C1694, the class records 0x0C16B8, the two rosters
0x0E5E50/0x0E5F18, the overflow 0x0E0570, the race-to-class table 0x0AEF28 and the
skip-battles byte 0x0AEF62), because the roster arithmetic is the image's: a class
record is 0x16 bytes and the score reads its **first** short.

The battle *view* is ported too (`game_melee_hm.c`: `hyper_melee_screen`, and the
menu bar, the fleet editor and the device dialogs it needs), and the encounter's
"fight" runs it now: `encounter_run_melee` builds the two rosters from the fleets
(`sub_014d80`), enters the screen hidden (its first pass is the fight), and
writes the dead ships back into the fleets (`sub_014ee0`).  The "battles are
skipped" byte 0x0AEF62 is the original's LEGEND.INI option, and the port's image
data keeps it 0 - real fights; the self test walks one encounter to its end.

### Ported: the sound

| file | what |
|---|---|
| `src/game/game_audio.c` | the game's own sound: the 16-slot machine of `../src/sndslot.c` (kind 1 music / 2 sample, states 0..4, oldest-first reuse), `play_sfx`, `sfx_*`, `music_*`, the three volumes, the voice stream (`voice_play`, `voice_stream_refill`, `voice_play_blocking`) and the start-up/shut-down of `sound.c` - **~55 functions** |
| `src/game/game_audio_ail.c` | the AIL 3.5 surface the ported code calls (`AIL_allocate_sample_handle` … `AIL_load_sample_buffer`, the sequences, the install stubs).  In `SC3.EXE` these are tracing wrappers around the loaded `AIL3DIG`/`AIL3MDI` module, whose sample engine is *not in the executable at all* - so the port answers them over its own mixer (`AUDIO-SOURCES.md`) |
| `src/game/game_audio_bank.c` | `VOCDATA` (`STAR001.VOC`): the u16 directory + the 50-byte records (u16 format, u32 packed size, a RIFF header) read through a **streamed** handle - 3879 records, 287 empty, 150 PCM, 3442 ADPCM, mono 22050 Hz, 3527 8-bit and 65 16-bit.  And `GM.XMI`: the IFF walk to its 32 XMIDI sequences |
| `src/core/sc3_mixer.c` | 8 voices mixing 8-bit unsigned or 16-bit signed mono into stereo/mono s16: per-voice rate (16.16 nearest-neighbour resampling), volume and pan (linear, 0..127, 64 = centre), loop counts (0 = for ever) and the end-of-sample callbacks |
| `src/format/sc3_adpcm.c` | the bank's ADPCM decoder: whole-record, from the decompilation (`adpcm_decode_block` 0x78F80 was never rewritten in `../src`), with the step table taken from the image at `0xDD8A8` |

```bat
:: a menu effect, an 8-bit one and the voice, mixed headless into WAVs
bin\Release\sc3_portable.exe --backend null --audio --sfx 0xF11 --seconds 3 --wav sfx.wav
bin\Release\sc3_portable.exe --backend null --audio --voice 929 --seconds 4 --wav voice.wav
:: and the music surface, which answers and stays silent in P2
bin\Release\sc3_portable.exe --backend null --audio --music 3 --seconds 1
```

```
audio: backend=capture virtual=0 records=3879 music=32 sequences slots=0 voices=0 rendered=0 sfx=0, device=capture
audio: sfx 0xF11: 56450 byte(s), 1280 ms, playing=1
audio: captured 29696 frame(s) (1347 ms), peak 11961, rms 1704
audio: wrote sfx.wav
```

The numbers are the check: `sfx.wav`'s peak of 11 961 is the record's own 23 922
through the centre pan (`× 8127/16384` = 11 866), and `voice.wav` is 39 424
samples of decoded ADPCM.  The self test pins the decoder against
`Tools/vox_extractor2/sc3devoc.py` (the FNV-1a of four decoded records) and the
bank's directory against `tools/audio_ref.py`, and the mixer arithmetically -
see `STATUS.md`.  The platform grew a device for it: SDL3 pushes into an audio
stream from `poll`, Win32 tops up three `waveOut` buffers from `poll`, and the
null backend accepts and discards so a headless run pays for nothing.

Not ported yet in this layer: the VQA **clip** player (P3 - the voice those
clips carry is already here) and the volume *screen* (P7; the three setters it
needs are ported).  Music is silent on purpose until an OPL3 core exists -
`Tools/opl3/` already renders the sequences offline.

### The composed screen (--screen)

The pieces the port has now can be put together into one frame, and this demo
does exactly that - no new module, only the ported layers:

```bat
bin\Release\sc3_portable.exe --screen --index 4 --frames 2 --dump screen.ppm
```

* background: record 4 of `STAR210.PIC` (a 640x480 story screen) through
  `init_surface` + `blit_engine`, with the record's own palette;
* a bevelled panel along the bottom through `draw_box`;
* the dialog text: record 12 of `SC3STR.DAT`, wrapped and drawn with the game's
  font inside the panel's clip rectangle;
* a ship sprite from `STAR006.PIC` drawn on top through `draw_sprite_at`.

That is 215 colours and ~186 000 pixels for the frame; the result is a frame that
looks like the game, not the game's own screen - the real screens (the orbit
view, the galaxy map, the colony) are their own modules; the orbit view is
ported and draws itself, see below.

### Ported: the GUI engine and the orbit screen

| file | what |
|---|---|
| `src/game/game_widget.c` | `gui.c` (the event dispatcher, `gui_init`, `gui_draw_all`), `guigrp.c` … `guigrp5.c` (the group stack: clamped boxes, saved screens, hit tests, titles) and **all six widget kinds**: kind 1 buttons with a picture (`widget1*.c`, draw/hit from `wip/widgwip2.c`, `wip/widg14wp.c`), kind 2 hot rectangles with a tip and a picture (`widget2*.c`, `wip/widg…`), kind 3 sliders/bars (`widget3*.c`, `wip/widgwip2.c`), kind 4 bars (`widget4*.c`, `wip/widg44wp.c`), kind 5 labels (`wset5.c`, `wip/widg55wp.c`) and kind 6 the clock (`widget6*.c`, drawn as "Day %d, %03d:%02d" from the world day and time) |
| `src/game/game_orbit.c` | the orbit view: `orbit.c` (entering a planet), `orbview.c` (open/close/redraw), `orbvbld.c` (the widgets), `orbscrl.c`, `orbcargo.c`, `orbdraw*.c` (the surface, the resource counters, the colony and dig icons), `orbcrew.c`, `orbships.c`, `orbdig2.c` and the list builders of `wip/orbviwip.c` |
| `src/game/game_plasma.c` | the planet surface: `plasma.c` (the 0x4B000 buffer), `plasma3.c` (`plasma_map_init`, 0x1EDF0), `wip/plaswip.c` (`plasma_map_generate`, 0x1E900 - the diamond-square draft `equiv.py` verified), `plasma2.c` (`plasma_map_sample`, 0x1E870) and `plaspal.c` (`plasma_map_build_palette`, 0x1E6E0), with the eight variables of the image (0x0B0D6C..0x0B0D78, 0x0E1504, 0x0B2F0C/10) bound by `plasma_init_world` |
| `src/game/game_random.c` | the game's generator: `0x061716` (the address of the state), `0x06171C` (`rand`: `s*0x41C64E6D+0x3039`, `(s>>16)&0x7FFF`), `0x061740` (`srand`) and `melee_rand` (`0x041FD0`, ../src/net.c), over the image's variable at 0x0DBCB4 |
| `src/game/game_piccache.c` | `piccache.c`: the 128-slot picture cache the widget layer loads through |

The screen is **built from the image's own templates** - `dat_0b0db4` (5 buttons),
`dat_0b0e4c` (0x44 hot rectangles), `dat_0b1644` (3 more), `dat_0b16a0` (the cargo
slider) and `dat_0b16c8` (0x11 bars) are copied straight into the widget arrays, so
the port's `struct widget*` are the image's layouts byte for byte (`#pragma
pack(1)`, and the tip pointer the image keeps at +0x12).  Drawing it needs three
things the port had to add: the base palettes (`reset_palette_lut`,
`palette_set_defaults`), the **palette-only records of the pack** (`0x2580000`, and
`0x2580001` for the plasma ramp) and the picture packs of the CD (`--data`).

```bat
:: the screen, drawn headless - the same drawing code a window runs
bin\Release\sc3_portable.exe --backend null --orbit --system 2 --claim 16 ^
    --data ..\sc3_data --frames 3 --dump orbit.ppm
py tools\ppm2png.py orbit.ppm            :: a PNG
py tools\ppm_ascii.py orbit.ppm --ink    :: the frame's structure, as text
```

What the frame carries: the HUD of pack `0x258` record 2 (its border and its two
grid lines), the lower panel filled at (0,0xF0)-(0x255,0x1E0) with its slots, the
0x44-cell grid of hot rectangles, the five buttons of pack `0xDC` at x=602 and the
planet surface.  For an **unvisited** planet that surface is the game's own
generated one: `plasma_map_init` seeds the game's C-runtime `rand` with
`current_system * 0xE1 + planet`, subdivides a 0x4B000-byte height field
(diamond-square, amplitude 56), draws each height `v` as the pixel `v/8 + 0xC0`
(indices 192..223, shaded by the temperature gradient `plasma_map_build_palette`
reads from the pack) and `../src/orbdraw.c` overlays the 13 x 25 grid - all of it
ported, so the same planet always shows the same surface.  A *visited* planet
shows picture `0x2580003` instead.  In a window the same screen is interactive:
the mouse drives the widgets, Enter starts the colony's conversation and Esc
leaves.  Still stand-ins on this screen: the planet tooltip (it belongs to the
system view) and the object amounts of the resource counters (the objects
scenario is not ported, so the image's initial values are shown).

### Ported: the system screen

| file | what |
|---|---|
| `src/game/game_system.c` | `system_view_open`/`close`/`refresh` (`../src/sysview2.c`, `svradar2.c`), the background of the system type (`../src/svdraw.c`), the planets and the turning planet under the fleet (`svdraw3.c`), the label column with its callouts (`system_view_draw_planet_labels`, decompiled), the corner marks of the hover/orbit marker (`svdraw2.c`), the radar with its orbit circles, colony dots and fleet markers (`system_view_draw_radar`, `svradar.c`, `svdraw4.c`, `svdraw3.c`'s `system_view_layout_fleets`), the picking (`svpick2.c`, `svradpl.c`) and `planet_screen_box` (`svbox.c`) |
| `src/game/game_uishade.c` | the interface's text helpers (../src `uishade3.c`): `sub_015ae0`, `sub_015b10` (a string at (x, y) in a colour), `sub_015b40` (a number at the current position), `sub_015b60` (a right-aligned number) |
| `../src/galmap.c`, `../src/sprite.c`, `../src 0x22FC0` | `system_is_navigable`, `push_draw_origin`/`pop_draw_origin` and `draw_window_separator` came with this screen |

The planet record is the one `../src/planet.h` calls `x, y, z` / `gx, gy`, but the
data holds something else there: +0x0C is the mass, +0x10/+0x14 the temperature
range and **+0x1C..+0x26 the positions on the screen and on the radar**
(`game_system.h`'s `struct system_planet` names them).  The radar's dots take the
class of the planet's colony - 10 bright green for the player's, 11 cyan neutral,
12 red enemy, 7 grey for none - and the fleet markers the side colours of
`0xB3304`/`0xB3308`.

```bat
:: the system of the reference screenshot: Helios, 11 planets in 7 orbits
bin\Release\sc3_portable.exe --backend null --system-screen 61 --data ..\sc3_data ^
    --frames 2 --dump system.ppm
:: the click a headless run cannot make: pick planet 461 and open its orbit
bin\Release\sc3_portable.exe --backend null --system-screen 61 --pick 461 ^
    --data ..\sc3_data --frames 2 --dump orbit.ppm
```

The **fleet window** is ported as well: `system_view_open` makes the command
fleet the window's fleet (`sv_window_mode` 2), `fleet_build_race_columns` with
`fleet_grid_find_slot`/`_find_row` lays its ships into the 6x5 checkerboard grid
of `0xB30BE`/`0xB30FA` (`system_view_rebuild_fleet_grid`), and
`system_view_draw_fleet_window` paints the 0x3F backing, the picture
`STAR400#1`, the hulls of `0xB38B4` (STAR400 records 2..30) and the crew label
of the player's ships.

What is left of this screen: the *interaction* of the fleet window (the marquee,
the cell selection and split/merge through `fleet_split_by_selection`), the
planet tooltip (`system_view_draw_planet_tooltip`, which lives in the screens
module), the clock widget, the sound and the transitions of the command panel
(Quadrant/Colony/Control).  In a window the screen is already interactive: the
corner marks follow the planet you click and `--pick`-equivalent clicks enter its
orbit.



### Ported: the galaxy map (the projection)

| file | what |
|---|---|
| `src/game/game_galaxy.c` | the map's geometry: `galaxy_project_stars` (0x1F820, taken from the disassembly - the map is a pseudo-3D view of the 132 stars, `r = sqrt(x*x + z*z)`, the angle `atan2(z, x)` turned by the map's own angle, `x = r*cos + 275`, `y = star.y + 0xF0 - r*sin/13`, the depth `r*sin`), `galaxy_star_depth_color` and `system_display_name` (../src/galmap.c), `galaxy_draw_star_marker` (0x1F4F0: the 3x3 "+" of an explored star), the star loop of `galaxy_map_redraw` (both branches: depth colours, or the fuel-range colours) and the rotation of `galaxy_map_update` |
| `../src/system2.c:119` | `system_distance`, the galaxy's unit of distance (the fuel range and the map's colours use it) |

The three constants of the projection are **doubles of the image** (180.0, PI,
275.0 at `0x0A61DD`, `0x0A61E5`, `0x0A61ED`), read by `galaxy_init_world` - the map
is the same shape as the original's because the formula and its constants are the
original's.

```bat
:: the map, turning; --pick 61 then enters Helios' system screen
bin\Release\sc3_portable.exe --backend null --galaxy-map --data ..\sc3_data ^
    --frames 2 --dump galaxy.ppm
bin\Release\sc3_portable.exe --backend null --galaxy-map --pick 61 ^
    --data ..\sc3_data --frames 2
```

The **statistics their labels read** are ported: `galaxy_stats_build` fills the
0x3390-byte table of `0x0E1560` (colonies per system, side and race - the group
is `2 - side`, so index 2 is the player's - their RU and the artifacts, counting
the scenario's colonies and the found dig sites), `fleet_tally_ships` gives the
ships per system, and `galaxy_toggles_all_off` + `galaxy_star_info_flags`
(`0xE1CC2..`) decide what a label shows.  The self test recounts both tables
itself from the colony list and compares them.

The **labels are drawn**: `galaxy_draw_star_labels` (0x20500, nearest first or by
distance in the fuel view) calls `galaxy_draw_star_info` (0x201B0), which puts the
system's name at (x + 8, y + 3) in the colour of the star's depth and then the
icon rows of `galaxy_star_status_rows` + `galaxy_draw_status_icon` with the
colony/artifact/ship drawers of `../src/galicons.c`.  `str_prefix_match` filters
them by the typed name, and the four filter checkboxes are widget1 2..5 of the 11
buttons in `0x0B2F64` (on until the INI file is ported); widget1 1 is the "known
systems only" toggle of `0x0B2F40`.

What is left of this screen: the icon **pictures** (`galaxy_map_load_icons`,
`../src/galload.c`: the colony/ship/artifact sprites of `0xB38A4`), the label's
panel (`sub_015170`/`sub_015450` of the shading subsystem), the fuel icons and
their colour, the fuel range ring, the route line to the star under the mouse and
the INI toggles (`../src/ini.c`).

### Started: the game's shell

`src/game/game_iface.c` has the interface's mode machine of `../src/iface.c` (mode
0 the quadrant, 1 galaxy, 2 system, 3 orbit, 4 colony, 6 fullscreen; the pending
and next pair that a mode change leaves behind, and the `interface_push`/`pop`
stack that puts a view over another), `restore_loaded_view`, and
`init_game_subsystems` (the original's start-up: the sprites of the system screen,
the planet bounds, the 26-colony/101-fleet scenario, the fleet hooks).

The clock is ported too (`src/game/game_clock.c`: `clock_reset`, `clock_pause`,
`clock_resume`, `clock_advance` - game time grows by `speed / 256` per timer
tick and the day is its high half, so a pause freezes the date without a jump
on resume).

The main menu is **not** there yet, and neither is `game_interface_loop`
(0x14940) or `interface_redraw` (which dispatches a mode to its screen handler):
that is why the screens are still opened by the driver's flags and no "New Game"
exists.

### Ported: the colony screen's widget layer

`src/game/game_colony_view.c` builds the colony screen of `../src/colview.c` +
`colview2.c` from the image's tables: the five template tables (`0x0B09BC` 5
buttons, `0x0B0C60` 7 sliders, `0x0B0B64` 6 bars, `0x0B0A54` 6 + `0x0B0B08` 3
pictures), `colony_slider_actions[7]` (each slider starts at the colony's
priority for its action), `colony_build_none_pics`/`colony_store_none_pics` by
race kind, the twelve facility icons of `facilities_kind0..3` (unlocked by
`colony_update_facility_icon`'s level rule) and the six bars
(`colony_update_sliders`).  The economy it drives was already ported and tested.

The counters are ported too (`colony_draw_counters`: population, raw, material
and the three building progresses with the image's `%`;
`colony_update_facility_numbers`: the points of the seven sliders with their
saved rectangles), and so are its **events** (`colony_view_handle_event`,
0x18310): a 0x10 redraws, 0x20 refreshes the bars, 0x400 toggles between the full
and the cheap redraw, the panel's five buttons switch the interface mode, each of
the seven sliders writes its value back into the colony's `prio[action]` and
redraws its points, and 0x40 (a facility icon clicked) re-selects it.

What is left of it: the efficiency panel and the object counts (counted), the
facility animation and `sub_015450` of the shading subsystem.

### Ported: the interface shell - `interface_redraw`, the four screens' events and the loop

The game is not a set of screens a driver opens: one loop owns an *interface
mode* and calls the screen of that mode.  That layer is in
`src/game/game_iface.c` (`../src/iface.c`, `ifkeys.c`):

| function | what it does |
|---|---|
| `interface_redraw` (0x147A0) | hands one event to the screen of the current mode (`galaxy_map_handle_event`, `system_view_handle_event`, `orbit_view_handle_event`, `colony_view_handle_event`, `interface_menu_handler`) after `interface_key_handler` has had its chance; on 0x80 it puts the clock widget on the screen, swaps the palette from black and starts the menu music, on 0x100 it pauses the clock, shuts the GUI down and enters the next mode (`dat_0aee9a`) |
| `interface_key_handler` (0x14B00) | the keys every mode sees first - the screenshot key, F1 and the help key, F2 (save), F3 (load), F5 (volume), the ICOM call, Esc -> the menu - and the **game-speed slider**: clicking the clock widget pushes the group `0x0AEEB4` with the slider `0x0AEF00` (min 1, value = the clock speed, max 4000), and its own widget event writes the speed back |
| `game_interface_loop` (0x14940) | the loop: one event at a time, a frame event every pass, the clock, the due queue events and the tooltip, plus three timers - the production and dig-site tick once a second, the galaxy map's statistics every two, and `fleet_update_all` every 500 ms (every 50 ms on the system screen) |
| `init_game_subsystems` / `shutdown_game_subsystems` (0x14890) | the GUI, the queue, the clock, the icons, the planet bounds and the 26-colony / 101-fleet scenario |

`src/game/game_menu.c` is `imenu.c`: interface mode 6, the five-button panel out of
`0x0AEF88`, with Save, Load (greyed out when no game was ever saved), Volume,
Back and Quit, the Esc confirmation and `interface_stop`.

The **four screens' event handlers** are ported with it:

| screen | handler | what the events are |
|---|---|---|
| galaxy map | `galaxy_map_handle_event` (0x20BC0) + `galaxy_map_filter_key` (0x20A90) | the compass turns the map, the star under the mouse becomes the tooltip's subject after 100 ms, a click shows the route and a second one flies the fleet there (`distance * 0x28` RU) and enters the system screen, the four checkboxes ask for a redraw, the panel's buttons 7..10 change the mode; typed letters build the name filter |
| system screen | `system_view_handle_event` (0x232F0) + `system_view_click` (`svpick2.c`) | a frame event *is* the click (the original calls the click and the refresh on every 0x400), the marquee, the fleet-window cell selection, `fleet_split_by_selection`, and the fleet or planet of the radar |
| orbit view | `orbit_view_handle_event` (0x194D0, 7780 bytes, from the draft `wip/orbevwip.c`) | the suitability bars under the mouse (`orbit_update_suitability`), a marker for a colony or a dig site on a click, the eleven refresh codes of 0x4000, the dialogs' OK/Cancel, the panel's buttons and every slider's arithmetic |
| colony screen | `colony_view_handle_event` (0x18310) | see above |

```bat
:: the game's own loop, headless: it starts on the galaxy map by itself
build\win32\bin\Release\sc3_portable.exe --backend null --play --data ..\sc3_game ^
    --frames 4 --dump play.ppm
```

What it prints is the chain the loop walked: `screens entered: galaxy 1, system 0,
orbit 0, colony 0, menu 0`, and the frame it leaves is **byte identical** to
`--galaxy-map`'s.  In a window the same loop is the game: the panel's buttons move
between the four screens, Esc opens the menu and its Quit leaves.

Still stand-ins, all counted in `game_hooks.c` (**15** of them): the volume
control, the player configs, the status bar.  (The help screens are ported now,
`game_uihelp.c`, and F1/F4/0x186 play a real list; the melee's set-up
screen `hyper_melee_screen` is ported now, so a battle can be fought from the
menu; the plot itself is ported, so the story no longer stops after its first
act, and the two endings are ported too - the game-over screen and the credits;
LEGEND.INI is ported, `game_ini.c`.)  The start-up menu, the encounters, the sound
and the movies have since become real - see their own sections.

### Ported: the movies

| file | what |
|---|---|
| `src/format/sc3_qvideo.c` | the `.Q` frame decoder: the container (26-byte header, chunk stream `{u16 op, u16 lo, u16 hi}`), the **11-site FSM** of `q_frame_decode` (0x75E60) with its per-site handler tables, the packed cell counter, the 4x4 cells and the pattern table.  A port of `Tools/sc3_formats/q_decode.py`, which is itself a port of the machine code verified against it in an emulator |
| `src/game/game_movie.c` | the player of `../src/qmovie.c` (open, the chunk loop where `op 9` is the never-shown base, the viewport, the pacing), `show_message_by_id` with its 24-entry message table and the two fades of `../src/msgshow.c`, and the dialogue's talking-head clips of `../src/dlgclip.c` |

```bat
:: a clip, frame by frame with a hash each, and one frame as a PNG/PPM
bin\Release\sc3_portable.exe --qmovie ..\DOSBox-X\sc3_run\Q\STAR129.Q --index 0 --dump clip.ppm
:: a movie of the film library, with its soundtrack, in a window
bin\Release\sc3_portable.exe --movie 903 --data ..\DOSBox-X\sc3_run
:: the game itself: the story's message movies play as New Game's beats arrive
bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --data ..\DOSBox-X\sc3_run --frames 30
```

The evidence is the CD's own film library: the port decodes **519 files, 17 403
frames** and every frame it hands out is byte-identical to the reference decoder
(and the reference to the game's own code).  `--play` with the film directory
present shows the story's messages - the run above counts **90** of them
(`game_movie_message_calls`), where before P3 they went nowhere.

Not ported yet in this layer: the intro **playlists** the original drives from
`main` (923 -> 924 -> 925) and the prologue's six movies in their order - the
port plays any movie on request and the story's messages as the plot raises
them.  `portable_docs/MOVIE-SOURCES.md` lists the deviations (the whole file in
memory, the pace without the lag estimator, the clip switch).

### Ported: the orbit view's nine dialogs

`src/game/game_orbit_dialogs.c` is everything the orbit screen raises when a
widget is clicked - and what `orbit_view_handle_event` has been waiting for:

| function | origin | dialog | what it builds |
|---|---|---|---|
| `orbit_transfer_click` | `orbdlg2.c` | - | the three transfer buttons: 0 the RU transfer, 1 closes, 2 the crew transfer |
| `orbit_open_ru_transfer` | `wip/orbtrwip.c` | 1 | the colony's material against the ship's RU, one slider |
| `orbit_close_transfer` | `orbtrans.c` | - | drops the button's highlight |
| `orbit_open_crew_transfer` | `wip/orbtrwip.c` | 3 | the colony's and the dig site's crew, one slider each |
| `orbit_action_click` | `orbdlg3.c` | - | a crew slot: a race's crew (5), a new colony (8) or a new dig site (9) |
| `orbit_open_crew_transfer_race` | `wip/orbopwip.c` | 5 | one race's crew across its colony, its dig site and up to eight ships |
| `orbit_open_create_colony` | `wip/orbopwip.c` | 8 | a colony founded at the marker, its crew and material |
| `orbit_open_create_dig` | `orbdig.c` | 9 | a dig site's crew |
| `orbit_open_starbase_upgrades` | `orbupg.c` | 7 | ten upgrade rows (icon, status, cost, disabled when unaffordable) plus a scroll bar |
| `orbit_open_ship_crew` | `wip/orbdlgwp.c` | 6 | a hull's crew against its race's pool |
| `orbit_open_site_transfer` | `wip/orbopwip.c` | 10 / 11 | the colony icon or the dig site icon on the surface |
| `orbit_object_menu` | `wip/orbopwip.c` | - | the pop-up menu of a cargo object's four verbs |

Each one writes real values into one of the nine **template tables of the image**
(0x0B1994 "Resource Units Transfer" … 0x0B2D94 "Dig Transfer": a group descriptor
plus its widget1/2/3/5 rows, 0x0B1994 to 0x0B2F08, with the image's own strides
and the two-byte holes), pushes the group and lets the event handler take over.
The group's `title` is a *virtual address* of the image, so it is relocated to a
host pointer once at bind time.

```bat
:: the colony transfer of a colony that stands on Helios 3, drawn headless
build\win32\bin\Release\sc3_portable.exe --backend null --orbit --planet 461 ^
    --orbit-dialog 10 --data ..\sc3_game --frames 2 --dump colony_xfer.ppm
py tools\ppm2png.py colony_xfer.ppm
```

The frame carries the group's bevelled panel (the shading subsystem's
`sub_015170`/`sub_015210`), its title and its six icons, two sliders and six
counters.  (The screenshots this file used to point at under `shots/` are not
shipped with the code: they are frames of the game's own art.  Regenerate any of
them with `--dump`, e.g. `--orbit --orbit-dialog 10 --dump t.ppm`.)

What is NOT there: the four **verbs** of an artifact.  `orbit_object_menu` reads
them out of the object record (+0x12 - four code addresses of the 75-function
artifact module at 0x29C60-0x2B4C0: examine, talk, use, jettison, repair, serum,
revive, transport …) and calls them with 0 for the label and 1 to run them.  The
port keeps the menu's geometry, its modal `ui_get_event` loop and the
capture/restore of the screen under it - and, since the artifact module is ported
below, the entries are real.  Only a verb's *mode 1* that opens a conversation
still needs the interactive screen: walking a dialogue tree is the dialogue
engine's job, and that is where `--dialog` proves it.

### Ported: the artifact verbs

`src/game/game_artverbs.c` is the artifact module of `../src/artverb1.c` +
`artverb2.c` + the draft `wip/artmmrn.c` - **75 functions, 0x29C30-0x2B52F**:

| what | examples |
|---|---|
| the "examine" verbs | `obj_verb_icom_examine`, `obj_verb_ebon_hinge_examine`, `obj_verb_thresher_examine`, `obj_verb_sheath_examine`, `obj_verb_flange_examine`, `obj_verb_crystal_examine`, `obj_verb_collator_examine` |
| assembly and repair | `assemble_sentience_collector` (four parts into one), `repair_ultron`, `obj_verb_ultron_fix`, `ultron_repair` |
| the devices | `artifact_activate_mmrnmhrm_device`, `artifact_power_toggle`, `artifact_launch_larvacide`, `artifact_use_serum`, `artifact_revive`, `artifact_jettison`, `artifact_transport_ortog`, `artifact_transport_to_surface`, `artifact_discharge_sentience`, `artifact_skim_rainbow_world` |
| the queries every object shares | `artifact_examine_effects` (the 20-entry effect table at `0x0B5A18`), `artifact_research_at_colony` |

A verb takes a **mode**: 0 asks whether it can be done and returns the text of its
menu entry (a leading `!` marks it disabled, NULL means no entry), 1 does it.  The
object table keeps four **code addresses** per record (`+0x12..+0x21`); the port
keeps the addresses and looks them up in `art_verbs[]`, which is the same shape
the dialogue layer uses for its callback tables - so nothing of the DOS image is
ever called.  All **70** addresses the 123 objects hold are answered, and the self
test walks every one of them.

What a verb touches is the image's own `_DATA`: the object table, the fleets, the
colonies, the race flags, the story flags at `0x0B4883-0x0B490A` and the texts
from `0x0A7118`.  The neighbours a verb calls into - the status bar - is not
ported (the game-over screen is: `game_gameover.c`), and the three story
functions the queue schedules (`sub_012960`, `sub_0122d0`, `sub_012cd0`) are
ported too, in `game_story.c`.

Two places read through a pointer the original does not test for NULL
(`artifact_activate_mmrnmhrm_device` walks all 1028 planets and reads
`colony_find(n)->side`); the port guards them and says so in the file.

### Ported: the save file

`src/game/game_saveload.c` is `../src/savegame.c` plus the chunk writers and
readers of `savechunks`/`loadchunks` - `save_game`, `load_game`, the two
primitives `save_write_raw`/`load_read_raw`, and the eleven `save_chunk_*` /
`load_chunk_*` pairs:

| chunk | what it holds | bytes |
|---|---|---|
| GOLB | the 159 mutable globals named by the `{pointer, size}` table of the **code** object at `0x28AFC` - nothing here needs to know which global is which | 323 |
| DIAG | the dialogue flags (`game_dialog.c`) | 8736 |
| QUEU | the 32 scheduled events (`game_queue.c`) | 260 |
| SYST | three 2-byte fields of every 132-byte star system | 792 |
| PLAN | the flags of every 1028 planets | 2056 |
| RACE | five bytes of every 29 races | 145 |
| OBJS | eight bytes of every 123 objects | 984 |
| DIGS | twelve bytes of every 28 dig sites | 336 |
| COLO | the colony count, the records and the colony clock | 4+26·0x50+4 |
| FLEE | the array size, each used fleet's record (with its two callbacks stored as code offsets), then each ship | 6666 |
| stamp | `0x42861537` | 4 |

There are **no tags and no lengths in the file**: the order *is* the format, which
is why the numbers above are pinned by `test_saveload` against the retail
`RESTART.DAT`.  The "header" chunk the decompilation shows is the netplay transfer
buffer at `0x0B0004`; the retail build has none, so the file starts with GOLB and
`save_chunk_header` writes nothing.

Two things cannot survive a round trip, because they are *code* addresses of the
original while the port's are host functions: the queue's scheduled callbacks and
the fleet callbacks (`+0x23`/`+0x27`, stored as an offset from `0x010010`).  Both
are written as 0 and restored as NULL - except the two the scenario installs,
`sub_011e70`/`sub_011e80`, which are recognised by their offset and re-bound, so a
save from the retail game keeps them.

### Ported: the start-up menu

`src/game/game_menubar.c` is the menu the game opens with - `../src/mmenu.c`
(`main_menu_loop`, 0x30A10-0x30ECF), `menu.c` (`ui_main_menu_draw`,
`player_category_from_device`), `wip/menuwip.c` (`ui_main_menu_setup`),
`uilabel.c`, `uiframe.c`, `uihilit.c`, `uitip.c`/`uitip2.c`, and
`ui_widget_draw`/`_set_label`/`_run_button` (0x30360-0x303EF), which only the
decompilation has:

| what | where |
|---|---|
| the widget bar | `struct ui_widget` - 0x1D bytes, x/y/h/w then enabled, the fill colour and the frame's two, an empty byte, the label pointer and the tooltip pointer. The image keeps it at 0x0E5894; the port keeps a host array, because both pointers are host pointers |
| the five entries | HyperMelee, Start new game, Load a game, Credits, Quit - x `0x259`, y `0x121 + 0x26·i`, 0x24 by 0x24. The label of each is the **empty string**: the names are painted on the background pictures (pack 0 records 1 and 2, a 42x480 bar at x 598) and the text the player reads is the *tooltip* |
| the drawing | `ui_widget_draw_frame` (the fill and the bevelled frame with two white corner pixels), `ui_widget_draw_label` (centred, a 0xD5 shadow then the colour), `ui_widget_highlight` (0x1E for the entry that was current, 0xC for the new one) and `ui_widget_run_button` (capture the entry, draw it one pixel down and right while the mouse is held, put it back on release, and answer whether the press and the release landed on the same entry) |
| the tooltips | after 1000 ticks of hovering, the entry's tooltip is boxed under the mouse in 0x0E with black text; the piece of screen is captured first, so erasing it is a blit |
| the loop | arrows and Enter move and press (skipping a disabled entry), Esc is Quit, F1 and `0x186` open help screen 8, `0x1FF` is the screenshot key.  New Game and Load call `init_game_subsystems`, `read_picture_header(2)`, `load_game("RESTART.DAT")` (or the load dialog), the story prologue and `game_interface_loop`; Quit leaves |
| the device | `player_category_from_device`: 1-3 human (0), 4 remote (2), 5-7 computer (1).  The BIOS joystick probe has no meaning here, so a device of kind 2 falls back to the keyboard |

`--play` starts here now (the original's `main()` ends in `main_menu_loop`), and
`--menu-choice N` presses an entry for a headless run:

```bat
sc3_portable.exe --backend null --play --data ..\sc3_game --frames 4
sc3_portable.exe --backend null --play --menu-choice 1 --data ..\sc3_game --frames 6
```

The second one is New Game: it loads `RESTART.DAT` (26 colonies, 98 fleets, 256
ships) and runs the adventure.  Load needs a `*.SAV`: the CD ships a few next to
the game, and an installation without one greys the entry out - that is
`any_save_file_exists`, answered by the ported save-file layer.

Ported: the melee's set-up screen is the menu's first entry now (`hyper_melee_screen`,
0x36E40 - `game_melee_hm.c`, with the menu bar and the fleet editor behind it), the
credits (`game_credits.c`), LEGEND.INI (`game_ini.c`) and the help screens
(`game_uihelp.c`).  Not ported:
`load_player_configs` (0x2EF20, the player configuration files: the port assumes
both players are on the keyboard, which is what a fresh installation is), the
volume screen, and the INI's path keys into the asset layer.  New
Game's whole plot *is* ported below.

### Ported: the help screens

`src/game/game_uihelp.c` is `../src/uihelp.c`, `uihelp2.c` and `uihelp3.c` - five
functions, SC3.EXE 0x16B90-0x1716A, all five `equiv.py`-equivalent (300 runs):

| function | address | what |
|---|---|---|
| `sub_016b90` | 0x16B90 | one picture over the whole screen; `-1` is a black screen with the 0xD20000 palette |
| `ui_draw_help_frame` | 0x16BE0 | one page: the black box and its 0xE border, the optional title (`"%s\n\n"`), the wrapped text, and the arrow of a `0xF000` flag |
| `ui_wait_key_or_timeout` | 0x16EE0 | wait for a key or a click, or `t` ticks (0 = no limit) |
| `ui_play_help_pages` | 0x16F40 | the page loop: kind 1 a picture, 2 a framed text (which waits `strlen * 20` unless the 0x800 "no pause" bit is set), 4 a pause, 8 the "Click the mouse or press any key to continue..." prompt; Esc leaves |
| `show_help_screen` | 0x17060 | the screen over a copy of what was there: `clock_pause`, `capture_rect`, the pages, `draw_sprite` the copy back, `clock_resume` (all but modes 6, 7 and 8) |

The pages are the image's own: eight lists, **174 pages**, `0x0AF0B8` … `0x0AFFB0`
(see `game_uihelp.h`), chosen by the mode the two help keys pass - `1` the
quadrant/system help (0x37 pages), `2` the system interface (0x24), `3` the orbit
(0x2D), `4` the colony (0x1E), `6` the controls, `7` "STAR CONTROL 3 HELP", `8`
"MAIN MENU HELP", `9` "HYPER MELEE HELP".  A mode with no list (0 and 5) plays
nothing, as the original's jump table does.

```bat
:: the main help, page by page, in a window (Esc leaves)
bin\Release\sc3_portable.exe --data ..\sc3_game --help-screen 1
:: page 1 of it, drawn headless and dumped as a PNG
bin\Release\sc3_portable.exe --backend null --data ..\sc3_game ^
    --help-screen 1 --help-page 1 --frames 60 --dump help.ppm
py tools\ppm2png.py help.ppm
```

The self test decodes all 174 pages out of the image's bytes, compares them with
the port's packed record field for field, and then plays every list twice: once
headless (no pump - every wait ends at once) and once with a key pressed for
every wait, so the page loop, the kinds and the Esc are all covered.

### Ported: the plot, all of it

`src/game/game_story.c` is `../src/story.c` **and** `story2.c` … `story8.c` -
**123 functions, 0x10320-0x12D3F** - the callbacks of the event queue and the
handlers the plot's fleets report through: the 25 of `../src/story.c`, the 96 of
`story2.c` … `story8.c`, and the two drafts of `../src/wip/storywp2.c`
(`sub_011f80`, `sub_011fb0`, which belong between them).  A queue callback
returns the days until it should run again (0 = the next day, -1 = leave the
queue):

| what | functions |
|---|---|
| the prologue | `sub_010320` - the six introduction messages, `set_viewport(0, 0x50)`, and seven events at 0, 0, 1, 2, 20, 30 and 100 days.  New Game calls it right after `RESTART.DAT` loads |
| the first contact | `sub_0103e0` (race 0x0B, node 0xD00: "Moo- moo- moooooo are you?"), `sub_010400` (a race-4 ship into system 0x3D), `sub_010470` (one on planet 0x1F1, every 20 days, created only if it is not there) |
| the nine races | `sub_0104e0` (are the nine of `0x0AE578` met), `sub_010510` (the ticker that reminds the player every fifteen days), `sub_010450` |
| the raid | `sub_0105a0` (three race-0x1A ships at the richest hostile colony), `sub_010660` (arrive: half its production moved to planet 0x324, the distress line composed, node 0xD14), `sub_010720` (meet: the race-0x1A encounter, or an automatic battle) |
| the rainbow worlds | `sub_010820` and `sub_010bf0` - the two orbit hooks: a marker may not be dropped on any of the nine, and the dialogue that says why starts instead |
| the rest of act one | `sub_010780` (the arrive hook), the five-line chain `sub_010a40`…`sub_010b80`, `sub_010bc0` (a line and artifact 0x5B), `sub_010c50`/`sub_010ca0` |
| **act two** (`story2.c`, 0x10D00) | `sub_010d00` - the day-100 event: system 0x5E is wiped and three chains start (`sub_011030`'s five races, `sub_010df0`, `sub_010e20`), with `sub_010e50`/`sub_010ec0`/`sub_010f00` moving a race-0x11 ship to found a colony, the battle challenge and the ICOM game over |
| **act two** (`story3.c`, 0x11270) | system 0x2D's own chain (`sub_011140`, `sub_011270`'s eighteen ships, `sub_011410`) and `sub_011480`, which starts the plot's second half: **seventeen events** between one and 230 days out, `sub_0115c0` (every hostile fleet that waits follows the player's), `sub_011650`/`sub_0116b0`/`sub_0116d0` (race 0x16's artefact), `sub_0117b0` (race 7 joins the player's fleet), `sub_011840` |
| **act three** (`story5.c`…`story7.c`) | the systems 0x75/0x83/0x5C chains (`sub_012040`, `sub_012b10`, `sub_012be0`), the fleets the plot creates (`sub_012960`'s twelve race-0x11 ships, `sub_011ad0`'s six race-4, `sub_011960`'s second raid), the colonies it takes (`sub_011d40`, `sub_011a30`, `sub_012a30`), the races' industry rates (`sub_011890`, `sub_012250`, `sub_0122d0`), and the two endings (`sub_012c90`, `sub_012cd0`) |
| the three fleet hooks | `sub_012850` (the player's fleet refused by system 0x83 without a race-0x14 ship), `sub_011bc0` (a fleet entering a system), `sub_012520` (the race-0x1A/0x1B meeting, or an automatic battle) |

`init_game_subsystems` installs the six hooks the way `../src/iface.c:280-286`
does: `sub_012850`/`sub_011bc0`/`sub_012520`/`sub_010780` as the fleets' four,
and `sub_010bf0`/`sub_010820` as the orbit view's two.  The plot's state is the
image's own flag bytes (`0x0B4856`, `0x0B486C`…`0x0B492B`), so a save and a
dialogue slot see the same bytes.

With it come two more modules:

| file | what |
|---|---|
| `src/game/game_battle.c` | `battle_autoresolve` (0x2CC00) and `battle_duel_round` (0x2CDA0) of `../src/battauto.c` + `battduel.c` - the two fleets fight over the image's 29 x 29 matrix at `0x0C0B68`; the player's own battle (mship*.c) is a different subsystem |
| `game_colony.c` | `planet_richest_owner` (0x2B830): the side of the colony with the most resource units in a system |

What the plot still leans on and the port does not have is the *presentation*:
the status bar (`show_message_by_id` is ported - the message movies play, and the
two endings are ported too, `game_gameover.c` / `game_credits.c` - but the bar of
text is not), so a story event runs, sets its flags, schedules its next chain and
composes its line.

### Ported: the endings (P7)

| file | what |
|---|---|
| `src/game/game_gameover.c` | `../src/gameover.c` (0x601B0-0x602A0): the 22 game-over texts (`game_over_messages` at 0xDBC24, "Something went wrong..." as the fallback) and the screen - the menu music, the palette faded to black (`fade_out_palette`), picture 1, the text in a 0x50,0x78-0x230,0x140 context, a key and the interface stopped.  The artifact verbs, the dialogue's `dialog_end_game_over` slots and the plot's `game_over_show(7)` end here |
| `src/game/game_credits.c` | `../src/wip/halfswip.c`'s `sub_013ff0` (the credits) and `../src/halfspr.c`'s `sub_013df0`/`sub_013f60` (a sprite at half size, a colour faded in) with 0x13FB0 `palette_set_black`: the 0x110 entries of 0x0AE82C - pictures in the four corners at 0x0AE80C, titles, and lines whose colon splits the name from the role - the CD's four voice-overs in the slow call, and any key or click leaves |
| `src/game/game_ini.c` | `../src/ini.c` (0x6246F-0x62C26): LEGEND.INI's parser ("KEY value value ...", the command line's overrides searched first), its reader (`ini_get_fallback`) and its writer (`ini_set`/`ini_delete`/`ini_save`), over game_files' path handles.  The melee's `PLAYERn=` lines go through it and the INI is read from the game directory at start-up |
| `src/game/game_trace.c` | the state trace of the differential oracle (`portable_docs/ORACLE.md`): `--trace FILE` writes one line per frame - the RNG value, the interface mode, the melee's object hash - and `tools/oracle/compare.py` finds the first record where two runs differ.  It is how the `--loop` non-determinism was chased to an out-of-bounds sprite read |
| `src/game/game_uihelp.c` | `../src/uihelp.c`, `uihelp2.c`, `uihelp3.c` (0x16B90-0x1716A, five functions, all `equiv.py`-equivalent): the 174 help pages of the image's eight lists, the framed text with its title and arrow, the picture page, the key/pause waits, the "press any key" prompt and the screen that plays a list over a copy of the frame.  `--help-screen N` draws any of them |

The self test drives both headless: the 22 texts and the fallback, the credit
table (its one 4-byte field is a text address for kinds 4/5 and a picture id for
kinds 0-3), the four corner positions, a colon line, the palette fade and the
"no pump, no wait" rule.

### Ported: artifacts, resources and dig sites

| file | what |
|---|---|
| `src/game/game_objects.c` | `objects.c` (the 123-object table, `object_kind_of_res`/`object_of_kind`/`res_of_object`, `res_object_available`, consume/mark/assign, the pool, research points, RU), the **53 per-ship-class stat functions** `res_dispatch`/`res_handler` dispatch to, and the dig sites (`digsite.c`, `digreset.c`, `digbegin.c`, `digsave.c`, `wip/digwip.c`) |

`res_dispatch(class, arg)` is the crew of a ship class: in the original each class module ends with a tiny function returning a constant (`chmmr3.c` > 0x2A, `w4c5f0.c` > 0x14, `w521d0.c` > `a ? 0x1E : 0x14`, ...).  All 53 are reproduced, so `fleet_add_ship(..., -1)` now gets a real crew instead of 0, and the colonies build real ships.

The scenario now produces **101 fleets and 259 ships**: 47 fleets of the table, three ships at each of the 26 colonies and one guard at each of the 28 dig sites (the guards appear only once `digsite_find_by_planet` is real).

### Ported: colonies and the economy

| file | what |
|---|---|
| `src/game/game_colony.c` | `colony.c`, `colclear.c`, `colcreat.c`, `colflag.c`, `colhost.c`, `colpick.c`, `colprod.c`, `colrate.c`, `colrate2.c`, `colact.c` and the drafts `wip/colwip.c` (`colony_find`, `colony_create`, `colony_pick_action`): the growing 0x50-byte records, the 12 actions, priorities, rates, costs, apportioning the population and the production tick |
| `src/game/game_hooks.c` | the calls into the subsystems that are **not** ported yet (the volume control, the player configs, the status bar). Every stand-in records what it was asked, so a test can tell "not ported" from "not called". The random generator used to be one of them; it is ported now (`src/game/game_random.c`), because it turned out to be the C runtime's `rand` over a variable of the image |

The tables come from the image as well: `build_table` at `0x0C1024` (12 Г— 10:
max level, base cost, step, default priority), `colony_init_table` at `0x0C10DC`
(26 Г— 10), `colony_schedule` at `0x0C10AC` (the four phase orders), plus
`orbit_planet`, `world_time`, `colony_time`, `colony_dt` and `colony_phase`.

```bat
bin\Release\sc3_portable.exe --colonies
```

```
starting colonies: 26
  Helios 3         planet  461  race 10  side 0  pop 200  at 330,380
  Goshen 4         planet  426  race 22  side 0  pop 200  at 320,390
  Izanagi 5        planet  532  race 27  side 1  pop 120  at 330,320
production periods (1500 ticks each, orbit planet Helios 3):
  period  phase     raw  material      RU   population
       1      1    3835       625       0         3090
       2      2    7670      1250       0         3090
collected: RU 104, research 0
```

The RU column of the colonies stays 0 because the orbited colony hands its RU to
the player's pool every period (`colony_collect_ru`) — that is what the
`collected:` line shows.

The self tests pin the tables against numbers read independently from the same
`SC3.EXE`, the state of the 26 colonies the scenario creates (planet, race, pop,
the levels a new colony gets, the priorities from `build_table`), the cost
function including its two exceptions, `colony_apportion_points` on a hand-built
colony (the expected points are computed from the real table), the rate setters,
one production period (the refinery turns raw material into material and the
building action spends it) and determinism across two identical runs.

### Ported: the text database (`SC3STR.DAT`)

| file | what |
|---|---|
| `src/format/sc3_strdat.c` | the container (`segments`, per-segment string counts and sizes, the packed-size table, the Huffman tree `mtab`, the dictionary `otab`/`strtab`) and the token loop; a port of `Tools/sc3_formats/sc3str.py` |
| `src/game/game_text.c` | `text_get`: an id `0xF0ffffnn` is segment `ff`, record `nn`; decompressed texts go into the original's 0xC00-byte cache with its 32 age records |

**Verification**: `--dump-strings` writes all 6 249 strings, and the file is
byte-identical to what `py Tools/sc3_formats/sc3str.py dump` produces from the
same `SC3STR.DAT` (same SHA-256 after normalising the dashboard's CRLF/LF - the
C dump writes LF). The self tests additionally pin record 0/1/2 lengths and
hashes, the table sizes (510 tree entries, 256 dictionary entries, 1 883
dictionary bytes), that a plain pointer passes through `text_get` untouched, that
a repeated id hits the cache, and that 400 lookups through the small cache never
fail or overrun.

`draw_text` draws a single line and clips at the right edge, exactly like the
original's function; wrapping, paging and buffered output are the text context
layer's job - see the next section.

`sc3_portable --info` on your own copy prints the image the port will run on:

```
sc3_game/SC3.EXE: code 010000-091935 (530741 bytes), data 0A0000-11DAB0 (514736 bytes),
entry 066A8C, 19225 fixups (0 rel32), 0 skipped, 0 bad
```

## Build

### Windows, 32-bit (primary target)

Visual Studio 2022/2026 with "Desktop development with C++" and CMake в‰Ґ 3.20.

```bat
build_win32.bat            :: Debug
build_win32.bat Release    :: Release
build_win32.bat test       :: Release + ctest
```

or the same through presets:

```bat
cmake --preset win32-vs18
cmake --build --preset win32-vs18
ctest --preset win32-vs18        :: or win32-vs17 for Visual Studio 2022
```

The script uses the **Visual Studio generator with `-A Win32`**: it needs no
`vcvarsall` shell, and it tracks header dependencies itself. Output lands in
`build/win32/bin/<Config>/`.

**Ninja on a localised Visual Studio does not track header dependencies.** Ninja
parses MSVC's `/showIncludes` lines, which are printed in the installed
language; this machine has only the Russian resources, so with Ninja a change in
a header rebuilt **nothing**. If you prefer Ninja, install the English resources
or stay with the Visual Studio generator (the default here). `-DVSLANG`/`set
VSLANG=1033` works only when those resources exist.

### Why 32-bit is not negotiable

The data object taken from `SC3.EXE` after relocation holds 32-bit offsets and
**1 461 function pointers in 179 tables**. With 64-bit pointers the layout of the
game's data changes and the pointers stop meaning anything, so `SC3_32BIT=ON` is
the default and CMake refuses a 64-bit target with an explanation. Pass
`-DSC3_32BIT=OFF` only to experiment with the parts that do not touch game data.

### Two compiler flags that are part of the contract

| flag | why |
|---|---|
| `-funsigned-char` / `/J` | wcc386's `char` is unsigned; reconstructed code depends on it (`movsx` vs `movzx` decisions). `sc3_types.h` has a `_Static_assert` that fails the build if it is missing |
| `-std=c11` (`/std:c11`) | 32-bit `int`, fixed-width types; no compiler extensions |

### SDL3 — enabled, and the default backend

SDL3 (zlib licence) is the cross-platform backend. It is **working**: the port
was built against the official `SDL3-devel-*-VC.zip` package (SDL **3.4.20**,
unpacked in the repository as `../SDL3-3.4.20`), compiled with MSVC x86 `/W4`
without a single warning, and it renders frames that are **byte identical** to
the Win32 backend's (same SHA-256 of the dumped frame).

How it is found — no option needed in the normal case:

1. `src_portable/third_party/SDL3/` (a package unpacked inside the project), then
2. any `../SDL3-*/` folder next to the repository (this is where
   `SDL3-3.4.20` lives), then
3. `-DSC3_SDL3_DIR=C:/deps/SDL3-3.4.20` for anything else.

`build_win32.bat` performs that search itself and prints what it found; CMake
then reports `sc3: backend sdl3 ENABLED (SDL3::SDL3)` and `sc3: default backend
sdl3`, and copies `SDL3.dll` next to the executables after every build.

```bat
sc3_portable.exe                      :: sdl3, the default now
sc3_portable.exe --backend win32      :: the dependency-free backend
sc3_portable.exe --backend null --frames 30
```

The SDL3 package is third-party and **not committed** (`SDL3-*/` and
`third_party/` are gitignored, like every other vendored-then-excluded file in
this repository). To restore it on another machine, drop the same zip in place.

With SDL3 the project is no longer Windows-only in principle: the `sdl3` backend
is the piece that also works on Linux and macOS, where `–-backend win32` does not
exist. On those systems a distribution package (`libsdl3-dev`) is enough.

### Linux (optional, untested)

```bash
sudo apt install gcc-multilib cmake ninja-build libsdl3-dev
cmake --preset linux-x86
cmake --build --preset linux-x86
ctest --preset linux-x86
```

## Run

```bat
:: self tests (the data layer is skipped when no SC3.EXE is found)
bin\sc3_portable.exe --selftest

:: describe your SC3.EXE
bin\sc3_portable.exe --info
bin\sc3_portable.exe --info --exe "D:\SC3\sc3_game\SC3.EXE"

:: the demo frame loop: 640x480, 8-bit palette, starfield, a ring drawn with
:: the game's own 16.16 math; arrows move it, mouse moves it, Esc quits
bin\sc3_portable.exe --backend win32 --scale 2

:: headless: N frames, no window (used by CI and by the ctest smoke test)
bin\sc3_portable.exe --backend null --frames 30

:: the battle (P4 + P5): an AI-vs-AI fight with two generated fleets of two ships
bin\sc3_portable.exe --melee --autoplay 3000 --fleet 2 --seed 1234 --data ..\sc3_game --frames 1
::   -> melee: autoplay: 2119 frame(s), over, winner 1, 2 object(s)   (twice the same)
:: two named classes, 100 frames, the frame dumped as a PPM
bin\sc3_portable.exe --melee --scenario 0 --steps 100 --data ..\sc3_game --frames 1 --dump f.ppm
:: the game's own battle wrapper (P6): rounds, frames, the hot keys, the pacing,
:: and the ship-select screen the launch asks (every ship launch goes through
:: it, as ../src/wip/mlaunwip.c does) - one battle runs to its end (the frame
:: count is the machine's: it printed 2816, 2302 and 9810 in different sessions,
:: so the *trace* is the oracle - see STATUS.md's trap and ORACLE.md);
:: the set-up screens it needs are P6's next slices
bin\sc3_portable.exe --melee --loop --fleet 2 --seed 1234 --data ..\sc3_game --frames 1
```

`SC3_ROOT` works like in the rest of the repository: point it at the directory
that contains `sc3_game/SC3.EXE`.

## Tests

`sc3_tests.exe` (same checks as `--selftest`; 2422 checks of the game layer)
verifies, among others:

* **the ported game layer (2422 checks)**: surfaces and the memory handles behind
  them, the clip rectangle, `fill_rect`, `draw_line` (horizontal, vertical,
  diagonal and the general Bresenham — a shallow line draws `dx + 1` pixels and
  may stop one row short of the endpoint, as the original does), `draw_circle`,
  `draw_box` (light edge 15, dark edge 6, `box_face` inside), `xor_rect`,
  `replace_color_rect`, the four draw modes, `blit_engine` incl. the transparent
  mode, `blit_raw`, `scroll_rect`, and that nothing is left allocated afterwards;
* **fonts**: `STAR000.FNT` and `STAR002.FNT` load with the expected header, the
  width-table and bitmap hashes match the Python reader, `char_width`/`text_width`
  match it for every character, and **the glyph 'A' drawn on the screen hashes to
  the value an independent Python simulation of `draw_glyph` produces**;
* **the text database**: `SC3STR.DAT` opens with 1 segment / 6 249 strings and the
  expected table sizes, records 0–2 match the Python reader's lengths and hashes,
  `text_get` resolves ids, caches repeats and rejects out-of-range ids;
* **the text contexts**: the state a push leaves behind, the cursor advance
  against `text_width`, the line breaks of `text_context_write` against
  `text_wrap_height`, tabs, margins and indentation, the buffered unfinished word
  and its flush, the `- MORE -` pause, `text_printf` and its padding, the panel's
  border/interior pixels and `activate`'s repaint — and that the five strings the
  layer draws are the game's own bytes at `0x0AC4A8`-`0x0AC4C8`;
* **the dialogue tree**: the three counters of the image (3501 nodes, 1430 lists,
  667 dynamic handlers) and the bounds they give, six records read out of the
  tables (portrait, text id, next, the first answer's target), `choice_follow` on
  every kind of transition, the flag bytes (which start at 1), the texts resolved
  through `SC3STR.DAT` against the records the text test uses, the race/portrait/
  clip tables, `dialog_say_line`'s panel and its restored rectangle — and then a
  whole conversation walked from node 0, which must mark the nodes and answers it
  visited as asked;
* **the world model**: the race table, the system
  names and planet counts, the moon bit and `planet_format_name` for five planets,
  the id remap table, the 1028-planet bounds scan and that the flags are writable;
* **colonies and the economy (373 checks in the game layer)**: the build and
  scenario tables, the 26 starting colonies, the cost function, the apportioning,
  the rate setters, a production period and determinism across two runs;
* **fleets and ships**: the scenario's 73 fleets and 231 ships, fleet 0 moved into
  system 0x3D by `fleet_enter_system`, the three ships at a colony carrying its
  race, the tally per side and system, split by race, transfer, removal destroying
  an empty fleet, and `fleet_get_or_create` reusing a fleet of the same side;
* **sprites**: a single sprite from `STAR006.PIC` (size, unpacked flag, pixel
  hash, and the hash of the same frame after `draw_sprite_at` put it on the
  screen), a 17-frame `load_sprite_sequence` from `STAR210.PIC` (two frame hashes,
  `next_sprite_frame` walking and wrapping), the pack cache being re-entered, and
  that no asset handle is left open at the end;
* **the picture path, against the Python reference**: `STAR000.PIC` parses to 140
  records with the expected offsets and sizes, and record 1 (640x480) and record 2
  (42x480) decode to pixel and palette hashes **identical to those
  `Tools/sc3_formats/pic.py` + `lzhuff.py` produce** from the same file — that is
  what proves the C decompressor is the same codec and not merely something that
  produces pictures;
* `fixmul` against the rounding of the original `imul/shrd/adc`, including
  20 000 pseudo random inputs;
* `fixsqrt` against the invariant of the original 44-byte assembler blob:
  `fixsqrt(s) == 256 * isqrt32(s)` (that blob has exactly 8 fractional bits);
* `fsin`/`fcos` as the game's table lookup (`fcos(a) == fsin(a + 0x40)`, angle
  masked to 8 bits);
* surface fill/rect/blit clipping, palette fade and 6→8 bit expansion;
* the clock and the 40 ms frame pacing;
* asset paths (`%s%03d.%s` → `D:\909.Q`);
* **the battle**: the image's 27 ship templates (`0x0C1218`: class 1 is speed
  40/40, six crew, twenty energy, hull sprite set 14, death sound 3800, "Skiff")
  and its 27-entry catalogue (`0x0C16A4`), with **every row of the port's
  behaviour table compared with the five function addresses the image holds** -
  a mis-wired class cannot pass; then a real battle of class 4 against class 5:
  two ships launched, warped in, 600 frames of the round loop in which they move
  and fire, the same seed flying the same ships twice, and one drawn frame (the
  starfield, both hulls, the HUD bar and the two crew/energy bars);
* **the data layer**, against constants of the retail image (object bases
  `0x10000`/`0xA0000`, sizes `0x81935`/`0x7DAB0`, entry `0x66A8C`, page size
  `0x1000`, 194 pages, 19 225 fixups) **and two checksums of the relocated
  objects that `Tools/rebuild/le.py` produces from the same file** — so the C
  loader and the Python loader are known to agree byte for byte.

Without `SC3.EXE` the data part is reported as skipped (ctest exit code 77), not
as a failure: the tests never require game files.

## Layout

```
include/sc3/        the public headers; every file includes sc3_types.h
src/core/           fixed point, surfaces, palettes, clock, paths, self tests
src/format/         sc3_le.c - the LE/SC3.EXE loader
src/game/           sc3_data.c - the data object and dat_0XXXXXX resolution
src/platform/       the backend interface, null/, win32/, sdl3/
src/main.c          CLI and the demo frame loop
tests/              the ctest entry point
cmake/              options, backend detection, compiler flags
portable_docs/      these documents
build/scratch/      scratch output (logs, dumps) - never beside the build files
```

## Next

`PORTING.md` is the working recipe: how a function moves from `../src` (or a
draft in `../src/wip`) into `src/game/`, which of the 25 DOS/BIOS services it
must stop using, and in what order the subsystems are worth taking.

`STATUS.md` is the operational state (numbers, traps, what is left),
`ROADMAP.md` the plan for the rest, `SESSION-START.md` the two pages to read
in the first minutes of a new session, `UNPORTED.md` the generated function-level
list of what of `../src` has no port yet (`py tools/unported.py --md
portable_docs/UNPORTED.md`), and `ORACLE.md` the differential harness - its state
channel is the game's own `RESTART.DAT` compared with the port's
`--state-save --state-save-startup`.

## License

Same as the rest of the repository: MIT for code. No game data is stored here —
the port reads the copy of `SC3.EXE` you already own.
