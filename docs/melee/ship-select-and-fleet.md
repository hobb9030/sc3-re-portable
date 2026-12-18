# Melee Ship Selection and Fleet Setup

This document covers the two HyperMelee screens that precede a battle and the way the class list scrolls
between them. First the **ship-select screen** `melee_ship_select_screen` 0x3BDA0: its place in the flow,
its frame draw order, the 25-slot diamond of fleet cells (`DAT_000c1904`), the class icon table `0xC16A4`,
the crew counter drawn in font 2, the blinking silhouette highlight and the mouse/keyboard input including
`fleet_slot_find_nearest` 0x3A000. Then the **fleet-setup screen** `melee_fleet_setup_screen` 0x3A280: the
panel `STAR000#4` with its four button rectangles, the catalogue of classes drawn as 7 rows of 35 px, the
two 2500-point score bars and the +/− ship behaviour with its throttle. Finally the **smooth catalogue
scroll**: `fleet_catalogue_scroll` 0x39510 shifts the list by whole pixels, keeping the fractional offset
in the accumulator `DAT_000E5FE0`, at 2 px per 80 ms step, and swaps the highlighted scroll arrows `#9`/`#10`
for the idle `#7`/`#8`.

Every metric below comes from `SC3_analysis\decomp\sc3_decompiled.c` and the game data blob
`SC3_analysis\data\obj2_full.bin` (base `0xA0000`). Neither the game data, the unpacked `sc3_data\STAR*.PIC`
artwork nor the reference screenshots (`Pics\Screens\*.png`) are published in this repository — the reader
regenerates them locally from their own game copy with the tools under `Tools\`. Decompiler line ranges, for
orientation: ship-select screen 37769–38422, `fleet_draw_ship_slot`/`fleet_ship_slot_grab` 35794–36108,
`fleet_slots_redraw_all` 35897–35921, `fleet_slot_find_nearest` 36612–36686, `melee_blit_sprite_scaled`
41659–41814; fleet-setup screen 36742–37764, `melee_fleet_screen_redraw` 36691–36737,
`fleet_catalogue_draw_rows` 36142–36192, `fleet_catalogue_update_row_labels` 36340–36369,
`fleet_roster_add_ship` 36113–36137, `fleet_draw_scores` 35926–35982, `fleet_ship_slot_grab` 35987–36108,
`fleet_catalogue_scroll` 36197–36335.

Evidence markers: `[V]` — verified against the EXE/data, `[G]` — estimate or prototype simplification,
`[U]` — unknown.

## Ship select: place in the flow (V)

```c
undefined4 melee_ship_select_screen(short *slot, short *done, ushort side);
```

* `side` (`param_3`) — **whose fleet is shown**; it is written into `DAT_000c169e` (0 — player 0, 1 —
  player 1). The screen always draws the fleet of **the side that is choosing**, never both.
* `*slot` (`param_1`) — on entry, the "already selected cell" or a special value; on exit, the **cell
  number** (`0…24`) or `-1`;
* `*done` (`param_2`) — 1 when the choice is made (the screen is closed), 0 — "not yet".

Two callers:

| caller | what it does |
|---|---|
| `melee_launch_next_ship` 0x44F50 | the normal path: `*slot = -1`, the screen returns a cell; the class is taken from it (`DAT_000c162c[side][slot]`), the cell is marked as selected (`DAT_000c1284[side]`), then `melee_spawn_ship` 0x45380 |
| `game_frame_update` 0x2EAA0 (line 29481) | leaving a battle for the selection screen when the battle ended but the fleet still has ships |

Special `*slot` values on entry (V):

| value | branch |
|---|---|
| `< 0` (usually `-1`) | **interactive selection** — cursor, arrows, clicks; `melee_play_battle_music()` 0x30060 starts the battle track |
| `0…24` | the cell is already selected (network/scripted path): `fleet_ship_slot_grab` highlights it and closes the screen |
| `0x1E` (30) | "button" — the banner `STAR000#0x30` is drawn at (0xBF,0x90) plus `0x2E`/`0x2F` at (0xAC,0x99), and the screen waits for input for up to 10 s [U] |
| `0x19` (25) | remote player: the banner `melee_message_banner(1,"Remote selecting ship")` plus `net_recv_msg()` |

Exiting through the button yields `*slot = -1` (`if ((short)local_20 == ui_button_count) *local_60 = -1;`) —
that is, "no ship selected, the battle is not started".

## Ship select: frame draw order (V)

| # | what | coordinates/parameters |
|---|---|---|
| 1 | `clear_screen(0)` | black background |
| 2 | `melee_draw_starfield(0x19)` 0x47970 (with `melee_starfield_init` 0x478D0 as needed, seed 2) | 60 stars in 3 layers (`STAR001#8` 5×5/0x1C8, `#5` 3×3/0xE4, `#2` 1×1/0x72) around (0x140,0xFE), `Z = 10000` |
| 3 | `get_cached_picture(5,1)` = `STAR000#5` | a 42×480 panel at **(598,0)**; its palette (768 bytes) is the palette of the screen |
| 4 | the button (`ui_button_bar`, record 0x1D bytes): x **0x259**, y **0x1B9**, w/h **0x24** | text colour **0x4D**, caption "Exit" (or "Configure Hardware" when `interface_is_running()`); `draw_picture_id(0x2D)` at **(0x25A,0x1BA)** |
| 5 | "Opponent" (font 2, shadow 0xD5, text 0x1E) | `x = (0x29 − w)/2 + 599`, `y = 0xDD − 12 = 209` |
| 6 | the opponent frame `STAR000#0x31` 36×36 + the class badge 34×34 | (0x259,0xDE) and (0x25A,0xDF) |
| 7 | `fleet_slots_redraw_all` 0x38CE0 | the 25 fleet cells |
| 8 | `load_font(2)`, `set_cursor_arrow()` | — |

