# Handoff: where the portable port stands

Read this first if you are picking the work up cold. `README.md` describes what is
ported; `PORTING.md` is the recipe for porting one more module; `ROADMAP.md` is
the plan for the rest (eight phases, P1 … P8, each with its sources, its tests and
its gate); this file is the operational state: how to build, what has been
verified, what to do next in which order, and the traps that already cost time.
`SESSION-START.md` is the two-page version of all of it for the first minutes of a
new session — the commands, the numbers to expect, and the rules.

## Build and run (verified on this machine)

```bat
cd src_portable
build_win32.bat test        :: configure + build + ctest, from scratch
build\win32\bin\Release\sc3_portable.exe --selftest
:: and the game itself, which runs its own loop from the galaxy map on:
build\win32\bin\Release\sc3_portable.exe --backend null --play --data ..\sc3_game --frames 4
:: the main menu, then New Game (entry 1) into the adventure:
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 --data ..\sc3_game --frames 6
:: the oracle's state channel: the port saves the moment the DOS build's own main
:: writes RESTART.DAT (--state-save-startup), or the state after the prologue:
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --state-save G:\path\port-startup.sav --state-save-startup --data ..\sc3_game --frames 1
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --state-save G:\path\port-state.sav --data ..\sc3_game --frames 1
```

(Typing `cmake --build build\win32 --config Release` works directly too — the
script only adds the SDL3 discovery and the ctest step.)

Toolchain: Visual Studio (x86 target, `-A Win32`), CMake >= 3.20, SDL3 3.4.20 from
`../SDL3-3.4.20` (found automatically by `build_win32.bat`), Python 3.13 as `py`
(the `python` alias on this machine is a broken Store stub).

**If an agent session hangs on the build:** the DSH sandbox blocks *pipes*, not
compilers. `cmd /c '... | Select-String ...'` deadlocks; redirect to a file
instead and read the file:

```powershell
cmd /c 'call "...\vcvarsall.bat" x86 >nul 2>&1 && cmake --build build\win32 --config Release > build.log 2>&1'
cmd /c 'ctest --test-dir build\win32 -C Release --output-on-failure > ctest.log 2>&1'
```

This needs no approval prompts at all. Ninja also works, but with a localised
Visual Studio it does **not** track header dependencies (only the Russian
resources are installed) — use the Visual Studio generator, as the script does.

(A `build_win32.bat test` that reports `***Exception: SegFault` right after a
*clean* build has so far always been the script's SDL3 DLL copy racing the test
that follows it — re-running `ctest` passes.  The suite itself runs in 0.5 s.)

**For an agent editing these files:** the sources are mixed CRLF and LF, and a
PowerShell `-replace`/`String.Replace` whose anchor carries the wrong line ending
matches *nothing and says nothing*.  Five "marker inserted" runs in a row looked
exactly like "this code is never reached" for that reason alone.  Edit with the
file tool, which matches text regardless of line endings, and after instrumenting
a build check that the marker really is in the binary (or in the output).
A wildcard `Remove-Item src_portable\st*` will take `STATUS.md` with it (it did
once, while cleaning up `st.out`/`st.err`).

## What is verified

`--selftest` runs 3132 checks, all green, and `ctest` passes 2/2. The checks that
matter most, because they compare against an independent implementation:

| check | reference it is compared with |
|---|---|
| fixed point (`fixmul`, `fixdiv`, `fixsqrt`, `fsin`, `fcos`) | the original instruction sequences, and `fixsqrt(s) == 256 * isqrt32(s)` over 20 000 values |
| the `SC3.EXE` loader | `Tools/rebuild/le.py`: object bases/sizes, entry `0x66A8C`, 19 225 fixups, FNV of both relocated objects |
| LZ + Huffman | `Tools/sc3_formats/lzhuff.py`: pixel and palette hashes of `STAR000.PIC` records |
| `SC3STR.DAT` | `Tools/sc3_formats/sc3str.py`: **all 6 249 strings, byte identical** |
| glyph rendering | an independent Python simulation of `draw_glyph` |
| text context wrap | `text_wrap_height` (`0x696F0`) against `text_context_write` (`0x69870`), and the five strings of the layer against `SC3.EXE` at `0x0AC4A8` |
| the keyboard | the four scan code tables, shift/ctrl, the auto repeat filter and the mouse are checked against the game's own tables at `0x0DBD92` |
| the dialogue tree | the counters and records of `SC3.EXE` (3501 nodes / 1430 lists / 667 handlers, `dialog_graph.py` reads the same tables), and a whole conversation walked from node 0 |
| world, colonies, fleets, objects | numbers read straight out of the same `SC3.EXE` with `le.py` |
| the widget arrays | the six `struct widget*` are the image's own layouts (0x1E/0x1E/0x26/0x2A/0x22/0x16 bytes, the group 0x4C); the orbit templates land in them record for record (button 0 at 602,290 with picture `0x00DC0004`, the hot-rectangle grid at pitch 0x23, the slider 0x6C..0x254) |
| the drawn orbit screen | when the CD's packs are found, `orbit_view_open` is drawn for real and the frame is checked: >20 palette entries, the HUD's left border, a hot rectangle's frame, the five buttons (pack 0xDC) and the lower panel |
| the plasma surface | the height map of planet 22 generated from the ported diamond-square: every drawn pixel is `height/8 + 0xC0` (indices 192..223), nothing lands outside 0..0x253 x 0xF0..0x1DE, в‰Ґ8 of the 32 bands are used, the same seed reproduces the surface and another seed does not; the frame of an unvisited planet then carries the 13 x 25 grid on top of it |
| the random generator | the image's own LCG (`s*0x41C64E6D+0x3039`, `(s>>16)&0x7FFF`) at 0x0DBCB4: its first six values with seed 1 (16838, 5758, 10113, 17515, 31051, 5627) and the 32-bit state, computed independently of the ported code |
| the galaxy map | the distances of `../src/system2.c` (Helios to system 12 = 231, to 0 = 173) and the projection of 0x1F820, checked against points computed independently from the star table: system 0 -> (34, 277) depth 60, Helios -> (80, 189) depth -75, system 12 -> x 190 depth -95; a quarter turn moves them; the depth colours; and the drawn map: the 0x53 background, a dot per visible star in its depth colour, the "+" of the explored ones |
| the system screen | Helios (system 61) is 11 planets 458..468 in **7 orbits** (the 4 moons share their host's), planet 461's record reads (203,93,34) on the screen and (37,13,r=40) on the radar, the hit tests (a click on its centre picks it, one half-size further right picks nothing, its radar dot is orbit 2), and the drawn frame: the separator's lines 0xF/7/8 at y=236..238, the radar's 0x3F background, the orbit circles at r=40 and r=83, planet 461's picture at (170,60) and its grey (class 3) dot |
| the interface's dispatch | `interface_redraw` sends a panel button to the right mode from all four screens (the system screen's 0/2/3/4 -> galaxy/orbit/colony/menu, the colony screen's 1 -> system, the orbit view's 1 and 4, the galaxy map's 7 and its filter checkboxes); the keys every mode sees first (the screenshot key, both help keys, F2, F5) are consumed, Esc is not but has already asked for the menu; the game-speed slider opens from the clock widget with the image's own record (x 1..0x4A) and min 1 / value = the clock speed / max 4000 in `+0x14/+0x18/+0x1C`, swallows every other event, and writes the clock back on apply; the typed name filter capitalises its first letter, drops a letter no system name starts with, and backspace shortens it; and `game_interface_loop` starts on the galaxy map by itself and runs its frame budget |
| the interface's start-up | `init_game_subsystems` (the scenario, the bounds) and the mode machine with its push stack |
| the orbit view's dialogs | each opener sets its dialog id, pushes its group and builds its rows, and the group carries the image's own title: `--orbit --orbit-dialog 1` is 3 icons + 1 slider + 2 counters titled "Resource Units Transfer", 3 is the crew transfer, 6 "Ship Crew Transfer", 10 "Colony Transfer"; the sliders start at the colony's own value and stop at `colony_apply_rate0`/`rate7`/`digsite_rate_max`, whichever is lower |
| the artifact verbs | all **70** verb addresses the 123-object table holds are answered (read straight out of the image at +0x12 and looked up in the port's own table), every one gives a label in mode 0, the two "Examine"/"Talk to" texts match `0x0A7118`/`0x0A713C`, the power toggle offers "Turn on"/"Turn off" with the flag clear/set, the ultron repair marks its three parts used, and the rainbow-world skim tops object 0x53 up by 10 and marks the planet |
| the save file | the retail `sc3_game/RESTART.DAT` is loaded chunk by chunk and every chunk's length matches what the file holds (header 0, GOLB 323, DIAG 8736, QUEU 260, SYST 792, PLAN 2056, RACE 145, OBJS 984, DIGS 336, COLO 4+26·0x50+4), the stamp `0x42861537` is on the last four bytes, the state it carries reads back (26 colonies, a 128-slot fleet array, 98 fleets, 256 ships), and a save the port writes is **exactly the same 22 390 bytes** and loads back with the same counts |
| the save and load dialogs | the eleven strings of `0x0A5D04`-`0x0AFFB0` are compared with the image's own bytes; `save_file_name`/`save_file_find_first` build "NNN.SAV"/"*.SAV" (and follow `set_save_dir`); the directory walk of `enum_save_files` is checked against an independent walk of the same directory (only names whose first character is a digit are save files - the CD's `STARnnn.SAV` ones are not), the entries come highest-number first, each one's 0x50-byte name is read out of its own file, a list built for saving starts with "[New Save File]" numbered one past the highest, and the **Save dialog is played by a scripted pump** - the pointer moves over row 0, Enter picks it, Enter keeps the clock-composed name - after which the file it wrote is a fresh save with that name in its header and the stamp on its last four bytes; Escape leaves the Load dialog without loading |
| the main menu | the five entries are at x `0x259`, y `0x121 + 0x26·i`, 0x24 by 0x24, colours 7/0xF/8, with the **empty** label and the five tooltips read out of the image at `0x0A8C5C`…`0x0A8C8C` ("HyperMelee", "Start new game", "Load a game", "Credits", "Quit"); Load is off without a save (and on when the save directory has one, which on the retail data set it does - the CD ships `STARnnn.SAV` next to the game and LEGEND.INI's `SAVEDATA` is "."); the hit test finds an entry at its corner and nothing one row below it; 1-3 human / 4 remote / 5-7 computer map to categories 0/2/1; the drawn frame uses the background pictures' colours; a tooltip is captured 20 px under the mouse and erased; and `main_menu_loop` runs its budget, returns on Quit, and **on New Game loads RESTART.DAT and enters `game_interface_loop`** |
| the story's first act | New Game's prologue schedules **seven** events at 0, 0, 1, 2, 20, 30 and 100 days and shows the six introduction messages; the nine-race test counts `0x0AE578`'s flag 1; the two fleets appear (race 4 in system 0x3D, one on planet 0x1F1 that the event does not duplicate); the two orbit hooks refuse a marker on a rainbow world and allow it elsewhere; the raid composes "Sir, we've received [another ]distress call from the Mycon on <planet>." and raises `0x0B48E9`/`0x0B4930`; and the automatic battle's matrix is the image's 29 x 29 table, a duel round costs crew, and one of two fleets survives |
| the plot after its first act | all six hooks are installed as `../src/iface.c:280-286` installs them (a/b/c/d plus the two orbit ones); the five race ids of `0x0AE58A` are 2, 4, 5, 8, 13 and the four raid targets `0x100`/`0x2B2`/`0x3A3`/`0x332` are read out of the image; `0x10D00` wipes system 0x5E, raises its flag, schedules four events at 5/1/1/10 days and ends after the third visit to 0x5E; `0x11030` builds one fleet of three race-2 ships at planet 0x123 once the five races are met; `0x11480` starts the second half and queues its fifteen-event chain (1 day to 230); `0x11270` builds the eighteen-ship fleet of system 0x2D; `0x10E50` gives a race-0x11 fleet the two handlers and a destination of 0x2A6 (which `fleet_set_destination` writes into the fleet's planet field) and clears system 0x55's flag; `0x11D40` empties artefact 1, a race-1 colony's population and raises its own flag; `0x12520` makes both races class 0 and marks artefact 0x50 used; `0x12850` refuses the player's fleet into system 0x83 without a race-0x14 ship and `0x11BC0` spends the 0x83 flag and raises 0x5C's 0x200 with two lines; `0x12960` builds twelve race-0x11 ships in the player's system; `0x11A30` moves a race-0x18 colony to race 0xC and comes back in 1..20 days; and `0x12A30` leaves no race-0x11 colony, artefact 0xF used, planet 0x2A6 and system 0x55 cleared |
| the encounters and the fleet hooks | the melee's globals are bound at the addresses the image's own code reads them (`0x14CD0`/`0x14D80`/`0x14EE0`/`0x14FD0`: `melee_device` 0x0C1284, `melee_player` 0x0C1288, `melee_menu_hidden` 0x0C15F0, `melee_names` 0x0C162C, the sides 0x0C1690, the score 0x0C1694, the class records 0x0C16B8, the rosters 0x0E5E50 / 0x0E5F18, the overflow 0x0E0570, the race→class table 0x0AEF28 and the skip-battles byte 0x0AEF62); `sector_view_reset` clears exactly what it does in the image (the per-class counts but *not* the ship count); `encounter_mark`'s three cases and `encounter_is_pending`; the roster builder takes the two fleets' live ships in fleet order with their classes and the image's score arithmetic (the class record's **first** short, `0x0C16B8 + k*0x16`); the sync back removes a dead ship from its fleet and destroys an empty one; a battle with the fights switched off destroys the loser and reports the win; a colony of another race is marked as "contact made" (planet flag 2) and its race speaks; a fleet that is not the player's says hello while the player's own does not; `fleet_arrive` runs the arriving fleet's handlers and then the encounter with the player's fleet, or stops at a handler that answers; `fleet_meet` merges two fleets of the same side and, once the plot's second half has begun, fights two hostile sides out (the shift cost the fleet test's old "a stand-in arrived" checks, which now watch the real arrival instead) |
| the battle | the image's own tables: the 27 templates at `0x0C1218` (class 1: speed 40/40, six crew, twenty energy, hull sprite set 14, death sound 3800, "Skiff") and the catalogue at `0x0C16A4` (class 1: picture `0x000E0000`, icon 50, HUD records 77/107, cost 16); **all 27 rows of the port's behaviour table are compared with the image's five function addresses**, so a mis-wired class cannot pass; then the battle itself - two ships of class 4 and 5 launched, warped in (class 0 -> 4 in fifteen frames), 600 frames of the real round loop (`melee_collision_pass`, `melee_update_world`, the AI and the weapons) in which the ships move and fire, the same seed flying the same ships twice, and one drawn frame (the starfield, the ships of both sides, the HUD bar and the two crew/energy bars) over 1000 lit pixels and more than eight colours || backends | the frames of `sdl3` and `win32` are byte identical |
| the battle as it plays (2026-11-27 evening) | `SC3_MELEE_TRACE=<file>` (driver-only, `run_melee`'s loop) writes the arena every N frames: the two ships' class, crew, energy, position, velocity, angle and facing, plus the object count (`SC3_MELEE_TRACE_EVERY`, default 60).  A whole AI-vs-AI fight reads: `--autoplay 3000 --fleet 2 --seed 1234` -> the two ships start at (5932,6353) and (1255,5705) with zero velocity, are moving at frame 120 (`vel=(-36,-60)` / `(-9,1)`), the arena holds 2 objects at the start and 20-26 through the middle (shots, missiles), side 1's crew falls 16 -> 14 -> 10 -> 9, and after both start ships die the next pair launches (class 1 vs class 9); the fight ends at frame **2119** with winner 1, side 0 at crew 0/6.  `--fleet 4 --seed 7` ends at 2249 with 18 objects in the air, and the drawn frame is **11 530-14 113 lit pixels in 119-184 colours**; two frames 540 apart differ in **0.9 %** of the pixels (the starfield is static, the ships are not).  `--hypermelee-fight --backend null --frames 400` walks the player's own route (main menu -> HyperMelee -> 'F') for 400 frames with the same checksum twice, and `--melee --loop --fleet 2 --seed 1234` runs 9810 frames of the game's own wrapper (the count is the machine's) |
| a human player's way into a battle (2026-11-27 evening) | the reported "choosing the ships for the battle leads nowhere" had one driver cause and one gap in the tests.  `run_play` handed `hyper_melee_set_frame_limit`/`melee_ui_set_frame_limit` to **every** run that passes `--frames` - and every documented invocation does - so a *window* run's pre-battle screen had a budget of those frames, and its way out of a spent budget is the way **Esc** is: `melee_ship_select_screen` answers `*slot = -1`, `melee_launch_next_ship` answers NULL, `melee_start_round` fails and `game_main_loop` returns to the HyperMelee screen (400 frames is 16 s, easily spent choosing).  The budgets are now for the `null` backend and for the `--hypermelee-fight` harness only; a player's screens are unbounded and the run is still bounded by the pump's frame budget.  The new `test_melee_launch_round` pins the route itself: two human players whose fleets are built the way the editor builds them (`fleet_roster_add_ship`), the launch screen answered by a click on slot 0, and `melee_start_round` answering 1 with `melee_state` 1, both records filled (class 5 and class 7) and two objects in the arena |
| the fleet screen and the ship select (P6) | the image's own tables, read raw: `melee_slot_pos` is 25 points at `0x0C1904` (slot 0 at (300,240), slot 1 at (348,320), the last at (540,320)) and `melee_class_info` 27 records of 0x16 bytes at `0x0C16A4` (sprite, icon, available, cost - compared field for field with the bytes); the nearest slot in a direction is recomputed by the test's own scan over those bytes, for every ship of a fleet and all four directions, `fleet_ship_slot_grab` takes a slot only when the point is inside its picture and removes its ship with the fleet's counts, the names, the score (the class's cost - and in the slot >= 0 branch **class 10's** cost, the original's own index) and the roster; the screen's one button is the image's record at `0x0E5894 + ui_button_count` (x 0x259, y 0x1B9, 0x24 by 0x24, colours 7/0xF/0x4D, the label the image's empty string, the tooltip "Exit" outside a game), Esc/clicks/the cursor keys/Enter drive it through the port's event queue exactly as `ui_get_event` delivers them, the refill replaces a mismatched fleet with the slot numbers, and `melee_launch_next_ship` asks it: a player who leaves the screen launches nothing, a click launches the class of that slot, and the launched ship record's side (`+0x29`) - and the object's own side from it - is the launcher's |
| HyperMelee's screen (P6) | driven through the event queue: the key names (`key_name(0)` = "Null", 1 = "Escape", 2 = "1", past the table empty), `melee_clear_screen` blacks the frame, the "Restart Game?" box answers Enter = OK / C = Cancel / Esc = OK and takes its two buttons back; Esc leaves the screen and the menu bar has its twelve buttons again; "1" opens the fleet editor (whose posted Done closes it) and the bar is rebuilt afterwards; the down key walks the bar and Enter takes player 2's keyboard item - the device kind and the `player2_button_state` function land in `player_input`; and F runs a whole fight through `game_main_loop`, the two fleets set up by hand: one side is out of ships at the end and the bar is the menu's again |
| the menu bar (P6) | the twelve buttons of HyperMelee's right column are the image's own: their rows are read out of `_TEXT` at `0x2FD00` (4, 0x2A, 0x50 … 0x1B9) with `sc3_data_code_at`, every record is x 0x259, 0x24 by 0x24, colours 7/15/8 with the image's empty label; the tooltips are the image's strings (the category's four per player - Human/Computer/Remote and their items - "Setup Player1/2 Fleet", "Fight"/"Restart", "Quit"), and the original's order is pinned, quirk and all: `melee_player_labels_setup` writes the category's label over buttons 0 and 5 after `melee_menubar_setup` wrote "Player1 Selection" there; the enabled logic is checked in every branch (Fight off without two fleets, a fleet that is not ready, a remote player's fleet, a mouse player beside a mouse player); the three submenu items answer their choice byte per category and player, and the human third item is the picture only when the partner is at a mouse; the redraw starts a round with the devices unset, draws over 1000 lit pixels in more than 8 colours, and a hidden bar leaves the screen alone; and the device functions are the image's: scan codes 0x4B/0x4D (from the image's own `player_keys`) give the keyboard player's 1 and 2, a mouse at the left edge turns, at the right edge turns the other way, a held left button fires, the top of the screen thrusts, and the joystick answers 0 (the port has no stick) |
| the fleet editor (P6) | the class count `main_menu_loop` writes is the catalogue's available rows, counted by the test from the raw 0x0C16A4 bytes (25 of 27 available at the retail image); `fleet_roster_add_ship` puts a class in the first free slot, counts it and adds the image's cost to the score; **the fleet file round-trips**: written as the 0x20-byte name + the 27 class counts into the game's directory ("FLEET900.SAV"), the counts and the names come back in class order, the score is the classes' costs, the side is marked ready, and `fleet_dir_has_files` sees the file and stops seeing it after it is removed; the seven catalogue rows' tooltips are the ship templates' own names (compared pointer for pointer with `melee_ship_defs[c]->tooltip`), the catalogue's scrolling answers Esc with 0x1B at once; and the screen puts twelve buttons after the bar's twelve (the rows from y 0x15 at 0x23 steps, the arrows at y 3/0x109 0x12 high, Save/Load/Reset/Done at 0x147/0x16D/0x193/0x1B9), leaves `ui_button_count` five below 24, has Load off while the directory holds no fleet, and marks a human player's side with ships ready when Done is pressed |
| the help screens (P7) | the image's own eight page lists (`0x0AF0B8`..`0x0AFFB0`, **174 pages**), decoded by the test from the raw bytes at the offsets `../src/uihelp.h` names - `flags` at +0, `value` at +2, `x`/`y` at +6/+8, `title` at +0x0A, `text` at +0x0E - and compared field for field with the port's packed record (`sizeof == 0x16`, so a struct one byte short fails); the page counts are the ones `show_help_screen`'s jump table moves into `edx` (0x37, 0x24, 0x2D, 0x1E and four times 2), every list ends with the kind-8 key prompt, mode 0 and mode 5 have none, and the four two-page lists carry their titles ("STAR CONTROL 3 HELP", "MAIN MENU HELP", "HYPER MELEE HELP", "GAME CONTROLS"); then the runs: each list plays **every page the image lists** (the picture and wait counts are recounted by the test from the same bytes - one `sub_016b90` per kind-1 page, one `ui_wait_key_or_timeout` per text page that waits, per pause page and two per prompt page), the three menu helps leave the clock paused exactly as the original does, an Esc already in the keyboard's buffer ends the main help after **one** page, another key advances instead (the two-page menu help plays both), and with a key for every wait all **0x37** pages of the main help play. `--help-screen N [--help-page P]` is the drawn half: page 1 of the main help dumps a frame of **73 colours** (the box, its border and the text) against 1 for the blank screen |
| the sound | the band of `STAR001.VOC` is read by `tools/audio_ref.py` through `Tools/vox_extractor2/sc3devoc.py`, and the port must agree with it: **3879 records, 287 empty, 150 PCM, 3442 ADPCM, 3527 8-bit / 65 16-bit**, all mono 22050 Hz, the first offsets 16384/204800/380928; the 50-byte header and the `riff_duration_ms` of nine of them (the seven effects the game plays plus two voices); the **step table** the decoder uses is the image's own 256 bytes at `0xDD8A8` (its FNV-1a equals the reference's `TAB`); the ADPCM output is pinned by the **FNV-1a of four decoded records** (1, 2, 929, 3698) - which is how the decoder's one real subtlety was found: the catch-up rule's `t1` is *per frame*, and carrying it over changes 14/486/87 samples of those records. The mixer is checked arithmetically (half scale at the centre pan, volume 64 halving it, a 16-bit source mixing like an 8-bit one, 44 100 Hz consuming two source frames per output frame, eight voices and a refused ninth, pan 0/127 as hard left/right, two voices clamping at 32767 instead of wrapping, an EOS callback firing exactly once), the slot machine by state (loaded → playing → the EOS freed it), the voice by `--audio --voice 929` pushing all 39 424 samples through the refill loop, and the produced WAV against the bank: `--audio --sfx 0xF11` peaks at **11 961** where the source's 23 922 through the centre pan predicts 11 866 |

