# The Jettison story chain: message scenes, the interface stack and day-based scheduling

This document takes the story chain around the Jettison verb apart completely: what
`show_message_by_id` 0x13D20 really is (a **Q-movie with its voice-over**, not a text window),
how the `interface_*` stack pauses and resumes the world, how the music is faded out and back,
how the movie viewport is set, the whole event chain
`0x12960 → 0x12AF0/0x12B10 → 0x12BE0 → 0x12900/0x12C90/0x121A0/0x12CD0`, the fleet handlers
behind it, the two endings (credits or game over), and the fact that the schedule is measured
in **game days** (not ticks). It closes with the prototype implementation and the acceptance
run.

Markers: `[V]` — taken from the code or the data and verified, `[G]` — hypothesis or
prototype simplification, `[U]` — not established.

> Neither the game's `.Q` movies nor the extracted voice-over WAVs are published with this
> repository: `sc3_data\Q\STAR*.Q` and `sc3_assets\voice\STAR001.*.wav` are regenerated
> locally from the reader's own copy of the game (`python harness/prepare.py`).

## 1. The key discovery: a "message" is a movie `[V]`

`show_message_by_id(id)` 0x13D20 is **not text** — it plays a Q-movie with its narration:

```c
uVar3 = 0;                                  /* id → voice from the table DAT_00013a90 (24 records) */
FUN_00013ba0(param_1, 0, uVar3, 1);
```

`FUN_00013ba0(id, limit, voice, flag)` 0x13BA0:

```c
puVar2 = build_asset_path(4, id);       /* kind 4 → extension "Q", prefix "STAR" */
iVar3  = q_movie_open(puVar2, 0);       /* 0x1A-byte header, magic 0x6839 */
... clear_screen(0); present_screen_cursor();
if (param_3 != 0) sfx_prepare(param_3); /* preload the narration into a slot */
do { q_movie_render_frame(); q_frame_commit();
     q_movie_sync_frame(fps, param_4);  /* pause 1000/fps ms */
     if (param_3 && !bVar1) { bVar1 = true; play_sfx(param_3, 1); }
     if ((limit && limit < frames) || frames < 1) break;
     iVar3 = poll_event();              /* any input aborts the movie early */
} while (iVar3 == 0);
sfx_stop(param_3); q_movie_close();
```