Items 5–6 are drawn only when the **opponent already has a live ship on the field**: `melee_get_player_ships`
0x468A0 finds objects with the flag `+0x1C & 4` (ships) and splits them by bit 1 (side), after which it
checks `*(char *)(ship_record + 0x2D) != 0` (the class energy — not zero).

## Ship select: fleet slots, state and layout (V)

Fleet state (`melee_fleet.py`):

| address | what |
|---|---|
| `DAT_000c162c` | **25 slots** of `u16` (`0x32` bytes per player) — the ship class, `0xFFFF` = empty |
| `DAT_000c1288` | `0x38` bytes per player: `+0` the count, then **27 per-class counters** |
| `DAT_000c128A` | the same counters (offset `+2` inside `0xC1288`) — they are what adding/removing edits |
| `DAT_000c1284` | the selected cell (`0xFFFF` = none) |
| `DAT_000c1694` | the player's score (2500) |
| `DAT_000e5e50` | the crew queue: 4 bytes per ship, `+1` the crew, `+3` the " U" flag |
| `DAT_000c1904`/`0xC1906` | **the centre coordinates of the 25 cells** (one `short` per axis) |

The slot list is **compact**, so cell `i` is the `i`-th ship of the fleet. The screen can also **rebuild** the
slot table from the counters (lines 37903–37931): the sum of the 27 counters is compared with
`DAT_000c1288[side*0x1c]`, and on a mismatch the slots are filled sequentially by class.

**The layout is a diamond (V, `DAT_000c1904`, 50 `short`):**

```
X = 60 + 48·k (k = 0…10)        11 columns: 60,108,156,204,252,300,348,396,444,492,540
Y = 80 + 80·m (m = 0…4)          5 rows:    80,160,240,320,400
```

The cell number is not the row order but the **fill order, from the centre outwards** (cell 0 is the centre
(300,240) and the first ship of the fleet; then ring by ring):

| cell | (x,y) | | cell | (x,y) | | cell | (x,y) |
|---|---|---|---|---|---|---|---|
| 0 | (300,240) | | 9 | (444,320) | | 18 | (108,240) |
| 1 | (348,320) | | 10 | (156,320) | | 19 | (492,400) |
| 2 | (252,320) | | 11 | (444,160) | | 20 | (108,400) |
| 3 | (348,160) | | 12 | (156,160) | | 21 | (492,80) |
| 4 | (252,160) | | 13 | (396,400) | | 22 | (108,80) |
| 5 | (396,240) | | 14 | (204,400) | | 23 | (60,320) |
| 6 | (204,240) | | 15 | (396,80) | | 24 | (540,320) |
| 7 | (300,400) | | 16 | (204,80) | | | |
| 8 | (300,80) | | 17 | (492,240) | | | |

The corners of the field are cells 23/24 at (60,320)/(540,320): the icons never reach under the panel
(x ≥ 598).

## Ship select: the class icon table `0xC16A4` (V)

A class takes its pictures from the **icon table** `0xC16A4`, record size **0x16** bytes:

```
+0x00  u32  picture-id of the BIG ship icon (fleet cell)        STAR0NN#0
+0x04  u32  the 34×34 badge (opponent frame, lists)             STAR000#0x32…0x4C
+0x08  u32  the 20×20 sprite (battle HUD, melee_draw_hud_ships)  STAR000#0x4D…0x86
+0x0C  u32  the 24×20 icon (battle HUD)                          STAR000#0x6B…0x86
+0x12  u8   availability (1/0; 0 for the variants 25/26)         melee_fleet.AVAIL
+0x14  u16  cost in points                                       melee_fleet.COST
```

`+0x12`/`+0x14` are exactly the fields `melee_fleet.py` already used (`0xC16B6 + cls·0x16`,
`0xC16B8 + cls·0x16`) — the icon table and the cost table are **one and the same record**.

**Drawing** (`fleet_draw_ship_slot` 0x38B40):

```c
puVar5 = get_cached_picture(*(u32 *)(&DAT_000c16A4 + cls*0x16), 1);
melee_blit_sprite_scaled(colour, (int *)(puVar5 + 6), slot_x, slot_y, 0x32, 100);
```

`melee_blit_sprite_scaled` 0x410A0:

```
uVar7  = (0x32 << 8) / 100 = 128            scale 0.5
uVar6  = (100 << 8) / 0x32 = 2              source step
x0 = slot_x + ((128·(hdr_x − 0x140)) >> 8)
y0 = slot_y + ((128·(hdr_y − 0x0F0)) >> 8)
columns = ((128·(w − 1)) >> 8) + 1,  rows = ((128·(h − 1)) >> 8) + 1
destination pixel (i,j) ← source (2i, 2j);  0xFF is transparent
```

For static records `hdr = (0x140 − w/2, 0xF0 − h/2)` (the same trick as for sprite frames, see
`docs/melee/scene.md`), so **the icon is centred in the cell**: `x0 = slot_x − w/4`, `y0 = slot_y − h/4`,
with a size of `w/2 × h/2`.

