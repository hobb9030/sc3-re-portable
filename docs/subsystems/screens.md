# Screen layouts of the reconstructed gameplay screens

This document is the layout map of every screen the prototype reproduces: which panel,
button, window or sprite sits where, which `.PIC` record it comes from, and which function
draws it. The screens are covered in the order they were rebuilt — main menu, quadrant map,
system screen, planet surface (orbit), colony, credits, ICOM, ship selection, battle and the
in-game menus — followed by the shared mechanisms they use (clock, sliders, suitability bars,
verb menu, crew-transfer panels), the reference-metric table and the method for verifying a
reconstructed frame against a reference capture.

Markers: `[V]` — taken from the code or the data and verified, `[G]` — hypothesis, `[U]` —
not established.

> The reference screenshots used during development (`Pics\Screens\*.png`,
> `Pics\Credits_sequence\*.png`, `Pics\Planet_Surface\Helios_*.png`) are captures of the
> original game and are **not published** with this repository. Every metric value below is
> kept as measured, but each "compare with the reference" statement means: capture your own
> screenshots from your **own** copy of the game and compare them with
> `Tools\sc3_formats\screen_ref.py`.

Reproducible tooling: `py Tools\sc3_formats\ui_tables.py all` prints and writes all element
tables (plus the credits text) to `SC3_analysis\notes\ui_tables.md`; `credits` dumps the full
credits text to `SC3_analysis\notes\credits.txt`.

---

## 1. How screen elements are built `[V]`

Screens are built in two ways: **code** places rectangles and pictures (`fill_rect`,
`draw_sprite`, `get_cached_picture`), while **elements** (buttons, toggles, slots) come from
descriptor tables inside object 2 and are copied into widget arrays.

Button descriptor (`widget1_add_n` 0x250D0 → array `0xE3568`, stride **0x1E**, maximum 16):

| field | meaning |
|---|---|
| +0x00 u32 | x |
| +0x04 u32 | y |
| +0x08 u32 | number of frames: 1 = button, 2 = toggle (frame = on/off) |
| +0x0C u32 | flags (initial frame/state) |
| +0x10, +0x14 | internal |
| +0x16 u32 | **picture-id** = `(file << 16) \| record` |
| +0x1A u32 | tooltip/text (usually 0) |

The second array (`0xE47B0`, stride 0x1E) holds flat dialog buttons (`widget2_add_n`).
Sliders/indicators/labels are separate arrays (strides 0x26/0x2A/0x22).

Main-menu buttons are not widgets but their own table `0xE5894` (stride 0x1D):
`+0 x, +4 y, +8 w, +0xC h, +0x10 active, +0x11 fill, +0x12/+0x13 frame colours,
+0x15/+0x19 texts`.

## 2. Command panel shared by all four screens `[V]`

All gameplay screens (Quadrant/System/Orbit/Colony) build the right-hand panel from **one and
the same** layout: 5 buttons **34×34** (not 36×36 — see §25.2) in the column `x = 602`,
`y = 290, 328, 366, 404, 442` (stride 38), sprites from **`STAR220.PIC`** (picture-id
`220:004 / 006 / 008 / 010 / 040` = Quadrant / System / Orbit / Colony / Control; the second
frame of each pair, `005 / 007 / 009 / 011 / 041`, is "pressed/off").
The tables differ only by address (`0xB2F64`, `0xB3138`, `0xB0DB4`, `0xB09BC`). Button
positions and the frames themselves are **verified pixel by pixel** against the reference
captures (§25).

Buttons 8 and 9 on the map go dim according to colony state (`colony_actions_available`,
`colony_is_player_active`); "Load" in the menu goes dim when there is no save file at all.

## 3. Main menu `[V]`

`ui_main_menu_draw` 0x30910 → `ui_main_menu_setup` 0x30840:

- `clear_screen(0)`, `draw_picture_id(1)`, `draw_picture_id(2)` — two background layers:
  `STAR000#1` (640×480 at (0,0)) and `STAR000#2` (42×480 at **(598,0)** — the right edge);
- 5 hit-boxes **36×36** in the column `x = 601`, `y = 289 + 38·i` (289, 327, 365, 403, 441),
  fields +0x11 fill 7, +0x12 frame 0xF, +0x13 frame 8; the **button text is empty**
  (`+0x15 = &0xA8C58 = ""`), so `ui_widget_draw_frame` 0x30210 returns immediately and neither
  fill nor frame is drawn; the names live in the tooltip field `+0x19`
  (**HyperMelee / Start new game / Load a game / Credits / Quit**) and are visible only in the
  pop-up tooltip (§25.2). In the reference frame the strip is `STAR000#2` **1.000**, i.e.
  nothing at all is drawn under the buttons;
- "Load a game" goes dim when there are no saves; when there are none, `draw_picture_id(0x23)`
  is additionally drawn at `(602, 328)` = the `x/y` of the second item + 1 (34×34);
- palette — `set_palette(palette_lut)`; actions: 0 → Hyper Melee 0x36E40, 1 → `load_game`
  `RESTART.DAT`, 2 → the load dialog 0x17E20, 3 → credits 0x13FF0, 4 → exit.

## 4. Control — the in-game menu `[V]`

`interface_menu_open` 0x16060 (on Esc/Control):

- background — `get_cached_picture(0xDC0020, 1)` (`STAR220` record 32);
- panel: `set_color(0x1A); fill_rect(2, 601, 251, 636, 286)` — i.e. the rectangle
  **(601,251)–(636,286)** under the row of buttons;
- 5 elements from table **`0xAEF88`**: `x=602`, `y=290…442`, 1 frame, sprites
  `220:0x23 / 0x24 / 0x26 / 0x21 / 0x27` — the items **Game Time / Game Rate / Configure /
  Continue Playing / Quit** (strings at `0xA1068…0xA10B4`);
- with no saves present item 1 goes dim (`widget1_set_flags(1,2,!any_save_file_exists())`);
- the clock stops (`clock_pause`) and the previous mode is remembered in `DAT_000aef84`.

## 5. Quadrant Map `[V]`

`galaxy_map_open` 0x1F940 → `galaxy_map_redraw` 0x206D0:

- **there is no background picture**: the map is filled with the flat colour **0x53**
  (`set_color(0x53); fill_rect_engine(0,0,0x255,0x1DF,2)` → the region (0,0)–(597,479)); in
  the reference frame colour 0x53 covers 279 724 px; `STAR220#0` (640×480) is needed only as a
  palette carrier (`read_picture_header(0xDC0000)`);
- right panel — `get_cached_picture(0xDC0001,1)` = **`STAR220#1`** (42×480 at (598,0),
  verified **1.000** on the button mask);
- **11 buttons** from `0xB2F64` (`x=602`, 34×34): toggles (2 frames) at
  `y = 4, 49, 96, 134, 172, 210` — the view (map rotation), names/importance and **4 status**
  buttons (colonies/artifacts/ships/fuel; sprites `220:0C, 0F, 13, 15, 17, 19`); below them the
  5 command-panel buttons;
- the **name filter** window: `fill_rect(2, 601, 85, 635, 93)` (colour 0) plus text from
  (604,86) in colour 0xC; the **galaxy rotation indicator** — sprite `STAR220#2` (34×5) at
  `(602, 40)`, with a 3×4 segment recoloured (`0x4A → 0x0C`) at
  `x = 602 + rot·0x22/0x168` (`galaxy_map_redraw` 0x206D0:
  `replace_color_rect((0xB2F3C·0x22)/0x168 + 0x25a, 0x28, 3, 4, 'J', 0x0C)`) — **this is not the
  fuel scale** (see `KNOWN-ISSUES.md`);
- the green target marker of the current fleet — sprite `0xE1C7C` at an offset `(sx−6, sy−6)`
  from the projection of the current system (`0xE1568 + 0xB4850·6`);
- system status icons: `galaxy_draw_status_icon` — a **24×14** rectangle for the icon, the
  picture at `(+1,+1)` and a **4×4** badge corner at `(+0x14,+1)`;
- state: current system `0xB4850`, star under the cursor `0xB2F30`, navigation mode `0xB2F32`,
  rotation angle `0xB2F3C`, filter `0xE1558`.

**Star colours and fuel reach.** Star colours come from `galaxy_star_fuel_color`: one way costs
`dist·0x28`, the round trip `dist·0x50`. With the starting fuel of 12 000 `[G]` (derived from
the conditions `dist·0x28 < fuel < dist·0x50`) the tutorial frame comes out exactly as in the
game: Salacia — green (there and back, price 3942), Eltanin — red (one way only, 10450),
Adapa — violet (out of reach, 17681).

### 5.1 Star projection — open question `[U]`

127 single "star" pixels (colours 0x10…0x1F) can be extracted from the reference frame.
Fitting the family `sx = cx + s·R·cos(θ+rot)`, `sy = y + 0xF0 − s·R·sin(θ+rot)/13`,
`R = hypot(x, z)` yields no more than 6 hits out of 121 — so the angle in
`galaxy_project_stars` 0x1F820 is not taken from `atan2(z, x)` (the function `FUN_0006e847` is
not decoded). The prototype currently uses an approximation (`world.project`), and that is
where the remaining ~4 % of the map mismatch comes from.

## 6. System — the solar system `[V]`

`system_view_open` 0x211C0 → `system_view_redraw` 0x230B0 (the draw order matters):