| the start-up chain (P9/W1) | `src/game/game_startup.c` is the DOS `main` (0x12D40): the chain runs (splash, the three messages, the music trigger, `init_game_subsystems`, the save, the menu) and every body it is built from is ported by name - `system.c`, `mainpath.c`, `msgshow.c`, `gfx.c`, `sprite.c`'s graphics half, `video.c`'s mode half, `files2.c`'s path half, `upanel2.c` and `gwfile.c`'s eviction are **0 bodies left** in the ledger.  `test_startup` pins `parse_hex`, the two date/time formats of the image (`%02d/%02d/%02d` and `%02d:%02d:%02d`), the asset path layer (the image's base at 0x0A0060 is the *prefix* `STAR`, so `build_asset_path(0,210)` is `STAR210.PIC`), the `CONFIG` line's seven fields round-tripping through `sub_016b10`/`ini_get_fallback`, and that `init_autorun_demo` leaves no handle behind.  `--allow-startup-save` writes the chain's `RESTART.DAT` (into a staged copy; the retail file is untouched), `--state-save-startup` still saves the same moment, and `--no-intro` skips the intro for the tests |
| the scripted playthrough (P8/S1) | `--play --script` drives the game's own loop with a player's hand: the menu's New Game once, the galaxy map's System button, a click on planet 461 (the fleet flies and calls `orbit_enter_planet`), the system screen's Orbit button, the orbit view's Colony button, F2's save dialog (Enter on the list, Enter on the name editor) and F3's load dialog (Enter, then Y on the confirmation), then `interface_stop`.  **Re-pinned 2026-11-27, twice:** `galaxy 1@1, system 2@5, orbit 1@56, colony 3@60, pump frames 156` (the run needs 62 loop frames and ends by itself, so any `--frames` >= 100 gives the same table) and the loop-end state `sha256 84093F9D9C2F9F896B8B08D71E9B1C648CCCA9B83F890A94362F93FD563724A6`, 22 390 bytes, reproduced by two runs on two fresh stagings (the staging needs the six `*.FNT` files too - without them the screens' texts go to stderr - and `--state-save-loop` needs an **absolute** path).  The second re-pin is the conversation's push/pop (below): the system screen is now entered **twice** - once by the script and once by the `ENTER_VIEW` the dialogue's `interface_pop` sends when it ends, which is the screen re-reading its own palette.  The first re-pin was not a bigger budget: the run was *stuck*, and the two defects it exposed were the driver's own (two traps below - the pump's private clock, and a click that lived inside one interface frame).  The old table (`system 1@4, orbit 1@55, colony 3@58`, state `25486B18...69249C`) is what the same script gave before those two fixes, and `system 1@5`/`39D9A844...EA7B74` before the push/pop.  The defects the script found are traps below; `test_widget` and `test_movie` pin the ones that can be pinned |
| ICOM's dialogue palette — **STILL OPEN**, with its facts pinned (2026-11-27) | **The player's verdict after three rounds is "the problem remains": this row records what is known, not a fix.**  The three fixes that did go in and must keep working: the line's text is no longer blackened by the head's palette (`dialog_draw_portrait` ends with `dialog_palette_restore()`), a *nested* conversation no longer recolours the screen under it (`dialog_palette_restore` restores 0..0x2F only when `dialog_picture != 0`), and a clip's palette does not survive its frame.  The facts: the ICOM screen's two pictures - **`STAR800#1`** (the screen) and **`STAR800#22`** (the unit's head) - carry **full 768-byte palettes in which `entry 0xFC/0xFD/0xFE = (0,0,0)`** (`#1`'s 0xFF is white, `#22`'s is black too), and a line is drawn with **index 0xFE**, so *any* moment either picture's palette is live makes the text black.  **No headless path reproduces the defect** after those fixes: `--dialog --nested --index 0x54C` (the real ICOM route, `../src/artverb1.c:90`) and `--race 11` both show white text (index 0xFE → #FFFFFF) on every reply, and the nested one leaves the screen's low range untouched.  The player's `problems_img/screen2_problem.png` matches a `--race 11` frame **by profile** (the grey ramp `#080808/#101010/#181818…`), which is the pre-fix ICOM render.  So what is missing is the **route with the orbit view under it** and a trace of what changes *between* two replies - see "Next" item 0.  The instruments are in place: `SC3_PAL_TRACE` (twelve UI entries + low sum + stack per reply), `SC3_IFACE_TRACE` (every interface event with mode/depth/dialog), `SC3_DLINE_DIR` (a frame per reply *as the player reads it*, `textNNN.ppm` + index `textidxNNN.pgm` - the band is restored at the end of a line, so a later dump has no text in it), `--dialog --nested`.  `test_dialog` pins both halves of the low-range rule (nested leaves 0..0x2F byte for byte, a full screen restores it, 0xFC..0xFF always set) |
| a conversation is a pushed view (2026-11-27) | `race_dialog_start` is wrapped in `interface_push()`/`interface_pop()` (`../src/dlgeng.c:72` and `:174`), and that pair is what makes a conversation *over* a screen: the push sends the screen `LEAVE_VIEW`, drops the interface to mode 0 and pauses the clock; the pop re-enters the pending mode with `ENTER_VIEW`, and **every screen's open is where it reads its own palette** (`system_view_open` → `read_picture_header(0x1910000)`, `colony_view_open` → the colony record, `orbit_view_open` → its own).  The port had neither call, so a conversation ran over a live interface and nothing re-entered the screen when it ended: the screen kept the dialogue's palette and pieces of the dialogue's picture - the reported "after a dialogue with ICOM/Human/any race the palette is wrong".  Measured in the scripted run: `SC3_PAL_TRACE` shows `pushed 1  iface 1/1` on every line and the screen is entered twice (`system 2@5`); two fresh stagings reproduce the loop-end state byte for byte.  `test_mainmenu` now ends with `interface_stop()`: a test that ran the loop has to leave it stopped, or the next test's conversation pushes a screen nobody pumps (that hung the suite) |
| the players of HyperMelee (P7/H5.2) | `load_player_configs` (0x2EF20) is `src/game/game_player_cfg.c`'s, the body of `../src/wip/plcfgwip.c`: it reads LEGEND.INI's `PLAYER1=`/`PLAYER2=` lines - the device of `melee_devices` (0x0C132C), a keyboard's five key *names* (0x0C13EC, `_` for a space, an unknown name keeping `default_keys` 0x0C13C4), a joystick's four calibration fields, a mouse's two axes, and a serial link's port/speed/modem mode and number.  `sub_06e8bc` (0x6E8BC) is ported from its disassembly: ASCII, folding A-Z only.  `test_player_cfg` pins the **eleven devices** against the image's own 10-byte records (`KEYBOARD1`…`CABLE`: kinds 1,1,2,2,3,5,6,7,4,4,4, links 0…0,3,2,1, the button VAs 0x41D60/0x41DC0/0x41C20/0x41CC0/0x41E20/0x43140), both `default_keys` rows (`{0x4B,0x4D,0x48,0x1D,0x38}`/`{0x2E,0x30,0x2F,0x2D,0x2C}`), the key-name lookup in both directions (`"Escape"`/`"escape"`/`"Up Arrow"` → 1/1/0x48, `key_name(0x4B)` = "Left Arrow"), and **three whole lines**: a keyboard's five keys (`Up_Arrow escape Bogus Left_Arrow Space` → 0x48, 1, *the default of that position*, 0x4B, 0x39), a modem's `2 14400 D5551234` (port, speed, mode 1 = dial, the number, `dat_0c15f2` = 1, link 2), and a modem with `9 777 A` (port 1, speed 9600, mode 2 = answer, the number left as the previous line wrote it - the original's `A` branch does not clear it, its `default` branch does) |
| the colony screen's palette and its buildings (2026-11-27) | the screen is presented with the **colony's own** palette: `read_picture_header(planet % 21 + 0x2CB0015)`'s 768 bytes, and `palette_lut` still holds them after `colony_view_open` ran (a test compares the whole LUT against the record's colours, so a picture that writes its cached palette back over the screen fails it).  The facility family is the image's own `race_get_kind` (0x286E0): `test_colony_view` decodes the **jump table at 0x28668** (`sc3_data_code_at`, 0x1D dwords whose four targets return 3/1/2/0) and compares every race's kind, pins `> 0x1C` → 0, the Humans → **2**, and that the empty stored-object icon is `0x02D0002D` (STAR720#0x2D, not a pack-0 picture).  With that fixed the dumped colony frame is **242-248 colours, 2.9 % black** against the reference's 240 / 2.8 % (it was 95.3 % of the pixels wrong before: the frame was presented with `STAR000#0`'s palette) |
| the dialogue screen through a clip (2026-11-27) | the frame around the head keeps the dialogue's palette **while the head animates**: every dialogue clip is a `.Q` whose palette chunk pushes 0xF8 entries into `palette_lut`, and those entries are **black in 0..0x2F** (48 of 48 in STAR195/198/202/208/210/213) while the screen's frame picture owns exactly 0..0x2F.  `test_dialog` opens the Humans' own idle clip (race 10, key 2 → 2), calls `dialog_clip_frame()` and requires `palette_lut[0..0x90)` to be the picture's palette again.  Measured on the frames: `--dialog --dump` writes three of them - `.open`, the frame **inside** the first clip, and `.end` - and the middle one is **242 colours / 1.6 % black** against the correct reference's 243 / 1.5 %, where the reported defect was 58.6 % black (Human) and 51.3 % pure blue (Daktaklakpak) |
| the star labels of the galaxy map (2026-11-27) | a label's panel is **one 0x12 row per icon row** (`../src/wip/galinwip.c:96`: `bottom = n * 18 + y + 0x11`, `n` the four toggle×present products) and never taller than four; `galaxy_star_info_box_bottom()` is the handle the test uses, and `galaxy_star_status_rows` is pinned as a *width* (`rows * 27`) because its caller adds it to the left edge - the port multiplied it into the height and the panel ran off the bottom of the screen.  The four icon rows are each their own test (they used to be nested inside the colonies one), the fuel-view tint `sub_015450` is called again (`../src/wip/galinwip.c:131-132`), and the two single icons are the image's own: **fuel = 0xDC001E** (`dat_0e156c`, `../src/galload.c:107`, drawn by `galaxy_draw_fuel_icons`) and **artifact = 0xC80075** (`dat_0e1c5c`, `../src/galload.c:109`, drawn by `galaxy_draw_artifact_icon`; the port had them swapped) |
| the transparent colour of a blit (2026-11-27) | the image's byte at **`0x0DC6D5`** - `names.csv`: "unsigned char: skipped by blit modes 4 and 5" - is **0xFF**, and 0xFF is the background of every melee sprite (the pre-battle tile of the Precursor's `0x80000` is 4318 of 87x92 pixels; a battle hull 490 of 2000).  `test_system` compares the module's `transparent_color` with that byte, and the scaled blit of the melee (`game_melee_view.c`) skips 0xFF as well - `disasm.py 410A0` tests it twice (0x4129A `cmp cl,0xff`, and in the flash arm 0x412DC `inc cl / je`).  The port had started the colour at **0** and skipped 0 in the melee blit, so every tile and hull was drawn inside a filled rectangle of the palette's 0xFF colour - a bright blue - while the genuinely black pixels of the pictures were dropped.  What that cost, measured: the colony frame went from **8.37 %** of its pixels differing from the reference to **0.99 %** (the facility icons 12.3 % → 0.7 %), and the system screen's frame at Helios from 1.35 % to **0.74 %** with its 1937 blue pixels down to 41 |
| the system screen: the sun's area and the turning planet (2026-11-27) | the clear of the planets' area starts at the **left edge of the first planet's box**: `../src/sysview2.c:86-87` is `r1 - r2 - 2` on the first planet, which in that file's struct is `+0x1C` (`x`) minus `+0x20` (`r`) - for Helios's planet 458, `79 - 14 - 2 = 63`.  The port computed `r - rx` (a radius minus a *radar* coordinate) and got **1**, so the clear filled over the system's sun: the frame at Helios-1 carried a black rectangle where the sun is.  `test_system` pins the margin (63), and the sun's 5046 yellow pixels against the reference's 5076.  **The planet under the fleet turns**: `planet_draw_orbit_anim` (0x22A60) draws frame `pl->pic + i` of 32, one step per 60 ms, and the test drives the game clock itself - it requires the 32 frames to load, each to be the planet's own record (`pic + i`), the index to advance with the clock, and the drawn picture to differ between two frames.  `--system-screen 61 --orbit-at 458 --frames 30` against `--frames 300` differ in **384 pixels, every one inside planet 458's box** (x 66..91, y 80..106), and both frames match `problems_img/Helios1_solve.png` on 99.5 % of their pixels |
| the menu's Load entry and the save loader (H1.4) | `--play --menu-choice 2` now loads a game: `play_pump_menu_load` (the driver's hand, installed by `game_startup_options.menu_pump` *after* the intro, so its `poll_key` guards see nothing) plays the load dialog exactly as the scripted run's F3 does - the pointer onto the list's first row, Enter, Y - and presses through whatever conversation the loaded game opens.  `sc3_game\STAR000.SAV` (a dialog-written save, 22 470 bytes = the 0x50-byte name header + the 22 390-byte state) loads: **the loop ran 60 frame(s), 26 colonies, last screen mode 1**.  The same run on a *headerless* state save (`--state-save-loop`'s own file, the shape `RESTART.DAT` has) used to **hang with no output at all**; now the loader stops at the end of the file, `load_game` refuses a file whose stamp does not follow its last chunk, the dialog reports the refusal, and the run says `the loop ran 0 frame(s)`.  `test_saveload` pins both halves (a headerless file loaded through the dialog's shape is refused, the real save still loads afterwards with 26 colonies and a 128-slot fleet array) |
| the ICOM dialogue's palette (2026-11-27 evening, **the player's last open report**) | the conversation's low range belongs to the picture **the conversation draws**, and `../src/dlgeng.c:23` restores it for **`dialog_picture == 0x3200000` only** (machine code `056384 cmp dword ptr [dialog_picture], 0x3200000` / `05638e jne`); the port's `dialog_picture != 0` also fired for ICOM, whose conversation draws `STAR800#1` (`0x3200001`) with a **full 768-byte palette** whose 0..0x2F differ from `#0`'s 144-byte chunk in **47 of 48** entries.  `test_dialog` pins the three cases (the frame keeps its own copy, a nested conversation leaves 0..0x2F byte for byte, **ICOM keeps its own 0..0x2F**) and that `0xFC..0xFF` are the line's four shades in all of them.  Measured: the frame changed **28.30 %** of its pixels; its colour profile went from `(32,56,81) 16.4 % / (81,85,81) 9.9 %` to `(8,8,8) 18.4 % / (16,16,16) 16.4 % / (24,24,24) 9.9 % / (65,65,65) 7.7 % / (32,32,32) 7.7 %`, which is `problems_img/Icom_correct_color.png` (18.3 / 16.3 / 9.9 / 7.7 / 7.7) to a tenth of a percent; `SC3_PAL_TRACE`'s low sum is **14776** = `STAR800#1`'s own 756 bytes (it was 16968).  `--orbit-verb VA` drives the real route - `--orbit --system 61 --orbit-verb 0x29C90` says `"Talk to"` and walks nodes 3371 → 3459 → 3372 with `picture 0x03200001` |
| the melee screens headless (2026-11-27 evening) | `melee_ship_select_screen`'s loop leaves on a key, a click or the port-only budget (`melee_ui_frame_spent`), and `game_selftest_run` now sets `melee_ui_set_frame_limit(20000)` for every test - before that, a test that reached it with an empty event queue spun for ever (`test_melee_fleet` alone hung; the rare full-suite hang in `test_melee_hm` was the same shape).  A posted click carries the *mouse's* position (`ui_post_event` reads it), and `mouse_get_state` no longer leaves the caller's shorts unwritten while the mouse has not been framed - it used to hand `ui_post_event` (-29812, 0), which missed every slot.  `fleet_post_click` frames the mouse before warping.  `SC3_ONLY_TEST=melee_fleet`: hangs before, **204 checks / 0 failures** after |
| the self test's `0xC0000374` (2026-11-27 evening) | `load_ini_and_cmdline_overrides` wrote its terminator at `ini_text[ini_text_size]` - **one byte past** the `strlen + 1`-byte block (`../src/ini.c:48` writes `[ini_text_size - 1]`), which is a heap header of the *next* block: `test_player_cfg` alone crashed **15 runs in 200**, and after the fix **0 in 300**, with `{ini, player_cfg}` at 0 in 300 and the whole suite at 0 real failures in 100 (that loop's single non-zero exit was the hang of "Next" item 2, killed by hand - closed too, see the row above).  `ini_set`'s prepend had the matching off-by-one (`ini_text_size` read as "what must move" but stored as the new length, so the NUL stayed behind and `ini_strupr` wrote past the buffer); both are fixed and `test_ini` pins the account (`ini_text_size == strlen + 1` after a set and after a delete) and the whole text of a prepend-after-delete.  The instruments are `SC3_ONLY_TEST` (a subset of the tests), `SC3_HEAP_VALIDATE` (`HeapValidate` after every test - Windows' own validator, because the CRT's guard bytes never see this one), `SC3_PROGRESS` (a line per section of the melee tests: a hang prints no banner) and `SC3_CRASH_TRACE` (a vectored handler that prints the exception, a stack backtrace and the image's base, resolved through the linker's `/MAP`) |
| the battle in a *window* (2026-11-27, second round) | three defects of the window path, all invisible to a headless run, are fixed in the code: **(1) the clock only moved when a pump fed it.**  `get_ticks()` is `sc3_clock_ms()`, which changes only when somebody calls `sc3_clock_update` - and `../src/mframe.c` paces a battle frame with `while (get_ticks() < NEXT_FRAME());`, while a `--play` battle calls neither `ui_get_event` nor anything else that pumps.  So the second battle frame waited for a clock that could not move: the game stopped with the pre-battle picture on screen.  The `win32` and `sdl3` backends now register their own millisecond clock (`sc3_clock_set_source`, `sc3_clock.h`, the way the original's PIT counts by itself); the headless backend and every test still drive time through `sc3_clock_update`, so **the pinned headless numbers did not move** (26 colonies / 300 frames / 9 story messages / 0 unported, re-run after the change, and `test_clock_source` pins both halves of the rule).  **(2) the battle was never presented.**  `melee_frame_step` shows a frame through `melee_set_present`, and nothing in a `--play` run installed it: the fight was neither shown nor steered (no `input_frame`, so the ships' devices read a frozen mouse).  `run_play` installs `play_melee_present` - the pump itself: poll, `input_frame`, present - for a window run, and never for the headless or the scripted one.  **(3) a window run was *frozen*, not ended, when `--frames` was spent or the window closed.**  `play_pump_frame` returned 0 and with it went the input, the clock and the picture - a player saw a dead window, which is exactly how "choosing the ships for the battle leads nowhere" looks from outside.  It now leaves the game the way Quit does (`play_request_stop`: a one-frame budget for the interface, the main menu, HyperMelee and the melee screens, plus `interface_stop()`), and keeps *framing the input* while the screens unwind, because their own waits end only on input (`mouse_wait_release`'s `while (mouse_buttons()) pump();`).  The pump also presents (and counts) one frame per `PLAY_FRAME_MS` (60 Hz), so `--frames` is a number of game frames and not of `ui_get_event` calls, which a spinning screen makes hundreds to the second.  Observed after the change: a window run of the HyperMelee screen with `--frames 60` reports `hypermelee 12 button(s), ... left by budget` and **ends** (before it hung for ever), and `--play --menu-choice 1 --frames 300` still prints its pinned numbers.  **Not verified: the flight itself.**  The harness route (`--hypermelee-fight --hypermelee-fleets` on a staged copy) still hung before its own trace could say where, the end-to-end window runs were then stopped by the user's request, and a *stale Release exe* (see the `build_win32.bat` trap) made two of those runs meaningless.  So the player's own route into the battle still wants a human's eye, which is what the handoff says |


| the arena is cleared every frame - the player's "trail" (2026-11-27, third round) | the report of the first battle a player could actually see: "the tiles leave a long trail of themselves - the stars, the planet and the ships".  Cause: the image's `dat_0c198e` - the "inverted play area" of Alt-F6 - is **1** in `SC3.EXE`'s data, and in the original that flag selects the cheap redraw: `melee_frame_step` then *skips* its `set_color(0); fill_rect_engine(0, 0x18, 0x27F, 0x1DF, 2)` and the loop repaints only the rows that changed.  The port never implemented that path (its model is one presented frame), so honouring the flag meant **nothing cleared the arena**: every drawn frame landed on the last one and each object kept a copy of itself where it used to be.  The reference renderer answers it the other way, which is what the port now does: `Tools/game_sim/battle.py` clears the frame at the top of every frame (`scr.clear(0)`, lines 377 and 2646) and draws the scene from the state, with no "changed rows" mode at all.  The port switches the flag off where the battle is bound (`game_melee_init`, `game_melee.c`), and Alt-F6 no longer turns it back on (`melee_hotkey_handler`).  **Measured** in `test_melee`: the arena is painted with a marker colour and one frame is drawn through `melee_frame_step` - with the image's own flag (1) **more than 90 % of the marker survives** (that is the trail), with the port's flag (0) **less than 1 %** does; the gate stayed green (3116 checks / 0 failures, ctest 2/2, save oracle byte for byte).  A note for the next reader: the headless battle dumps (`--melee --dump`) can never show this - `game_melee_battle_frame` does not draw, the dumped frame is drawn once just before the dump, and `melee_redraw_scene` clears unconditionally; only `melee_frame_step` (the game's own loop) carries the guarded clear |

| the isometric view (2026-11-27, fourth round) | the port had forced the *flat* view (`MW_AT(VA_VIEW_3D) = 0` in `melee_frame_step` and in `game_main_loop`), while the image's own `dat_0c197c` is **1**: a battle starts **isometric** and F5 switches to the flat one - the reference renderer states the same (`Tools/game_sim/battle.py`: `ISO_DEFAULT = True`, `F5` = iso ↔ flat).  The view is ported now in `src/game/game_melee_iso.c`, from sources that already existed and were verified: `../src/wip/misowip.c`'s `melee_iso_project` (0x405B0), `../src/misocam.c`'s `melee_camera_iso_update` (0x40FA0, `equiv.py`-matched), `../src/wip/misowp2.c`'s `melee_render_iso_scene` (0x40810, behaviour equal to the original) and `../src/miso.c`'s `melee_grid_init`/`melee_view_reset`/`melee_grid_clear(_checked)` (0x40480-0x405AF).  The data is the image's: `melee_view_angle` (0x0C2210, 0xC0 in a battle), the eye (`0x0E9038/0x0E903C/0x0E9040` - the reset writes 0/0/0x2800 as `Tools/game_sim`'s reverse engineering of the original says), the zoom `0x0E9044` (700..3000 = the ships' distance), the pitch `0x0E9046` (0x0E), the point looked at (`0x0C2214/0x0C2218`), the star plane's switch `0x0C1980` (0 = off, F6 turns it on) and the projected list's 512 records (`0x0E8030`).  The iso pictures are the **second** picture set of a sprite set (`sets2`, +0x12), which the port already loads.  `melee_frame_step` now takes the original's branch (`../src/mframe.c:58-66`: 3D → `melee_camera_iso_update`, else the guarded flat clear + `melee_render_2d_scene`), `melee_redraw_scene` mirrors `../src/mscene.c:39-41` (grid clear, `melee_view_reset` and the iso scene in 3D, the flat render otherwise), and F5/F6/F7 are the image's own cases (`../src/mhotkey.c:96-125`; F7 does nothing in 3D).  **Pinned** in `test_melee`: the iso frame differs from the flat one (FNV of the framebuffer), carries more than 100 lit pixels, and clears the arena like the flat one
| a held key is released - the player's "the ship flies itself in a spiral" (2026-11-27, fourth round) | the report was exactly what a stuck key does: touch a turn/thrust key once and the ship turns and thrusts for ever.  Cause: **the backends never delivered a key release**.  The original's int 9 handler is an interrupt, so every key-up reaches `input_scan_code` by itself; a backend can only hand the port a *queue of presses* (`sc3_input_pop_key`) beside the held mask (`in->key_down`), and `win32`/`sdl3` queued the presses alone - so `input_scan_code` never saw a key-up, `key_state[scan]` stayed 1 for the whole session, and the battle's device functions read exactly that (`player1_button_state`'s `key_down`).  Two fixes, one at each end: `input_frame` now reconciles the port's `key_state[]` against the backend's authoritative `in->key_down[]` (every key the backend reports up is released once, the way int 9 would have), and both backends push the release (`scan | 0x80`, the DOS convention) as well.  `test_input` pins it with a frame whose queue carries no release at all - the shape the window backends used to have.  Two consequences of the same hour: **Esc no longer quits the process** (`win.quit`/`sdl.quit` on ESC in both backends - Esc is the melee's "leave the battle" and the menu's Quit, and it used to kill the run), and the *mouse* player's steering is the original's own (absolute mode: the pointer near the top thrusts, near an edge turns - `dat_0e5e44/0e5e45` are 0 in the image; the device setup switches them to relative) |