> **The `+1` shift.** The column/row count is one greater than the "naive" `128·(w−1)>>8`: in the
> reference frame the Colony icon (56×151) has pixels in column `x=313` as well (twenty pixels over
> `y 249…267`), and that column is `x0+27`. Without the `+1` the comparison produced 19 extra mismatches.

**On-screen sizes** (all 27 classes, 50 % of the picture):

| class | picture | on screen | class | picture | on screen |
|---|---|---|---|---|---|
| 0 Arilou | `STAR014#0` 44×45 | 22×23 | 14 Orz | `STAR008#0` 87×92 | 44×46 |
| 1 Chmmr | `STAR002#0` 110×115 | 55×58 | 15 Owa | `STAR022#0` 67×118 | 34×59 |
| 2 Clairconctlar | `STAR015#0` 68×132 | 34×66 | 16 Pkunk | `STAR012#0` 76×66 | 38×33 |
| 3 Colony | `STAR016#0` 56×151 | 28×76 | 17 Ploxis | `STAR024#0` 38×92 | 19×46 |
| 4 Daktaklakpak | `STAR017#0` 66×102 | 33×51 | 18 Spathi | `STAR009#0` 93×88 | 47×44 |
| 5 Doog | `STAR018#0` 63×138 | 32×69 | 19 Syreen | `STAR013#0` 69×84 | 35×42 |
| 6 Exquivan | `STAR019#0` 93×126 | 47×63 | 20 Ur-Quan Kzer-Za | `STAR005#0` 92×133 | 46×67 |
| 7 Harika/Yorn | `STAR020#0` 32×116 | 16×58 | 21 Utwig | `STAR011#0` 70×77 | 35×39 |
| 8 Herald | `STAR029#0` 66×131 | 33×66 | 22 Vux | `STAR006#0` 74×79 | 37×40 |
| 9 Human | `STAR003#0` 56×129 | 28×65 | 23 Vyro-Ingo | `STAR026#0` 78×110 | 39×55 |
| 10 Kohr-Ah | `STAR010#0` 66×137 | 33×69 | 24 Xchagger | `STAR027#0` 54×77 | 27×39 |
| 11 K'tang | `STAR028#0` 57×162 | 29×81 | 25 variant | `STAR004#82` 80×92 | 40×46 |
| 12 LK | `STAR021#0` 42×90 | 21×45 | 26 variant | `STAR025#0` 56×153 | 28×77 |
| 13 Mycon | `STAR004#0` 80×92 | 40×46 | | | |

The icon files are **the same `STAR0NN`** as the battle sprite sets (see `docs/melee/scene.md`), but record
`#0` is used rather than the direction frames; the palette is the palette of the scene (`STAR000#5` on this
screen).

**A second picture (V).** For the Orz (`cls 14`, picture-id `0x80000`) `0x80088` = `STAR008#136`
(29×43 → 15×22) is drawn on top at the same point — the check is `if (picture_id == 0x80000)`.

## Ship select: crew counter (V)

```c
sprintf(text, "%2d%s", *(char *)(crew_record + 1), (byte + 3) ? " U" : "");
draw_text_shadowed(pic_colour ? 0x0F : 0, x, slot_y + 0x1D, text);
```

* font **2** (`STAR002.FNT`, 8×6, advance **4** px), so `%2d` is two glyphs and `" U"` two more;
* `x = slot_x + w/4 + 1` (the width of the **picture**, not of the icon), `y = slot_y + 0x1D = +29`;
* the colour is **0x0F**, the shadow is `+1/+1` in **black** (`draw_text_shadowed` 0x688D0); in the
  "silhouette" mode (colour 0) the text is black too, i.e. invisible;
* the `+3` flag of the crew record (`DAT_000e5e50`) appends the suffix **" U"** — [U]: the flag is set by
  `melee_spawn_ship`, and its exact meaning (uniqueness, upgrade) has not been decoded.

## Ship select: highlight and blinking (V)

`fleet_draw_ship_slot(param_1 = draw_begin, param_2 = colour, param_3 = class, param_4 = cell)`, where
`colour` is the blit mode:

| colour | what is drawn |
|---|---|
| **0xFFFF** (a negative `short`) | a normal copy of the icon pixels |
| **0x00…0x7F** (positive) | a **silhouette**: every opaque pixel is painted in `colour & 0xFF` |

Only the first mode is visible in a static frame (`fleet_slots_redraw_all` passes `0xFFFF`). The selected
cell blinks (0x3BDA0, lines 38300–38326):

```
while a highlight exists and the cursor is on it:
    phase duration = 100 ms if the silhouette is showing now, otherwise 25 ms
    on expiry — fleet_draw_ship_slot(1, local_30 ? 0xFFFF : 0x12, class, cell),
    and the phase flips
```

That is, **the silhouette in colour 0x12 stays for 100 ms, the normal picture for 25 ms**. There is also
`fleet_slot_flash` 0x38C70 — a "flash" on selection: levels **15, 17, 19, …, 29, 0** with a 5 ms pause
(`melee_launch_next_ship`/`fleet_ship_slot_grab` call it before returning).

## Ship select: input (V)

**Mouse.** `fleet_ship_slot_grab(x, y, slot = -1, del = 0, second = 0)` 0x38E80:

