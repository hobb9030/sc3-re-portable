# Orbit interface: crew-transfer panels, the colony economy, facility selection and panel anchoring

This document collects everything we know about the four crew-transfer panels of the Orbit interface and
the "four containers" (race store, colony population, dig-site workers, ship crew) they shuffle numbers
between, the two economic ticks of the main loop (colony production and dig-site progress) with the full
colony record field map, the finding that the original game never lets the player choose a colony facility,
and the two GUI primitives that every pop-up panel goes through: the anchoring rule of `gui_group_push`
0x23920 (anchor at the click point, grow right/down, mirror, clamp) and the group background of
`gui_group_draw` 0x23F60 (LUT darkening, bevel, title from the descriptor). Every address, offset,
coordinate, formula and constant below was taken from the decompilation and the table dumps; the sessions
that produced it are compressed into the sections here, in the order the work happened. Markers: `[V]` —
verified in code/data, `[G]` — hypothesis, `[U]` — not established.

Sources: `SC3_analysis\decomp\sc3_decompiled.c`, the Ghidra disassembly dump `SC3_analysis\logs\dump_asm.txt`
(script `SC3_analysis\ghidra_scripts\DumpAsm.java`), the table dumps of `SC3_analysis\data\obj2_full.bin`,
and the start save `sc3_game\RESTART.DAT`. Related reading: `docs/subsystems/screens.md` (orbit cell panel,
colony screen, clock, palette-frame formulas) and `docs/subsystems/artifact-verbs.md`.

> The panel captures we measured (**the transfer panel on Helios-3 with colony 461**, **the transfer panel on
> Helios-1**, **the landing panel on Helios-1**, and the two cropped widget images) are screenshots of the
> original game and are **not published** with this repository. The measurements are kept as measured;
> "compare with the capture" means: capture your own frames from your **own** copy of the game and measure
> the colour-8 cell frames exactly as described in the anchoring sections.
>
> The reference frames used by `--selftest` (`Pics\Screens\*`) are likewise not published; all metric values
> quoted below are what our own render produced.

---

## 1. The four crew-transfer panels and the "four containers" model

The crew/colonists of a race are **one and the same number**, living in four different "containers" of a
single counter. A transfer is the movement of units between containers:

| container | where it lives `[V]` | prototype analogue |
|---|---|---|
| **store / inventory** ("colonists" on the ship) | `object_get(FUN_000295d0(race))[+0xA]` — the counter of the race object | `world.object(W.colonist_object(race))["count"]` |
| **colony** (population) | `colony[+0x10]` (u16) | `world.colonies[…]` / `colony.load_colony` → `c10` |
| **dig site** (workers) | `digsite[+0x14]` (s16) | at first **not read** by the prototype (see §6) |
| **ship** (crew) | ship record `+1` (byte) — `*(char*)(ship+1)` | the prototype had **no** `crew` field at first (see §6) |

All four panels open from the cell panel of the orbit screen (`orbit_view_handle_event` 0x194D0):

| panel | function | mode `DAT_000b0d9c` | opened by |
|---|---|---|---|
| **race** (the main one) | `orbit_open_crew_transfer_race` **0x1D310** | **5** | a race icon, cells **0x11…0x21** (17…33) |
| colony + dig site | `orbit_open_crew_transfer` **0x1C3F0** | **3** | cell **2** (Landing Pods) |
| ship ("race from ship to store") | `FUN_0001d8c0` **0x1D8C0** | **6** | a ship cell **0x22…0x43** (34…67) |
| RU exchange (for comparison) | `orbit_open_ru_transfer` 0x1C2A0 | 1 | cell **0** (Resource Units) |

Adjacent panels that are **not** part of this task but use the same mechanism: `FUN_0001da50` 0x1DA50
(mode **7** — cells 0x44/0x45, the colony/station panel), `orbit_open_starbase_upgrades` 0x1C740 (starbase
upgrades), `orbit_open_create_colony` 0x1CF40 (mode **8**), `orbit_open_create_dig` 0x1D1B0 (mode **9**).

The dispatcher (`orbit_view_handle_event`, `case 4` by cell index) already existed in `app.orbit_release`;
what was missing were **the panels themselves**.

## 2. Race panel (mode 5) — `orbit_open_crew_transfer_race` 0x1D310

### 2.1. When it opens

`orbit_action_click` 0x1CE60 → if there is no landing pod (`DAT_000b0d96/98 == 0`) →
`orbit_open_crew_transfer_race(event)`. The race comes from the **pressed** cell:
`bVar4 = FUN_000294f0((&DAT_000e152e)[cell − 0x11])` — the race-icon object of that cell.

### 2.2. What goes into the panel `[V]`

The "sources" for that race are counted, and if there are none the panel **does not open** (the core simply
clears flag 4 on the cell):

1. **colony on the planet** — if `colony_find(planet)` exists, the colony class is 0 (player,
   `colony[+8] == 0`) and its race == ours → 1 source;
2. **dig site of the planet** — if `digsite_get(...)` exists, the race matches and the dig is **active**
   (`digsite_test_flag(i, 2)` and **not** `(i, 1)`), `digsite[+0x13] == 0` → 1 source;
3. **ships on the planet** with crew of this race — up to 8 sources (`local_38`), which fill the remaining
   cells 1…8.

The group height is dynamic: `group.y2 = count·0x2A + 0x46` (`_DAT_000b26ac`), where `count` is the number
of sources + 1 (the store), at most 8.

### 2.3. Geometry `[V]`, from the `obj2_full.bin` table dump

Group **`0xB26A0`** = `(0,0)-(210,130)`; on opening, `gui_group_push(&DAT_000b26a0, mouse)` puts the panel
**at the cursor** (the packed coordinates of the event) and `gui_group_push` clamps it to the screen by its own
rectangle (§21).

| element | table | geometry |
|---|---|---|
| store (cell 0) | `0xB26EC` ×9, step 0x1E | **(10,50)-(45,93)** |
| sources (cells 1…8) | same table | **(160, 50+43k)-(195, 93+43k)**, k = 0…7 |
| slider 0 — **`Scroll Ships`** | `0xB27FC` ×9, step 0x26 | **(200,50)-(205,394)**, flags **0x14** (0x10+0x04 — vertical, no fill) |
| sliders 1…8 — **`Transfer Crew`** | same table | **(50, 70+43k)-(150, 80+43k)**, flags **0x28** (0x20+0x08 — horizontal, fill) |
| numbers under the icons | `0xB2954` ×9, step 0x22 | **(11,85)-(44,92)** and **(161, 85+43k)-(194, 92+43k)** |

Cell record `widget2` (0x1E): `+0/+4/+8/+0xC` x1,y1,x2,y2; `+0x10` u16 flags (bit 0 — hidden, bit 2 —
"selected" = white frame); `+0x12` tooltip (`char*`); `+0x16` picture-id of the icon.
Label record `widget5` (0x22): `+0/+4/+8/+0xC` x1,y1,x2,y2; `+0x10` **pointer to the value**;
`+0x14`/`+0x16` — format and colour (`0x48` for "short", `0x50` for "char"); bit 0 of the flags — hidden.
Slider `widget3` (0x26) was already decoded and implemented in `Tools\game_sim\sliders.py`.

The numbers in the panel are drawn in **font 2, colour 0xF**, at the bottom-right of the cell — the same way
as the orbit cell counters (`_orbit_counter`), which were already verified against the reference.

### 2.4. Values and limits `[V]`

Every source gets a slider with `min = 1`, `value` = the current amount of the source,
`max = min(source + store, limit)`:

| source | value | limit |
|---|---|---|
| colony | `colony[+0x10]` (population) | `colony_apply_rate0(planet)` = `build_action_cost(0, colony[+0x2C])` = `0 + 120·workers[0]` |
| dig site | `digsite[+0x14]` (workers) | **`FUN_00028040()` = 0x14 = 20** |
| ship | `*(char*)(ship+1)` (crew) | `FUN_000297d0(type, upgrade)` = our `world.ship_crew(race, upgrade)`; for the **flagship** (`fleet_find_ship_type3`) the capacity is computed as for type 3 |

The store (cell 0) has no slider of its own — only the number (`object[+0xA]`).

### 2.5. What dragging does `[V]`

For every source: `new = slider_get_value(...)`; `source -= (old − new)`; `store += (old − new)` — that is,
**pulling the slider down moves units to the store, pushing it up brings them back from the store** (within
`max`). After each step the values and maxima of **all** sliders are recomputed and the numbers redrawn
(`widget5_draw_all`).

Separately: slider **0** ("Scroll Ships") does not actually work in the game — `orbit_open_crew_transfer_race`
never sets its `value`/`max` (they stay 0), and the handler only redraws the panel when it moves (the `else`
branch at 9575). This is an `[U]`/bug of the original — in the prototype it is enough to draw the strip and
ignore it.

### 2.6. Closing `[V]`

