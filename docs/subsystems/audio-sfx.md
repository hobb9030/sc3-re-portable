# Sound effects, the voice bank and the Volume Control screen

This document covers the sound side of the engine: the single `STAR001.VOC` bank with its
50-byte catalogue records and its ADPCM payloads, the `play_sfx(id, loops)` / `sfx_stop`
interface and its volume and looping semantics, the complete table of the interface and
system effect ids `0xF10` … `0xF23` with the call site of every one of them, the five effects
the game preloads for the whole game loop, the four per-class effect ids and the death sound
of all 27 ship classes, the prototype's `Tools\game_sim\sfx.py` with the twelve places it
hooks into gameplay, the two independent audio tracks of the original (OPL music and the
digital Sound Blaster channel) together with the prototype's own software mixer, and finally
the **Volume Control** screen `ui_volume_control` 0x16400 — its panel, its six rows, its
sliders, its keys and its Cancel snapshot.

Markers: `[V]` — taken from the code or the data and verified, `[G]` — hypothesis or
prototype simplification, `[U]` — not established.

> The game's own data is **not** published with this repository. `STAR001.VOC`, the extracted
> `sc3_assets\voice\STAR001.*.wav` samples and the music renders are regenerated locally from
> the reader's own copy of the game (`python harness/prepare.py --voice`).

## 1. The single sound bank: `STAR001.VOC` `[V]`

* **One bank only** — `STAR001.VOC` (276 MB, `DOSBox-X\sc3_run\STAR001.VOC`) holds **both**
  the dialog voice-over and the sound effects.
* The catalogue is `voice_dir` (an array of dword offsets, `voice_count` entries); a record is
  **50 bytes** (`sample_load` 0x657E0):
  `+0` compression flag (0 — the WAV data as is, otherwise ADPCM blocks through
  `adpcm_decode_block`), `+4` data length, `+0x2C … +0x2C+43` — the 44-byte WAV header,
  then the data itself.
* **Unpacked form**: `sc3_assets\voice\STAR001.NNNN.wav`, where **NNNN = id + 1**; format
  22050 Hz, 16 bit, mono. The catalogue holds 3878 records, 3592 were unpacked (286 are
  missing — compressed or empty: they are voice-over only, and **all 113 effect ids the game
  actually uses are present** — verified).
* Addresses and functions were all recovered from the decompilation dump
  (`SC3_analysis\decomp\sc3_decompiled.c` plus `SC3_analysis\data\obj2_full.bin`, data tables
  read directly, call sites visible in the decompiler); no disassembler session was needed.

## 2. Playing an effect: `play_sfx`, `sfx_stop`, preloading `[V]`

**`play_sfx(id, loops)` 0x66370** (95 call sites in 80 functions) takes a `kind = 2` slot
(`audio_slot_prepare` 0x65930 → `sample_load`), sets the volume to `sound_level`
(`DAT_000dc103`, `0 … 0x7F`) and calls `AIL_set_sample_loop_count(slot, loops)`.

* **`loops = 1`** — play once;
* **`loops = 0`** — loop forever (warp, navigation), silenced by `sfx_stop(id)` 0x66700
  (`0xFFFFFFFF` — stop everything, `0xFFFFFFFE` — everything except the voice).

Related calls:

| function | address | what it does |
|---|---|---|
| `sfx_prepare` | 0x66310 | preload one effect slot |
| `sfx_prepare_list` | 0x66330 | preload a list of effects |
| `sfx_duration_ms` | 0x66460 | duration from the RIFF header (needed to wait for the end of a sound, e.g. on ship death) |
| `sfx_stop` | 0x66700 | stop one id, or all (`0xFFFFFFFF` / `0xFFFFFFFE`) |

Enable and volume: `sound_on` (`DAT_000dc100`), `sound_level` (`DAT_000dc103`), and the
**Volume Control** screen `ui_volume_control` 0x16400, which is also where `0xF22` / `0xF23`
are played (§10).

## 3. Interface and system sounds: `0xF10` … `0xF23` `[V]`