1. find the **nearest occupied** slot to the point (plain Euclidean distance, no filters);
2. test the **icon** rectangle: `0 ≤ x − (cx − w/4) ≤ w/2` (the same on Y);
3. on a hit — the slot flash, `play_sfx(0xF1F)`, the screen closes with that cell;
4. `del != 0` — remove a ship from the fleet, compacting the slots and refunding the points
   (`DAT_000c1694 −= cost`); this is the path of the fleet-setup screen, not of selection.

**Keyboard.** DOS extended key codes (V — from the branch logic and `docs/subsystems/audio-sfx.md`):

| code | key | role here |
|---|---|---|
| `0x147` | Home | move "up-left" |
| `0x148` | ↑ | up |
| `0x149` | PgUp | "up-right" |
| `0x14B` | ← | left |
| `0x14D` | → | right |
| `0x14F` | End | "down-left" |
| `0x150` | ↓ | down |
| `0x151` | PgDn | "down-right" |
| `0x1B` | Enter | **the Exit button** (`local_20 = ui_button_count`) |
| `0x1FF` | — | `save_screenshot_pcx()` |

Finding the next cell — `fleet_slot_find_nearest(exclude, x, y, dx, dy)` 0x3A000:

```
for every occupied slot except `exclude`:
    if dx != 0: the slot must be strictly left of (dx < 0) or right of (dx > 0) the target,
                otherwise skip;  wx = |x − cx| · 2
    else wx = |x − cx|
    the same for dy with wy
    d = wx² + wy²  →  minimum
```

So the direction filter is **strict**, and the filtered axis counts with **double weight**. The screen's
branches:

* **←/→** (`0x14B`/`0x14D`) — `find_nearest(cursor, slot_x, y, dx, 0)`; if nothing is found the highlight is
  **cleared** (`local_2c = -1`);
* **↑/↓** (`0x148`/`0x150`) — first `y + 0x28` (down) / `y − 0x28` (up), then a **wrap**: a probe at
  `y = 0x1DF` (for ↑) or `y = 0` (for ↓) — i.e. "across the edge";
* **diagonals** — a probe with an offset of `x ± 0x90`, `y ∓ 400` (the signs are swapped in the
  decompilation — [U]);
* when there is no highlight at all, the first arrow puts it on the **nearest occupied** cell.

**The button.** There is one: `ui_button_bar` 36×36 at (601,441), captioned "Exit" (normal launch) or
"Configure Hardware" (`interface_is_running()`), text 0x4D; a click/Enter on it closes the screen and returns
`-1`.

## Ship select: comparison with the reference frame (V)

The reference frame `PreBattle_screen_choose_ship_to_battle.png` was captured **before** the selection
screen, when the player's fleet is already "laid out": only **one** cell is visible in it.

| before | after |
|---|---|
| indices **0.9963**, ΔRGB 0.39 | **0.9998**, ΔRGB **0.06** (palette 254/256) |
| remaining: 72 px of cursor + "unknown object 28×76" + "8×5 fragment" | remaining: **only the 72 px mouse cursor** (349..358, 36..49) |

How the object was identified: by iterating over **all 27 classes** — each icon was drawn into cell 0 and
compared against the reference frame pixel by pixel. **Colony** (`cls 3`) won: **1045 of 1045** pixels
matched (the runner-up matched 5 of 343). The "8×5 fragment" is the crew counter "40" (21 px, font 2,
colour 0x0F) at (315,269), also **1:1**.

The remainder is the mouse cursor: it appears in other reference frames too (menu 0.9998, icom 0.9996) — it
is a state of the game session, not part of the screen.

## Ship select: prototype implementation

**New module `Tools\game_sim\fleet_slots.py`** (`--selftest` **26/26**, `--verify` — cross-checks all four
icon tables and the layout against `obj2_full.bin`):

```
SLOT_POS (25 centres)  ICON_PID / ICON34_PID / SPRITE20_PID / ICON24_PID (27 classes)
icon_pid, icon2_pid, icon_size, icon_rect
blit(scr, pid, cx, cy, mode)        melee_blit_sprite_scaled: 50 %, 2:1 sampling
draw_icon / draw_slot / redraw_all   fleet_draw_ship_slot / fleet_slots_redraw_all
slot_classes(fleet) / crews(fleet)   slots from melee_fleet.Fleet
find_nearest / slot_at / step        fleet_slot_find_nearest / fleet_ship_slot_grab / arrows
```

**`Tools\game_sim\prebattle.py`** — `render(..., fleet, opponent_cls, selected, flash)`, `draw_fleet`,
`draw_opponent_ship` (frame + 34×34 badge), `reference_fleet()` (the reference state: a single Colony), the
`EXIT_RECT` button constant.

**`Tools\game_sim\melee_fleet.py`** — `Fleet.selected` (`DAT_000c1284`), `select(idx)`, `selected_ship()`;
`next_ship()` takes the **selected cell**, like `melee_launch_next_ship` (`--selftest` 18 → **22/22**).

**`Tools\game_sim\app.py`** — the screen became interactive:

* the fleet of the choosing side (`prebattle_fleet`, `ship_select_side` = `DAT_000c169e`);
* arrows/Home/PgUp/End/PgDn move the highlight (`ship_select_step` → `fleet_slots.step`), a click on an icon
  selects (`fleet_slot_find_nearest` + rectangle), a click on the button (601,441) and Esc exit;