| the HUD's black square - a clip, not a colour (2026-11-27, fifth round) | after the isometric view went in, the player reported "the top panel with the ship's stats is covered by a black square".  Cause: **the port's blit is clip-aware (`blit_clipped`) while the original's is not**, and the battle's screen-space HUD (rows 0..0x17, above the arena) is drawn *after* a renderer that sets the arena's clip.  `melee_render_2d_scene` ends with `reset_clip_rect()` for exactly that reason (`game_melee_view.c:204`); the new `melee_render_iso_scene` did not - so the arena's clip stayed set and the HUD (drawn next, in `melee_redraw_scene` and on every `dat_0c2204` refresh) was cut away whole, leaving the panel's black background.  `../src/wip/misowp2.c`'s body has no such reset because the original's blit does not care.  `melee_render_iso_scene` now ends with `reset_clip_rect()` too, and the frame is *measured*: `SC3_TEST_DUMP=<file>` (test-only, free when unset) writes the frame the game's own loop just drew - before the fix its rows 0..23 were black from x=0 to 597, after it the bar and both ship panels are back.  The lesson is the one the trail taught: a port deviation inside a *shared* primitive (here the clip check in the blit) has to be compensated where the original relied on it not existing |
| `SC3_CRASH_TRACE` for the **game** exe (2026-11-27, fifth round) | the instrument existed only in the test runner, where it was invented; the player's crash (a won battle in the campaign, right after the victory tune) happens in the *game*, so `main()` installs the same last-chance filter when the switch is set (`src/game/game_crash.c`, with `tests/test_main.c`'s declarations): the exception code, the faulting instruction, the image's runtime base and a backtrace resolved through the linker's `/MAP`. |
| a conversation inside a conversation - the won battle in the campaign (2026-11-27, fifth round; the nesting removed in the sixth) | the player's report: winning a campaign fight (the Daktaklakpak) broke the game instead of continuing it, and it broke again after the first fix.  Two layers were wrong.  **(1) The push/pop bookkeeping.**  The slot that fought calls `encounter_run_melee`, and a **win** runs `event_battle_challenge(race)` -> `race_dialog_start(0xB, node)` (`game_story.c:686`, ICOM's comment) from inside the conversation that started the fight.  The engine kept one `dialog_pushed` flag: the inner call overwrote it, and the outer conversation then read 0 and skipped **its** `interface_pop` - the interface stayed `depth == 1`, mode 0, the clock paused, no screen for ever.  `race_dialog_start` now keeps this call's push and the caller's flag **in locals** (a static was tried first and the inner call made the outer one skip again).  **(2) The nesting itself**, which is why the crash survived that fix: one slot of the port's engine runs an entire nested walk - text contexts, picture, palette, choice buffering - while the outer walk is parked inside `dialog_handle_slot`, and the outer one then continues with what the inner one left behind.  `../src/dlgeng.c:162-171` nests this on purpose and the original survives it; the port does not.  So `event_battle_challenge` now *queues* the comment when a conversation is live (`dialog_challenge_defer`) and the end of `race_dialog_start` starts it once the conversation has ended and the stack is back (`dialog_challenge_pending`/`_take`): the player hears ICOM right after the fight, one conversation later, and nothing is nested |
| the credits: the fade and the music (2026-11-27, fifth round) | two defects, both measured against `Tools/game_sim/credits.py`.  **(1) The reveal was invisible.**  In the original `set_palette_range` *is* the DAC write, so `../src/halfspr.c`'s `sub_013f60` (the line's colour grown 0..0x3E in 32 steps of 20 ms) and `fade_out_palette`/`fade_in_palette` are visible step by step.  The port's LUT is presented with the next *frame* and those loops draw nothing in between: the line jumped in and the fade-out was never seen.  `game_video.h` gained a port-only present hook (`game_video_set_present_hook`), `commit_palette` and both fade helpers call it per step, the credits commit after each palette write, and `run_play` installs `play_present_now` for a window run (a headless run and a test leave it unset - free).  **(2) The music never played.**  The credits fade the current tune out with `music_set_sequence_volume(-2, 0, 2000)` and then start track 6, and the port's *sequence* volume is one global - so the new track inherited the 0 and played silently for the whole show.  In AIL every sequence carries its own volume and a new one starts at full (the master is the volume screen's).  `music_start` resets it to 0x7F when a sequence starts.  Pinned in `test_credits`: a committed palette and a fade each reach the present hook (`>= 1`, `>= 0x10` steps) |
| a won battle's comment is queued, and the queue really runs (2026-11-28) | `race_dialog_start` is a **wrapper** around `race_dialog_start_body` that counts the calls (`dialog_call_depth`), so `dialog_is_running()` answers "a conversation is on the stack" for the whole call - the walk *and* the tail.  That is the question a won fight's tail asks (`event_battle_challenge`, `../src/dlgeng.c:162-171`): it used to be answered from `tree_depth` (a count of **walks**), which is 0 there because the slot's `run(node)` has returned, so the comment was nested inside the conversation's own tail and the queue (`dialog_challenge_defer`/`_take`) never fired.  Now the outermost wrapper starts the queued comment after the body has returned, with `dialog_nested` cleared.  Pinned in `test_story`: a queued comment plus a real conversation (race 10, node 0x54C, `test_choose_first_unasked`) - ICOM's comment speaks (nodes 0xD05..0xD07), **every** line of the whole chain is said at `dialog_is_running() == 1` (a nested conversation says its lines at 2), and `dialog_call_depth_get()` is back to 0.  A temporary build that starts the comment inside the conversation's frame fails it, so the check bites.  The pinned runs did not move: the scripted playthrough (`galaxy 1@1, system 2@5, orbit 1@56, colony 3@60, pump 156`, state `84093F9D...3724A6`), `--melee --autoplay 3000` = 2119, `--play --frames 300` = 300 / 9 story / 0 unported |
| the system screen's fleet window keeps its fleet (2026-11-28) | the player's "the cursor is pushed away" / "I can click a friendly fleet, but then the controls detach and I cannot move it from planet to planet" was the **system screen**, and the defect was one wrong button: `system_view_click`'s first block is `../src/svpick2.c:144`'s `if (dat_0e2819)`, and `../src/svpick.c:59` sets 0x0E2819 on `b == 2` - the **right** click - while the left *release* (0x0E2818) is what `:151` uses for the drag.  The port asked `sv_release_left`, so the mouse-up of every left click cleared the fleet window (`sv_window_fleet = -1`, mode 0) and the next click on a planet moved the *command* fleet instead of the selected one.  `system_view_refresh`'s redraw condition (`../src/svradar2.c:115` = `0x0E281C \|\| 0x0E2818 \|\| 0x0E2819`) was missing the right click as well, so a de-activation left the window drawn.  Pinned in `test_system`, which drives a real mouse through `input_frame` (press, its release, a right click) at a radar marker computed from the fleet's own record: a right click empties the window, a left press picks the fleet and mode 2, **its own release keeps it**, a planet's radar dot then sends *that* fleet there (`fleet_get(fleet_i)->planet == 458`), and a right click de-activates again.  Restoring the old flag fails 3 of those checks |

Function bodies are copied from `../src` (or the `../src/wip` drafts, which
`equiv.py` verified). Only these edits are made:

1. `#pragma aux` inline assembler → portable C (17 places; `sc3_fixed.h`).
2. DOS/BIOS/port I/O → the platform layer. `kbd`, `mouse*`, `serial`, `ipx*`,
   `modem*`, `mem*` (~180 functions) are **never** ported.
3. Globals that were absolute addresses (`extern int race_table[29]`) → pointers
   bound inside the loaded image by a `*_init_world(&data)` function.
4. Pointers stored *inside* the data (e.g. `struct star_system.name`) → resolved
   through `world_at(va)`, never cast.
5. Casts for `/W4`, and a bounds check where the original reads out of bounds
   (documented at each place: `fleet_get`, `fleet_tally_ships`, the text cache).
6. Anything whose subsystem is not ported → a stand-in in `game_hooks.c` with the
   original signature, usually counting its calls (`hook_ui_events`,
   `hook_fleet_arrivals`, `hook_text_pages`) so a test can prove the ported code
   reaches it. The event pump (`poll_event`, `poll_key`) is one of them: it lets
   the `- MORE -` pause run without a keyboard.

## How much is left

Two numbers, because there are two projects here.

**The reconstruction** (`../src`, the byte-exact rewrite the port copies from) is
measured by `py Tools/rebuild/progress.py --cached`: **2134 of 2412 functions
byte-identical (88.5%), 60.2% of the bytes**.  The functions that still differ
are the big ones, and they are exactly the subsystems the port has not reached:
the screens (the melee - 0x3D000-0x40000 - is ported now: P4 and P5 took the
battle, the weapons module included).

**The port** has **5 counted stand-ins** left in `game_hooks.c` - the list in
`game_hooks.h` *is* the remaining work, and the table below adds up to the
number (one encounter marker, three cursor functions, one "wait for the player";
the dialogue engine's four routing functions are the last row and are counted
apart, because they forward to the ported slots).  (The count was 15 before P6/P7
removed the melee screen, the game-over screen, the credits, LEGEND.INI and the
help screens, 8 before the volume panel and the screenshot were ported, and
6 until the 2026-11-27 session wrote `load_player_configs` for real;
`quests_all_done`/`quest_any_planet_marked` are game_story.c bodies since W4, so
the "melee and encounters" row is down to `orbit_planet_mark`.)
Grouped:

| group | how many | what it is |
|---|---|---|
| melee and encounters | 1 | `orbit_planet_mark` - the encounters and the two fleet hooks are ported (`game_encounter.c`, P1), the *battle* is real (`game_melee*.c`, P4+P5), the melee's set-up screen (`game_melee_hm.c`, P6), the game-over screen (`game_gameover.c`, P7) and the story's two quest questions (`game_story.c`, W4) are ported, so only the one marker is left |
| audio | - | **done** (P2): the AIL surface, the voice, the mixer and the banks are `game_audio*.c` |
| menus | 0 | **done**: the help screens (`game_uihelp.c`), the volume panel (`game_volume.c`, F5 and the mode-6 entry), the melee set-up screen (`game_melee_hm.c`), the credits (`game_credits.c`) and `load_player_configs` (`game_player_cfg.c`, 0x2EF20 - LEGEND.INI's `PLAYER1=`/`PLAYER2=` lines) |
| message boxes and the plot's screens | 0 | `show_message_by_id` is ported (`game_movie.c` plays the movie); what is left of the group is the status bar, which is not a counted stand-in |
| LEGEND.INI | 0 | **done** (`game_ini.c`): the parser, the reader and the writer, and the lines the game keeps in it (`PLAYERn=`, the `CONFIG`/`SECTOR` fields, `sub_016b10`'s audio options) are read and written by the modules that own them |
| timing, cursor, misc | 4 | `set_cursor_*` (three - the host draws the pointer, a docs-only decision) and `sub_015fd0` (the "wait until the player has read this" of a few artifact verbs); `gui_draw_tooltip` and `save_screenshot_pcx` were two of these and are ported (`game_widget.c`, `game_pcx.c`) |
| the dialogue engine's tables | 4 | `dialog_node_slot`/`dialog_list_slot`/`dialog_dyn_node`/`dialog_dyn_text` - not stand-ins really: they *route* an index to the ported slots, and answer "unported" only for the computed texts of `0x0CA9C0` |
| netplay | - | not counted at all: `ipx*`, `net*`, `modem*`, `serial*` are ~100 functions and the port intends to leave them out |

**The port against the reconstruction, by function name:** **2 038 of 2 338**
distinct names of `../src` (+`wip`) have a port of the same name (87.2 %), 300 do
not, and 69 modules have something missing — `portable_docs/UNPORTED.md`,
regenerated by `py tools/unported.py --md portable_docs/UNPORTED.md`.  Read its
per-module lists as a checklist: a *renamed* body shows up as missing (`init_audio`
→ `audio_start`, `sub_0598c0` → `slot07_sub8c0`, the 313 dialogue sub-handlers)
and so does a body the generator kept under a comment marker (`/* sub_05ad10 */`
above the port's `hint01_node`), and the host-layer replacements (`memhnd.c`,
`filesio.c`, `cd.c`, `pcx*`, `mouse*`, `kbd*`) are missing *by design*.

**That split is now measured, not guessed:** `portable_docs/PORTING-BACKLOG.md`
(`py tools/audit.py --md portable_docs/PORTING-BACKLOG.md`) classifies every
missing name and finds **no body left** (**0 to port, 0 to glance at**): every
one of the 635 is either **renamed** (451: the body is in the port under another
name, proposed from the call graph, from the slot-address rule or from the
`/* sub_XXXXXX */` marker the generator writes) or **replaced by the host layer**
(184: `mem*`, `files*`, `cd*`, `pcx*`, `pit`, `mouse*`, `kbd*`,
`sndail.c`'s DPMI half, netplay, the isometric view).  It also lists the names
`../src` *calls* but never defines — the AIL/VESA/CRT region above `0x6E6B0`,
`sub_09009a` among them.

**And it is per file, which is what a session works from:**
`portable_docs/PORTING-LEDGER.md` (`py tools/ledger.py`) — 549 files of `../src`,
of which **all 549 have nothing left** — the last six files closed with
`colony_draw_object_counts` (the array *was* in `names.csv`: 0x0B0988),
`melee_draw_starfield` (already ported as `game_melee_draw_starfield`),
`q_movie_blank_palette`/`q_movie_restore_palette` (now real bodies),
`dialog_clip_set_after`/`before`, `sprite_draw_picture_into` and
`system_view_draw_planet_tooltip` (which also replaces two `hook_ui_events`
stand-ins).  The hand half is
`tools/ledger_notes.tsv` (`reviewed` / `in-progress` / `blocked` / `skip`), and
`py tools/ledger.py --check` **fails** when a file marked `reviewed` still has
bodies to port — that is the rule that keeps a file from being walked twice.

**The state channel.**  The DOS build writes `RESTART.DAT` itself on every start,
and it is deterministic: two runs give sha256 `C1842734A038874855CDFC0EF2EBC078A9DB2C1E59B1151743314C71D4089FDD`,
22 390 bytes, byte-identical to the shipped file.  `--state-save-startup` makes
the port save that same moment, so the two files compare chunk by chunk
(`ORACLE.md`) — and **they now agree byte for byte**: the same 22 390 bytes, the
same sha256, all eleven chunks identical.  Closing them fixed three *real* bugs
of the app, not comparison artefacts: the dialogue engine was never bound outside
the tests (its 8 736-byte DIAG chunk saved as zeros), `fleets_init_scenario`
dropped `../src/fleet.c:44`'s `!d->collected` test (3 fleets and 3 ships too
many), and the driver overwrote the image's own `current_system` (0x3D, Helios)
with its default 0.  `tools/oracle/save_oracle.py` runs the comparison as a gate
step after ctest, so a regression cannot pass.  The in-image harness under
`tools/oracle/patch_image.py` is abandoned — see the DOSBox trap.

**A playable single-player game needs, in the order I would take it:**

1. ~~`../src/story2.c` .. `story8.c`~~ - **done**: the whole plot is ported
   (`src/game/game_story.c`, 0x10320-0x12D3F).  What it does not have is the
   status bar (`upanel*.c`): the lines play through the ported
   `show_message_by_id` and the movie player, but there is no bar to read them
   in.  (The endings are ported now: `game_over_screen` and the credits are
   game_gameover.c / game_credits.c.)
2. ~~The save/load dialogs~~ - **done**: `src/game/game_savedlg.c` is
   `savedlg.c` .. `savedlg4.c` + `wip/savdlwip.c` (16 functions, 0x17170-0x17F5F),
   the directory walk included, so `any_save_file_exists` is real, the mode-6
   menu's Load entry follows it and a save the player makes is listed and loadable.
3. The status bar (`upanel*.c`): `show_message_by_id` is ported (it plays the
   movie, `game_movie.c`), so the plot's lines are seen; what the port lacks is
   the bar of text they would sit in.  (The two endings are ported: the game-over
   screen and the credits.)
4. ~~The help screens (`uihelp*.c`)~~ - **done** (`src/game/game_uihelp.c`: the
   eight page lists, `ui_draw_help_frame`, `ui_wait_key_or_timeout`,
   `ui_play_help_pages` and `show_help_screen`; `--help-screen N` draws them).
   What is left of the group is the volume screen (`sndvol.c`, `sndfxvol.c`,
   `wip/uivolwip.c`), one of the start-up's leftovers.  (LEGEND.INI is ported:
   `game_ini.c` parses, reads and writes it; the path keys
   PICDATA/VOCDATA/QDATA/SAVEDATA are read but not applied - `--data` carries the
   port's data directory - and `init_game_paths`' startup is the port's own
   `run_play`.)
5. Encounters (`encount.c`, `encmelee.c`, `encdlg.c`): the first contact with a
   fleet, the fight-or-talk choice, the autoresolve that is already ported.
6. ~~**Melee**~~ - **done** (P4 and P5): the arena, the objects, the ships, the
   twenty-seven classes' weapons and AI, the collisions and the round loop all
   run; `--melee` flies a battle with no hand on the keyboard.  P6 adds the
   player's side of it (the set-up screens and the device setup).
7. Audio: a mixer behind the AIL surface (~69 functions).  `Tools/opl3/` already
   renders the music offline, so this is a mixer, not a decoder.

## Next, in the order I would take it

**Nothing below is red any more.**  The gate is green - `3132` checks / 0 failures,
ctest 2/2, 0 warnings, the retail `RESTART.DAT` byte for byte, the ledger 549 files /
0 bodies - and **all 55 tests pass on their own** (`SC3_ONLY_TEST=<name>`), which is
what makes a bisect possible.  Items 0-3 below are the *record* of the last session's
work (the ICOM palette, the INI loader's heap overflow, the tests' own bindings, the
hangs and the launch).  What a session takes next, in order:

> **`KNOWN-ISSUES.md` is the player-facing register** (2026-11-28): the seven defects
> the player reported, each with the code it lands in, a severity and a confidence,
> the instrument that settles it, and a list of the places where the port may have read
> the original wrong or invented the logic.  Items 3 and 4 below are two of its rows;
> where this page and that one disagree about a *player's* symptom, the register wins.

1. **The rare `sc3_selftest` SegFault** - one ctest run in ~35 died at 4.2 s and never
   repeated (20 bare runs, 5 ctest runs, two further gates).  Instruments:
   `SC3_CRASH_TRACE` + the linker's `/MAP` (add `/OPT:NOICF` when a resolved frame
   "cannot be that function" - ICF merges identical bodies onto one address),
   `SC3_FROM_TEST` to bisect an interaction, a watchdog loop
   (`Get-Process sc3_tests | Stop-Process -Force` on a timeout).  Nothing else in the
   gate is unexplained.
2. **The window's five senses**, and the first of them is the one thing the last two
   sessions could not close by themselves: **the battle through the player's own
   route**.  `--play`, main menu -> HyperMelee -> the two fleets (the fleet editor; a
   fresh install has no `FLEET00n.SAV`, so Fight starts disabled) -> Fight -> the launch
   screen's click -> the fight.  Two rounds of fixes are in: the driver's launch budget
   (2026-11-27 evening - a `--frames` budget handed to a *window* run, whose way out of
   a spent budget is Escape's) and the window path's own three defects (2026-11-27,
   second round: the clock that only moved when a pump fed it, the battle's present hook
   that nothing installed, and the pump that *froze* a window run instead of ending it -
   `HYBRID-RECOVERY-PLAN.md` §18).  `test_melee_launch_round` pins the launch; **the
   flight itself has never been watched**, and the harness route that was meant to show
   it still hung before its own trace could say where.  A human has to see the battle
   happen.  (The first battle a player did watch, on 2026-11-27, proved the route works
   - the fight draws and the ships fly - and showed the arena's trail, which is fixed and
   pinned now; what is left is how a whole fight *looks*.)  Then the intro's real speed,
   the clock in the corner, a spoken line with its
   head moving, and the music (`SESSION-START.md` §4a has the invocation that matches
   the user's data layout).
3. **The campaign crash after a won battle - the fix of 2026-11-27 never fired; it does
   now (2026-11-28).**  The player's report: winning a fight against the Daktaklakpak in
   the *campaign* killed the game right after the victory tune, where it should carry on
   - reported three times, the third verdict "still crashes" after the deferral went in.
   **Why the third fix was dead code:** the fight happens in the *tail* of
   `race_dialog_start` (`race_dialog_table[slot].run(node)` - the walk - returns first,
   and the tail then runs `encounter_run_melee`), and `dialog_is_running()` answered from
   **`tree_depth`, which counts *walks***.  In that tail it is 0, so
   `event_battle_challenge` was told "no conversation is running" and nested ICOM's
   conversation (`race_dialog_start(0xB, node)`) inside the conversation's own tail
   anyway - the queue (`dialog_challenge_defer`/`_take`) was **never** used, and the
   player saw no change at all.  Now `race_dialog_start` is a wrapper around
   `race_dialog_start_body` that counts the *calls* (`dialog_call_depth`,
   `dialog_is_running` reports it, `dialog_call_depth_get` for a test), so
   `event_battle_challenge` really defers, and the comment is started by the **outermost**
   wrapper after the body returned and the interface stack is back where the caller left
   it (with `dialog_nested` cleared: the comment is a conversation of its own).
   Pinned in `test_story` (4 checks): a queued comment plus a real conversation (race 10,
   node 0x54C) - ICOM's comment speaks (nodes 0xD05..0xD07), **every** line is said at
   `dialog_is_running() == 1` (a nested one would say its lines at 2), and the counter is
   back to 0.  Verified the check bites: starting the comment inside the conversation's
   frame fails it.  **If the game still crashes**, the instrument is now per executable:
   `src_portable/build/win32/sc3_portable.map` (`/MAP`, and `/OPT:NOICF` in Release so a
   frame cannot resolve to a folded body) with `SC3_CRASH_TRACE=1` in the **game** exe -
   the exception, the instruction, the base and the frames, resolvable by name.
4. **CLOSED 2026-11-28: the "pushed-away cursor" was the system screen's fleet window, and
   `dat_0e2819` was read as the wrong button.**  The player's clarification: "I can click
   a friendly fleet, but then the controls detach and I cannot move it from planet to
   planet" - so it was never the orbit view's pointer at all, it is the **system screen's**
   radar and fleet window.  `system_view_click`'s first block (`../src/svpick2.c:144`)
   asks for `dat_0e2819`, which `../src/svpick.c:59` sets on `b == 2` - the **right**
   click; the left *release* is `0x0E2818`, used two blocks below for the drag.  The port
   asked `sv_release_left`, so **every left click that picked a fleet was undone by the
   mouse-up of that same click**: `sv_window_fleet` went back to -1 and the mode to 0, and
   the next click on a planet moved the *command* fleet (fleet 0) instead of the selected
   one.  That is exactly "the controls detach".  The refresh condition
   (`../src/svradar2.c:115` = `0x0E281C || 0x0E2818 || 0x0E2819`) was missing the right
   click too, so a de-activation left the window drawn.  Both fixed; pinned in
   `test_system` (9 checks), which drives a real mouse over a radar marker through
   `input_frame`: a right click empties the window, a left press picks the fleet (mode 2),
   **its own release keeps it**, a planet's radar dot then sends *that* fleet there
   (`fleet->planet == 458`), and a right click de-activates again.  Verified the check
   bites: the old flag fails 3 of them.
5. **H3.3** - the voice volume against the master: a **decision for the human**, not a
   body to port.
6. **The stand-ins**: 5 counted in `game_hooks.c` (three `set_cursor_*`, `sub_015fd0`,
   `orbit_planet_mark`) plus the dialogue's four routing functions.  A 300-frame
   `--play` reaches none of them.
7. **The soak** (P8): a few thousand frames of `--play` with `--trace`, watching for a
   crash and for a colony/fleet/object count that grows; the fleet and object counts go
   into the trace's `F` records with it.

**0. CLOSED 2026-11-27 evening: the ICOM dialogue's palette - the port restored the wrong
picture's low range.**  The player's last words were "**the problem remains**"; the
cause was one character of the original's condition.  `../src/dlgeng.c:23` is
`if (dialog_picture == 0x3200000)` (its machine code: `056384 cmp dword ptr
[dialog_picture], 0x3200000` / `05638e jne`), and the port asked
`dialog_picture != 0`.  That is the same thing for the dialogue's *frame* picture
and for a nested conversation (`dialog_picture` 0), but **not** for ICOM: its
conversation draws `STAR800#1` (`dialog_picture = 0x3200001`,
`../src/dlgeng.c:126`), a picture with a **full 768-byte palette** whose 0..0x2F
differ from `STAR800#0`'s (the frame's 144-byte chunk) in **47 of 48 entries** - so
the port copied the frame's colours over the ICOM screen's own.  Measured out of
`sc3_data\STAR800.PIC` (`src_portable/build/scratch/palcheck.py`): `#0`'s chunk is
144 bytes, `#1` and `#22` (the head) are 768 and **identical over 0..0xF7**, which
is exactly why the original needs no fix-up for ICOM - the head cannot disturb the
screen.  Consequences, all measured:
* the frame: **28.30 %** of the ICOM dialogue's pixels were the wrong colour
  (245 colours, 5.5 % black in both runs - the count does not move, the colours do);
* the player's own reference agrees: `problems_img/Icom_correct_color.png` is
  `(8,8,8) 18.3 %, (16,16,16) 16.3 %, (24,24,24) 9.9 %, (65,65,65) 7.7 %,
  (32,32,32) 7.7 %`, the **fixed** frame is 18.4 / 16.4 / 9.9 / 7.7 / 7.7, and the
  broken one painted `(32,56,81) 16.4 %` and `(81,85,81) 9.9 %` where the greys
  belong;
* `SC3_PAL_TRACE`'s low sum over `palette_lut[0..0x2F3]` - a number the previous
  session could not interpret - is **14776** with the fix, which is exactly
  `STAR800#1`'s own 756 bytes, and **16968** with the old condition.
The route the handoff asked for exists now: `--orbit-verb VA` runs a unit's verb
with the orbit view open (`art_verb_run(va, 1)`, the mode `../src/artverb1.c` uses
for "Talk to"), so
`--orbit --system 61 --orbit-verb 0x29C90 --data ..\sc3_data --game-dir ..\sc3_game
--exe ..\sc3_game\SC3.EXE --frames 2` walks the **real** ICOM conversation ("ICOM
online." -> "Hasta la vista, ICOM." -> "ICOM offline.", 4 lines, 3 answer lists,
`picture 0x03200001`).  `test_dialog` pins all of it: the frame's picture keeps its
copy, a nested conversation leaves 0..0x2F alone, ICOM keeps its own 0..0x2F, and
0xFC..0xFF are the line's four shades in every case.  What the earlier rounds fixed
and must not be un-fixed: the line's text is not blackened by the head's palette
(`dialog_draw_portrait` ends with `dialog_palette_restore`), and a clip's palette
does not survive its frame.

**1. CLOSED 2026-11-27 evening: the self test's `0xC0000374` - a one-byte heap overflow in
the INI loader.**  `load_ini_and_cmdline_overrides` allocated `strlen + 1` bytes and
then wrote its terminator at **`ini_text[ini_text_size]`** - one past the block
(`../src/ini.c:48` writes `ini_text[ini_text_size - 1]`).  The byte after the block
is the next heap header's, so every test that read `LEGEND.INI` (nearly all of them)
had a chance of corrupting it; the crash landed in whichever allocation touched that
header next - `test_player_cfg`, the test right after `test_ini`, which is why the
bisection always pointed there.  How it was found, and what is left in the tree for
the next one:
* `SC3_ONLY_TEST=<substring>[,<substring>…]` (in `game_selftest_run`) runs a subset:
  **`test_player_cfg` alone crashed 15 runs in 200** (7.5 %) in a 45 ms run, and the
  `{ini, player_cfg}` pair reproduced it in a *pair* of tests instead of fifty;
* the CRT's own guard bytes never saw it (a Debug build with
  `_CRTDBG_CHECK_ALWAYS_DF` reported nothing) - `0xC0000374` comes from Windows'
  heap manager, so the check that finds the writer must be `HeapValidate`
  (`SC3_HEAP_VALIDATE`, and a Debug build's reports now go to stderr instead of a
  message box, which was a silent hang);
* the writer was named by **`SC3_CRASH_TRACE`** (a vectored exception handler in
  `tests/test_main.c` that prints the exception and a `RtlCaptureStackBackTrace`)
  plus the linker's **map file**, without a debugger and without page heap (which
  needs an administrator): the frames were `ini_delete` <- `test_player_cfg` <-
  `game_selftest_run`.  The address-to-function step needs the image's runtime base,
  which the same switch prints;
* the second half of the bug is `ini_set`'s own prepend: the original's
  `ini_text_size` is read as "the length of what must move" but stored as the new
  text's *length*, so it is one short of `strlen + 1` and the prepend left the NUL
  behind - after which `ini_strupr` wrote past the buffer.  The port now keeps the
  figure at `strlen + 1` (`game_ini.c`, commented as port-only).
Verified after the fix: **0 failures in 300 runs of the pair, 0 in 300 of `ini`
alone**, and 0 real failures in 100 runs of the whole suite (that loop's one non-zero
exit was the hang of item 2, killed by hand).

**2. CLOSED 2026-11-27 evening: the hang was a click with a garbage position and a screen
loop with no budget.**  Two port defects, both in code a player's hand never
exercises:
* **`mouse_get_state` left its out-parameters unwritten while the mouse had not been
  framed** (`input_frame` is what turns it on, and a headless test may never call
  it).  `ui_post_event` passes two stack shorts and uses them, so a posted click
  carried the position **(-29812, 0)** - the trace that found it prints the event
  - and missed every ship slot.  It now reports the origin.
* **The melee's interactive screens leave only on a key, a click or the port-only
  frame budget** (`melee_ui_frame_spent`, `game_melee_fleet.c:480`), and nothing
  sets that budget but a driver's `--frames`: a test that reached
  `melee_ship_select_screen` with an empty queue spun for ever.  `game_selftest_run`
  now sets `melee_ui_set_frame_limit(20000)` for every test (large enough for the
  whole AI-vs-AI fight in `test_melee_hm`), so no test can wait without a bound.
`test_melee_fleet`'s own click helper also *frames* the mouse before warping
(`fleet_post_click`, which is why the test used to pass only in the full suite: an
earlier test had turned the mouse on).  Measured: `SC3_ONLY_TEST=melee_fleet` used to
hang for ever, now passes with **204 checks, 0 failures**; the full suite 30 runs in
a row, 0 hangs, 0 failures (3102 checks).

**3. CLOSED 2026-11-27 evening: the crashes a *single* test could hit, and the tests that
still need their neighbours.**  Two defects of the same shape came out of running the
tests one at a time (`SC3_ONLY_TEST`), and both are genuine port defects rather than
test plumbing:
* a rare `0xC0000005` in the full suite, resolved through the map to
  `plasma_map_free + 0x12`: `test_orbit` never bound the plasma module (`run_orbit`
  calls `plasma_init_world` before it opens the view), so `orbit_view_close` freed
  through the pointers of an image an earlier test had closed.  Fixed by binding
  `plasma_init_world`/`random_init_world` in the test;
* `SC3_ONLY_TEST=melee` died in `fleet_add_ship` (`cmp ax, word ptr [ecx]`, with
  `[ecx]` NULL): the body ends with `if (f->planet == *orbit_planet_ptr() ...)` and
  `orbit_planet` is bound by **`colony_init_world`** (`game_colony.c:45`), which the
  test never called.  Fixed (with the mouse framing and the frame budget of item 2).
`SC3_ONLY_TEST=melee` (497 checks), `melee_fleet` (204), `melee_hm` (99), `melee_dev`
(105) and `orbit` (202) all pass on their own now.
A sweep of **all 55 tests alone** - which is what makes `SC3_ONLY_TEST` usable as a
bisect - **now leaves none**: every test opens what it needs itself (the list below),
and the last two, `story` and `story_events`, were just `story`/`story_events` both dying in
`text_context_write` (`mov byte ptr [esi],0` with `esi` NULL) at the plot's message.
Their setup was already complete (bindings, fonts, packs, `ensure_text_database`); a
build with **`/OPT:NOICF`** (the linker's identical-code folding had been merging
functions onto one address, which is why the map named `text_context_write` for a body
that does not look like it) gave the chain in full:

    sub_010d00 +0x9C -> race_dialog_start +0x430 -> game_over_show +0xD8
      -> text_printf +0x4C -> text_context_write +0x189   (the fault)

