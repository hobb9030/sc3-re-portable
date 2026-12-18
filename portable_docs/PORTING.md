# Porting a function into the portable core

The reconstruction in the companion `sc3re-dos` repository (its `src/`) exists to be **byte identical**
to a 1994 Watcom/DOS build. Here the goal is different: the same behaviour with a
normal compiler and a normal OS. That flips several rules — most of what made a
function hard to match stops mattering, and a few things that did not matter at
all become critical.

Where the port stands today is [`STATUS.md`](STATUS.md); what is left, in which
order and how each step is verified is [`ROADMAP.md`](ROADMAP.md).

## The contract

1. **32-bit target, `-funsigned-char`, C11.** Not a preference: the game's data
   object keeps 32-bit offsets and 1 461 function pointers, and wcc386's `char` is
   unsigned. `include/sc3/sc3_types.h` enforces both at compile time.
2. **Behaviour over bytes.** A draft in `../src/wip` that `Tools/rebuild/equiv.py`
   says behaves like the original is **good enough to port**. Do not grind for
   byte equality: 191 drafts (141 856 bytes, ~37 % of the game's code) are already
   behaviour-checked C and can be taken as they are.
3. **No game data in the repository.** Globals are reached by address inside the
   data object loaded from the player's own `SC3.EXE` (`sc3_data_at`). Nothing of
   the game's 260 KB of `_DATA` is copied here. (The five short strings the text
   contexts draw - `- MORE -`, `" "`, `"<NULL>\n"`, `""`, `"cdiouxXps"` at
   `0x0AC4A4`-`0x0AC4C8` - are literals with the same bytes; the self tests read
   them out of the image and compare, so they cannot drift.)
4. **No DOS in the core.** The core never includes `windows.h`, never calls
   `inp`/`outp`, never touches interrupt vectors, and never sees a scan code it
   did not get from the backend.

## Where the code comes from

The one rule that is not negotiable, and it comes before this document's contract:
**only code that has been verified may be ported** — `../src` (the reconstruction
that rebuilds byte-for-byte) and `../src/wip` (the drafts `Tools/rebuild/equiv.py`
calls equivalent).  Addresses, layouts and numbers come from the image itself,
through `src/names.csv` (the symbol table, 443 functions and 561 data symbols) and
`Tools/rebuild/disasm.py` (the machine code of a function with symbolic names — its
own header calls it *"the view to write C from"*).

The decompilation under `sc3analysis/` — `sc3analysis/decomp/sc3_decompiled.c`
above all — is **not a source for this port**: not a body, not a control flow, not
an address, not "just to look at".  It is a decompiler's rendering of the same
bytes `disasm.py` shows, it cannot be compiled, nothing verifies it, and a body
written from it carries `local_2c`/`undefined4`/`DAT_000xxxxx` for ever, which
destroys the property the port is built on: a ported body reads like `../src`'s, so
the next session can diff the two.

[`SOURCES.md`](SOURCES.md) is that rule in full: the tool-by-tool table, the recipe
with each answer's source made explicit, the red flags, and the worked example of
what going there costs.  Read it before the first line of a new module.

## Moving one function: the recipe

Take a function from `../src` (or from `../src/wip`) — its address is a row of
`src/names.csv`, its machine code is what `Tools/rebuild/disasm.py` prints — put it
in `src/game/<module>.c`, and go through this list:

| step | original | portable |
|---|---|---|
| calling convention | `__watcall`, `#pragma aux ... parm/value/modify` | delete; the macro `__watcall` in `sc3_types.h` already expands to nothing |
| inline assembler | `#pragma aux fixmul = "imul edx" ...`, `#pragma aux fsin = "and ebx,0FFh" ...` | call `sc3_fixmul`/`sc3_fixdiv`/`sc3_fixsqrt`/`sc3_fsin`/`sc3_fcos` (`sc3_fixed.h`); they reproduce the original results exactly |
| a global | `extern int world_time;` / `extern char dat_0abc54[];` | keep the declaration, resolve once at start: `int32_t *world_time = sc3_data_at(data, 0x0abc54);` |
| a table | `extern int sin_table[256];` | `const int32_t *sin_table = sc3_data_int_table(data, 0x0XXXXX, 256);` |
| `struct surface` with a memory handle | `s->pixels`, `mem_lock`, `mem_unlock` | the portable drawing API writes into a plain byte plane (`sc3_surface`); a surface handed to the port becomes `sc3_surface_wrap(&s, pixels, w, h, pitch)` |
| interrupt handler | `void __interrupt __far kbd_isr(void)` | delete the file; the backend fills `sc3_input`, and the handler's *logic* (key tables, mapping) moves into a normal function over `sc3_input` |
| port I/O | `outp(0x3C8, i)`, `inp(0x60)` | none; palette goes through `sc3_palette`, keyboard/mouse/timer through `sc3_platform` |
| DOS/BIOS call | `int386(0x10, &r, &r)`, `_dos_setvect`, `_dos_findfirst` | `sc3_platform.h` (window, input, clock) and `sc3_path.h` (files, case-insensitive 8.3 lookup) |
| sound | `AIL_start_sequence`, 51 `AIL_*` functions | not wired yet: `play_sfx`/`music_start` become no-ops with the same signatures, until an SDL audio / OPL3 backend exists |
| network | IPX through DPMI (`int 7Ah`), COM ports, modem | out of scope for now; stub with the same signatures |
| CD-ROM | `cd_find`, `cd_spin_up` (MSCDEX) | stub returning "present" |