* the highlight blinks as a 0x12 silhouette at the game's rate (`advance`: 100 ms / 25 ms);
* the selected ship goes into the battle: `Fleet.select` → `Battle._make_ship` → `SD.def_ship(cls)`
  (previously the first ship of the fleet was always taken);
* `--selftest` 67 → **68** (a new block: layout, 1:1 icons, arrows, blinking, silhouette, click → a battle
  with exactly that class, Esc).

**Simplifications [G].**

* Enter/Space **confirm** the highlighted cell (in the game Enter is the Exit button); in a static frame
  (`--shot`/`--selftest`) there is no highlight, so Enter takes the first ship — that keeps the earlier
  "prebattle → battle" scenarios valid;
* selection for side 1 (the second player) is not shown in the prototype — the opponent's fleet is generated
  by `melee_fleet.generate` (like the AI in `battle_autoresolve`);
* "Opponent" appears only when the opponent already has a ship on the field (in the GUI battle scenario that
  is the second fleet);
* the " U" suffix and the `fleet_slot_flash` flash (levels 15…29) are not reproduced.

**Open questions [U].**

* **tooltips**: `ui_tooltip_set_hover()` is called when hovering a cell and the button, but the text is never
  set anywhere in that function — most likely the screen has no tooltips at all;
* **" U"** on the crew — the flag is set by ships with "uniqueness"/an upgrade; its meaning is unknown;
* **`0x1E`/`0x19`** — the network branches (banners `STAR000#0x30`/`0x2E`/`0x2F`, "Remote selecting ship",
  `net_recv_msg`) are not implemented in the prototype;
* the signs of the offsets in the diagonal branch (see above).

## Fleet setup: the frame (V, `melee_fleet_screen_redraw` 0x3A180)

| # | what | coordinates |
|---|---|---|
| 1 | `clear_screen(0)` + `melee_draw_starfield(0x19)` | 60 stars, seed 2 |
| 2 | `draw_picture_id(4)` = **STAR000#4** (42×480) | (598,0); **the picture itself** already contains the catalogue frame, the two score bars and the four button rectangles |
| 3 | `draw_picture_id(7)` = **STAR000#7** (36×18) and `(8)` = **STAR000#8** (36×18) | (601,3) and (601,265) — the scroll arrows; drawn when more than 7 classes are available (here **25**) |
| 4 | `ui_widget_draw` for the buttons `count−6+1 … count` | x 601, 36×36 |
| 5 | on the disabled button (`count−2`, "Load a fleet") — `draw_picture_id(0x2C)` = **STAR000#44** (34×34) | (602, 366) |
| 6 | `fleet_slots_redraw_all()` 0x38CE0 — **the same 25 fleet cells** | diamond `x = 60+48·k`, `y = 80+80·m` |
| 7 | `fleet_catalogue_draw_rows(DAT_000c16A0[side])` 0x393A0 | the 7 catalogue rows |
| 8 | `fleet_draw_scores()` 0x38D30 | the two scores |

The panel `STAR000#4` is not an empty background: the region borders and the four buttons are painted into it
(index **1** for Save/Load/Reset, **8** for Done), which is why the "buttons" look like rectangles of the
panel — they have no pictures of their own.

> **About reference-frame comparison.** There is **no screenshot** of this screen in `Pics\Screens` — unlike
> the ship selection (0x3BDA0, matched to 0.9998). Everything below therefore comes from code and data; the
> "pixel" part is verified only by the fact that our pictures and coordinates are taken from the EXE
> (`--selftest` of `fleet_setup.py` — 23 checks, including "panel 1:1" and "row badge 1:1").

## Fleet setup: the catalogue of classes (V)

`fleet_catalogue_draw_rows` 0x393A0 + `fleet_catalogue_update_row_labels` 0x399B0:

* the clip is `set_clip_rect(0x259, 0x15, 0x27C, 0x109)` = **(601,21)-(636,265)**;
* **7 rows** with a step of **0x23 = 35**:
  * the frame `STAR000#0x31` (36×36) at **(601, 20 + 35·i)**;
  * the class badge **34×34** from the table `0xC16A8` (that is `fleet_slots.ICON34_PID`) at
    **(602, 21 + 35·i)**;
  * the price `"%4d"` from `0xC16B8` (i.e. `melee_fleet.COST`), right-aligned at **x = 636**,
    `y = 35·(i+1) + 8`; the text colour is **0x0F**, font 2;
* only the **available** classes are shown (`0xC16B6 != 0`) — 25 of 27 — cycling with `% 0x19`; the count of
  available classes is in `DAT_000c169C`, the top index of the catalogue in `DAT_000c16A0[side]` (per side!);
* the race name (`&PTR_DAT_000c1218[cls] + 2`) is written into the **tooltip** of the row (field `+0x19` of
  the widget table, read by `ui_tooltip_draw` 0x2FD80) and not into the row itself — which is why it is not
  visible on screen;
* the row highlight under the cursor is `replace_color_rect(x, y, 36, 35, 0, 0x0C)`, i.e. **the row's black
  pixels are recoloured to 0x0C**;
* scrolling — `fleet_catalogue_scroll` 0x39510 (a shift by `param_1` rows, accumulator `DAT_000e5fe0`
  modulo 0x23, `scroll_rect`), triggered from `melee_fleet_list_navigate` 0x39A50 when hovering the
  catalogue (see the scrolling section below).