Any `0x2000` event from `widget1`/`widget2` (`param_1[1]` ∈ {1,2}) while the panel is open →
`gui_group_pop()`, flag 4 is cleared on the initiating cell (`DAT_000b0d94`), the crew and ship counters are
redrawn, `DAT_000b0d9c = 0`. The right button / a click outside the panel behaves the same way.
`gui_group_pop` itself calls `clock_resume` (the panel pauses the clock through `gui_group_push`).

## 3. Colony + dig-site panel (mode 3) — `orbit_open_crew_transfer` 0x1C3F0

Opened by cell **2** ("Landing Pods"). The title is chosen by circumstances: `Colony and Dig Crew Transfer` /
`Colony Crew Transfer` / `Dig Crew Transfer` (the exact rule is in §28).

Group **`0xB1AA8`** = `(0,0)-(210,150)`; 4 cells `0xB1AF4`, 2 sliders `0xB1B6C`, 4 labels `0xB1BB8`.
The layout is **two rows** of "store ↔ source":

| row | left cell (store/units) | slider | right cell (source) |
|---|---|---|---|
| 0 | (10,50)-(45,93) — race object, number = `object[+0xA]` | (50,70)-(150,80) `Transfer Crew` | (160,50)-(195,93) — `Colony` (icon `race_colony_icon`), number = `colony[+0x10]` |
| 1 | (10,93)-(45,136) — **dig-site race** object, number = `object[+0xA]` | (50,113)-(150,123) `Transfer Crew` | (160,93)-(195,136) — `Dig` (icon `race_digsite_icon`), number = `digsite[+0x14]` |

If there is no colony, only the dig-site row remains (and vice versa). The transfer works as in mode 5
(`case 5` / `DAT_000b0d9c == 3`, lines 9357–9422): the slider sets how much stays in the source, the
difference goes to the store (for the colony — `colony[+0x10]`, limit `colony_apply_rate0`; for the dig site —
`digsite[+0x14]`, limit 20).

## 4. Ship panel (mode 6) — `FUN_0001d8c0` 0x1D8C0

Opened by clicking a ship cell (0x22…0x43). Group **`0xB2A88`** = `(0,0)-(210,120)`; 2 cells `0xB2AD4`
((10,50)-(45,92) store, (160,50)-(195,92) ship), 1 slider `0xB2B10` ((50,70)-(150,80) `Transfer Crew`),
2 labels `0xB2B38`.

Logic `[V]` (`case 5` / mode 6, lines 9658–9669) — the simplest case: `old = ship[+1]`; `new = slider`;
`ship[+1] = new`; `object[+0xA] += (old − new)`. The limit is `FUN_000297d0(type, upgrade)`; for the flagship
(`fleet_find_ship_type3`) it is taken as for type 3. Special case: ship type `'J'` (0x4A, Starbase) → instead of
this panel, `orbit_open_starbase_upgrades` 0x1C740 opens.

## 5. Resource-unit panel (mode 1) — `orbit_open_ru_transfer` 0x1C2A0

Opened by cell **0**. Group `0xB1994` = `(0,0)-(210,150)`; 3 cells `0xB19E0` ((10,70)-(45,112) — object `0x1E`,
(85,30)-(120,65) — object `'G'` = RU, (160,70)-(195,112) — `Colony`), 1 slider `0xB1A3C`
((50,90)-(150,100) `Transfer Resource Units`), 2 labels `0xB1A64` ((11,105)-(44,112), (161,105)-(194,112)).
Logic (`case 5` / mode 1): the slider is how much RU stays in the colony (`colony[+0x16]`), the difference goes
into object `'G'`; the limit is `colony_apply_rate7(planet)` = `build_action_cost(7, colony[+0x33])` =
`15000 + 15000·workers[7]`. It requires a player colony on the planet, otherwise flag 4 is cleared on cell 0 and
the panel does not open.

## 6. What the prototype already had, and what was missing

**Already in place and reused:** `sliders.py` — geometry/drag/drawing of `widget3` (horizontal with flags 0x28
and vertical with 0x14), verified on "Game Rate" and the colony sliders; `app.orbit_slots(pid)` — 68 cells
(objects/crew/ships) plus `app.orbit_slot_cache`; `app.orbit_release` — the cell dispatcher (`case 4`), already
calling `orbit_crew_click`; `world.COLONIST_OBJECT` (`FUN_000295d0`), `world.ship_crew` (`FUN_000297d0`),
`world.object(id)` with a counter, `colony.load_colony` (`c10`, `c16`), `colony.build_cost`; `app.open_crew_transfer`
(a stub that only logged), `app.cancel_pod`, the clock pause (`world.clock_pause/resume`) and the "panel stops
time" trick.

**Missing (this is what the task had to add):**

1. **Ship model: crew.** `world.load_fleet_ships` read 8 save bytes `{u32 fleet; u8 race; u8 level; u8 flag2;
   u8 upgrade}` — the save has no crew counter, it is a runtime field (`ship+1`). The fix: on load set
   `ship["crew"] = world.ship_crew(race, upgrade)` and change it on transfer.
   > **Correction.** The field `+5` in the save **is** the crew (`ship+1`), not a "level": the cell counter draws
   > `ship[+1]/FUN_000297d0(type, +3)`, and in all 256 ships of the start save `+5 == ship_crew(type, 0)`.
   > Capacity is not stored (it is computed), so the prototype now reads `crew` from the save and keeps
   > `world.ship_crew` only as the limit.
2. **Dig-site model.** `world.load_digsites` took only `planet/x/y` from the save; it needs the race
   (`digsite[+0x12]`), the flags (`+0xB`: bit 1 — "dig running", bit 2 — "site active") and the workers
   (`+0x14`). ⚠️ Open question at that point: `save_chunk_digs` 0x282E0 writes 12 bytes **not** from `+0` but in
   the order `{+6, +0xD..0x10, +0x11, +0xB..0xC, +0x12, +0x13, +0x14..0x15}` — it had to be reconciled with a
   real save, where reading "from +0" produced plausible planet ids (70, 65, 100, 98). See §7.
3. **The panel as an object.** A new module (`Tools\game_sim\panels.py`, or a class in `app.py`): the panel
   description (group, cells, sliders, labels, values/limits, transfer handler), drawing from the EXE tables
   (loadable straight from `obj2_full.bin` through `sliders.from_raw` and a similar cells/labels loader — tables
   `0xB26EC`, `0xB27FC`, `0xB2954` and so on), slider hit-testing, closing.
4. **Number labels (`widget5`)** — plain number drawing: font 2, colour 0xF, bottom-right corner of the label
   rectangle (like `_orbit_counter`). No separate class is needed.
5. **Panel titles**: the strings `Colony` / `Dig` / `Dig Site` / `Colony Crew Transfer` and the tooltips come from
   the data `[V]`: `PTR_s_Colony_000b0d8c`, `PTR_s_Dig_000b0d88`, and literals in the code.
6. **Clock pause** for the lifetime of the panel and removal of flag 4 on close (as in the game).

**Risks recorded at the time (all later resolved or consciously kept):**

1. **Panel offset.** The group is pushed with the mouse coordinates, but its content (cells up to y=401) is
   **taller** than the group rectangle (210×130) — `capture_rect` in the game saves only the rectangle. Clamping by
   the **full content** extent (210 × 400) was one `[G]` proposal; the final rule keeps the game's (group-based)
   behaviour and adds a safety clamp (§25).
2. **Exact `min/max`.** `min = 1` (set in the code), `value`/`max` per the formulas of §2.4. For a "flagship" the
   limit is computed as for type 3 — worth checking on the flagship.
3. **The "Scroll Ships" slider** (mode 5, index 0) never gets `max` in the game ⇒ scrolling does not work. The
   prototype draws it and ignores it (a real scroll above 8 sources would be a deviation from the game).
4. **DIGS save-block format.** `save_chunk_digs` 0x282E0 writes the fields not from the start of the record
   (`{+6, +0xD..0x10, +0x11, +0xB..0xC, +0x12, +0x13, +0x14..0x15}`), while our `world.load_digsites` read "from
   +0" (planet/x/y) and still got plausible planet ids. A save with an **active** dig site was needed to settle it.
5. **Panel bodies 7/8/9** (colony/station, colony creation, dig creation) — the same frame; they come after the
   transfer panels.
6. **What exactly goes to the store on landing.** `orbit_create_colony` subtracts exactly 1 unit from the store
   (`object[+5] -= 1`) and does `colony[+0x10] += 1` — so "store" and "population" are linked there as well, and
   the same transfer code should be reused.

## 7. Panels implemented (mode 6/3/5/1) and their acceptance `[V]`

The panels were built in increasing order of risk: **mode 6** (ship — 2 cells and 1 slider, which established the
whole panel frame: opening/drawing/dragging/closing), then **mode 3** (colony + dig), then the main **mode 5** (N
sources, sliders 1…8), then **mode 1** (RU) — the same frame with a different pair of containers.

