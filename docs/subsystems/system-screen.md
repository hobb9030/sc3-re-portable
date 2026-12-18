# System screen: specification of the layout, data and behaviour

This is the full specification of the **System** screen (the solar-system view) as it is
reproduced by the prototype: the draw order, the regions and who paints them, the PLAN/SYST
data that positions everything, the bottom-left radar read as a flight console (side colours,
fleet icons, arrival), and fleet control through the bottom-right fleet window (selection,
split, merge, mouse semantics). Every address, coordinate, picture id and metric is taken from
the decompilation and the game data; nothing here depends on running the original executable
except for the final pixel comparison.

Markers: `[V]` — taken from the code/data and verified, `[G]` — hypothesis, `[U]` — not
established.

> The reference screenshots used for the comparison (`Pics\Screens\*.png`) are captures of the
> original game and are **not published** with this repository. All metric values below are kept
> as measured, but "compare with the reference" means: capture your own screenshots from your
> **own** copy of the game and compare them with `Tools\sc3_formats\screen_ref.py`.

---

## 1. Where the screen sits, entry and exit

- Interface mode **2** (`DAT_000aee99`), handler `system_view_handle_event` 0x232F0, drawing —
  `system_view_redraw` 0x230B0. The loop is shared — `game_interface_loop` 0x14940.
- Entry: the **System** button of the command panel (sprite `STAR220:006`) from the quadrant map,
  or a transition event; opening — `system_view_open` 0x211C0.
- Restriction: when `system_is_navigable()` is false, the **Quadrant (0)** button goes dim.

## 2. Draw order (`system_view_redraw`) `[V]`

1. `clear_screen(0)`;
2. **right panel** `get_cached_picture(0x1900000,1)` = **`STAR400#0`** — 51×480 at **(589,0)**,
   record flag `0x0000` (no palette, so the LUT is not disturbed); the palette of the screen is
   `read_picture_header(0x1910000)` in `system_view_open` = **`STAR401#0`** (verified: the
   palette of the reference matches 256/256);
3. `gui_draw_all()` — the 5 command-panel buttons from table `0xB3138` (`x=602`, `y=290, 328,
   366, 404, 442`; records `220:004/006/008/010/040`). Dimmed: button 2 (Colony) — when
   `colony_actions_available()==0`, button 3 — when `colony_is_player_active()==0`;
4. **system background** `system_view_draw_background` `[V]`: table **`0xB32B8`** (16 records,
   `picture-id`): the index is `system & 0xF`; exceptions — system flag `0x20` → picture
   `0x190002D`, flag `0x80` → the background is not drawn at all;
5. **planets** (`system_view_draw_planets`), **labels** (`system_view_draw_planet_labels`),
   **hover** (`system_view_draw_hover`);
6. **radar** (`system_view_draw_radar`), **fleet window** (`system_view_draw_fleet_window`:
   backing 0x3F over (240,239)–(597,479), then `STAR400#1` at (241,243));
7. the window separators — `draw_window_separator(0, 0x256, 0xED, 0xEC, 0x1DF)`; the arguments
   go in the order `(x1, x2, y1, y2, y3)`: the horizontal lines at `y = 236/237/238` (colours
   0xF/7/8), the vertical ones at `x = 237/238/239` down to `y = 479`, and the pixels (237,238)
   and (598,238) in colour 7;
8. the clock panel `widget6_draw_one` 0x27E80 — `(1…74, 470…478)`, text in font 2 in colour 0xF.

## 3. Screen regions `[V]`

| region | rectangle | who draws it |
|---|---|---|
| planets | `(0…597, 0…239)`, clipped from the left by `0xE2444` | background black (`clear_screen`), then the system art `STAR400#29..44` at (0,0) |
| system radar | `(0…236, 239…479)`, background colour **0x3F** | `system_view_draw_radar` |
| fleet window | backing **0x3F** over `(240…597, 239…479)`, then the picture **`STAR400#1`** 357×237 at **(241,243)** | `system_view_draw_fleet_window` |
| clock panel | `(1…74, 470…478)` — fill 0 + text in font 2 in colour 0xF, centred | `widget6_draw_one` 0x27E80 |
| command panel | `x=602…635`, 5 buttons **34×34** at `y=290/328/366/404/442` | `gui_draw_all` |
| right panel | **`STAR400#0`** 51×480 at **(589,0)** (the visible part of the strip is x 598…639) | `system_view_redraw` step 2 |
| screen palette | **`STAR401#0`** — matches the palette of the reference 256/256 | `read_picture_header(0x1910000)` |

The left margin of the planets: `DAT_000e2444 = planet[+0x1C] − planet[+0x20] − 2` (from the
first planet) — the planets are "pressed" against the right edge of the window, leaving a strip
on the left for the labels.