## Fleet setup: the score (V, `fleet_draw_scores` 0x38D30)

| field | what |
|---|---|
| `DAT_000c1694[side]` | **spent** by one's own fleet (the sum of prices) |
| `DAT_000c1696[side]` | the same for the opponent |
| `DAT_000c1698[side]` | the **limit 2500** (`0x09C4` in the image) |

```
own score:    fill_rect(2, 0x25A, 0x11D, 0x27B, 0x123) in colour 0x24 — only if the side is 0;
              "%4d" in colour 0x0C, right-aligned at x = 0x27C, y = 0x11E (286)
other score:  fill_rect(2, 0x25A, 0x12D, 0x27B, 0x133) in colour 0x24 — only if the side is 1;
              "%4d" in colour 0x0A, y = 0x12E (302)
```

So the backing rectangle (0x24) and the text colour show **whose turn it is**; the bars are (602..635,
285..291) and (602..635, 301..307).

## Fleet setup: buttons and tooltips (V)

The column is x = **0x259 = 601**, the buttons are **36×36**. There are no captions on the buttons: the strings
"Done", "Reset fleet", "Load a fleet", "Save a fleet" are written into the **tooltip** (`+0x19`), not into the
label field (`+0x15`, which `ui_widget_draw_label` draws). That is why only the four panel rectangles are
visible on screen and the action appears as a tooltip on hover.

| y | index from `ui_button_count` | action in code | tooltip |
|---|---|---|---|
| 327 | `−3` | `save_fleet_dialog()` 0x3CEE0 | "Save a fleet" |
| 365 | `−2` | `load_fleet_dialog()` 0x3CFE0 (greys out when the `FLEET` catalogue is empty) | "Load a fleet" |
| 403 | `−1` | reset: the 25 slots to `0xFFFF`, the 27 class counters, the points and the count → `melee_fleet_screen_redraw` | "Reset fleet" |
| 441 | `0` (Done) | `DAT_000c1690[side] = 1`, `ui_button_count −= 5`, `melee_starfield_free()`, exit | "Done" |

The "index ↔ caption" correspondence was recovered from the address arithmetic of the widget table (shifts of
the form `0xE5870 + idx·0x1d + 3` are `+0x19` of record `idx−2`), hence:

* **Save** is the top button (y = 327), **Load** the one below it (y = 365). It is Load that calls
  `fleet_dir_has_files()` 0x3CEB0 (the "disabled" badge `0x2C` is drawn over the button `count−2`);
* **the hotkeys are swapped in the original**: `L`/`l` invokes **Save** (`−3`) and `S`/`s` invokes **Load**
  (`−2`); `R`/`r` — Reset (`−1`), `C`/`D`/`e…k`/`Esc`/`Enter` — Done. This is an observation from the
  decompilation [V]; the prototype maps "l" to Load and "s" to Save [G].

## Fleet setup: behaviour (V)

**Adding a ship** — a click on a catalogue row (`fleet_roster_add_ship` 0x392F0):

```
if ships < 0x19 (25) and price + spent <= DAT_000c1698[side] (2500):
    slot[count] = class;  counter[class] += 1;  count += 1;
    spent += price;  play_sfx(0xF1E);  fleet_draw_scores()
```

The row is taken with the scroll offset applied: `class = available[(top + row) % 25]`.

**Removing a ship** — a click on an occupied fleet cell: `fleet_ship_slot_grab(x, y, −1, 1, 1)` 0x38E80 with
`del = 1`:

```
slot ≥ 0 or the nearest occupied one → the slot flash (fleet_slot_flash), play_sfx(0xF1F),
counter[class] −= 1, count −= 1, spent −= price,
slot[i] = slot[count] (compaction), slot[count] = 0xFFFF,
a full redraw of the frame + fleet_draw_scores()
```

**Done** (exit): if the side has ships and the player type is 1/2/3, the "fleet ready" flag is set
(`DAT_000c1690[side] = 1`), then `ui_button_count −= 5`, `melee_starfield_free()`, and control returns to
`hyper_melee_screen`.

**Hovering.** A cursor over a catalogue row/button for longer than **150 ms** (0x96) for rows and **225 ms**
(0xE1) for buttons → `melee_fleet_list_navigate` 0x39A50 — the scroll loop of the list (it returns an event
code: 0x147…0x151, 0xD, 0x1B) [U]: the exact mechanics of dragging the list have not been decoded; in the
prototype scrolling is a click on the arrows/rows.

**Screen keyboard** (DOS extended codes, as in the ship-select screen): `0x148`/`0x150` — up/down through the
elements (catalogue → buttons), `0x14B`/`0x14D` — left/right, `0x147/0x149/0x14F/0x151` — diagonals, `0xD`
(Enter) = **Done**, `0x1B` (Esc) = **Done**, `0x1FF` — `save_screenshot_pcx()`.

## Fleet setup: the fleet model (V)

| address | size | what |
|---|---|---|
| `DAT_000c162c` | 25×u16 per side | classes by cell, `0xFFFF` = empty, the list is compact |
| `DAT_000c128A` + `0xC1288` | 27×u16 per side | per-class counters; `+0` is the count |
| `DAT_000c1694`/`0xC1696` | u16 | spent (own / opponent) |
| `DAT_000c1698`/`0xC169A` | u16 | the limit **2500** |
| `DAT_000c169C` | u16 | how many classes are available (25) |
| `DAT_000c16A0`/`0xC16A2` | u16 | the top catalogue row, per side |
| `DAT_000c169E` | u16 | the side whose fleet is being assembled |
| `DAT_000e5fe2` | u16 | **6** — how many button slots the screen adds |
| `DAT_000e5fe6` | u16 | the highlighted element of the widget table |