| id | file | duration | loops | where in the code | when it sounds |
|---|---|---|---|---|---|
| 0xF10 | `STAR001.3857` | 0.02 s | 1 | `widget1_handle_event` 0x253A0, `ui_widget_run_button` 0x303F0 | **UI button click** (the universal "tick" of sprite buttons) |
| 0xF11 | `STAR001.3858` | 1.28 s | 1 | `galaxy_map_handle_event` 0x20BC0 (after `fleet_enter_system`) | a fleet jumping to another system from the quadrant map |
| 0xF12 | `STAR001.3859` | 3.30 s | — | **no call sites** [U] | (long sound with no static reference — reserve / cut-scene) |
| 0xF13 | `STAR001.3860` | 1.14 s | **0** | `system_view_sfx_start` 0x21E00 (2 calls) | **warp transition / flight start** on the system screen (loop while the animation runs) |
| 0xF14 | `STAR001.3861` | 0.39 s | 1 | `fleet_enter_system` 0x2BE70 | a **hostile** fleet (`cls == 2`) entered the **current** system (`param_2 == DAT_000b4850`) — "we have been detected / they are coming" |
| 0xF15 | `STAR001.3862` | 0.28 s | 1 | `race_dialog_start` 0x56460 | dialog start: node inside **0x47B … 0x557** |
| 0xF16 | `STAR001.3863` | 0.25 s | 1 | `race_dialog_start` 0x56460 | dialog start, "text only" (`dialog_text_only` branch, topic ICOM 0x0B) |
| 0xF17 | `STAR001.3864` | 0.37 s | 1 | `race_dialog_start` 0x56460 | dialog start with a node **outside** 0x47B … 0x557 |
| 0xF18 | `STAR001.3865` | 0.14 s | 1 | `FUN_000192b0` (after a click on the surface), `orbit_action_click` 0x1CE60 | **click on the planet surface** (placing a pod; the second call is in front of the dig-site panel) |
| 0xF19 | `STAR001.3866` | 1.55 s | 1 | `orbit_view_handle_event` 0x194D0 (`case 8`, 2 calls) | **landing a colonist** from the landing panel (the pod is spent) |
| 0xF1A | `STAR001.3867` | 0.66 s | 1 | `digsite_collect` 0x28210, `colony_collect_research` 0x2DD20, `colony_collect_stored_object` 0x2DD70 | **an item is obtained** (collected from a colony or a dig site) |
| 0xF1B | `STAR001.3868` | 5.99 s | 1 | `colony_run_action` 0x2E2F0 | colony event: **the Star Base built a ship** (long sound — "production") |
| 0xF1C | `STAR001.3869` | 0.71 s | 1 | `colony_view_handle_event` 0x18310 | **click on a facility icon** in the colony (`colony_select_facility`) |
| 0xF1D | `STAR001.3870` | 1.01 s | **0** | `melee_fleet_list_navigate` 0x39A50 (+ `sfx_stop(0xF1D)`) | scrolling the fleet list in Hyper Melee (loop while it spins) |
| 0xF1E | `STAR001.3871` | 0.96 s | 1 | `fleet_roster_add_ship` 0x392F0, `melee_launch_next_ship` 0x44F50 | **a new ship** in the list / a ship launched into battle |
| 0xF1F | `STAR001.3872` | 0.26 s | 1 | `fleet_ship_slot_grab` 0x38E80 (`param_4 != 0`) | **grabbing a ship** out of a fleet slot |
| 0xF20 | `STAR001.3873` | 1.41 s | 1 | `ship_update_movement` 0x46FD0 | **a ship warping** in battle (`ship_warp_update`) |
| 0xF21 | `STAR001.3874` | 0.47 s | 1 | `object_assign_to_planet` 0x29B30 | **an artifact sent to a colony** (already implemented) |
| 0xF22 | `STAR001.3875` | 0.01 s | 1 | `ui_confirm_yes_no` 0x171B0, `ui_select_from_list` 0x176A0, `ui_input_name_dialog` 0x17A40, `ui_volume_control` 0x16400 | **confirmation in a modal window** (Yes/No, select from list, name input) |
| 0xF23 | `STAR001.3876` | 0.01 s | 1 | `ui_volume_control` 0x16400 | **volume slider step** |

**How `race_dialog_start` picks its sound** `[V]` (0x56460, decompiler lines 62288–62312): if
the topic has `dialog_text_only = 1` (ICOM, topic 0x0B) the sound is **0xF16**; otherwise a
node `0x47B ≤ node ≤ 0x557` gives **0xF15**, and anything else gives **0xF17**. So every verb
dialog (`docs/subsystems/artifact-verbs.md`: nodes 0x4AB … 0x550) plays **0xF15**.