## 4. Data `[V]`

**System** (SYST 0xB3AE8, 132 × 0x1A): `+0x10` number of planets, `+0x14` id of the first
planet; for **Helios** — 11 planets, the range **458…468**.

**Planet** (PLAN 0xB5A90, 1028 × 0x2C) — the fields the screen needs:

| field | meaning |
|---|---|
| `+0` | system |
| `+2` | flags: `0x2` explored, `0x80` hidden (not part of the visible list), `0x100`/`0x800` — other |
| `+4` | picture-id = `(file<<16)\|first frame`, 32 rotation frames |
| `+8` | `char*` name (or 0 → "`<race>` Colony") |
| `+0xC` | mass (for sizes/radar) |
| `+0x10/+0x14` | temperature min/max |
| `+0x18` | surface generator seed |
| `+0x1C/+0x1E` | **position on the system screen** (planet centre) |
| `+0x20` | **half-size** (both the hit-test radius and the drawing offset) |
| `+0x22/+0x24` | **position on the radar** (offset from the centre of the circle) |
| `+0x26` | **orbit radius on the radar** |

### 4.1 The Helios planet table (458…468)

Verified **pixel by pixel**: all 11 records read as a static table and match exactly what is
drawn (flag `0x80` = a moon: it is drawn, but is not part of the visible list, the labels or the
radar).

| id | flags | picture | screen (x,y) | r | radar (dx,dy) | orbit | in the reference |
|---:|---|---|---|---:|---|---:|---|
| 458 | — | `488:160` | (79, 93) | 14 | (11,−15) | 19 | blob (66…91, 80…106) |
| 459 | — | `495:64` | (131, 93) | 23 | (−20,−19) | 28 | blob (109…153, 71…114) |
| 460 | `0x80` | `471:288` | (131, 134) | 10 | (−20,−19) | 28 | blob (123…139, 125…141) |
| 461 | `0x2` | `457:32` | (203, 93) | 34 | (37,13) | 40 | **`STAR457#32` 66×66 at (170,60) — 1.000** |
| 462 | `0x80` | `491:416` | (203, 141) | 6 | (37,13) | 40 | blob (198…207, 136…146) |
| 463 | — | `428:96` | (272, 93) | 20 | (54,−11) | 56 | blob (253…290, 75…111) |
| 464 | — | `472:160` | (321, 93) | 14 | (3,−65) | 66 | blob (308…333, 80…106) |
| 465 | — | `409:128` | (367, 93) | 17 | (67,−27) | 73 | blob (351…382, 78…108) |
| 466 | `0x80` | `467:480` | (367, 122) | 4 | (67,−27) | 73 | blob (364…372, 119…127) |
| 467 | — | `409:192` | (412, 93) | 13 | (81,−14) | 83 | **`STAR409#192` 24×24 at (400,82) — 1.000** |
| 468 | `0x80` | `412:416` | (412, 120) | 6 | (81,−14) | 83 | blob (407…416, 115…125) |

Conclusion: `+0x1C/+0x1E/+0x20` are **stored in the data, not computed** (the PLAN table 0xB5A90
is initialised directly in object 2: `SC3_analysis\data\obj2_full.bin`, `VA − 0xA0000`; the same
table is exported as `SC3_analysis\data\planets.bin`, 1028 × 0x2C). A moon (`0x80`) shares
`+0x22/+0x24/+0x26` with its host planet. The planets of the main row stand at `y = 93`, the
moons below (`y = 120…141`), and the orbit radius grows with X.

## 5. Planets: positioning and animation `[V/G]`

- drawing: `push_draw_origin(x − r, y − r)` → the sprite of record `planet+4` (the record itself
  carries an offset `(1,1)` in its header, so the actual top-left corner is `(x − r + 1,
  y − r + 1)`, sprite size `≈ 2r`) — verified: planet 461 (203,93,r=34) → `STAR457#32` 66×66 at
  (170,60), pixel for pixel;
- the planet the fleet is standing at (`0xB4852`) is drawn with a **rotation animation**:
  `system_view_load_planet_frames` 0x21130 loads 32 frames (`planet+4 … planet+4+31`) into the
  sprite array `0xE2000`; `planet_draw_orbit_anim` changes the frame every `0x3C` (60) ticks =
  **~60 ms per frame** (≈16.6 "revolutions" per second — `[G]`: `get_ticks` is probably in ms),
  and additionally draws the orbit marker `planet_draw_orbit_marker(planet, 2)`;