Then add the file to the build (game sources are globbed, see `CMakeLists.txt`)
and, if it is the first function of a module, add a check to
`src/core/sc3_selftest.c` that exercises it.

## Where the 25 platform services went

Measured on the reconstruction, the whole OS surface of the game is:

| original | count | portable replacement |
|---|---|---|
| `inp`/`outp` (palette, PIT, keyboard controller, UART, gameport) | 73 in 7 files | `sc3_platform` + `sc3_palette`; `serial.c` ports are simply gone |
| `int 33h` mouse | 11 | `sc3_input.mouse_*` |
| `int 10h` video BIOS | 3 | window/mode fixed by the backend |
| `int 21h` / `int 15h` / `int 31h` | 3 / 2 / 2 | `sc3_path`, `sc3_input`, no DPMI at all |
| `_dos_setvect` / `_dos_getvect` | 18 | no interrupt vectors exist |
| `_dos_findfirst` | 2 | `sc3_path_resolve_ci` + directory listing |
| `AIL_*` | 51 API, 157 calls | audio backend (todo) |

Files that disappear from the port entirely: `kbd.c` (19 functions of keyboard
controller driver), `mouse.c`/`mousetmr.c`/`mouseshp.c`/`mousecch.c`/`mousedrw.c`
(int 33h driver glue), `serial.c` (29 functions of UART), `ipx*.c`, `modem.c`,
`cd.c`/`cdfind.c`, `mem.c` (movable blocks and DOS/4GW memory), `pit.c`,
`viturbo`-style timing code. That is roughly 120–150 functions that a port
does not need to write at all — it needs their *call sites* to keep working.

## Suggested order

1. ~~**Video and UI primitives**~~ — **done** (`src/game/game_video.c`,
   `game_draw.c`, `game_blit.c`, `game_mem.c`: 40 functions) plus the picture path
   (`src/format/sc3_lzhuff.c` LZ+Huffman, `src/game/game_pic.c` `.PIC` packs) and
   the sprite layer (`src/game/game_files.c` asset handles, `game_sprite.c`
   sprites, sequences and drawing), so the game's own screens and animations run.
2. ~~**Text**~~ — **done**: `src/game/game_font.c` (the font cache, `.FNT` loading,
   metrics, colours, `draw_text`/`draw_glyph`, outline, shadow),
   `src/format/sc3_strdat.c` + `src/game/game_text.c` (`SC3STR.DAT`, `text_get`
   and its cache), and `src/game/game_tctx.c` (the contexts of `tctx*.c`: word
   wrap, tabs, margins, indentation, buffered output, `- MORE -` paging,
   `text_printf`, `text_wrap_height`, and the region lists that paint a context's
   panel). What is left of it: the text boxes and the line input
   (`wip/tctxout.c` at `0x6A4E0`, `tinline.c`), which need the keyboard.

3. ~~**Dialogue**~~ — **done**: the tree, the answer-list screen, the picture
   cache, the event queue and **every race slot the game has**.
   `src/game/game_dialog.c` ports `choice.c` (the nodes, answer lists, items, the
   transitions and the flag bytes), the data queries of `dlgclip.c` (the race
   slot, the portrait and clip tables, the end helpers), `dlgtree.c`
   (`dialog_run_tree`), the parts of `dlgeng.c` that do not draw a screen
   (`race_dialog_start`, `dialog_say_line`, the text mode) and the ported
   `ui_choice_list_screen`; `src/game/game_piccache.c` is the picture cache,
   `src/game/game_queue.c` the event queue the slots schedule on, and
   `src/game/game_dialog_slots.c` the 27 race slots (`../src/dlg00.c` …
   `dlg27.c`, 550 functions).  `--dialog --race N` plays the game's own
   conversation for a race.  28 slots exist in the image's race table
   (`0x0DB780`) and **27 of them have code**; slot 3 (race 3) has no topic, no
   run and no voice there — it is empty in the original, and a self test checks
   that against the image.
   What is left of the *presentation*: the idle clips (the VQA player,
   `q_movie_*`), the voice (AIL) and the computed texts of `0x0CA9C0` beyond the
   ones the ported slots return.  All of their calls are stand-ins in
   `game_hooks.c` with the original signatures, and `hook_dialog_slots` counts
   them.
