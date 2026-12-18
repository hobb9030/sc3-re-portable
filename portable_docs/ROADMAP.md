# Roadmap: closing the remaining gameplay

This is the plan behind `STATUS.md`'s "how much is left". `STATUS.md` says
*where we are*; this file says *what we do next, in which order, and how we know a
step is done*. Every phase below is one or more agent rounds of the size the
previous ones were, and every phase ends with the same gate (see "The gate" at
the bottom).

## The measured baseline

| thing | number | source |
|---|---|---|
| the reconstruction (`../src`, byte-exact) | 2134/2412 functions (88.5%), 60.2% of bytes | `py Tools/rebuild/progress.py --cached` |
| the port (`src_portable/src/game`) | ~1900 definitions, 77 files | counting the module |
| the game without netplay and cutscenes | ~2305 functions | `../src` by subsystem |
| **ported** | **~88% of those functions** | |
| the port's own checks | 3132, all green; ctest 2/2; 0 warnings | `--selftest` |
| counted stand-ins left | **5** in `game_hooks.c` (plus the dialogue's four routing functions and the battle's two, elsewhere) | |
| the intro | the start-up chain plays its three messages and the prologue's six; every movie runs its own length (923/924/925 = 139/119/90 frames) | `--play --menu-choice 1`, `--movie N`, `test_movie` |
| a run of the game | the scripted playthrough, re-pinned 2026-11-27: `galaxy 1@1, system 2@5, orbit 1@56, colony 3@60, pump frames 156`, loop-end state `sha256 84093F9D...3724A6` twice on two fresh stagings | `--play --script`, `SESSION-START.md` §2 |
| the real backlog | **0 bodies** - all of `../src` is ported (451 renamed, 184 replaced by the host layer) | `py tools/audit.py`, `PORTING-BACKLOG.md` |
| the file-level register | 549 files, **all with nothing left** | `py tools/ledger.py`, `PORTING-LEDGER.md` |

What a player can do today: the start-up menu, New Game/Load/Save (with the
dialogs), the galaxy map, the system screen, the orbit view, the colony screen,
conversations with 27 races that **speak** and show their talking heads, the
whole five-act plot with its sound effects and its **message movies**, the
economy, and battles (the melee is real: `--melee --autoplay` fights one out).
The scripted run above walks that path from the menu to the colony and back
through a save; the soak that proves it over thousands of frames is what P8
still asks for.

## The phases at a glance

| # | phase | player-visible effect | size | rounds | depends on |
|---|---|---|---|---|---|
| P1 | ~~**The world reacts**: encounters + the two fleet hooks~~ **done** | fleets entering orbit, first contact, "fight or talk", autoresolved battle | ~20 functions | 1 | — |
| P2 | ~~**Sound**: AIL surface over a mixer (SFX + voice)~~ **done** | the game makes noises; the dialogue has a voice | ~37 + platform audio | 1 (not 2) | — |
| P3 | ~~**Movies**: the `.Q` player + the message beats~~ **done** | the six prologue messages, the plot's beats, the talking heads | ~26 | 1 (not 2) | P2 for the voice |
| P4 | ~~**Melee A: the scene**~~ **done** | a battle screen with ships and a HUD | ~30 + data model | 1 (not 2–3) | P1 |
| P5 | ~~**Melee B: the game**~~ **done** | ships fly, shoot, die; AI, collisions, weapons | ~260 | 3–5 | P4 |
| P6 | **Melee C: the wrapper** — *done: the loop, the ship select, the menu bar, the fleet editor, the screen, the device dialogs and the encounter's fight* | HyperMelee from the menu; fighting a meeting | ~40 | 2–3 | P5 |
| P7 | **Endings and polish** — *the game over, the credits, LEGEND.INI and the help screens are in* | game over, credits, help, volume, INI, the screens' leftovers | ~45 | 2 | P2 (volume) |
| P9 | **The start-up chain** — *the session's first slice* | intro, start-up music, the same state the DOS build saves | ~8 functions + `game_startup.c` | 1 | — |
| P8 | **Freeze** — *now "finish it": the pass over `UNPORTED.md` and the file oracle* | a scripted playthrough that proves it | the clusters listed in `SESSION-START.md` §4a | 3–4 | all |