## Fleet setup: prototype implementation

**New module `Tools\game_sim\fleet_setup.py`** (`--selftest` **23/23**, `--dump`):

```
PANEL_PIC 4 / SCROLL_UP_PIC 7 / SCROLL_DOWN_PIC 8 / FRAME_PIC 0x31 / DISABLED_PIC 0x2C
CAT_X 601, CAT_Y0/Y1 21/265, ROW_STEP 35, ROWS 7
BTN_Y {save 327, load 365, reset 403, done 441}, BTN_LABEL
SCORE_Y (285, 301), SCORE_TEXT_Y (286, 302), colours 0x0C/0x0A/0x24
available_classes / visible_classes / class_at / scroll
row_rect / row_at / button_at / scroll_arrow_at / slot_at
draw_catalogue / draw_hover_row / draw_scores / draw_buttons / render
fleet_files / fleet_dir_has_files / save_fleet / load_fleet   (JSON in sc3_game\SAVES\FLEET)
```

**`melee_fleet.py`** — `Fleet.can_add` (slot + availability + points), `take_at`, `clear`; `--selftest` 22 →
**29**.

**`app.py`** — the `fleet_setup` screen:

* "Setup Player1/2 Fleet" (`hyper_melee_screen`, buttons 4/9) opens the screen instead of regenerating the
  fleet with the generator;
* clicks: a catalogue row → `+ship` (with the points check, sound 0xF1E), an occupied cell → `−ship` (sound
  0xF1F, the points are refunded), arrows → scroll, buttons → Save/Load/Reset/Done; Load draws the "disabled"
  badge when there are no fleet files;
* tooltips: `ui_tooltip_draw` style (after 1000 ms) — the race name and the price in the catalogue, and the
  action of a button;
* keys: Esc/Enter/C/D → Done, "r" → Reset, "l" → Load, "s" → Save, ↑/↓ → scroll;
* `--selftest` 68 → **69** (a "fleet setup" block: frame, catalogue, +/− ship, scrolling, the points limit,
  fleet files, Done), `--screen fleet_setup` plus a smoke test.

**Simplifications [G].**

* fleet files are JSON in `sc3_game\SAVES\FLEET\fleet<N>.json` (in the game — the `FLEET` catalogue with
  0x20-byte names and binary chunks, `fleet_save_file` 0x3D1B0); there are no file-selection dialogs;
* scrolling is one row at a time by clicking an arrow or pressing a key (in the game — the smooth
  `fleet_catalogue_scroll` with the accumulator and the "drag" of `melee_fleet_list_navigate`);
* the Save/Load hotkeys do not repeat the swapped letters of the original;
* the row highlight is drawn after all layers (in the game it is painted over the row).

## Smooth catalogue scrolling (V)

`fleet_catalogue_scroll(shift, x1, y1, x2, y2)` 0x39510 shifts the catalogue content by `shift` **pixels**
(clip `0x259,0x15,0x27C,0x109` = (601,21)-(636,265)):

| `shift` | what it does |
|---|---|
| **< 0** (up) | `scroll_rect(x1, y1 − shift, x2, y2 + 1, x1, y1)` — the content moves **down**; the accumulator `DAT_000E5FE0 += shift`; the incoming row is drawn at the bottom edge (`y = 21 + 0x109 − 0x15 + acc`), its price only when `DAT_000E5FE0 < −0x21` |
| **> 0** (down) | `scroll_rect(x1, y1, x2, y2 − shift, x2, y1 + shift)` — the content moves **up**; `DAT_000E5FE0 += shift`; the incoming row is drawn at the top edge (`y = 20 + acc`), then, if `acc ≥ 0x22`, a **second** row is drawn (`y − 0x24`) and `DAT_000E5FE0 −= 0x23` |
| **0** | nothing (`LAB_00039996` only calls `reset_clip_rect`) |

The accumulator `DAT_000E5FE0` is the **fractional shift in pixels** (0…0x22 = 0…34): as soon as it crosses
`0x23 = 35` (the row height), the incoming row becomes the first row and the index `DAT_000C16A0[side]` is
bumped (cyclically `% 0x19`, skipping unavailable classes).

**Who moves it.** `melee_fleet_list_navigate(param_1)` 0x39A50:

```
DAT_000E5FE4 = 2                 speed: 2 pixels per step
DAT_000E5FE0 = 0                 the accumulator
draw_picture_id(param_1 == 1 ? 9 : 10)   the highlighted arrow (36×18 at (601,3)/(601,265))
play_sfx(0xF1D, 0)               the scroll sound (looped)
loop:
    local_38 = get_ticks() + 0x50        an 80 ms step
    ui_get_event(3, …)                   a non-blocking event: a key → return its code,
                                         the mouse leaving the catalogue → bVar1 = "enough"
    fleet_catalogue_scroll(param_1 == 1 ? +2 : −2, 0x259, 0x15, 0x27C, 0x109)
    wait up to 80 ms, repeating the scroll
```