Code: a new `Tools\game_sim\transfer.py` (panels and transfer), edits in `world.py` (ship crew, dig sites),
`colony.py` (`create` — fields matching the save's COLO record), `app.py` (integration).

**Data.**

- `world.load_fleet_ships` now stores `crew = ship_crew(race, upgrade)` (the save has no crew; it is the runtime
  field `+1` of the ship record).
- `world.load_digsites` was rewritten: the **static table `0xB3360`** from `obj2_full.bin` (28 × 0x16: planet, x,
  y, seed `+6`, goal `+7`, flags `+0xB`, progress `+0xD`, rate `+0x11`, race `+0x12`, workers `+0x14`) plus a
  12-byte save overlay in the order of `load_chunk_digs` 0x28360
  (`{+6, +0xD..0x10, +0x11, +0xB..0xC, +0x12, +0x13, +0x14..0x15}`). Previously save byte 0 was taken as the
  planet — which gave planets 92/342/664 a "dig at 0,0" and made **463 (Helios-4) lose its dig site** although the
  table has it: planet 463, (300,420), goal 70.
- `colony.create` returns a record with `pop`/`dev`/`facility` (read by the orbit markers and the tooltip) plus the
  counters `c10`/`c16`/`weights`/`workers`.

**Panels (`transfer.py`).**

| kind | opened by | rows | cells | sliders | what moves |
|---|---|---|---|---|---|
| `race` | a race icon (0x11…0x21) with no landing pod | colony (if the race matches) + an active dig of the same race + ships of that race (up to 8) | 0 = store, 1…8 | 1…8 (0 — "Scroll Ships", hidden) | population / workers / crew ↔ race store |
| `crew` | cell 2 (Landing Pods) | colony and/or active dig | 0/2 and 1/3 | 0/1 | population and workers ↔ their own stores |
| `ship` | a ship cell (0x22…0x43) | store ↔ ship | 0, 1 | 0 | ship crew ↔ race store |
| `ru` | cell 0 (Resource Units) | RU store ↔ colony | 0 (Colony Ship), 1 (RU), 2 (Colony) | 0 | `colony[+0x16]` ↔ `object 0x47` |

Transfer: `new = slider`; `source = new`; `store += (old − new)`; `min = min(1, value)`,
`max = min(source + store, limit)`; after every step **all** sliders are recomputed. Limits: colony —
`build_action_cost(0, workers[0])` (240 on Helios-3), dig — **20**, ship — `ship_crew(race, upgrade)`,
RU — `build_action_cost(7, workers[7])`.

**Integration (`app.py`).** `App.transfer` plus `open_transfer`/`close_transfer`/`transfer_click`; the panel
intercepts clicks (a slider captures and drags, a click elsewhere closes — like `gui_group_push/pop`), pauses the
clock and resumes it on close, and is drawn in `draw_orbit` after the markers and before the clock (as
`widget2/3/5` precede `widget6`). `App.colony_state(planet)` is the shared cache of the "live" colony record for the
colony screen and the panels (in the game this is `DAT_000b0018`). The flag `--transfer race|crew|ship|ru` together
with `--shot` captures a frame of the panel.

**`--selftest` acceptance (41 of 41):**

- `transfer-ship`: the panel opens (clock paused), slider left → crew 18 → **1**, store 200 → **217**; right →
  back to 18/200; a click outside closes the panel and unpauses the clock;
- `transfer-colony`: panel "Colony Crew Transfer", population 200 → **1**, store 200 → **399**, limit **240**;
- `transfer-race`: panel "Transfer Crew", sources `['colony','ship','ship','ship','ship']`, 6 of 9 cells visible
  (the empty ones hidden by flag 1), sum "store + sources" **494 → 494**;
- `transfer-RU`: 0 → **1278** in the colony, 1278 → **0** in the inventory;
- panel frames: `py Tools\game_sim\app.py --screen orbit --transfer race --shot out.png`.

**Still `[U]`:** "Scroll Ships" still does not scroll (it does not in the game either), the mode 7 panels
(colony/station `FUN_0001da50` 0x1DA50) and the starbase upgrades 0x1C740 are not implemented, a colony→ship
transfer "above" capacity is not restricted (`max` already contains the limit, so the game behaves the same), and
the dig-site data in a save with an active excavation was never verified (that needs a save with progress).

## 8. Panels mode 8 (quantity on landing) and mode 9 (excavation) `[V]`

Both panels use the same transfer machinery (`transfer.py`, kinds `create` and `dig`).

**mode 8 — `orbit_open_create_colony` 0x1CF40** (after `colony_create`): `colony[+0x10]` ↔ the race object and
`colony[+0x16]` ↔ object `0x47`; sliders `0xB2450` ("Transfer Crew", "Transfer Resource Units"); values/limits are
`min(value + store, colony_apply_rate0/7)`. OK (`case 8`, left button): `object_get('6')[+5] -= 1` (Landing Pod);
cancel: population → race store, RU → RU store, `colony_clear(planet)`. A new colony has
`colony_apply_rate0` = 0 (no workers) ⇒ the crew slider is degenerate — the behaviour of the original.

**mode 9 — `orbit_open_create_dig` 0x1D1B0**: `digsite[+0x14]` ↔ the race object, limit 20; OK:
`digsite[+9] = race`, `digsite[+0x11] = race_planet_suitability(race, planet, plasma sample)`, `digsite_begin`
(progress 0, flag 2, planet flag `0x20`), pod −1. Marker: before the start — `STAR200#0x15A`, afterwards — cell
`0x45` with a percentage.

Tests: `--selftest` 41 → **42** (the "colonists" block was extended with the quantity panel, a new "excavation"
block was added). Frames: `--screen orbit --transfer create|dig --shot out.png`.

## 9. Economy over time: two ticks and the tick scale

Two independent ticks in the main loop `0x14930` (lines 4733–4766), **only while the pause is lifted**:

| what | function | period | what it does |
|---|---|---|---|
| colony production | `production_advance` **0x2E180** | **1000 ms** | 12 actions per the phase table for **every** colony, then the population-growth check |
| excavation | `digsite_advance` **0x28110** | **1000 ms** | progress of all active dig sites; on reaching the goal — `digsite_collect` |
| fleets | `fleet_update_all` | 500 ms (system — 50 ms) | not economy (movement) |

The scale of a tick is set by **elapsed game time**, not real time:

```
DAT_000e5850 = (world_time − DAT_000c10a8) * 100 / 1500      # 0x2E180
DAT_000c10a8 = world_time
```

At the normal clock speed 400 (1562.5 units/s) that gives `Δ ≈ 104` per second; at 4000 — `Δ ≈ 1041`. In other
words **the speed of time directly speeds up the economy**.

## 10. Production: `production_advance` → `colony_production_tick` `[V]`

`production_advance` walks the colony list (`colony_list_ptr`, step 0x50, skipping records whose planet is
`0xFFFF`) and calls `colony_production_tick` **0x2E210** for each:

1. `colony_apportion_points` 0x2E030 — divides the points (`colony[+0x10]`, population) among the 12 shops in
   proportion to the weights `colony[+0x20..+0x2B]`, with cost priority (`colony_build_cost` 0x2DFB0: type 2 is
   not counted when `sel = -1`, type 9 when `colony[+0x1E] = -1`) and distribution of the remainder to the
   under-filled shops. The result is a local array of 12 ints (in the prototype — `colony.apportion_points`).
2. **12 actions** `colony_run_action` 0x2E2F0: the action type for slot `i` is
   `(&DAT_000c10AC)[phase*12 + i]`, where `phase = DAT_000e5854` (0…3, incremented **every tick**, `% 4`).

   Table `0xC10AC` (dump):

   | phase | 12 slots |
   |---|---|
   | 0 | `[5,8,3,2,9,11,6,0,7,10,1,4]` |
   | 1 | `[5,3,8,9,2,6,11,0,7,10,1,4]` |
   | 2 | `[5,8,3,6,11,2,9,0,7,10,1,4]` |
   | 3 | `[5,3,8,11,6,9,2,0,7,10,1,4]` |

   Actions 0/1/4/7/10 are not handled in the `switch` — they are empty slots. The net effect: **per tick every
   "working" shop runs exactly once**, and only the order changes with the phase (which decides who consumes the
   shared stock first).
3. Population growth: `colony[+0x0C] += Δ`; once more than 10000 has accumulated, `melee_rand()` is taken
   (LCG 0x41C64E6D/0x3039, 0…32767) and if `rand/0x14A < colony[+0x10]*5/100` (i.e. a chance of
   `population/20 %` per attempt), the progress is zeroed and the population is +1, but not above
   `colony_build_cost(colony, 0)` = `rate0` = **120·workers[0]**.

## 11. The seven facility actions of `colony_run_action` `[V]`

General form of an action's rate:

```
amount = Δ · ( eff · ( workforce · points[k] · K / 100 ) / 100 ) / 100
```

where `eff = colony[+0x38]` (efficiency, %), `workforce = colony[+0x0B]` (**100** for a new colony),
`points[k]` — the shop's points from `colony_apportion_points`, `K` — the shop coefficient. The disassembly
shows up to three efficiency multipliers (see §16 item 3).

| case | shop (slot) | K | spends | accumulates | threshold / effect |
|---|---|---|---|---|---|
| **2** | Factory (2), requires `sel != -1` | 6 | `colony[+0x16]` (RU) | `colony[+0x44]` += 5·amount | ≥100000: the points are zeroed, **+1 worker** to the selected shop (`workers[sel]`, if below `0x0C1024[sel]`; special branches for `sel<2`, `sel=3`, `sel=0xB`), then `sel = colony_pick_action()` |
| **3** | Fuel Refinery (3) | 8 | `colony[+0x12]` (ore) | `colony[+0x1A]` += amount/30 | if the colony is the current planet: `colony_collect_ru()` (i.e. fuel to the ship); otherwise the ceiling is `build_cost(4, ·)` |
| **5** | Mines (5) | 8 | — | `colony[+0x12]` += `amount · planet[+0x0C]` / 16384 | ore not above **100000** (written as one dword; `planet[+0x0C]` = the planet's `mass`, `planet_get_x` 0x2B7C0) |
| **6** | Landing Pod Factory (6) | 7 | `colony[+0x16]` (RU) | `colony[+0x48]` += 5·amount | ≥100000: `+0x48..+0x4A` = 0, `colony[+0x4C] += 1`, and on the current planet — `colony_collect_research()` (i.e. pods to the ship) |
| **8** | Refinery (8) | 8 | `colony[+0x12]` (ore) | `colony[+0x16]` (RU) += amount | RU ceiling `colony_build_cost(colony, 7)` = `15000·(1+workers[7])` |
| **9** | Research (9), requires `colony[+0x1E] != -1` | 10 | `colony[+0x16]` (RU) | `colony[+0x40]` += 10·amount | ≥100000: `+0x40` = 100000 (low u16 `0x86A0`, high `+0x42` = 1), the object `colony[+0x1E]` receives flag **0x20**, and on the current planet — `colony_collect_stored_object()` |
| **0xB** | Star Base (11) | 15 | `colony[+0x16]` (RU) | `colony[+0x3C]` += amount/5 | ≥100000: `+0x3C` = 100000, crew `FUN_000297d0(race, 0)` (half as much for race 0x17); if `crew < population/2` → **a ship is built** `fleet_add_ship(fleet_get_or_create(planet, class), race, crew)` (the third argument is the crew, `-1` = full), population `− crew/2`, sound `0xF1B` |

The field names above are the ones the disassembly implies (`+0x12` = ore, `+0x16` = RU, `+0x1A` = fuel ready for
collection); earlier notes had a mistaken label and the correction is listed in §16 item 2.

The economy of one tick at `eff = 100`, `workforce = 100`:

- **Mines** extract ore (∝ the planet's resources and the points of shop 5) → `colony[+0x12]`;
- **Refinery** turns ore into RU → `colony[+0x16]` (ceiling `15000·(1+workers[7])`);
- **Fuel Refinery** sends fuel to the ship (`colony[+0x1A]` → object 0x48 "Fuel");
- **Factory** spends RU and accumulates building points → **worker slots** of the shops (`workers`);
- **Landing Pod Factory** spends RU → pods (`+0x48`/`+0x4C`);
- **Research** spends RU → research points (`+0x40`), and on completion marks the researched artifact
  (`colony[+0x1E]`, flag 0x20);
- **Star Base** spends RU → **ships** (the crew is taken from the population).

## 12. `colony_pick_action` 0x2E870 `[V]`

Decides which shop gets the next worker (called from case 2 after the 100000 threshold):

1. if `3·build_cost(0, w0)/4 < population` and `workers[0] < 4` → shop 0;
2. else if `3·build_cost(7, w7)/4 < colony[+0x16]` and `workers[7] < 4` → 7;
3. else if `3·build_cost(4, w4)/4 < colony[+0x1A]` and `workers[4] < 4` → 4;
4. else — scan the 12 slots: the first one whose `workers[i] < max[type]` and whose weight
   `colony[+0x20+i]` is greater than the current maximum.

Worker ceilings by type (`&DAT_000c1024 + i*10`, byte `+0`): `[4,4,4,4,4,4,1,4,4,2,4,4]`.

An earlier reading of this function had a 1-byte shift on the weights and a `cost/4` comparison; the disassembly
settled it (no shift, `3·cost/4`) — see §16 item 5.

## 13. Collecting from a colony onto the ship `[V]`

`resource_pool_add` 0x29A10 → `DAT_000b535a += n`; `research_points_add` 0x299F0 → `DAT_000b50F6 += n`; both post
event `0x4000` (counter redraw).

| function | what it moves | when |
|---|---|---|
| `colony_collect_ru` 0x2DCE0 | `colony[+0x1A]` (fuel) → object 0x48 "Fuel", zeroing `+0x1A/+0x1C` | from action 3, if the colony is the current planet; from `orbit_enter_planet` 0x19220 |
| `colony_collect_research` 0x2DD20 | `colony[+0x4C]` (ready pods) → object 0x36 "Landing Pods", sound `0xF1A` | from action 6, from `orbit_enter_planet` |
| `colony_collect_stored_object` 0x2DD70 | the object `colony[+0x1E]` with flag 0x20 → `object_consume` (taken), sound | from action 9, from `orbit_enter_planet` |

`orbit_enter_planet` (entering orbit) calls all three **plus** `digsite_collect` — so on entering orbit everything
accumulated "flows" onto the ship.

The two "pool" globals are not separate pools: `DAT_000b535a` is `object_get(72)[+0xA]` — the counter of object
0x48 "Fuel" — and `DAT_000b50F6` is `object_get(54)[+0xA]` — the counter of object 0x36 "Landing Pods"
(`object_get(id) = &object_table 0xB49C0 + id·0x22`, field `+0x0A`).

## 14. Dig sites: `digsite_advance` 0x28110 and `digsite_collect` 0x28210 `[V]`

- for each of the 28 sites whose `flags & 2` is set and `flags & 4` is not:
  `progress(+0x0D) += max(1, rate(+0x11)·workers(+0x14)·seconds / 10000)` — that is, **the rate is the race's
  suitability** (set by the excavation panel, §8), the workers are up to 20;
- at `progress ≥ goal(+7)`: `flags |= 4`, `progress = goal`, `digsite_collect`;
- `digsite_collect`: the object from the field `digsite+3` → `object_consume` (taken), `+3 = 0xFF`, `flags |= 1`
  (the site is extinguished), the workers return to the race object
  (`FUN_000295d0(race)[+0xA] += workers`, `workers = 0`), sound `0xF1A`.

The disassembler refined the units: `progress += (rate·workers·seconds)/100` (which is `(/100·100)/100`) with a
minimum of 1 per tick, and the field `digsite+6` is the **id of the artifact object** (70…122) that is handed over
on completion, not a "seed" (§16 item 8).

## 15. The colony record (0x50 bytes) — full field map `[V]`, confirmed against colony 461 in the start save

`save_chunk_colo` 0x2E980 writes **the whole** record (0x50 bytes × the number of colonies), so every field is
present in `RESTART.DAT` starting at `0x3540` (our `colony.load_colony` read only part of it; the rest is what the
economy needs).

| field | meaning (`[V]` from code/save) | colony 461 |
|---|---|---|
| `+0x00` u16 | planet (`0xFFFF` — empty record) | 461 |
| `+0x02`/`+0x04` u16 | x/y on the surface | 330/380 |
| `+0x08` u8 | class (`0` — player) | 0 |
| `+0x09` u8 | race | 10 |
| `+0x0A` u8 | note (`colony_create` writes the race here too) | 10 |
| **`+0x0B` u8** | "workforce" (used in the formulas; 100 for a new colony) | **100** |
| **`+0x0C` i32** | population-growth progress (threshold 10000) | 0 |
| `+0x10` u16 | population (also the points for `colony_apportion_points`) | 200 |
| `+0x12` i32 | **ore** (what Mines produce), ceiling 100000 | 0 |
| `+0x16` i32 | **RU** store (ceiling `build_cost(7)` = `15000·(1+workers[7])`) | 0 |
| `+0x1A` i32 | **fuel ready for collection** (`colony_collect_ru` → object 0x48) | 0 |
| `+0x1E` u8 | object under research (`-1` — none) | 0xFF |
| `+0x1F` u8 | selected shop (`sel`, `-1` — none) | 3 |
| `+0x20..+0x2B` u8×12 | shop weights (the 7 sliders drive 7 of the 12) | default `[0,0,38,44,0,49,11,0,33,5,0,44]` |
| `+0x2C..+0x37` u8×12 | shop workers (grown by Factory, the ceiling comes from the `+0` table) | `[2,0,1,1,0,1,0,0,1,0,0,0]` |
| `+0x38..+0x3B` u8×4 | efficiency: overall/factory/research/starbase, % | 100/100/100/100 |
| `+0x3C` i32 | Star Base progress (ship, threshold 100000) | 0 |
| `+0x40` i32 | Research progress (threshold 100000) | 0 |
| `+0x44` i32 | Factory progress (next worker) | 0 |
| `+0x48` i32 | Landing Pod Factory progress | 0 |
| `+0x4C` i32 | ready landing pods (`colony_collect_research` → object 0x36) | 0 |

The colony indicators (`colony_update_sliders` 0x18AA0) show exactly this: population/`rate0`, RU/1000,
RU-ceiling/`rate7`, `+0x44`, `+0x3C`, `+0x40` (all /1000) — which is why a production tick is immediately visible
on the colony screen.

## 16. Corrections the disassembly forced `[V]`

Reading the assembly (`colony_run_action` 0x2E2F0, `colony_pick_action` 0x2E870, `colony_production_tick`
0x2E210, `colony_create` 0x2D820, the jump table at 0x2E2C4) closed the earlier `[U]` items:

1. **The `switch` jump table** is at `0x2E2C4` **in object 1** (not obj2!): action 2 → 0x2E494, 3 → 0x2E3F4,
   5 → 0x2E30C, 6 → 0x2E5C5, 8 → 0x2E382, 9 → 0x2E7A2, 11 → 0x2E656, 4/7/10 → 0x2E861 (empty).
2. **The "collect" function names were misleading** (our CSVs were wrong): `DAT_000b535a` is **not** a separate
   pool but `object_get(72)[+0xA]`, i.e. the **object 0x48 "Fuel" counter**, and `DAT_000b50F6` is
   `object_get(54)[+0xA]` = the **object 0x36 "Landing Pods" counter**. Hence `colony_collect_ru` 0x2DCE0 is
   "collect **fuel**" (`+0x1A` → object 0x48), `colony_collect_research` 0x2DD20 is "collect **pods**"
   (`+0x4C` → object 0x36), and `colony_collect_stored_object` 0x2DD70 takes the researched artifact `+0x1E`.
   The field semantics follow: **`+0x12` — ore**, **`+0x16` — RU**, `+0x1A` — fuel to collect, `+0x48` — pod
   progress, `+0x4C` — ready pods. `+0x12` is written as a dword at the ceiling
   (`MOV dword [ECX+0x12], 0x186A0`), not as two u16 — the earlier "pair of u16" was a decompiler artefact.
3. **An action's rate has up to three efficiency multipliers**:
   `points·K/100 → ×workforce/100 → ×eff[0]/100 → (×eff[1] for Factory, ×eff[2] for Research, ×eff[3] for Star
   Base)/100 → ×Δ/100`. Earlier notes mentioned only one.
4. **Worker-granting branches** in action 2 (after the 100000 threshold): `sel < 2` → `workers[sel] += 1`;
   `sel == 2` → `workers[1] += 1` **and** `workers[2] = workers[1]`; `sel == 0xB` → `workers[11] += 1` and
   `workers[10] = workers[11]` (plus event `0x4000` if `workers[10]` was 0); otherwise `workers[sel] += 1`. Then
   `sel = colony_pick_action()`.
5. **`colony_pick_action` 0x2E870** — **there is no 1-byte shift**: the weights are read as `+0x20+i`, the workers
   as `+0x2C+i`, the maxima as `(&0xC1024)[i·10]`; the conditions are `3·cost/4 < value` (not `cost/3`).
6. **Population growth** (`colony_production_tick`): `[+0x0C] += Δ`, and above 10000 a roll of `melee_rand`
   (LCG `0x41C64E6D/0x3039`, `(seed>>16)&0x7FFF`) with the condition `rand/330 < population·5/100`; on success the
   progress is 0, the population is +1, the ceiling is `build_cost(0, workers[0])`.
7. **`colony_create` 0x2D820**: the race is written to both `+0x09` and `+0x0A` (so our loader, which reads
   `+0x09`, is correct); `+0xB` = 100, `+0x38..0x3B` = 100, `+0x1F` = 3, `+0x1E` = 0xFF, and
   `+0x0C/+0x12/+0x16/+0x1A/+0x3C/+0x40/+0x44/+0x48/+0x4C` = 0.
8. **Excavation**: `progress += (rate·workers·seconds)/100` (which is `(/100·100)/100`), minimum 1 per tick; the
   field `digsite+6` is the **artifact object id** (70…122) handed over on completion (`object_consume`), not a
   "seed".
9. **The colony scenario** — table `0xC10DC` (26 × 0x0A: planet, race, value, x, y); `colonies_init_scenario`
   0x2D6E0 sets `workers[0] = 2` for colonies with value > 0x78 and `workers[3] = 1` for planet 461 — so the
   workers come from the scenario and the save, which is exactly what we read.

## 17. Economy implemented and its acceptance

Code: a new `Tools\game_sim\economy.py` (the whole tick), edits in `world.py` (world fields, `fleet_add_ship`,
events/sound/journal), `colony.py` (record fields), `app.py` (`App.advance` — the 1000 ms tick, `fleet_arrive` —
collections on entering orbit; the colony cache moved into `World`).

What works now:

- a **1000 ms** tick in `App.advance` (only while the clock is unpaused): `economy.production_advance` for all
  player colonies (`cls == 0`) plus `economy.dig_tick` for active dig sites;
- `production_tick`: apportion → the 12 actions of phase `DAT_000c10AC` → population growth; the phase
  `(phase+1) % 4` lives in `world.phase`;
- 7 actions: Factory (RU → `+0x44` → worker), Fuel Refinery (`+0x12` → `+0x1A` → fuel), Mines
  (`+0x12` += rate·`planet.mass`/16384), Landing Pod Factory (`+0x48` → `+0x4C` → pods), Refinery (`+0x12` →
  `+0x16`, ceiling `15000·(1+workers[7])`), Research (`+0x40`, flag 0x20 to the artifact), Star Base (`+0x3C` →
  a ship via `world.fleet_add_ship`, population −crew/2);
- `colony_collect_*` on entering orbit (`fleet_arrive` → `economy.collect_all`) and from the actions;
- dig sites: progress, goal threshold, `flags |= 4`, artifact collection (the object from `+6` →
  `object_consume`), workers returned to the race object, flag 1;
- `fleet_get_or_create` 0x2BD40 is needed for ship building: a fleet of the same race at the planet, not
  "orbital", capacity < 25; otherwise `fleet_create`.

**Verification (`--selftest`, 43 of 43):** apportion points `[0,0,45,50,0,50,0,0,39,0,0,0]` (sum 184 ≤ 200 because
of the `build_cost` ceilings); over 5 ticks ore 0 → 203, RU 0 → 3829, `c44` 0 → 11265, fuel in the inventory
1415 → 1566, phase 1; the pause holds the economy; population growth with `rng_next = 0` and `c10 = 40` gives 41;
at the `rate0 = 240` ceiling it does not grow; Star Base builds a ship (race 10, crew 18); the collections
`+0x1A → fuel` and `+0x4C → pods` work; the dig at 463 (race 10, rate 39, 20 workers, goal 70) gives 7 progress
per tick, completes in 10 ticks, flags 0x07, workers returned 200 → 220, object 116 consumed.

**Still `[U]` / open `[G]` for the economy:** a visual comparison of the numbers on the colony screen with the live
game (the tick changes the frame, while the reference frame was captured at time 0); the messages/sounds of events;
`production_advance` returns "days" (`(phase+1)/4`) which the main loop ignores — the phase lives in
`DAT_000e5854`, and whether it affects the UI/messages is unknown; the plausibility of the tempo (with `Δ≈104`,
`eff=100`, `workforce=100`, `points=10` an action's amount is ≈80 per tick, so the 100000 threshold is ≈1200 ticks
≈20 minutes of game time per worker — possibly `points` are larger because the population of 200 is spread over 12
shops); determinism of the population roll (the game RNG needs a fixed seed in tests, otherwise the test is
unstable); performance (`colony_apportion_points` reads its table from a file on every call — 26 file reads per tick
— so `_raw()` has to be cached); and the colony/station panel 0x1DA50, which is still not implemented. The colony
screen's own sliders and suitability bars are not affected by the tick, but `colony.bars_of` now shows live values,
so tests that compare exact numbers have to reset the tick or compare relative changes.

## 18. Facility selection: the original does not let the player pick a shop `[V]`

Verified in three independent ways:

1. **The colony screen handler has no mouse.** `colony_view_handle_event` 0x18310 (459 bytes) handles only event
   codes: `0x10/0x11` (redraw), `0x20/0x21` (`colony_update_sliders`), `0x40` (update the icon/sliders of the
   selected shop), `0x80/0x81` (open), `0x100` (close), `0x400` (`colony_toggle_redraw`), `0x4000` (object
   counters), `0x2000` (widget events: `[1]` = 3/4 → `interface_set_mode` — the top panel buttons, `[1]` = 5 →
   slider value → shop weight + `colony_update_facility_numbers`). There is no branch for "raw" mouse events
   (types 2/4/8) and none for the keyboard (`0x100`+scan code) on this screen.
2. **The facility icons are sprites, not widgets.** The 12 icons live in the sprite array
   `0xB001C + i*0x1E` (i = 0…11) and are drawn by `colony_view_redraw` 0x18950 in a loop with
   `set_draw_origin(0x14,0x14)`; the addresses `0xB001C`/`0xB0258` appear **only** in draw/load/free/update
   functions (`colony_view_redraw`, `colony_update_facility_icon`, `colony_load_facility_icons` 0x18E50,
   `colony_view_open` 0x18FE0, `colony_view_close` 0x191B0). There is no hit-test on them ⇒ an icon cannot be
   clicked.
3. **`sel` (`colony[+0x1F]`) is written by exactly two things:** `colony_create` 0x2D820 (`= 3` by default) and
   the economy — `colony_run_action` 0x2E2F0 (case 2 → `colony_pick_action` 0x2E870). No game input is in that
   list.

Consequence: "facility selection" is **not** a porting task. Our expectation that "the icons ought to be
clickable" was wrong, and the corresponding open item is closed as **"not a task"**.

## 19. What the original does have around the shops `[V]`

| mechanism | function | what it does |
|---|---|---|
| shop picture | `colony_update_facility_icon` **0x18C80** | `base + 2·workers − 1 + anim`, where `anim = 1` for the selected shop; **special case: shop 2 (Factory) always uses `base + 1`** (`MOV EDX,[0xB0294]; INC EDX` — checked in the assembly); with `workers == 0 && anim == 0` shops **3/6/9/0xB** are drawn with the base frame and the others are not reloaded (the icon keeps its previous picture) |
| highlight of the selected shop | `colony_select_facility` **0x18D90** | sets `anim = 1` on the `sel` icon and `anim = 0` on the previous one; for the pairs **2↔1** and **0xB↔10** both icons are reloaded (the pair shares a picture); with `sel == 0xFF` it sets `DAT_000b0014 = 1` (full frame redraw) |
| shop sliders | `colony_update_facility_slider` **0x18D50** | dims a shop's slider (`widget3` flag `0x80` = "disabled") when `workers[f] == 0`; **slider 0 (Factory) additionally when `sel == -1`** |
| event `0x40` | `colony_view_handle_event` 0x18310 + the economy | posted **only** by the economy (`colony_run_action` case 2, when the colony is the current planet and the colony screen is open) after granting a worker: it updates the picture of cell 3 of the right panel (the `sel` icon or the "empty" icon of group `0xB03C8 + kind*4`), dims slider 0 when `sel == -1`, calls `colony_update_facility_slider` + `colony_select_facility`, `play_sfx(0xF1C)` |
| right panel | `0xB0A54` (6 cells), `0xB0B08` (3 cells), `0xB09BC` (5 buttons) | column (601,4)-(635,264): cell 0 — the colony object (`object_value_by_compact(race)`), 1 — `0xDC001B`, 2 — RU `0xC80022`, **3 — the icon of the selected shop** (`+4` of the shop table entry, or the "empty" `STAR720` when `sel=-1`), 4 — ship/artifact (`FUN_00029980(colony[+0x0A])`), 5 — artifact/group icon; the buttons are Quadrant / System / Orbit / Colony / Control |

Where `sel` comes from: `colony_pick_action` 0x2E870 (§12) — priorities `3·cost(0)/4 < population` → shop 0, then
shop 7 (by RU), then shop 4 (by the fuel counter), otherwise the shop with the greatest weight among those that
still have room by `MAX_WORKERS`. `sel` is the **building priority of the Factory**: in action 2, when 100000
points are reached, the worker slot goes to `sel`, after which `pick_action` chooses the next one.

## 20. Prototype vs original for the shop pictures, and the plan

`Tools\game_sim\colony.py`:

| what | our code | original | status |
|---|---|---|---|
| picture formula | `facility_pic`: `base + workers*2 − 1 + (1 if idx == sel else 0)` | the same | ✓ |
| 0 workers and not selected | `base` for shops 3/6/9/0xB, otherwise `0` (not drawn) | the same (the icon is not reloaded) | ✓ (we do not cache the sprite — equivalent) |
| shop 2 (Factory) | `base + 2·w − 1 + anim` | **always `base + 1`** | ✗ mismatch |
| `sel` highlight | `idx == col["sel"]` | `colony_select_facility` | ✓ |
| slider disabled | `enabled = workers[SLIDER_IDX[i]] != 0`, plus `i == 0 and sel < 0` → off | `colony_update_facility_slider` | ✓ |
| panel cell 3 | `icon3 = +4` of the shop table when `sel >= 0`, otherwise the "empty" `KIND_ICONS_EMPTY` | the same | ✓ |
| sound `0xF1C` / flag `DAT_000b0014` | absent | present | not needed: we draw the whole frame and there is no selection sound (there is no selection) |
| icon clickability | none | none | ✓ (matches the original) |

The only fix worth making here: **shop 2 always uses `base + 1`** (one line in `facility_pic` plus a test), and
optionally a test asserting that "`sel` only changes through the economy".

Consequences for the plan: close the facility-selection item as "not a task" (with the reasoning of §18); the
items that genuinely remain are the artifact verbs (see `docs/subsystems/artifact-verbs.md`) and the
colony/station panel `FUN_0001da50` 0x1DA50 (mode 7/10/0xB) plus the starbase upgrades
`orbit_open_starbase_upgrades` 0x1C740, together with the deferred split-fleet positioning bug listed in
`KNOWN-ISSUES.md`. Acceptance for the `facility_pic` fix: `facility_pic(raw, kind, col, 2)` does not depend on
`workers`/`sel` → always `base + 1` for all 4 race sets; the selected shop's icon (`idx == sel`) is one frame
"brighter" (`base + 2·w`) and the others are `base + 2·w − 1`; clicking a shop icon on the colony screen changes
**nothing** (`sel` does not change), while `sel` is only changed by the economy tick; the reference frames do not
change (the reference was captured with `sel = 3`, shop 3 with a worker → the formula without the special case).

Remaining `[U]` here: the payload of `0x40` (`ui_post_event(0x40)` is posted without arguments, yet the handler
reads `param_1[1]` as the shop index — in our model that is not needed, and in the original it is either a dead
branch or the payload is substituted by `FUN_00015c10`/`FUN_00015ca0`, the 5-dword event queue); who posts
`0x20/0x21` was never looked for (the prototype recomputes every frame); `sel = 0xFF` ("no building selected")
does not occur in the start save, so "slider 0 disabled" is verified from the code only, not from the live game.

## 21. Panel anchoring: `gui_group_push` 0x23920

Any panel is placed as follows (step by step, exactly as in the code):

1. **Anchor** — the packed point `param_2 = x | (y << 16)`; the caller passes **the mouse coordinates from the
   event** (`*(int *)(param_1 + 0xc)`, where `+0xC` is `short x` and `+0xE` is `short y`). That is, the panel
   "grows" from the click point right and down by its group rectangle.
2. `x1 = g.x1 + X`, `x2 = g.x2 + X`, `y1 = g.y1 + Y`, `y2 = g.y2 + Y` (every panel's `g` starts at (0,0), so in
   practice `x1 = X`, `x2 = X + w`).
3. **Horizontal**, if `x2 > 0x27F` (639):
   - if `2·x1 − x2 ≥ 0` (the mirror fits on the left) → **mirror**: `x2 = x1`, `x1 = x1 − w` (in the assembly:
     `EBX = x2 − x1` (the width); `x2_new = x1`; `x1_new = x1 − EBX`);
   - otherwise → **clamp to the right edge**: `x2 = 0x27F`, `x1 −= (x2_old − 0x27F)`.
4. If `x1 < 0` → `x1 = 0`, `x2 −= x1_old` (shift right, width preserved).
5. **Vertical** — the same with `0x1DF` (479): mirror upwards (`y2 = y1`, `y1 = y1 − h`) or clamp to the bottom
   edge (`y2 = 0x1DF`, `y1 −= y2_old − 0x1DF`), then `y1 = 0` if `y1 < 0`.
6. Along the way: a copy of the 0x4C-byte descriptor into the group stack, `clock_pause`, and a `capture_rect`
   snapshot of the background (the panel restores it on `gui_group_pop`).

In short: **a panel always appears to the lower right of the cursor; if it does not fit it is reflected
(mirrored) to the other side of the cursor; if it still does not fit it is clamped to the screen edge.**

## 22. The anchoring rule checked against measured captures `[V]`

Widget frames are drawn in colour 8 (in a PNG that is RGB `55 55 55`). Detecting the colour-8 components gave the
cell frames of each capture (frames of neighbouring cells merge into one component). The shift is the found frame
minus the local coordinate from the panel's cell table:

| capture | found frames (screen) | local coordinates in the table | panel shift |
|---|---|---|---|
| transfer panel, Helios-3, colony 461 | left column (340,240)-(375,361); right (490,240)-(525,361) | (10,20)-(45,141) and (160,20)-(195,141) | **(330, 220)** |
| transfer panel, Helios-1 | (258,258)-(293,379); (408,258)-(443,379) | the same | **(248, 238)** |
| landing panel, Helios-1, Human race | left column (64,86)-(99,207); the "Colony" cell (214,86)-(249,121) | (10,20)-(45,141) and (160,20)-(195,55) | **(54, 66)** |

The user's observation is confirmed by this arithmetic: for the transfer panel (mode 10) **the bottom of the panel
coincides with the centre of the colony icon** (colony 461 stands at (330,380), so the shift (330,220) = `y − 160`,
where 160 is the group height), and for the landing panel (mode 8) the top-left corner of the panel coincides with
the **centre of the race icon** that was clicked (54,66).

Applying `push()` from §21 to the three cases:

| case | click (icon centre) | group | result of the rule | per the capture | matched |
|---|---|---|---|---|---|
| transfer 1 (461) | (330, 380) | (0,0,210,160) | `y2 = 540 > 479`, `2·380 − 540 = 220 ≥ 0` → mirror up: `y1 = 220, y2 = 380` | (330, 220) | ✓ |
| transfer 2 (Helios-1) | (248, 398) | (0,0,210,160) | `y1 = 2·398 − 558 = 238`, `y2 = 398` | (248, 238) | ✓ |
| landing (Helios-1) | (54, 66) | (0,0,210,170) | `x2 = 264 ≤ 639`, `y2 = 236 ≤ 479` → unchanged | (54, 66) | ✓ |

So the answer about the extreme right position is: the rule is different from a plain clamp — with `x2 > 639` the
panel is **mirrored to the left of the click point** (its right edge becomes the click point), and if the mirror
would cross the left edge (`X < width`) it is clamped to the right edge of the screen. Examples (click →
rectangle, group 210×160):

| click | result |
|---|---|
| (600, 380) near the right edge | (390,220)-(600,380) — mirrored left |
| (150, 380) | (150,220)-(360,380) — no mirroring in X (it fits) |
| (600, 60) near the top right | (390,60)-(600,220) — mirrored left |

## 23. Group rectangles of all panels `[V]`, from the `obj2_full.bin` dump

| mode | panel | group | w×h |
|---|---|---|---|
| 1 | RU exchange (`orbit_open_ru_transfer`) | `0xB1994` (0,0)-(210,150) | 210×150 |
| 3 | colony + dig (`orbit_open_crew_transfer`) | `0xB1AA8` (0,0)-(210,150) | 210×150 |
| 5 | race panel (`orbit_open_crew_transfer_race`) | `0xB26A0` (0,0)-(210,130) | 210×**130** |
| 6 | ship (`FUN_0001d8c0`) | `0xB2A88` (0,0)-(210,120) | 210×120 |
| 7 | starbase upgrades (`orbit_open_starbase_upgrades`) | `0xB1C40` (0,0)-(150,130) | 150×130 |
| 8 | landing (`orbit_open_create_colony`) | `0xB2350` (0,0)-(210,170) | 210×170 |
| 9 | excavation (`orbit_open_create_dig`) | `0xB2568` (0,0)-(210,150) | 210×150 |
| 10 | colony from orbit (`FUN_0001da50`) | `0xB2B7C` (0,0)-(210,160) | 210×160 |
| 0xB | dig from orbit (`FUN_0001da50`) | `0xB2D94` (0,0)-(210,110) | 210×110 |

Important: the mirror/clamp is computed from the **group rectangle**, not from the extent of the content. The race
panel (mode 5) has a group of 210×**130** while its content stretches to y≈401 — in the original that means
`capture_rect` remembers only 210×130 while the rest is drawn "on top" and is not restored; the content would still
run off the bottom of the screen if the panel were opened from a bottom cell (in the game the race panel only ever
opens from race icons — rows y≈45…190 — so the problem never shows).

## 24. What the prototype did before the fix, and the replacement algorithm

`Tools\game_sim\transfer.py::TransferPanel._layout` placed the content **at the cursor point** and clamped it, but
**by the extent of the content**, and **without mirroring**:

```python
ox, oy = offset
if ox + x_max > 0x27F: ox = 0x27F - x_max
if ox + x_min < 0:     ox = -x_min
if oy + y_max > 0x1DF: oy = 0x1DF - y_max
if oy + y_min < 0:     oy = -y_min
```

A numerical example — colony 461, click (330,380), panel mode 10: we got `oy = 479 − 141 = 338` (cells
348…479), while the game gives `oy = 220` (cells **240…361**, mirrored up). A 108 px discrepancy. For the landing
panel (click (54,66)) there is no discrepancy — it fits without mirroring.

The fix stores the group rectangle in `PANEL_TABLES` and replaces `_layout` with a literal `gui_group_push`:

```python
def _layout(self, offset):
    g = PANEL_TABLES[self.kind]["group"]          # (0,0,210,160) and so on
    x, y = int(offset[0]), int(offset[1])
    x1, y1, x2, y2 = g[0] + x, g[1] + y, g[2] + x, g[3] + y
    if x2 > 0x27F:                                # horizontal
        if 2 * x1 - x2 < 0:
            x2, x1 = 0x27F, x1 - (x2 - 0x27F)
        else:
            x1, x2 = 2 * x1 - x2, x1
    if x1 < 0:
        x2, x1 = x2 - x1, 0
    if y2 > 0x1DF:                                # vertical
        if 2 * y1 - y2 < 0:
            y2, y1 = 0x1DF, y1 - (y2 - 0x1DF)
        else:
            y1, y2 = 2 * y1 - y2, y1
    if y1 < 0:
        y2, y1 = y2 - y1, 0
    self.offset = (x1 - g[0], y1 - g[1])           # content shift
    self.rect = (x1, y1, x2, y2)                   # group rectangle on screen
    ...
```

Open points that had to be decided with that fix:

1. **Group vs content.** Taking the group (as the game does) lets the race panel (content to y=401 with a group of
   130) run off the bottom when opened from the lower cells. The choice made: the base rule is **the group** (as in
   the game) with a `[G]` safety net — if the **content** still leaves the screen after the game's rule, a minimal
   shift that brings the content in is applied.
2. **Click point.** In the game it is the mouse coordinates from the (press) event; in the prototype `self.mouse` is
   the position of the last click on a cell/marker; for the colony panel (mode 10) the click goes to a marker
   (cell 0x44), so the anchor is the click point inside the marker rather than the icon centre. The captures show
   that the click was exactly in the icon centre (the shift is exactly `y − 160`), so passing the click point gives
   no discrepancy.
3. **Order of the clamps.** X → X edge → Y → Y edge (mirror/edge on X first, then Y) matters when two edges are
   exceeded at once; the code does exactly that and the port repeats the order.
4. **`capture_rect`** in the original restores only the group rectangle; since we redraw the whole frame every time,
   restoring the background is unnecessary — but "no restore" does **not** mean "no background pass" (see §26).

## 25. Anchoring implemented `[V]`

`Tools\game_sim\transfer.py`: `group` (the group rectangle from the tables, §23) was added to `PANEL_TABLES`, and
`_layout` was rewritten literally from `gui_group_push` 0x23920 (anchor → mirror/clamp in X → in Y → clamp `≥ 0`).
The sliders are now kept "raw" (`sliders_raw`) and shifted on every layout; `self.rect` is the **group** rectangle
on screen and `self.content_rect` the extent of the content.

Verification:

| case | result | expectation |
|---|---|---|
| colony 461, click (330,380) | `group_rect = (330,220,540,380)`, cells (340,240) and (490,240) | as in the Helios-3 transfer capture ✓ |
| near the right edge, click (600,380) | `group_rect = (390,220,600,380)` (mirrored left) | `gui_group_push` rule ✓ |
| landing, click (54,66) | `group_rect = (54,66,264,236)`, cell 0 = (64,86) | as in the landing capture ✓ |
| ship panel near the bottom, click (100,470) | `group_rect = (100,350,310,470)` (mirrored up) | rule ✓ |
| race panel, click (200,380) | `content_rect` inside 639×479 | `[G]` safety net ✓ |
| frame (colony panel rendered after a click at 330,380) | colour-8 column frames: **(340,240)-(375,361)** and **(490,240)-(525,361)** | matched the capture 1:1 ✓ |

`--selftest` went 44 → **45** (a new "panel positioning" block); the reference metrics did not change.

## 26. The group-panel background: `gui_group_draw` 0x23F60

The defect: on the reference captures the pop-up panels have **a background** — a dark "veil" through which the
scene behind the panel is faintly visible — while the prototype drew panels **with no background at all**, so the
cells, numbers and sliders sat straight on the live planet surface and the widget looked fully transparent.

The causes:

1. **Incomplete reading of `gui_group_draw` 0x23F60.** Only the widget rules (`widget2`/`widget3`/`widget5`) and the
   geometry from `gui_group_push` 0x23920 were taken over; the first steps of the draw — blitting the captured
   background, `FUN_00015170(…, 3, 7)` and `FUN_00015210(…)` — were skipped. Those are exactly what creates the
   "semi-transparent background".
2. **A wrong conclusion recorded earlier.** "`capture_rect` restores only the group rectangle; we redraw the whole
   frame, therefore no background restoration is needed" is right about *restoring*, but the whole background pass —
   where the darkening and the bevel live — was dropped along with it.
3. **The knowledge existed but was not applied to the panels.** The same LUTs are described in
   `docs/subsystems/screens.md` (palette-frame formulas) and implemented in `colony.py`
   (`frame_luts`/`draw_frame` — the efficiency panel and the slider halos), but were never applied to the orbit
   panels.
4. **There was no acceptance for the background.** The reference frames were captured **without** panels and the
   `--selftest` blocks checked the panel's contents (numbers, icons) but not its frame, so the missing background
   showed up neither in metrics nor in tests.
5. **The panel titles were invented.** `_default_title()` returned "Transfer Crew", "Colony", "Dig Site" and so on,
   while in the EXE the strings live in the group descriptors (field `+0x2A`). As long as the title was not drawn,
   the discrepancy was invisible.

How the original does it `[V]`: `gui_group_push` 0x23920 (decompiler 17104–17200) copies the group descriptor
(0x4C bytes), shifts the rectangle (`+0` x1, `+4` y1, `+8` x2, `+0xC` y2), mirrors/clamps it to the edges (the rule
of §21) and calls `capture_rect` 0x643C0 — a snapshot of the area.

`gui_group_draw` 0x23F60 (17424–17518) on every repaint:

| step | code | what it does |
|---|---|---|
| 1 | `draw_sprite_at(<background>)` | blits the captured scene under the panel |
| 2 | `FUN_00015170(x1,x2,y1,y2, 3, 7)` | the **whole** rectangle through LUT_A `0xE0680` — the dark veil |
| 3 | `FUN_00015210(x1,x2,y1,y2)` | the bevel: bottom/right — LUT_B `0xE0880`, top/left — LUT_C `0xE0780` |
| 4 | `set_text_pos((x1+x2−w)/2−2, y1+0xC)` | the **title** from the descriptor (`+0x2A`), font 1, colour 0xF, no shadow |
| 5 | `widget1/2/3/5` | buttons, cells, sliders, numbers |

## 27. The darkening and bevel LUTs

The LUTs are built by `FUN_00015040(a, b)` 0x15040 (for the panels `a = 3`, `b = 7`) on a **6-bit** palette (like
`palette_lut`, hence `>> 2` from the 8-bit channels of `Screen.lut`):

```
v = a·((r6+g6+b6)/3 >> 2)
A[i] = (v + b·(10−a))/10 + 0x10              # 3·(avg>>2) + 49, /10, +0x10
B[i] = (v + (b−1)·(10−a))/10 + 0x10          # ... + 42
C[i] = (v + min(15, b+4)·(10−a))/10 + 0x10   # ... + 77
```

The order matters: the bevel is laid **on top of** the darkening, i.e. it applies to the already darkened pixel
(`B(A(x))`, `C(A(x))`), and the top-left corner passes LUT_C twice (`C(C(A(x)))`); the top-right, bottom-left and
bottom-right corners pass LUT_B once.

The range after the darkening is **0x14…0x27** (20…39) regardless of what was under the panel — that is exactly the
"some transparency" the defect report mentioned.

## 28. Panel titles from the descriptors (nine panels) `[V]`

| our kind | descriptor | size | title (`+0x2A`) |
|---|---|---|---|
| `race` | 0xB26A0 | 211×131 | `Crew Transfer` |
| `crew` | 0xB1AA8 | 211×151 | substituted on opening (`orbit_open_crew_transfer` 0x1C3F0) |
| `ship` | 0xB2A88 | 211×121 | `Ship Crew Transfer` |
| `ru` | 0xB1994 | 211×151 | `Resource Units Transfer` |
| `create` | 0xB2350 | 211×171 | `Create Colony` |
| `dig` | 0xB2568 | 211×151 | `Create Dig` |
| `colony` | 0xB2B7C | 211×161 | `Colony Transfer` |
| `digsite` | 0xB2D94 | 211×111 | `Dig Transfer` |
| `starbase` | 0xB1C40 | 151×131 | `Starbase Upgrades` |

The title of the crew panel (decompiler 10877–10887): if there is no colony or no dig, then when `colony == 0` or
`dig != 0` — `Dig Crew Transfer`, otherwise `Colony Crew Transfer`; when both containers exist —
`Colony and Dig Crew Transfer`.

## 29. The background verified against the cropped reference widgets `[V]`

Both cropped widgets are exactly the group rectangles, so they can be compared pixel by pixel (the PNG palette is
the screen palette, so indices compare directly):

| feature | reference | match |
|---|---|---|
| top row (`y1`) | all LUT_C over the darkened background → index **25** | ✓ ours is 25 |
| left column (`x1`) | **25** | ✓ |
| corner (x1,y1) | **26** = C(C(A(background))) | ✓ |
| bottom/right | LUT_B → **21…22** | ✓ |
| panel background | indices 20…25 (the scene under the panel is black ⇒ `A(0)=20`) | ✓ ours 20…24 |
| title | glyphs in rows **12…22** from the top of the group | ✓ the same rows |

The scene under the panel in the reference differs from ours (orange plasma versus a dark area in our frame), so
the **tone** of the veil differs (ours leans to index 23) — that is expected `[G]`: the rule is 1:1, not a
"fixed colour".

## 30. Background implemented and acceptance

A new module **`Tools\game_sim\frames.py`** — the shared group pass:

- `pal6_of(scr)` — a 6-bit palette from `Screen.lut`;
- `frame_luts(pal6)` — `FUN_00015040(3,7)` → `(la, lb, lc)`;
- `draw_frame(scr, x1, x2, y1, y2, la, lb, lc)` — `FUN_00015170` + `FUN_00015210` literally (inclusive rectangle,
  clamped to 0…0x255 / 0…0x1DF);
- `draw_title(...)` — the group title (font 1, colour 0xF, `y1+0xC`, centred with `−2`);
- `draw_group_bg(scr, rect, title)` — all of it together, to be called **before** the widgets.

Edits:

| file | what |
|---|---|
| `colony.py` | `frame_luts`/`draw_frame` are now references to `frames` (the colony screen behaviour is unchanged, reference 0.9989) |
| `transfer.py` | `load_group(va)` — reads the descriptor (rectangle + title); `PANEL_TABLES[kind]["group_va"]` replaced the hard-coded `group`; `TransferPanel.draw` and `StarbasePanel.draw` start with `frames.draw_group_bg(...)`; `_default_title` takes the string from the descriptor (for the crew panel — per the code of 0x1C3F0) |
| `app.py` | a new `--selftest` block "panel background" (46 → **47**) |

Acceptance — `py Tools\game_sim\app.py --selftest`, **47 of 47**; the "panel background" block checks:

1. plain `draw_group_bg`: interior = `A(pixel)`, top/left = `C(A(pixel))`, bottom/right = `B(A(pixel))`, corner =
   `C(C(A(pixel)))`, every index inside 0x10…0x28;
2. the `Colony Transfer` panel: a 120 px title in colour 0xF, background ≥ 30 % of the area (ours is 64 %), the frame
   corner per the formula, and a pixel **outside** the group unchanged;
3. the rectangles and titles of all **9** panels match the descriptors (the table of §28).

Reference frames without regression: menu 0.9998 / map 0.9572 / system 0.9997 / orbit 0.8876 / colony 0.9989 /
icom 0.9996 / prebattle 0.9963 / battle 0.9971; `intro_sim` 24/24; `sc3_formats\plasma` 5/5; GUI smoke
(`--screen orbit --transfer colony --smoke 800`) — exit 0.

Frames to look at: `py Tools\game_sim\app.py --screen orbit --transfer colony --shot out.png` (also `create`,
`race`, `crew`, `ship`, `ru`, `dig`).

## 31. Remaining open points `[U]` / `[G]`

1. `[G]` **Source of the background.** In the game the background comes from `capture_rect` at the moment of
   `gui_group_push`, i.e. a snapshot of the scene "as of opening"; we darken the **live** frame every time. The
   difference shows only if something under the panel animates (the planet in the orbit view is static).
2. `[G]` **Exact colours of the starbase buttons** (`widget1` sprites versus our lines in 0xF/8) — separate
   cosmetics, not part of this document.
3. `[U]` **Restoring the background on close.** We redraw the whole frame, so no `gui_group_pop` blit is needed; the
   "artefacts" of the original (group smaller than the content) are consciously not reproduced.
4. `[U]` **`capture_rect` with overlapping groups** (nested panels): the prototype only ever has one panel open, so
   this was never checked.
5. `[U]` The mode 7 (colony/station `FUN_0001da50` 0x1DA50, cells 0x44/0x45), 0x10/0xB and starbase-upgrade
   (`orbit_open_starbase_upgrades` 0x1C740) panels reuse the same frame but have not been implemented.