**Total в‰€ 3–4 rounds left**: P1–P6 are done (P5, the battle, took one long round,
P6 the wrapper took three), and what remains is P7 (polish), **P9 (the start-up
chain - the difference between "a prototype with the right functions" and "the
game")** and P8, the freeze that now means "**finish `sc3_portable` so it works**":
the clusters of `portable_docs/UNPORTED.md` taken in the order of
`SESSION-START.md` §4a, each checked by the file oracle.

Recommended order: **P9 → P7's leftovers → P8**.  P9 first because everything
else is a screen seen from a game that never started the way the original does;
then P7's leftovers (the volume screen, the player configs, the INI path keys, the
screens' leftovers); then P8, whose gate is the retail `RESTART.DAT` byte for
byte plus a scripted run of the adventure and the melee.

**P8's file gate is met**: the port's start-up save *is* the retail `RESTART.DAT`
(22 390 bytes, the same sha256, all eleven chunks identical) and
`build_win32.bat test` runs that comparison
(`tools/oracle/save_oracle.py`) after ctest.  **The scripted half is met too**:
`--play --script` plays the game through its own loop - the menu, the galaxy
map's System button, planet 461 of the system screen, the orbit view's Colony
button, the save dialog (F2) and the load dialog (F3) - reaches every screen on
a frame a second run repeats (`galaxy 1@1, system 2@5, orbit 1@56, colony 3@60,
pump frames 156`, re-pinned 2026-11-27)
and leaves a `--state-save-loop` file both runs write byte for byte
(sha256 `84093F9D...3724A6`).  It found and closed four defects (the widget1
event's index, the galaxy map's missing buttons, the menu's Enter re-press, the
counted `sub_016b10`), and the re-pin found two more in the driver itself: the
pump's private clock (which made the interface loop stop reading input) and a
click that fitted inside one interface frame (invisible to every screen that
latches a button edge).  What P8 still wants is the **soak**: several thousand
frames over several systems with the trace, and the fleet/object counts added to
the `F` records.

---

## P1 — The world reacts (done)

**State: ported.**  `src/game/game_encounter.c` + `.h` hold the encounter pair
and the melee's data, `fleet_arrive`/`fleet_meet` live in `game_fleet.c`, and the
self test's `test_encounter` pins the addresses and the arithmetic (see
`STATUS.md`'s "the encounters and the fleet hooks" row).  What P4–P6 still own is
the battle view itself: `hyper_melee_screen` is ported now (`game_melee_hm.c`), so
the encounters' "fight" path only waits for P6's last step - `encounter_set_battles_skipped(1)` in `main.c` is the line P6 deletes.

**Goal.** Movement starts to have consequences. `fleet_update_all` is ported and
calls `fleet_arrive`/`fleet_meet`, which used to be stand-ins: fleets flew, and
nothing at all happened when they got there.

**Sources** (all behaviour-checked already):

| file | what |
|---|---|
| `../src/wip/fleetwip.c` | `fleet_arrive` (the 234-line draft: the player's fleet enters the planet's orbit, the fleets at that planet are tallied by side, every meeting handler runs in order, then `fleet_hook_c`, then `fleet_hook_d`, then the colony's first contact or `encounter_start_dialog`, then `battle_autoresolve`) and `fleet_meet` |
| `../src/encount.c` | `encounter_mark`, `encounter_clear`, `encounter_is_none`, `encounter_is_active`, `encounter_get_fleet`, `encounter_get_flag`, `encounter_is_pending` |
| `../src/encdlg.c` | `first_contact_colony`, `encounter_start_dialog` |
| `../src/encmelee.c` | `sector_view_reset` |
| `../src/encmele2.c` | `sub_014ee0` (sync the rosters back into the fleets and destroy the empty ones), `sub_014fb0`, `encounter_run_melee` |
| `../src/wip/encmewip.c` | `sub_014d80` - the two fleets' ships become the rosters |

**Port work.**  A new `src/game/game_encounter.c` + `.h` with the encounter
globals (`encounter_fleet`, `encounter_flag`) and the melee globals the module
touches (`melee_rosters[2][25]`, `melee_player[2]`, `melee_names`, `melee_classes`,
`melee_score`, `melee_device`, the sides, `dat_0aef62` = "battles are skipped",
`melee_menu_hidden`) - host arrays, bound where the image has them.
`hyper_melee_screen` is ported now (`game_melee_hm.c`); `encounter_run_melee`'s
skipped-battle path (`dat_0aef62`) is the original's own LEGEND.INI option and
destroys the loser exactly like the real battle would - P6's last step drops that line.

**Tests.**  Arrival: the player's fleet at a planet calls `orbit_enter_planet`,
the planet's fleets are tallied, `fleet_hook_d` runs, a colony's first contact
starts a conversation.  Meeting: the two fleets' `on_meet` handlers in the
documented order, then `fleet_hook_c`, then the encounter dialog;
`encounter_mark`'s four cases; `encounter_is_pending`.  A battle through
`encounter_run_melee` with `dat_0aef62` set leaves one fleet.

**Gate.**  `--play` with a hostile fleet flown onto the player's: the
conversation starts, the fleets are gone or one of them is, and the frame limit
still ends the run.  Stand-ins: ~12 fewer.  Selftest +~30 checks.

**Risk.**  `fleet_arrive` is the draft that is *not* byte-exact (54 lines) - take
its behaviour, not its bytes; the port already has every callee.

---

## P2 — Sound (done)

**State: ported.**  `src/game/game_audio.c` (the slot machine and every
`snd*.c`/`sound.c`/`sfxplay.c`/`musstart.c`/`vstream.c` function),
`game_audio_ail.c` (the AIL 3.5 surface over the mixer),
`game_audio_bank.c` (the `VOCDATA` and `GM.XMI` banks) and
`src/core/sc3_mixer.c` + `src/format/sc3_adpcm.c`; the platform grew
`open_audio`/`close_audio` for all three backends.  Eight of the twelve
stand-ins are gone (`play_sfx`, `sfx_stop`, `music_stop`,
`music_play_with_trigger`, `melee_play_menu_music`, `voice_enabled`,
`voice_record_field`, `voice_play_blocking`); the four `dialog_clip_*` pair is
P3's, because it is the VQA *picture*.  The self test's `test_audio` pins the
bank, the decoder and the mixer against `tools/audio_ref.py` (below), and
**music is option (a) since 2026-12-05**: the original's XMIDI sequencer
(translated from `SC3.EXE`) plays the game's own MDI driver (run by the port's
real-mode interpreter) into Nuked-OPL3 in real time - no render files
(`AUDIO-SOURCES.md` "the music", `KNOWN-ISSUES.md` A3.4).

**Goal.** The game makes noise: sound effects, the dialogue's voice, the menu
music triggers.  `play_sfx`, `sfx_stop`, the four `voice_*` and the four
`music_*` stand-ins become real.

**Sources.** `../src/sndslot.c` (the slot machinery: which of the 8 slots a
sound, a sequence or a voice takes, the asset loads, `music_play_with_trigger`,
the volumes), `sndail.c` (the AIL calls around a sample), `sndvol.c`,
`sndfxvol.c` (the volume curves), `sndmus.c`, `sndvoice.c`, `sndfeed.c` (the
streaming feed the voice uses) - 54 functions, 16 KB.

**Port work.**

1. **The platform grows an audio device**: `sc3_platform` gets
   `open_audio(rate, channels)` / `write(void *, n)` / `close_audio()` (SDL3:
   `SDL_OpenAudioDevice` + a callback pulling from the mixer; win32: `waveOut`).
   The null backend closes it.
2. **A mixer** in the core (`src/core/sc3_mixer.c`): 8 voices, 8-bit unsigned
   samples (the game's `.VOC`/`.DIG` are 8-bit), per-voice rate/volume/pan, loop
   and end-of-sample callbacks (that is what `EOS` pointers are for).
3. **The slot layer** (`src/game/game_audio.c`): the ported `sndslot.c` etc. over
   the mixer, with the asset loads going through `open_asset_file` (kind 3 =
   `.VOC`, kind 4 is the `.Q` data, the music sequences are `.MDI`).
4. **Voice**: `voice_play_blocking` (used by `dialog_say_line`) needs the
   voice files (`STAR001.VOC` is 276 MB - stream it, do not load it).

**Music** is its own step inside this phase: the sequences are AdLib/OPL3
(`Tools/opl3/` already renders them offline).  Where it stands now: the slot
machine and the volume knobs are the game's own, and the sound comes from the
driver's offline render (`seq_NN_driver.wav`, produced by
`py Tools\opl3\render_all.py`) streamed through the mixer, looping as AIL's
sequence loop count 0 did - option (b) in the list above, done that way because
a runtime OPL3 core (option a) is a sizeable piece of work for a timbre that can
be rendered exactly.  Without the render files the game is silent, not broken.
Gap left: the render files must be generated (they are not shipped), and the
MDI driver's own volume ramp is not modelled (the sequence volume is applied as
a gain with the game's fade time).

**Tests.**  A slot loads a sample and reports `sfx_duration_ms`; the mixer
produces non-silent samples with the expected peak; volume and pan curves;
`voice_play_blocking` releases; `music_play_with_trigger` fires its trigger; the
null backend leaves the mixer silent without crashing.
**Done:** `test_audio` (141 checks) checks the bank's directory and the 50-byte
headers of the records the game plays against `tools/audio_ref.py`, the ADPCM
decoder against `sc3devoc.py` by the FNV-1a of four decoded records, the mixer
arithmetically (half scale at the centre, volume 64, 8/16-bit, 44 100 Hz,
eight voices, pan hard left/right, clamping, EOS once), the slot machine's
states and the voice stream, and `--audio --sfx 0xF11` writes a WAV whose peak
is 11 961 where the source predicts 11 866.

**Gate.**  `--play` with a real window: the menu music trigger and a click's
`play_sfx` are audible; the selftest checks the mixer mathematically (no ears
needed).  `game_hooks.c` loses 12 stand-ins.
**Done:** 8 stand-ins (the other 4 are the clip player, P3), 0 warnings, 1 979
checks, ctest 2/2; `--audio --wav` is the "no ears" half of the gate (the
audible half needs a machine with a sound device).

**Risk.**  The 276 MB voice file: stream, never load.  The mixer must not stall
the frame loop - the backend writes from its own callback and the game only
submits.

---

## P3 — Movies: the `.Q` player and the story's beats (done)

**State: ported.**  `src/format/sc3_qvideo.c` is the frame decoder (a port of
`Tools/sc3_formats/q_decode.py`, which is itself verified against the game's own
`q_frame_decode` running in an emulator), `src/game/game_movie.c` is the player,
`show_message_by_id` and the dialogue's clips, and `portable_docs/MOVIE-SOURCES.md`
says what is reconstructed and what is the port's choice.  The CD's whole film
library decodes: **519 files, 17 403 frames, 0 differences** from the reference
decoder and from `q_index.csv`'s geometry, and `--qmovie`/`--movie` show any of
them.  Eight stand-ins are gone (`dialog_clip_*` four, `show_message_by_id`,
`sub_013cb0`, `sub_013cf0`, `set_viewport`).  `--play` with the film library
present plays the story's messages (90 in a 30-frame run, counted by
`game_movie_message_calls`); in a window they play to the end.