## 4. Sounds preloaded for the whole game loop `[V]`

`game_frame_update` 0x2EAA0 → `sfx_prepare_list(&DAT_000C130C, 5)`; the table holds
**0xE76, 0xE77, 0xE78, 0xE79, 0xE7A** (files `STAR001.3703 … 3707`, 0.13 / 0.27 / 0.56 /
1.16 / 1.66 s). Only two of them have static call sites: **0xE76** (entering battle —
`encounter_run_melee` 0x14FD0 and `FUN_0004d1c0`, the battle interface) and **0xE7A** (ship
explosion — `ship_start_explosion` 0x47670). 0xE77 … 0xE79 have no static call sites [U]:
they are preloaded "just in case" or played through dynamic ids.

## 5. Battle: the sounds inside the ship class records `[V]`

A class record is `(&PTR_DAT_000C1218)[class]` → a 89-byte record; `+0x4B … +0x4F` are five
sprite-set indices, **`+0x50 … +0x56` are four effect ids**, **`+0x58` is the death sound**.
`melee_spawn_ship` 0x47710 preloads them (`sfx_prepare_list(shipdef+0x50, 4)`).

Where they are played:

| function | id | what it is |
|---|---|---|
| `ship_update_weapons` 0x47130 | `shipdef+0x50` | the ship's **shot** |
| `ship_death_sequence` 0x47490 | `shipdef+0x58` | **death** (waits `sfx_duration_ms`, then `sfx_stop(0xFFFFFFFE)`) |
| `ship_start_explosion` 0x47670 | **0xE7A** | explosion |
| `ship_on_hit` 0x471F0 | dynamic | hit (id comes from the handler) |
| `ship_update_movement` 0x46FD0 | **0xF20** | warp |
| `encounter_run_melee` 0x14FD0 | **0xE76** | entering battle |
| `melee_launch_next_ship` 0x44F50 | **0xF1E** + `sfx_stop(0xFFFFFFFF)` | launching a ship |
| `melee_fleet_list_navigate` 0x39A50 | **0xF1D** (loop) + `sfx_stop(0xF1D)` | scrolling the list |
| `fleet_ship_slot_grab` 0x38E80 | **0xF1F** | grabbing a ship out of a slot |
| `fleet_roster_add_ship` 0x392F0 | **0xF1E** | adding to the roster |

Table by class (ids, duration in brackets; "—" — the field is 0):

| class | label | +0x50 / +0x52 / +0x54 / +0x56 (shot and specials) | death +0x58 |
|---|---|---|---|
| 0 | Ariloulaleelay | 3707 (0.14) / — / 3708 (1.64) / — | 3800 (2.88) |
| 1 | Chmmr | 3709 (0.90) / — / 3710 (0.22) / — | 3801 (4.53) |
| 2 | Clairconctlar | 3711 (0.86) / — / 3712 (4.87) / 3714 (0.34) | 3802 (9.89) |
| 3 | Colony | 3720 (0.08) / — / 3715 (0.23) / — | 3803 (4.99) |
| 4 | Daktaklakpak | 3716 (0.45) / 3717 (1.57) / 3718 (1.02) / 3719 (1.12) | 3804 (6.94) |
| 5 | Doog | 3720 (0.08) / — / 3721 (2.82) / — | 3805 (6.96) |
| 6 | Exquivan | 3723 (0.50) / — / 3724 (1.00) / — | 3806 (8.91) |
| 7 | Harika/Yorn | 3725 (1.00) / — / 3727 (1.51) / 3728 (0.94) | 3807 (5.05) |
| 8 | Herald | 3729 (0.85) / — / 3730 (0.80) / — | 3808 (4.16) |
| 9 | Human | 3731 (2.05) / — / 3732 (0.41) / — | 3809 (2.70) |
| 10 | Ur-Quan Kohr-Ah | 3733 (1.45) / — / 3734 (1.29) / — | 3810 (7.18) |
| 11 | K'tang | 3735 (0.88) / — / 3736 (0.60) / 3737 (0.70) | 3811 (6.85) |
| 12 | LK | 3738 (0.14) / — / 3739 (0.86) / — | 3812 (3.97) |
| 13 | Mycon | 3740 (3.78) / — / 3741 (1.55) / — | 3813 (3.60) |
| 14 | Orz | 3743 (0.82) / — / 3744 (0.46) / 3747 (1.54) | 3814 (3.96) |
| 15 | Owa | 3752 (0.96) / — / 3754 (1.33) / 3755 (2.54) | 3815 (5.17) |
| 16 | Pkunk | 3756 (0.16) / — / — / 3757 (2.11) | 3816 (3.12) |
| 17 | Ploxis | 3771 (0.76) / — / 3772 (1.58) / 3773 (0.30) | 3817 (4.48) |
| 18 | Spathi | 3774 (0.16) / — / 3775 (0.20) / — | 3818 (3.04) |
| 19 | Syreen | 3776 (0.65) / — / 3777 (1.44) / — | 3819 (5.71) |
| 20 | Ur-Quan Kzer-Za | 3779 (1.37) / 3781 (0.08) / 3780 (1.35) / 3782 (0.15) | 3820 (4.64) |
| 21 | Utwig | 3783 (3.11) / — / 3784 (0.47) / — | 3821 (5.50) |
| 22 | Vux | 3785 (0.34) / — / 3786 (0.12) / 3787 (0.18) | 3822 (3.72) |
| 23 | Vyro-Ingo | 3788 (1.89) / — / 3790 (0.79) / 3791 (5.48) | 3823 (5.31) |
| 24 | Xchagger | 3794 (0.15) / — / 3795 (0.99) / 3796 (0.93) | 3824 (4.38) |
| 25 | Mycon (2nd) | 3740 (3.78) / — / 3741 (1.55) / — | 3825 (3.60) |
| 26 | Colony (2nd) | 3720 (0.08) / — / 3715 (0.23) / — | 3826 (4.48) |