* `build_asset_path(kind, id)` = `sprintf("%s%03d.%s", "STAR", id, ext[kind])` →
  `STAR%03d.Q` (`kind = 4`); the files live in `sc3_data\Q\`.
* The table `DAT_00013A90` (96 bytes in obj1 at VA `0x13A90`) holds 24 pairs
  `{u16 movie id, u16 voice id}`, movie ids 0x385 … 0x39D (901 … 925, without 908) → voice
  ids 0x0EF3 … 0x0F0B. It is the **same** table the intro player uses
  (`Tools\intro_sim\movie.py`: `NARRATION_TABLE = 0x13A90`, `narration_path`).
* Voice → WAV by the already accepted prototype rule:
  `sc3_assets\voice\STAR001.{voice+1:04d}.wav`.
* Movie and narration are synchronous by duration (checked: 921 — 5.2 s / 5.24 s; 922 —
  6.0 s / 6.16 s).

Conclusion: a "story scene" is implementable **on components that already exist** — the
decoder and the narrations come from `Tools\intro_sim\movie.py` (`info`, `iter_frames`,
`palette_rgb`, `narration_path`) plus `intro_sim.Stream` (frame cache, deltas `op 11`); sound
comes from the mixer (`mixer.play_path`) and/or its music channel; output goes through
`pics.Screen` (`set_palette` plus writes of the palette indices).

## 2. Scene plumbing: the interface stack and the music `[V]`

| element | address | what it does |
|---|---|---|
| `interface_push(param)` | 0x14630 | `interface_depth++`; on the first entry: `draw_end`, `interface_redraw([0x100,0,ticks])`, `interface_mode = 0`, **`clock_pause()`** |
| `interface_pop()` | 0x146C0 | `interface_depth--`; at zero: `draw_begin`, restore the mode, `interface_redraw([0x80,0,ticks])`, **`clock_resume()`** |
| `interface_is_running()` | 0x14920 | the `interface_running` flag (is the main interface loop alive) |
| `interface_stop()` | 0x14930 | `interface_running = 0` — **return to the main menu** (end of the game) |
| `FUN_00013cb0` | 0x13CB0 | music to 0 over **2000 ms** (`music_set_sequence_volume(-2, 0, 2000)`), pause **1000 ms**, `fade_out_palette`, `poll_input_event` |
| `FUN_00013cf0` | 0x13CF0 | music back to **0x7F** over 1000 ms, pause 1000 ms, arrow cursor |
| `FUN_000619b0(ms)` | 0x619B0 | busy wait for `ms` milliseconds (`get_ticks`) |
| `set_viewport(x, y)` | 0x60410 | the movie output window: `q_viewport = get_pixel_addr(x, y)`, bounds `y … y+0x1DF` |

The prototype already had `clock_pause`/`clock_resume`, `music` (with `credits_begin()` — a
2-second fade, as in `FUN_00013cb0`) and `mixer.set_music_level` (a step change — a ramp is
needed for "over 2000 ms"). The `interface_*` stack was missing (only mentioned in comments);
`interface_depth` and `interface_running` had to be introduced.

## 3. The resources of the chain `[V]`

| id | movie | size | frames | s | voice |
|---|---|---|---|---|---|
| 0x390 | `STAR912.Q` | 640×480 | 173 | 17.3 | `STAR001.3839.wav` (17.41 s) |
| 0x391 | `STAR913.Q` | 640×480 | 235 | 23.5 | `STAR001.3840.wav` (23.63 s) |
| 0x393 | `STAR915.Q` | 640×480 | 315 | 31.5 | `STAR001.3842.wav` (31.62 s) |
| 0x394 | `STAR916.Q` | 640×480 | 190 | 19.0 | `STAR001.3843.wav` (19.12 s) |
| 0x396 | `STAR918.Q` | 640×480 | 115 | 11.5 | `STAR001.3845.wav` (11.68 s) |
| 0x399 | `STAR921.Q` | 640×320 | 52 | 5.2 | `STAR001.3848.wav` (5.24 s) |
| 0x39A | `STAR922.Q` | 640×320 | 60 | 6.0 | `STAR001.3849.wav` (6.16 s) |

The frame rate is 10 fps (`byte +0x10` of the header; `q_movie_sync_frame` waits `1000/fps`
ms). 921 and 922 are 640×320 — that is why Jettison calls `set_viewport(0, 0x50)`: the movie
is drawn from y=80.

## 4. The full chain `[V]`

```text
artifact_jettison 0x2AE80 (mode 1), label conditions: object['S'][+0x0A] > 99 && DAT_000b4852 == 0x3F5
├─ object_mark_used('S')                              the Containment Grid is consumed
├─ interface_push(...)                                the world pauses
├─ encounter_start_dialog(1, …)                       fleet 1: side != 0 → dialog with the race of fleet 1
│    └─ race_dialog_start(race 0x15, 0xFFFF)          { 0x15 → 0x14: the Ploxis dialog slot }
├─ if interface_is_running():                         the scene plays only if the dialog started
│    ├─ FUN_00013cb0()                                music to 0 (2 s) + 1 s
│    ├─ set_viewport(0, 0x50)
│    ├─ show_message_by_id(0x399)                     STAR921.Q + 3848.wav  (5.2 s)
│    ├─ show_message_by_id(0x39A)                     STAR922.Q + 3849.wav  (6.0 s)
│    ├─ FUN_00013cf0()                                music back
│    └─ queue_schedule_event(0x12960, 5)              +5 DAYS
└─ interface_pop()