so the test's `sub_010d00` (`game_story.c:589`) opens a conversation that calls
`game_over_show`, whose `text_printf(go_str(GAME_OVER_FORMAT_VA), text)` was the way in
- and a probe at the entry of `text_context_write` showed its `s` was **not** NULL.
The cause was the port's **own `const` literals**: `draw_text_range`/`text_width_range`
(`game_tctx.c:485`/`:497`) put a temporary NUL into the string they draw, exactly as
`../src/tctxrng.c` does, and in the original every such string is a byte of writable
`_DATA` - while `null_text`/`empty_text` were `static const char[]` in `.rdata`, so
`text_printf(NULL)` (a NULL game-over format) wrote into read-only memory.  They are
writable arrays now, the bare `""` is `empty_text`, and `test_text_contexts` calls
`text_printf(NULL)` and checks the line landed.  The rest of what the tests needed lives
in them now:
`game_video_init` when there is no frame buffer (`lines`, `circle_and_box`,
`draw_modes`, `blit_and_scroll` - *conditionally*, because a second init releases
pixels a caller may still hold, which is what broke `test_story`'s battle when it was
unconditional); `objects_init_world` (`system`'s dig sites, `screen_leftovers`);
`colony_init_world`/`fleet_init_world` (`screen_leftovers`); `world_init` +
`galaxy_init_world` + `objects_init_world` (`galaxy_group`); `plasma_init_world` +
`random_init_world` (`orbit`); `colony_init_world` (`melee_dev`); and
`ensure_asset_dirs` - the game directory (fonts, `RESTART.DAT`) and the data directory
(picture packs, the sound bank) - for `galaxy`, `colony_view`, `colony`, `system`,
`volume`, `mainmenu` and `orbit_dialogs`.  The runner gained
`SC3_FROM_TEST=<substring>` (skip to that test, then run the rest) beside
`SC3_ONLY_TEST`: a substring filter changes what runs *before* the interesting test, a
range filter does not.  **The gate uses the full suite and it is green** (3102 checks,
0 failures; the suite was re-verified after each of these edits).

**0b. The start-up chain and the state file are done - the port's `RESTART.DAT` is
the retail one, byte for byte.**  `game_startup.c` runs the DOS `main` (0x12D40)
whole: `system_init`, `init_game_paths`, `detect_performance_mode`, the splash
0x8B, the three `show_message_by_id`, `music_play_with_trigger(0x19, 0)`,
`init_game_subsystems`, `save_game`, `shutdown_game_subsystems`,
`main_menu_loop`.  `--state-save-startup` writes that same moment and the file is
**22 390 bytes with the retail sha256 (`C1842734...4089FDD`), all eleven chunks
identical**; `build_win32.bat test` runs the comparison after ctest
(`tools/oracle/save_oracle.py`), so a regression cannot pass.  Three real bugs
fell out of it: the dialogue engine was only ever bound by the tests (DIAG saved
as zeros), `fleets_init_scenario` dropped `../src/fleet.c:44`'s
`!d->collected` test (3 fleets and 3 ships too many), and the driver overwrote
the image's own `current_system` (0x3D) with 0.

**0a. P8's other half - the scripted playthrough - is done.**  `--play
--script` drives the game's own loop with a player's hand (the mouse, its
clicks, its keys, and the save/load dialogs' own event loops): the menu presses
New Game once, the galaxy map's **System** button opens the system screen, a
click on planet 461 flies the fleet there (`fleet_arrive` ->
`orbit_enter_planet`), the system screen's **Orbit** button and the orbit view's
**Colony** button reach the colony screen, **F2** saves through the save dialog
and **F3** loads through the load dialog, and the run ends with
`interface_stop`.  **Acceptance:** each screen is reached on a frame a second
run repeats - `galaxy 1@1, system 2@5, orbit 1@56, colony 3@60, pump frames 156`
(re-pinned 2026-11-27; the run needs 62 loop frames) - and
`--state-save-loop` leaves a file the second run reproduces byte for byte
(sha256 `84093F9D...3724A6`, 22 390 bytes, two runs on two fresh stagings;
`--seed` pins the generator and the pump polls the backend, so a run has one
deterministic 40 ms clock).  It found and closed **four defects of the real
game**: the panel buttons of every screen were unreachable (`widget1`'s release
posted the event without the button's index), the galaxy map never created its
11 buttons at all (`galaxy_map_open` skipped `widget1_add_n`), the headless pump
typed Enter into the menu (which re-pressed New Game - the old "100 unported
calls" was one per loop run, not the stand-ins), and the loop counted
`sub_016b10` instead of calling it (the body existed; it is the audio options, not
a status bar).  **The re-pin of 2026-11-27 closed two more, and both were the
driver's:** the scripted pump kept a clock of its own (and every `delay_ticks`
pulled the game's clock backwards behind it, so the event queue held events with
future times and `game_interface_loop` read no input at all while the queue was
non-empty - "the clicks only reach the orbit"), and the hand advanced once per
*pump* instead of once per interface *frame*, so a press and its release fitted
between two reads and every screen that latches a button edge - `widget1`'s panel
buttons, `system_view_mouse_state` - saw nothing.  Both are traps below.
The remaining three items are the soak and the stand-ins below.

**0b. What is left after that** is the soak and five stand-ins, not the porting:
the software cursor's three `set_cursor_*` (the host draws the pointer - a
decision, not a TODO), `sub_015fd0` (the artifact verbs' "wait until the player has
read this") and `orbit_planet_mark` (the encounter marker) - **5 counted ones** in
`game_hooks.c`, plus the dialogue's four routing functions counted apart.  The
volume screen, the screenshot, the help screens, the INI's path keys (applied
through `game_paths`; the item is a test now) and `load_player_configs` are done.
A 300-frame `--play` hits none of them (its "unported call(s)" is 0); netplay
stays out on purpose.

**0c. S4 - the "finish it" pass, done.**  The five defects the game showed next
to the DOS build are closed, each with its trap below and a test: the intro's
~1 fps (the movie clock is the platform's wall clock, `game_movie_set_clock`),
the missing time widget (`gui_draw_tooltip` is ported - it is the image's only
caller of `widget6_draw_all` - and `test_interface_events` counts its colours in
its own rectangle), the missing dialogue voice (the image's `0x0DA042` is read
into `dialog_voice_enabled`, and the faithful `../src/dlgeng.c:255-278` branch
plays the line with the head's speech clips), the filled dialogue band
(`text_region_draw` dispatches on the region's **flags** byte, as `sub_079A80`
does), and the silent music (`music_stream_*`, option B: the driver's own render
through the mixer, `AUDIO-SOURCES.md`).  Two bugs fell out and are the reason
the pass was worth it: **the startup never loaded `LEGEND.INI`** (a
`sc3_path_join(...) == 0` test read a good path as a failure, so no CONFIG
switch was ever applied - the voice above all) and **`dialog_set_clips(1)` ran
before `dialog_init`** (which resets the flag to 0, so no face ever animated).
Both have tests (`test_ini` drives `startup_load_ini`; `test_dialog` opens a clip
from the image's table).  The renders are generated, not shipped - `§2` of
`SESSION-START.md` and `AUDIO-SOURCES.md` have the two commands; without them the
game is silent, not broken.

0a. ~~**P6, the melee's wrapper**~~ - **done.**  *The loop, the ship-select
   screen and the menu bar are done* (`src/game/game_melee_loop.c`: `melee_end`,
   `melee_frame_step`, `melee_hotkey_handler`, `melee_poll_player_input`,
   `game_frame_update`, `game_main_loop`; `src/game/game_melee_fleet.c`: the 25
   fleet slots of `../src/mfleet2.c`/`fslotnr.c`, taking and removing a ship
   (`wip/mfgrbwip.c`), drawing it (`wip/mfltwip.c`) and the screen itself,
   `wip/mshslwip.c`'s `melee_ship_select_screen`; `src/game/game_melee_menubar.c`:
   HyperMelee's twelve-button menu bar of `../src/menubar.c`, `wip/menubarwip.c`,
   `mchoice.c`, `meleemnu.c` and `mmenubar.c`, with the keyboard's and the mouse's
   device functions of `../src/keybtn.c` and `wip/inputwip.c`).  `--melee --loop
   --fleet 2 --seed 1234` runs a whole battle through it (the frame count is the
   machine's - 9810 on the reference tree today, 1455 on a five-file staging;
   the *pinned* one is `--autoplay`'s 2119), and every ship launch asks the ship
   screen, as `wip/mlaunwip.c` does.
   *The set-up screens are all in*, in the order they were taken:

   | next | source | what it needs |
   |---|---|---|
   | ~~the ship-select screen~~ | ~~`wip/mshslwip.c` (414)~~ | **done** (`game_melee_fleet.c`): the slots, `fleet_ship_slot_grab`, `fleet_draw_ship_slot`, `fleet_slot_find_nearest`, `fleet_slots_redraw_all`; `melee_launch_next_ship` asks it for a human's ship, and the loop asks it (slot 30) which fleet fights next |
   | ~~the battle's menu bar~~ | ~~`wip/menubarwip.c` (72), `../src/meleemnu.c` (71)~~ | **done** (`game_melee_menubar.c`): the twelve buttons of HyperMelee's right column (the image's rows at 0x2FD00), the tooltips by a player's category, the two submenus (`mchoice.c`'s items and the category icons), the redraw of the whole bar (`../src/mmenubar.c`) and the keyboard/mouse device functions it installs; `hyper_melee_screen` is its caller now |
   | ~~HyperMelee's screen~~ | ~~`wip/hmscrwip.c` (632)~~ | **done** (`game_melee_hm.c`): the twelve buttons' choices (human/computer/remote and their items, the fleets, Fight/Quit/Restart) written into `player_input` and `dat_0c15f4..f8`, the fleet editor from button 4/9, `game_main_loop` from Fight, the restart box (`wip/mrestwip.c`), `melee_clear_screen` (../src/radio.c) and the key names; the device dialogs (`wip/mdevswip.c`) are ported too (`game_melee_dev.c`) |
   | ~~the fleet editor~~ | ~~`wip/mfsetwip.c` (619), `wip/mfltwip.c` (89)~~ | **done** (`game_melee_fleetset.c`): the seven catalogue rows (`../src/fcatrows.c`, `fcathov.c`), the scrolling (`wip/mfscrwip.c`), the rows' tooltips (`wip/mfltwip.c`) and the arrows' navigation (`wip/mfnavwip.c`) - all four drafts `equiv.py`-verified - the roster (`mfleet3.c`), the scores (`mfleet2.c`), the whole screen (`mfleet4.c`), the fleet files (`mfltio.c`, `mfltdlg.c`: load/save, the directory test, the two dialogs) and `melee_fleet_setup_screen` itself; `melee_fleets_load_both` reads `FLEET000.SAV`/`FLEET001.SAV` (the "FLEET" of 0x0C1968 is a name *prefix*, not a directory) and the class count `main_menu_loop` writes (0x0C169C) is in too; `hyper_melee_screen` presses its Done |
   | ~~the result screen~~ | ~~`wip/mrestwip.c` (191)~~ | **done** (`melee_restart_confirm_dialog` in `game_melee_hm.c`): the "Restart Game?" box, the winner's name and the two answers |
   | ~~the input devices~~ | ~~`wip/mdevswip.c` (1067), `../src/setupdrw.c`, `radio.c`, `joycal.c`, `modemnum.c`, `wip/setupwip.c`, `wip/mmodmwip.c`~~ | **done** (`game_melee_dev.c`): `melee_device_setup_dialogs` (`equiv.py`: 60 runs) with `player_key_binding_set`/`player_key_bindings_draw`/`modem_draw_number_box`, `melee_radio_option_draw`/`pair_redraw`/`joystick_reset_calibration`, `joystick_draw_calibration_prompt`/`readout_and_calibrate`, `joystick_axis_setup`, `modem_serial_settings_dialog` and `modem_draw_number_text` (each `equiv.py`-verified at 80 runs); the BIOS joystick probe answers "no stick", so the port's joystick dialog says "No Joystick Detected" |
   | ~~the encounter path~~ | ~~`game_encounter.c`~~ | **done**: `encounter_set_battles_skipped(1)` is gone from `main.c`; a meeting's "fight" runs the battle view (entered hidden), the rosters come from the fleets (`sub_014d80`) and the dead ships go back (`sub_014ee0`); the self test walks one |

   P6 is complete - the screens, the dialogs and the encounter's fight are all
   ported.  `melee_message_banner`
   (`../src/mbanner.c`, in `game_melee_ship.c`) and `present_screen_cursor` are the battle's
   own two, and `game_hooks.c` keeps the list of all of them.

1. ~~**Text contexts**~~ — **done** (`src/game/game_tctx.c`): the 10 contexts,
   `text_context_write`, `text_context_putc`, `text_printf`, `text_wrap_height`,
   and the region lists at `0x079A00`-`0x079F40` that paint a panel. The
   `sub_079xxx` helpers that "were never decompiled" turned out to be decompiled
   in `sc3analysis/decomp/sc3_decompiled.c` under `FUN_00079xxx`, which is what
   made a faithful port possible (see the README section). Left over: the text
   boxes (`0x6A4E0`) and the line input (`tinline.c`), which need a keyboard.
2. ~~**Dialog engine**~~ — **the tree, the answer list and slot 0 are done**
   (`src/game/game_dialog.c`, `game_piccache.c`, `game_dialog_slots.c`,
   `game_queue.c`): `choice.c`, the data queries of `dlgclip.c`, `dlgtree.c`'s
   `dialog_run_tree`, `race_dialog_start`, `dialog_say_line`, the ported
   `ui_choice_list_screen`, the picture cache, the event queue and **twenty-seven slots
   (all but slot 3) complete** - their topics, their choice builders and every
   one of their callbacks, each found in the image's callback tables by its original
   address (node, list, the dynamic handlers or the computed texts), plus the event
   queue they schedule on.  `--dialog --index -1 --race N` plays the game's own
   conversation for that race.  The image's race table (`0x0DB780`) is the
   authority: 28 slots, and **27 of them have code** — slot 3 (race 3) has no
   topic, no run and no voice there, so there is nothing to port for it (a self
   test checks exactly that against the image).  What is left of the
   *presentation*: (a) the computed texts of `0x0CA9C0` beyond the ones the
   ported slots return, (b) the idle clips (the VQA player, `q_movie_*`), (c) the
   voice (AIL 3.5) and (d) encounters, without which the topics of slots 18 and 19
   never open.  The binding of a new slot is address-driven: its functions plus
   their address table.

3. **Screens** (`orbit*`, `colmap`/`col*`, `galmap*`, `system*`, `sv*`, `ui*`,
   `widget*`, `menu*`, 166 + 218 functions) — **the GUI engine and the orbit view
   are ported**.  `src/game/game_widget.c` has the engine (`gui.c`, `guigrp.c` …
   `guigrp5.c`: the event dispatcher, the group stack with its clamped boxes and
   saved screens, the hit tests) and the widgets of **all six kinds**
   (`widget1*.c` … `widget6*.c`, `wset5.c`, `w4fpos.c`; kind 6 is the clock, drawn as
   "Day %d, %03d:%02d" from the world day and time); the draw/hit-test of kinds 1,
   4 and 5 comes from the drafts `wip/widgwip2.c`, `wip/widg14wp.c`,
   `wip/widg44wp.c` and `wip/widg55wp.c`, kind 6's from `widget64.c`.  `src/game/game_orbit.c` is the orbit view:
   `orbit.c` (entering the planet), `orbview.c` (open/close/redraw), `orbvbld.c`
   (the widgets, built from the image's own templates at `0x0B0DB4`/`0x0B0E4C`/
   `0x0B1644`/`0x0B16A0`/`0x0B16C8`), `orbscrl.c`, `orbcargo.c` and the drafts
   `wip/orbviwip.c` for the two list builders.  The counters of the colony/objects
   module and the system view's planet tooltip are counted stand-ins.
   **`--orbit {--planet N | --system N} [--claim R] [--race R]`** is the game loop's first half: it builds the
   screen (5 buttons, 0x47 hot rectangles, the slider, 17 bars — checked by the self
   test on a bare planet, where the colony and dig widgets stay hidden), and with
   `--race R` it then plays that race's conversation through the ported dialogue
   engine — `--orbit --planet 92 --race 16` prints the orbit summary and then the
   141-line Vux conversation.  In a window the same screen draws from the CD's
   picture packs (`--data`) and Enter starts the colony's dialogue; without
   `--data` the view is built but not drawn (the picture loads would leave empty
   sprites).  `--claim R` founds a colony of race R on the visited planet (the
   game's own `colony_create`), so the colony widget appears and Enter has someone
   to talk to.

   **The screen draws now - headless too, so it can be looked at without a
   window:**

   ```bat
   build\win32\bin\Release\sc3_portable.exe --backend null --orbit --system 2 ^
       --claim 16 --data ..\sc3_game --frames 3 --dump frame.ppm
   py tools\ppm2png.py frame.ppm             :: a PNG for any viewer
   py tools\ppm_ascii.py frame.ppm --ink     :: the structure, as text
   ```

   The headless backend runs the same drawing code as a window (only `present`
   differs), so the dump *is* the visual check: the frame carries the HUD of
   pack 0x258 record 2, the filled lower panel, the grid of 0x44 hot
   rectangles, the five buttons of pack 0xDC and the planet picture.  For an
   **unvisited** planet the surface is the game's own generated one: the plasma
   height map (`src/game/game_plasma.c`: `plasma.c`, `plasma3.c`,
   `wip/plaswip.c`, `plasma2.c`, `plaspal.c`) seeded with
   `current_system * 0xE1 + planet`, drawn as `height / 8 + 0xC0` (indices
   192..223) and overlaid with the 13 x 25 grid of `../src/orbdraw.c`.  The
   generator is the game's own C-runtime `rand`
   (`src/game/game_random.c`: `0x41C64E6D`/`0x3039` over the image's 0x0DBCB4),
   so a planet's surface is reproducible across runs.  What is still a stand-in
   on this screen: the planet tooltip (`system_view_draw_planet_tooltip`, needs
   the system view) and the object table's amounts (the objects scenario is not
   ported, so the resource counters show the image's initial values).  Next: the
   system and galaxy maps.  Still only the *driver* proves the orbit → dialogue
   link (`--race R` / Enter): a headless self test of `race_dialog_start` needs
   the packs, the input tables and a pump, and it is the next test worth adding.

4. **The system screen** — **the frame, the planets, the labels and the radar are
   ported** (`src/game/game_system.c`): `system_view_open`/`close`/`redraw`/
   `refresh` with the right panel `STAR400#0`, the background of the system type
   (`0xB32B8[system & 0xF]`), the planets (a turning planet for the one the fleet
   stands at, `system_view_load_planet_frames` + `planet_draw_orbit_anim`), the
   label column with its callouts, `draw_window_separator`, the radar (one circle
   per orbit, one dot per planet coloured by the class of its colony, the fleet
   markers with their side colours) and the picking
   (`system_view_pick_planet`/`_pick_radar_planet`).  `--system-screen N`
   [--pick P]` opens it; `--pick 461` drives the click a headless run cannot make
   and then opens that planet's orbit view - the arrival path of the original
   without the flight.  **Verified against `docs/subsystems/system-screen.md`**:
   Helios is 7 orbits, planet 461's dot is the player's (class 0 = 10) and
   458's the uninhabited grey, the separator lines are 0xF/7/8 and the planets
   sit exactly where the data puts them.  **The fleet window is ported too**
   (`system_view_load_sprites`, `fleet_build_race_columns`,
   `fleet_grid_find_slot`/`_find_row`, `fleet_grid_clear*`,
   `system_view_rebuild_fleet_grid`, `system_view_draw_fleet_window`):
   `system_view_open` makes the command fleet the window's fleet, its ships land
   in the 6x5 checkerboard grid of `0xB30BE`/`0xB30FA`, the hulls are STAR400
   records 2..30 from `0xB38B4`, and the crew label of the player's ships is
   drawn in colour 0xE ("%d%s", " U" for an upgraded hull).  Left of this screen:
   the window's *interaction* (the marquee, the cell selection and split/merge
   with `fleet_split_by_selection`), the planet tooltip
   (`system_view_draw_planet_tooltip` belongs to the screens module), the clock
   widget, the sound and the mode transitions (Quadrant/Colony/Control).

5. **The galaxy map** - **its geometry layer is ported** (`src/game/game_galaxy.c`):
   `system_distance` (../src/system2.c:119), the projection `galaxy_project_stars`
   (0x1F820, from the disassembly - the doubles 180.0/PI/275.0 are read from
   0x0A61DD/0x0A61E5/0x0A61ED), `galaxy_star_depth_color` and
   `system_display_name` (../src/galmap.c), `galaxy_draw_star_marker` (0x1F4F0),
   both branches of `galaxy_map_redraw`'s star loop and the rotation of
   `galaxy_map_update`.  `--galaxy-map [--pick P]` opens it and turns the map a
   degree per frame; `--pick 61` then enters that system's screen, so
   galaxy -> system -> orbit is one chain now.  **The statistics their labels
   read are ported too:** `galaxy_stats_build` (the 0x3390-byte table of
   0x0E1560: colonies per system, side and race - the group is `2 - side`, so
   index 2 is the player's - their RU and the artifacts), the fleet tally of
   `fleet_tally_ships`, `galaxy_toggles_all_off` (../src/galicon2.c) and
   `galaxy_star_info_flags` (0xE1CC2..: what a label shows).  The self test
   recounts both tables itself from the colony list and compares them.
   **The labels are drawn** (`galaxy_draw_star_labels` 0x20500: nearest first,
   or by distance in the fuel view; `galaxy_draw_star_info` 0x201B0: the name at
   (x+8, y+3) in the colour of the star's depth, then the icon rows of
   `galaxy_star_status_rows`, `galaxy_draw_status_icon` and the colony, artifact
   and ship drawers of ../src/galicons.c; `str_prefix_match` filters them).  The
   four filter checkboxes (widget1 2..5) come from the 11 buttons of `0x0B2F64`;
   until the INI file (`galaxy_map_read_toggles`) is ported they start on, and
   widget1 1 is the "known systems only" toggle (`0x0B2F40`).  **The events are
   ported** (`galaxy_map_handle_event`, 0x20BC0, from the draft `wip/galevwip.c`):
   the compass turns the map, the star under the mouse becomes the tooltip's
   subject after 100 ms, a click shows the route and a second one flies there if
   the fuel lasts (`distance * 0x28`) and switches to the system screen, the four
   filter checkboxes ask for a redraw, the panel's buttons 7..10 switch the mode,
   and 0x4000/0x20 rebuilds the statistics.  `galaxy_map_filter_key` (0x20A90)
   types the name filter.  **Left of this screen:** the icon *pictures*
   (`galaxy_map_load_icons`, ../src/galload.c: the colony/ship/artifact sprites of
   `0xB38A4`), the label's panel (`sub_015170`/`sub_015450` of the shading
   subsystem; `sub_015170` itself is ported now), `galaxy_draw_fuel_icons`
   and `galaxy_star_fuel_color`, the fuel range ring, the route line and the INI
   toggles (`galaxy_map_load_toggles`/`save_toggles` are stand-ins: the six
   checkboxes start on and nothing is saved).

6. **The game's shell** (`../src/iface.c`, `ifkeys.c`, `imenu.c`, ~20 functions) -
   **the loop and the dispatcher are done**, and with them `--play`:
   `src/game/game_iface.c` has the mode state machine (`interface_reset`,
   `interface_set_mode`/`is_mode`, the pending/next pair `dat_0aee9a`,
   `interface_push`/`pop` and their depth), `restore_loaded_view`,
   `interface_enter_fullscreen`/`interface_leave_fullscreen`,
   **`interface_redraw`** (0x147A0: the per-mode dispatcher and the 0x80/0x100
   bookkeeping every entering and leaving screen goes through),
   **`interface_key_handler`** (0x14B00: the screenshot key, both help keys, F2,
   F3, F5, the ICOM call, Esc -> the menu, and the game-speed slider of the
   clock widget), **`game_interface_loop`** (0x14940: the loop over
   `ui_get_event` with its three timers) and `init_game_subsystems`/
   `shutdown_game_subsystems`.  `src/game/game_menu.c` is `imenu.c` (interface
   mode 6: the five-button panel out of `0x0AEF88`, Save/Load/Volume/Back/Quit,
   the exit confirmation and `interface_stop`).
   **And the four screen handlers are in:** `system_view_handle_event` +
   `system_view_click` + `system_view_mouse_state`/`_marquee`/
   `_pick_radar_fleet` + `fleet_split_by_selection` (`game_system.c`),
   `colony_view_handle_event` (`game_colony_view.c`), `galaxy_map_handle_event` +
   `galaxy_map_filter_key` (`game_galaxy.c`) and `orbit_view_handle_event` +
   `orbit_update_suitability`/`orbit_redraw_overlay`/`orbit_drag_clear`
   (`game_orbit.c`, from the draft `wip/orbevwip.c`).  **`--play` runs it**:
   `game_interface_loop` starts on the galaxy map by itself, `--frames N` bounds
   it, and the frame it leaves is byte identical to `--galaxy-map`'s.
   **And the orbit view's nine dialogs are in** (`src/game/game_orbit_dialogs.c`):
   the three transfer buttons, a click on a crew slot (a colony, a dig site or
   that race's crew), the colony's and the dig site's transfers, the starbase
   upgrades and a ship's crew, each built from the image's own template tables
   (0x0B1994 … 0x0B2F08: nine group descriptors and 27 widget rows) with the
   group titles relocated out of the image.  `--orbit --orbit-dialog N` opens one
   of them for a dump.
   **And the artifact verbs are in** (`src/game/game_artverbs.c`): the 75
   functions of `../src/artverb1.c` + `artverb2.c` + the draft `wip/artmmrn.c`
   (0x29C30-0x2B52F), so `orbit_object_menu` reads a real label for each of an
   object's four verb pointers instead of nothing.  `art_verb_run(va, mode)`
   looks an address up in `art_verbs[]` - the same shape the dialogue layer uses
   for its callback tables, and the test walks all 70 addresses the object table
   holds.
   **And the save file is in** (`src/game/game_saveload.c`, 0x17F20-0x182CD):
   `save_game`/`load_game` write and read the eleven chunks in the order that *is*
   the format (GOLB, DIAG, QUEU, SYST, PLAN, RACE, OBJS, DIGS, COLO, FLEE, then
   the stamp `0x42861537`), the two primitives go through a file handle or the
   netplay transfer buffer, and the loader rebuilds the colony list and resizes
   the fleet array to the size the file names.  Two things cannot survive a round
   trip because they are *code* addresses of the original: the queue's callbacks
   (written as 0) and the fleet callbacks (0, except the two the scenario installs,
   `sub_011e70`/`sub_011e80`, which are recognised by their offset and re-bound).
   `test_saveload` walks the retail `RESTART.DAT` and checks the whole layout.
   **And the save and load dialogs are in** (`src/game/game_savedlg.c`,
   0x17170-0x17F5F: `savedlg.c` … `savedlg4.c` and the drafts of
   `wip/savdlwip.c`): the titled dialog that saves the screen under it, the
   directory walk (`enum_save_files`, with the 0x50-byte name headers read out of
   each file and inserted highest-number first), the picker, the name editor, the
   yes/no box (which is also the exit confirmation of the mode-6 menu) and
   `any_save_file_exists`.  The DOS half is `sc3_path_find_first`/`_next`
   (sc3_path.h) and `game_files_open_path`; the directory prefix (`save_dir`,
   LEGEND.INI's `SAVEDATA`, which `init_game_paths` sets in the original - the
   port reads the INI but does not apply its path keys) starts empty, so a save
   lives next to `RESTART.DAT`.  **And the start-up menu is in**
   (`src/game/game_menubar.c`, 0x2FD30-0x30ECF):
   `main_menu_loop` (../src/mmenu.c) over the image's own 0x1D-byte widget records
   (`struct ui_widget` at `0x0E5894`, a host array in the port because its two
   pointers are host pointers), `ui_main_menu_setup`/`ui_main_menu_draw`
   (0x31020/0x31020), the six `ui_widget_*` calls (frame, label, highlight, set
   label, draw and the press animation), the five `ui_tooltip_*` calls, and
   `player_category_from_device`.  The five entries are HyperMelee / new game /
   load / credits / quit; the labels are the empty string because the names are on
   the background pictures (pack 0's records 1 and 2, a 42x480 bar at x 598) and
   the tooltips carry the text.  **`--play` now starts here** (`gamemain.c`'s
   `main()` ends in `main_menu_loop`), `--menu-choice N` presses an entry and
   **New Game loads `RESTART.DAT` and enters `game_interface_loop`**.
   **And the whole plot is in** (`src/game/game_story.c`, 0x10320-0x12D3F: the
   first act from `../src/story.c` and the later ones from `story2.c` ..
   `story8.c`): the 25 functions of the opening - `sub_010320` (the prologue New
   Game plays after its load: six messages, seven scheduled events), the first
   contact, the two scout fleets, the raid and its distress line, the "Moo"
   ticker, the nine-race test - and the 98 of the acts after it (the 96 of
   `story2.c` … `story8.c` and the two drafts of `wip/storywp2.c`): the systems
   0x5E/0x2D/0x75/0x83/0x5C chains, `sub_011480`'s seventeen events, the fleets
   and the colonies the plot creates, moves and wipes, the races' industry rates,
   the meeting hook, the two endings, and the six hooks `init_game_subsystems`
   now installs the way `../src/iface.c:280-286` does.  With them come
   `battle_autoresolve` and `battle_duel_round` (`src/game/game_battle.c`,
   ../src/battauto.c + battduel.c) over the image's 29 x 29 matrix at `0x0C0B68`,
   and `planet_richest_owner` (0x2B830).
   **Left for a fully playable game:** nothing of the shell - the volume screen
   (`game_volume.c`), `load_player_configs` (0x2EF20, `game_player_cfg.c`), the
   help screens (`game_uihelp.c`, `--help-screen N`), the melee set-up screen
   `hyper_melee_screen` (0x36E40, `game_melee_hm.c`), the *presentation* the plot
   speaks through (`show_message_by_id` and the two endings) and LEGEND.INI
   (`game_ini.c`) are all ported, and the INI's path keys are applied through
   `game_paths`.  What remains is the status bar the plot's lines would sit in
   (not a counted stand-in) and the screens' leftovers in `ROADMAP.md`'s P7.

7. **The colony screen** (`colview.c`, `colview2.c`, 13 functions) - **its
   widget layer and its events are ported** (`src/game/game_colony_view.c`):
   `colony_view_open` builds the view from the image's five template tables
   (5 buttons, 7 sliders with the colony's priorities, 6 bars, 6 + 3 pictures),
   sets the three picture widgets, loads the twelve facility icons of the race
   kind (`colony_load_facility_icons`, `colony_select_facility`,
   `colony_update_facility_icon`) and the slider flags; `colony_update_sliders`
   drives the six bars; `colony_view_close` frees the sprites; and
   **`colony_view_handle_event`** (0x18310) takes the seven sliders' values back
   into the colony's `prio[]`, picks a facility on a 0x40 event and switches the
   interface mode from the five buttons.  The helpers it needs are in:
   `bar_set_value` (0x25DC0), `bar_set_color_full`/`_empty`, `slider_ptr` and
   `race_get_kind`.  The self test opens the view on the scenario's first colony
   and checks the built widget counts, the slider priorities, the facility
   sprites and the closure.  **The screen draws** (2026-11-27): `--play --script
   --dump c.ppm --dump-mode 4` writes the frame the moment the colony is up -
   **241 colours, 3.6 % black**, against the DOS reference
   `docs/img/colony-screen.png` (240 colours, 2.8 %): the planet's surface from
   pack `0x2CB` (record `planet % 21`, its palette from record `+0x15`), the
   panel `0xDC001F`, the twelve facility icons of the race kind and the seven
   sliders with their labels.  Getting there cost the packed `struct cv_facility`
   trap below - before it, three of the "icons" were full-screen pictures and the
   surface and the buildings were under them.  The test now pins `sizeof`, the
   twelve pictures of every race kind against the image's dwords and that no icon
   is a full-screen picture.  **Left of this screen:** the *drawing* of the
   efficiency panel and the object counts (`colony_draw_efficiency_panel`,
   `colony_draw_object_counts` are counted), the strings `COLONY EFFICIENCY:` /
   `%3d%% …`, the facility *animation* (`colony_update_facility_icon`'s animated
   frames) and `sub_015450` of the shading subsystem (`sub_015040`, `sub_015170`
   and `sub_015210` are ported now).  The economy the screen drives
   (`colony_apportion_points`, `build_action_cost`, `colony_run_action`,
   `production_advance`) is already ported and tested.
8. ~~**Melee**~~ - **the battle is done** (P4 + P5): `src/game/game_melee*.c` hold
   the object model, the camera, the starfield, the scene, the ships, the AI and
   the whole weapons module (`game_melee_w_*.c`, a mechanical translation of
   `../src`'s 97 files), plus the 27-class behaviour table read from the image.
   What is left of HyperMelee is P6: the wrapper - the set-up screens
   (`hmscrwip.c`, `mfsetwip.c`, the four fleet screens), the menu bar, the player
   labels, the result screen, the ship-select screen and the device setup, and
   the encounter's "fight" path becoming live.
9. ~~**Audio**~~ - **done** (P2): `src/game/game_audio.c` is the slot machine
   (`sndslot.c`, `sndail.c`, `sndvol.c`, `sndfxvol.c`, `sndmus.c`, `sndvoice.c`,
   `sndfeed.c`, `sfxplay.c`, `musstart.c`, `vstream.c` and `sound.c`),
   `game_audio_ail.c` is the AIL 3.5 surface over `src/core/sc3_mixer.c`,
   `game_audio_bank.c` reads `VOCDATA` (through a *streamed* handle) and
   `GM.XMI`, and `src/format/sc3_adpcm.c` is the bank's ADPCM decoder, written
   from the decompilation because `../src` does not have it.  What is left of the
   group: the VQA clips (P3) and the volume *screen* (P7, it needs no new audio
   code - `set_music_volume`/`set_sound_volume`/`set_voice_volume` are there).
10. **Encounters** (`fleet_arrive`, `fleet_meet`, first contact, autoresolve):
   they need the dialog engine and the screens first.

| the movies | the decoder is a port of `Tools/sc3_formats/q_decode.py`, which is itself a port of the game's `q_frame_decode` (0x75E60) checked byte for byte against that code in an emulator, so the test pins **the FNV-1a of every frame** of `STAR129` (12), `STAR630` (13) and `STAR903` (241, five sampled) and compares the rest: `--qmovie` over the whole CD's corpus - **519 files, 17 403 frames, 0 differences** against `q_index.csv`'s geometry and frame counts, no chunk overrunning its file. The player is checked end to end (open, the chunk stream, the viewport, the palette, the frame it hands out is the reference's), and the story's message movies are counted through `game_movie_message_calls` - the prologue's `--play` run shows **90** of them |

## Traps found the hard way (do not rediscover)

* **A counter that measures the wrong thing turns a fix into dead code, and dead code
  looks exactly like a working fix.**  The campaign crash was "fixed" three times.  The
  third fix queued ICOM's post-battle comment (`dialog_challenge_defer`) and started it
  "once the conversation has ended", guarded by `dialog_is_running()` - which answered
  from `tree_depth`, a count of **walks**.  A fight happens in the *tail* of
  `race_dialog_start`, after `race_dialog_table[slot].run(node)` (the walk) has returned,
  so `tree_depth` is 0 exactly where the question is asked: the guard was always false,
  the comment nested inside the conversation anyway, and the player reported the crash
  unchanged.  When a guard says "while X is running", check *where* it is evaluated
  against *what* the counter counts - and pin the fix with a check that fails on the old
  code (the new one asserts the depth of every line the engine says, and a temporary
  "start it nested" build fails it).
* **One address, two names**: `dat_0e2819` is the **right** click (`../src/svpick.c:59`,
  `b == 2`), and 0x0E2818 is the left *release*.  `../src/svpick2.c:144` uses the first
  (de-activating a fleet), `:151` the second (the drag), and the port used the second in
  both places.  The effect was a player-visible ghost: every left click on a radar fleet
  was undone by its own mouse-up, so the fleet window emptied itself and the next click
  moved the *command* fleet.  Read a flag's meaning from the original's mouse-state
  function, never from the name the use site suggests - and when a port block is a
  literal translation, diff it line by line against the machine code
  (`disasm.py <function>`), not against the sense of the block.
* **`Copy-Item` restores a file's timestamp, and MSBuild believes it.**  Restoring a
  file from a backup after a temporary regression test silently keeps the *regressed*
  object file: the gate then "reproduces" the old failures with the fix in the source.
  Touch the restored file (`(Get-Item f).LastWriteTime = Get-Date`) or use
  `--clean-first` before believing a green or a red run after a restore.
* **`/MAP:sc3.map` is one file for every target, and the last link wins.**  The crash
  trace needs the map of the image that crashed; with one shared name the tests always
  overwrote the game's (`sc3_tests` links last), so a frame of `sc3_portable.exe` was
  resolved through the wrong image.  Each executable has its own map now
  (`CMakeLists.txt`, `sc3_crash_map`), plus `/OPT:NOICF` in Release so the whole-program
  optimiser cannot fold two identical bodies onto one address.

* **A condition that names *one* picture is not a condition that means "any
  picture".**  `../src/dlgeng.c:23` is `if (dialog_picture == 0x3200000)` - the
  dialogue frame's own picture - and three sessions read it as "a conversation owns
  a screen" (`!= 0`, and once as "unconditional"), which is true for every race but
  ICOM, whose conversation draws `STAR800#1` (`0x3200001`) with a *full* palette of
  its own.  The port then painted 47 of the screen's 48 low entries with the frame's
  colours - 28.30 % of the frame's pixels - and the player reported it three times
  as "the ICOM screen's palette is wrong".  When an `if` compares against a literal
  address, port the comparison, not the intent you infer from it: `disasm.py` shows
  the same `cmp` in the machine code.  (And when a *test* then "confirms" the
  inferred rule, check what it measured: the earlier test compared `0xFC..0xFF`,
  which the original sets unconditionally, so it could not see this.)
* **An off-by-one that the original's own heap tolerated is still a crash in the
  port.**  `load_ini_and_cmdline_overrides` writes its terminator at
  `ini_text[ini_text_size]` here, `../src/ini.c:48` writes `[ini_text_size - 1]` -
  and the byte past the block is the next heap header's.  The DOS build's allocator
  never validated its headers, so the original shipped with it; Windows' heap manager
  does validate, and the result was a `0xC0000374` about one run in ten, *detected*
  in a later test (`test_player_cfg`) and *made* here.  Two lessons: when a port and
  `../src` differ by one index, assume the port is wrong; and a flake whose detection
  point moves is a corruption, never a slow test.
* **A Debug CRT report goes to a *message box*, which is a silent hang headless.**
  `_CrtSetDbgFlag(_CRTDBG_CHECK_ALWAYS_DF)` on a corrupted heap pops a dialog: a
  ctest run then hangs with empty output and no exit code, and the batch loop that
  drives it waits for ever.  `game_selftest_run` sends `_CRT_WARN`/`_CRT_ERROR`/
  `_CRT_ASSERT` to stderr for ever now.  But note that the CRT's guard bytes did
  **not** see this corruption at all - `0xC0000374` comes from Windows'
  `HeapValidate` path, so `HeapValidate(GetProcessHeap(), 0, NULL)` (`SC3_HEAP_VALIDATE`)
  is the check that matches, and it works in a Release build too.
* **No debugger, no page heap, and still a stack: the exception handler plus the
  map file.**  `gflags`/`appverif` need an administrator, which an agent session may
  not have, and neither MSVC's `/fsanitize=address` (x86, VS 18: the compiler test
  fails) nor `SetUnhandledExceptionFilter` works for `0xC0000374` (the heap manager
  reports it as a fatal failure and never calls the filter).  What does work:
  `AddVectoredExceptionHandler` prints the exception and `RtlCaptureStackBackTrace`
  the frames, `GetModuleHandleA(NULL)` gives the image's runtime base (ASLR moves
  it), and the linker's `/MAP` (`-DCMAKE_EXE_LINKER_FLAGS=/MAP:sc3.map`) turns the
  frame addresses into function + offset.  That is `SC3_CRASH_TRACE`, and it named
  `ini_delete` <- `test_player_cfg` in one run after a day of guessing.