Classes 27/28 are empty in the table (`0xFFFFFFFF` / `0`).

## 6. What of this the prototype needs `[V]/[G]`

The prototype started with only the queue `sfx(sound_id)` → `world.sounds` (which nothing
played) and a single real call: `obj_assign_to_planet` → **0xF21**. There was no playback at
all. The plan was to place twelve `world.sfx(id)` calls; this is the mapping of every id onto
a place in the prototype:

| id | our place | status |
|---|---|---|
| 0xF10 | clicks of sprite buttons: command panel (`App.command_bar`), station/transfer panel buttons, menus, Settings | **add** |
| 0xF11 | inter-system flight from the map | not applicable [U]: in the prototype a fleet only flies inside its system |
| 0xF13 | `App.send_fleet_to` (flight start) | **add** |
| 0xF14 | a hostile fleet (`cls == 2`) appearing in the current system (`world.spawn_hostile_fleet` / event 0x12960) | **add** |
| 0xF15 | `App.start_verb_dialog` (verb nodes 0x4AB … 0x550) | **add** |
| 0xF16 | `App.start_icom` (topic 0x0B, text-only) | **add** |
| 0xF17 | `App.start_dialog` (first contact; nodes 1108/1113/1107 — outside 0x47B … 0x557) | **add** |
| 0xF18 | `App.orbit_surface_click` (placing a pod on the surface) | **add** |
| 0xF19 | landing panel: OK → `colony_create` | **add** |
| 0xF1A | `economy.collect_all` and the completion of digging | **add** |
| 0xF1B | `economy` — the Star Base built a ship | **add** |
| 0xF1C | `App.click_colony` (click on a facility icon) | **add** |
| 0xF1D … 0xF20, 0xE76, 0xE7A | Hyper Melee / battle (`melee.py`, `prebattle.py`, `battle.py`) | [U]: our battle is a simplified model; sounds follow the table in §5 |
| 0xF21 | `world.obj_assign_to_planet` | **already there** |
| 0xF22 | modal text window (`show_text_window`) and any Yes/No | **add** |

## 7. The prototype player: `Tools\game_sim\sfx.py` `[V]/[G]`

The module design:

* `path(id)` → `sc3_assets\voice\STAR001.{id+1:04d}.wav`, `exists(id)`, `duration(id)`,
  `SOUND_IDS` (the table of §3, used for the self-checks);
* `play(id, loops=1)` through pluggable backends: `WinsoundBackend`
  (`winsound.PlaySound(cached_bytes, SND_MEMORY|SND_ASYNC|SND_NOSTOP)` — it does not silence
  the music; `SND_LOOP` when `loops = 0`) and `NullBackend` for `--shot` / `--selftest`;
* analogues of `sound_on` / `sound_level` (an `enabled` flag; volume is [G] — `winsound`
  cannot do it);