- labels (`system_view_draw_planet_labels`): font 2, colour 0xF; for explored planets (flag `0x2`)
  — a vertical line from `(x−half−2, y)` to the common column `label_x` and up to
  `0x2A − n·line_height`, the text at `(label_x+10, 0x28 − n·line_height)`; the text is the planet
  name or "`<race>` Colony" (from `colony_find`), for hidden planets no label is drawn but the
  column is still counted;
- the system name is in the top-right corner: `(0x252 − width, 3)`, font 1, colour 0xF.

## 6. The radar `[V]`

- background: `fill_rect(2, 0, 239, 236, 479)`, colour **0x3F**;
- **orbits**: for each visible planet `draw_circle(1, 118, 361, planet[+0x26], 1, 1)` — circles
  around the centre **(118, 361)** with the radius from the planet data;
- **planet dots**: `draw_circle(2, 118 + rx, 361 + ry, 3, c_hi, c_lo)` — a filled dot of radius 3,
  the colour from table **`0xB3310`** = `{10, 11, 12, 7}` by the **class of the colony's race**
  (`colony_get_side` = byte `+8` of the colony; `0` — the player's colony): **10 = bright green
  (0,255,0)** — own/allied, **11 = cyan (0,255,255)** — neutral, **12 = red (255,0,0)** — enemy,
  **7 = grey (170,170,170)** — no colony (an uninhabited planet). Verified against the reference:
  the dot of planet 461 (radar (37,13)) — colour 10; the other dots — 7;
- **fleets**: `radar_draw_fleets` → `system_view_layout_fleets` distributes the fleets over slots
  at the planets (see §13.3) and for each fleet of the current system calls
  `radar_draw_fleet(index, 118 + (x>>16), 361 + (y>>16), side, race)`;
- **hit-test**: `|x − (118+rx)| < 4` and `|y − (361+ry)| < 4` (a radar planet), with a separate
  function for fleets.

## 7. The fleet window `[V]`

- background: `fill_rect(2, 240, 239, 597, 479)`, colour **0x3F**, then `STAR400` record 1;
- a **grid of 5 columns × 6 rows, "checkerboard"**: X from table `0xB30BE` (30 shorts):
  even rows `240, 300, 360, 420, 480`, odd rows `270, 330, 390, 450, 510`;
  Y from `0xB30FA`: `240, 280, 320, 360, 400, 440`;
- a ship slot: the sprite of the type from `0xE24A4` (`ship_type*0x1E`); for type `0x15` the
  offset is +0x14 in Y;
- the labels "N" and "U" (upgrade): font 2, colour **0xE**, coordinates from `0xB31D4/0xB31D6`
  (8 bytes per type), the text `"%d%s"`, `" U"` when upgraded;
- **selection**: the frame `fill_rect(4, …)` over the rectangle from **`0xB31D0`** (8 bytes per
  type: x1,y1,x2,y2), the state of the 30 cells is the array `0xE2484`, the temporary "marquee" —
  `0xE2466`;
- while a selection is in progress — the dashed line `gui_draw_dash_h/v` from `(0xE23C8,
  0xE23CC)`.

## 8. Interaction `[V]`, structure

`system_view_click` 0x21E50 (the coordinates: `0xE280A` = **Y**, `0xE280C` = **X**):

1. `Y < 0xEF` → the planets zone → `system_view_pick_planet` (the square `|dx|≤half, |dy|≤half`)
   → hover `0xE280E` + the tooltip (unless flag `0x301` is set);
2. `X < 0xED` → the radar zone → first `system_view_pick_radar_fleet`, otherwise
   `system_view_pick_radar_planet`;
   - a click on a planet in the radar: if the planet has flags `0x100`/`0x80` → `fleet_set_planet`
     (enter orbit), otherwise `fleet_set_destination` (flight inside the system);
3. `X < 0x255` (and Y below 239) → the fleet window → `system_view_marquee` (rubber-band
   selection), cell check-boxes, then split/merge: `fleet_split_by_selection` 0x21850;
4. a click on the panel buttons — 5 transitions (Quadrant/System/Orbit/Colony/Control), dimmed
   according to colony state.

## 9. Missing pieces for the implementation

1. **`draw_circle`** — the exact geometry (radius, thickness, the "two colours" c_hi/c_lo).
2. **`radar_draw_fleet`** and `system_view_layout_fleets` — how the fleet icons and their colours
   are laid out by side. — **closed**: the number on the marker comes from fleet field `+0x2B`
   (the effective ship counter) and is drawn in font 2 at `(x+5, y)` with a space before the
   digits.
3. **`planet_draw_orbit_marker`** — the shape/blinking of the current-orbit marker. — **closed**:
   4 corners, length `((y2−y1)+1)/4`, colour 10 (cursor) / 2 (the planet under the fleet).
4. **`system_view_draw_planet_tooltip`** — what exactly is shown above a planet. — **closed**: the
   lines `PLANET/MOON <name>`, `COLONY %d%%`, `ANOMALY`/`DIG`, `RESOURCES`, `TEMPERATURE`,
   `OXYGEN/NITROGEN`, `AMMONIA/METHANE` (see `docs/subsystems/screens.md`); on the system screen —
   with the coordinate `x = planet.x − planet.r` (clamped to `0x1A1`) and `y = 0xB6`.
5. **Ship sprites** (`0xE24A4` is filled from the ship pack) — which file/record, and how a ship
   type (a `char` in the slot record) maps to a table row.
6. **Mode transitions** (event `0x2000`/`3`) and the keys (Esc, arrows) — for full navigation
   between screens.
7. ~~The exact scale/orientation of the system background~~ — **closed**: the background comes
   from table `0xB32B8[system & 0xF]`; for Helios (61 → 13) = `STAR400#43` (71×221) at (0,0),
   verified 0.995.

## 10. Verification

1. **A pixel-exact reference exists** — `StarSystem_Helios.png` plus `STAR210.PIC#4` (the same
   frame without the cursor). The comparison runs over palette indices
   (`Tools\sc3_formats\screen_ref.py`) and does not require running the game.
2. **Match of the prototype: 0.9964 (ΔRGB 0.54, palette 256/256)** as measured before the fleet
   window and the radar were finished (`py Tools\game_sim\app.py --selftest`). The remainder is
   only dynamics and frame state: the fleet in the window (483 px), the clock text (177 px — the
   reference shows another time), the mouse cursor in the reference (72 px), the fleet marker on
   the radar (46 px), one row of the panel (34 px). Region by region: top 0.9985, radar 0.9941,
   fleet window 0.9940, strip 0.9982.
3. **Data**: PLAN is read from `obj2_full.bin` at `VA 0xB5A90 + id·0x2C` — see §4; the Helios
   values already agreed with the picture.
4. **Interaction**: a click on a planet sets hover and shows the data; a click on the radar moves
   the fleet; a selection in the fleet window draws a frame.

## 11. Implementation stages

1. **S1. Data.** Load PLAN (1028) + SYST (already there), build the list of visible planets
   (`flag & 0x80` — skip) and select the system `Helios`.
2. **S2. Static frame.** Background `STAR400:0` + the variant `0xB32B8[61&0xF]`, planets at
   `(x−half, y−half)`, the system name, the labels with their lines and the `label_x` column, the
   radar (circles + dots), the fleet window (5×6 grid + slots), the command panel.
3. **S3. State and hover.** Hit-tests (planet/radar/fleet window), highlighting, tooltip.
4. **S4. Fleets and in-system flight.** `fleet_set_destination`/`fleet_set_planet` (without
   animation at first), the orbit marker, the rotation animation of the planet under the fleet.
5. **S5. Fleet window.** Cell selection, split/merge, the "N U" labels.
6. **S6. Transitions.** System ↔ Quadrant ↔ Orbit.

## 12. Risks

- Without a reference screenshot of a system the comparison would be "by eye" — a frame from the
  game is required.
- Ship sprites and fleet markers live at runtime (`0xE24A4`) — the ship pack has to be found
  (`STAR400`–`STAR500`? see `docs/data-formats/images-and-palettes.md`), otherwise the fleet
  window stays empty.
- The rotation animation (60 ms per frame) and the "orbit marker" are visual details that have to
  be caught at the right moment in the reference. Note: `StarSystem_Helios.png` was captured with
  no planet under the fleet (`0xB4852 = -1`), so all planets are static and the frame matches at
  0.9997.

## 13. The radar as a flight console: icons, colours, arrival `[V]`

The bottom-left window is not just a map of the system but a flight console: it shows who lives
where, where our fleet is flying, and what will happen on arrival.

### 13.1 Side colours

The class of a race (`race_get_class` = byte `RACE+2`) is copied to all objects of the race when
the attitude changes (`race_set_class` 0x28440: fleets `+0x22`, colonies `+8`, planets). The same
byte is the index into the colour tables:

| class | meaning | planet dots (`0xB3310`) | fleets, unselected (`0xB3304`) | fleets, selected (`0xB3308` / `0xB330C`) |
|---:|---|---|---|---|
| 0 | own/allied | **10** (0,255,0) bright green | 2 (0,170,0) dark green | **14 (255,255,0) yellow** — the selected player fleet |
| 1 | neutral | **11** (0,255,255) cyan | 3 (0,170,170) | 11 (0,255,255) |
| 2 | enemy | **12** (255,0,0) red | 4 (170,0,0) dark red | 12 (255,0,0) |
| 3 (service) | no colony — `system_view_draw_radar` substitutes this value itself | **7** (170,170,170) grey | 5 (170,0,170) | 13 (255,0,255) |

`fleet_arrive` also encounters classes `2` and `9` — both count as enemies (the colour tables
only cover the indices `0..3`; for `9` the game reads a byte from the neighbouring table; in
practice the classes are 0/1/2).

The formula of `radar_draw_fleet` 0x22C40: if the fleet is selected (`id == DAT_000e2440`), then
for class 0 `0xB330C[2]` = **14 (yellow)** is taken, otherwise `0xB3308[class]`; for unselected
fleets — `0xB3304[class]`. The Helios reference shows it: a yellow marker (the selected player
fleet), a dark-green one (an allied fleet) and a dark-red one (an enemy fleet), while the dot of
planet 461 is bright green (a player colony).

### 13.2 The fleet icon is drawn from primitives, not a picture

There is no sprite: the marker is drawn with lines and text (`radar_draw_fleet`), all in the side
colour:

1. a **5×5 plus**: `draw_line(x−2, y, x+2, y)` and `draw_line(x, y−2, x, y+2)`;
2. a **leader** ("footnote"): `draw_line(x+2, y+2, x+4, y+4)` and `line_to(x+7, y+4)` — a diagonal
   down-right and a 3 px horizontal tail;
3. the **fleet tag**: `"C"` for fleet 0 (the command fleet) or `"U"` with flag `0x20`, font 2, at
   `(x+4, y−2)`;
4. the **race number**: a space at `(x+5, y)` and the number (`itoa`) right behind it —
   `FUN_00015b40(race)`.

Verified pixel by pixel against `StarSystem_Helios.png`: for the marker at (159,378) the reference
holds exactly `(157..161,378)` + `(159,376..380)` (the plus), `(161,380)→(163,382)→(166,382)` (the
leader) and the digit at `(168..170, 378..382)` — it agrees with the code down to the pixel.

### 13.3 Where the icons sit

`system_view_layout_fleets` 0x22B50: for each planet 4 slots are taken —
`x = planet[+0x22] + 0xB32FC[slot]` (the table `{4, −12, 16, −24}`), `y = planet[+0x24] + 4 + 8·k`;
the fleets of that planet (`fleet_find_next_by_planet`) are distributed over the slots in order of
appearance (fleet field `+0x22`). As a result the marker always "hangs" at the dot of its own
planet, and while flying it moves along the interpolated position (`fleet_update_all`).

### 13.4 Flight and arrival

- a click on a planet (on top or in the radar) with the player fleet selected → the "orbit"
  planet is cleared (`DAT_000b4852 = 0xffff`), the engine sound starts and
  `fleet_set_destination(fleet, planet)` 0x2BF40 runs: the vector, the speed and the ETA are
  computed and flag `0x40` (in transit) is set;
- `fleet_update_all` 0x2C3F0 moves the position (16.16) by `speed · dt` every tick; the speed is
  `fleet_get_speed` 0x2BF30: **the player fleet 0x3C00000, all others 0x2800000** (1.5 times
  slower); when the ETA is reached `fleet_arrive` 0x2C930 is called;
- `fleet_arrive`: clears `0x40`, sets `0x80` (in orbit), silences the engine sound; if **fleet 0**
  has arrived — `orbit_enter_planet(planet)` 0x19220: `DAT_000b4852 = planet` (the target of the
  Orbit screen), `planet_set_flag(planet, 6)` (flags `0x0006`: explored + 0x4; **not** "visited" —
  "visited" is tested separately as `planet_test_flag(planet, 0x100)` in `planet_is_visited`), a
  "race met" mark, the collection of RU/objects/research/artifacts and `ui_post_event(0x4000)` —
  i.e. **the planet surface screen becomes available**;
- **dialogue**: if the planet has a colony (`colony_find`) — `first_contact_colony` 0x2CB90 →
  `race_dialog_start(colony race, 0xffff, 1)` and `planet_set_flag(planet, 2)`. If there is no
  colony, the communication screen is not called at all;
- if there are foreign fleets in the system: `encounter_mark` for the pairs, then a battle
  (`battle_autoresolve` with flag `DAT_000b4880`) or a skirmish through `fleet_meet` when the
  fleets close in;
- **why "the ally says nothing"**: `race_dialog_start` takes the race's slot from the dialogue
  table `0xDB780` (28 records × 0x11; `dialog_race_slot` 0x57D00, `-1` — the race is not in the
  table), and when the node `0xffff` is passed it calls the slot's "default theme" (for example
  `dialog_slot00_topic` 0x57FF0 → node `0x84`). Nothing starts if the slot is missing **or** the
  theme returned `0xffff` — which is exactly the "conquered Ktangs have nothing to say" case:
  their scenario offers no theme in the current state.