* **An out-parameter left unwritten reads as whatever was on the stack.**  The
  port's `mouse_get_state` returns early while the mouse is not *framed*
  (`input_frame` is what turns it on, and a headless test may never call it) - and
  it used to return without writing `*px`/`*py` at all.  `ui_post_event` passes two
  stack shorts and then stores them in the event, so a *posted click* carried
  (-29812, 0): it missed every ship slot, the screen waited for another event and
  spun for ever.  A getter with out-parameters must define them on **every** path,
  including the early returns; and when a headless screen's behaviour depends on a
  pointer's position, print the position (the `SC3_PROGRESS` trace of the melee's
  event loop prints exactly that).
* **A loop that leaves only on input must have a budget in a headless run.**  The
  melee's interactive screens leave on a key, a click, or the port-only
  `melee_ui_frame_spent()`; a driver sets that budget from `--frames`, and **no
  test did** - so `SC3_ONLY_TEST=melee_fleet` hung for ever in
  `melee_ship_select_screen` (and the rare full-suite hang inside `test_melee_hm`
  was the same shape).  `game_selftest_run` now sets
  `melee_ui_set_frame_limit(20000)` for every test.  The rule: a test that can
  reach a screen with an event loop gets a bound, because "the events will come"
  is exactly what a headless run cannot promise.
* **A test that passes in the full suite may still be broken on its own.**  The
  tests leak state (`mouse_on`, `player_input`, the melee's budgets, the queue, the
  module bindings), so `SC3_ONLY_TEST` - the diagnostic that makes a bisect
  possible - can fail where the gate passes: `test_melee_fleet` hung alone (fixed:
  the mouse had to be framed and the screen needed a budget), `SC3_ONLY_TEST=melee`
  still ends in `test_melee_dev` with `0xC0000005`, and `test_orbit` used to free
  through a closed image's `plasma` pointers (fixed by binding
  `plasma_init_world`/`random_init_world` in the test, as `run_orbit` does).  Run
  the full suite for the verdict and a subset only to localise; when a subset
  misbehaves, suspect what the earlier tests left before suspecting the code - and
  bind every module a test touches to *its own* image.
* **A map file names *one* of several functions that share an address.**  The
  linker's identical-code folding (`/OPT:ICF`, on by default) merges bodies that compile
  to the same bytes, and `SC3_CRASH_TRACE`'s resolution then reports the first name at
  that address: the two story tests' crash came back as `text_context_write +0x189`
  with a body that does not match `game_tctx.c`'s source at all.  A build with
  `-DCMAKE_EXE_LINKER_FLAGS="/MAP:sc3.map /MAPINFO:EXPORTS /OPT:NOICF"` (and then back
  to the plain `/MAP` afterwards) gave the real chain in one run:
  `sub_010d00` -> `race_dialog_start` -> `game_over_show` -> `text_printf` ->
  `text_context_write`.  When a resolved frame "cannot be that function", suspect ICF
  before suspecting the map.
* **A driver's frame budget is not a screen's budget.**  The melee's screens leave on
  a key, a click or a frame budget, and the only way such a budget can leave is *as
  Esc*: the launch screen answers `*slot = -1`, the launch gives the round up and the
  game is back on the HyperMelee screen.  That is right for a headless driver (nobody
  can click) and wrong for a player - and the driver applied it to every run with
  `--frames`, which is every documented invocation.  The reported symptom was exactly
  "choosing the ships for the battle leads nowhere".  A budget that exists because
  "nobody is there to press a key" must be given to the runs where nobody is there
  (`--backend null`, the harness switch), never to a run with a window.
* **A clock that only moves when somebody pumps it is not a clock.**  `get_ticks()`
  is `sc3_clock_ms()`, which the *pump* feeds (`sc3_clock_update(platform->ticks_ms())`)
  - and a battle's frame pacing is `while (get_ticks() < NEXT_FRAME());`
  (`../src/mframe.c`), a busy wait on the original's PIT, which counts on its own.
  The port had therefore made "the clock ticks" depend on "somebody calls
  `ui_get_event`", and a `--play` battle calls neither it nor anything else that
  pumps: the first battle frame armed `NEXT_FRAME = now + 40` and the second waited
  for a clock that could never move.  The fix is the *platform's* own clock
  (`sc3_clock_set_source`, registered by the `win32` and `sdl3` backends), not more
  pumping: a headless backend keeps feeding time by hand, which is what keeps its
  runs deterministic.  When a busy wait hangs, ask who advances the clock before
  asking who was supposed to call it.
* **A screen that presents through a hook needs somebody to install the hook.**  The
  battle draws and presents through `melee_set_present`, a function *only the
  embedder* calls - `--melee --loop` passes `NULL` on purpose (it is headless), and
  a `--play` run passed nothing at all.  The result was not a crash but a picture
  that never changed: the pre-battle frame stayed on the screen while the round ran
  behind it, and the ships' devices read a mouse state nothing was framing.  If a
  module has a `set_*_hook`, grep for its *callers* before believing the module
  runs: `melee_set_present` had none in the whole tree.
* **A frame budget that counts pump calls is not a frame budget.**  A screen loop
  asks the pump through `ui_get_event` as fast as it can spin - hundreds of calls a
  second on a real clock - so `--frames 300` was spent in a fraction of a second and
  the picture was redrawn far faster than the game moves.  The pump now presents
  (and counts) one frame per `PLAY_FRAME_MS`, and a window run's *interface* loop is
  no longer given a budget of loop iterations (`interface_loop_set_frame_limit` is
  for the headless runs, where one iteration is one 40 ms frame): a player's game
  must not be cut short because the loop happened to spin.
* **`build_win32.bat` with no argument builds *Debug*.**  `%CFG%` defaults to
  Debug, so a bare `build_win32.bat` writes `build\win32\bin\Debug` and leaves
  `build\win32\bin\Release` at the *old* exe - two window experiments of this
  session ran a stale Release binary and "hung" in code that had already been
  fixed, and one gate looked green against an exe that did not contain the change.
  Use `build_win32.bat test` (Release + ctest + the save oracle) or
  `build_win32.bat Release`, and check the exe's timestamp against `main.c`'s before
  believing a run.