That is, while the cursor rests on an arrow (the screen calls this function after a hover of more than
150 ms), the catalogue moves **2 px every 80 ms** — roughly **1.4 s per row**; the incoming row appears at the
edge and "travels" into place. The step itself is throttled by `local_38 = get_ticks() + 0x50`: one scroll
call per 80 ms, driven from `ui_get_event(3, …)` rather than from a raw key repeat. During this the arrow is drawn highlighted (pictures **9/10** instead of 7/8),
and the scroll sound 0xF1D plays in a loop.

## Smooth scrolling: prototype implementation

**`fleet_setup.py`:**

* `top_of(pos)` / `frac_of(pos)` — the catalogue position in **rows** (fractional): `top` is the integer part
  cyclically `% 25`, `frac` the fraction of a row (0…1), the equivalent of `DAT_000E5FE0/35`;
* `draw_catalogue(scr, top, frac)` draws the rows into a **separate 36×245 layer** and inserts it into the
  frame at (601,21) — this reproduces the catalogue clip, and while shifted an **eighth** row (the one coming
  in from below) is drawn as well;
* `draw_scroll_arrows(scr, hot_up, hot_down)` — the normal arrows `STAR000#7`/`#8`, highlighted as
  **`#9`/`#10`** while scrolling (V: `0x39A50`);
* `SCROLL_PX_PER_STEP = 2` — the speed from `DAT_000E5FE4` (reference only; the prototype animation is
  smooth, see below).

**`app.py`:**

* `fleet_scroll_pos[side]` (the displayed position) and `fleet_scroll_target[side]` (the target) — fractional,
  in rows; `fleet_top[side]` = `top_of(target)` (the integer index, like `DAT_000C16A0[side]`);
* `scroll_fleet(side, delta)` — shift the target by `delta` rows (arrows, ↑/↓, repeat);
* `advance(dt)` — a **smooth** animation: the position is pulled towards the target at
  `FLEET_SCROLL_ROWS_PER_S = 6` rows/s **[G]** (the game does 2 px / 80 ms ≈ 0.71 rows/s); while scrolling, the
  corresponding arrow is highlighted;
* hovering an arrow repeats the scroll every `FLEET_SCROLL_REPEAT_MS = 250` ms **[G]** (in the game — for as
  long as the hover/button is held, with an 80 ms step);
* the scroll sound — `play_sfx(0xF1D)` on every step (in the game it is looped, [G]).

**Checks.**

* `fleet_setup.py --selftest` 23 → **29**: `top_of`/`frac_of` (0, 0.4, 24.5, 24.75), an 18 px catalogue shift
  at `pos = 0.5`, the presence of the incoming row at the bottom edge, the arrow highlight (set 9);
* `app.py --selftest` stays at **71 of 71**, and the "fleet setup" block is extended: the scroll target and
  the integer index, a partial shift after one `advance(0.05)`, the full animation within 1 s, a frame
  difference between `pos = 0` and `pos = 0.5` (5421 px), and the scroll repeat while hovering an arrow.

## What remains (by priority)

1. **Pixel collision masks** — `melee_check_collision` 0x3D140 (`FUN_0003FE10` — per pixel, `FUN_000400A0` —
  by ray); today the battle uses an oriented rectangle. See `docs/melee/collision.md`.
2. **The effect sets**: `Hit` 7 (hit flash), `Ship Explosion` 8, `Explosion 1…5` 9–13, the "muzzle"
   (`Chmmr Muzzle Flash`), `ION TRAIL` (`ship_ion_trail` 0x46C20) — see `docs/melee/effects.md`. Projectile
   explosions are still missing for some races: Chmmr 18/19, Harika 40, Pkunk 69, Ploxis 71/73, Kzer-Za 82.
3. **The exact scroll speed** — the game does 2 px per 80 ms, the prototype 6 rows/s [G]; for pixel-faithful
   feel set `FLEET_SCROLL_ROWS_PER_S = 35/1400 ≈ 0.71`.
4. **Key scrolling without a step**: in the game `0x148`/`0x150` inside `melee_fleet_list_navigate` page one
   row at a time; the prototype does the same plus the smooth animation.
5. The object class of the prototype's entities (`+0x4B`) for the `can_collide` rule; `[G]` simplifications of
   the special weapons (see `docs/melee/weapons.md`); the `[U]` items around saves (`DIAG`/`QUEU`, loading
   game saves, the ship record fields `+0x21/+0x27/+0x28/+0x2A`), the " U" suffix and tooltips.

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\fleet_slots.py                 # layout + the class icon table
py Tools\game_sim\fleet_slots.py --selftest      # 26 of 26
py Tools\game_sim\fleet_slots.py --verify        # cross-check the tables against obj2_full.bin
py Tools\game_sim\fleet_setup.py --selftest      # 29 of 29 (including the smooth scroll)
py Tools\game_sim\fleet_setup.py --dump          # the 7 visible catalogue rows
py Tools\game_sim\app.py --screen prebattle      # GUI: ship selection (arrows, click, Esc)
py Tools\game_sim\app.py --shot out.png --screen prebattle
py Tools\game_sim\app.py --screen fleet_setup    # GUI: click the catalogue/cells/buttons
py Tools\game_sim\app.py --shot out.png --screen fleet_setup
py Tools\game_sim\app.py --selftest              # 71 of 71
py Tools\sc3_formats\screen_ref.py compare out.png Pics\Screens\PreBattle_screen_choose_ship_to_battle.png
```