FUN_00012960 (event, +5 days)
├─ fleet_create(0x2A6, side 1)  + 12 × fleet_add_ship(0x11, -1)   crew 16
├─ fleet_set_side(fleet, 1) … (already in create), fleet_set_flag(0x200)
├─ fleet_enter_system(fleet, DAT_000b4850)            the current system
├─ fleet_hold(fleet, 0)   sets handlers: fleet_set_handlers(fleet, 0, FUN_00012a10)
└─ queue_schedule_event(0x12af0, 8); queue_schedule_event(0x12b10, 10)

FUN_00012a10 (fleet handler, param_2 == 0)            race_dialog_start(0x11, 0x7EA)   [Orz]

FUN_00012af0 (+8 days)                                race_dialog_start(0x00, 0x56)    [Ariloulaleelay]

FUN_00012b10 (+10 days)
├─ if DAT_000b4850 == 0x83 (Helios):
│    ├─ DAT_000b488f = 0
│    ├─ fleet_create(0x3F5, side 3) + 15 × fleet_add_ship(9, -1)   crew 42
│    ├─ fleet_set_handlers(fleet, 0, FUN_00012be0); fleet_set_flag(0x200); fleet_hold(fleet, 0)
│    ├─ interface_push; FUN_00013cb0; set_viewport(0, 0)
│    ├─ show_message_by_id(0x390)                     STAR912.Q + 3839.wav (17.3 s)
│    ├─ FUN_00013cf0; interface_pop
│    └─ DAT_000b4890 = 1
└─ else: DAT_000b488f = 1; race_dialog_start(0x0B (ICOM), 0xD2A)

FUN_00012be0 (handler of the 15-ship fleet, param_2 == 0)
├─ race_dialog_start(0x09, 0x42D)                     [Herald]
├─ if interface_is_running():
│    ├─ interface_push; FUN_00013cb0; set_viewport(0, 0)
│    ├─ show_message_by_id(0x391)                     STAR913.Q + 3840.wav (23.5 s)
│    ├─ FUN_00013cf0; race_dialog_start(0x09, 0x42E); interface_pop
│    └─ queue_schedule_event(0x12900,5); (0x12c90,10); (0x121a0,0x5A=90); (0x12cd0,100)
└─ else (param_2 != 0): fleet_destroy(param_2); FUN_000115c0()   "chase the hostile fleet"