* **MSVC fails the process on `setvbuf(stream, NULL, mode, 0)`.**  A buffer size of
  0 with a NULL buffer is an *invalid parameter*, and the default invalid-parameter
  handler is `__fastfail`: the process died with `0xC0000409` before printing a
  single line, which reads like "the driver vanished".  Pass a real buffer and a
  non-zero size.  Two more notes from the same hour: this CRT does not honour
  `_IOLBF` on a redirected stdout (a hanging run printed nothing, which is how a
  hang stayed invisible), so the driver's stdout is `_IONBF` now; and a driver that
  prints a *report* rather than a *trace* cannot tell you where it stopped -
  `SC3_PLAY_TRACE=<n>` is the trace (pump count, frames, hypermelee frames, melee
  screens, `melee_state`, the harness's own state).
* **A flag in the image's *data* can select an optimisation the port never
  implemented - and then it is not an optimisation, it is a missing clear.**  `0x0C198E`
  (`dat_0c198e`, the "inverted play area" of Alt-F6) is **1** in `SC3.EXE`'s data, and
  `melee_frame_step` reads it to decide whether to clear the arena:
  `if (!MU(VA_RADAR_ON) && !MW_AT(VA_INVERT_ROWS)) { set_color(0); fill_rect_engine(...) }`.
  The original's cheap-redraw path (repaint the changed rows, restore the rest) is not
  ported, so the port honoured the flag and lost the clear: every frame was drawn over
  the previous one and the ships, the planet and the stars smeared into long trails.
  Two lessons.  (a) When the port reads a mode byte out of the image, check that the
  *whole* behaviour that byte selects is implemented - half of it is worse than none.
  (b) A defect that only shows *between* frames cannot be found in a single dumped
  frame: `--melee --dump` draws once (and `melee_redraw_scene` clears unconditionally),
  so the trail was there for a whole session of dumps without showing up.  The test that
  pins it paints the arena, draws one frame through `melee_frame_step`, and counts the
  marker colour that survived - with the image's own flag and with the port's.
* **A conversation is a *view on the interface stack*, and its pop is what gives
  the screen its palette back.**  `../src/dlgeng.c:72` pushes
  (`interface_push`) and `:174` pops (`interface_pop`); the push sends the screen
  `LEAVE_VIEW` and drops the interface to mode 0, and the pop re-enters it with
  `ENTER_VIEW` - which runs the screen's own `*_view_open`, the only place that
  reads *its* palette (`system_view_open` → `read_picture_header(0x1910000)`, the
  colony → its record, the orbit → its own).  The port called `restore_loaded_view`
  but neither half of the pair, so a dialogue ran over a live interface and
  nothing re-entered the screen afterwards: the palette stayed the dialogue's and
  pieces of its picture stayed on the screen - the "after a dialogue the palette
  is broken" report, for every race.  Two consequences worth knowing before
  touching it: the screen is now entered **twice** in a scripted run (`system
  2@5`), and a *test* that runs the interface loop must end with
  `interface_stop()` - `test_mainmenu` did not, so the next test's conversation
  (`test_story` walks the two orbit hooks, which start one) pushed a view that no
  loop would pump, and the suite **hung** instead of failing.  A guard on
  `interface_is_running()` inside the dialogue covers that too, and it is what
  keeps the tests honest: they never run a conversation under a live interface.
* **A clipping `.Q` owns the low palette entries, and the dialogue's screen frame
  lives exactly there.**  Every talking-head clip (`sc3_data\Q\STAR195…213`) is a
  107×80 `.Q` whose **first** frame carries a 768-byte palette chunk; the player
  copies its first **0xF8** entries into `palette_lut` (the original's `q_palette`
  *is* `palette_lut`, `../src/mainpath.c:65`, so this is faithful) and those
  entries are **black in 0..0x2F** for the Humans' clips while the dialogue's
  background picture (`STAR800#0`) owns exactly 0..0x2F - `dialog_palette_save`
  copies 0x90 bytes of it.  The first frame of the animation therefore presents
  the frame around the head through the clip's palette: **black** for the Humans
  and **pure blue** for the Daktaklakpak (the measured frames: 58.6 % black and
  51.3 % `#0000FF`).  The original gets away with it because it only programs the
  DAC when something asks; the port presents `palette_lut` on every frame, and two
  port-only deviations made it permanent: `dialog_redraw` copied the *live* LUT
  into `dialog_saved_palette` (so the clip's black became "the screen's palette"
  for the rest of the conversation - `../src/dlgeng.c:177-189` has no save there)
  and nothing put the palette back after a clip frame.  `dialog_clip_frame` now
  ends with `dialog_palette_commit()` and the copy comes from the picture only.
  **And the headless walk could never have caught it:** `--dialog` never called
  `dialog_set_clips(1)`, so no clip was ever played in a headless conversation.
* **A function that answers a *width* is not a row count, even when it is called
  "rows".**  `galaxy_star_status_rows` returns `rows * 27` - pixels, because its
  caller adds it to the left edge for the label's panel (`../src/wip/galinwip.c:
  92`).  The port also multiplied it into the panel's *height*
  (`bottom = rows * 0x12 + y + 0x11`) where the original uses `n`, the number of
  icon rows (`bottom = n * 18 + y + 0x11`).  For Helios that put the bottom
  thousands of pixels down the map: `sub_015170` clamps its own fill, the two edge
  lines do not, and the panel covered the lower half of the screen.  Read what a
  helper returns before using it twice.
* **The blit's transparent colour is a byte of the image, and it is 0xFF - not 0.**
  `transparent_color` lives at **0x0DC6D5** and the retail value is 0xFF; modes 4
  and 5 skip it (`../src/wip/vidwip.c:243,260`), and the melee's own scaled blit
  tests 0xFF as well (`disasm.py 410A0`).  The port started it at 0, which in
  these pictures is an ordinary colour, so every sprite with a 0xFF background was
  drawn inside a filled rectangle of the palette's 0xFF colour (a bright blue) and
  its real black pixels were dropped: the pre-battle ship tiles (the Precursor's
  is 4318 of 87x92 pixels of 0xFF), the battle hulls, the system screen's fleet
  window, the colony's facility icons.  Two old tests had to be *re-aimed* rather
  than re-pinned - they compared a drawn frame against the source's own hash
  (`mode 4` skipping 0 made the two agree by accident) and looked for the picture
  at a pixel that is 0xFF.  When a "sprite" looks framed by a solid colour,
  compare the picture's dominant index before believing the blitter.
* **A static array of sprites is not an array of sprites until it is
  `sprite_init`ed.**  `load_sprite` refuses a struct whose `magic` is not the
  sprite magic, and a `static struct sprite frames[32]` is all zeros - so the
  original's `system_view_load_sprites` *starts* with
  `for (i = 0; i < 32; i++) dat_0e2000[i] = sprite_init();`
  (`../src/sysview.c:66-68`) before it loads anything.  The port kept the ship
  icons' half of that function and dropped the frames' half, so every
  `load_sprite` into the turning planet failed **silently** and the planet under
  the fleet never rotated: `system_view_draw_planets` fell back to the *static*
  picture (`get_cached_picture(pl->pic)`), which is why the screen looked right
  everywhere except the animation.  The same shape caught the colony's
  `icon_sprites` and the save dialogs' captures - when a sprite "does not load",
  check that something called `sprite_init` on it.  A test can hide this for
  ever: `test_system` opened the image but never set the data directory, so *no*
  picture could load in it and the gap was invisible.
* **An index named `r1`/`r2` in a draft is not a radius.**  `../src/sysview2.c`
  computes the planet area's left edge as `pl->r1 - pl->r2 - 2` on the system's
  first planet, and in that file's packed struct `r1` is `+0x1C` and `r2` is
  `+0x20` - i.e. **x minus r** (the left edge of the planet's box), not a radius
  difference.  The port read it as `r - rx` (a radius minus a *radar* coordinate),
  got 1 instead of Helios's 63, and the planets' area clear then filled over the
  system's sun - a black rectangle where the sun should be.
* **The galaxy's two single icons are not interchangeable.**  `dat_0e156c` is the
  **fuel gauge** (0xDC001E) - `galaxy_draw_fuel_icons` draws it - and `dat_0e1c5c`
  is the **artifact** (0xC80075), drawn by `galaxy_draw_artifact_icon`
  (`../src/galload.c:106-109`, `../src/galicons.c:129`).  The port loaded them
  the other way round, which is what "the fuel row shows the artifact's picture"
  looks like.  `galaxy_fuel_icon_id()`/`galaxy_artifact_icon_id()` are the test's
  handles.
* **A reference picture in `docs/img/` may be the port's own render.**
  `docs/img/colony-screen.png` is **pixel-identical** to
  `game_sim --shot … --screen colony` (245 colours, 8808 black pixels, 0 of
  307200 differing), so it cannot arbitrate a defect the simulator shares: it
  draws no palette side effects, its own font and its own icon choice.  Before a
  frame is declared "wrong against the reference", check where the reference came
  from - and prefer the image's own records (the portrait record matched the
  frame's window **136960 of 136960 pixels** through the presented palette, which
  is what proved that screen right without a screenshot).

* **A save file has two shapes, and the loader has to be told which one it is
  looking at - the loader that guesses HANGS.**  `save_chunk_header` writes the
  0x50-byte name only `if (save_header != NULL)`, which is true when the *save
  dialog* is what writes the file (an F2 save: 22 470 bytes = 80 + 22 390) and
  false for the start-up `save_game` (`RESTART.DAT`, 22 390 bytes) - while
  `load_chunk_header` reads 0x50 bytes *unconditionally when it is called from the
  dialog*, which is always.  So loading a headerless state save through the Load
  entry read every chunk 80 bytes late: the colony count came out 0, the fleet
  chunk began at the COLO chunk's own bytes (a "fleet array" of 390) and its
  `idx == -1` sentinel was never found - **the game hung with no output at all**
  (the sentinel loops read zeros for ever, and the chunk header flags nothing,
  because the original's reads return nothing).  Three guards, all port-only and
  all commented at the code: `load_read_raw` sets `sl_eof` when a read comes up
  short and the two sentinel loops break on it; `load_game` returns 0 when
  `sl_eof` or the stamp does not follow the last chunk; and
  `load_game_dialog_body` returns *the load's* answer instead of "a row was
  picked".  A wrong-shaped file is now refused - "the loop ran 0 frame(s)" - and
  the real save loads right after it.  When a load does nothing at all, check the
  shape before the data: `dump_va`-style hexdump the first 4 bytes (a name, or the
  GOLB count) and the chunk offsets (`load: chunk N at OFF` behind a `getenv`
  switch was how this was found).
* **A test that loads a broken file poisons the process for every test after it.**
  The world (`colony_count`, the fleet array, the queue) is process-wide, and the
  loader writes into it *as it parses*: my first version of the mis-shaped-file
  check left 390 garbage fleet slots and a garbage colony list behind, and the
  flaky `0xC0000374` that followed looked like a crash in a later test.  Two rules:
  a test that loads a file it expects to fail must **reload a good one before it
  ends** (the test does now: 26 colonies, 128 slots), and a test that reaches a
  module whose body the *menu* calls must **bind that module to its own image**
  (`player_cfg_init_world(&data)` in `test_mainmenu`) - otherwise it writes through
  the pointers of an image an earlier test closed.

* **The colony's facility table is twelve records of `0x1E` bytes, and the struct
  that views it must be packed.**  `struct cv_facility` (`../src/colview.h`) is
  `{unsigned pic; unsigned pic2; char pad8[0x16]}`, and MSVC rounds that to **32**
  bytes: the four per-race-kind tables at `0x0B03E8`/`0x0B0550`/`0x0B06B8`/`0x0B0820`
  are read with a stride of `0x1E`, so every record but the first came out two
  bytes late (`facilities[1].pic` was `0x000102BC` instead of `0x02BC0002`).  The
  damage did not look like a table bug at all: `colony_update_facility_icon` sizes
  the icon as `anim + (level * 2 + pic - 1)`, so a garbage `pic` of 0 with a level
  of 1 gives **picture id 1** - the 640x480 main-menu background - which
  `colony_view_redraw` blits at the icon origin, i.e. over the whole frame: the
  colony's surface and its buildings vanished (79 % of the frame black) while every
  slider still drew.  The fix is `SC3_PACK_PUSH` around the struct; `test_colony_view`
  now pins `sizeof == 0x1E` (it printed `got 32 (0x20)` with the packing removed),
  every record's `pic`/`pic2` against the image's own dwords, and that no icon is a
  full-screen picture.  The same rule caught `struct credit` (0xAE82C) and
  `struct orbit_object` before it - a struct that views an image record keeps the
  packing, always.
* **A `--dump` is whatever the run ended on, not the screen you were looking at.**
  The scripted run ends inside the F3 load dialog, so `--dump f.ppm` wrote a 79.9 %
  black frame - and two sessions read that as "the colony screen draws nothing"
  (`build\scratch\colony_end.ppm`: 241 colours, 79.7 % black).  `--dump-mode N`
  takes the frame the first time interface mode N is up (`1` galaxy, `2` system,
  `3` orbit, `4` colony, `6` menu), and only then: the colony frame is **241
  colours, 3.6 % black** against the DOS reference's 240 / 2.8 %,
  `docs/img/colony-screen.png`; the orbit view is 110 colours at its first entry.
  When a headless dump looks wrong, first ask *which* moment it is.

* **A pump may not keep a clock of its own: the game reads the backend's one, and
  `delay_ticks` pushes it backwards.**  The scripted player's pump advanced a
  counter of its own (`g_script.now += 40`) and called `sc3_clock_update` with it,
  without ever polling the backend - so `platform->ticks_ms()` stayed where it
  started.  Every `delay_ticks` (each message movie's fade, each panel button's
  press animation, `sub_013cb0`'s second) then did
  `sleep_ms(1); sc3_clock_update(platform->ticks_ms())`, and `sc3_clock_update`
  *restarts the clock's base whenever the value goes backwards*: the game clock
  fell back to ~0 after every animation, while the posted events still carried
  their old (now far future) times.  `game_interface_loop` reads the devices only
  `if (ui_queue_is_empty())`, and the drain can only take a *due* event - so one
  event with a future time froze the input path for ever: `--play --script` sat
  on the system screen ('queue: type 0x4000 key 2 time 3720, now 1560') and
  re-clicked a planet that never answered, which is exactly the shape of "my
  clicks only reach the orbit".  The pump polls the backend and throws its input
  away now (`play_pump_script`), so the whole game reads one clock.
* **The pump runs several times per interface frame, and a click must outlive
  one.**  `game_interface_loop` calls `ui_get_event(0xF)` (the only place where
  the *widget layer* and the devices are read) and then drains the queue with
  `ui_get_event(0x7FF0)`; each of the two pumps.  A scripted hand that advanced on
  every pump therefore pressed and released the button between two reads, and
  every screen that latches an *edge* saw nothing - `system_view_mouse_state`
  (the planet click) and `widget1_handle_event` (every panel button: hit test on
  event type 4).  The galaxy map's System button worked through all of this only
  because the map reads the coordinates itself.  The hand moves once per interface
  frame now and holds a click for two (`script_click`); the two screens that latch
  edges are the ones to check when a click "does nothing" in a headless run.

* **`fade_in_palette` destroyed its own source when handed the LUT.**  It builds
  each step from `pal` and hands it to `set_palette`, whose `set_palette_range`
  memcpy's the buffer *into `palette_lut`* - and every caller passes `palette_lut`
  (the splash, the messages' fade, the credits' reveal).  The first step (k = 0)
  therefore zeroed the LUT and every later step read zeros: the fade ended
  all-black.  The body snapshots its source now, and `test_palette` pins it.* **A movie's length is now a test, not a run to watch.**  `test_movie` walks the
  nine start-up and prologue clips (923, 924, 925 and the six of
  `../src/story.c:96-102`) to their end at the viewport their chain uses and
  asserts the frame count against `q_index.csv`: **139 / 119 / 90** and
  **267 / 99 / 240 / 60 / 150 / 124**.  A clip that believes the header's loop
  point runs past 1000 frames and the test says so; one that stops early fails the
  count.* **A `.Q` header's `+0x0C` field is not a loop point, and taking it for one made
  every message movie replay for ever.**  `game_movie_render_frame` restarted the
  stream at `hdr.loop_offset` when the file ended, and STAR923 has `0x118C` there
  (smaller than the file), so the start-up chain never got past its first movie -
  "not all of the splash screens play".  `--movie 923 --frames 400` drew **400**
  frames with the decoded index stuck at 123.  Looping is opt-in now (`mv.loop`,
  set only by `dialog_clip_play` for the idle clips): 923 draws its **139**
  frames, 924 its **119**, and `--play --menu-choice 1` reports **9** story
  messages (3 start-up + 6 prologue) instead of 7.
  *Corrected 2026-12-05 (KNOWN-ISSUES A15):* `+0x0C` **is** the loop point of a
  streamed file (every dialogue clip has `0x320` there); a block-read file (the
  start-up movies: `+0x12` = 0x8000) loops to 0x8000.  The original jumps there
  at the end *and sets the frame count to 0* (`../src/qmovie.c:361-368,
  512-517`), so every caller that stops on a zero count plays a clip once.  The
  port's `mv.loop` made the dialogue clips loop for ever (they only stopped on a
  key); it is gone, `movie_end_of_stream` does the original's step, and the
  start-up chain still draws 139 / 119 / 90 frames (`test_movie`).
* **The start-up chain's waits spin on a clock that only moves when the platform
  is polled.**  `while (!timer_expired() && !poll_event());` (the splash's
  2 500 ms and the two 1 000 ms gaps) and `delay_ticks`' busy wait both read
  `get_ticks()`, which the port only advances from a platform poll - so they
  burned their spin guards instead of waiting.  The waits now sleep and pull the
  platform's clock (`startup_wait`, `delay_ticks` + `game_startup_platform`), and
  the null backend's `sleep_ms` advances its virtual clock.
* **A pump installed before the chain answers the chain's own key tests.**  The
  three start-up messages are guarded by `poll_key()`; with
  `dialog_pump_headless` (which presses Space) installed before
  `game_startup_run`, one key answered all three *and* the splash's waits.  The
  dialogue's pump goes in after the chain now - that alone took the start-up
  messages from 1 of 3 to 3 of 3.
* **The AIL streaming buffers have three states, not two.**  `ail_pull` marked a
  buffer empty at the moment it handed it to the mixer, so
  `voice_stream_refill` overwrote the chunk the mixer was still reading: the
  spoken line skipped (26 position jumps in a 929 capture, only 68.7 % of the
  record heard).  A chunk is released only when the mixer asks for the next one
  (`voice_advance` does exactly when the previous chunk ran out); the capture's
  chunks come out in order now.
* **The hull-icon table is 29 records of `0x14` bytes, not 29 dwords.**  The port
  read `0xB38B4 + 4*i`, so record 5k showed ship k's hull, 18 slots drew STAR200
  tiles (18x13 instead of 60x40) and six drew nothing - the system screen's fleet
  window showed other ships' pictures, with the crew label floating far right.
  `load_sprite(&ship_icons[i], ship_icon_ids[i * 5])` (`../src/sysview.c:76`,
  `disasm.py 0x20FF0`: `add ecx, 0x14`).
* **`dialog_saved_palette` can be black, and the pose change's commit then paints
  the panel black.**  `dialog_palette_save` is taken once, in
  `init_game_subsystems`, and ignores `read_picture_header`'s result; when that
  fails (the pack is not found yet) the copy is all zeros, and the commit the H3
  pass added (`../src/dlgeng.c:233-235`) puts it over entries 0x00..0x2F - the
  frame and the portrait's panel.  The save is valid only when the picture read
  really happened, and the restore keeps the live palette otherwise.

* **`fleet_load_file` had no bound on the roster, and `set_save_dir` is sticky.**
  Two defects that only bite together.  (a) `melee_fleets_load_both` leaves the
  save directory at "FLEET", so a *later* save in the same run lands in the game
  directory as `FLEETnnn.SAV` - and the next `melee_fleets_load_both` reads that
  save as a fleet file: its 22 470 bytes give arbitrary shorts at +0x20, the
  counts explode, and the original's unbounded `MELEE_NAMES[side][n++]` writes
  past its 25 slots (the fleet test hung on it).  The port now stops at 25 (the
  "bounds check where the original reads out of bounds" the porting tax allows),
  and the HyperMelee report no longer calls `fleet_dir_has_files()` - it was the
  call that set the directory.  If a fleet screen ever *does* set it, restore the
  previous directory afterwards.
* **A pointer read out of an image record is a *virtual address*, not a host
  pointer - three times in one session.**  `volume_items[i].label` (0x0AF040) and
  `widget3.label` are 32-bit addresses of the data object; the port's data lives in
  a host buffer somewhere else, so `strcmp`/`draw_text` on the raw field reads
  nothing or crashes (`draw_text` calls `text_get` first, which a stray VA does not
  survive).  Everything read out of an image record as a `char *` goes through
  `world_at()`/`sc3_data_at()` - the rule `game_world.h` states for
  `struct star_system.name`.  Two of the three cases were found by a crash, the
  third (`volume_items`) by a test.
* **A driver cannot tell `ui_get_event` "the budget is spent".**  Its pump type is
  `void`, so the volume panel's `ui_get_event(0xF, ...)` loop and HyperMelee's
  `ui_get_event(0x7FFF, ...)` loop spin for ever headless: only Esc, Quit or OK end
  them, and nobody is at the keyboard.  HyperMelee got the port's own frame budget
  (`hyper_melee_set_frame_limit`, fed by `--frames`), the pattern
  `main_menu_loop` already had.  A test driving such a screen must feed the
  *keyboard device* (`input_scan_code`), not the event queue: mask 0xF reads no
  queue at all (`game_input.c:644` wants a `0x7FF0` bit), so `ui_post_event` is
  invisible to it.  **The same budget now covers the rest of the melee** -
  `melee_ui_set_frame_limit` (`game_melee.c`) is the counter of
  `melee_ship_select_screen`, of the wrapper's round loop (`game_frame_update`,
  which leaves it the way the quit key does) and, through `--play`, of any battle
  the adventure walks into: before it, a fight entered from the plot (a first
  contact, the raid) reached the ship-select screen and spun there for ever, and
  `--hypermelee-fight` pressed F and never came back.  The ship-select screen
  answers `*slot = -1` on the budget - the same answer its Esc gives, "this player
  launched nothing".

* **Every driver had its own list of `*_init_world`, and the lists disagreed.**
  `system_init` bound twenty modules; `run_dialog` (`--dialog`) bound five and
  `run_melee` (`--melee`) bound the melee's own.  The melee module's image
  (`melee_image`, the base of `MELEE_AT`) was set only by `game_melee_init`, whose
  one caller was the `--melee` driver - so **the main menu's HyperMelee entry and
  any battle entered from the adventure crashed** (`0xC0000005` in
  `MELEE_AT(0x0C1968)`, i.e. in `fleet_dir_name_str()`), and so did a `--dialog`
  walk of a race whose conversation asks the fleet directory (race 21: the run
  "hung", which was really an access violation behind a WER delay and a fully
  buffered stdout).  The fix is one function, `sc3_worlds_bind` (`game_startup.c`),
  called by all three drivers; `--play --menu-choice 0` now runs and
  `--dialog --index -1 --race 21` finishes (`end: 16 line(s) said, 9 answer
  list(s)`).  **Do not add a binding to a driver - add it to the list.**
* **A `struct` that views an image record must be packed, and the credits' one was
  not.**  The credits table (`0x0AE82C`) is `0x110` records of **6** bytes
  (`{unsigned short kind; uint32_t value}`); `struct credit` was declared with that
  comment but without `SC3_PACK_PUSH`, so MSVC padded it to 8 and only the first
  entry read correctly - kinds came out as 460/512 and `cr_str()` was handed a
  garbage virtual address (`text_width(NULL)`), i.e. a crash on the menu's Credits
  entry.  The self test could not catch it: it checked the *image* with `memcpy`
  at the right 6-byte offsets and then ran the screen in a mode where
  `poll_event()` answers at once, so the loop body never executed.  Both are
  pinned now (the table through the port's own accessor, and a walk that reaches
  the end).
* **`gui_group_pop` never gave the game clock back.**  `gui_group_push_record`
  pauses it (`../src/wip/guiwip2.c`), and `../src/guigrp2.c:20` resumes it on the
  pop; the port's pop did not, so after the first orbit or colony dialog closed
  `clock_paused` stayed 1 and **the world clock stopped** - masked only by the next
  view change (`game_iface.c:429`).  One line, pinned by a test.
* **A widget event's payload is `key`, `f8` and the point - and kinds 2, 3 and 6
  dropped two of the three.**  The original posts
  `sub_015ca0(0x2000, KEY, gui_pressed_index, point, 0)` (kind 2: key 4 and the
  widget's **centre**; kind 3: key 5 and the event's point; kind 6: key 6), and the
  screens read `e->f8` as "which widget" (`game_orbit.c:1351-1384`,
  `game_colony_view.c:570-597`).  The port posted `ui_post_event(0x2000, 4+index)`
  instead: no index, the live mouse point, and index 1 arriving as **key 5** - i.e.
  as a slider, which is how a hot rectangle on the orbit view ended up running
  `orbit_view_apply_cargo_scroll`.  Worse, every colony priority slider wrote
  action 0's priority with slider 0's value.  Kind 1 had the same defect and was
  fixed in S1; the test that let the others through only checked that *an* event
  was posted, never its contents.  The clock (kind 6) had a second hole: its press
  branch was absent, so `gui_pressed_index` was never set, the release branch
  never ran and **the game-speed slider was unreachable**.  All of it is pinned by
  payload assertions per kind.
* **`widget2_draw_one` opened its draw bracket conditionally and closed it
  unconditionally.**  `../src/widget25.c:44` calls `draw_begin()` before drawing,
  full stop; the port had it inside a "is the widget under (300,400)" test while
  `draw_end()` stayed outside, so `draw_busy` drifted negative and
  `get_draw_depth()` - which callers like `orbit_object_menu` use to decide
  whether to open a bracket themselves - answered nonsense.
* **An intermittent `0xC0000005` was seen once, right after these changes, and did
  not reproduce in six runs of the same 300-frame command.**  Keep it on the soak
  list (`--play --menu-choice 1 --data ..\sc3_game --frames 300`, six times); the
  one crash happened on the build that also introduced the widget payload fix, so
  a stale-exe build race cannot be ruled out - and the pattern is exactly the
  `0xC0000374` seen once in S4.  If it recurs, the trap technique is the one that
  works here: `getenv` switch + `fprintf(stderr)` (unbuffered, survives the crash).
  `system_init` decided "is there a LEGEND.INI" with
  `sc3_path_join(dbpath, cap, game_dir, "LEGEND.INI") == 0` - but the join
  returns the length (`22` for a good path) or `-1`, so a *successful* join read
  as a failure and the game always took the "empty INI" branch.  Every CONFIG
  switch of the original was therefore ignored for the life of the port: the
  voice stayed off (`voice_enable(CONFIG[3])` never ran, and the dialogue's
  voice branch - which plays the line *and* runs the head's speech clips - never
  executed), and the three volumes and the dialogue's text mode kept their
  defaults.  The fix is `joined >= 0`; the path is a function of its own
  (`startup_load_ini`) and `test_ini` drives it, so the convention cannot drift
  again silently.
* **`dialog_set_clips(1)` sat *before* `dialog_init`.**  `dialog_init` writes the
  dialogue module's defaults, `dialog_clip_enabled = 0` among them, so the
  setter that enables the talking heads was overwritten by the very call that
  followed it: no dialogue ever showed a face animation, not even the idle clips
  after a line.  The clips are enabled *after* `dialog_init` now, and the clip
  itself is a real `.Q` movie (`dialog_clip_open` -> `game_movie_open_asset`,
  whose kind-4 search already looks in the `Q\` subdirectory).

* **The movies were paced by the game clock, which only moves when the game is
  pumped.**  `q_movie_sync_frame` waits on the PIT (`get_ticks`); the port passed
  `sc3_clock_ms`, which the port only advances from `interface_loop`'s pump - so
  inside the movie player, whose `delay`/sync loop *is* the waiting (the intro
  runs its own loop around `game_movie_sync`), every frame burned the 1000-iteration
  guard and the intro played at ~1 fps.  The port's movie clock is now the
  platform's wall clock (`game_movie_set_clock(platform->ticks_ms, sleep_ms)`,
  set from `game_startup.c`), and `dialog_clip_frame` (../src/dlgclip.c:176-191)
  paces the head's clip at 60 Hz the same way.  A headless run keeps its synthetic
  40 ms/poll clock, so `--play` stays deterministic.
* **`gui_draw_tooltip` was an empty stand-in, and the widget clock was drawn by
  nobody else.**  The image's only call to `widget6_draw_all` (0x27C90) is from
  `gui_draw_tooltip` (0x23680, at 0x2368C), so with the stand-in the time widget
  at (0,469)-(75,479) was never drawn on any screen.  The body is ported now
  (from `../src/wip/guiwip.c`) and the clock is back.
* **A tip pointer out of the image is a *virtual address*: resolve it before
  dereferencing.**  The ported `gui_draw_tooltip` read the widget's `tip` field
  and tested `*tip == '\0'` first; for a template copied out of the image the
  field is a VA (0x0A5F74 for the orbit panel's buttons), so the test dereferenced
  address 0x0A5F74 in the host process - an access violation the moment the
  scripted run hovered the orbit view's Colony button (the galaxy map's tooltips
  survived only because those tips are host pointers).  `gui_tip_string` now maps
  a value below the image's ceiling through `world_at` *first* and only then
  looks at the byte.
* **`text_region_draw` dispatches on the region's `flags`, not on its `type`.**
  The dialog's text area was drawn with a background fill because the port
  switched on `type` (1 for a text region) and painted; the image's `sub_079A80`
  loads the record's flags byte (`[record+1]`) and only fills for 1 and 2, and
  `push_text_context` stores 4 (`GUI_EVENT_*`'s "transparent" path).  With the
  flags switch the dialogue band is the picture again (`docs/img/dialog.png` is
  the reference: 44 colours and white text, no fill).
* **`dialog_voice_enabled` is a byte of the image, not 0.**  The port hard-coded
  it to 0, so the dialogue's voice branch (`../src/dlgeng.c:255-278`) had never
  run: no clips, no mouth.  `game_dialog.c` now reads `0x0DA042` (it is 1) and the
  branch plays the line's speech clip through `voice_play`/`voice_stream_refill`,
  one refill per clip frame, exactly the original's shape.
* **The mixer's centre pan is 63:64, not 62:64.**  `gain = volume * (127 - pan) /
  127` per side with pan 64 gives 8127 and 8256 in Q14, so a full-scale ±12 000
  mono source comes out of the 1-channel mix as ±6 000 (not ±5 952): the
  average of the two halves.  A test that expects the symmetric value fails on
  a correct mixer - pin 5999/6000 and say why.
* **`--audio --seconds` was a wall-clock limit that only worked for a sample.**  A
  capture run has no wall clock (the null backend's `ticks_ms` moves only in its
  own `poll`, and the capture platform replaces `poll`), so a *looping* source
  never ended the loop: the music capture once ran to 268 M frames (512 MB) and
  died on a failed realloc.  A capture run's limit is now a budget of mixed
  frames (`seconds * rate`), and `--music`'s looping stream stops on it.

* **Do not confuse the two older artefacts.**  `../src/` + `../src/wip/`
  are the reverse-engineering reconstruction — the only allowed source of
  bodies.  `Tools/game_sim/`, `Tools/intro_sim/`, `Tools/dialog_sim/` are the
  earlier research prototype (written *from* that reconstruction): a
  cross-check for a test, never a source of logic, and never to be cited as "the
  decompilation".  Table in `SOURCES.md`.
* **The decompilation is not a source.**  `sc3analysis/decomp/sc3_decompiled.c`
  looks like C and greps like a dream, which is exactly why it gets opened: for an
  address, for "how a function branches", "just to check".  It is **out** — see
  `SOURCES.md`.  Everything it holds is available more reliably: the name → address
  table is `src/names.csv` (443 functions, 561 data symbols — **addresses without
  leading zeros**, so search `c1904`, not `^0x0C1904`; the copies under
  `sc3analysis/notes/` do not carry the data symbols at all) and the machine code
  with symbolic names is `Tools/rebuild/disasm.py` (capstone is installed; its own
  header calls it *"the view to write C from"*).  The cost of ignoring this, once:
  P6b went into the decompilation for `melee_slot_pos`, `melee_edit_side`,
  `melee_class_count` and the branch order of `melee_launch_next_ship` — and all
  three were rows of `src/names.csv`, printed by `disasm.py` as
  `mov di, word ptr [esi*4 + melee_slot_pos]`, and in `src/wip/mlaunwip.c:106-123`
  respectively.
* **`dialog_say_line` fed a text-database *id* to `text_printf`.** `text` is
  `0xF0xxxxxx` (an id `text_get` resolves through SC3STR.DAT) or a plain string;
  the line has to be drawn and timed from the *resolved* string.  With the
  database closed - or a dynamic text whose handler is not ported, which
  `dialog_dyn_text` answers with NULL - `text_get` returns NULL and the walk
  printed the id as if it were a pointer: an access fault in the middle of a
  conversation, produced by any node the port cannot resolve.  Found the moment
  the story's orbit hook started a conversation the ported test could not answer.
* **The picture-pack cache could never open pack 0.** `open_picture_pack` looks a
  pack up by its number, and the original's cache starts with every slot marked
  `id = -1`; the port's array is `static` and zeroed, so *pack 0 matched the first
  empty slot* and `read_picture_header(1)` returned 0 - for the whole life of the
  port.  Nothing noticed, because every screen ported so far asks for pack
  `0x0258` (orbit), `0x00DC` (icons) or `0x0210` (system screen): the main menu's
  background is the first picture id below 0x010000, and the first thing that
  failed.  The fix is one `pack->file != 0` test, which is exactly what the -1
  stands for.  A first-drawn screen that comes out one flat colour is this bug.
* **`main_menu_loop` needs `saveload_init_world` before it can load a game.** The
  two primitives copy nothing without a bound image, so `load_game` "succeeds" and
  reads zeroes; the driver then hung in `game_interface_loop` with an empty world.
  Every driver that can reach `load_game` must bind the save module.
* **A save file has no tags and no lengths: the order *is* the format.** The first
  attempt at `game_saveload.c` wrote the 0x50-byte block at `0x0B0004` as a
  "header" chunk, which pushed everything 0x50 bytes along; the retail
  `RESTART.DAT` starts with the GOLB bytes at offset 0, because that block is the
  netplay transfer buffer and only exists in a netplay save.  Check a chunk list
  against the real file before trusting the decompilation's `save_chunk_*` names:
  the numbers (header 0, GOLB 323, DIAG 8736, QUEU 260, SYST 792, PLAN 2056,
  RACE 145, OBJS 984, DIGS 336, COLO 4+26·0x50+4, FLEE, stamp 4) are now pinned by
  `test_saveload`, which also proves 22 390 bytes come back out of a save.
* **`handle_length` is the size of a memory-backed handle, not its cursor.** A
  path handle in `game_files.c` is a buffer, so measuring a chunk with
  `handle_length` before and after gives 0 for every chunk of a *read*; use
  `tell_handle`, which is the read/write position in both directions.
* **`game_files_open_path` could not open an absolute path.** `resolve_save_path`
  joins the name onto `.`, then the game directory, then the data directory - for
  `G:\...\X.DAT` that produces `.\G:\...` and the fallback then invents
  `game_dir\G:\...`.  An absolute name (a drive letter or a leading separator) is
  now taken as given, in both directions.
* **`struct planet`'s field names in `../src/planet.h` are wrong, and every screen
  that trusts them breaks silently.** The record is 0x2C bytes and the data says:
  +0x04 the picture id, +0x08 a pointer to the name (or NULL for "<race> Colony"),
  +0x0C the **mass**, +0x10/+0x14 the **temperature min/max**, +0x18 the surface
  seed, +0x1C/+0x1E the **position on the system screen**, +0x20 its half-size,
  +0x22/+0x24 the **position on the radar** and +0x26 the radius of the orbit
  there.  `planet.h` calls +0x0C.. `x, y, z` and +0x22 `gx, gy`; the plasma
  palette had already silently used +0x10/+0x14 as a temperature pair (which is
  right), and only the Helios screenshot check (`planets 458..468` read back as
  (79,93,14), (131,93,23), (203,93,34)…) settled it.  The system screen
  therefore defines its own view struct (`struct system_planet` in
  game_system.h) instead of reading `struct planet`.
* `system_is_navigable` is **not** `return 1`: `../src/galmap.c:100` refuses the
  three special systems 0x80, 0x81 and 0x82.  The port had a stub that returned 1
  for everything, which would have made the Quadrant button and the system
  screen's first button always live.  It lives in `game_world.c` now, with
  `current_system` (0x0B4850) itself - the variable had been bound privately by
  the fleet module, and the system screen needs it too.
* `system_view_draw_planet_labels` keeps a **label column** (`label_x`) that only
  moves left: the first non-moon sets it to `x - r - 4`, a moon may lower it, and
  each label's callout line ends three pixels up per moon that came before it.
  Read the decompiled body, not the prose: the column and the moon counter are
  what make the left side of the screen look right.

* **`sub_06171C` was never "not decompiled".** It is the C runtime's `rand`
  (`imul [eax],0x41C64E6D / +0x3039 / shr 16 / &0x7FFF`) over the image's own
  state at **0x0DBCB4** (`0x061716` returns that address), and `0x061740` is
  `srand` (`*state = seed`); `melee_rand` (0x41FD0) is only the netplay wrapper.
  The port had a 32-bit xorshift stand-in for years of sessions: everything that
  rolls dice - `colony_create`'s screen positions, the dialogue slots' picks, the
  plasma seed, the battle - drew a different sequence than the original.  If a
  "random" number cannot be compared against anything, look for the CRT instead
  of inventing a generator.
* **`planet_compute_bounds` is part of the start-up, not of a module.**
  `init_game_subsystems` (0x14890) calls it once (../src/iface.c:276); every
  driver and test that reads the planet bounds must call it after `world_init`.
  Without it `planet_get_max_z() - planet_get_min_y()` is 0, `plasma_map_build_palette`
  divides by a `range` of 1 and the 32-colour gradient collapses to one colour -
  the surface then looks like a flat field of index 192 and the plasma work seems
  to have failed for a reason that is not in the plasma code at all.
* **`orbit_object_count` (0x1E1B0) is not a count: it is a picture id.** It
  returns `object->value`, `+3` when the fleet is the player's (`fleet == 0` and
  the object is not 0x1E) and `+1` when the fleet is the one orbiting the planet -
  the icon sets keep their variants next to each other (STAR200 has 349 records).
  The port's stand-in returned 0, and `widget2_set_picture(0)` loaded pack 0
  record 0, a 640x480 picture that covered the whole planet surface with black.
  A stand-in that returns a plausible *number* where a *picture id* is expected
  is invisible until the screen is drawn.

* **The widget structs are the image's layouts, padding included.** `#pragma
  pack(1)` (the port's `SC3_PACK_PUSH`) *and* the bytes `../src` calls `pad12`/
  `pad14`: widget1 is 0x1E bytes with a **tip pointer at +0x12**, `pic` at +0x16;
  widget3 is 0x26, widget4 0x2A, widget5 0x22, widget6 0x16, the group 0x4C.  A
  screen copies a template out of `SC3.EXE` straight into these arrays, so one
  byte short shifts every record after the first — and the failure does not look
  like a layout bug: `--orbit --data` died with an access violation inside
  `widget1_draw_one`, because the *second* button's `pic` came out of the first
  record's tail and the picture load left an empty sprite.  The self test pins
  the sizes and the decoded coordinates of the orbit templates.
* **A struct that views a record of the image must be packed, and the compiler
  will not tell you.** `struct orbit_object` (the view `../src/orbview.h` takes of
  the 0x22-byte object record) sat in `game_orbit.c` *without* `#pragma pack(1)`
  for the whole life of the port: the compiler aligned `pic` to +0x04 instead of
  +0x02 and `tip` to +0x10 instead of +0x0E, so every one of the 0x44 hot
  rectangles of the orbit view loaded a *picture id assembled from the wrong
  bytes* and drew nothing, and every tip was a garbage pointer.  Nothing crashed
  (an empty sprite is skipped and the tips are only read by a tooltip that is
  itself a stand-in), the widget counts were right, and the self test passed -
  the only symptom was that the drawn orbit frame had **90 colours instead of
  110**.  Moving the two structs into `game_orbit.h` inside `SC3_PACK_PUSH`
  fixed it; the test now pins `sizeof(struct orbit_object) == 0x12`, the three
  offsets, and that a slot's `pic` is the object record's own `value`.  The rule
  is the one in `PORTING.md`: every view of a record that lives in the image
  keeps the packing, and a *pure* struct with a `char *` in it is the tell.
* **`struct widget3`'s field order is `step, min, value, max`, not
  `value, min, max, step`.** The port had the obvious order for a year of
  sessions and it looked right because every *getter* and *setter* used the field
  names; what broke was every screen that copies a template out of the image:
  the orbit view's cargo slider (`0x0B16A0`) carries `step = 0x0E` - the 14 rows
  of the cargo list the bar can show - and with the fields in the wrong order the
  port read that as the *value* and opened the list scrolled by all of its rows.
  Two independent sources agree on the real order (`../src/wset3.h`,
  `wip/guiwip2.c`) and so does the image's own code: `slider_set_max` (0x247F0)
  compares its argument with `[edx+0xE541C]`, loads `[edx+0xE5414]` as the
  minimum, `[edx+0xE5410]` as the step and `[edx+0xE5418]` as the value
  (`imul edx, eax, 0x26` off `dat_0e5400` = 0x0E5400), and `slider_set_value`
  (0x24720) compares with `[edx+0xE5418]`.  The clincher is the interface's own
  speed slider: `interface_key_handler` writes `1`, `clock_get_speed()` and
  `4000` to `0x0AEF14/+18/+1C`, which only reads as min/value/max in this order.
  The self test pins `step == 0xE`, `value == 0` after `slider_set_max`, and the
  speed slider's three fields.
* **A template out of the image holds *virtual addresses*, not host pointers.**
  The game-speed slider's group descriptor (`0x0AEEB4`) has a `title` at `+0x2A`
  that is the VA `0x0A1074`; the original dereferences it because its image *is*
  at that address.  The port copied the descriptor and `gui_group_draw` then
  dereferenced 0x0A1074 as a host pointer — an instant access violation the first
  time the clock widget was clicked.  `interface_init_world` now keeps its own
  copy of the descriptor with the title run through `world_at`.  Every other
  pointer inside the image's data needs the same treatment (`struct star_system.
  name`, `race_dialog_table`, the node/list callback tables …).
* **`ui_get_event` only returns a *posted* event whose `time` has come.** A test or
  a driver that leaves events in the queue and then calls
  `game_interface_loop` sees them before the loop's own ones: the stale 0x100
  events consumed `next_mode` and the loop ran with mode 0 the whole way.  Flush
  the UI queue (`ui_flush_events`, which `init_game_subsystems` does) before
  starting the loop - that is what took a debugging round.  And a masked caller
  only sees the queue when its mask has a bit in `0x7FF0`: the save dialogs ask
  with `0xF` (the original's "key, movement or button") and therefore read the
  *keyboard and the mouse*, not the queue - a test that "presses Enter" by
  posting an event must type into `sc3_input` instead (see `savedlg_pump` in the
  self test).
* **Nothing fills `palette_lut` by itself.** A screen is drawn with whatever the
  LUT holds: `reset_palette_lut` (black), `palette_set_defaults` (the 16-entry
  grey ramp and the two accents) and then the **palette-only records** of the
  screen's pack — for the orbit view `0x2580000` and, for a plasma surface,
  `0x2580001` through `plasma_map_build_palette` (`../src/plaspal.c`).  Without
  them a perfectly drawn screen reads as black: the HUD, the panel and the icons
  are all there, in index 0.  The driver and the `--dialog` path now present
  `palette_lut` (`palette_from_lut`) instead of the demo palette.
* `fill_rect` is `fill_rect(mode, x1, y1, x2, y2)` — and the orbit view's panel
  call had its coordinates shifted by one parameter, which filled a vertical
  stripe instead of the bottom panel (0,0xF0)-(0x255,0x1E0).  Read the call in
  `../src` next to it before "fixing" a rectangle.
* `widget1_hit_test` indexes `gui_groups[gui_depth - 1]`: every other hit test
  guards that with `if (gui_depth != 0)` (the original does too), and without it
  the first mouse move of a screen outside a group reads before the array.
* `sc3_selftest_find_pic` joined `".."` with `".."` on the first step, so the one
  directory level it never looked at was the first parent — the tests ran with
  *no picture packs at all* and every picture test silently skipped.  If a
  picture check "passes" in 0 ms, look at what it found.

* `wcc386`'s `char` is **unsigned**: build with `/J` (`-funsigned-char`). The
  static assertion in `sc3_types.h` fails the build without it.
* The original says `if (n < 0 && n >= fleet_max)` in `fleet_get` — a `&&` that
  never fires, so an out-of-range index reads past the array. The port uses `||`
  and documents it.
* `fleets_init_scenario` reads a colony through `struct fleet_colony`, whose
  `side` is at **+9** — in `struct colony` that offset is the **race**, so the
  three ships at a colony carry the race. Keep the offset semantics.
* Dig-site guards only appear once `digsite_find_by_planet` is real: the fleet
  scenario grows from 73 fleets / 231 ships to **101 / 259**.
* `res_dispatch` is not a table: it fans out to 53 tiny functions (a crew and a
  cost per ship class) that live at the end of each melee module.
* The text cache is 0xC00 bytes with 32 slots; writing past 32 slots corrupts
  neighbouring statics (it looked like a memory leak in `mem_live_blocks`).
* `read_picture_header` overwrites only the palette range a record names; a record
  without its own palette therefore needs the previously loaded one.
* `text_context_write` and `text_wrap_height` cut a word by writing a NUL **into
  the string** (there and back), so the buffer must be writable — a test that
  passes a string literal crashes with an access violation, which is exactly how
  this was found.
* A context paints its own panel on `push_text_context`: interior in the region
  colour (15 at start), border in 0. If the text colour equals that region colour
  the text is invisible — the game pairs the band with `font 1, fg 0xF, bg 0`
  (`orbvbld.c`) or the dialog's `0xFE`/`0xFF` on a black background.
* `text_context_write` returns **cells**, not characters: a word that does not fit
  also counts the cells it leaves unused on the previous line.
* `text_printf`'s `%-Ns` leaves its index at `-2`, so the next character of the
  format is stored two bytes *before* its 80-byte buffer; `text_context_write`'s
  `buf[128]` is filled with `strcpy`+`strcat` without a bound. Both overflow in
  the original; the port keeps the output and clamps at the buffer.
* The region records are 0x20 bytes with *unaligned* int fields at +2/+6/+0x0A/
  +0x0E (types 3/6 add a short at +0x12 and three ints); only types 1 and 2 are
  reachable from the text layer, the others belong to the UI list at `0x07B040`.
* The dialogue flag bytes in the retail image are **1**, not 0: every line starts
  "selected" and nothing is "asked". Copy them out of the image (zeroing them
  mutes the entire dialogue); the self test pins that.
* The dialogue tables carry **code pointers**: `race_dialog_table[i].topic/run/
  voice`, the node/list callback tables (`0x0D2F70`, `0x0D7D8C`) and the 667
  dynamic handlers at `0x0CA9E8`. Keep the indexes, bind NULL, count the calls -
  never copy the pointers.
* `dialog_flags_choices` is 3805 bytes (`0x0EDD`, the save chunk's size) while the
  choice table has 4238 records: the original can index past the flags. The port
  bounds it and `choice_flags_ptr` returns NULL there.
* **The node and list callback tables start with their count in element 0.**  The index a
  dialogue record carries counts from that base, so the first real *pointer* is element 1.
  Scanning from the first pointer shifts every dispatch by one: the port still answers
  (a neighbour gets called, the "unported" counter stays 0) which is exactly why it went
  unnoticed for a round - a behavioural test now pins it (the node record naming callback 139
  must run slot 17's `sub_05DFE0`, which sets object 0x58 flag 0x40).  With the base fixed,
  races 16, 28 and the rest need **no** unported callback at all.
* The dialogue's **"end" transitions are one shared sentinel**: every "the conversation ends
  here" entry of the dynamic table is `dialog_end` (`0x57E50`, entry 11, 12, 389 and 618),
  which the port already had - it only had to be *bound* at **every** index that holds its
  address (a function can sit at several indexes; binding the first one left the rest
  "unported").  With that, races 0 and 1 need no unported callback at all.
* What is left for the long conversations (race 16: 141 lines, race 28: 80) are two
  callbacks of **slot 18** (`0x5D190`, `0x5D250`) and the **computed texts** of `0xCA9C0`
  (5 nodes and 76 answers), which the walk shows as "<computed text>".
* `init_picture_cache` must run **once**: it writes `sprite_init()` over all 128
  slots without freeing what they held, so a second call orphans the cached
  sprites (that is what looked like a leak of one 137 600-byte surface in the
  answer-list test).  `get_cached_picture` guards it with `if (!picture_cache_owner)`;
  a test that wants a clean cache calls `picture_cache_flush()` instead.
* `sc3_path_join`/`sc3_path_dirname` return a *length*; two `sc3_selftest_find_*`
  calls into one buffer turn a directory into a file name (both `--screen` and
  the new `--dialog` dispatch had that; each search now has its own buffer).
* `orbit_planet` is the **image's** variable (`0x0B3C6C`): `game_colony.c` binds it as
  a pointer and the colony and fleet modules read it through `orbit_planet_ptr()`.  A
  screen that declares its own `short orbit_planet` gets a second copy, and a
  `*orbit_planet` cast of that copy is an access violation (this cost a debugging
  round).  The orbit view therefore `#define`s `orbit_planet` to `*orbit_planet_ptr()`.
* Drawing the orbit screen needs the **picture packs of the CD** (`--data`): with
  drawing on and no data, `widget1_draw_one` crashes on the empty sprites the failed
  loads leave behind.  The headless test builds the widgets with drawing off, and the
  driver turns drawing off when `--data` is missing.
* An `sc3_input` must be **zeroed** before the frame loop: its key queue is head/
  tail indices, and a garbage struct makes `sc3_input_pop_key` never terminate (this
  hung `--orbit` until the missing `memset` was found).

### The start-up chain (P9/W1)

* **The menu's own shutdown frees the scenario.**  `../src/mmenu.c:207` runs
  `shutdown_game_subsystems()` when the game's loop returns, so *after* a
  `--play --menu-choice 1` run the 26 colonies are gone - the driver reports the
  count the session started with (`interface_loop_colonies`, captured in
  `game_interface_loop`), not `colony_count`.  The port's
  `shutdown_game_subsystems` used to *count* `colonies_free`/`fleets_shutdown`
  as stand-ins; with the chain running init -> save -> shutdown -> init, that
  would have built a second colony list and a second fleet array over the first.
  Both are real calls now, and `test_mainmenu` pins the new state (26 at the
  start, 0 after), which is the original's own behaviour.
* **The image's asset base is a *prefix*, not a directory.**  `init_game_paths`
  calls `set_ini_base(dat_0a0060)`, and 0x0A0060 holds the string **"STAR"**, so
  the original's `sprintf("%s%03d.%s", base, n, ext)` produces the CD's own
  names (`STAR210.PIC`) and `game_paths[]` only hold LEGEND.INI's directories.
  The port used to try two spellings because it never had this layer; now
  `build_asset_path` is the original's, and the two spellings stay as the *last*
  fallbacks (a data set that names its files `210.PIC` still loads).
* **`ini_get_fallback` answers the field's value, not 0.**  `CHECK_EQ(...)` on
  "index 0 means the key exists" is a different call; a test that compares the
  return with `0` for a field's value fails on a shipped INI (`CONFIG`'s volumes
  are 127).  The reader returns `atoi` of the field (../src/ini.c).