* data tables: `SYSTEM_SOUNDS` (20 ids with captions), `PRELOAD_SOUNDS` (0xE76 … 0xE7A),
  `SHIP_SOUNDS` (27 classes × 4 ids + the death sound), `ship_sound(class_id, slot)` — the id
  from `SHIP_SOUNDS` (`slot` 0 … 3 = `shipdef+0x50 … +0x56`, `slot` 4 = `+0x58`, death);
* a `log` of `(id, loops)` pairs and a `--play <id>` command line.

Commands: `py Tools\game_sim\sfx.py --selftest` (three checks: the game's **114 ids** —
20 system + 5 preloaded + 94 class ids — all have a WAV; the durations of 19 system sounds
match the table of §3; the player log is correct for `loops = 0` and `loops = 1`) and
`py Tools\game_sim\sfx.py --play <id>`.

Integration: `World.on_sfx` is the hook — `sfx(id, loops=1)` appends to the `sounds` log (read
by the tests) and, when a player is attached, hands the id and the loop count to `Sfx.play`;
`App.sfx`; `gui()` builds `Sfx(...)` and attaches `world.on_sfx`. In the GUI the sound is real,
while in the tests ids are only accumulated (the `NullBackend`). Playback is switched off by
constructing `Sfx` with `enabled=False`, by using the `NullBackend`, or from the Volume Control
screen's `Sound On/Off` row, which toggles `sfx.enabled` — there is no separate command-line flag.

## 8. Where the ids ended up in the prototype `[V]`

| file | what was added |
|---|---|
| `Tools\game_sim\sfx.py` | the whole player above (`path`, `duration`, `SYSTEM_SOUNDS` / `PRELOAD_SOUNDS` / `SHIP_SOUNDS`, `Sfx.play`, both backends, `--selftest`, `--play`) |
| `world.py` | `World.on_sfx` hook and `sfx(id, loops=1)` with the loop count passed through |
| `app.py` | `self.sfx`; wiring in `gui()`; calls: **0xF10** (command-panel click and station-panel buttons), **0xF13** (`send_fleet_to` — flight start, [G] without a loop), **0xF14** (a hostile fleet entering the current system), **0xF15/0xF17** (`start_verb_dialog`, by the node range 0x47B … 0x557), **0xF17** (`start_dialog` — first contact / encounter), **0xF16** (`start_icom`), **0xF18** (`orbit_surface_click` — placing a pod), **0xF19** (`open_create_colony` — landing a colonist), **0xF22** (closing a modal text window); all `BT.Battle(sfx=self.world.sfx)` constructions; the Hyper Melee menu item click → **0xF10** |
| `economy.py` | **0xF1C** when the selected facility changes (`pick_action`, event `0x40`); 0xF1A / 0xF1B were already in the collection and ship-building paths |
| `battle.py` | a `race` field on `Ship` (class id; the demo uses 9 and 4), `Battle(sfx=…)`; sounds: **0xE76** — entering battle, **`shipdef+0x50`** — shot, **0xE7A** — explosion, **`shipdef+0x58`** — death |

Acceptance trail (numbers are the ones the harness reported): the `sfx` self-test has **3
checks** and covers the 114 ids; the "sounds" block of `app.py --selftest` went **51 → 52**
(pod → 0xF18, button → 0xF10, flight start → 0xF13, arrival → 0xF14, verb dialog → 0xF15,
ICOM → 0xF16, first contact → 0xF17, closing the modal window → 0xF22, and the `NullBackend`
player records id and loop count), then **52 → 53** for the battle block (entering battle
0xE76 = 3702; class 9 shot → **3731**, 2.05 s; class 4 shot → **3716**, 0.45 s; ship death →
**0xE7A** = 3706 plus **3804**, 6.94 s, Daktaklakpak). Reference frames did not regress,
`intro_sim` 24/24, `plasma` 5/5, GUI smoke orbit/system/colony/battle/prebattle/hyper_melee
exit 0.

### 8.1 Correction: 0xF14 means "a hostile fleet entered the system", not arrival `[V]`