**Goal.** `show_message_by_id` and the dialogue's idle clips appear.  This is
what "the plot speaks" means: the story does not show text boxes, it plays a
short **movie with a voice** for each beat (`../src/msgshow.c`: the 24-entry
table `{0x385, 0xEF3}` … `{0x39D, 0xF0B}` maps a message to a sound).

**Sources.** `../src/qvideo.c` + friends (21 functions, 26 KB: the decoder of the
`.Q` format and its frame loop), `../src/msgshow.c` (`detect_performance_mode`,
`sub_013ba0`, `show_message_by_id`, and the two fades `sub_013cb0`/`sub_013cf0`
that the port currently calls a "status bar"), the `.Q` decoder reference
`sc3analysis/data/q_decoder.asm` (94 KB of the original's own assembly) and
`sc3analysis/notes/video.md`.

**Port work.**  `src/format/sc3_qvideo.c` (the container + the frames) and
`src/game/game_movie.c` (the player: open by asset id, render frame, sync,
commit, fade).  `show_message_by_id` becomes `msgshow.c` verbatim; the three
`0x13xxx` helpers (`sub_013cb0`, `sub_013cf0`, `sub_013ba0`) move out of
`game_hooks.c` into it.

**Tests.**  Decode a known `.Q` record and compare its first frames' hashes with
the Python reader (there is a `Tools/sc3_formats` style reference to build - the
asm is the ground truth); the message table's 24 pairs; a message whose movie is
missing shows nothing and still returns; the fade helpers call the palette code.

**Gate.**  New Game's prologue plays its six beats (headless: the decoder is
checked against the reference; in a window: it is visible).  `show_message_by_id`
stops counting `hook_ui_events`.