* **`--allow-startup-save` writes into `--game-dir`.**  The chain's
  `save_game("RESTART.DAT")` resolves through the save directory, which is the
  game directory, so the flag **overwrites the retail `RESTART.DAT`** - the file
  the oracle compares against (W1 did exactly that once and had to restore it from
  `build/scratch/oracle_dos/run/`, sha256 `C1842734…`).  Stage a copy for the
  test: `SC3.EXE`, `SC3STR.DAT`, `LEGEND.INI`, `STAR000.PIC`.
* **A windowed `--menu-choice 1` waits for the player, by design.**  New Game's
  prologue schedules conversations and a conversation waits for a key; the
  scripted chooser and pump are installed only for the null backend
  (`dialog_set_chooser`/`dialog_pump_headless` in `main.c`).  A windowed run of
  the gate's New Game command therefore sits in a dialogue until someone presses
  Enter - that is not a hang, and a headless run is the way to script it.
* **The splash needs pack 0.**  `init_game_paths` calls `read_picture_header(1)`
  and exits when it cannot - which is why the port's picture-pack cache had to
  learn that a slot with `file == 0` is empty (STATUS's older trap, P3).  A
  staged data directory needs `STAR000.PIC` or the chain stops at "Unable to
  find the game's pictures".

### The dialogue slots (W5)

* **A ported body can serve several original addresses.**  Six of `../src/dlg14.c`'s
  handlers are the same two-line function compiled six times
  (`sub_05ebb0`..`sub_05ec50`), and the port binds one `slot14_subB0` to all six
  in its `slot_callback` table.  A name-based audit therefore counts five of
  them as missing while they are ported - which is why `py tools/audit.py` now
  reads the port's slot tables and matches by **address** first
  (`port_slot_addresses`), and only then by name.  That one change took the
  dialogue backlog from 97 bodies to 27, and the whole backlog from 98 to 39.
* **Slot 11's hint pairs are not slot callbacks.**  `../src/dlg11.c`'s
  `sub_05ad10`, `sub_05b160`, … are `unsigned short …(void)` bodies that *return a
  node*; the slot's topic walks sixteen `(predicate, node)` pairs and the port
  models them as `hint_table[]` in `game_dialog_slots.c` (`hint01_pred` /
  `hint01_node`).  Registering them in a `slot_callback` table is wrong twice
  over: no table of the image holds them (22 `UNBOUND` lines on stderr, and
  `test_dialog_slots` fails on `dialog_slots_unbound_count()`), and the walk then
  hits a callback the port treats as unported (`hook_dialog_slots` = 1).  What
  *is* right is the marker each generated body carries above it
  (`/* sub_05ad10 */`), and `audit.py` now reads those too
  (`port_marked_addresses`) - another 27 names classified, the dialogue backlog
  down to **2 bodies**.
* **The generated hint bodies came with the snapshot, not after it.**  A
  `Copy-Item` restore **keeps the source's mtime**, so a restored `.c` that is
  older than its `.obj` makes MSBuild skip the recompile and the test binary
  keeps running the *old* code: this session read "2693 checks, 2 failures" twice
  for a tree that was green.  After any restore, touch the file
  (`(Get-Item f).LastWriteTime = Get-Date`) or trust only a full
  `build_win32.bat test`.
* **Two naming spellings are in the tree.**  `sub_05fb80` is `slot26_subb80` in
  one place and `slot26_sub80` in another (the last three hex digits vs the last
  two), so the name rule tries both before giving up.

### The sound (P2)

* **`open_asset_file` reads a file whole; the sound bank is 276 MB.**  The bank
  is opened as a *stream* (`open_asset_file_stream`) and only its directory
  (u16 + 3879×4 bytes) stays in memory.  One record is read when it is wanted -
  and one *voice* record is decoded whole (at most 617 388 samples, 28 s), which
  is why the voice path does not need the original's incremental decoder.
* **The bank's record numbering is one off from `voice_extract.py`.**  The game
  reads `count * 4` bytes from offset 2, so `voice_dir_lookup(id)` is the
  (id+1)-th offset in the file - `Tools/sc3_formats/voice_map.py` says the same
  ("record file = id + 1").  A record's first word is *both* the format
  (0 = PCM, 32 = ADPCM) and the ADPCM frame length.
* **Only 150 of the records are PCM, and six of the seven effects the game plays
  are 16-bit.**  The mixer therefore has to handle 8-bit unsigned *and* 16-bit
  signed; `sfx_duration_ms(0xF11)` is 1 280 ms (56 450 bytes of 16-bit at
  22 050 Hz), not 2 560.
* **`play_sfx(n, 0, …)` means "for ever"**, not "once": `game_system.c` plays
  0xF13 that way and stops it with `sfx_stop(0xF13)`.  Loop count 1 is once.
* **The ADPCM catch-up's `t1` is per frame.**  `t0 = 0; t1 = 0;` sit before the
  frame's sample loop in the original; carrying the previous frame's value over
  changes 14 samples of record 929, 486 of record 1 and 87 of 3698 - silently,
  and only the reference (`sc3devoc.py`) shows it.
* **The step table is not ours.**  It is 256 bytes of `SC3.EXE` at `0xDD8A8`
  (16 rows of 16 signed bytes, row *r* = ±(r+1)·{1..8}, the last row clamped at
  ±127), bound from the image; `sc3devoc.py`'s `TAB` is the check on it.
* **`fmt ` sits at +12 of a RIFF header, not +20.**  The port checked +20 first
  (which is the audio-format field) and every `AIL_set_sample_file` silently
  failed - the sound loaded, started, and never played.
* **The music is the driver's own render (option B).**  GM.XMI's 32 XMIDI
  sequences load into the music bank and a track takes a slot and reaches state
  3; the audible half is `music_stream_*`, which streams the driver's offline
  render (`Tools/opl3/driver_render.py` -> `seq_NN_driver.wav`) through the
  mixer and loops it the way the sequence's loop count 0 did.  The renders are
  **not shipped** - they are generated once:
  `git clone --depth 1 https://github.com/nukeykt/Nuked-OPL3 refs/Nuked-OPL3`,
  then `cl /O2 /LD /Fe:sc3opl.dll sc3opl.c ..\..\refs\Nuked-OPL3\opl3.c
  /I..\..\refs\Nuked-OPL3` in `Tools\opl3` (with `vcvarsall.bat x64`), then
  `py Tools\opl3\render_all.py` (~10 s a track, 32 tracks, ~500 MB into
  `sc3_assets\music\opl\driver\`).  Without the files the game is silent, not
  broken (`AUDIO-SOURCES.md`, "The music"); with them the `--audio --music N`
  capture reports `peak 846, rms 145` for track 4.  The runtime OPL3 core is
  still option A in `ROADMAP.md`.
* **A voice line plays out.**  The source runs dry two buffers before the end;
  the original stops the sample there and cuts ~0.4 s off every line.  The port
  pumps the mixer until the queued buffers are done (AUDIO-SOURCES.md,
  deviation 6), so `--audio --voice 929` pushes all 39 424 samples.

### The sound's teardown (W3)

* **`voice_dir` aliases the bank's directory.**  `audio_start` sets
  `voice_dir = audio_bank_state.dir`, and the original mallocs its own copy in
  `init_audio` - so a ported `shutdown_sound` that `free`s it and a `bank_close`
  that frees the same block is a double free, which shows up as
  `0xC0000374` (heap corruption) at the *end* of a test run, not at the call.
  `shutdown_sound` now only clears the pointer and says why.
* **The original's teardown order matters.**  `shutdown_audio` is
  `music_stop(-2)`, `sfx_stop(-2)`, `shutdown_music`, `shutdown_sound` - the
  stops come first.  Calling them after `ail_reset()` stops handles the AIL
  surface has already released, which is the same heap corruption by another
  route.
* **A ported body that duplicates the port's own teardown must be wired, not
  copied beside it.**  `audio_shutdown` used to close the banks itself; now it
  calls the two halves and only closes what the original does not have (the
  mixer and the device).

### The movies (P3)

* **The frame decoder is one 32-bit counter and one register.**  `q_frame_decode`
  keeps the whole position of the frame in `ctr` (bits 0..15 flat cell index,
  16..23 rows left, 24..31 `w-1-col`) and leaves a *source address* in `esi`
  between commands - the mask commands read their patterns from it.  Port it
  from the Python, never from the disassembly: the 11 sites with their two
  handlers each are readable only after `q_decode.py` named them.
* **`op 9` is the base frame, and it is never shown.**  The first video chunk of
  every file is decoded (into the surface) and the chunk read *continues*; the
  frames shown are the ones after it, deltas over it.  A player that shows chunk
  zero shows a half-transparent sketch (50.8 % of it is index 0).
* **The pattern chunk accumulates.**  The game reads every `op 5` into the same
  512-byte buffer, so a frame uses the pattern set current at its place in the
  stream - not the one of the first chunk.
* **The masks are two tables, not one.**  `0xDCE5C` takes pattern bits 7..4 (the
  cell's rows 0 and 2), `0xDCA5C` takes bits 3..0 (rows 1 and 3); byte 0 of each
  dword is the *left* pixel.  Building them with the same bit offset gives flat
  cells - a frame of two colours where the original has a pattern, with every
  statistic (cells, consumed bytes) still matching, which is how it was found.
* **A pace loop needs a guard.**  `q_movie_sync_frame`'s "sleep until the frame
  is due" spins for ever on a backend whose `sleep` does not move the clock (the
  null one), and a headless `--movie` then hangs instead of failing.
* **The `.Q` files are in a `Q` subdirectory.**  LEGEND.INI's `QDATA=D:\Q\`; the
  asset layer now also looks for a kind-4 asset in `<dir>/Q/`.
* **The dialogue's clips are a switch.**  `dialog_clip_enabled` stays 0 (a
  headless walk must not decode a movie per line); `--play` turns it on.

### The battle (P4 + P5)

* **A frame's `x`, `y` are a screen position, not an offset inside the surface.**
  The original's sprite frames are whole-screen stamps, so `sprite_blit_into`
  (0x63FA0) took `f->x`/`f->y` as the source offset and `d->x`/`d->y` as the
  destination one.  A ported frame is a tight `w*h` surface placed at `x,y`, so
  those offsets went negative (`sw - sx1` = 74-283) and the blit became a no-op -
  silently, because the port had no caller of the body ("missed by Ghidra, not
  called").  The port now blits from 0,0 to `d->x + f->x`, `d->y + f->y`, which is
  what `draw_sprite` already did with `draw_x`/`draw_y`; `sprite_draw_picture_into`
  (0x64000) is ported on top of it and `test_sprite` checks that the picture lands
  at its own placement (283,196 for `STAR006.PIC` record 0).

* **The image's ship templates are at 0x0C1218, not the code.**  `melee_ship_defs`
  is an array of 27 pointers to 0x5A-byte `struct mship` records (speed, crew,
  energy, the five function addresses, the five sprite sets, the sounds) and
  `melee_class_info` at 0x0C16A4 is the 27-entry catalogue (picture, icon, the two
  HUD pictures, cost).  The port reads both out of the image at start-up; a
  class's five routines are translated through `melee_class_ops` (hand-written,
  one row per class, with the address each row stands for - the self test
  compares all 27 rows with the image, so a mis-wiring cannot pass).
* **The weapons module is 97 files of `../src` and 286 functions.**  Its bodies
  are plain C over the battle's object model, so `build/scratch/genweapons.py`
  translates them mechanically into `game_melee_w_*.c` (one file per 4 KB of
  original address, in address order): the types are renamed (`struct mobj` ->
  `struct melee_obj`, `struct mship` -> `struct melee_ship`, `struct ai` ->
  `struct melee_ai`, `struct kbits` -> `struct melee_kbits`, the fields `f4b`/
  `f4c`/`pad21` -> `cls`/`set`/`f21`), every global becomes a macro over the
  image's own bytes (`game_melee_w_globals.h`), and nothing else is touched.
  Those files carry a documented `#pragma warning(disable: ...)` for the
  warnings the original's compiler never raised (a whole number stored into a
  byte, a signed compared with an unsigned) - the *only* place in the port where
  warnings are silenced.
* **A sprite set is not a sprite.**  `dat_0c1994`'s 93 sets each hold `count`
  sprites of `frames` frames; `frames == 0x40` means "one picture per facing"
  and the object's `facing` picks the picture (`(facing + 0x42) / 4`).  A
  *frame* is its own picture: the surface's `x`/`y` are where the game puts it on
  the screen (`set_sprite_xy` overwrites them), **not** an offset into the
  pixels.  Reading a frame's pixels at `frame->y * stride + frame->x` walks out
  of the picture, and the garbage that comes back is what made two runs of the
  same battle draw different frames with identical object state.
* **A battle draws while it runs.**  `melee_spawn_ship` calls
  `melee_redraw_scene`, so a headless battle needs the video, the palette and the
  picture cache up *before* it starts - otherwise the first launch segfaults
  inside the renderer (the self test now initialises them where it opens the
  data).
* **The frame is three passes, in this order.**  `melee_entity_update` (the
  object's own `update`), `melee_collision_pass` (each object against the rest),
  `melee_update_world` (the same plus the commit pass and the removal of the
  dead), then the input of the ships (`ship_ai_scan_targets` for a computer
  player, the device function for a human one - P6).  `melee_abort` is the way
  out of all of them, and `ship_death_sequence` sets it when the fleet runs out.
* **Netplay is not ported.**  `link_active` (0x0C2876) is 0, so the four
  `net_*` calls of the battle are never reached; they exist so a ported body
  reads as it does in `../src`.

### The wrapper (P6, done)

* **The game's own loop is in place.**  `game_melee_loop.c` is `mloop.c`'s
  `game_main_loop` (the settings, then round after round: a paused round
  respawns the ships, an active one launches the ship of a side that has none,
  `game_frame_update` runs the battle) over `mframe.c`'s `melee_frame_step` (the
  bars when a queue changed, the scene, the pacing, the presentation) and
  `mhotkey.c`'s keys.  `--melee --loop --fleet 2 --seed 1234` runs it: 2816
  frames usually - the wrapper is **not** repeatable yet (see the
  non-determinism trap below); the P5 `--autoplay` driver is the stable one.  The port installs its own
  presentation through `melee_set_present(fn)` - the original presents from
  inside the frame, and a library has no platform handle.
* **The frame timing is a flag of the image, and a *headless* run must set it.**
  `dat_0c1206` ("no frame timing") makes `melee_frame_step` skip the wait for the
  next 40 ms slot; `game_main_loop`'s settings block resets it to 0 (the original
  reads it from LEGEND.INI, which the port has not got), so the driver sets it
  *after* the settings - the port's loop now leaves the flag alone for exactly
  that reason.  Without it a `--loop` run paces itself at 25 fps and looks like a
  hang.
* **The 3D view is not ported.**  `dat_0c197c` (the isometric view) makes the
  original call `melee_camera_iso_update` and skip the flat renderer; the port
  forces the flag to 0 in `melee_frame_step`/`game_main_loop` and always draws the
  flat scene.  `melee_grid_init`/`melee_grid_clear`/`melee_view_reset` are stubs
  for the same reason.  (A run that let the flag through got stuck in the 3D
  branch - the first thing to check if a battle "hangs with no picture".)