### 13.5 Implemented `[V]`

All of the above is done in `Tools\game_sim` and verified against the reference:

1. **colonies and fleets are read from `RESTART.DAT`** (`world.load_save`: the `COLO`/`FLEE`
   blocks are recognised by their contents, see `docs/data-formats/save-files.md`) — 26 colonies
   and 98 fleets, three of them in Helios: 0 (in transit, radar (91,66)), 71 (at planet 461, class
   0), 72 (at planet 463, class 2);
2. **planet dots** — filled circles r=3 in the colour of the colony class (10/11/12/7);
3. **fleet markers** — a 5×5 plus, the leader `(x+2,y+2)→(x+4,y+4)→(x+7,y+4)`, the tag `C` at
   `(x+4,y−2)`, the ship count at `(x+9,y)`; the colour: unselected — `0xB3304[class]`, selected
   of class 0 — yellow `14`, otherwise `0xB3308[class]`; the layout at a planet — by the slots
   `{4, −12, 16, −24}` (the first free slot for the planet's class), step down 8;
4. **flight**: a click on a planet with the fleet selected → `fleet_set_destination` (flag 0x40,
   vector and ETA), movement in `App.advance`, arrival — `App.fleet_arrive`: flag 0x80,
   `orbit_planet` (the analogue of `orbit_enter_planet`), and if the planet has a colony — an
   attempt at a dialogue (`dialog_race`);
5. **acceptance**: the radar region **without the clock panel — 1.0000 (ΔRGB 0.00, 0 differing
   pixels)**, the fleet markers separately — **1.0000**; the whole system screen 0.9967 / ΔRGB
   0.49. The behaviour is checked in `--selftest`: "flight: was (planet −1, flags 0x00) → now
   (planet 461, flags 0x80), orbit 461, dialogue race 10".

## 14. Fleet control: activation, the fleet window, split and merge `[V]`

Verified against the code (`system_view_click` 0x21E50, `system_view_draw_fleet_window` 0x221E0,
`system_view_rebuild_fleet_grid` 0x212E0, `fleet_hold` 0x2C090, `fleet_meet` 0x2C6A0,
`fleet_transfer_ships` 0x2C880, `fleet_split_by_selection` 0x21850) and against the tutorial text
from the EXE (see `docs/subsystems/gameplay-world.md`: "the number below/right of "C" is the ship
count… the active fleet is yellow… Split a fleet… Merge: the reverse").

### 14.1 Selection state

| variable | meaning |
|---|---|
| `DAT_000e2440` | id of the **active** fleet, `−1` — none |
| `DAT_000e2434` | the fleet under the cursor/click (id), `−1` — none |
| `DAT_000e281c._2_1_` | mode: `0` — no active fleet, `2` — an own fleet is active, `4` — a **foreign** fleet is selected (view only) |
| `0xE1CD0[30]` | the 6×5 fleet window grid: pointers to ships |
| `0xE2484[30]` | the "yellow rectangles" — cell selection |
| `0xE2466[30]` | the hit mask of the selection marquee |

### 14.2 What a click does

| where | with an **own** fleet active | with a foreign fleet active / none |
|---|---|---|
| a planet (radar or the upper part) | if the fleet is already at that planet and it is marked `0x100` — `fleet_set_planet` (a repeated `fleet_arrive`: orbit, collection, dialogue); otherwise `fleet_set_destination` — flight | nothing (only class 0 can be moved — the check `fleet_get_side(...) == 0`) |
| a fleet in the radar | **rendezvous**: with ships selected — `fleet_split_by_selection`, then `fleet_hold(active, clicked)` → flight to that fleet | the fleet becomes active for **viewing** (`DAT_000e2440 = clicked`, mode 4), the window is rebuilt |
| a cell of the fleet window | a click toggles the cell selection; a drag selects a rectangle (`system_view_marquee`) | the same (viewing a foreign fleet) |
| **right-button press** outside the fleet window | `fleet_grid_clear('\x01')` — clears the selection **and** the active fleet (mode 0) | the same |
| a right-button press inside the fleet window | `fleet_grid_clear_selection()` — clears the cell selection only | the same |
| **left-button release** | inside the window — toggle a cell / apply the marquee; outside the window — **nothing** | the same |

The radar marker of a fleet always draws the **ship count** (`fleet+0x2B` → `FUN_00015b40`), so a
red marker shows how many ships a foreign fleet has, and the fleet window shows which ones (sprites
by type/race; the number labels are drawn only for an own fleet).

Deactivation happens on a **right-button press** (`0xE2819`) outside the fleet window:
`if ((y < 0xEF) || (x < 0xF0) || (0x255 < x)) fleet_grid_clear('\x01')` → mode 0, active fleet
`−1`; inside the window the same button only clears the cell selection
(`fleet_grid_clear_selection`). This is exactly the tutorial text: "Right click in the System Radar
to de-activate a fleet".

The mouse flags (`system_view_mouse_state` 0x219E0; `mouse_get_state` returns the code **0 none /
1 left / 2 right**):

| global | meaning |
|---|---|
| `0xE281C` bit 0 | left button pressed (code 1) |
| `0xE2818` | **left button released** (the previous code was 1) |
| `0xE2819` | **right button pressed** (code 2) |
| `0xE281B` | right button released (the previous code was 2) |

So **releasing the left button does not drop the focus** — that was a bug in the first version of
the prototype (the focus was lost right after clicking a fleet).

### 14.3 The fleet window: the 6×5 grid

- it is filled by `system_view_rebuild_fleet_grid`: first `fleet_build_race_columns` builds
  **groups by (ship race, upgrade flag)** and sorts them by ship count, then
  `fleet_grid_find_slot`/`fleet_grid_find_row` looks for a row where the whole group fits; the
  ships of a group are placed consecutively, 5 per row;
- each cell is one ship; the sprite `0xE24A4 + type·0x1E` is drawn at the point from the tables
  `0xB30BE` (X: 240, 300, 360, 420, 480; odd rows 270…510) and `0xB30FA` (Y: 240…440, stride 40);
  for type `0x15` the sprite is shifted +0x14 down;
- the label `"%d%s"` — the ship's **current crew** (field `+1`) plus `" U"` with flag `+3` (an
  upgraded hull), colour **0xE**, font 2, coordinates from tables `0xB31D4`/`0xB31D6` (`+1` is the
  crew, filled by `fleet_add_ship(…, -1)` with the full capacity `FUN_000297d0(type, +3)`; the
  tutorial's "the number = the quantity" refers to the radar marker);
- selected cells are outlined with a rectangle (`fill_rect` mode 4) of the sizes `0xB31D0…0xB31D6`;
- a ship record is 4 bytes: `+0` race/type, `+1` current crew, `+2` upgrade progress (0/100),
  `+3` upgrade flag; in the save there is an additional `u32` fleet number in front of them.

### 14.4 Splitting a fleet

Order: select ships in the window (yellow rectangles) → click a **planet**.

`fleet_split_by_selection(active)`:
1. `fleet_duplicate(active)` — a second fleet is created (the same class/race fleet);
2. the normal case — the **selected** ships are moved into the new fleet (`fleet_move_ship`) and
   the id of the new fleet is returned; it flies to the planet (`fleet_set_destination`);
3. a special case: if the active fleet is the **command fleet (id 0)** and a ship of **type 3** is
   among the selected ones, then the **unselected** ships are moved instead — the selected ones
   (together with type 3) stay in the command fleet;
4. a selection counts as "partial" only if there are both selected and unselected ships
   (`fleet_grid_partial_selection`); with everything selected there is nothing to split.

### 14.5 Merging fleets

Order: select ships (or select nothing — then the whole fleet merges) → click the **fleet** to join.

1. with a partial selection, `fleet_split_by_selection` runs first — a new fleet is created out of
   the selected ships;
2. `fleet_hold(fleet, target fleet)` — flag 0x40, the target is the fleet id; the fleet flies to it;
3. on closing in (threshold 8 units of 16.16) — `fleet_meet`:
   - **classes are equal** (`cVar1 == cVar2`) → `fleet_transfer_ships(...)`: ships move from the
     second fleet into the first (into the **command** fleet when it takes part) **one at a time**
     until the receiver reaches **25** (`0x19`); an emptied fleet is deleted with `fleet_destroy`;
   - classes differ → a dialogue (`encounter_start_dialog`) or an auto-battle
     (`battle_autoresolve`, when `DAT_000b4880` is set and the sides are 0 against 2);
4. if the receiver is already full (25) — the remaining ships stay with the source and the fleet is
   not destroyed.

### 14.6 Limits and consequences

- **a fleet is ≤ 25 ships** (the merge ceiling); the window has 30 cells (6×5), so 25 always fit;
- only class-0 fleets can be moved; a foreign fleet can be selected and examined but not moved;
- a "merge" is always a **flight + rendezvous**, not an instant action: the fleet flies between the
  click and the union;
- a rendezvous with a fleet of the same class starts no dialogue — only the ship transfer;
- `orbit_enter_planet` is called on a rendezvous only for fleet 0 (the command fleet).

### 14.7 Port checklist

1. state: the active fleet, the mode (none/own/foreign), the 30-cell selection, the marquee mask;
2. the fleet window: a 6×5 grid with groups by (race, upgrade), the type sprites, the labels, the
   selection outline, the marquee frame;
3. clicks: a planet (flight / re-entry), a fleet (rendezvous / view), a cell (toggle), a drag
   (marquee), a right click (drop the active fleet);
4. flight and rendezvous: `fleet_hold` → closing in → `fleet_meet` → dialogue or battle;
5. split/merge: `fleet_split_by_selection` + `fleet_transfer_ships` with the ceiling of 25;
6. acceptance: verify the fleet window against the reference (483 px differed — exactly the ships
   and the labels of the first cell) and check the scenarios "split → flew away", "merged → one
   fleet ≤ 25".

### 14.8 Implemented `[V]`

Everything described above is done in `Tools\game_sim` and verified against the reference:

- **the fleet window** — a 6×5 grid from the tables `0xB30BE`/`0xB30FA`, groups (race, upgrade) by
  decreasing count, icons from table `0xB38B4` (`STAR400#2..#28`, **transparency — index 255**),
  the labels `"%d"` + `" U"` in colour 0xE, font 2, at `(x + x2 − width, y + y2 − 5)`, selected
  cells outlined by the type's rectangle (`0xB31D0`), the drag frame by the mask;
- **fleet activation** — modes 0/2/4, the yellow colour of a selected class-0 fleet, a click on a
  foreign fleet only shows its ships (the labels are drawn only for an own one — that is what the
  code does);
- **orders** — a click on a planet (flight / re-entry), a click on a fleet (flight to a rendezvous,
  `fleet_hold`), a release outside the window — drop the active fleet (`fleet_grid_clear('\x01')`);
- **split** — `fleet_split_by_selection`: duplicate + transfer of the selected ships; the special
  case of the command fleet and a type-3 ship — the unselected ones are transferred;
- **merge** — `fleet_meet` → `fleet_transfer_ships` (one at a time, up to **25**), an emptied fleet
  is deleted.

`--selftest` checks: split "fleet 2 had 6, 2 were selected → a new fleet with 2 ships"; merge "fleet
0 (1) + fleet 71 (3) → fleet 0 = 4 ships, fleet 71 disbanded"; "foreign fleet: an order to a planet
→ refused (flag 0x40 is not set)".

**Comparison with the reference `[V]`:** the fleet window — **1.0000 (ΔRGB 0.00, 0 pixels)**, the
radar — **1.0000**, the whole system screen — **0.9997 / ΔRGB 0.07**. The remainder: 72 px — the
mouse cursor in the reference, 16 px — the clock (the advances of our font 2 differ by 1 px on two
glyphs).

### 14.9 Details that matter for the port `[V]`

- **font 2** (`STAR002.FNT`, 8×6, no width table): the X advance is **4 px** per character (the
  right half of the glyph box is empty); verified on the clock text (13 characters = 51 px) and on
  the "40" label in the fleet window;
- **`fill_rect` modes**: `2` — a solid fill, `1` — **the frame only** (`widget6_draw_one`: black
  fill + frame in colour 7 — that is what the clock panel looks like: the outer rectangle
  **(0,469)–(75,479)**, frame 7, the text at `((x1+x2)−width)/2+2`, `y1+3`);
- **ship icon transparency** — index **255**; when copying through PIL the mask has to be built
  from the indices (the icons have no palette, and `convert("1")` yields an empty mask);
- the stencils for the label/outline come from `0xB31D0 + type·8` (x1,y1,x2,y2) — for the colony
  ship (type 3) it is `(2,10,57,30)`.

## 15. Acceptance metric

The screen is accepted by comparing palette indices against a reference frame captured from the
game (see the note at the top of this document — the reference captures themselves are not part of
the repository; `Tools\sc3_formats\screen_ref.py` does the comparison without running the game):

| what | indices | ΔRGB | palette | remainder |
|---|---:|---:|---:|---|
| the whole System screen | **0.9997** | 0.07 | 256/256 | 72 px — the mouse cursor in the reference, 16 px — the clock (glyph advances) |
| the fleet window (region) | **1.0000** | 0.00 | — | 0 pixels |
| the radar (region, without the clock panel) | **1.0000** | 0.00 | — | 0 pixels |
| the fleet markers separately | **1.0000** | — | — | — |

An earlier measurement, taken before the fleet window and the radar were finished, gave 0.9964
overall (ΔRGB 0.54) with the regions at top 0.9985, radar 0.9941, fleet window 0.9940, right strip
0.9982. The behaviour side of acceptance (`--selftest`) checks: flight "planet −1 / flags 0x00" →
"planet 461 / flags 0x80 → orbit 461 → dialogue race 10", split, merge to the ceiling of 25, and
the refusal of an order for a foreign fleet.