1. `clear_screen(0)` (the planet area's background is black, there is no fill);
2. right panel **`STAR400#0`** — 51×480 at **(589,0)**, record flag `0x0000` (no palette, so the
   LUT is not disturbed); the visible part of the strip is x 598…639; the left 9 columns
   (x = 589…597) match the reference at **0.9953**, row 441 matches exactly;
3. `gui_draw_all()` — the 5 buttons of `0xB3138` (see §2);
4. `system_view_draw_background` 0x22640 — the picture from table **`0xB32B8`**
   (`16 × u32`, index `system_id & 0xF`): `STAR400` records `29,30,31,32,34,35,36,37,33,
   39,40,41,42,43,44,38`, sizes 34…71 × 157…221, drawn at **(0,0)** — the "star/art of the
   system". For Helios (id 61 → 13) this is `STAR400#43` (71×221), verified **0.995**.
   Exceptions: system flag `0x80` — nothing is drawn; flag `0x20` — `0x190002D`;
5. `system_view_draw_planets` 0x22AD0: for each planet `push_draw_origin(x − r, y − r)` and the
   frame sprite (PLAN field `+0x1C` x, `+0x1E` y, `+0x20` r; sprite size `2r+2`), rotation
   frames — 32 consecutive records starting at the planet's picture-id (`+0x04`), cache
   `0xE2000`; the current planet (`0xB4852`) is animated (`planet_draw_orbit_anim`, frame change
   every 60 ms, `get_ticks` in ms) and gets the marker `planet_draw_orbit_marker(planet, 2)`.
   Verified 1.000: Helios planet centre (202,92) r=32 → `STAR457#32` 66×66 at (170,60); centre
   (412,93) r=11 → `STAR409#192` 24×24 at (400,82). The planets of a system stand in a row at
   `y ≈ 93` (the coordinates come from the static PLAN table, they are not computed);
6. `system_view_draw_planet_labels` 0x22450, `system_view_draw_hover` 0x22F70 (orbit marker — 4
   corners in colour 10 plus the tooltip `PLANET/MOON <name>`); when hovering a planet the
   corners of `planet_draw_orbit_marker` 0x226D0 are drawn (frame `planet_screen_box` 0x226A0:
   `(cx−r−1, cy−r−1)–(cx+r+1, cy+r+1)`, corner length `((y2−y1)+1)/4`) together with the
   tooltip `system_view_draw_planet_tooltip(-1, 0xB6, planet)` — x at the left edge of the
   planet (`planet.x − planet.r`, and `0x1A1` when `x + 0xB4 > 0x255`), y = 0xB6; the tooltip
   is not drawn for planets with flag `0x301`;
7. **system radar** (bottom left): `set_color(0x3F)`, `fill_rect(2, 0, 239, 236, 479)` =
   (0,239)–(236,479); orbits `draw_circle(1, 118, 361, orbit_r, 1, 1)`; planet dots
   `draw_circle(2, 118 + px, 361 + py, 3, c, c)` (colour from `0xB3310` by colony owner/artifact
   type); then `radar_draw_fleets`;
8. **fleet window** (bottom right): picture **`STAR400#1`** (357×237) at **(241,243)** (it
   agrees with the `x/y` fields of the record header), verified **0.994**; a **6×5** grid of
   ships (`0xE1CD0`), highlighting `0xE2484`, splitting `fleet_split_by_selection` 0x21850;
9. `draw_window_separator(0, 0x256, 0xED, 0xEC, 0x1DF)` — the 3D "groove" between windows:
   colour 0xF — the line (0,237)–(598,237) and (236,237)–(236,479); colour 7 — (0,238)–(598,238)
   and (237,238)–(237,479); colour 8 — (0,239)–(598,239) and (238,239)–(238,479); the pixels
   (236,239) and (598,239) in colour 7;
10. buttons 2 and 3 (`Orbit`/`Colony`) go dim according to `colony_actions_available()` /
    `colony_is_player_active()` (`widget1_set_flags(i,2,...)`).

The full specification of this screen — data, radar as a flight console, fleet control —
is in `docs/subsystems/system-screen.md`.

## 7. Orbit — the planet surface `[V]`

`orbit_view_open` 0x1B3E0 → `orbit_view_redraw` **0x1B340** (0x230B0 is
`system_view_redraw`):

- background — `get_cached_picture(0x2580002, 1)` (**STAR600** record 2, 640×480), then
  `draw_sprite_at(&0xE1510, 0, 0xF0)` — the **saved surface region** (a `capture_rect` snapshot
  of (0,240)–(597,480), 598×241; earlier it was wrongly called the "interface panel");
  after that the counters → `gui_draw_all` → `orbit_draw_colony_dig`;
- opening: `fill_rect(2,0,0xF0,0x255,0x1E0)` (clear the bottom), lists, widgets, cargo scroll,
  plasma allocation and palette, `orbit_draw_planet_surface`, `capture_rect`, `redraw`,
  tooltip;
- widgets `orbit_view_build_widgets` 0x1B490: **5 buttons** (`0xB0DB4`) — the command panel
  (`STAR220` 4/6/8/10/40 at (602, 290/328/366/404/442)), **0x44 = 68 cargo slots** (`0xB0E4C`,
  a 17×4 grid: x = 2+35k, y = 3/45/90/132, cell 35×42), **3 records** (`0xB1644`: colony marker,
  dig-site marker `STAR200#342`, the surface region (0,240)–(597,480) — widget `0x46`), slider
  `0xB16A0`, **17 suitability bars** `0xB16C8` (palette colours 0xB0–0xB5 = 176–181);
- the planet's plasma map — `plasma_map_alloc` 0x1E690 (buffer **0x4B000** = 640×480 bytes),
  `plasma_map_init` 0x1EDF0 (4 corners), `plasma_map_generate` 0x1E900 (diamond-square;
  heights are bytes 1…255, upper bound `DAT_000b0d70 = 256`), pixel colour = `(h>>3)+0xC0`
  (32 indices 192…223); the seed is `FUN_00061740(system·0xE1 + planet)` (`srand`), the
  generator uses `FUN_0006171c` (`rand`: `s = s·0x41C64E6D + 0x3039`, `(s>>16)&0x7FFF`) → **the
  heights and pixels are reproducible** (port: `Tools\sc3_formats\plasma.py`);
- surface drawing `orbit_draw_planet_surface` 0x1DED0: if the planet is in orbit and **not
  visited** (`planet_test_flag(planet,0x100)`) — clip (0,240)–(597,480), plasma, grid in
  colour 0: **13 horizontal** lines (`y = 0xF0 + (k·0xF0)/0xD`: 240, 258, 276, 295, 313, 332,
  350, 369, 387, 406, 424, 443, 461) and **25 vertical** lines (`x = (k·0x255)/0x19`: 0, 23, 47,
  …, 573); otherwise the picture **`STAR600#3`** (598×241 at (0,240));
- palette (`plasma_map_build_palette` 0x1E6E0, see `docs/data-formats/images-and-palettes.md`):
  `STAR600#1` (full) → `STAR600#0` (0–159) → markers 176–181 (green/yellow/red) → a gradient
  192–223 over the PLAN temperatures (+0x10..+0x14);
- counters: RU/fuel/pods — the 3 topmost cells (0–2), 17 crew races — cells 17–33, 2×17 ship
  groups — cells 34–67 (label `"N/K"`); race suitability — `orbit_update_suitability` 0x1DD20
  (recomputed at the cursor: `plasma_map_sample` + `race_planet_suitability`, bars in colours
  0xB0–0xB5); the contents of the cells are detailed in §7.3;
- dialogs on top: colony creation `0xB239C` (6 buttons), dig site `0xB25B4` (3), crew transfer
  `0xB1AF4` (4) and per race `0xB26EC` (9), RU exchange `0xB19E0` (3), Starbase upgrades
  `0xB1C8C` (10) + `0xB1DB8` (1).

### 7.1 Reference region → source table `[V]`

The reference is `Screen_Planet_Surface.png` (640×480, palette PNG):

| region | what it is | source |
|---|---|---|
| (0,0)–(597,239) top | cargo grid 17×4 (68 cells); lines y=45, 88, 132, 176 and x=37…597 (stride 35) | slots `0xB0E4C` + frames; background — `STAR600#2` |
| (598,0)–(639,239) top strip | panel from the background | `STAR600#2` (matches **1.0000**) |
| (0,240)–(597,479) bottom | surface plasma + 13×25 grid (colour 0) | `plasma_map_*`; when visited — `STAR600#3` |
| (598,240)–(639,479) bottom strip | the 5 command-panel buttons | `STAR220` 4/6/8/10/40 at (602, 290…442) |
| cells 0–2 (2…107, 3…45) | RU/fuel/pods and the numbers | objects `0x47/0x48/0x36` + `orbit_draw_resource_counters` |
| cells 3–16 (y=3…38) | 14 items/artifacts; in the reference only cell 3 is occupied — **ICOM** (`STAR200#0x15C`) | `orbit_view_build_lists` 0x1B8D0 (`cat == 1`, `state == 0xFFFF`) |
| strip (2,38)–(597,44) | grey backing under the artifacts (those cells are 7 px shorter) | the `widget3` strip `0xB16A0` (`slider_set_max(0, 0xB0D92)`) |
| cells 17–33 (row y=45) | 17 crew races with numbers | `orbit_draw_crew_counters` (`cat == 2`, race on the player's side) |
| cells 34–67 | 2×17 ship groups, `"N/K"` | `orbit_draw_ship_counters` + `orbit_view_refresh_ship_slots` |
| surface | colony and dig-site markers | `0xB1644#0/#1` (`STAR200#342`) |
| palette | 224/256 = `STAR600#1`+`#0`+markers; the remaining 32 — the gradient | `plasma_map_build_palette` |

Verification: the reference strip (598,0)–(639,239) matched `STAR600#2` **1.0000**; the palette
is explained by the composition at 224/256 (the 32 "missing" entries are the gradient), the
gradient is fitted by the formula `v(k) = (tmax·255)/254 − k·(tmax−tmin)·8/254` (it converged on
the reference at tmin=60, tmax=110); the surface plasma is reproduced by the port
(`plasma.py`), checked in `--selftest`.

### 7.2 Implementation status `[V]`

The screen is assembled in `Tools\game_sim` (`--screen orbit`, `--shot`, `--selftest`):

- background `STAR600#2`, the surface (0,240)–(597,480) — plasma from `plasma.py` (seed
  `system·0xE1+planet`, amplitude 56 = `DAT_000b0d7c·8`), the grid of **13 horizontal and 25
  vertical lines** in colour 0 (the clip is the surface region only: the vertical lines start at
  y=240, otherwise the line x=0 would paint over the top — caught by comparison, fixed);
- planet visited (`planet_test_flag(planet,0x100)`) → `STAR600#3` (598×241 at (0,240));
- 68 slots `0xB0E4C` — fill 0 and frame in colour 8 (`widget2_draw_one`); 5 buttons `0xB0DB4`;
  colony marker (`race_colony_icon` 0x1E580 → `STAR200#0x152+group`, coordinates — `+2`/`+4`
  of the colony record, clamped to `0x11…0x232`/`0xF0…0x1BD`); clock `(0,469)–(75,479)`; the
  fuel number — `orbit_draw_resource_counters` (slot 1);
- palette — `plasma_map_build_palette`: `STAR600#1` → `#0` (0–159) → markers 176–181 →
  gradient 192–223; in the reference 224/256, at temperatures (60…110) — **256/256**.

`--selftest` metrics (36 of 36): orbit — indices **0.8876**, ΔRGB **0.65**, palette
**256/256**; the cell strip (0…179) differs from the reference by only **118 px** out of
107 640 (66 — the mouse cursor in the reference frame, 21 — the reference has fuel 1315, the
save has 1415); the right strips **1.0000**, the surface (plasma outside the grid) **0.7302**, a
visited planet → `STAR600#3` **1.0000**; the characteristics tooltip — **1.0000** (see §7.4
item 7). The panel cells are filled with object icons and numbers — §7.3.

Still open `[U]`: cargo scrolling, the suitability bars, the Orbit dialogs, pixel-exact plasma
(0.7302).

### 7.3 The cell panel: objects, crew, ships `[V]`

Verified against the reference: **18 occupied cells** — 0, 1, 2, 3, 17…26, 34…37; the icons
match the `STAR200` records **pixel for pixel (1.0000)**, and the occupied cells match the
reference.

**Object record** (`object_get` 0x292A0 → `&object_table + id·0x11`, table **0xB49C0** of
object 2, 123 records of **0x22**):

| offset | type | field |
|---|---|---|
| +0 | u16 | state: `0xFFFF` — the object is the player's, `0xFFFE` — not |
| +2 | u32 | icon picture-id (`0xC80000\|rec`, `STAR200`) |
| +6 | u16 | category: 0 resource, 1 item, 2 crew, 3 ship |
| +8 | u16 | flags (bit 2 — "on the flagship") |
| +0xA | u32 | counter (RU/fuel/pods — a number, crew — people) |
| +0xE | u32 | pointer to the name (widget tip) |
| +0x12/+0x16/+0x1A | u32 ×3 | verb functions (`obj_verb_*`) |

Only the mutable part goes into the save (`save_chunk_objs` 0x29B90) — **8 bytes** per object
starting at **0x3018** (984 = 123·8; the `DIGS` block starts right after it at 0x33F0):
`{state, flags, counter}`.

- **Cells 0–2** — objects `0x47` Resource Units (icon `STAR200#0x22`, 1278), `0x48` Fuel
  (`#0x24`, 1415), `0x36` Landing Pods (`#0x00`, 5) — table `DAT_000e1508`.
- **Cells 3–16** — objects with `cat == 1` and state `0xFFFF`, in ascending id order; in the
  save that is **ICOM only** (`0x37`, icon `STAR200#0x15C`) → cell 3. This is exactly what used
  to be "not found": the ICOM icon is not in the background but in the cell panel. Clicking it
  goes `widget2_handle_event` → `orbit_object_menu` 0x1CA90 → the verb "Talk to"
  `obj_verb_icom_talk` 0x29C90 → `race_dialog_start('\v', 0xD2B)` (the same ICOM screen as F5).
- **Cells 17–33** — `cat == 2`, state `0xFFFF`, race (`FUN_000294f0` 0x294F0) on the player's
  side (`race[+2] == 0`): Chmmr, Human (200), Mycon, Orz, Pkunk, Spathi, Syreen, Ur-Quan,
  Utwig, Vux — **10 cells**. Object `0x13` in the race table yields `0xFF` (`case 0x13: break`),
  so "Ploxis CEO" (`STAR200#0xA9`) does **not** get into the panel.
- **Cells 34–67** — `orbit_view_refresh_ship_slots` 0x1BD90: cell 34 = the **flagship** (fleet 0,
  type 3, object `0x1E`), then the ships of all own fleets at the planet (flag 2 `0x80`), without
  the flagship; with `colony_has_facility` (`colony[+8] == 0` and `colony[+0x37] != 0`) the
  second row starts with `0x4A` Starbase. The reference holds the flagship and three type-10
  ships (object `0x25`, `STAR200#0xD9`) and no Starbase (`colony[+0x37] = 0` for colony 461).
- **Numbers**: fill 0 and text in font 2 in white (0xF), row height `h = 6`. Resources — fill
  `(x+1, y2−h)…(x2−1, y2−1)`, text against the right edge `x2`; crew and ships — fill one pixel
  higher, text up to `x2−1`. The ship format is `"<crew>/<capacity>"` (`orbit_draw_ship_counters`
  0x1E3C0: numerator `ship[+1]`, denominator `FUN_000297d0` 0x297D0 by type and upgrade: type 3
  → 40, type 10 → 18). The number is drawn for **zero** as well (the check
  `*(int*)(object+2) != 0` tests the picture-id, not the counter).
- **Cell geometry** (`0xB0E4C`, i32 fields +0/+4/+8/+0xC): x = 2+35k, rows y = 3/45/90/132;
  y2 = 45/87/132/174, **but for cells 3…16 y2 = 38** — that is why the grey strip
  (2,38)–(597,44) in colour 8 shows under the artifact row. The frame is colour 8, the icon is
  34×34 at `(x+1, y+1)` **without transparency** (STAR200 icons carry their own black
  background, hence the 1.0000 match).

### 7.4 Calibration against the `Helios_*` frame series `[V/U]`

12 frames — the orbit of each planet of the **Helios (No. 61)** system: 458…468 (Helios_2A/3A/
6A/7A are moons, marked `0x80` in the table). Which frame belongs to which planet is decided
**by the palette**: `planet_palettes.fit_temps` fits (tmin, tmax) from the 192–223 gradient, and
for every frame the pair is **unique**, after which the palette reproduces **256/256**:

| file | planet | tmin..tmax (palette) | match | file | planet | tmin..tmax | match |
|---|---|---:|---:|---|---|---:|---:|
| Helios_1 | 458 | 31..207 | 0.505 | Helios_5 | 464 | 84..173 | 0.318 |
| Helios_2 | 459 | 3..56 | 0.453 | Helios_6 | 465 | 112..155 | 0.726 |
| Helios_2A | 460 | 35..86 | 0.431 | Helios_6A | 466 | 63..177 | 0.650 |
| Helios_3 | 461 | **60..110** (table: 157..233) | 0.731 | Helios_7 | 467 | 68..185 | 0.498 |
| Helios_3A | 462 | 30..152 | 0.637 | Helios_7A | 468 | 11..36 | 0.326 |
| Helios_4 | 463 | 12..60 | 0.680 | — | — | — | — |

The match is measured over palette indices outside the grid lines (dense: 127–128 thousand
pixels), amplitude 56. For Helios_3 the palette yields (60…110) although planet 461 has
(157…233) in the table — **this is not a table error**: see item 0 below.

0. **Colony planets are terraformed `[V]`.** `colonies_init_scenario` 0x2D6E0 copies the **race
   profile** onto the planet for each of the 26 starting colonies:
   `planet[+0x10] = race[+9]` (tmin), `planet[+0x14] = race[+0xD]` (tmax),
   `planet[+0x18..+0x1B] = race[+5..+8]` (O2/N2/NH3/CH4). For race 10 (Human) the profile is
   **60…110**, O2 100, N2 100, NH3 0, CH4 0 (`race_planet_suitability` 0x28560 reads the same
   fields). That is why in the game Helios-3 reads "TEMPERATURE: 60 - 110" and has an orange
   surface, although the PLAN table stores 157…233 and gases 42/29/24/160 — the table holds the
   state *before* the colony. The prototype now does the same (`world._terraform_colonies`), and
   the palette of each of the 12 frames reproduces **256/256** (checked: the `phy` frames of
   Helios_* ↔ `App(screen="orbit")`).

What those frames confirmed:

1. **The seed** `system·0xE1 + planet` is correct for all 11 planets (neighbouring seeds give
   ~0.05, i.e. noise).
2. **Amplitude 56** (= `DAT_000b0d7c(7)·8`) is confirmed (at 48/52/60 the match is noticeably
   worse).
3. **The generation order is the decompiled one**: all 24 corner orders, 24 edge orders and 24
   child orders (and their combinations) were tried — the base variant (`top→right→bottom→left`,
   `TL→TR→BR→BL`) is the best (0.73 against ≤0.36 for the closest alternative), i.e. **nothing
   is swapped**.
4. Level 1 of the map matches completely in every frame; the quadrants: TL 0.79…0.97, TR
   0.38…**1.000** (Helios_6 — pixel for pixel), BL 0.78…0.85, **BR 0.06…0.30** — the remainder.
5. The remainder is a **systematic shift of +1…2 quanta** (8–16 in height) in the bottom-right
   quadrant: the structure is the same, the values are slightly higher. Checked and rejected:
   rounding of means/deltas (+0/+1/+2, floor/trunc/round), clamping to 1…255, recursion depth
   (`stop` 1/2/0), skipping `rand` at `step=0`, shifting the `rand` stream before BR (Δ −6…+6),
   reflections — **`[U]`**.
6. **The artifact and "Dig" (Helios_4).** The difference
   `Helios_4_withAnomaly` ↔ `Helios_4_NoAnomaly`: the item icon in cargo slot No. 4
   (143–176, 6–37) and the **dig-site marker** — sprite `STAR200#0x15A` at (283,403) for a
   position of (300,420) — matched **1.000**. In the prototype the marker is drawn from the
   `DIGS` records of the save (**offset 0x33F0** — corrected, it used to be 0x3400, when the
   last "record" was read out of `COLO` and produced a false dig site on planet 461); the colony
   icon is `race_colony_icon` (`STAR200#0x152+kind`).
7. **The characteristics tooltip `[V]`.** `system_view_draw_planet_tooltip` 0x227C0 is
   implemented in the prototype: the lines `PLANET/MOON <system> <number><letter>`,
   `COLONY %d%%` (planet flag `0x10`, the percentage is colony `+0x38`), `ANOMALY`/`DIG` (flag
   `0x20`), `RESOURCES:   %9d`, `TEMPERATURE: %3d - %3d`, `OXYGEN/NITROGEN` (second column
   `x+0x5C`), `AMMONIA/METHANE`; font 2, row step 8. It matched **1.0000** on 10 of the 12
   frames (Helios_4 — 0.92: the user's save has a dig site there, while our starting save has
   dig sites on planets 57…122).

## 8. Colony `[V]`

`colony_view_open` 0x18FE0 → `colony_view_redraw` 0x18950. Verified against
`Colony_Surface.png` (a Human colony on Helios-3, planet 461, race 0x0A → `race_get_kind`
0x286E0 = **2**): **indices 0.9989, ΔRGB 0.17, palette 256/256**. The remainder is only the save
state of the reference frame (`c12=650`, `c16=2053`, `c44=65000`, the item counters 2054, the
clock day/time) and the mouse cursor in the frame.

### 8.1 Draw order `[V]`

`colony_view_redraw`: landscape → panel `STAR220#31` → efficiency panel → 12 facility icons →
frames and labels of the 7 sliders → facility numbers (`colony_apportion_points`) → item numbers
in the slots → `gui_draw_all` (buttons → icons/slots → sliders → indicators) → counters
(`colony_draw_counters`). Then the game draws the clock (widget 6).

### 8.2 Elements `[V]`

| element | source | geometry/fields |
|---|---|---|
| Landscape | `STAR715` rec `planet % 0x15` (640×480) | palette — `read_picture_header(planet%0x15 + 0x2CB0015)` = rec `planet%21+21` |
| Panel | `STAR220#31` (42×480) | (598,0); it contains black "wells" for the 6 indicators |
| 5 buttons | `0xB09BC` (stride 0x1E) | (602, 290+38k), `STAR220#4/#6/#8/#0A/#28`; the current tab — frame `+1` |
| 6 icons | `0xB0A54` (stride 0x1E) | (601, 4/49/94/139/184/**230**)-(635, 38/83/128/173/218/264), sprite at (x+1,y+1), frame `fill_rect(1)` in colour 8 |
| 3 slots | `0xB0B08` | (2,3)/(37,3)/(72,3)-(37/72/107,45), sprites `STAR200#0x22/#0x24/#0x00` at (x+1,y+1) |
| 6 indicators | `0xB0B64` (stride **0x2A**) | (603, 41/86/131/176/221/**267**)-(635, 44/89/134/179/224/270) |
| 7 sliders | `0xB0C60` (stride 0x26) | `+0` x1, `+4` y1, `+8` x2, `+C` y2, `+10` thumb size, `+14` min(1), `+18` value, `+1C` max(55), `+20` flags (**0x48**), `+22` label |
| 12 facilities | tables `0xB03E8`/`0xB0550`/`0xB06B8`/`0xB0820` by `race_get_kind` (stride 0x1E) | `+0` base picture, `+4` the "empty" variant (STAR720) |
| Efficiency panel | `FUN_00015170(0x1FA,0x252,0x1B0,0x1DC,3,7)` + bevel | texts with `draw_text_shadowed` (the other labels have **no** shadow) |
| Clock | `widget6_draw_one` 0x27E80 | (0,469)-(75,479), frame in colour 7, `"Day %d, %03d:%02d"` |

### 8.3 Formulas taken from the code `[V]`

- **Palette frames.** `FUN_00015170(x1,x2,y1,y2,3,7)` passes the pixels of the region through
  LUT_A `0xE0680`, then `FUN_00015210` lays the bottom/right through LUT_B `0xE0880` and the
  top/left through LUT_C `0xE0780`; the top-left corner passes LUT_C twice, the bottom-left only
  LUT_B. The formulas: `v = 3·((r+g+b)/3 >> 2)`, `A=(v+49)/10+0x10`, `B=(v+42)/10+0x10`,
  `C=(v+77)/10+0x10` (the palette is 6-bit, as in `palette_lut`).
- **Slider** (`widget3_thumb_rect`): `h = (y2−y1)/2`,
  `tx1 = ((x2−x1)−h)·(v−min)/(max−min) + x1`, `tx2 = tx1+h`. Drawing: black background, fill in
  colour **2** (there are workers — flag 0x80) or **4** (no workers), outline 0x15, lines 0x1A
  (bottom and right), thumb: fill 7, outline 0x37, lines 0x1F (left and top). The label — font 2,
  colour 15, no shadow, at `(x1−8, y1−10)`.
- **Indicator** (`widget4_draw_one` 0x271F0): first a black background over the whole rectangle,
  then — only when `value != cur` — columns of 2 px with a step of 3 (`x = 0,3,…,30`), the colour
  is `+0x1E` when `x < fill_pos−x1`, otherwise `+0x22`;
  `fill_pos = x1 + (value−cur)·(x2−x1)/(prev−cur)` (start: `cur=0`, `prev=100` →
  `x1 + value·32/100`). The values come from `colony_update_sliders` 0x18AA0: 0 —
  `c10·100/max(1,cost(0,w0))`, 1 — `c12/1000`, 2 — `c16/max(1,cost(7,w7)/100)`, 3 — `c44/1000`,
  4 — `c3c/1000`, 5 — `c40/1000` (the first three are at least 1); `cost` is
  `build_action_cost` 0x2DFF0 over table `0xC1024` (base `+1`, per `+5`).
- **Facility numbers.** `colony_apportion_points` 0x2E030 splits `c10` by the weights
  `COLO+0x20..+0x2B` proportionally to `colony_build_cost` 0x2DFB0 (type 2 is skipped when
  `sel=-1`, type 9 when `COLO+0x1E=-1`), and the remainder is handed to those that got too
  little, by their weights; the number is printed at `(x2, y1−10)` of the slider, the value index
  being `0xB03C0[i] = (2,3,5,8,9,0xB,6)`. For 461 these are 45/50/50/39/0/0/0.
- **Counters** (`colony_draw_counters` 0x184E0): font 2, colour 15, **no shadow**, at the right
  edge `widget2(i).x2`, `y = y2−6`: 0 — `COLO+0x10` (u16), 1 — `+0x12`, 2 — `+0x16` (u32);
  3 — `+0x44/1000` + `"%"` (when `sel != -1`), 4 — `+0x3C/1000` + `"%"`, 5 — `+0x40/1000` + `"%"`
  (when `COLO+0x1E != 0`); the 6th is not drawn.
- **Item numbers** (`colony_draw_object_counts` 0x18870): 3 slots, objects `0xB0988` —
  **the bytes** `0x47, 0x48, 0x36` (`object_get` takes a `char`); the `OBJS` record — 121 × 8
  bytes from object 2 in the save (`0x3028`): `+0` flags (condition `!= 0`), `+4` quantity. A
  black plate `(x1+1, y2−h−1)-(x2−1, y2−1)` and the number against the right edge `x2` at
  `y2−h` (h = height of font 2 = 6); for 461 these are 1278 / 1415 / 5.
- **Facility icons** (`colony_update_facility_icon` 0x18C80): picture = `base + 2·workers − 1 +
  anim`, `anim = 1` only for the selected facility (`colony_select_facility` 0x18D90); with 0
  workers only facilities 3/6/9/0xB are drawn, with their base frame (the others have an empty
  sprite). `set_draw_origin(20,20)`, the position comes from the header of the loaded `.PIC`
  record.

### 8.4 Icons of the right strip `[V]`

0 — `object_value_by_compact(COLO+9)` (the race object), 1 — `STAR220#27`, 2 — `STAR200#0x22`,
3 — the `+4` picture of the selected facility (`0xB03C8[kind]` when `sel=-1`), 4 —
`FUN_00029980(COLO+0xA)` (+2 when `COLO+0x37 == 0`), 5 — `0xB03D8[kind]` when `COLO+0x1E == -1`,
otherwise `FUN_000299A0(COLO+0x1E)`.

## 9. Credits `[V]`

`FUN_00013FF0` 0x13FF0 — entered from the menu (item 3, `main_menu_loop` 0x30A10) and from the
game finale (`FUN_00012CD0` 0x12CD0, variant `param_1 = 1`); the script is table **`0xAE82C`**:
**272 records** of 6 bytes `{u16 type; u32 text}`. The text is a direct pointer into the EXE data
segment (`text_get` 0x136C0 returns it as is; these are not the encoded ids `0xF0…` of
`SC3STR.DAT`). Types:

| type | count | meaning |
|---|---:|---|
| 0–3 | 19 | **page**: a STAR800 picture (value `0x03200000\|rec`) + a quadrant |
| 4 | 50 | section heading |
| 5 | 203 | name; `"name:role"` — split on `:` (90 of them; the left part may be empty, `":Vux"`) |

**19 pages** (the picture records are at indices 0, 14, 26, 46, 60, 75, 94, 111, 126, 138, 154,
171, 187, 203, 214, 237, 244, 250, 264); the reference frames are one per page (19 files).

**Rendering `[V]`.** The screen is 640×480, the background black (`clear_screen(0)`); palette:
`read_picture_header(0x3200000)` — STAR800#0, indices 0…47 (index **15 = white**) + the palette of
the page picture (`load_sprite`, `pal_off = 144` → indices 48…247); the service index **255** is
the "developing" animation. The 430×320 portrait is drawn **at half size** (`FUN_00013df0`: every
2nd pixel and every 2nd row) → 215×160 in the quadrant given by table `0xAE80C/0xAE810`: type 0
→ (25,25), 1 → (400,25), 2 → (25,295), 3 → (400,295). The text is font 1 (`load_font(1)`,
`DAT_00115430 = 12`): `x0 = (0x27F − W)/2`, `y0 = (0x1DF − 12·H)/2`, `H` = 2·headings + names,
`W` = max(heading — `text_width`; name — `+0x10`; "name:role" — `min(+0x24, 0x13F)`); a heading
is at `y0+12` with a step of 24; a name has a step of 12 at `x0+16` (**leading spaces count**),
the right part of "name:role" is at `x = 589 − width(role)`.

**Animation `[V]`.** A line is drawn in colour 255, palette[255] rises 0→62 over 32 steps ×
20 ms (`FUN_00013f60`) — "developing from black into white"; then the line is redrawn in colour
15. Empty lines (`''`) are simply a 640 ms step (Harika has two of them after "LEGEND…"). After
the last line of a page: a pause of 2000 ms, `fade_out_palette` (64 steps of `c·i/64`,
palette[255] = 0), `clear_screen(0)` → the next page (portrait → lines). Start: music fade of
2000 ms + pause of 2000 ms → track 6. Finale: the music fades, the palette fades, a black screen
for 3000 ms → menu + a random ambient (`music.py`). Any input (key/mouse) interrupts the show
(`break` on `poll_event`). A full show is ≈ 3.5 min (253 lines × 0.64 s + 19 transitions ×
~2.2 s).

**Verification `[V]`, 19/19 frames.** Indices: the picture is **1.0000** on every page (the
remainder is text lying over the portrait: 14 lines), the text is **1.0000** (white mask), the
palette is **256/256** (index 255 = `(251,251,251)` — the tail of the 62/64 ramp). Two frames
were captured mid-state and are reproduced as well: `credits19_LK` — the last line in the middle
of developing (palette[255] = 170 = step 21), `credits14_Daktaklakpak` — the start of the
fade-out (the whole palette ×63/64, 256/256 by the formula `c·63/64`).

**Implementation:** `Tools\game_sim\credits.py` (data/layout/render/timeline) + `--screen
credits`, `--shot … --credits-page K --credits-lines N --credits-shine T --credits-fade I`;
music — `music.py` (see `docs/data-formats/audio.md`). `--selftest` checks all 19 frames.

## 10. ICOM `[V]`

The ICOM dialogue — theme `race_dialog_start('\v', 0xd2b)` 0x56460; for `param_1 == 0x0B` the
mode `dialog_text_only = 1` is switched on (0x62283…0x62294):

* text — `push_text_context(10, 0x28, 400, 400)` = **(10,40)–(400,400)**, font **1** (row height
  12), indent 4 → the text starts at **(14, 40)**, step **12**;
* the portrait window (428×320 at (100,47)) is **not** switched on;
* the background palette — `0x3200001` (`STAR800#1`: `pal_off=0`, `pal_len=768`).

**Frame `[V]`.** `dialog_redraw` 0x56890: background — `get_cached_picture(0x3200001)` =
`STAR800#1` (640×480 at (0,0)); then `dialog_draw_portrait` from table `0xDA048`: (race **0x0B**,
key **2**) → **`STAR800#22`**; for the race `'\v'` the portrait is drawn with `set_draw_origin(0,0)`,
i.e. over the whole screen (the pixels of `#1` and `#22` are identical 1:1, only the palettes
differ — 3 bytes). After drawing — `dialog_palette_restore` 0x56380 (indices 0xFC…0xFF): 0xFC grey
`(0x32,0x32,0x32)`, 0xFD yellow `(0x3F,0x3F,0)`, 0xFE/0xFF white. Against the reference:
**indices 0.9996**, palette **256/256**, ΔRGB **0.05**; the remainder is 113 px of the mouse
cursor in the reference (not part of the render).

**Answer list `[V]`.** Start of a conversation: node **3328** "ICOM online." →
`ui_choice_list_screen` 0x56DF0 with the context (10,40,400,400), font 1; the reference shows the
list **34170**:

| No. | text |
|---|---|
| 0 | Who am I talking to? |
| 1 | Um... Hello? |
| 2 | Yes. Hi. What is it? |

Positions: x = **14**, y = **40 + 12·i**. Colours: **0xFD** (yellow) for the item under the
cursor, **0xFC** (grey) for "asked", **0xFE** (white) for the rest. The reference highlights item
1 ("Um... Hello?") — the selection state at the moment of the capture.

ICOM verbs/lines `[V]`: `obj_verb_icom_examine` 0x29C60 ("ICOM is operating normally.",
`0xA7120`), `obj_verb_icom_talk` 0x29C90 (called with 0 it returns the label, with 1 it executes),
ICOM dialogues `0xD05/0xD06/0xD07` (battle offer), `0xD1A` (`event_icom_gameover` 0x10FC0); the
lines are the pointer table `0xDBB70` ("So long, ICOM." and others).

**Implementation.** `Tools\game_sim\icom.py`: `IcomSession` — a regular `DialogSession` of race
`0x0B` (see §12), theme drawing (background `STAR800#1` → portrait `STAR800#22` →
`dialog_palette_restore` → line/answer list), `App.draw_icom`, `--screen icom` and `--shot`; the
pair `("icom", "Icom_Screen.png")` in `--selftest` (**36 of 36**). In the GUI the list highlight
follows the mouse, a click on an item selects it (voice by node, dynamic transition), `Esc`
leaves. For the reference frame `IC.reference_session` is used (node 3328 → list 34170): the
reference was captured in exactly that state, while the in-game entry goes 0xD2B → list 34197.

**Entering ICOM.** In the game — `obj_verb_icom_talk` 0x29C90 (`race_dialog_start('\v', 0xD2B)`),
**F5** (`FUN_00014b00`: event `0x13F` → ICOM) and **a click on the icon of object `0x37` ICOM in
the cell panel of the orbit screen** (§7.3). Important: **the 5th command-panel button is NOT
ICOM but Settings** (mode 6, §14); earlier it was wrongly assigned to ICOM. The ICOM icon is not
an element of the `STAR600#2` background but **cell 3 of the panel** (`STAR200#0x15C`), which
appears as soon as the panel is filled with object icons. In the prototype: **F5** →
`start_icom` (node 0xD2B) and a click on cell 3 → the **verb menu** of object 0x37
(`orbit_object_menu`) → "Talk to". `--selftest`: "F5 → icom, node 3371, list 34197, voice
STAR001.3372.wav, select → dyn 49812, Esc → back" and "menu [Examine, Talk to], Examine →
message, Talk to → icom".

## 11. Ship selection and battle `[V]`

**Ship selection `[V]`.** `melee_ship_select_screen` 0x3BDA0, the frame
`PreBattle_screen_choose_ship_to_battle.png` — indices **0.9998**, ΔRGB 0.06, palette
**254/256**:

1. `clear_screen(0)`; the star field — `melee_starfield_init` 0x478D0 (seed **2**, 60 pairs of
   `rand()%10000`; the RNG is an LCG `seed*0x41C64E6D+0x3039`, `(seed>>16)&0x7FFF` in
   FUN_0006171C) + `melee_draw_starfield(0x19)` 0x47970: 20 stars of frame `STAR001#8` (5×5,
   scale **0x1C8**), 20 of `#5` (3×3, **0xE4**), 20 of `#2` (1×1, **0x72**);
   `x = 0x140 + (star_x−cx)·scale/Z`, `y = 0xFE + (star_y−cy)·scale/Z`, `Z = DAT_000c198c
   = 10000`, the world centre is **(5000,5000)**, the transparent index of the frames is **255**;
2. the right panel — `get_cached_picture(5,1)` = **STAR000#5** (42×480 at **(598,0)**), and its
   palette (768 bytes) sets the palette of the screen;
3. the "Exit"/"Configure Hardware" button — `ui_button_bar` at **(601,441)** 36×36, text in colour
   **0x4D**; inside it `draw_picture_id(0x2D)` = **STAR000#0x2D** (34×34) at **(602,442)**
   (verified — 1.0000);
4. `load_font(2)`: the label "Opponent" (when the opponent has a ship) —
   `x = (0x29 − w)/2 + 599`, `y = 0xDD − 12 = 209`; shadow **0xD5** (+1/+1), text **0x1E**;
5. `STAR000#0x31` (36×36) at **(601,222)** — the frame of the opponent's icon, the class badge
   **34×34** (`fleet_slots.ICON34_PID`) at **(602,223)**;
6. `fleet_slots_redraw_all` 0x38CE0 — **25 fleet cells**: a diamond of 5×11 (X 60…540 stride 48,
   Y 80…400 stride 80, cell 0 — centre (300,240)), the class icon — **the large picture
   `STAR0NN#0` at 50 %** (centred in the cell) and the crew counter `%2d` under it (analysis —
   `docs/melee/ship-select-and-fleet.md`, code — `Tools\game_sim\fleet_slots.py`); a click on an
   icon (or Enter) selects the cell, and **that** ship goes into battle (`DAT_000c1284` →
   `melee_launch_next_ship`), not the first one in the list.

**What remains in the reference:** only the mouse cursor (**72 px**, x 349..358 y 36..49) — a
state of the game, not an element of the screen. The former "unknown object 28×76 at
(286..313, 202..277) with a fragment (315..321, 269..273)" is the **Colony** icon (`cls 3`,
`STAR016#0` 56×151 → 28×76) in cell 0 together with its crew "40" (font 2, colour 0x0F) — they
matched **pixel for pixel**. In `--selftest` — 0.9998 (≥ 0.97). Code —
`Tools\game_sim\prebattle.py`, `--screen prebattle`.

**Battle `[V]`: the HUD is 1:1, the scene is `[U]`.** `melee_render_2d_scene` 0x3F190 draws the
scene in the clip `set_clip_rect(0, 0x18, 0x27F, 0x1DF)` — the top **24 rows** (0..23) are the HUD
(its `melee_redraw_scene` 0x3EF00 does not clear them).

* **The HUD strip `[V]`:** background — `get_cached_picture(6,1)` = **`STAR000#6`** (640×24); for
  each player i: black fill `fill_rect_engine(sVar3+1, 2, sVar2−2, 0x15)`, where `sVar3` = 0xB
  (player 0) / `0x27F − (crew+energy)·2 − 0x40` (player 1), `sVar2 = sVar3 + (crew+energy)·2 +
  0x36`; the class sprite 20×20 (`STAR000#0x4D…0x61`, table `0xC16AC`) at `(sVar3, 2)`; the icon
  24×20 (`STAR000#0x6B…0x7C`, `0xC16B0`) at `(crew·2+sVar3+0x19, 2)`; the queue — badges
  `DAT_000e5ff0` (empty in the reference);
* **the bars `[V]`:** `melee_draw_bar_segments` 0x3EBE0 — segments **1×5** (y 0x10…0x14), step 2;
  filled 0x0A (crew) / 0x0C (energy), empty 0x06 / 0x1D; the crew bar starts at `iVar2+4`, energy
  at `crew·2 + iVar2 + 0x1D + 4`, `iVar2` = 0x1D (player 0) / `0x27F − (crew+energy)·2 − 0x2E`
  (player 1);
* **the reference `Battle_two_ships.png` `[V]`:** player 0 — **class 3** (Colony): sprite `0x50`,
  icon `0x6E`, crew 40/40, energy 10/10; player 1 — **class 4** (Daktaklakpak Vivisector): sprite
  `0x51`, icon `0x6F`, crew 20/20, energy 10/10. These are the **values of the class record**
  (`&PTR_DAT_000c1218`, `shipdefs.py`, see `docs/melee/ships.md`), not a fit: the bar width
  `(40+10)·2+0x36 = 154` px agrees with the reference (backing x 12…163, icon x 116…139). The
  palette is **`STAR000#0`** (255/256; only idx 255 = white differs). The frame is **0.9971**,
  palette 255/256, ΔRGB 0.26; the HUD — 1:1;
* **the battle scene `[V]`, see `docs/melee/scene.md`:** outside the strip the reference contains
  an object **26×27** at (1..26, 238..264) — a **planet** (the "Planet" set, pictures
  `STAR001#11..#109`, 98×98 px) at a **25 % zoom**; objects 9×8 (596..604, 208..215), 10×9
  (614..623, 221..229), 10×5 (575..584, 131..135) — **asteroids** (`Asteroid1/2`, 39×33 px), and
  5×5 stars — the layers of the star field (`STAR001#0..#8`). All of this is drawn at a view of
  5000 units (sprite scale 25 %): `melee_render_2d_scene` 0x3F190 takes the scale from the
  distance between the ships, `melee_draw_starfield` 0x47970 — three parallax layers,
  `FUN_00050770` creates a planet at (875, 875), `FUN_000508A0` — 5 asteroids.
* **The playable scenario (prototype).** `Battle`/`Ship` in `Tools\game_sim\battle.py`: W/S —
  thrust, A/D — turn (units of 1/256 of a revolution), Space — fire, **E — special weapon**, P —
  pause, F5 — isometric view, Enter — restart; the AI leads its aim and fires. The ships use
  **their own sprite sets** (`melee_sprites.py`: class → set `+0x4B`, 64 directions, frame =
  `((angle + 0x42) & 0xFF) >> 2`), scale 100/50/25 % by camera zoom; the scene is a star field
  plus a planet with gravity and contact damage and 5 asteroids. Speed/acceleration/turn/
  pauses/regeneration/shot cost/reload come from the record `&PTR_DAT_000c1218` (see
  `docs/melee/ships.md`), inertia without friction, and a hit is tested **against the frame
  mask** (`melee_check_collision` 0x3D140 — see `docs/melee/collision.md`: object categories,
  pixel-wise mask overlap in 6 substeps and a Bresenham ray for lasers, early exit at 625 world
  units); the battle frame rate is **25 fps** (`[V]`, `get_ticks()+0x28` = 40 ms, `shipdefs.FPS`).
  `--selftest` checks "move → fire → damage → victory", the blocks "battle physics", "battle
  weapons", "battle special weapons" and "battle sprites" (sets, camera, sprite size, frames by
  angle, planet/gravity/impact, asteroids, star field).
* **Two battle views — isometric and flat `[V]`.** In the game the **isometric view is the
  default** (`DAT_000c197c` in the binary = 1; `melee_camera_iso_update` 0x40FA0 →
  `melee_render_iso_scene` 0x40810 → `melee_iso_project` 0x405B0: depth = the distance between
  the ships clamped to 700…3000, sprite scale from the depth, sorting by depth `DAT_000e8030`);
  the flat view is `melee_render_2d_scene` 0x3F190 (the `Battle_two_ships.png` reference).
  Switching — **F5** (`melee_hotkey_handler` 0x3F770: code 0x13F), F6 — grid, F7/F8 — zoom
  smoothing (flat view). In the prototype: `Battle.iso` (default **True**), F5/`v` switches;
  `--selftest`: "isometric by default, F5 iso→flat→iso" and the projection of the isometric
  view.
* **Entering battle from a dialogue.** `fleet_arrive` 0x2C930: arrival at a planet without a
  colony but with a foreign fleet **on that same planet** → `encounter_start_dialog` 0x2CBD0
  (race = the race of the fleet's ships) → `race_dialog_start(race, 0xFFFF)`; at the end of a
  dialogue that has a battle (`dialog_end_and_fight` 0x57E20) — `encounter_run_melee` 0x14FD0 →
  `hyper_melee_screen` 0x36E40 → preBattle → battle. In the prototype: `DialogSession._end_dyn`
  sets `end_kind="fight"`, `App.end_dialog` → `--screen prebattle`, Enter → `battle`. Checked on
  Daktaklakpak (see §12).

## 12. Race dialogue: screen and integration `[V]`

**Launch.** `fleet_arrive` 0x2C930 (a player fleet has arrived) → `colony_find(planet)` →
`first_contact_colony` 0x2CB90 → `race_dialog_start(race, node 0xFFFF)`; the node is the race's
theme (`0xDB780 + slot·0x11 + 5` → `dialog_slotNN_topic`). For slot 10 (Human) —
`dialog_slot10_topic` 0x5A130:

| checks in order | node | effect |
|---|---|---|
| the planet under the fleet has flag `0x2000`, no encounter | **1113** (0x459) "Hi, Captain!" | — |
| the planet under the fleet ≠ 461 | **1107** (0x453) "…consult with the Earthling homeworld on Helios 3" | `planet_mark_explored(461)` — flag **2** on planet 461 + the system explored |
| otherwise (first visit to 461) | **1108** (0x454) "Hiya, Captain! …" | flag **2** and flag **0x2000** on planet 461 |

`first_contact_colony` additionally sets flag **2** on the planet; `race_dialog_start` sets flags
**1** and **0x40** on the race, and the node is remembered in `RACE+3` (`race_set_dialog_node`
0x28760).

**Screen `[V]`.** Background — `get_cached_picture(0x3200000)` = `STAR800#0` (640×480, palette
0…47); the head — `dialog_draw_portrait` 0x568F0: the portrait table `0xDA048` (53 × 7: `u8 race;
u16 key; u32 pic`), race 0x0A (Human): key 2 → `STAR800#20`, key 3 → `STAR800#21`, window
**(100,47), 428×320** (the 430×320 picture is clipped by 2 px). The text and the answer list —
`push_text_context(10, 370, 630, 470)`, font **1** (`DAT_00115430 = 12`), indent 4, wrapping at
`630−2·4 = 622`; the colours of `dialog_palette_restore` 0x56380: **0xFC** grey (already asked),
**0xFD** yellow (highlight), **0xFE** white (line), **0xFF** white (quotation). The answer list is
`ui_choice_list_screen` 0x56DF0: up to 16 items, "selected" only, word wrapping, scrolling with
"< Previous >" / "< Next >", a click selects an item and marks it "asked" (repeats are grey).
The graph: nodes `<0x8000`, lists `0x8000…0xBFFF`, `0xFFFF` — end; **dyn `≥0xC000`** — the pointer
table `0x9A9E8 + id·4`, 667 records (`DAT_000cb454`): `dialog_end` 0x57E50 (441 — an ordinary
end, returns `0xFFFF`), `dialog_end_and_fight` 0x57E20 (118 — an end with a battle),
`dialog_end_game_over` 0x57E60 (24), their own functions (84; for example `FUN_00058A00` returns
node 0x11D/0x11E). For the Human dialogue, 0xC119 (from node 1107) and 0xC11A (from 1115) —
`dialog_end` → end. Closing is `restore_loaded_view` + `interface_pop` → back to orbit.

**The first conversation `[V]`, from the graph:** 1108 "Hiya, Captain!…" → list 33365 (4) → 1109
→ 1110 → 1111 → list 33366 (3) → 1112 → list 33367 (3) → 1114 "How can we help?" → list 33368
(6: Cruiser / mission / Precursors / Eternal Ones / *sentience* → 1146 → list 33374, callback 72 —
an artifact, out of scope / "I've got what I need…" → 1115 "Talk to you soon, Captain." → dyn →
end). A repeat visit — 1113 → 1114 → 33368; another colony — 1107 → dyn.

**Music `[V]`.** `race_dialog_start`: `music_stop(-2)` + the slot's track (10 → **9**); after the
dialogue (`interface_pop` → event 0x80) — a random ambient (see `docs/data-formats/audio.md`).

**Fleet encounters `[V]`.** If the planet under the fleet has **no colony**, `fleet_arrive`
0x2C930 calls `encounter_start_dialog` 0x2CBD0 — but **only if a foreign fleet stands on that very
planet**. The selection conditions in `fleet_arrive` (all three required):

1. flag 2 **`0x80`** ("arrived at the planet", byte `+5` of the fleet record) is set;
2. flag **`0x20`** ("in orbit", byte `+4`) is **clear**;
3. `planet_same_system` 0x2B720 — it compares `planet_prev_visible` 0x2B6A0, i.e. the **parent
   planet** (a moon = its planet), not the system;

then `local_2c` = the last such fleet, `local_20` = the last of class 1, `iVar10` = the last of
class 2/9; the dialogue starts with a class **2/9** fleet, otherwise class **1**
(`encounter_start_dialog` additionally requires `fleet_get_side(fleet) != 0` — an own fleet of
class 0 is not an interlocutor). `DAT_000c1018 = fleet`, `race = fleet_get_ship_race(fleet)`,
`race_dialog_start(race, 0xFFFF)`.

The prototype used to take "any foreign fleet **in the system**" — and the conversation with
Daktaklakpak started even when arriving at empty planet 462, where they have no fleet. Now
`App.contact_fleet` filters by planet (`world.same_planet`), by flags `0x80`/`0x20` and by class;
the check in `--selftest`: 462 (empty) — no dialogue, 463 (their fleet) — race 4, 461 (colony) —
race 10.

Verified on **Daktaklakpak**: fleet 72 (race **4**, class 2) at planet **463** (Helios-4, system
61); `colony_at(463) = None`. The starting node is `topic_rules` of slot 4: the rules
`DAT_000b48b4` / `DAT_000b4880` / `DAT_000b48af` / `DAT_000b48ae` / `DAT_000b48b2`; with the values
from the save (`0xB48AE=0`, `0xB48AF=-1`, `0xB48B2=-1`, `0xB48B4=0`) the last rule "NOT (global
DAT_000b48ae)" fires → node **335** "Warning: Intruder…" → 336 → 337 "…Eradicate…" → list **32958**,
item "Not if I eradicate you first!" → dyn **0xC04C** = `dialog_end_and_fight` → battle. The
globals `GOLB` are read from the save (`world.load_globals`: the table `{u32 ptr; u16 size}` in
obj1 at `0x28AFC`, the first **106** records = 243 bytes from 0x50; the values are signed). In the
prototype: `end_dialog` with `end_kind == "fight"` → `--screen prebattle`, Enter → `--screen
battle` (`--selftest`: "Daktaklakpak → dialogue → fight → prebattle → battle").

**Head animation and voice.** The head frames are `.Q` clips: `clips_dialog.csv` (race/key/node/
variant → `STAR###.Q`), the assembled frames
`sc3_assets\q_anim\STAR###\STAR###_NN.png` (**428×320**), the static frame —
`q_frames\composed`. Clip selection — `clip_pick` (like `dialog_clip_find` 0x57D80): "talk"
(variant 1) → "idle" (0); fps from the `.Q` header; `DialogSession.tick(ms)` advances the frames.
Voice for a line — `voice_map.csv` (slot hooks; `dialog_voice_id` 0x57C90), WAV from
`sc3_assets\voice` (**3592 files**), `winsound` (in the GUI), music paused for the duration of the
line and restored afterwards; in `--shot`/`--selftest` — silence.

**Implementation:** `Tools\game_sim\dialog.py` (`DialogSession`: `start_node`/`start`/`advance`/
`choose`/`hit`/`click`/`draw`/`tick`), `--screen dialog --dialog-node 1108 --dialog-advance K`,
`--shot`; `app.start_dialog` is called from `fleet_arrive`. `--selftest` checks the full path
(node 1108 → lists 33365/33366/33367/33368 → 1115 → end), the flags of planet 461 (**0x2000** and
**2**), a repeat visit (1113), another planet (1107), music 9 → ambient, as well as the encounter
with Daktaklakpak, the animation (frames > 0) and the voice (a WAV is found).

## 13. Hyper Melee `[V]`

`hyper_melee_screen` 0x36E40 — a separate entry into battle (menu → HyperMelee, or from a
dialogue through `encounter_run_melee` 0x14FD0 → `hyper_melee_screen`). The frame
(`melee_menubar_redraw` 0x31700):

1. `clear_screen(0)`; the star field (`melee_starfield_init` 0x478D0, seed **2**, centre (5000,5000))
   in the clip (0,0)–(0x255,0x1DF); the right panel — `draw_picture_id(3)` = **STAR000#3**
   (42×480 at (598,0)), its palette;
2. **12 buttons** (`ui_button_bar`, stride 0x1D): x = 0x259 = **601**, 36×36, `y` from
   `0x2FD00` = (4, 42, 80, 118, 156, 203, 241, 279, 317, 355, 403, 441); the label colour:
   **0x1E** normal, **0x0C** selected, **0x4C** unavailable (`ui_widget_draw` 0x30360 = frame +
   label). The labels — `melee_player_labels_setup` 0x30F10: player 1 (0..3) "Human Player /
   Keyboard Control / Joystick Control / Mouse Control" (or Computer/Remote), 4 — "Setup Player1
   Fleet"; player 2 — 5..8 (the same), 9 — "Setup Player2 Fleet"; 10 — **Fight**; 11 —
   **Quit**/"Restart" (after a battle, flag `DAT_000c120a`);
3. the icon sprites 0x25/0x27/0x29 (34×34) on the buttons and in the player submenus
   (`melee_player_submenu_draw` + `player_category_icon` at (602,5/0xCC)) — **`[U]`**;
4. "Fight" (10) → `melee_launch_next_ship` 0x44F50 → preBattle → battle; "Quit" (11) → menu.

Implementation: `Tools\game_sim\melee.py` (`render`, `hit_button`, `MENUBAR_Y`/`MENUBAR_LABELS`),
`App.draw_hyper_melee`; `menu_action(0)` → HyperMelee; clicking "Fight" → `--screen prebattle`,
"Quit" → menu; `--screen hyper_melee`; `--selftest`: "Fight → prebattle → battle, Quit → menu".

**Fleet assembly `[V]`.** "Setup Player1/2 Fleet" (buttons 4/9) opens
`melee_fleet_setup_screen` 0x3A280 — a separate screen: stars + panel **`STAR000#4`**, a
**7-row catalogue** on the right (frame `0x31`, badge 34×34, price `%4d`; available classes only,
scrolling `fleet_catalogue_scroll` 0x39510), two scores (spent / limit 2500 — `fleet_draw_scores`
0x38D30, bars (602..635, 285..291) and (301..307)) and four buttons at x = 601: Save a fleet
(327), Load a fleet (365), Reset fleet (403), Done (441) — their labels are in **tooltips**, not on
the buttons. A click on a catalogue row adds a ship (`fleet_roster_add_ship` 0x392F0), a click on
a fleet cell removes it (`fleet_ship_slot_grab` with `del = 1`). Analysis —
`docs/melee/ship-select-and-fleet.md`, code — `Tools\game_sim\fleet_setup.py`,
`--screen fleet_setup`.

## 14. Settings — the in-game menu (mode 6) `[V]`

**Opening.** The 5th command-panel button (frame `0x28`; `orbit_view_handle_event` 0x194D0:
`case 3`, `param_1[2] == 4`) → `interface_set_mode('\x06')` — mode 6 (`interface_redraw`
0x147A0 → `interface_menu_handler` 0x16130). `interface_menu_open` 0x16060:
`interface_enter_fullscreen(0)` (the clip only, 640×480, **not** a fill);
`draw_sprite(get_cached_picture(0xdc0020))` — panel **`STAR220#0x20`** (42×480 at **(598,0)**);
`set_color(0x1A); fill_rect(2, 0x259,0xFB,0x27C,0x11E)` — the **grey patch (601,251)-(636,286)**
under the icons; then 5 items from table **`0xAEF88`** (5 × 0x1E: `+0` x=602, `+4`
y=290/328/366/404/442 — stride 38, `+0x16` the icon frame); `any_save_file_exists` — **Load**
goes dim without saves; `clock_pause()` (time stands still). The rest of the screen is **not**
painted over — the frame the menu was called from stays visible (an earlier version flooded the
whole scene with colour 0x1A).

| idx | item | label in the game (`+0x12`) | game code | icon (34×34) |
|---|---|---|---|---|
| 0 | Save Game | `Save` | `save_game_dialog` 0x17CB0 | `STAR220#0x23` |
| 1 | Load Game | `Load` | `load_game_dialog` 0x17E20 (if a save exists) | `STAR220#0x24` |
| 2 | Volume Control | `Configure` | `ui_volume_control` 0x16400 (Music/Sound/Voice/Text) | `STAR220#0x26` |
| 3 | Back to Game | `Continue Playing` | `interface_set_mode(DAT_000aef84)` | `STAR220#0x21` |
| 4 | Exit to Main Menu | `Quit` | `confirm_exit_adventure` 0x16040 → `interface_stop` 0x14930 | `STAR220#0x27` |

**Important about the pictures `[V]`.** The `+0x16` field of table `0xAEF88` holds picture-id
**`0x00DC00xx`**, i.e. records of the file **`STAR220.PIC`**, not `STAR000`: the panel is
`STAR220#0x20` and the icons are `#0x23/#0x24/#0x26/#0x21/#0x27`. The prototype used to draw
`STAR000` with the same numbers, hence the "random" icons unrelated to the menu (the records
`STAR000#0x21…#0x27` do exist and are also 34×34, so the error was easy to miss). All records are
**without a palette**, so `interface_menu_open` does **not** change the LUT — the palette of the
previous screen stays; on the orbit index `0x1A` = (178,158,158), and that is what produces the
"grey screen".

**ICOM does not belong to this menu** — it is on **F5** (`FUN_00014b00`: `0x13F` →
`race_dialog_start('\v', 0xD2B)`) and on a click on the icon of object `0x37` in the cell panel of
the orbit screen (§7.3); the 4th icon of the menu is Continue Playing (Back to Game).

**Implementation (prototype):** `Tools\game_sim\settings.py` (`PANEL_FILE = 220`, `PANEL_PIC`,
`ICON_Y`/`ICONS`/`NAMES`/`DESCRIPTIONS`, `render`, `hit`, `icon_picture`),
`App.start_settings`/`exit_settings`/`draw_settings`; the 5th panel button → the grey screen; the
`ui_tooltip_draw` tooltip on hover; clicks on the icons: Save/Load/Configure are stubs (they write
to the log), Continue/Esc goes back to the previous screen, Quit — to the main menu;
`--screen settings`; `--selftest`: "open → grey screen, Back, Exit→menu, Esc" and "panel
`STAR220#0x20` + 5 `STAR220` icons + grey `0x1A` (178,158,158)".

## 15. Time: the clock, `clock_advance` and the "Game Rate" panel `[V]`

**Time state (`clock_*` 0x29140…0x291D0):**

| field | address | meaning |
|---|---|---|
| `world_day` | `DAT_000e5820` | day (`time >> 16`) |
| `world_time` | `DAT_000e5824` | units: `hours·100 + minutes`, 16 bit |
| speed | `DAT_000e5818` | default **400** (`clock_reset`) |
| pause | `DAT_000e5828` | 1 — time stands still |
| fractional remainder | `DAT_000b49a8` | low byte of the accumulation |
| time stamp | `DAT_000e581c` | `get_ticks()` of the last step |

- `clock_reset` 0x29150: `day = 0`, `time = 0`, `speed = 400`, `clock_resume`.
- `clock_advance` 0x291D0 (on every frame of the main loop 0x14930):
  `frac = frac + (ticks − last)·speed`; `time += frac >> 8`; **`frac &= 0xFF`**; `day = time >> 16`.
  The fractional accumulator is essential: it is what keeps the motion smooth at small steps. At
  `speed = 400` one millisecond accumulates 400 units, i.e. **1.5625 units/ms** (1562 per second).
- `clock_pause` 0x29180 / `clock_resume` 0x29190: a pause is set when any panel opens
  (`gui_group_push` 0x23920 calls `clock_pause` itself, `gui_group_pop` 0x23B60 — `clock_resume`).
- `clock_format` 0x27E20: `"Day %d, %03d:%02d"` = `day+1`, `(ushort)time/100`, `(ushort)time%100`.
  One day = **65536** units ⇒ at speed 400 ≈ **42 s** of real time (41.9 s → still day 1, 42.0 s →
already day 2), and the "hours" field runs 000…655 (this is not a 24-hour cycle — a feature of the
format).
- The rhythm of the main loop: `clock_advance` — every frame; `production_advance` +
  `digsite_advance` — once per **1000 ms** and **only if the clock is not paused** (lines
  4733–4744: `clock_is_paused`); `fleet_update_all` — once per **500 ms** (in the system mode —
  **50 ms**), independent of the pause. The event `0x4000` (item counters) — once per **2000 ms**
  in the quadrant mode.

**Clicking the clock `[V]`.** The clock is widget `widget6`, descriptor `0xAEE9C` =
**(0,469)–(75,479)**; `widget6_handle_event` 0x27CE0 posts event `0x2000` (widget index 6) on
release inside. `FUN_00014b00` 0x14B00 (lines 4855–4874): `0x2000` + `param_1[1] == 6` → the
speed panel:

- `_DAT_000aef14 = 1`, `_DAT_000aef18 = clock_get_speed()`, `_DAT_000aef1c = 4000` — these are
  **fields of the slider descriptor itself** `0xAEF00`: `min = 1`, `value = current speed`,
  `max = 4000` (an earlier reading took `min` for a "panel is open" flag);
- `gui_group_push(&DAT_000aeeb4, 0x1D50000)` — the group descriptor `0xAEEB4` = `(0,0)-(75,10)`
  (0x4C bytes: the 4 rectangle fields + the indices of the widget arrays), the second argument is
  the **packed offset** `(x=0, y=0x1D5=469)`; `gui_group_push` adds the offset **to all four
  fields** ⇒ the group is **(0,469)-(75,479)**, exactly the clock rectangle; the background is
  saved with `capture_rect` and time pauses (`clock_pause` at the end of the push);
- `widget3_add_n(&DAT_000aef00, 1)` — one slider (table **`0xAEF00`**); `widget3_add_one` adds the
  group offset to its coordinates (lines 19351–19361);
- `gui_draw_all()`, the "panel is open" flag `DAT_000aeeb2 = 1`;
- closing: `0x2000` + `param_1[1] == 1` → `slider_get_value_group(0,0)` → **`clock_set_speed(v)`**
  → `gui_group_pop()` (background restored + `clock_resume`). So the panel lives **from the click
  on the clock until the thumb is released**.

**The speed slider `[V]`.** `0xAEF00` (0x26 bytes): `(x1,y1,x2,y2) = (1,1,74,9)`, `+0x10 = 0` (the
`size` field, unused in this path), `+0x14 = 0` (min, 1 at runtime), `+0x18 = 0` (value),
`+0x1C = 0` (max, 4000 at runtime), `+0x20 = 0x48` (**flags**: 0x40 — draw the track and the
fill, 0x08 — horizontal), `+0x22 = 0xA1078` → the tooltip **"Game Rate"**. The coordinates are
**relative to the group**, i.e. on screen **(1,470)–(74,478)** — in place of the dial. Drawing
`widget3_draw_one` 0x26A30: black background, **fill in colour 4 (red)** from `x1` to the thumb
(with flag `0x80` — 2), frame `0x15`, shadow `0x1A`, thumb **7** with a bevel `0x37`/`0x1F`.

**Implemented `[V]`:** `World.advance_clock`/`advance_clock_ms` — an exact model of
`clock_advance` (speed **400**, remainder `frac & 0xFF`, `day = time >> 16`), `clock_pause`/
`clock_resume`/`clock_reset`/`clock_get_speed`/`clock_set_speed`; the GUI steps 50 ms and
accumulates fractional milliseconds (`World.clock_ms`), so time does not "stick". A click on the
clock (on the map, in the system, on the orbit and in the colony) opens the "Game Rate" panel:
slider `(1,470)-(74,478)`, range **1…4000**, value = current speed, fill in colour 4, tooltip
"Game Rate" — **only after 1000 ms** of hovering the slider (`gui_draw_tooltip` 0x23680:
`1000 < ticks − _DAT_000b333c`; an earlier version showed the tooltip immediately); while the
panel is open time stands still, and releasing the thumb (or clicking outside) applies the speed
and lifts the pause. Acceptance in `--selftest`: "1 s at speed 400 → +1562 units, remainder
0x80", "pause holds", "41.9 s → Day 1, 42.0 s → Day 2, 000:89", "drag(70) → 3884, speed
applied".

`[U]`: the exact point where the slider is visible in the game — by the code it is
(1,470)-(74,478) (in place of the clock); the hover tooltip is drawn by `gui_draw_tooltip`
0x23680 and clamped to 0x1DF, so it covers the clock. Table `STAR469` (512 frames of 91×91) has
nothing to do with the panel.

## 16. `widget3` sliders (shared mechanism) `[V]`

A record is 0x26 bytes (`widget3_add_one` 0x26240 copies 9 dwords + 2 bytes; maximum 20 sliders):

| field | meaning |
|---|---|
| `+0x00 / +0x04 / +0x08 / +0x0C` | x1, y1, x2, y2 (i32, screen; the group adds its offset) |
| `+0x10` | `size` — used only on the flag `0x10` path; **0** in both tables |
| `+0x14 / +0x18 / +0x1C` | `min`, `value`, `max` |
| `+0x20` | u16 **flags** (0x08 horizontal, 0x04 vertical, 0x10 the `size` path, 0x20/0x40 thumb = half the height, 0x80 colour 2 instead of 4, 0x01 hidden) |
| `+0x22` | `char*` tooltip (not copied into the runtime array) |

- `widget3_handle_event` 0x26470: press inside → capture (`DAT_000b3330`), `drag_update`, redraw,
  event `0x2000`; motion while captured — the same; release → `drag_update` + `0x2000` + release
  the capture.
- `widget3_thumb_rect` 0x267E0 (the `0x20/0x40` path, which all real sliders use):
  `half = (y2−y1)/2` for a horizontal one,
  `tx1 = ((x2−x1) − half)·(value − min)/(max − min) + x1`, `tx2 = tx1 + half`.
- `widget3_drag_update` 0x26650: `pos = mouse − x1 − half/2`, clamped to `0 … (x2−x1) − half`;
  `value = min + ((max − min) − size)·pos / ((x2−x1) − half)`. With `size = 0` (both tables) this
  is the exact inverse of the drawing formula.
- `widget3_draw_one` 0x26A30: black background; fill **4** (or 2 with flag `0x80`), frame `0x15`,
  shadow `0x1A`; thumb **7** with a bevel `0x37`/`0x1F`. The track in colour **8** is drawn only
  on the flag `0x10` path (real sliders do not use it).

**Colony `[V]`.** 7 sliders — table **`0xB0C60`** (min 1, max 55, flags 0x48):

| # | (x1,y1)–(x2,y2) | tooltip | colony field (`COLO+0x20+0xB03C0[i]`) |
|---|---|---|---|
| 0 | (423,293)–(493,303) | `Factory` | weight 2 |
| 1 | (70,70)–(140,80) | `Fuel Refinery` | weight 3 |
| 2 | (508,116)–(578,126) | `Mines` | weight 5 |
| 3 | (374,144)–(444,154) | `Refinery` | weight 8 |
| 4 | (495,411)–(565,421) | `Research` | weight 9 |
| 5 | (174,225)–(244,235) | `Star Base` | weight 0xB |
| 6 | (268,417)–(338,427) | `Landing Pod Factory` | weight 6 |

`colony_view_open` 0x18FE0: `slider_set_value(i, colony[+0x20+0xB03C0[i]])` — the current value
comes from the colony record (i.e. the fields `+0x14/+0x18/+0x1C` = 1/0/55 are the descriptor's
**min/value/max**, not "initial values"); flag `0x80` is set when the facility has workers
(`colony[+0x2C+idx] != 0`) and it is not facility 0 without a selection.
`colony_view_handle_event` 0x18310: `0x20` → **`colony_update_sliders` 0x18AA0** (percentages via
`build_action_cost` → `bar_set_value(0…5)`, then `gui_draw_all` + `colony_draw_counters`);
`0x40` → the selected facility (`colony_select_facility` 0x18D90); `0x2000`/`[1]==5` → a slider:
`slider_get_value` → **`colony[+0x20+0xB03C0[i]]`** (this is the facility's **weight** in
`colony_apportion_points` 0x2E030, not a number of workers) → `colony_update_facility_numbers`;
`0x2000`/`[1]` 3/4 → mode switching; `0x4000` → item counters.

**Orbit `[V]`.** The artifact slider — `0xB16A0` (`slider_set_max(0, DAT_000b0d92)`); the sliders
of the colony/transfer panels — `0xB2450` (2 of them in the colony-creation panel).

**Implemented `[V]`:** `Tools\game_sim\sliders.py` — `Slider` (geometry, `thumb()`, `drag_value()`,
`set_value`, `draw` = `widget3_draw_one`) + `from_raw`/`offset`/`game_rate_slider`. Colony:
`colony.sliders_of/slider_at/set_slider` — a click on a slider captures the thumb
(`App.colony_drag`), dragging writes the value into `COLO+0x20+0xB03C0[i]` (i.e. into `weights`
as well), the frame is redrawn, the facility numbers are recomputed by `apportion_points`, the 6
indicators by `bars_of`; the colony state is kept in `App.colony_col` (in the game —
`DAT_000b0018`). Acceptance in `--selftest`: "tooltips Factory/Fuel Refinery/Mines, 7 sliders sit
under their own thumbs; Fuel Refinery 44 → 1 (click at the left edge) → 54 (drag to the right);
weight updated; facility numbers changed; the colony frame is not broken (0.9989)".

`[U]`: the crew-transfer panels `0xB26EC` and colony creation `0xB2450` are not drawn — their
sliders are not interactive yet.

## 17. Race suitability at the cursor `[V]`

`orbit_update_suitability` **0x1DD20** (called from the mouse-motion handler while the cursor is
over the surface: x 0…0x254, y 0xF0…0x1DF; the planet is not `0xFFFF`):

1. `plasma_map_sample` **0x1E870** — the temperature of the point: the height byte of the plasma
   map (`DAT_000b0d78`, 0x4B000 bytes, row stride 0x280) is mapped into the temperature range of
   the planet (`DAT_000b2f0c…DAT_000b2f10` = `PLAN+0x10/+0x14`). **Refined `[V]`:**
   `FUN_0002b5c0` 0x2B5C0 = `DAT_000c0b44` = the **minimum of `PLAN+0x10`** over all 1028 planets
   (`planet_compute_bounds` 0x2B530; all values ≥ 0 ⇒ **0**), and `FUN_0002b5d0` =
   `DAT_000c0b48` = the **maximum of `PLAN+0x14`** = **254**. Hence
   `height = hi − h·(hi − lo)/256`, `temp = tmin + height·(tmax − tmin)/256` — the map byte
   defines the "climate" of the point on the global temperature scale, which is then rescaled
   into the range of the specific planet;
2. for the **17** race icons (crew objects `DAT_000e152e`, the same as cells 17…33): the race is
   `FUN_000294f0(object)`; `0xFF` → 0; otherwise `race_planet_suitability` **0x28560**:
   `gas = max(|ΔO2|, |ΔN2|, |ΔNH3|, |ΔCH4|)`, `td = 6·(deviation of temp from [race+9, race+0xD])`
   clamped to 0x100, `v = max(gas, td)`, result `((256 − v)·100) >> 8` (0…100);
3. colour: `< 0x22` → full **0xB4** / empty **0xB5**; `< 0x44` → **0xB2**/**0xB3**; otherwise
   **0xB0**/**0xB1**; the value is `max(v, 1)`;
4. `bar_set_value` → `widget4_draw_one` 0x271F0.

**Geometry `[V]`.** `widget4` — table **`0xB16C8`** (17 records of 0x2A bytes):
`(3+35k, 81)–(18+35k, 86)`, a **15×6** bar under the race icon (row 1 of the cell panel); it is
filled in columns of **2 px** with a step of **3** (`x = 0,3,…,12`) ⇒ exactly **5 divisions**;
`widget4_fill_pos` 0x27110: `fill = x1 + (value − cur)·(x2 − x1)/(prev − cur)` with `cur < prev`.
The runtime fields of `widget4` (0x2A bytes): `+0 x1, +4 y1, +8 x2, +0xC y2`, `+0x10 cur`,
`+0x14 value`, `+0x18 prev`, `+0x1C` flags, `+0x1E` full colour, `+0x22` empty colour.

**Behaviour `[V]`.** When the cursor leaves the surface all 17 bars are zeroed and lose their
colour (`bar_set_value(i,0)` + colours 0), which is why they are invisible in the reference frame;
the last point is cached in `DAT_000b2f08` (an identical point is not recomputed).

**Implemented `[V]`:** `Tools\game_sim\bars.py` (table `0xB16C8`, `fill_pos`, `draw`,
`set_suitability`), `World.race_suitability` + `World.planet_temp_bounds` (bounds 0/254 from
`planets.bin`), `App.orbit_temperature` (a sample of our own `plasma.py` — the same map: seed
`system·0xE1 + planet`, amplitude 56; a visited planet has no map, the game reads the previous
one), `App.orbit_suitability` (17 crew slots, point cache, clearing when the cursor leaves). The
bars are drawn after the cell counters (`orbit_view_redraw`: counters → `gui_draw_all` → markers).
Acceptance in `--selftest`: "temperatures at the control points 70…87; Human (race 0x0A, a colony
planet is terraformed) — **100** at any point; Mycon (race 0x0F) — **21** everywhere (the gas
spread dominates); colours 0xB0/0xB1 and 0xB4/0xB5 by magnitude; an empty cell — 0; on the
surface 5 divisions, off the surface 0 px and full clearing".

## 18. Object verb menu, ICOM dialogue and colonist landing `[V]`

**The panel click dispatcher** (`orbit_view_handle_event` 0x194D0, `case 4`, lines 9310–9342):
slots 0…2 → `orbit_transfer_click`; **3…0x10 → `orbit_object_menu` 0x1CA90**;
**0x11…0x21 → `orbit_action_click` 0x1CE60**; 0x22…0x43 → `FUN_0001d8c0`; 0x44…0x45 →
`FUN_0001da50`.

**The verb menu `[V]`.** `orbit_object_menu`: the object is `DAT_000e1490[(slot−3)·2]`; up to
**4** verbs are taken from the record (`+0x12/+0x16/+0x1A/+0x1E` — all four fields of the 0x22-byte
record), each `verb(0)` returns a label ("Examine", "Talk to"), a label with `'!'` is an inactive
item (colour 7), an active one is 0xF (0xE under the cursor); the window is at the cursor
(`x = mouseX − 12/2`, `y = mouseY − 12/2`, row step 12, width = max text + 1 + 12, height =
n·12 + 12), the text has a shadow (+1,+1) in colour 0, the window is clamped to 0x27F/0x1DF, the
background is saved with `capture_rect` and restored on close; a click on an active item →
`verb(1)`. ICOM: `obj_verb_icom_examine` 0x29C60 ("Examine" → "ICOM is operating normally.") and
`obj_verb_icom_talk` 0x29C90 ("Talk to" → `race_dialog_start('\v', 0xD2B)`). The labels of all 70
verb functions are exported into `Tools\game_sim\verbs.py` (`VERB_LABELS`); for verbs with state
(for example `obj_verb_ultron_fix` "!Use" / "Fix Ultron with") the table gives the enabled variant
`[G]`.

**The verb text `[V]`.** `verb(1)` prints through `text_printf` 0x69D60 into the **active text
context** of the screen; for the orbit that is `push_text_context(3, 0xB4, 0x255, 0xE7)` from
`orbit_view_build_widgets` 0x1B490 — the strip **(3,180)-(597,231)**, `set_text_context(idx, 1,
0xF, 0)` (font 1, row height 12 px, colour 0xF). Word wrapping is done by `text_context_write`
0x69870, the overflow goes to pages with "- MORE -" (`text_context_newline` 0x69520), and long
texts are shown in the modal window `FUN_000601E0` (80,120)-(560,320). In the prototype this is
`App.say`/`text_wrap`/`text_view`/`_draw_text_context` (see `docs/subsystems/artifact-verbs.md`),
and 29 verbs already execute through `verbs.VERB_FUNCS` (26 text ones + ICOM + one artifact
effect).

**Dialogs from verbs `[V]`.** 13 "Examine" verbs open a race dialogue directly:
`race_dialog_start('\n', node)` — the race `'\n'` = 0x0A, the voice of the player's own tech team
(nodes 0x4AB Chmmr Bifurcator, 0x4B8/0x4BA Chenjesu, 0x4BB/0x4BD Mother Ark, 0x4CE Ultron, 0x4DF
Xchagger Absorber, 0x4E1 Anti-Matter Scoop, 0x4E2 Exploration Vessel, 0x4E3 Containment Grid,
0x4FE Tech Team, 0x51A Brass Ratchet, 0x53A Ploxis, 0x542/0x543 Signal Deflector) and
`dialog_run_nested('\n', 0x54C)` for the Sentience Thresher; for three verbs the node depends on a
flag (`DAT_000b4899`, object flags `Z`/`W` 0x40). In the prototype — `App.start_verb_dialog(race,
node)`, returning to the orbit when the dialogue ends.

**Assembling, repairing and merging matrices `[V]`.** 11 verbs change the inventory through
`object_mark_used` 0x29B00 (`state = 0xFFFE` — "spent") and `object_consume` 0x29AC0
(`state = 0xFFFF` — "taken into the inventory" + flag 4): **Assemble** for the 4 parts of the
collector (`d` 0x64, `[` 0x5B, `\` 0x5C, `]` 0x5D → `^` 0x5E + dialogue 0x550), **Fix Ultron
with** for 3 parts (`` ` `` 0x60, `a` 0x61, `b` 0x62 → flag 0x40 Ultron + dialogue 0x4CE),
**Brass Ratchet** (`Y` 0x59, consumes itself → flag 0x80), **Fix** on Ultron itself (0x2AAD0, two
branches) and **Combine with … Matrix** (`O` 0x4F + `N` 0x4E → `P` 0x50 + dialogue 0x517). In the
prototype — `verbs.py` + `world.obj_take`/`obj_mark_used` (see
`docs/subsystems/artifact-verbs.md`).

**The ICOM dialogue `[V]`.** `race_dialog_start` 0x56460 for the race `'\v'`: text
**(10,40)–(400,400)**, font 1, `dialog_text_only = 1`; background **`STAR800#1`** (`0x320001`),
sfx `0xF16`; the "portrait" — `STAR800#22` (`0x3200016`) through `dialog_draw_portrait` 0x568F0
(table `0xDA048`, idx 23 = key 2), and for this race it is drawn **from (0,0) over the whole
screen**; no music (slot 11's track = −1). The theme driver is `dialog_slot11_run` **0x5A770**
(`FUN_0005a720` enables items `0x857F` when `DAT_000b4850 != 0x2D` and `0x8595` when
`DAT_000b4860 != -1`; with the starting node `0xFFFF` it takes **0xDA5**) → `dialog_run_tree`.
Voice: slot 11 has no voice hook ⇒ **voice id = the node number**, files `STAR001.(node+1).wav`
(0xD2B → 3372 etc.) — they exist. Head clips for race `0x0B` are not found (`dialog_clip_find`
0x57D80) ⇒ no animation.

**Two starting states `[V]`.** The in-game entry — the verb "Talk to": node **0xD2B** (3371) "ICOM
online." → list **34197** of 4 items, three of which are **dynamic text**: `choice_get_text` 0x56100,
when `text_id > 0x7FFF`, calls a callback from the table that lies right after the
`"You're kidding."` string (`0xAA9BC`): `0x8006` → `FUN_0005bce0` (11 hints, `0xDBB08`), `0x8007` →
`FUN_0005bd00` (15 phrases, `0xDBB34`), `0x8008` → `FUN_0005bd20` (12 farewells, `0xDBB70`); the
game picks a variant by `rand() % count`. The reference frame `Icom_Screen.png` was captured in a
different state — node **3328** (0xD00) "ICOM online." → list **34170** ("Who am I talking to?" /
"Um... Hello?" / "Yes. Hi. What is it?", all → node 3329), with the second item highlighted. That is
why `--selftest` captures from state 3328 (match 0.9996), while the in-game entry goes from 0xD2B.

**Landing colonists `[V]`.** The landing point is set by **pressing the left mouse button on the
surface** (`orbit_view_handle_event`, lines 8908–8996): it requires an unvisited planet, the cursor
inside the surface region, pods in stock (object `0x36` ≠ 0) and **no colony**
(`colony_find == None`); the cursor is clamped to `x 0x10…0x245`, `y 0x100…0x1D0` and written into
`DAT_000b0d96/0D98`, the marker `STAR200#0x15B` is drawn at `(x−0x11, y−0x11)` and **stays**; then
`FUN_000192b0`: `DAT_000b0da0 = 0` (**start of the race highlight blinking**) + `clock_pause` + sfx
`0xF18`. The blinking is `orbit_blink_crew_highlight` 0x19340: every **100 ms** flag **4** (a thin
white frame inside the icon) moves to the next **non-empty** cell of races 0x11…0x21
(`DAT_000e152e[i] != -1`) and wraps to 0 (Chmmr → Human → Mycon → Orz → …). A second press on the
surface cancels the landing: `orbit_clear_crew_highlight` 0x192E0 (clears flag 4,
`DAT_000b0da0 = -1`, `clock_resume`) + `orbit_redraw_overlay` 0x1E190 (clears `0x0D96/98`). A click
on a race icon during this time → `orbit_action_click` 0x1CE60: if the point is not set (`0x0D96
== 0x0D98 == 0`) → `orbit_open_crew_transfer_race` 0x1D310 (panel `0xB26EC`, 9 widgets); otherwise
sfx `0xF18` and: an anomaly closer than 0x20 with a free dig site → `orbit_open_create_dig`
0x1D1B0 (`0xB25B4`, 3 widgets); **otherwise `orbit_open_create_colony` 0x1CF40** — the race from the
slot, the check "has colonists" (`object_get(FUN_000295d0(race))[+5] != 0`), **`colony_create`
0x2D820 right away**, at the cursor point (`x` clamped 0x11…0x244, `y` clamped 0x101…0x1CF), −1
colonist, `colony[+0x10] += 1`; then the quantity panel: group background `0xB2350` ((0,0)-(210,170)
shifted to the click point), **6 cells** `0xB239C` ((10,20)-(45,55), (10,55)-(45,98),
(10,98)-(45,141), (160,20)-(195,55) and two degenerate ones (160,55)-(195,55)/(160,98)-(195,98)),
**2 sliders** `0xB2450` ((50,75)-(150,86) — **`Transfer Resource Units`** `0xA5FFC`,
(50,118)-(150,129) — **`Transfer Crew`** `0xA5FE4`; flags 0x28, min/value/max are set at runtime),
**6 labels** `0xB249C`, mode `DAT_000b0d9c = 8`. The initial values of the dialog, by the code:
**1 unit of the race** goes to the target (`c10 + 1`) and **0 RU**; the maxima are
`min(stock + already in the colony, colony_apply_rate0/7)`. `colony_create` does not check
occupancy itself ⇒ "only onto a free planet" is implemented explicitly. The table
**`FUN_000295d0`** (race → colonist object) is exported into `world.py` (`COLONIST_OBJECT`; races
0xB/0x10/0x15 have no colonists). The defaults of a new colony (`colony_create`): efficiency
`+0x38..+0x3B` = 100, `+0x1F` (selected facility) = 3, `+0x1E` = 0xFF, the weights — table
**`0xC102D + 10·k`** (12 bytes = `[0,0,38,44,0,49,11,0,33,5,0,44]`, exactly as in the save),
workers zero. The panel `0xC1024` — 10-byte records: `+0` type, `+1` base, `+5` per, `+9` weight.

**Implemented `[V]`:** `verbs.py` (label table, `window` layout, `item_at`),
`App.open_object_menu/object_menu_click/run_verb` (ICOM "Examine"/"Talk to"), `icom.py`
(`IcomSession` = a `DialogSession` of race 0x0B, start 0xD2B, dynamic texts, voice by node,
clickable lines, no music), `world.COLONIST_OBJECT`, `colony.create`, `App.orbit_crew_click` +
`open_create_colony` + `surface_click` (landing point **by click**, marker `0x15B`, race
blinking). Acceptance in `--selftest`: "ICOM menu = [Examine, Talk to]; Examine → message; Talk to
→ ICOM", "ICOM: node 3371 → list 34197 (4 items, dynamic texts), voice STAR001.3372.wav, no music,
'repeat'/hint → node (the dialogue does **not** end), no clips, Esc → orbit", "colonists: hovering
does **not** place one; click → point (300,400), race blinking and pause; white frame of the cell on
press; Human → colony at (300,400), colonists 200 → 199, population 1, flag 0x10; afterwards the
pod/blinking are cleared; a repeat on an occupied planet → the transfer panel; a race without
colonists → nothing".

**The cell menu and the white frame `[V]`.** Pressing a cell of the panel sets flag **4** — a thin
white frame (**0xF**) inside the icon (the normal frame is 8); the action is executed on
**release** (`orbit_view_handle_event` `case 4`): 0…2 — exchange, 3…0x10 — `orbit_object_menu`,
0x11…0x21 — `orbit_action_click`, 0x22…0x43 — ships (`FUN_0001d8c0` — "move a race from a ship to
the colonist store"; the panel is not implemented). Flag 4 is cleared after the action (so does
`orbit_object_menu` at its end, line 11248).

**Still `[U]`:** the crew-transfer (0x1D310), dig-site creation (0x1D1B0) and colony creation
(0x1CF40, 6 cells + 2 sliders) panels are not drawn — the prototype writes to the log; the variants
of the ICOM dynamic text are chosen by `rand()`, while the prototype takes the first.

## 19. Crew transfer panels `[V]`

The geometry and the analysis are in `docs/subsystems/orbit-and-panels.md`; here is what exactly is
drawn and how it works in the prototype (`Tools\game_sim\transfer.py`).

**Four panels** (all opened from the cell panel, mode `DAT_000b0d9c`):

| kind | entry | group | cells | sliders | numbers |
|---|---|---|---|---|---|
| `race` | race icon 0x11…0x21 | `0xB26A0` (0,0)-(210,130) | `0xB26EC`×9 | `0xB27FC`×9 | `0xB2954`×9 |
| `crew` | cell 2 | `0xB1AA8` (0,0)-(210,150) | `0xB1AF4`×4 | `0xB1B6C`×2 | `0xB1BB8`×4 |
| `ship` | ship cell 0x22…0x43 | `0xB2A88` (0,0)-(210,120) | `0xB2AD4`×2 | `0xB2B10`×1 | `0xB2B38`×2 |
| `ru` | cell 0 | `0xB1994` (0,0)-(210,150) | `0xB19E0`×3 | `0xB1A3C`×1 | `0xB1A64`×2 |
| `create` | after landing (mode 8) | `0xB2350` (0,0)-(210,170) | `0xB239C`×6 | `0xB2450`×2 | `0xB249C`×6 |
| `dig` | landing at an anomaly (mode 9) | `0xB2568` (0,0)-(210,150) | `0xB25B4`×3 | `0xB2610` | `0xB2638`×3 |

**Layout.** The panel appears **at the cursor** (`gui_group_push` 0x23920 with the event
coordinates), grows right and down from the group rectangle, and when it overflows the edge it is
**mirrored** to the other side of the cursor, otherwise it is clamped to the edge (see
`docs/subsystems/orbit-and-panels.md`); in addition `[G]` — it is clamped **by the bounding box of
its content** (for the race panel, down to y=401, although the group rectangle is only 130 high:
`capture_rect` in the game saves only that rectangle, so clamping by the full bounding box is a
deliberate difference `[G]`). Inside:

- `race`: store — (10,50)-(45,93); sources — (160,50+43k)-(195,93+43k), k = 0…7; sliders
  "Transfer Crew" — (50,70+43k)-(150,80+43k); "Scroll Ships" — (200,50)-(205,394); numbers —
  (11,85)-(44,92) and (161,85+43k)-(194,92+43k);
- `crew`: two rows "store ↔ source": (10,50)/(10,93) on the left, (160,50)/(160,93) on the right,
  sliders (50,70)-(150,80) and (50,113)-(150,123);
- `ship`: (10,50)-(45,92) store, (160,50)-(195,92) ship, slider (50,70)-(150,80);
- `ru`: (10,70)-(45,112) "Colony Ship", (85,30)-(120,65) RU, (160,70)-(195,112) Colony, slider
  (50,90)-(150,100).

**Drawing.** A cell — `widget2_draw_one`: black fill, a 34×34 icon at `(x+1, y+1)`, frame
`fill_rect(1)` in colour **8** (0xF with flag 4). A number — `widget5_draw_one`: fill 0 and text in
font **2** in colour **0xF**, right-aligned to the rectangle. Sliders — the ready-made
`sliders.py` (`widget3_draw_one`). Empty cells/sliders are hidden by flag **1** (as the game sets
`| 1` at the end of `orbit_open_crew_transfer_race`, lines 11668–11686), and "Scroll Ships" is
hidden while there are ≤ 8 sources.

**Transfer.** `source = the new slider value`, `store += (old − new)`; after a step the values and
limits of all sliders are recomputed: `min = min(1, value)`, `max = min(source + store, limit)`; the
limits are `build_action_cost(0, workers[0])` (colony), **20** (dig site), `ship_crew(race,
upgrade)` (ship), `build_action_cost(7, workers[7])` (RU).

**Life cycle.** Opening — `App.open_transfer` (clock pause, `world.clock_pause`); a click on a
slider — capture (`App.transfer_click`), dragging — `App.drag` → `set_from_drag`, release —
`transfer.release`; a click outside the sliders (or the right button) — closing
(`App.close_transfer` → `world.clock_resume`). A frame of the panel without the GUI:
`--screen orbit --transfer race|crew|ship|ru --shot`.

**The quantity panel on landing (mode 8, `orbit_open_create_colony` 0x1CF40).** Two rows
"store ↔ colony": population `colony[+0x10]` (starts at 1) ↔ the race object and the colony's RU
`colony[+0x16]` (starts at 0) ↔ object `0x47`; sliders `0xB2450` — "Transfer Crew" (50,75)-(150,86)
and "Transfer Resource Units" (50,118)-(150,129); the numbers — labels 1/2 (the ship's stock) and
4/5 (the colony's numbers), cells 4/5 in the table are **degenerate** (zero height) and are not
drawn. The limits: `colony_apply_rate0` (for a new colony **0** — the facility has no workers, so
the crew slider is degenerate, as in the game) and `colony_apply_rate7` (15000). OK (a left click
outside the sliders) spends a Landing Pod; cancel (the right button) returns the population and RU
to the stores and removes the colony (`colony_clear`). In `--selftest` — the "colonists" block
(panel, numbers `[None,199,1278,None,1,0]`, pods 5 → 4).

**The dig panel (mode 9, `orbit_open_create_dig` 0x1D1B0).** One row: workers `digsite[+0x14]`
(starts at 1) ↔ the race store, slider (50,90)-(150,100), the limit `FUN_00028040` = **20**; the
cells — the colony ship, the race object, "Dig" with the icon `race_digsite_icon`. OK:
`digsite[+0x12] = race`, `digsite[+0x11]` = **the race's suitability at the pod point**
(`race_planet_suitability` 0x28560 over the temperature from `plasma_map_sample`), `digsite_begin`
0x280A0 (progress 0, flag 2, planet flag `0x20`), Landing Pod −1; cancel returns the workers.
Afterwards the dig marker is drawn as cell `0x45` (icon + the percentage
`progress·100/goal`), and before it starts — as the anomaly `STAR200#0x15A`. In `--selftest` — the
"dig" block (dig site 463 at (300,420), goal 70; workers 1 → 20; OK: flag 2, race 10, speed 39,
pods 5 → 4; cancel: workers 0, store 200, pods 5).

## 20. Economy over time `[V]`

Analysis — `docs/subsystems/orbit-and-panels.md`, code — `Tools\game_sim\economy.py`.

**Rhythm.** `production_advance` 0x2E180 and `digsite_advance` 0x28110 — once per **1000 ms** and
only with the clock pause lifted (the main loop `0x14930`). The scale of a tick is the elapsed
**game** time: `Δ = (world_time − last)·100/1500`, which at speed 400 is ≈104 per second (the
"Game Rate" panel speeds the economy up too).

**What the screens show.** The colony screen shows (`colony_update_sliders` 0x18AA0 +
`colony_draw_counters`): population/`rate0`, ore `+0x12`/1000, RU `+0x16`/(`rate7`/100), build
progress `+0x44`/1000, station progress `+0x3C`/1000, research progress `+0x40`/1000; a tick changes
these numbers every second. The orbit panel — objects 0x47 (RU), 0x48 (fuel), 0x36 (pods): the
collections `colony_collect_ru` (fuel) and `colony_collect_research` (pods) arrive in them, and when
entering the orbit of a colony all three collections do (`colony_collect_*`).

**Dig sites.** The dig marker draws the percentage `progress·100/goal`; once the goal is reached the
site goes dim (flag 1), the artifact from field `+6` is taken (`object_consume`) and the workers
return to the race object — visible in the race counter of the cell panel.

**Acceptance.** `py Tools\game_sim\app.py --selftest` — the "economy" and "dig" blocks (43 of 43).

## 21. Panels opened from markers: colony (mode 10) and dig site (mode 0xB) `[V]`

Source: `FUN_0001da50` **0x1DA50** (called from `orbit_view_handle_event` `case 4` for **cells 0x44
and 0x45** — the colony and dig-site markers on the surface).

| branch | cell | mode | group / cells / sliders / labels | what it does |
|---|---|---|---|---|
| colony | **0x44** | **10** | `0xB2B7C` (0,0)-(210,160) / `0xB2BC8`×6 / `0xB2C7C`×2 / `0xB2CC8`×6 | population `colony[+0x10]` ↔ race store and RU `colony[+0x16]` ↔ RU store; limits `colony_apply_rate0/7` |
| dig site | **0x45** | **0xB** | `0xB2D94` (0,0)-(210,110) / `0xB2DE0`×4 / `0xB2E58`×1 / `0xB2E80`×4 | workers `digsite[+0x14]` ↔ race store (limit `FUN_00028040` = 20) |

The colony layout is the one of the landing panel (§19): store (10,50)/(10,93) on the left, source
(160,50)/(160,93) on the right, sliders (50,75)-(150,86) and (50,118)-(150,129), numbers 1/2 — the
stores, 4/5 — the colony's values (labels 0 and 3 in the table are degenerate). There is no
"OK/cancel" — values are applied immediately (closing is a click outside the sliders). Dig site:
cells (10,20)-(45,55) "Colony Ship", (10,57)-(45,97) the race object, (160,20)-(195,55) "Dig" with
`race_digsite_icon`, (160,57)-(195,97) — empty; slider (50,77)-(150,86); numbers — 1 (store) and
3 (workers).

**Hit-test of the markers.** The colony cell (0x44) is 35×35 around
`(clamp(x,0x11,0x232)−0x11, clamp(y,0xF0,0x1BD)−0x11)`; the dig-site cell (0x45) exists **only for
a started dig** (`flags & 2`): an unstarted site is drawn as the anomaly sprite `STAR200#0x15A`
**without** a cell frame, and a click on it places a landing pod (otherwise a pod could not be
placed at an anomaly — the "next to an anomaly" condition of ±0xF lies entirely inside the cell).

**The Factory icon.** `colony_update_facility_icon` 0x18C80: for facility **2** the picture is
always `base + 1` (assembly: `MOV EDX,[0xB0294]; INC EDX`), ignoring workers and highlighting —
fixed in `colony.facility_pic`.

Acceptance: `--selftest` **43 → 44** (the "marker panels" block).

## 22. Starbase upgrade panel (mode 7) `[V]`

Source: `orbit_open_starbase_upgrades` **0x1C740**; opened by clicking the Starbase cell (type `'J'`
= 0x4A, dispatcher `FUN_0001d8c0`). Implementation — `Tools\game_sim\transfer.py`
(`StarbasePanel`, `open_starbase_panel`).

**Contents.** The list of ships in orbit with `ship[+3] == 0` and an upgrade that is "known":
`FUN_000296b0` 0x296B0 maps a ship type to an upgrade object (0x66…0x7A, all named "Precursor
Artifact") and returns true only if the object is **absent** (state `0xFFFE`) and has flag **0x20**
(the technology has been obtained). In the starting save the flags are zero, so the list is empty
until the player obtains the technology.

**Geometry `[V]`, from the dump:** group `0xB1C40` (0,0)-(150,130); 10 buttons `0xB1C8C` — x = 10,
y = 73 + 40k, icon 35×35 (the picture of the upgrade object, frame 0/1 = normal/upgraded); the
header cell `0xB1DB8` (55,30)-(90,65); the scroll `0xB1DD8` (135,73)-(140,468) with flags 0x14
(enabled when there are more than 10 rows: min 10, value 0, max = the number of rows); 40 labels
`0xB1E00`, 4 per row: (55,75+40k)-(108,90+40k) "Status:", (55,90+40k)-(108,105+40k)
"Cost (RUs):"/"Progress (%)", (108,75+40k)-(125,90+40k) "Available"/"Upgraded",
(108,90+40k)-(125,105+40k) — the value (price 1000 or level 100).

**Behaviour `[V]`, `case 7` of the handler.** A click on a button toggles `ship[+2]`:
`0 → 100` — upgrade, `ru_spend(1000)`; `100 → 0` — revert, `ru_spend(-1000)`. The button is
disabled (`widget1` flag 2) when RU is below the price. RU is the counter of object `0x47` (`ru_get`
0x29A60). The labels change: the base one has "Cost (RUs):" / "Available" / 1000, the upgraded one
"Progress (%)" / "Upgraded" / 100.

**Positioning** — the same `gui_group_push` 0x23920 rule (see
`docs/subsystems/orbit-and-panels.md`): a 150×130 group from the click point, mirroring/clamping at
the edges; the `[G]` safeguard fits the list (up to 10 rows = 400 px) into the screen.

Acceptance: `--selftest` **45 → 46** (the "starbase upgrades" block).

## 23. Panel-group background: LUT_A dimming, bevel and title `[V]`

All group panels (transfer, landing, dig, colony, station) used to be drawn **without a background**
— cells and numbers landed straight on the planet surface, so the widget showed through
completely. In the game `gui_group_draw` 0x23F60 performs three steps before the widgets: blit the
saved background, dim **the whole group rectangle** through LUT_A `0xE0680` (`FUN_00015170(…, 3,
7)`), the LUT_B/LUT_C bevel (`FUN_00015210`) and the title from the group descriptor (`+0x2A`, font
1, colour 0xF, `y1+0xC`, centred). Hence the "semi-transparent background": the dimmed scene
(indices 0x14…0x27) shows through under the panel instead of a flat fill.

Implemented in `Tools\game_sim\frames.py` (`frame_luts`/`draw_frame`/`draw_title`/`draw_group_bg`);
`TransferPanel.draw` and `StarbasePanel.draw` call it first; the rectangles and labels of all 9
panels are read from the `gui_group_push` descriptors (0xB26A0, 0xB1AA8, 0xB2A88, 0xB1994, 0xB2350,
0xB2568, 0xB2B7C, 0xB2D94, 0xB1C40). The formulas and the verification against reference crops are
in `docs/subsystems/orbit-and-panels.md`; acceptance — `--selftest` **46 → 47** (the "panel
background" block).

## 24. Reference-metric table

Metrics after the fixes (matching palette indices pixel by pixel):

| screen | reference | indices | ΔRGB | palette | what remains |
|---|---|---:|---:|---:|---|
| menu | `MainMenu.png` | **0.9998** | 0.06 | 256/256 | mouse cursor in the reference (72 px) |
| system | `StarSystem_Helios.png` | **0.9997** | 0.07 | 256/256 | mouse cursor in the reference (72 px), clock (16 px — the glyph advance of font 2); **fleet window — 1.0000, radar — 1.0000** |
| map | `QuadrantMap_just_rotate_no_names.png` | 0.9563 | 3.03 | 256/256 | **the star projection** (§5.1) + labels/clock |
| orbit | `Screen_Planet_Surface.png` | **0.8221** | 84.7 | 224/256 | plasma **0.7302** (`[U]`: the exact frame), cargo/crew icons and numbers (no objects from the save), tooltip; with fitted temperatures the palette is **256/256** |

## 25. Layout verification against reference screenshots `[V]`

The method: a PNG is read as an array of **indices**, and a `.PIC` record is an array of indices
too, so the comparison is pixel-by-pixel over indices (the palette of the screenshot and the
palette of the record agree on **256 of 256** colours, verified on `STAR210#4`). A match of
**1.000** means pixel for pixel.

### 25.1 What is established

| screen (file) | what explains the frame | match |
|---|---|---|
| `MainMenu.png` | `STAR000#1` (0,0) + `STAR000#2` (598,0); the buttons are **invisible** (empty text) | 0.15 average ΔRGB; the strip **1.000** |
| `StarSystem_Helios.png` | background `STAR400#43` (0,0); panel `STAR400#0` (589,0); fleet window `STAR400#1` (241,243); radar — fill 0x3F + circles; planets — `STAR4xx` sprites | 0.995 / 0.9998 / 0.994 / 1.000 |
| `QuadrantMap_*.png` | fill **0x53** over (0,0)–(597,479) + panel `STAR220#1` (598,0) + 11 `STAR220` buttons (602, y) | 0.53 — 279 724 px; panel **1.000**; buttons **1.000** |
| `Icom_Screen.png` | one picture `STAR800#22` (or `#1` — they are identical) over the whole screen | **0.998** |
| `Colony_Surface.png` | landscape `STAR715#20`/`#41` (0,0) + panels on top | 0.714 |
| `PreBattle_screen_choose_ship_to_battle.png` | panel `STAR000#5` (598,0) + background from `STAR2xx` | panel 0.957 |
| `Battle_two_ships.png` | `STAR401#0` (0,0) + panel `STAR220#31/32` | 0.949 |
| `Screen_Planet_Surface.png` | no 640×480 picture fits (0.59 at best) — assembled from sprites | — |

### 25.2 Details taken from the reference frames

- **Buttons are 34×34, not 36×36.** The 36×36 rectangle in the descriptor is the hit-box (and the
  frame for *text* buttons of dialogs); the 34×34 icon sprite is drawn at `(x, y)` from the table
  (`602, 290/328/366/404/442`). For the menu the hit-box is 36×36 at (601, 289+38i), but there are
  no sprites there at all.
- **State frames**: the record pairs `004/005`, `006/007`, `008/009`, `010/011`, `040/041`. Which
  frames ended up in the references: map — "Quadrant" → `#5` (the current screen), "Colony" →
  `#11` (unavailable); system — "System" → `#7`, "Colony" → `#11`; the other frames are the base
  ones (`#4`, `#8`, `#40`).
- **Position in the `.PIC` record header**: `u16 +0x0A = x`, `u16 +0x0C = y` (`+0x08` is the flag
  `0xFF00` = a record with a palette). For whole sprites (`STAR000#2` → 598,0; `STAR400#1` →
  241,243; `STAR220#2` → 602,40) this is the draw position; for 34×34 "tiles" it is the cell
  coordinate in a virtual atlas — (1,1), (1,36), (1,71)… — so for buttons take the position from
  the widget table, not from the header.
- **The pop-up tooltip** (`ui_tooltip_draw` 0x2FD80, called every tick from `main_menu_loop`)
  appears after **1000 ms** of hovering (`get_ticks`) and is redrawn when the mouse moves. The
  rectangle: `x0 = mouse_x − text_width/2`, `y0 = mouse_y + 0x14`, `x1 = x0 + text_width + 4`,
  `y1 = y0 + font_height + 2`; when `x1 > 0x27F` it shifts left, when `y1 > 0x1DF` — up. The
  decoration: fill in colour 0 (`fill_rect` mode 1), a second fill in colour **0xE** (mode 2), text
  in colour `(0, 0xE)`. The area is saved into the sprite `0xE5874` (`capture_rect`) and restored
  by `ui_tooltip_erase` 0x2FF80. `ui_tooltip_set_hover` 0x2FFC0 resets the deadline when the item
  changes.
- **Menu keys** (`main_menu_loop` 0x30A10): `0x0D` — select, `0x1B` — Quit (item 4), `0x148`/`0x150`
  — cycle through active items, `0x13B` — help (`show_help_screen('\b')`), `0x1FF` —
  `save_screenshot_pcx`; with no saves the help screen is shown at start (`show_help_screen('\a')`).
- **System radar**: centre **(118, 361)**, the region (0,239)–(236,479) in colour 0x3F, orbit radii
  = PLAN `+0x26`, planet dots of radius 3 at `(118+px, 361+py)`.
- **System fleet window**: a 357×237 picture at (241,243) → the region (241,243)–(597,479); a 6×5
  grid, slots with a step: `X` from table `0xB30BE` (240, 300, 360, 420, 480; odd rows 270, 330,
  390, 450, 510), `Y` from `0xB30FA` (240…440 stride 40) — see
  `docs/subsystems/system-screen.md`.
- **`STAR210.PIC` is a set of screenshots**, not a drawn resource: there are no references to
  `0x2100000` in the decompilation, but `rec 0` ≈ the quadrant map frame (0.95), `rec 4` ≈ the
  Helios system frame (0.986), `rec 13..15` ≈ the planet surface (0.59). Use it as a **reference
  for render regression**: the comparison runs over indices and does not require the game to run.

### 25.3 How to verify

```powershell
# index arrays on both sides: .PIC record -> indices, screenshot -> indices, then compare by mask
py Tools\sc3_formats\screen_ref.py compare a.png b.png [--mask x0,y0,x1,y1]
py Tools\sc3_formats\screen_ref.py regions a.png b.png
```

The measurements behind all of this were one-off scripts that have since been deleted; the working
comparison tool is `Tools\sc3_formats\screen_ref.py` (the share of matching indices plus the
residual components with their bounding boxes). That is how the window "grooves", the planet
positions and the button mismatches were found.

### 25.4 Refinements obtained during implementation `[V]`

- **The clock panel is on all three screens** (`widget6_draw_one` 0x27E80): the rectangle
  **(1,470)–(74,478)** in colour 0, the text of `clock_format()` — font 2, colour **0xF**,
  centred: `x = (x1 + x2 − text_width)/2 + 2`, `y = y1 + 2`. The prototype used to draw the clock
  at (8,462) in font 1 — wrong.
- **The window groove** (`draw_window_separator(0, 0x256, 0xED, 0xEC, 0x1DF)`): the arguments go in
  the order `(x1, x2, y1, y2, y3)`, so the horizontal lines lie at `y = 236/237/238` (colours
  0xF/7/8) and the vertical ones at `x = 237/238/239`; the pixels (237,238) and (598,238) are in
  colour 7. The first version was shifted by 1 px (y=237..239, x=236..238), which produced ~3 700
  extra mismatches.
- **The fleet-window backing**: before the `STAR400#1` picture the region **(240,239)–(597,479)** is
  filled with colour **0x3F** (visible as a 1 px strip on the left and 4 px on top).
- **The right-strip panel**: for the **menu** — `STAR000#2` (42×480 at (598,0), flag `0xFF00`), for
  the **system** — **`STAR400#0`** (51×480 at **(589,0)**, flag `0x0000`), for the **map** —
  `STAR220#1` (42×480 at (598,0)). The system used to be built with `STAR000#2` by mistake: the
  comparison "by the button mask" dropped exactly the regions where they differ (`STAR000#2` ↔
  `STAR400#0[:,9:51]` = 0.8054) and hid the only remaining difference — row 441 (0 in the reference
  and in `STAR400#0`, 8 in `STAR000#2`). The left edge of the system panel is visible as 9 separate
  columns x=589…597 (match 0.9953).
- **The palette is a property of the screen, not of the picture**: the LUT is changed only by
  `read_picture_header`/`get_cached_picture`/`load_sprite`, and only for records with flag `0xFF00`.
  Because the prototype applied the palette on every draw, the menu panel recoloured the already
  drawn **planets** (the `STAR4xx` frames have no palette at all) — that was the recorded "planet
  palette is broken" defect.
- **The defect is fixed:** `Screen` keeps the LUT as state, `draw()` does not touch the palette,
  `use_palette(pid)` overrides the range by `pal_off`, and every screen sets its own palette
  explicitly. Result for the system screen: **ΔRGB 2.95 → 0.54**, frame palette **256/256**,
  indices 0.9962 → **0.9964** (row 441 went away after switching the panel to `STAR400#0`). Menu:
  ΔRGB **0.06**. Map: palette 256/256, ΔRGB 3.03 — that is no longer the palette but the shifted
  star positions.
- **Planet sprites**: the offset comes from the record header (`+0x0A/+0x0C`), usually `(1,1)`, so
  the actual position is `(x − r + hx, y − r + hy)`. A hard-coded `+1/+1` produced a one-row error
  on planets 467/468.
- **The map toggles are on by default** (`galaxy_map_load_toggles`: `DAT = (ini_value == 0)`), which
  is why in the reference all six are drawn with their base frame (12,15,19,21,23,25).
- **The star projection of the map is an open question** — see §5.1.
- **The 0x53 background on the map** and **the `STAR400#43` art on the system screen** were
  confirmed once more: after the fixes the map strip gives 0.9994 and the top of the system 0.9985.

## 26. Screen reconstruction order

1. **Start menu** — the layout is known (§3), it needs no data: 2 backgrounds + 5 buttons.
2. **Quadrant Map** — the layout is known (§5), the world data exists (see
   `docs/subsystems/gameplay-world.md`).
3. **System** — regions and radar are known (§6), the planets are taken from PLAN.
4. **Orbit (surface + inventory/fuel/resources/pods/races)** — the richest one: the panel and the
   counters first, then the plasma map and the dialogs (§7).
5. **Colony** — landscape STAR715 + sliders/indicators (§8).
6. **ICOM** — done: frame `STAR800#1` + portrait `STAR800#22` + the list on top, §10.
7. **Credits** — the layout is known (§9), the pictures are STAR800 records 2..0x31.
8. **Ship selection** (0x3BDA0) — done (0.9998, §11, `docs/melee/ship-select-and-fleet.md`);
   **battle** — done (HUD 1:1 + the playable scenario, §11).

## 27. Items still to capture

- ~~The ICOM menu and its items~~ — **done** (§10): the ICOM screen is the dialogue theme 0x0B —
  background `STAR800#1`, portrait `STAR800#22` (the whole screen), text **on top** at (14,40) in
  font 1, list 34170; the remainder in `--selftest` — 113 px of cursor, 0.9996.
- ~~The ship-selection screen~~ — **done** (§11): star field (seed 2) + `STAR000#5` + the `0x2D`
  button; the "28×76 object in the centre" is identified: the Colony icon (cell 0) and its crew,
  see `docs/melee/ship-select-and-fleet.md`; the remainder of the frame — 72 px of mouse cursor.
- ~~Battle~~ — **HUD 1:1 + the scenario** (§11); still to capture: the scene objects of the
  reference (the planet 26×27, 9×8/10×9/10×5) and the battle stars (camera centre/zoom).
- ~~The source of the right panel in the system~~ — **closed**: the panel is `STAR400#0` (51×480 at
  (589,0), no palette), and its left 9 columns match the reference at 0.9953.
- Colony sliders (`0xB0C60`, stride 0x26) and the 6 indicators — the fields of the descriptor.
- The planet-surface screen (`Screen_Planet_Surface.png`): no 640×480 picture explains the frame
  (0.59 at best, `STAR210#13..15`) → the frame is assembled from many sprites, so the `surface_*`
  functions need further analysis (§7).
- Credits: check that `:` inside the lines is not part of the text.

## 28. The screen prototype (tools and command line)

`Tools\game_sim\` — the screens on real data and real layout:

```
py Tools\game_sim\app.py                    # GUI: main menu
py Tools\game_sim\app.py --screen map       # GUI: quadrant map
py Tools\game_sim\app.py --screen system    # GUI: system screen
py Tools\game_sim\app.py --screen orbit     # GUI: orbit screen (planet surface)
py Tools\game_sim\app.py --shot out.png [--screen map|system|orbit]   # a frame without the GUI
py Tools\game_sim\app.py --selftest         # frames + comparison with the references by indices
py Tools\sc3_formats\screen_ref.py compare a.png b.png [--mask x0,y0,x1,y1]
py Tools\sc3_formats\screen_ref.py regions a.png b.png
```

> On a console with cp866 the `Δ` character breaks printing — run with `$env:PYTHONUTF8='1'`.

- `pics.py` — `.PIC` through `pic.py` (a record = `{w,h,palette,pixels}`), a 640×480 frame buffer
  with a working palette, the primitives `rect/line/pixel`, `circle_game` (an exact
  `draw_circle` 0x63660), `recolor` (`replace_color_rect`), `draw_default`/`header` (the position
  from the record header), `use_palette` (a palette without a picture), `save` (a palette PNG —
  indices comparable with the reference);
- `world.py` — the tables **SYST** (132 systems) and **PLAN** (1028 planets, `planets.bin`), the
  system background by `0xB32B8[system & 0xF]`, the starting system **Helios** (No. 61), the clock
  `Day %d, %03d:%02d`, `system_distance`, fuel by `galaxy_star_fuel_color` (`dist·0x28` one way,
  `dist·0x50` round trip);
- `app.py` — four screens: main menu (`STAR000` records 1/2, **invisible** buttons, the tooltip
  after 1000 ms), quadrant map (fill 0x53, panel `STAR220#1`, 11 buttons 34×34 with frame
  switching, the fuel scale, the filter window), the system screen (art `STAR400#29..44`, planets
  from PLAN with 32-frame animation, label leader lines, radar, fleet window, window "groove", clock
  panel) and the **orbit screen** (§7: `STAR600#2`, plasma from `plasma.py`, the 13×25 grid, 68
  cargo slots, buttons, colony marker);
- `screen_ref.py` — comparison of a frame with a reference: the share of matching indices plus the
  residual components with bounding boxes (that is how the mismatches in the radar window and the
  window "groove" were found).