4. **Data-driven world** — **mostly done**: `src/game/game_world.c` ports `race.c`,
   the system part of `system2.c`, `planet.c`, `planname.c`, `planbnd.c`, the
   planet part of `planvis.c` and `wip/planwip.c`; `src/game/game_colony.c` ports
   the whole colony/economy group (`colony.c`, `colclear.c`, `colcreat.c`,
   `colflag.c`, `colhost.c`, `colpick.c`, `colprod.c`, `colrate.c`, `colrate2.c`,
   `colact.c` and the `wip/colwip.c` drafts).
   Fleets and ships are done too (`src/game/game_fleet.c`). Artifacts, resources and dig sites are done too (`src/game/game_objects.c`).
   The fleet movement is done as well (`fleet_set_destination`, `fleet_update_all`).
   ~~The encounters (`fleet_arrive`, `fleet_meet`, the first-contact dialog and the
   automatic battle)~~ — **done** as well: `src/game/game_encounter.c` + `.h`, with
   the melee's own data tables; the battle *view* is ported too (P6:
   `hyper_melee_screen` is `game_melee_hm.c`).
5. ~~**Screens**~~ — **the widget engine and the orbit view are done**:
   `src/game/game_widget.c` is `gui.c` + `guigrp.c` … `guigrp5.c` and **all six**
   widget kinds (`widget1*.c` … `widget6*.c`, `wset5.c`, `w4fpos.c`; the draw of
   kinds 1, 4 and 5 comes from the `wip/` drafts), and `src/game/game_orbit.c` is
   the orbit view (`orbit.c`, `orbview.c`, `orbvbld.c`, `orbscrl.c`, `orbcargo.c`,
   `orbdraw*.c`, `orbcrew.c`, `orbships.c`, `orbdig2.c`, plus the list builders
   from `wip/orbviwip.c`).  `--orbit --system N [--race R]` is the loop that walks
   a system to a planet and into that planet's conversation.  The four screens'
   event handlers, the interface shell, the start-up menu and the save/load dialogs
   are in too (`game_iface.c`, `game_galaxy.c`, `game_system.c`,
   `game_colony_view.c`, `game_menubar.c`, `game_savedlg.c`).  Left: the volume
   screen and the status bar (the message boxes are ported:
   `show_message_by_id` plays the movie, `game_movie.c`; the melee's set-up
   screen is `game_melee_hm.c`; the credits and LEGEND.INI are `game_credits.c`
   and `game_ini.c`; the help screens are `game_uihelp.c`).
6. ~~**Melee**~~ — **done** (P4..P6): `mship*.c`, `w4*.c`, `m*.c` are
   `game_melee*.c`, the `../src/wip` drafts that matter most
   (`melee_check_collision`, `melee_render_2d_scene`, `hyper_melee_screen`,
   `melee_device_setup_dialogs`) among them.  The one slice the phase still
   owns is the encounter's fight path (`encounter_set_battles_skipped(1)` in
   `main.c`).
7. **Audio, voice, clips, LEGEND.INI** — last.  (Saves are done:
   `game_saveload.c`.)

## Traps that cost time

* **`char` signedness.** Write `unsigned char` (or `uint8_t`) whenever the
  original relied on wcc386's unsigned `char`; with `/J`/`-funsigned-char` plain
  `char` behaves the same, but a stray `signed char` in a ported header is a real
  bug.
* **32-bit overflow is defined here.** `fixmul` keeps only the low 32 bits
  (`imul`/`shrd`); the C version casts to `int32_t` for the same reason. Do not
  "fix" it by widening to 64 bits — the game's math depends on the wrap.
* **`#pragma pack(1)` everywhere.** Structures taken from `../src` must keep
  packing, and a field that was a 4-byte pointer in the original (`struct
  surface.pixels` is a *handle*) must not silently become 8 bytes.
* **Read pointers as data was written.** Words taken from the data object are
  whatever the original wrote: if a table holds 16-bit values, read 16 bits.