A user report: arriving at an **empty planet** (no colony, no ships, no dialog) played 0xF14 —
the very sound that in the game means "an enemy fleet entered the system" (K'tang /
Daktaklakpak incoming). The cause: the sound had been attached to `App.fleet_arrive` (the
arrival of one's own fleet), while in the EXE it lives in `fleet_enter_system` 0x2BE70 under
`fleet[+0x11] == 2 && param_2 == DAT_000b4850` — a **hostile** fleet and the **current**
system; `fleet_arrive` 0x2C930 plays no sounds at all.

What changed:

* `fleet_arrive` plays no sound any more (the arrival of one's own fleet is silent);
* `App.advance` watches the hostile fleets (`cls == 2`) of the current system: a new id →
  **0xF14** plus a log entry "hostile fleet detected"; already seen ids (`_hostiles_seen`) do
  not repeat;
* `world.spawn_hostile_fleet(race, count)` creates the fleet (`FUN_00012960`: 12 ships of type
  0x11, `cls = 2`) in the current system; the Jettison event 0x12960 now really creates it
  (it used to be a stub), and on the next tick 0xF14 sounds — as in the game.

Acceptance: `--selftest` (the "sounds" block) — "arrival is silent" (empty planet 462:
`world.sounds` is empty) and "hostile fleet" (after `spawn_hostile_fleet` + one tick → 0xF14);
manual check: Jettison at planet 0x3F5 → fleet 98 of 12 ships → mixer slot (3860, 1).

Still missing on the battle side [U]: the hit sound (`ship_on_hit`, a dynamic id), ship warp
(0xF20), fleet-list scrolling (0xF1D, loop) and grabbing a ship from a slot (0xF1F) — the
prototype has none of these mechanics (the battle is a simplified model and there is no fleet
list inside a battle).

## 9. Music and effects at the same time: the mixer `[V]`

**How the original does it.** Two independent paths:

| path | through what | controlled by |
|---|---|---|
| **music** | OPL2/OPL3 (FM chip), registers written by the `SBLASTER.MDI` driver from XMI data | `music_level` (`DAT_000dc102`), `music_on` |
| **effects and voice** | the digital Sound Blaster channel: AIL mixes up to **32 sample slots** taken from `STAR001.VOC` | `sound_level` (`DAT_000dc103`), `sound_on`, `sfx_stop` 0x66700 |

The game has a mixer only for the digital path (`AIL_*`: alloc/init/volume/set_sample_file/
loop/start); the FM output is summed in hardware — that is why music and a shot sound play
together.

**Why the prototype was silent at first.** Both paths are already PCM for us
(`sc3_assets\music\opl\driver\seq_NN_driver.wav` — 49716 Hz, stereo, 16 bit; effects —
`STAR001.*.wav` 22050 Hz, mono), but `winsound.PlaySound` is **not a mixer but a single
stream**: the music occupied the channel with a loop and the effects with `SND_NOSTOP` were
dropped by Windows.

**Variants considered:**

| variant | idea | + | − |
|---|---|---|---|
| A | music through `winsound`, effects through `winmm waveOut` (one handle per sound) — the OS mixes | ~120 lines, sound immediately | volumes/loops/32 slots by hand; no shared synchronisation |
| **B** | **own mixer**: one `waveOut` output carrying the sum of music and effects (numpy) | behaves like AIL: simultaneity, overlaps, loops, volumes | ~300 lines: a thread, a resampler, a cache |
| C | like B, but the music is "live" OPL (`Tools\opl3\sc3opl.dll`, Nuked-OPL3 + `driver_emu.py`) | full authenticity (FM chip and DAC, `music_level`, attenuation) | an additional OPL thread and tick synchronisation |

**Variant B was built** (`Tools\game_sim\mixer.py`):

* output **44100 Hz, stereo, 16 bit**, block of 1024 frames (~23 ms), 3 buffers, a writer
  thread (`waveOut` through `ctypes`; shared mode, so the OS mixes with other applications);
* **music** — one channel: `load_music(path, loop)`, `music_level` (0 … 0x7F), pause,
  resampling 49716 → 44100; **effects** — up to **32 slots** (`sound_level`, `loops = 0` —
  an endless loop until `stop_effects(id)`, like `AIL_set_sample_loop_count`), resampling
  22050 → 44100;
* a cache of decoded WAV data (`load_wav`), a `log` (id, loops) and `mixed_frames` for the
  checks;
* the attachment point for "live" OPL (variant C) is the music source in `Mixer._mix_music`;
* backends: `sfx.MixerBackend` (effects; the id is recovered from the file name
  `STAR001.{id+1}.wav`) and `music.MixerBackend` (music); `gui()` brings up `Mixer` +
  `WinmmOutput` and closes the thread on exit; with no device present there is a silent
  fallback (as in `--selftest` / `--shot`).

Acceptance: `py Tools\game_sim\mixer.py --selftest` — **4 of 4** (silence = 0; effect 0xF18
gives a peak of 20889 and stays in its slot; `loops = 0` keeps the slot after 10 blocks and
`sfx_stop` releases it; music and an effect together give a joint peak of 21168 —
simultaneity). `--selftest` went **53 → 54** with a "mixer" block (a pod puts 0xF18 into a
mixer slot through `world.sfx` → `sfx.MixerBackend`, music is loaded into the mixer channel,
the sum is non-zero, loop and `sfx_stop` work). Live check: `waveOut` opened
(`WinmmOutput.ok = True`) and in 1.2 s rendered **54 272 frames** of music with an effect; GUI
smoke orbit/battle/colony/icom exit 0; reference frames did not regress.

## 10. The Volume Control screen `ui_volume_control` 0x16400 `[V]`

1568 bytes, 32 called functions.

### 10.1 Layout `[V]`

| element | value |
|---|---|
| full-screen mode | `interface_enter_fullscreen(0)` — a grey screen (`set_color(0x1a)`) |
| title | `ui_draw_panel_title("Volume Control")` |
| panel | `capture_rect(&local_64, 0xd2, 0x78, 0x1ad, 0x117)` → **(210,120)-(429,279)** |
| rows | `DAT_000af040`, a 6-byte record `{char *label; u8 enable; u8 volume}`, y step `DAT_00115430·2 = 12`, first row `y = 0x78` |
| caption | `sprintf("%s %s", label, enabled ? "On" : "Off")` at `(0xd2, y)`, `draw_text_shadowed((row != sel) + 0xE, …)` |
| bars | `ui_draw_slider(0x122, y+1, 0x1a3, y+5, enabled, volume)` — rows 0 … 2 only |

The rows (read from `obj2`, `SC3_analysis\data\obj2_full.bin` at VA `0xaf040`):

| # | caption (as in the EXE) | On/Off | bar | value in the table |
|---|---|---|---|---|
| 0 | `Music` | yes | yes | enable 1, volume **0x7F** |
| 1 | `Sound` | yes | yes | enable 1, volume **0x7F** |
| 2 | `Voice` | yes | yes | enable 1, volume **0x7F** |
| 3 | `Text with Voice,` (with a trailing comma in the string) | yes | no | enable 1 |
| 4 | `OK` | no | no | — |
| 5 | `Cancel` | no | no | — |

### 10.2 Behaviour `[V]`

* **Keys** (`ui_get_event(0xF, …)`): `Esc` `0x1b` — exit; `Enter` `0xd` — toggle On/Off
  (rows 0 … 3); on `OK` — apply and leave; on `Cancel` — restore the saved values
  (`LAB_00016987`: `music_enable/sound_enable/voice_enable/dialog_text_mode_set` plus
  `set_music_volume/set_sound_volume/set_voice_volume` from the snapshot
  `local_1c/28/24/20/2c/2b/2a`); `←` `0x14b` / `→` `0x14d` — volume ±**0x0D** (13) for rows
  0 … 2 and only when `enabled`; `↑` `0x148` / `↓` `0x150` — select row `0 … 5` cyclically;
  `0x1ff` — `save_screenshot_pcx`.
* **Click**: on a bar (`x ≥ 0x122`) the volume becomes `x − 0x122` clamped to `0 … 0x7F`, with
  the sound **0xF23**; off the bars — the sound **0xF22** and the selection is cleared
  (`sel = -1`); a click on `OK`/`Cancel` performs the corresponding action.
* `sel < 0` (nothing selected) also gives 0xF22.
* Volume is applied immediately: `set_music_volume` → the music channel, `set_sound_volume` →
  the effects, `set_voice_volume` — a separate voice-over channel.

## 11. Volume Control in the prototype `[V]`

`Tools\game_sim\volume.py`:

* geometry `PANEL = (0xD2, 0x78, 0x1AD, 0x117)`, `ROW_Y0 = 0x78`, `ROW_STEP = 12`,
  `SLIDER_X1/X2 = 0x122/0x1A3`, `MAX_VOLUME = 0x7F`, `VOLUME_STEP = 0x0D`, `ROWS` — the six
  captions;
* `row_at(x, y)` — the row under a point; `volume_at(x)` — the volume for an x;
* class `VolumeControl`: selected row, `volume[0..2]`, `enabled[0..3]`, `text`; `label(i)`
  ("Music On" / "OK"), `toggle`, `adjust(±13)`, `set_volume`, `move`, `apply`, `cancel` (the
  snapshot for Cancel, like `local_1c…2a` in the game);
* `render(scr, state, ui)` — the panel frame, the title, the six rows (the selected one in
  colour `0xE`, the others `0xF`) and three bars (filled by value; a disabled one is empty).

`Tools\game_sim\app.py`:

* `open_volume()` — Settings → `Configure` (item 2): initial values come from the mixer
  (`music_level`, `sound_level`), `voice = 0x7F`, the text option from `App.text_mode`;
* `close_volume(apply=True)` — `OK`: `mixer.set_music_level` / `set_sound_level`, `sfx.enabled`;
  `Cancel`: the values are rolled back and the mixer is not touched; the screen returns to
  `settings`;
* `volume_click` / `volume_key` — clicks on bars/rows and the keys (Enter/Esc/±13/rows);
  sounds `0xF22` (off the bars, toggling) and `0xF23` (bar, volume step);
* the `volume` screen in `draw()` (`draw_volume`: grey background `ST.C_GRAY` +
  `volume.render`);
* in the GUI `on_key` handler the arrows are recoded for this screen into
  `\x00up/\x00down/\x00left/\x00right` (Tk gives arrows no `event.char`);
* CLI: `--screen volume [--volume-row N]` — one frame of the screen.

Game function ↔ prototype mapping:

| EXE | prototype |
|---|---|
| `set_music_volume` / `music_enable` | `mixer.set_music_level`, `enabled[0]` |
| `set_sound_volume` / `sound_enable` | `mixer.set_sound_level`, `sfx.enabled` |
| `set_voice_volume` / `voice_enable` | stored (`voice`); there is no separate voice channel |
| `dialog_text_mode_set` | `App.text_mode` (so far only stored) |

## 12. Checks `[V]`

* `py Tools\game_sim\app.py --selftest` — **57 of 57** (56 → 57 with the "Volume Control"
  block). The block checks: opening from Settings (item "Configure", starting levels from the
  mixer), the six captions (`Music On` … `OK`/`Cancel`), the rendering of the frame (several
  thousand non-empty pixels), `↓` (row), `→` (+0x0D), `Enter` (On → Off), a click on the
  Music bar → 60 and the sound `0xF23`, `Cancel` (the mixer is untouched), `OK`
  (`music_level` = 40).
* Frame: `--screen volume --shot` — 640×480, 35 373 pixels off grey; GUI smoke
  `--screen volume --smoke 500` — exit 0.
* Screen reference frames did not regress (Volume Control is a modal screen and is not part of
  them).

## 13. Open points `[U]/[G]`

1. **0xE77, 0xE78, 0xE79** are preloaded but have no static `play_sfx` call site [U]: they are
   either played through dynamic ids or left over from cut scenes.
2. **0xF12** (3.30 s) — the file exists, no call sites [U].
3. **[U] `ship_on_hit`**: the hit id comes from a dynamic handler, not from the class record;
   the exact rule has not been worked out.
4. **Mixing in the prototype**: `winsound` is a single channel (`SND_ASYNC` replaces the
   sound), so music and an effect compete; the alternatives were `SND_NOSTOP` (the effect is
   skipped when the channel is busy) or muting the music while an effect plays [G]. A real mix
   needs `sounddevice`/`pygame` (not available in the environment) — hence the own mixer of
   §9.
5. Effect volume (`sound_level`) and the Volume Control settings were not modelled in the
   prototype at first [G]; they are now (§11).
6. **[G]** The slider colours (`C_FILL = 0x0C`, `C_TRACK = 8`) were picked by hand; the exact
   palette of `ui_draw_slider` was not taken from the EXE.
7. **[G]** Panel frame: in the game the background is captured by `capture_rect` and restored
   on close; the prototype draws the whole frame, so the background is simply black.
8. **[U]** `voice_volume` / `voice_enable` do not affect sound in the prototype: dialog
   voice-over goes through `sfx` / the mixer with no separate channel, and
   `dialog_text_mode` (text together with voice) is only stored.
9. **[U]** `0x1ff` (the `save_screenshot_pcx` screenshot) is not implemented.