FUN_00012900 (+5)    race_dialog_start(0x0B, 0xD12);  DAT_000b4910 = 1
FUN_00012c90 (+10)   if race_met_enough(): 0x0B/0xD27  else: 0x0B/0xD28 + self(+10)
FUN_000121a0 (+90)   if fleet_hostile_present(): silence  else: race_dialog_start(0x00, 0x70)
FUN_00012cd0 (+100)  the ending:
├─ interface_push; FUN_00013cb0; set_viewport(0, 0x50)
├─ if race_met_enough():  show_message_by_id(0x394) → pause 1000 ms → FUN_00013cf0 →
│                         FUN_00013ff0(1, 0x50, …) — CREDITS (track 6, table 0xAE82C) → interface_stop()
└─ else:                  show_message_by_id(0x393) → FUN_00013cf0 → game_over_show(7)
└─ interface_pop
```

Every node exists in our dialog graph (checked with `dialog.data().node`):

| node | text | transition |
|---|---|---|
| 0x56 (86) | 159 | list 32795 |
| 0x7EA (2026) | 4390 | node 2027 |
| 0x42D (1069) | 2569 | list 33348 |
| 0x42E (1070) | 2570 | list 33353 |
| 0xD2A (3370) | 7165 | dyn 49809 |
| 0xD12 (3346) | 7111 | list 34183 |
| 0xD27 / 0xD28 | 7164 / 32772 | dyn 49806 / 49807 |
| 0x70 (112) | 208 | list 32805 |

Races: `0x00` Ariloulaleelay (class 1), `0x09` Herald (3), `0x0B` ICOM (0), `0x11` Orz (0),
`0x14` Ploxis (1), `0x15` Ploxis CEO (2). **`race_dialog_start` substitutes race 0x14 for 0x15**
(the Ploxis dialog slot) — this has to be reproduced in `App`, otherwise the slot comes out
empty.

## 5. The schedule is measured in **days**, not ticks `[V]`

`queue_schedule_event(code, delay)` 0x10030: `when = world_day + delay`, inserted into a sorted
array of 32 records (`DAT_000df930`). So `queue_schedule_event(0x12960, 5)` fires **5 game days
later** (≈210 s at 42 s per day), and `0x12cd0, 100` fires after 100 days.

The prototype's `world.schedule(callback, delay=1, tick_ms=100)` treated `delay` as **ticks of
100 ms** [G], i.e. `w.schedule(0x12960, 5)` was 0.5 s — a divergence of more than 400×. Days
already existed: `world.day` (`DAT_000e5820`, `day = time >> 16`). The correct model is to
store `when_day = self.day + days` and compare it in `tick_scheduled` (recalculating days into
seconds would drift whenever the "Game Rate" speed changes — in the game these timings are
tied to `world_day`, not to real time).

## 6. Fleet handlers: what the prototype lacks `[V]`

`fleet_set_handlers(fleet, cb0, cb1)` 0x2BE60 writes **two pointers**: `+0x23` and `+0x27`
(they are stored in the `FLEE` chunk of a save). The calls, in the fleet-meeting code (lines
26971–27155):

* `(*(other+0x27))(other_id, this_id)` — "contact" (the second argument is the id of the other
  fleet);
* `(*(this+0x27))(this_id)` — "contact" of this fleet;
* then, if the fleet arrived at a planet (flag `0x80`): `(*(this+0x23))(this_id)` — "arrival";
* the hook `DAT_000c0ec4/0xec8`, and then the usual `encounter_start_dialog`.

A non-zero return means "event handled, do not continue". In our chains
`fleet_set_handlers(…, 0, FUN_00012a10)` and `(…, 0, FUN_00012be0)` fill **+0x27** —
"contact". In those functions `param_2` selects the branch: `0` — contact (a dialog), otherwise
`fleet_destroy(param_2)` + `FUN_000115c0` ("chase the hostile fleet").

The prototype has no fleet handlers: its meetings go through `App.contact_fleet` and
`App.start_dialog`. A minimal mechanism is needed: `fleet["handlers"] = (cb0, cb1)` with names
instead of pointers and a dispatcher in `App` at the "contact"/"arrival"/"destroyed" points.

## 7. What existed and what was missing `[V]`

| needed for the chain | state before the work |
|---|---|
| `VERB` Jettison (label by `count > 99` and planet 0x3F5) | **present** (`verbs._jettison_label`) |
| event 0x12960: 12 × 0x11, crew 16, side 1, flag 0x200, enter/hold | partial: `world.spawn_hostile_fleet` (12 × 16) — without side/flag/hold and without planet 0x2A6 |
| planet 0x2A6 in `fleet_create` | **missing** (the planet was taken from the current system) |
| events 0x12AF0 / 0x12B10 / 0x12900 / 0x12C90 / 0x121A0 | **missing** (only 0x122D0/0x12360/0x12960/0x12CD0 were in `SCHEDULED`) |
| schedule in days | **missing** (ticks of 100 ms) |
| `show_message_by_id` (movie + narration) | **missing**; `Tools\intro_sim\movie.py` + `Stream` existed as a library |
| the `interface_*` stack (`depth`, `running`, pause/resume) | **missing** (only `clock_pause/resume`) |
| `set_viewport` (the movie's y offset) | **missing** |
| music fade 2 s → 0 and back to 0x7F | partial: `music.credits_begin()` (2 s), `mixer.set_music_level` (a step) |
| `race_met_enough` (> 0xC races) | **present** (`world.race_met_enough`) |
| `fleet_hostile_present` | an approximation was present (`[G]`, by `cls == 2/9` in the current system) |
| credits (`FUN_00013ff0`, track 6) and `game_over_show(7)` | credits **present** (`credits.py`), game over — **missing** |
| story globals `b488f/b4890/b4910` | **missing** from `STORY_FLAGS` (3 records at the time) |
| fleet handlers (+0x23/+0x27) | **missing** |
| dialogs of races 0x11/0x00/0x0B/0x09 + nodes | **present** (all nodes found); entry with an explicit race and the 0x15→0x14 substitution was needed |

## 8. The implementation plan and its risks `[V]`

1. **Schedule in days** (`world.schedule(callback, days)`, `tick_scheduled` comparing
   `self.day`) plus converting the existing calls (`_jettison`, `Serum` 0x12360, `Transport`
   0x122D0, `Discharge` 0x12CD0) to days. Acceptance: "0 days fires immediately, N days fires on
   day N".
2. **The interface stack**: `App.interface_depth`, `interface_running`, `push/pop` (pause the
   clock, invalidate the frame), `interface_stop` (back to the menu).
3. **The movie scene**: `App.play_movie(id)` — Q through `intro_sim.movie.Stream` + the movie
   palette + the narration (`narration_path`) through the mixer; skipped on any input;
   `set_viewport` (y); music fade-out and restore. Acceptance: `--screen movie --movie 921
   --smoke`, the movie frame matching the reference from `intro_sim` (compared by frame
   indices).
4. **Fleet handlers**: `fleet["handlers"]` (names), a contact/arrival/destruction dispatcher in
   `App.advance`/`fleet_arrive`; `fleet_destroy`, `fleet_set_side`, `fleet_hold`,
   `fleet_set_flag` were **absent** from the prototype — minimally `side` / `flag 0x200` /
   `hold` and removing a fleet with its ships; `FUN_000115c0` ("chase the hostile fleet") —
   simplified.
5. **The chain events**: `FUN_00012960` (planet 0x2A6, side 1, flag 0x200, hold, handlers),
   `0x12AF0`, `0x12B10` (branch `current == 0x83`, a fleet of 15 × type 9 at planet 0x3F5,
   side 3), `0x12BE0` (dialog 0x09/0x42D, movie 0x391, four events), `0x12900`, `0x12C90`
   (self-renewing), `0x121A0`, `0x12CD0` (0x394 → credits → `interface_stop`, otherwise 0x393 →
   game over).
6. **Dialogs**: `App.start_dialog_race(race, node)` with the 0x15→0x14 substitution and node
   `0xFFFF` = the topic node (`DialogSession.start_node()`).
7. **Tests**: a "story chain" block — a run by days with `world.day` substituted, checking
   every step (fleets, dialogs, movies, flags, schedule) plus the log.
8. Documentation of the result.

Risks: (a) leftover events after a rollback — `queue_cancel_event` 0x100D0 (`unschedule`
exists in the prototype); (b) movies are heavy (1.7–7.8 MB, decoding the first frames takes up
to 2 s) — a `Stream` cache and preloading are needed; (c) `credits_begin` already occupies the
music channel — the scene and the credits have to be kept apart carefully;
(d) `interface_stop` = return to the menu: inside `--selftest` it must not break the run.

## 9. Implemented (N48) `[V]`

| step | what was done | where |
|---|---|---|
| schedule | `world.schedule(callback, days)` and `tick_scheduled()` over game **days** (`when = day + days`, a sorted queue of 32 records); all verb calls converted | `world.py` |
| interface stack | `App.push_interface/pop_interface/interface_stop` (`interface_depth`, `interface_running`, events `0x100`/`0x80`, clock pause/resume) | `app.py` |
| movie scene | `MoviePlayer` (sequential decode through `Tools\intro_sim\movie.py`, the movie palette, no cache needed), `App.play_movie/tick` (rate `1000/fps`), `draw_movie` (output with a `y` offset), the narration through the mixer, skip on any input | `app.py` |
| fleet handlers | `world.fleet_set_side/set_flag/set_handlers/hold/destroy`, `App.dispatch_fleet_arrive/contact`, `verbs.FLEET_HANDLERS` + `run_fleet_handler` | `world.py`, `app.py`, `verbs.py` |
| chain events | `0x12960` (12 × type 0x11, planet 0x2A6, side 1, flag 0x200, hold, handler, +8/+10), `0x12AF0` (race 0x00 / node 0x56), `0x12B10` (`current == 0x83` → 15 × type 9 at Ploxis Base + movie 0x390; otherwise ICOM 0xD2A + `b488f = 1`), `0x12BE0` (0x09/0x42D → movie 0x391 → 0x09/0x42E → 0x12900/0x12C90/0x121A0/0x12CD0), `0x12900` (ICOM 0xD12, `b4910`), `0x12C90` (0xD27/0xD28 + self-renewal), `0x121A0` (0x00/0x70, silent when a hostile fleet is present), `0x12CD0` (movie 0x394 → credits → `interface_stop`, or movie 0x393 → game over) | `verbs.py`, `app.py` |
| Jettison | `_jettison`: `interface_push` → dialog with fleet 1 (race 0x15 → slot **0x14**) → movies 0x399/0x39A → `queue_schedule_event(0x12960, 5)` | `verbs.py` |
| Discharge | `_discharge`: `queue_cancel_event(0x12cd0)` + a **direct** call of `FUN_00012cd0` (not through the queue) | `verbs.py` |
| dialogs | `App.start_story_dialog(race, node)`: the `0x15 → 0x14` substitution, node `0xFFFF`/`None` = the topic's start node (`DialogSession.start_node`), continuation after the dialog through `App.after_dialog` | `app.py`, `verbs.py` |
| game over | `App.game_over_show(reason)` + a `gameover` screen (texts of table `0xdbc24`, type 7 = "zzzzt.."), input → `interface_stop` → menu | `app.py` |
| contact with a "standing" fleet | `contact_fleet` also considers fleets with `planet = -1` (`fleet_hold`) within 6 px of the planet on the radar | `app.py` |
| CLI | `--screen movie --movie <id> [--movie-y] [--movie-frame]` for a single scene frame | `app.py` |

Acceptance: `--selftest` **56 of 56** (a new "story chain" block: a fleet of 12 × 16, the day
schedule, the Highpoint branch, the Herald contact with movie 0x391, the four events, `0x121A0`
in both branches, the finale with game over and the return to the menu) with no regression in
the reference frames (menu 0.9998 / map 0.9572 / system 0.9997 / orbit 0.8876 / colony 0.9989 /
icom 0.9996 / prebattle 0.9963 / battle 0.9971); `mixer` 4/4, `sfx` 3/3, `plasma` 5/5,
`intro_sim` 24/24; GUI smoke orbit/system/colony/battle/prebattle/hyper_melee and the scene
`--screen movie` all exit 0. The frame of movie 0x399: 640×320 at (0, 80), 204 800 opaque
pixels — the movie is drawn into the output window set by `set_viewport(0, 0x50)`.

## 10. Open points `[U]/[G]`

1. **[U]** Does a Q-movie play its own "sound bed" (bed chunk) in addition to the narration:
   `show_message_by_id` prepares and plays only the voice (`sfx_prepare`/`play_sfx`); in the
   intro player the bed is the only sound. For the scene the narration is played (V by the
   code); the bed is optional.
2. **[U]** `FUN_00012920` (0x12920) — another scene with movie 0x396 (`STAR918.Q`); no call
   sites were found in the decompilation; it is probably called through a table or a handler.
3. **[G]** `fleet_hostile_present` — our approximation by `cls == 2/9`.
4. **[U]** What happens after `interface_stop()` at the end (return to the menu) — in the
   prototype this is `screen = "menu"`.
5. **[U]** The exact semantics of `param_2` in the fleet handlers (0 = contact, otherwise the id
   of the destroyed fleet) is derived from the bodies of `FUN_00012a10`/`FUN_00012be0`; there is
   no direct documentation.
6. **[U]** The Q-movie bed track is not played (narration only); `FUN_000115c0` ("chase the
   hostile fleet") is simplified to a log entry.