**Risk.**  The `.Q` format is the least documented thing left; budget for one
round of pure format work (the asm reference makes it tractable).  Do the
"silent" path first - a movie without the voice is already the whole plot.

---

## P4 — Melee A: the scene

**Goal.** A battle screen exists: the two fleets' ships in a starfield, a camera,
a HUD, drawn from the image's own data - but nothing moves yet.

**Sources.** `../src/mship.h` (`struct mship`, 0x5A bytes, with `pre`, `special`,
`weapon`, `init` function pointers - the per-class behaviour table), the ship
templates (`melee_ship_defs` in the image), `../src/wip/mrendwip.c` (the 2D
scene renderer), `wip/meleewip.c` (`game_frame_update`), `meleemnu.c`'s starfield
(`melee_starfield_init/free/draw`), `wip/projwip.c` + `wip/projwp2.c` (the
projection), `wip/mpixwip.c` (the melee's sprite picking), `wip/mhudwip.c` (the
HUD), `wip/misowip.c` + `wip/misowp2.c` (the isometric ordering), `../src/melee.c`
(the globals: `melee_state`, `melee_count_a/b`, `melee_scale`, `melee_frame`, the
players and the fleet pointers).

**Port work.**  `src/game/game_melee.c` (the globals and the object model:
`melee_object_new`, the object list, the ship records) and
`src/game/game_melee_view.c` (the renderer).  The `struct mship` function
pointers are the same problem the dialogue slots had: keep the *index* of the
class and look the behaviour up in a table the port builds - never copy the
image's code addresses.

**Tests.**  The object pool's sizes and the ship template of a known class read
back from the image; the projection of a known 3D point to screen (compared with
the doubles in the image, the way `galaxy_project_stars` is checked); a dumped
frame of a two-ship battle carries the starfield, both hulls' colours and the HUD
bands.

**Gate.**  `--melee --scenario N --dump frame.ppm` produces a battle scene (the
same trick the orbit screen used), and the self test pins the layout numbers.

**Risk.**  This is where the "melee is a game inside the game" starts: the data
model (objects, ships, templates) has to be right before anything moves.  Do not
start P5 with a wrong object model.  One concrete warning: `../src` is not
consistent about the roster's element type - `melee.c` says
`extern char *melee_rosters[2][25]` and `encmele2.c` says
`extern struct ship *melee_rosters[2][25]` - so read the image (the array is at a
known address) before copying either.

---

## P5 — Melee B: the game (done)

**State: ported.**  `src/game/game_melee_entity.c` (the sprite sets, the entity
functions, the two arithmetic helpers), `game_melee_collide.c` (the swept-box and
ray collisions, the bounce), `game_melee_ship.c` (crew and energy, movement,
thrust, the ion trail, the warp, the weapons pass, the death sequence, the launch
and the fleet generator), `game_melee_ai.c` (the four `mshipai` files and the two
drafts), `game_melee_classes.c` (the 27 templates out of the image and the
behaviour table), `game_melee_battle.c` (the round: `melee_collision_pass`,
`melee_update_world`, the input poll, `melee_start_round`) and
`game_melee_w_049.c` … `game_melee_w_055.c` (the weapons module, 286 functions,
generated from `../src` by `build/scratch/genweapons.py`).  The 27 rows of
`melee_class_ops` are compared address by address with the image's templates by
the self test, `--melee` drives a battle, and `--melee --autoplay N --fleet M`
runs a whole AI-vs-AI battle to a winner.  The gate:

```bat
build\win32\bin\Release\sc3_portable.exe --melee --autoplay 3000 --fleet 2 --seed 1234 --data ..\sc3_game --frames 1
:: -> melee: autoplay: 2119 frame(s), over, winner 1, 2 object(s)   (the same twice)
build\win32\bin\Release\sc3_portable.exe --melee --scenario 0 --steps 100 --data ..\sc3_game --frames 1 --dump f.ppm
:: -> the same frame twice, 14686 pixel(s) drawn, 127 colour(s) used
```