* **Keyboard is scan codes, not characters.** `kbd.c` fills `key_state[]` by PC
  scan code set 1; the game's tables index by that. Win32 hands the same code over
  in `lParam` bits 16–23; SDL3 needs the translation table in
  `src/platform/sdl3/sc3_platform_sdl3.c` extended rather than a formula invented.
* **Timing is ticks, not milliseconds.** 100 Hz ticks, 40 ms frames, and a late
  frame is dropped. `sc3_clock.h` keeps that; do not replace it with `dt`-based
  physics — the original's motion is per-frame.
* **Do not port the filler.** Watcom's 16-byte alignment NOPs, shared epilogues
  and module order are meaningless here; if a function only differed by those, it
  was already "matching behaviour" and can be taken as is.
* **Strings the original edits in place.** `text_context_write`,
  `text_wrap_height` and anything else that calls `draw_text_range` write a NUL at
  the end of the current word and restore it. Pass them a writable buffer: a
  string literal crashes, and the crash points into the *caller*, not the port.
* **A ported function may paint more than it says.** `push_text_context` also
  fills its rectangle and draws a border (through the region lists at `0x079B80`);
  `text_context_activate` repaints the whole rectangle. A layer ported without
  those helpers looks right until the first screen calls it.
* **Initial values in the data object are behaviour.** The dialogue flag bytes of
  the retail image are `1`, not `0`: a new game says every line and has asked
  nothing. `dialog_init` copies them out of the image; zeroing them (the obvious
  thing for an array in a fresh game) silently turns the whole dialogue off.
* **Tables can hold code pointers.** `race_dialog_table[i].topic/run/voice`, the
  node and list callback tables and the dynamic handlers at `0x0CA9E8` are code
  addresses of subsystems that may not be ported. Keep the *index* and bind NULL
  (or a counting stand-in): copying the pointers into a portable struct leaves
  dangling values that look like data.
* **`sc3_path_join`/`sc3_path_dirname` return a length**, not 0 on success - and a
  search helper that writes into a buffer the caller already passes around can
  overwrite it (two `sc3_selftest_find_*` calls into the same array turned a game
  directory into a file name). Give every search its own buffer.

## Definition of done for a ported module

1. It compiles with `/W4` and no new warnings.
2. Its self test(s) in `src/core/sc3_selftest.c` pass (and fail when the code is
   wrong — check that once).
3. If a `../src/wip` draft exists for it, the port keeps the draft's behaviour,
   and any place where it deviates is written down in a comment.
4. It touches no OS call outside `sc3_platform.h`, `sc3_path.h` and the memory
   and drawing APIs.

## When a module is too big to copy by hand: the battle's generator

The weapons module of HyperMelee is 97 files of `../src` and 286 functions of
plain C over the battle's object model - too much for a careful hand copy and too
uniform to be worth one.  `build/scratch/genweapons.py` translates it instead,
and the port keeps the generator so that a re-translation is one command:

```
cd src_portable/build/scratch
py -3 genweapons.py          # rewrites game_melee_w_*.c, _api.h and _globals.h
```

What it does, and nothing else:

1. It finds the module's files (those that define a `sub_XXXXXX` in the battle's
   address range, or whose header says they live there) and keeps the `../src`
   version of a function when a `wip/` draft has one too.
2. It renames the types (`struct mobj` -> `struct melee_obj`, `struct mship` ->
   `struct melee_ship`, `struct ai` -> `struct melee_ai`, `struct kbits` ->
   `struct melee_kbits`, and the three fields the port calls differently:
   `f4b`->`cls`, `f4c`->`set`, `pad21`->`f21`).
3. It turns every global a file renamed into a macro over the image
   (`game_melee_w_globals.h`: a `dat_0XXXXXX` reads and writes that byte of the
   data object, `melee_state`/`player_input`/... point at the game's own
   variables, `melee_ship_defs`/`melee_ships`/`melee_rosters` are the port's).
4. It writes one `.c` per 4 KB of original address, in address order, with a
   header naming the `../src` files it came from, plus the prototypes.

The bodies are untouched, which means the files carry the original's idioms - a
whole number stored into a byte, a signed compared with an unsigned - and those
are exactly the warnings the files silence for themselves (the only
`#pragma warning` of the port).  A change to a *body* is a bug of the
translation: fix it in `genweapons.py`, re-run it, and diff what changed.

The generated module is bound to the game through one hand-written table,
`melee_class_ops` in `game_melee_classes.c`: 27 rows of five addresses and five
routines.  The self test compares each row's addresses with the image's own
templates, so a wrong row cannot pass - keep that property when adding a class.
