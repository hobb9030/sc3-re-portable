# Function Map: What Is Already Identified in the Decompilation

Navigation map of the analysis workspace `SC3_analysis\`: which parts of the decompilation already
carry names, where to look for a given subsystem, and which data structures have been worked out.
Per-subsystem details live in `SC3_analysis\notes\*.md`, the names themselves in
`SC3_analysis\notes\names_*.csv`.

## Machine-readable companions

Two files next to this one answer the everyday questions without opening Ghidra:

* [`function-index.csv`](function-index.csv) — one row per function in the published tree:
  `address,name,module,file,size,callers,callees,evidence`. 2 317 rows (1 142 with a recovered
  name); generated from the per-file headers by `harness/make_docs_index.py`, so it always matches
  `src_reconstructed/` — rerun that script after touching the tree.
* [`calls.txt`](calls.txt) — the call graph of the export, 7 174 edges as
  `000471f0 ship_on_hit -> 0003d890 FUN_0003d890`. This is the file to grep for "who calls this
  routine" or "what does this routine call", which is the first question of every restoration task.

Both contain **addresses, names and counts only** — no decompiled code and no game text; the
per-function bodies stay in `src_reconstructed/`.

## Naming status

| Metric | Value |
|--------|-------|
| Functions in the decompilation | 2 894 |
| Functions with meaningful names | **1 203 of 2 894 (~42 %)**; the CSV holds **1 259 addresses** (1 203 functions + 56 data/label addresses), 18 `names_*.csv` files |
| Call edges in `calls.txt` | 7 174, of which **81.6 % lead into named functions** (52 % → 62 % → 77 % → 81.6 %) |
| Name files | 16 (`notes\names_*.csv`) + 68 Watcom RTL signatures |
| Decompiler noise | `unaff_` ~2 628, `extraout_` ~549, `undefined8` 2 — the naming does not make it worse |
| Size of `decomp\sc3_decompiled.c` | 3.67 MB |

| Name file | Lines | Subsystem |
|-----------|-------|-----------|
| `notes\sigs\names_sigs.csv` | 68 | Watcom RTL, automatic by signature |
| `notes\names_startup.csv` | 53 | entry point, paths, text database, save/load skeleton |
| `notes\names_saveload.csv` | 9 | I/O wrappers, `printf`, recovery after loading |
| `notes\names_runtime.csv` | 8 | `malloc/free/sprintf/strstr/atoi/kbhit/getch/dos_int_call` |
| `notes\names_text.csv` | 5 | `text_get`, `text_decompress`, `gw_fread`, `char_width`, `text_width` |
| `notes\names_core2.csv` | 3 | `text_printf`, `load_ini_and_cmdline_overrides`, `ungetch` |
| `notes\names_ui.csv` | 83 | menus, dialogs, help, input, save dialogs |
| `notes\names_audio.csv` | 58 | Miles AIL game layer: music, effects, voice-over, ADPCM |
| `notes\names_ail.csv` | 58 | Miles AIL 3.03 API, named from its own usage strings [V] |
| `notes\names_video.csv` | 105 | modes, palette, sprites, text, frame presentation |
| `notes\names_render.csv` | 45 | blit core, cursor/mouse, PCX screenshots, LZ+Huffman, text contexts |
| `notes\names_world.csv` | 185 | map, systems/planets, economy, fleets, event queue |
| `notes\names_screens.csv` | 249 | screens: map, system/fleet, orbit/planet, colony, mini-GUI |
| `notes\names_melee.csv` | 138 | Hyper Melee, combat, collisions, fleets, combat music |
| `notes\names_diplomacy.csv` | 117 | dialog trees, races, object "verbs", endings |
| `notes\names_net.csv` | 77 | 8250 driver, AT modem, IPX/NetWare, turn synchronization |
| `notes\names_data.csv` | 56 | **data labels**: world/dialog/button tables, surface, time, audio slots |

Reports: `notes\audio.md`, `notes\video.md`, `notes\ui.md`, `notes\world.md`. Task breakdowns by
screen and by economy: `docs/subsystems/screens.md` (screen layout) and
`docs/subsystems/orbit-and-panels.md` (crew transfer, economy over time and production).

## Where to look by subsystem

| Subsystem | Anchor functions (address) | Where the details are |
|-----------|----------------------------|-----------------------|
| Startup | `_entry` 0x66A8C → `cstart_main` 0x66B06 → `__CMain` 0x793B4 → `main` 0x12D40 | `names_startup.csv` |
| Miles AIL 3.03 library | `AIL_startup` 0x70A7B … `AIL_shutdown` 0x70BF7: all 58 API functions named from their own usage strings (`AIL_set_preference`, `AIL_install_DIG_INI`, `AIL_call_driver`, `AIL_set_sample_file`…) | `names_ail.csv` |
| Paths/config | `init_game_paths` 0x12EA0, `ini_get` 0x627A0, `set_game_path` 0x66D80, `build_asset_path` 0x66E20 | `docs/toolchain.md` |
| Texts | `load_text_db` 0x130B0, `text_get` 0x136C0 (id `0xFxxx…`), `text_decompress` 0x13560, `gw_fread` 0x13050 | `names_text.csv` |
| Save/load | `save_game` 0x17FC0 / `load_game` 0x180D0, dialogs `save_game_dialog` 0x17CB0 / `load_game_dialog` 0x17E20 | `docs/toolchain.md` |
| Sound | `init_audio` 0x64C50, `play_sfx` 0x66370 (79 calls), music `music_start` 0x65B90, voice `voice_play` 0x65E60 | `notes\audio.md` |
| Video | `set_graphics_mode` 0x62C50, `set_palette` 0x62DE0, `fade_in_palette` 0x62E00, `present_screen` 0x6C4B0, `draw_text` 0x68920 | `notes\video.md` |
| Render internals | `blit_engine` 0x6CE20 (5 modes: copy / XOR / transparent by key `DAT_000dc6d5` / fill), `draw_sprite` 0x64730, `clone_sprite` 0x644D0, `lz_huff_decompress_chunked` 0x7D1E4 (LZ + 2 Huffman trees), `text_context_write` 0x69870 (word wrap, "- MORE -"), `install_mouse_hooks` 0x67150, `mouse_cursor_timer` 0x67330 (cursor on a 60 Hz timer), `save_screenshot_pcx` 0x64AF0 (SCREENnn.PCX), `pc_speaker_beep` 0x64AB0 | `notes\render.md` |
| UI/menus | `ui_get_event` 0x15E10, `interface_redraw` 0x147A0, `game_interface_loop` 0x14940, `main_menu_loop` 0x30A10 (`ui_main_menu_draw` 0x30910 draws 5 items: HyperMelee / Start new game / Load / Credits / Quit), `show_help_screen` 0x17060 | `notes\ui.md` |
| Screens (modes) | `interface_redraw` 0x147A0 dispatches on `DAT_000aee99`: 1 → `galaxy_map_handle_event` 0x20BC0, 2 → `system_view_handle_event` 0x232F0, 3 → `orbit_view_handle_event` 0x194D0, 4 → `colony_view_handle_event` 0x18310, 6 → menu 0x16130; open/close pairs: 0x1F940/0x1FA40 (map), 0x211C0/0x21290 (system), 0x1B3E0/0x1B390 (orbit), 0x18FE0/0x191B0 (colony) | `notes\screens.md` |
| Mini-GUI | group stack `0xE5368` (0x4C, counter `0xB3340`) + **six** widget arrays: `0xE3568` 0x1E/16 (sprite buttons, 9-slice), `0xE47B0` 0x1E/100 (flat buttons), `0xE5400` 0x26/20 (sliders), `0xE3748` 0x2A/100 (indicators), `0xE2820` 0x22/100 (labels/numbers), `0xE56F8` 0x16/1 (clock window); dispatcher `gui_dispatch_event` 0x234B0 | `notes\screens.md` |
| Galaxy map | `galaxy_project_stars` 0x1F820 projects 132 systems into `0xE1568` (sx,sy,depth) taking the rotation `0xB2F3C` into account; star colour from depth (0x1F460) or from fuel (0x1F530: 10 "round trip", 0xC "outbound only", 0x5F "unreachable", price `system_distance*0x28`); 6 status toggles → ini `[SECTOR] 1..6` | `notes\screens.md` |
| Orbit/planet | procedural "plasma" 640×480: `plasma_map_alloc` 0x1E690, `plasma_map_init` 0x1EDF0, `plasma_map_generate` 0x1E900, `plasma_map_sample` 0x1E870, palette 0x1E6E0; `orbit_enter_planet` 0x19220, `orbit_update_suitability` 0x1DD20 | `notes\screens.md` |
| Melee/combat | `melee_fleets_load_both` 0x3CE70, `melee_check_collision` 0x3D140 (per-pixel/ray, impact force), `melee_collision_response` 0x3D890 (impulse by mass), `sprite_scale_blit` 0x3DAF0, `melee_battle_background_setup` 0x3DFA0 | `notes\melee.md` |
| Diplomacy/dialogs | engine `dialog_run_tree` 0x56290, entry `race_dialog_start` 0x56460 (119 calls); choice id `choice_kind` 0x55D80 (nodes `<0x8000` — 0xDAD records of 8 bytes at `0xCC204`; lists `0x8000..0x8595` of 5 bytes at `0xD844C`; items at `0xD4214` of 4 bytes); race table `0xDB780` (28×0x11: +5 theme, +9 scenario, +0xD voice hook); item flags: bit 0 "selected" (`choice_is_selected` 0x561B0 / `choice_set_selected` 0x56210), bit 1 "already asked" (`choice_is_asked` 0x561E0); endings `dialog_end` 0x57E50, `dialog_end_and_fight` 0x57E20, `dialog_end_game_over` 0x57E60 | `notes\diplomacy.md` |
| World | `queue_schedule_event` 0x10030, `fleet_set_destination` 0x2BF40, `race_planet_suitability` 0x28560 | `notes\world.md` |
| Economy | 1000 ms tick: `production_advance` 0x2E180 → `colony_production_tick` 0x2E210 → `colony_run_action` 0x2E2F0 (12 actions by phase `DAT_000c10AC`), points `colony_apportion_points` 0x2E030, shop selection `colony_pick_action` 0x2E870, prices `build_action_cost` 0x2DFF0 / `colony_build_cost` 0x2DFB0; collections `colony_collect_ru` 0x2DCE0 (fuel → object `0x48`), `colony_collect_research` 0x2DD20 (pods → object `0x36`), `colony_collect_stored_object` 0x2DD70; dig sites `digsite_advance` 0x28110 / `digsite_collect` 0x28210 (`begin` 0x280A0, limit 20 — `FUN_00028040`); ships `fleet_get_or_create` 0x2BD40 + `fleet_add_ship` 0x2D300; RNG `melee_rand` 0x41FD0 | `docs/subsystems/orbit-and-panels.md`, implementation — `Tools\game_sim\economy.py` |
| Network/modem | own 8250 driver (`serial_port_open` 0x456E0, ISR 0x45F90, 0x400 rings), AT layer (`modem_init` 0x46090: `ATZ`/`AT&FE1Q0X4V1S11=60`, `modem_dial` 0x46130 `ATDT%s`, `modem_hangup` 0x46180), NetWare IPX (`ipx_install_check` 0x43A10 — INT 2F AX=7A00 through DPMI, socket 0x7655, ack datagrams with `"SC3ACK"`), channel types `DAT_000c2874`: 1=CABLE, 2=MODEM, 3=NETWORK, entry `net_link_open` 0x42850 → `melee_start_round` 0x45600 | `notes\net.md` |

Architecture refinements from the subsystem analyses:

- **sound** is initialised not from `init_game_subsystems` but from `init_game_paths` (0x12EA0)
  right after `set_game_path`: `init_audio` 0x64C50 → `load_audio_options` 0x16A20;
  the **AIL 3.03 library is statically linked** at `0x70A7B–0x78900` (its `AIL_*` are visible from
  the usage-script strings), the game layer is `0x64C50–0x66700`; voice-over is played as a stream
  (double buffer `VBUFSIZE`), the data is RIFF WAVE + IMA ADPCM;
- **video**: an own render core `0x62C50–0x70000` (not Watcom RTL); a single surface
  `DAT_000dc6c4` = 640×480×8 (307200 bytes, pitch 640), structure of 0x11 bytes; there is no
  double buffering — drawing goes into the buffer, presentation copies only the range of "dirty"
  rows (`mark_dirty_rows` 0x6C260 → `present_screen` 0x6C4B0); modes: 8 = VGA 13h,
  0x25 = VESA 101h, `0xB7..0xB9` — direct CRTC tables, 0x26 (24bpp) unreachable; palette —
  LUT `DAT_0011501c` → ports `0x3C8/0x3C9`; a sprite is 30 bytes, magic `0xA712`
  (`sprite_init` 0x63E80 / `sprite_free` 0x63EE0), PICDATA packs with a 128-image LRU cache;
  fonts are cached by key (id, current video mode);
- **UI**: two independent menu-element subsystems (`0xE5894` with stride 0x1D, and the mini-GUI of
  six widget arrays around `0xE3568`); tooltips are a sprite snapshot (`ui_tooltip_*`);
- **render**: the blit core is 1:1 without scaling (`blit_engine` 0x6CE20, five modes: copy,
  XOR, transparency by key `DAT_000dc6d5`, fill); the cursor is a software sprite on a 60 Hz timer
  (`install_mouse_hooks` 0x67150 + `mouse_cursor_timer` 0x67330), the nesting
  `draw_begin/draw_end/draw_begin_rect` saves and restores the background; sprite compression is
  **LZ + two Huffman trees** (4 KB ring buffer, `lz_huff_decompress_chunked` 0x7D1E4) in chunks of
  0x1000; text goes through 10-level contexts with word wrap and "- MORE -" paging; screenshots
  (`SCREENnn.PCX`) are a stock feature on key 0x1FF.

## Recovered structures

| Structure | Address / stride | Fields |
|-----------|------------------|--------|
| Framebuffer map | `DAT_000dc6c4`, 640×480×8, pitch 640 | `u16 x,y,w(stride),h; void* pixels; u32 size; u8 flag`; presentation copies "dirty" rows (`mark_dirty_rows` 0x6C260 → `present_screen` 0x6C4B0) |
| Sprite | 30 bytes, magic `0xA712` | id = `(file<<16)|index`; PICDATA packs, index records of 0x14; cache of 128 images; sub-frames of 17 bytes |
| UI buttons | `0xE5894`, stride **0x1D**, counter `DAT_000c139c` | `+0x00` x, `+0x04` y, `+0x08` w, `+0x0C` h, `+0x10` activity, `+0x11` fill, `+0x12/+0x13` frame colours, `+0x15` text, `+0x19` tooltip |
| UI events | queue `0xE096C..0xE0980` | `ui_post_event` 0x15D80, `ui_get_event` 0x15E10; key = `0x100 + scan code` |
| Save file | file `[u32 0x42861537][0x50 header][chunks … END!]` | chunks `GOLB DIAG QUEU SYST PLAN RACE OBJS DIGS COLO FLEE` |
| World: systems (SYST) | `0xB3AE8`, 132 × **0x1A** | +0 name, flags `+8`, x/y/z s16 `+0xA/+0xC/+0xE`, planet count `+0x10`, `+0x12`, first planet `+0x14`, map coordinates `+0x16/+0x18`; `+8`, `+0x10`, `+0x12` are written to the save |
| World: planets (PLAN) | `0xB5A90`, 1028 × **0x2C** | system `+0`, flags `+2` (**2** surveyed, **0x80** hidden, 0x100, 0x800), `+0xC/+0x10/+0x14` galaxy dimensions, attributes `+0x18..+0x1B`, position for fleets `+0x22/+0x24`; only `+2` goes into the save |
| World: colonies (COLO) | dynamic array `DAT_000c10a4`, 0x50 bytes | planet `+0`, x/y `+2/+4`, side `+8` (0 = player), race `+9` and `+0xA` (creation writes to both), workforce `+0xB` (100), population growth progress `+0xC` (threshold 10000), population `+0x10`, **ore `+0x12`**, **RU `+0x16`**, fuel to collect `+0x1A`, artifact `+0x1E`, `sel` `+0x1F`, 12 weights `+0x20..+0x2B`, 12 workers `+0x2C..+0x37`, overall/factory/research/starbase efficiency `+0x38..+0x3B`, progress: station `+0x3C`, research `+0x40`, construction `+0x44`, pods `+0x48`, finished pods `+0x4C` |
| World: races (RACE) | `0xB3640`, 29 × 0x15 | flags `+0`, class/side `+2`, preferences `+5/+9/+0xD`; `race_planet_suitability`: 4 preferences `+5..+8` against `PLAN+0x18..+0x1B` |
| World: dig sites (DIGS) | `0xB3360`, 28 × 0x16 | planet `+0`, x/y `+2/+4`, **artifact object `+6`** (70…122), target `+7`, flags `+0xB` (1 depleted, 2 digging in progress, 4 completed), progress `+0xD`, speed `+0x11` (= race suitability), race `+0x12`, workers `+0x14`; in the save only `{+6, +0xD..+0x10, +0x11, +0xB..0xC, +0x12, +0x13, +0x14..0x15}` (see `load_chunk_digs` 0x28360) |
| World: objects (OBJS) | `0xB49C0`, 123 × 0x22 (`object_get` = `&table + id·0x22`) | `+0` state (`0xFFFF`/`0xFFFE`), `+2` pic, `+6` category, `+8` flags (`0x4` spent), **`+0xA` counter** (`0x47` RU, `0x48` fuel, `0x36` pods), `+0xE` name, `+0x12/+0x16/+0x1A/+0x1E` verbs |
| World: fleets (FLEE) | `DAT_000c0eb8`, 0x30 bytes + ship pool 4000 × 8 | speed 960/640 <<16, vector, ETA, flag 0x40 |
| World: event queue (QUEU) | `0xDF930`, 32 × 8 | `{callback, day}`; callback returns −1 / 0 / n = remove / repeat tomorrow / in n days; 63 registration sites |
| World: globals (GOLB) | 159 `{ptr, len}` pairs with `0x28AFC` | list of saved globals `0xB4850–0xB496C` |
| Audio: slots | `DAT_000dc12c`, 16 × 22 | `+2` kind (1 music / 2 sample), `+4` state, `+6` id, `+8` AIL handle, `+0xC` data, `+0x10` size |

**Dialog data** ([V], `notes\diplomacy.md`) — a compiled tree; `choice_kind` 0x55D80 splits ids by
range:

| Id kind | Records | Where | Fields |
|---------|---------|-------|--------|
| node `<0x8000` | 0xDAD × 8 bytes | `0xCC204` | +0 portrait key, +2 text id, +4 transition id, +6 callback index |
| list `0x8000..0x8595` | 0x596 × 5 bytes | `0xD844C` | +0 item count, +1 item base, +3 callback index |
| item | 0xEDD × 4 bytes | `0xD4214` | +0 text id, +2 transition |
| dynamic `>=0xC000` | — | `0x9A9E8` | handler table (standard endings) |

- three kinds of flags — three byte arrays: `0xCB456` (nodes), `0xD3336` (items), `0xD7EB6`
  (lists); saved in the `DIAG` chunk;
- texts — pointers of table `0xC37B8` into the string pool; dialog race table `0xDB780`
  (28 × 0x11: +0 character, +1 music, +5 theme, +9 scenario, +0xD voice hook); slot 3 is empty;
- spoken lines — FMV "talking heads": portraits `0xDA048` (53), clips `0xDA1BC` (557, chosen by
  weight/roll); the "Text" option (`DAT_000DA044`) disables voice and types at 0x2D ms per
  character;
- the node at which a conversation was interrupted lives in `RACE+3` (0x28760/0x28780) and goes
  into the RACE chunk — the conversation is resumable; there is no separate "relations meter", the
  outcome is the side effects of the callbacks (`race_set_class` 0x28440 and others).

**Assets:** `build_asset_path` + table `0xAC1E4` → `0=PIC 1=RGN 2=FNT 3=VOC 4=Q 5=SAV`.

## How to continue the naming

```powershell
# 1) add/fix names: notes\names_<topic>.csv  (addr,name,V|G,comment)
# 2) validate: addresses, identifiers, conflicts
py SC3_analysis\notes\_validate_names.py --merge
# 3) apply + re-export (~7 minutes; Ghidra needs APPDATA inside the workspace)
$base='SC3_analysis\.ghidra_home'
$env:APPDATA="$base\roaming"; $env:LOCALAPPDATA="$base\local"; $env:TEMP="$base\temp"; $env:TMP="$base\temp"
$env:GHIDRA_INSTALL_DIR='<Ghidra installation>'
cd retrokit
py -m retrokit names ..\SC3_analysis
```

Notes: `ApplyNames` runs after `ApplyLibraryPrototypes`, so types for freshly named libc functions
appear only from the next run; `V` names win over `G` when addresses collide.

## What is still unclear

Honest list taken from the agent reports:

- audio: field `+0x2E` in the 50-byte bank record (0x65790), the 22-byte template `DAT_000dd882`
  before XMIDI, the choice of bank file number (0x61BF0 → `DAT_000dbce0`), AIL preference numbers;
- video: dead mode 0x26 (24bpp, unreachable), the role of `DAT_0011541c` in font metrics;
- UI: fields `+0x15` / `+0x19` of an item (text vs tooltip), descriptor table `0xAEF88`,
  numeric mode ids `DAT_000aee99` other than 6; which of `0x23600/0x23630/0x23680/0x23850/0x23870`
  draw the cursor and the top-row panels; `0x63E80`/`0x63EE0` (saving/restoring a screen
  rectangle) — in the video layer;
- world: byte `+0x22` of a fleet (side or race), OBJS fields `+2`/`+0xA`, which planet coordinate
  set belongs to the sector map, table `0xB4950` (9 records, stride 3), the meaning of the 4 colony
  rate bytes `+0x38..+0x3B`, the exact semantics of the 12 weights `+0x20..+0x2B` and of the 29×29
  auto-combat matrix `DAT_000c0b68`;
- dialogs: the exact meaning of item flags (accepted: bit 0 "selected/being spoken", bit 1
  "already asked" — but the UI renderer reads them in the opposite order, see
  `notes\diplomacy.md`); there are no race-relation metrics — the outcome is the sum of callback
  side effects; the address of the dynamic-id handler table (`0x9A9E8` per the report) **could not
  be confirmed** — it falls into the unmapped gap `0x91935–0x9FFFF` between objects, a re-check is
  needed.

One rename is still unapplied: `0x30A10 game_session → main_menu_loop` is recorded in
`notes\names_startup.csv` but will only take effect on the next `retrokit names` run (the applied
`.c` still carries the old name).