What is *not* in P5, on purpose: `melee_ship_select_screen` (the launch takes the
first ship of the roster - P6's screen replaced exactly that), the device setup,
the banner, and netplay.  See `STATUS.md`'s "The battle (P4 + P5)" for the traps.
(The P5 gate's frame numbers are *P6's*: the screen every launch asks reseeds the
generator with 2 and draws, and the launch now sets each ship's own side, so the
battles of a given seed are the original's and not the old port's.)

**Goal.** The battle plays itself: ships fly, turn, shoot, take damage, die; the
AI fights.  After this phase an AI-vs-AI battle is a real battle, and the
player's input can drive one (it comes in P6).

**Sources.** `../src/mship*.c` (8 files, 25 functions: the movement, the keys, the
turning, the regeneration), `mshipai*.c` (4 files: the AI), **`w4*.c` (28 files,
103 functions) and `w5*.c` (35 files, 122 functions)** - the weapons: each file is
one class's fire/spawn behaviour, and each ends with the tiny per-class stat
function `res_dispatch` already has, `wip/mcollwip.c` (collisions), `wip/mthrust.c`
(thrust), `wip/mlaunwip.c` (the launch of the ships), the effects of
`wip/mrendwip.c`, `wip/mshaiwip.c` (the shield/damage visual), `wip/mshslwip.c`
(19 KB - the ship select/submenu of a battle).

**Port work.**  The class behaviour table (`struct mship`'s four pointers) is
built by hand: one C function per class, keyed by class index, exactly the shape
`art_verbs[]` and the dialogue's callback tables have.  The per-weapon files are
mechanical once the object model is right - the port's job is the *table*, and the
table is data-driven from the image (`melee_ship_defs` names the class, the
weapon function is the class's index).

**Tests.**  A headless AI battle with a fixed RNG seed: N frames, the ships' first
positions/velocities per frame compared across runs (determinism), every weapon
class fires at least once in a scripted scenario, a collision costs crew, a
battle ends with exactly one fleet (and `sub_014ee0` syncs the rosters back).

**Gate.**  `--melee --autoplay 3000` ends with a winner, no crash, the same
result twice with the same seed, and its frame at step 100 is stable.

**Risk.**  The biggest block: 260 functions over 71 files.  Expect to spend most
of the melee rounds here, and expect a few traps of the "offset of this bitfield
matters" kind.  Keep the `--autoplay` harness green after every few weapon
classes, not at the end.

---

## P6 — Melee C: the wrapper (the loop, the ship select, the menu bar, the fleet editor and the screen are in)

**State: complete.**  The loop, the ship-select screen, the menu bar, the fleet editor, HyperMelee's own screen, its device dialogs and the encounter's fight are all in.  `src/game/game_melee_loop.c` holds
the game's own wrapper:
`melee_end` (`../src/melee.c`), `melee_frame_step` (`mframe.c`),
`melee_hotkey_handler` (`mhotkey.c`), `melee_force_frame_if_needed` and
`melee_show_paused` (`mscene2.c`), `melee_poll_player_input` (`wip/inputwip.c`),
`game_frame_update` (`wip/meleewip.c`) and `game_main_loop` (`mloop.c`), with the
port's own presentation hook (`melee_set_present`) and documented stand-ins for
the 3D view, netplay, the joystick and LEGEND.INI.  `src/game/game_melee_fleet.c`
is the fleet screen: the 25 slots (`../src/mfleet2.c`, `fslotnr.c`), a slot's
ship drawn (`wip/mfltwip.c`) and taken or removed (`wip/mfgrbwip.c`), and
`melee_ship_select_screen` (`wip/mshslwip.c`), which `melee_launch_next_ship`
asks for every launch and the loop asks after every round.  `src/game/
game_melee_menubar.c` is HyperMelee's menu bar: the twelve buttons of
`../src/menubar.c` + `wip/menubarwip.c`, the two submenus of `mchoice.c` and
`meleemnu.c`, the whole-bar redraw of `mmenubar.c`, and the keyboard's and the
mouse's device functions (`../src/keybtn.c`, `wip/inputwip.c`) it installs into
`player_input`.  `--melee --loop --fleet 2 --seed 1234` runs a whole battle
through that code - 2816 frames at the time (the count is the machine's: it has
printed 2302 and 9810 since; the *trace* is what repeats) - and the P5 per-frame
driver (`--autoplay`, `--scenario`) still works (with the original's random
sequence: the screen reseeds the generator with 2 at a battle's first launch).

P6 is complete - what it took, in the order it was taken:

| slice | sources | notes |
|---|---|---|
| ~~the ship-select screen~~ | ~~`wip/mshslwip.c` (414 lines) + the fleet slots (`mfleet*.c`, `wip/mfgrbwip.c`, `wip/mfnavwip.c`, `wip/mfscrwip.c`)~~ | **done** (`game_melee_fleet.c`): `fleet_slot_find_nearest`, `fleet_draw_ship_slot`, `fleet_slots_redraw_all`, `fleet_ship_slot_grab`, `melee_slot_pos`, `melee_edit_side` and `melee_catalogue_hilite`; the catalogue's scrolling half (`wip/mfscrwip.c`'s `fleet_catalogue_scroll`, `../src/fcatrows.c`/`fcathov.c`, `wip/mfnavwip.c`) is the fleet editor's slice below |
| ~~the battle's menu bar~~ | ~~`wip/menubarwip.c`, `../src/meleemnu.c`~~ | **done** (`game_melee_menubar.c`): the twelve buttons (the image's rows from `_TEXT` at 0x2FD00), the tooltips by category, the two submenus, the whole-bar redraw, the keyboard/mouse device functions; `hyper_melee_screen` (below) is its caller |
| ~~HyperMelee's screen~~ | ~~`wip/hmscrwip.c` (632 lines)~~ | **done** (`game_melee_hm.c`): the twelve buttons' choices (with the keyboard/mouse device functions), the fleet editor from 4/9, `game_main_loop` from F, the restart box (`wip/mrestwip.c`), the key names and `melee_clear_screen`; the main menu calls it now (its stand-in is gone) |
| ~~the fleet editor~~ | ~~`wip/mfsetwip.c` (619), `wip/mfltwip.c` (89), and the port's fleet-slot module~~ | **done** (`game_melee_fleetset.c`): the catalogue's rows (`../src/fcatrows.c`, `fcathov.c`), its scrolling (`wip/mfscrwip.c`), the rows' tooltips (`wip/mfltwip.c`), the arrows' navigation (`wip/mfnavwip.c`), the roster and scores (`mfleet3.c`, `mfleet2.c`), the whole screen (`mfleet4.c`), the fleet files and their dialogs (`mfltio.c`, `mfltdlg.c`) and `melee_fleet_setup_screen`; `hyper_melee_screen` (below) is its caller |
| ~~the result screen~~ | ~~`wip/mrestwip.c` (191)~~ | **done** (`melee_restart_confirm_dialog` in `game_melee_hm.c`), together with the screen |
| ~~the input devices~~ | ~~`wip/mdevswip.c` (1067), `../src/setupdrw.c`, `radio.c`, `joycal.c`, `modemnum.c`, `wip/setupwip.c`, `wip/mmodmwip.c`~~ | **done** (`game_melee_dev.c`): the setup dialog of the keyboard (the five actions, a new key binds, Reset, OK), the joystick (the BIOS probe answers "no stick", so the port shows "No Joystick Detected"; the calibration code is ported but unreachable), the mouse (two rows of Relative/Absolute radios) and the modem/cable link screens; the `equiv.py` verdicts are 60 runs for the dialog and 80 for each drawing piece |
| ~~the encounter path~~ | ~~`game_encounter.c`'s `encounter_run_melee`~~ | **done**: `encounter_set_battles_skipped(1)` is gone from `main.c`, so a meeting's "fight" runs the battle view (`hyper_melee_screen` entered hidden), the rosters come from the fleets (`sub_014d80`) and the dead ships go back (`sub_014ee0`); the self test walks one |

**Goal.** The player fights: HyperMelee from the start-up menu, and "fight" from
an encounter in the adventure.

**Sources.** `../src/wip/hmscrwip.c` (30 KB: `hyper_melee_screen`, the whole setup
screen), `../src/wip/mfsetwip.c` (29 KB: the fleet set-up, `melee_fleets_load_both`,
the ship choice), `../src/wip/mfgrbwip.c`, `wip/mfltwip.c`, `wip/mfnavwip.c`,
`wip/mfscrwip.c` (the 4 setup screens), `wip/menubarwip.c` + `../src/meleemnu.c`
(the melee menu bar and the player labels), `wip/mmodmwip.c` (the modem/multiplayer
screen - out of scope, skip it), `../src/melee.c`'s `game_frame_update` wrapper,
`wip/mrestwip.c` (the result screen), `wip/mdevswip.c` (49 KB of input setup -
port only the keyboard/mouse part).

**Port work.**  The setup screens are widget screens - the port has the widget
**Port work.**  The setup screens are widget screens - the port has the widget
engine and all six kinds.  `hyper_melee_screen` is ported (game_melee_hm.c) and
`encounter_run_melee`'s non-skip path becomes live with the last slice (the rosters
from the fleets, the battle, the crew/loss write-back, `sector_view_reset`).
**Tests.**  The setup screen builds from the image's templates (widget counts,
the fleet list rows), `melee_fleets_load_both` loads two fleets into the rosters,
and an encounter → fight → result path writes the survivors back into the fleet
(`sub_014ee0`).