* **The menu bar is in.**  `game_melee_menubar.c` is
  `../src/menubar.c` + `wip/menubarwip.c` + `mchoice.c` + `meleemnu.c` +
  `mmenubar.c`: the twelve buttons of HyperMelee's right column, the tooltips by
  a player's category, the two submenus, the whole-bar redraw and the device
  functions (`player1_button_state`/`player2_button_state` of `../src/keybtn.c`,
  the mouse of the `inputwip.c` draft, and a joystick stand-in - its
  `inp(0x201)` is not the core's, as with `joy_buttons`).  `hyper_melee_screen`
  (`game_melee_hm.c`) is the caller now.
  `../src/names.csv` calls 0x2FD00/0x2FD18 "not code" - wcc386 put the original's
  initialised local arrays in the code segment - and `sc3_data_at` reaches only
  object 2, so `melee_menubar_bind` reads them with `sc3_data_code_at` (read
  only).  A `MELEE_AT(0x2FD00)` would point *before* the data blob.
* **`melee_player_labels_setup` overwrites two tooltips, on purpose.**  The
  draft (and the verified original) writes "Player1 Selection"/"Player2
  Selection" into buttons 0 and 5 and *then* calls `melee_player_labels_setup`,
  which writes the category's label ("Human Player" …) over both: on hover a
  player sees the category, not the selection.  "Fixing" the order changes the
  screen; the self test pins the quirk.
* **The two `player_input` records of the port are now one.**  The image keeps a
  single `player_input[2]` at 0x0C2824; the port had the menu's host array and
  the melee's `melee_player_inputs` as two copies, so the bar's
  `player_input[0].button_state = player1_button_state` reached nothing.
  `game_melee_battle.h` now aliases `melee_player_inputs` to `player_input`
  (one array, `game_menubar.c` defines it) and `menubar_init_world` starts
  player 1 on the keyboard, as the image's own initial data does (0x41D60).
* **The fleet editor is in.**  `game_melee_fleetset.c` is
  `../src/fcatrows.c` + `fcathov.c` (the seven rows and the highlighted one),
  `mfleet2.c`/`3.c`/`4.c` (the scores, a ship joining, the whole screen),
  `mfltio.c`/`mfltdlg.c` (the fleet file: the 0x20-byte name, then 27 class
  counts; the two dialogs; `melee_fleets_load_both`) and the four drafts
  `wip/mfscrwip.c`, `wip/mfltwip.c`, `wip/mfnavwip.c`, `wip/mfsetwip.c` - all
  four `equiv.py`-verified.  `hyper_melee_screen` (`game_melee_hm.c`) presses its
  Done now.  The editor's Done leaves `ui_button_count`
  **five below N** (the draft's own arithmetic), and its two score bars sit at
  N+1/N+2 *outside* the count - the "next free" idiom again.
* **"FLEET" (0x0C1968) is a file name prefix, not a directory.**  `set_save_dir
  (fleet_dir_name)` then `save_file_name(0)` builds **"FLEET000.SAV"** next to
  the game, and `fleet_dir_has_files` walks the *game's* directory for
  "FLEET*.SAV" - the original's `"\\%s*.SAV"` joined onto the game path.
  A port that treats it as a directory finds nothing.
* **`ui_button_count` needs room for 26 entries.**  The fleet editor puts 12
  more after HyperMelee's 12 (7 rows, 2 arrows, Save/Load/Reset/Done) and two
  score bars after those; `SC3_UI_WIDGET_MAX` is 32 (it was 16, which the
  screen would have written past).  The arrows' scrolling loop is timed by
  `get_ticks` - a headless run stops it with a key (Esc answers 0x1B at once).
* **The HyperMelee screen is in** (`game_melee_hm.c`), and it is the menu's first
  entry now (`game_menubar.c` calls it, the stand-in is gone): Esc/Quit leaves,
  4/9 opens the fleet editor, F runs `game_main_loop` and R the restart box; a
  choice is written into `player_input` and `dat_0c15f4..f8` (the LEGEND.INI line
  it would also write is a stand-in: `ini_set`/`ini_delete`).  Pressing an item
  that is already chosen opens its device dialog (`game_melee_dev.c`), which
  draws over the menu and returns with the bar as it found it.
* **The device setup is in** (`game_melee_dev.c`): `wip/mdevswip.c`'s
  `melee_device_setup_dialogs` (`equiv.py`: 60 runs) and the piece it draws with
  - `../src/setupdrw.c`, `radio.c`, `joycal.c`, `modemnum.c` and the drafts
  `wip/setupwip.c`/`wip/mmodmwip.c` (each verified at 80 runs).  Two port-specific
  pieces: the BIOS joystick probe (int 15h, AH=84h) and the stick readout
  (0x41A60) answer "no stick" - the core never touches a port - so a joystick
  player sees "No Joystick Detected" (the calibration code below it is ported and
  unreachable); and the original's `itoa` is `dev_itoa`, a sprintf.  The dialog
  writes the image's own `player_keys` (0x0C2830) in place - the same array the
  battle's device functions read - and the keyboard dialog binds the scan code
  that arrives while it runs (`key_last_scan`), so its self test injects one
  through the frame pump.
* **The game-over screen and the credits are in (P7).**  `game_gameover.c` is
  `../src/gameover.c`: the 22 texts at 0xDBC24 ("Something went wrong..." as the
  fallback), picture 1, a text context at 0x50,0x78-0x230,0x140, a wait for any
  key (`poll_event` answers 1 with no pump) and `interface_stop`.  `game_credits.c`
  is `../src/wip/halfswip.c`'s `sub_013ff0` and `../src/halfspr.c`'s
  `sub_013df0`/`sub_013f60` with 0x13FB0 `palette_set_black`: the 0x110-entry
  table at 0x0AE82C stores one 4-byte field per entry - a text's image address
  for kinds 4/5, a picture id (0x3200000|record) for kinds 0-3 - and the four
  corners are at 0x0AE80C.  `fade_out_palette` is game_video.c's port of
  `../src/gfx.c:135`, and the palette filter hook (`set_palette_filter_hook`) is
  the original's (the credits clear it).
* **LEGEND.INI is in (P7).**  `game_ini.c` is `../src/ini.c` - the parser, the
  reader (`ini_get_fallback`, the command line searched before the file) and the
  writer (`ini_set`/`ini_delete`/`ini_save`), with the file layer over
  game_files' path handles.  Its state lives in host memory, not in the image's
  globals (0x0DC0B4..0x115018): nothing else reads them, and host state survives
  an `sc3_data` a test closes.  The separator strings are the image's bytes as
  literals, the path buffer is SC3_PATH_MAX (the original's 32-byte overflow is
  not reproduced), and `strupr` is a local loop.  The loader reads the game
  directory's LEGEND.INI; the original exits when the file is missing (its
  INSTALL path) - the port reads an empty INI instead, and only feeds the file
  when it is there.  The INI's PICDATA/VOCDATA/QDATA/SAVEDATA are not applied to
  the asset layer (the port's `--data` is the data directory) and the melee
  menu's save now writes the INI into the game directory (the original's
  install directory) instead of the image's "C:\SC3\".
* **A headless fight through the screen must switch the pacing off.**
  `game_main_loop`'s settings block sets `dat_0c1206 = 0` (the original's 25 fps),
  so a test or a driver that presses Fight has to set it to 1 *after* the
  settings - otherwise a battle of four thousand frames takes minutes.  The same
  trap the P6 loop had (its `--loop` driver sets the flag after `game_main_loop`'s
  prologue, which the screen runs through).
* **The ship-select screen is in** (`game_melee_fleet.c`): the loop calls it
  after a round (slot 30: the computer chooses, pictures 0x30 / 0x2E/0x2F until
  a key - with no pump `poll_event` answers "a key can come", so a headless run
  does not wait) and `melee_launch_next_ship` calls it for every launch, as
  `../src/wip/mlaunwip.c` does - a computer's launch picks a random slot and the
  screen takes it, which draws the whole fleet screen (and, while both devices
  are -1, calls `melee_starfield_init`, which reseeds the generator with 2).
  That makes a battle's random sequence the original's - and it changed every
  melee number of P5 (`--autoplay` 647 -> 2119 frames, `--loop` 4865 -> 2816),
  so do not "fix" a battle back to the old numbers.
* **`melee_launch_next_ship` ORed the side into the wrong field.**  The draft
  `../src/wip/mlaunwip.c` says `ship->flags |= side`, and its own struct view
  calls +0x29 "flags" - but the image's instruction (0x452E9) is
  `or edi, [ebp + 0x29]`: the side goes into the ship record's `side`, which
  `melee_spawn_ship` takes the object's own side from.  The port wrote +0x17, so
  **both ships were flagged side 0**: friendly to each other, a round could not
  end on damage (a 3000-frame AI battle "still running"), and the ship-select
  screen never saw an "Opponent".  The self test pins the record's side and the
  object's.
* **A battle driver must start from the devices the loop starts from.**  A round
  of the original's loop always begins with both `melee_device` entries at -1
  (`game_frame_update` and `melee_end` clear them), and the screen reseeds the
  generator only while both are -1; a second battle of the same seed that
  inherited one side's device took a different sequence.  `game_melee_battle_start`
  now clears them, and two runs of a seed fly the same ships again.  (It does
  not make a `--loop` run repeatable - the wrapper's own non-determinism is the
  trap above.)
* **The `--loop` wrapper is now repeatable - the old "not repeatable" bug is
  found and closed (P7).**  It was never the seed and never the clock: the trace
  of the oracle (`portable_docs/ORACLE.md`) walked the difference down to
  `melee_ray_hit_test`, which clamps a ray's start only *below* zero and then
  reads `*sp->pixels + px + py * sp->w` past the sprite's last row or column.  In
  DOS those bytes are part of the sprite's own memory block and never change, so
  the original repeats; on a host they are the next heap allocation, which made
  one run in seven take a different branch (an extra ion trail, then a different
  battle).  The port clamps both ends (PORTING.md item 5, documented at the
  code), `--melee --loop --fleet 2 --seed 1234` is **9810 frames on the reference
data directory today** (`1455` on a five-file staging - the wrapper paces itself on
the platform clock, so the count is the machine's; the *pinned* number is
`--autoplay`'s 2119, and a *trace* comparison is what ORACLE.md does
  identical**, and the self test pins the clamp (two checks that fail without
  it).  `--autoplay` (2119) and `--play` did not change.  The same hunt also
  found `ship_ai_scan_targets` handing the class AI an uninitialised `f4` for a
  slot whose mode is never set - the image does the same, and the port now sets
  it explicitly for the same reason.
* **The DOS side of the oracle is instrumented *inside* the image, not through
  `build.py`.**  `build.py` substitutes byte-identical modules at their image
  addresses, so a function that grows breaks the layout (`CHMMR3.OBJ: 4aff0 is
  not a function start`).  The harness is therefore compiled on its own and
  placed in the image - and that has three traps of its own: Watcom's OMF
  public offset can be a byte or two before the real code (align to the `push`
  prologue), the loader re-applies the LE's fixups to whatever sits there (move
  the region's fixup records to a dead pad), and the code object is read-only
  while the harness keeps its state in it (set the object table's writable
  bit).  `AUTOTYPE` does not fire from `[autoexec]` in this DOSBox-X, which is
  why the scenario is compiled in rather than typed.  The state of that work,
  with the evidence, is `ORACLE.md`.
* **A restored file keeps its old mtime, and the build silently skips it.**
  Undoing an experiment with `Move-Item x.c.bak x.c` (or any copy that preserves
  timestamps) leaves the object file newer than the source, so MSBuild does not
  recompile - a fix "does not work" while the binary still holds the old code,
  and a test that just failed suddenly passes.  Touch the file, or rebuild from
  clean, and suspect the build before the test whenever the two disagree.
* **A test that passes with and without the fix is not a test.**  The first
  version of the ray check placed its solid pixel where the *unclamped* walk also
  reached it (the scan wraps into the next row of the buffer), so it proved
  nothing; the version that stays was checked both ways - it fails when the clamp
  is removed.
* **The `--loop` wrapper's randomness has a second, legitimate source.**  The
  original reseeds the generator from the clock at the start of a battle
  (`mloop.c`'s `srand(get_ticks())`, `game_main_loop`), so a battle is never the
  same twice *by design* - what was wrong was only the sprite read above.  With
  the null backend the clock is deterministic (40 ms a poll), so `--backend null`
  pins the seed as well; a window run legitimately differs between runs, exactly
  as the DOS game did.
* **`ui_button_count` is also the index of the next free entry.**  The melee's
  ship-select screen keeps its one button at `ui_button_bar[ui_button_count]`
  *without counting it* (the original's drawers have no count check at all;
  `wip/mdevswip.c` shows the other spelling, `ui_widget_draw(ui_button_count++,
  ...)`).  The port's drawers therefore bound an index with `>`, not `>=`, or the
  button would be silently invisible to the screen's own `ui_widget_run_button`.
* **The joystick, LEGEND.INI and the remote player are stand-ins**: `joy_buttons`
  returns 0, the settings take `mloop.c`'s defaults, and a battle with a remote
  device (`player_input[].kind == 4`) refuses to start with a message instead of
  waiting for a link.

### The help screens (P7)

* **The eight lists sit end to end, so a wrong page count reads the next help.**
  `0x0AF13C`'s 0x37 pages end two bytes before `0x0AF5F8` starts (`0xAF13C +
  0x37·0x16 = 0xAF5F6`), and every other pair is the same: 0x0AF0B8/0x0AF0E4/
  0x0AF110/0x0AF13C/0x0AF5F8/0x0AF910/0x0AFCF0/0x0AFF84 with 2/2/2/0x37/0x24/
  0x2D/0x1E/2 pages.  The counts are `show_help_screen`'s own: its jump table
  (`jmp dword ptr cs:[eax*4 + ui_play_help_pages+0xf8]`, `al = which - 1`) has a
  case per help and each case moves its count into `edx`.  A count invented
  rather than read plays another screen's pages, and nothing crashes.
* **A page's `title`/`text` is an *image address*, not a pointer.**  The record
  holds `char *` because in the original the image is at that address; the port
  converts with `sc3_data_at` (`uihelp_str`).  `text_wrap_height` writes a NUL
  into the string and puts it back, so the text must be writable - the loaded
  image is, a literal is not (the crash points into the caller).
* **`show_help_screen` leaves the clock *paused* for 6, 7 and 8.**  The
  original's last `if` resumes it only for the other modes (the menu's and
  HyperMelee's helps are opened where time is already standing still), so a test
  or a driver that opens those three must `clock_resume()` itself or every
  later `clock_advance` in the process stays frozen.
* **Esc leaves at a page boundary; any other key advances.**  The loop ends on
  `poll_key() == 0x1B` *after* each page, and a key that ends a page's wait is
  put back by `poll_key`, so pressing Esc anywhere drops out at the next page.
  A *driver's* pump therefore has to press Esc on **every** call, not once:
  each `ui_wait_key_or_timeout` starts with `key_flush`, so a single press is
  gone by the second wait and `while (!poll_event())` spins for ever (that is
  how `--help-screen` hung before the pump re-pressed it).
* `sub_016b90(-1)` (a black page with the 0xD20000 palette) is never used by the
  eight lists - every kind-1 page carries `0xD20000 | record` (pack 0xD2 =
  `STAR210.PIC`) - and the arrow branch's `t` starts at 0 in the port where the
  original reads an uninitialised stack slot (no page has an arrow direction
  outside 0x1000/0x2000/0x4000/0x8000).

### The scripted playthrough (S1)

* **A widget1 click carries its button's index in the event's `f8`.**  The
  original posts `sub_015ca0(0x2000, 3, gui_pressed_index, pos)`; the port posted
  `ui_post_event(0x2000, 3)`, which sets `f8 = 0`.  Every screen then read the
  click as button 0: the orbit view's Colony button (`f8 == 3`) was unreachable,
  so the colony screen could not be entered from the game at all - while the
  tests passed, because they *posted* their events with an `f8` of their own.
  The fix is `widget1_handle_event`'s release branch; `test_widget` now presses
  a second button and checks the event's `f8` is 1.
* **The galaxy map's panel was never created.**  `galaxy_map_open` (the body of
  `../src/galmap4.c:87-107`) *creates* the map's 11 buttons
  (`widget1_add_n(&dat_0b2f64, 0xB)`) and disables two of them by the game's own
  state (`widget1_set_flags(8, 2, !colony_actions_available())` and the Colony
  button likewise).  The port skipped all three lines, so the right column was a
  picture: every click on it fell through to the map's background handler, which
  drops any click at `x >= 0x256`.  A run of the game could not leave the map.
* **The menu turns Enter into "press the entry under the cursor".**  The headless
  pump typed Enter, and `cur` stays on New Game after the forced press, so the
  menu re-pressed New Game every third frame: a 300-frame `--play` ran the game
  **100 times** (the trace had 30 000 `F` records, and `hook_ui_events` - one per
  loop end - is what the gate called "100 unported calls").  The pump now presses
  **Space**, which skips a movie or a conversation's line and which the menu
  ignores; one `--play` run is one New Game, and the counter reads 0.
* **The headless clock ticks only on `poll`.**  `sc3_platform_null` advances
  `now_ms` in `null_poll` (40 ms a poll).  A scripted pump that never polls
  therefore freezes `get_ticks` - the world time stops, the fleet's arrival timer
  never fires and `orbit_planet` never leaves -1.  The scripted pump owns a
  deterministic `now` of its own (40 ms a pump call) and feeds it to
  `sc3_clock_update`.
* **A scripted run must stage its `--game-dir`.**  The save dialog writes its
  `.SAV` into the save directory, which is the game directory: point
  `--game-dir` at a copy (SC3.EXE, SC3STR.DAT, LEGEND.INI, RESTART.DAT,
  STAR000.PIC) - never at `sc3_game`: `RESTART.DAT` there is the oracle's
  reference and `LEGEND.INI` is rewritten at the loop's end.  Two more files
  matter for the table to come out repeatable: `GM.XMI` (the music bank - without
  it `music_on` is 0 and the audio calls the run counts change) and a `000.SAV`
  (the load dialog needs a save to find; a stage *with* one re-enters the colony
  screen, which is the "colony 3" of the table).  `build\scratch\stage_s1` is
  that staging as the S1 session left it - copy it, do not rebuild it by hand.
* **`sub_016b10` is the audio options, not a status bar.**  The loop's end
  (`../src/iface.c:367`) calls it; the port counted the call as a stand-in with
  the comment "the status bar goes".  The body already existed in
  `game_startup.c` (it writes `CONFIG=` back into LEGEND.INI); it is now called,
  and the counted-stand-in list no longer contains it.

### The later acts (story2..story8)

* **`fleet_hook_a` is called with the fleet alone, but its body reads the system.**
  `../src/wip/fleetwip.c:77` is `fleet_hook_a(n)`; `../src/iface.c` installs
  `sub_012850` there and that function tests `system == 0x83`.  The original gets
  the second argument out of whatever register the caller left it in (the
  reconstruction is not byte-exact there), so the port *passes* it:
  `char (*fleet_hook_a)(int fleet, short system)` and `fleet_enter_system` hands
  the system over.  Written down in `game_fleet.h`.
* **`fleet_set_destination` writes the target into `f->planet`.** `0x10E50` sets a
  fleet's planet to 0x3E0 and then its destination to 0x2A6, and the fleet's
  planet field then reads **0x2A6** with `flags.b.moving` set - a test that
  expects 0x3E0 sees a fleet "sent nowhere".  Same shape in `0x12B10`: after
  `fleet_enter_system` a fleet's planet is -1, not the planet it was created at.
* **`sub_011e70` returns `(other == 0) - 1`**: 0 ("ask again") when it meets
  nothing, -1 ("leave the queue") when it meets a fleet - the other way round from
  what the name suggests.
* **`object_is_absent` and `object_mark_used` are two different states.**
  `where == -1` is "absent" (never placed: what the plot's guards test),
  `object_mark_used` writes **-2**.  A test that marks an artefact used and then
  asks `object_is_absent` gets "no".  `struct object`'s `where` is a **short**.
* **`../src/story*.c`'s local `struct colony` puts `side` at +0x09, which is the
  port's `race`.** Every `c->side == 0x11` in a story file is a *race* comparison
  in `game_colony.h`'s record (`side` is +0x08 there).  Same for
  `struct fleet_colony` in `fleets_init_scenario`.
* **A story event that enters a system with a side-2 fleet switches the interface
  to mode 2** (`fleet_enter_system` -> `interface_set_mode(2)`).  In the selftest
  process earlier tests have *opened* the system screen, so `sv_window_mode` is
  still 2 and `sv_window_fleet` 0; `fleets_shutdown` then calls
  `system_view_refresh_fleet_window(0)` -> `system_view_draw_fleet_window` with
  sprites nobody loaded -> access violation at the *shutdown* of an unrelated
  test, three tests later.  The fix in the test is
  `interface_set_mode_direct(0)` before the teardown; the game cannot be in that
  state (mode 2 is entered by opening the screen, which loads the sprites).
* `system_reset_contents` (../src/system2.c:92) writes `s->planets`/`s->f12`
  *outside* its `if (s)` block in the original, i.e. it dereferences NULL for an
  out-of-range system; the port keeps the writes inside the guard and says so.

### The save dialogs (savedlg)

* **`any_save_file_exists` is a bare "*.SAV" find, not a save-file test.** The
  retail CD ships `STAR000.SAV` … `STAR032.SAV` next to the game and LEGEND.INI's
  `SAVEDATA` is ".", so on this data set the predicate is **true** (Load is live)
  although `enum_save_files` lists nothing: the list only takes names whose first
  character is a digit.  Both halves are faithful; a test that asserts "a fresh
  installation has no save" is asserting the old stand-in, not the game.
* **The reconstruction's `len = strlen(save_dir)` in `wip/savdlwip.c` is a
  misreading.** The original takes that length from the pointer at `0x0AFFB8`,
  which is `dat_0a5d04` - the **empty string** - so the offset into the DTA's
  `name` field is 0 and the digits really are at its start.  The port uses
  `strlen("")` and says why.
* **`free_save_file_list` frees every name, and "[New Save File]" is a string in
  the image.** The port gives that entry a heap copy of its own, or the first
  close of the list would free a literal.
* **The dialogs read the keyboard and the mouse, not the event queue**
  (`ui_get_event(0xF, ...)`).  A headless test therefore plays the part through
  the pump (`ui_get_event` calls it once per empty read): `savedlg_pump` moves the
  pointer into row 0 first - the picker takes the row from the *last move event*,
  a key event carries no position - and then types Enter twice.  `poll_event`
  answers "a key is there" at once when no pump is installed, which is what keeps
  a conversation's per-line pause from spinning on the clock in every headless
  run; binding the keyboard tables (`input_init`) is *not* that signal.
* The picker's rows are `cursor_h + 2` high from y 0x3C and the first row's box is
  y 0x3C..0x40+, so a pointer at y 0x50 selects **row 1**, not row 0.  Real
  players see it; a script does not.
* `save_dialog_set_ask(0)` is the port's "nobody can click, answer at once": the
  two lists cancel and the yes/no box says yes.  `main.c` sets it from the backend
  name (`--play` with `--backend null` has no player), the self test turns it on
  for the dialog checks only.  Without that switch the mode-6 menu's Save/Load or
  the interface's F2/F3 would hang a headless run.
* **Never clean up this directory with a wildcard or an "everything but" filter.**
  Three times a tidy-up took the documentation with the logs: `Remove-Item
  src_portable\st*` ate `STATUS.md`, and `Get-ChildItem src_portable -File |
  Where-Object { $_.Name -notlike 'dz*' } | Remove-Item` took **all eight**
  top-level files (`.gitignore`, `CMakeLists.txt`, `CMakePresets.json`,
  `PORTING.md`, `README.md`, `STATUS.md`, `ROADMAP.md`, `build_win32.bat`).  Name
  every file explicitly, and use `build/scratch/` for anything temporary.
  The documentation has since moved out of the danger zone: it lives in
  `src_portable/portable_docs/`, and the top level of `src_portable` holds build
  files only.  Snapshots are in `../milestones/` (`../milestones/README.md`).
  They were recovered from the DSH session transcripts under
  `%USERPROFILE%\.dsh\sessions\<the project's session directory>\`: each
  session `.jsonl.zstd` is a series of appended **zstd frames**, and Node's
  `zlib.zstdDecompressSync` (and its stream) stops at the first frame - the magic
  `28 B5 2F FD` has to be scanned for and each frame decompressed on its own.
  Replaying the recorded `write`/`edit` tool calls (largest `write` as the base,
  later edits applied in order) then rebuilds the file; the copies in `rec/` are
  the fallback base for a file whose first write was pruned by a compaction.  The
  recovered `CMakeLists.txt` proved itself by its `add_test` line numbers: 114 and
  118, exactly what `build/win32/CTestTestfile.cmake` records.

## Where things are

| path | what |
|---|---|
| `portable_docs/` | these documents (`README.md`, `SOURCES.md`, `STATUS.md`, `PORTING.md`, `ROADMAP.md`, `SESSION-START.md`, `AUDIO-SOURCES.md`, `MOVIE-SOURCES.md`, **`ORACLE.md`** - the differential harness and the bug it found; **`PORTING-BACKLOG.md`** - the audited work list by function; **`PORTING-LEDGER.md`** - the file-level register a session works from, with its hand half in `tools/ledger_notes.tsv`); `src_portable/README.md` is only a pointer here |
| `build/scratch/` | scratch output (logs, traces, dumped frames) - never write one beside the build files |
| `../milestones/` | snapshots of the whole portable tree, with a manifest and a restore script |
| `src/game/*.c` | ported game modules (world, colony, fleet, **encounter**, objects, sprite, font, text, **tctx**, **dialog**, video, draw, blit, mem, **widget**, **orbit**, **orbit_dialogs**, **artverbs**, **saveload**, **savedlg**, **menubar**, **story** = `../src/story.c` … `story8.c`, **battle**, **system**, **galaxy**, **colony_view**, **uishade**, **iface**, **menu**, **audio**, **audio_ail** (the AIL surface), **audio_bank** (VOCDATA + GM.XMI), **movie** (the `.Q` player, the message movies, the clips), **gameover**, **credits**, **ini**, **uihelp** (the help pages), **trace** (`game_trace.c`: the state trace the differential oracle reads) ) |
| `src/format/` | `sc3_le.c` (SC3.EXE loader), `sc3_lzhuff.c`, `sc3_strdat.c`, **`sc3_adpcm.c`** (the sound bank's ADPCM decoder) |
| `src/core/` | fixed point, surfaces, clock, paths (including the directory walk `sc3_path_find_*`), **`sc3_mixer.c`** (8 voices), **`sc3_qvideo.c`** (the `.Q` frame decoder), the self tests |
| `src/platform/` | `null`, `win32`, `sdl3` backends behind `sc3_platform.h` |
| `../src`, `../src/wip` | the reconstruction this is ported from, with per-file notes |
| `../Tools/rebuild/` | the byte-exact toolchain: `le.py`, `delink.py`, `equiv.py`, `progress.py` |
| `../Tools/sc3_formats/` | Python references for every format the port implements |
| `tools/` | looking at what the port draws: `ppm2png.py` (a `--dump` frame as PNG), `ppm_ascii.py` (the same frame as text: `--ink` shows the structure, not the brightness), `dump_va.py` (bytes of `SC3.EXE` at a virtual address, without the disassembler); **`oracle/compare.py`** diffs two `--trace` files and names the first field that differs |

## PORT-ONLY: the launcher, the window, and what the run log counts

The pre-game screen, `sc3_port.cfg` and the 8x8 font are port-only code
(`src/port/sc3_launcher.c`, `src/core/sc3_cfg.c`, `src/core/sc3_font8.c`), and
`portable_docs/LAUNCHER.md` is their document - including the rule that keeps the
two configuration files apart (`sc3_port.cfg` owns *where the game is*, the
game's `LEGEND.INI` owns *how it plays*).  What a review of it has to be able to
check, and how each claim was checked:

| claim | how it is settled |
|---|---|
| the window shows what the game drew, on the frame it drew it | `SC3_PRESENT_TRACE=<file>` reads the client area back after every hundredth present and compares it with the back buffer through the palette: `verify N: window 640x480 match 4800/4800 white 0` in a `--play` run, `window 1280x960 match 19200/19200` after changing the scale in the launcher (measured) |
| the game presents *during* the start-up chain, not only after it | the run log ends with `play: N frame(s) presented` - 209 for a run through the splash, the three start-up messages and the menu |
| a window asked to repaint shows the last frame, never white | `WM_PAINT`/`WM_ERASEBKGND`/`WM_SIZE` answer from the DIB (`win_blit_now`, shared with `present`), and `win_init` blits one frame of palette entry 0 before anybody presents |
| a closed window does not poison the next one | `WM_DESTROY` no longer calls `PostQuitMessage`, and `win_init` drains the queue; the scale change rebuilds the window and comes up playing (measured) |
| one window per process | `win_init` reuses the window when width, height and scale match; the launcher leaves it open, `main` (Quit) or the game's shutdown closes it |
| the port keeps its own `LEGEND.INI` | `game_files_ini_home`, also settable from the environment (`SC3_INI_HOME`) - which a *test* run must set, or its INI writer lands in the game directory and rewrites the reference file (the parent project's `docs/82` §82.6 defect, reproduced on a scratch tree) |
| the cfg round trip, the folder walk, the font's cells, the screen's state machine | `test_cfg_and_launcher` in `src/core/sc3_selftest.c`, and the third ctest case `sc3_launcher` (a cfg that points at no game must answer `action=quit` and name the reason) |
| the gate itself | 3404 checks / 0 failures (`SC3_ROOT` + `SC3_INI_HOME`), `ctest` 3/3 |
| the disc's packed volume (2026-12-09) | `sc3_pvl_load`/`sc3_pvl_read` over `STARCON3.001`, whose members are raw DEFLATE streams: `test_pvl` decodes the **whole retail volume** and checks it against the CRC-32 each 59-byte record carries - 48 of 48 - whenever the volume sits beside the game tree, and its data-free half (three deflate streams zlib produced, one of them a Huffman block followed by a stored one, plus a stored block built inside the test) runs everywhere.  Coder and container: `DISC-INSTALL.md`, "The coder: raw DEFLATE" |