**Gate.**  From the menu: HyperMelee → pick a fleet → fight → result.  From the
adventure: an enemy fleet, "fight", the melee, back to the map with the loser's
fleet gone.  **P6 is complete** - nothing of the phase is left: the battle view
runs from the menu and from an encounter alike.

**Risk.**  58 KB of setup code, but it is menu code the port already knows how to
do; the netplay branches inside it are skipped on purpose.

---

## P7 — Endings and polish

**State: everything of P7 that is a body is in** - the game over screen, the
credits, LEGEND.INI, the help screens, the volume screen and the player
configuration files; what P7 still owns is the INI's path keys (applied through
`game_paths`; the item is a test now) and the screens' leftovers listed below.
The game over and the credits have their own module each (`game_gameover.c`,
`game_credits.c`), the start-up reads LEGEND.INI (`game_ini.c`), the five help
functions are `game_uihelp.c`, the volume panel is `game_volume.c` and the two
player files are `game_player_cfg.c` (2026-11-27).

**Goal.** The things a reviewer notices: the game over screen, the credits, the
help screens, the volume menu, LEGEND.INI, the player configuration files, and
the screens' leftovers.

| item | source | notes |
|---|---|---|
| ~~the game over screen~~ | ~~`../src/gameover.c` (3 functions)~~ | **done** (`game_gameover.c`): the 22 texts, the fallback, a black palette, picture 1, the text context and a key; the self test walks it |
| ~~the credits~~ | ~~`../src/wip/halfswip.c`'s `sub_013ff0`~~ | **done** (`game_credits.c`, with `../src/halfspr.c`'s `sub_013df0`/`sub_013f60` and `palette_set_black`): the 0x110-entry table, the four corner pictures at half size, the colon lines and the slow call's four voice-overs |
| ~~the help screens~~ | ~~`../src/uihelp.c`, `uihelp2.c`, `uihelp3.c`~~ | **done** (`game_uihelp.c`): the eight page lists (174 pages), the framed text with its title and arrow, the picture page, the waits and the "press any key" prompt, and `show_help_screen` over a saved frame - the two help keys (F1 and 0x186 pass the interface's mode), the menu's 7/8 and HyperMelee's 9 reach it; `--help-screen N` draws a list |
| ~~the volume menu~~ | ~~`../src/sndvol.c`, `sndfxvol.c`, `wip/uivolwip.c`~~ | **done** (`game_volume.c`): the six rows of `0x0AF040`, `ui_draw_slider`, the five labels and OK/Cancel; F5 and the mode-6 entry open it |
| ~~LEGEND.INI~~ | ~~`../src/ini.c` (20 functions!)~~ | **done** (`game_ini.c`): the parser, the reader and the writer over `game_files`; the state is host memory, the strings are literals of the image's bytes.  The loader reads the game directory's copy; the path keys are read but not applied (`--data` is the data directory) |
| `init_game_paths` | `../src/mainpath.c` | reads the INI's PICDATA/VOCDATA/QDATA/SAVEDATA and does the start-up - the port's `run_play` is that start-up, and the INI is read; what the port has not wired is the four path keys into its asset layer |
| ~~`load_player_configs`~~ | ~~0x2EF20~~ | **done** (`game_player_cfg.c`, 2026-11-27): LEGEND.INI's `PLAYER1=`/`PLAYER2=` lines - the eleven devices, the five key names, the joystick, the mouse axes, the serial port/speed and the modem's mode and number; `test_player_cfg` pins the table, the defaults and three whole lines |
| the galaxy map's icons and fuel ring | `../src/galload.c`, the fuel drawers | the icons are sprites of `0xB38A4` |
| the system screen's fleet window interaction | `svpick*.c`'s marquee/split | the split is ported, the marquee is not |
| the planet tooltip | `system_view_draw_planet_tooltip` | belongs to the screens module |
| the colony screen's efficiency panel | `colview*.c` | two drawers and the strings.  The screen's **surface and facility icons draw** since 2026-11-27 (the packed `struct cv_facility`: 241 colours / 3.6 % black against the DOS reference's 240 / 2.8 %, `--dump-mode 4`) |

**Gate.**  F1 opens help, F5 the volume, the menu's Credits entry scrolls, the
plot's two endings show (game over text / credits), the INI round-trips, and the
galaxy map draws its icons and fuel ring.  Help is done and its half of the gate
is green (`--help-screen N`, and the self test's 97 checks over the 174 pages);
of the remaining `game_hooks.c` stand-ins only the volume screen is the phase's -
the cursor, the tooltip panel, the screenshot and the dialogue's routing tables
are not.

---

## P9 — The start-up chain (done)

**State: ported** (`src/game/game_startup.c`).  The chain runs: `system_init` ->
`init_game_paths` -> `detect_performance_mode` -> the splash 0x8B and its fades ->
`show_message_by_id(0x39B/0x39C/0x39D)` -> `music_play_with_trigger(0x19, 0)` ->
`init_game_subsystems` -> `save_game("RESTART.DAT")` ->
`shutdown_game_subsystems` -> `main_menu_loop` -> `restore_text_mode`.  The
bodies it is built from are ported by name (`system.c`, `mainpath.c`,
`msgshow.c`, `gfx.c`, `sprite.c`'s graphics half, `video.c`'s mode half,
`files2.c`'s path half, `upanel2.c`, `gwfile.c`'s eviction) - W1 of the ledger is
**0 bodies left**.  New switches: `--no-intro` (tests) and
`--allow-startup-save` (the chain writes RESTART.DAT; by default it does not, so
a run cannot overwrite the retail file the oracle compares against).  The
`--state-save-startup` moment now sits where the DOS `main` writes its file.

**Goal.** The port starts the way the DOS game starts: `main` (0x12D40), not a
driver that jumps into the menu.  Today `run_play` calls `init_game_subsystems`
and `main_menu_loop` directly, so there is no splash, no start-up messages, no
`music_play_with_trigger(0x19)` and no `save_game("RESTART.DAT")` at the moment the
original writes it.

**Sources** (all `../src`, all `equiv.py`-checkable): `system.c` (`system_init`,
`crit_handler_install`/`_restore`, `sound_shutdown`, `game_quit`), `mainpath.c`
(`init_game_paths`, `init_autorun_demo`, `sub_012ff0`, `sub_013000`), `msgshow.c`
(`detect_performance_mode`, `sub_013ba0`), `gfx.c` (`set_graphics_mode`,
`restore_text_mode`, `fade_in_palette`).

**The chain** goes into `src/game/game_startup.c`: `system_init` →
`init_game_paths` → `detect_performance_mode` → `poll_key` →
`ini_get_fallback("TWI")` → `draw_picture_id(0x8B, 2)` + `fade_in_palette` +
`set_timer(0x9C4)` → `fade_out_palette` + `set_timer(0x3E8)` →
`show_message_by_id(0x39B)`/`(0x39C)`/`(0x39D)` with their `set_timer(0x3E8)`
waits → `music_play_with_trigger(0x19, 0)` → `init_game_subsystems` →
`save_game("RESTART.DAT")` → `shutdown_game_subsystems` → `main_menu_loop` →
`restore_text_mode` → `exit_game(0)`.  `--play` runs it; `--no-intro` keeps the
tests fast and headless.

**Gate.** The intro plays before the menu, the music is requested, and the port's
startup save is byte-identical to the retail `RESTART.DAT` (sha256 `C1842734…`) -
which is S2 of `SESSION-START.md` §4a and the oracle's first real acceptance
test.  *The first half is green* (the chain runs, `--allow-startup-save` writes
the file); the file itself is still 22 555 against the retail 22 390: DIAG, FLEE
and GOLB differ, and that is S2.

## P8 — Freeze

**State: the file oracle and the scripted playthrough are done; the soak is
not.**  `--play --script` drives the game's own loop with a player's hand and
prints a frame table a second run repeats (`galaxy 1@1, system 2@5, orbit 1@56,
colony 3@60, pump frames 156`), with a `--state-save-loop` file both runs write
byte for byte (`sha256 84093F9D...3724A6`).
The four defects it found are `STATUS.md`'s traps, and its 2026-11-27 re-pin
found two more in the driver (the pump's private clock, the one-frame click).  The "finish it" pass of the
last session closed the five that made the game feel wrong next to the DOS
build - the intro's ~1 fps (the movie clock is the wall clock now), the missing
time widget (the tooltip engine draws it), the missing voice in the dialogues
(the image's voice flag), the filled band under the dialogue's text (the text
region dispatches on its flags byte) and the silent music (the driver's render,
option B) - and each is a trap in `STATUS.md` with the address it came from.
What is left of P8:

1. **A soak**: `--soak N` (or `--play` with a script walking several systems) for
   a few thousand frames with `--trace`, watching for a crash and for a growing
   colony/fleet/object count.  The `F` records carry mode/day/time/rng/colonies
   today - the fleet and object counts are added with the soak.  One
   `0xC0000374` (heap corruption at teardown, after the state save) was seen
   **once** in the S4 session and never reproduced in 6+ scripted runs; the soak
   is where it would show up if it is real.
2. Run it headless (fast, every round) and **by eye in a window** (once, by
   hand): the intro at its real speed, the clock in the bottom-left corner, a
   spoken dialogue line with its head moving, and the music under it - the four
   things the S4 pass fixed and the only four a headless run cannot hear or see.
   The invocation that matches the user's data layout is
   `--play --data ..\sc3_data --game-dir ..\sc3_game --exe ..\sc3_game\SC3.EXE`.
3. Update `STATUS.md` (numbers, the remaining stand-ins) and `README.md`.
4. Re-measure the reconstruction (`progress.py`) and the port.

**Gate.**  `--soak` green twice with the same seed; the selftest's count and
`ctest` green; a human can play the first hour of the campaign; and the
differential oracle of `portable_docs/ORACLE.md` compares the port with the
**DOS build** for a scripted scenario and reports the divergences it still
has (the port's own repeatability is already established: 40 runs of 40 on
`--melee --loop` and the scripted run above), with every remaining difference
listed as a presentation deviation rather than discovered by a player.

---

## The gate every phase must pass

Same as the project's definition of done (`PORTING.md`), plus the rules learned
the hard way:

1. **`build_win32.bat test`**: 0 warnings, ctest 2/2, `--selftest` 0 failures.
2. **The new subsystem has a test that fails when the code is wrong** - the test
   is written against an independent source (the image's numbers, the Python
   reference, or the original's own assembly), not against the port's output.
3. **Stand-in hygiene**: every call that stops being a stand-in loses its counter;
   every new subsystem that has to stay stubbed gets one.  `game_hooks.h` stays
   the single list of what is missing.
4. **The docs move with the code**: `STATUS.md` (numbers, traps) and `README.md`
   (the module table) are part of the phase, not an afterthought.
5. **Nothing hangs headless**: a driver or a test that reaches a dialog installs
   a script (a chooser or a pump), and `poll_event` keeps its "no pump, no wait"
   rule.
6. **The ledger agrees with the tree**: `py tools/ledger.py --check` green, and
   the files the phase touched have their verdict in `tools/ledger_notes.tsv` -
   a file marked `reviewed` that still has bodies to port fails the check.
7. **The sources are the verified ones**: a ported body comes from `../src`
   (byte identical) or `../src/wip` (`equiv.py`), and every address, table size and
   layout is quoted from `src/names.csv` or `Tools/rebuild/disasm.py`.
   [`SOURCES.md`](SOURCES.md) is the rule; the decompilation under
   `sc3analysis/` is **not** a source, and a session that used it has to say so in
   `STATUS.md`'s traps (P6b did).
8. **The tree stays clean and the tree gets a snapshot**: scratch output goes to
   `build/scratch/` (never beside `CMakeLists.txt`, which is how the docs were
   deleted twice), and the phase ends with a `../milestones/` snapshot
   (`../milestones/README.md` has the two commands).

## Deliberately out of scope

* **Netplay** (`ipx*`, `net*`, `modem*`, `serial*`, ~86 functions + the modem
  screen of the melee setup).  The port plays single-player; a save stays a save.
* **The intro/VQA movies as a feature** (`qmovie.c`'s startup sequence).  P3 gives
  the decoder, so this can be turned on later for free - but it is not on the
  critical path.
* **Byte-exactness of the port.**  The reconstruction tracks that separately; the
  port's contract is behaviour.

## Risk register

| risk | where | mitigation |
|---|---|---|
| the melee object model is wrong | P4 | finish P4's frame dump before P5 starts |
| the `.Q` format is harder than the docs say | P3 | the 94 KB `q_decoder.asm` is the ground truth; a pure decoder test first |
| the voice asset is 276 MB | P2 | stream it, never load it |
| OPL3 music is a project of its own | P2 | the surface answers first, music can stay silent |
| the melee's netplay branches leak in | P6 | single-player only; skip `mmodmwip.c` |
| a phase's test suite gets slow | all | keep the headless paths fast (0.5 s today is the budget) |
