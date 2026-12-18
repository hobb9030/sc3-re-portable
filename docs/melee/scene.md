# The Melee Scene: Ship Sprites, Camera, Planet and Starfield

This document describes how the Melee battle screen is actually built: the **93-entry sprite-set table**
at `0xC1994` with its 0x17-byte records, the frame-selection formula that turns a ship's angle into a
direction index, the 2D camera of `melee_render_2d_scene` 0x3F190 with its three zoom steps (1250 / 2500 /
5000 world units → 100 / 50 / 25 %) and its 456×456 viewport at (92,24), the isometric projection of
`melee_iso_project` 0x405B0 that the DOS build uses **by default** (`F5` switches views), and the scene
props themselves — the 60-star three-layer parallax starfield, the planet at (875, 875) with its gravity
well (radius 400, acceleration 4) that costs one crew member per touch, and the five asteroids. It closes
with the diagnosis of the defect that made the prototype draw one and the same "planet" sprite with a
foreign palette for every ship.

All metrics below come from `SC3_analysis\decomp\sc3_decompiled.c`, from the game data blob
`SC3_analysis\data\obj2_full.bin` and from the unpacked `sc3_data\STAR*.PIC` pictures. Neither the game
data, the `.PIC` artwork nor the reference screenshots (`Pics\Screens\*.png`) are published in this
repository — they are regenerated locally by the reader from their own game copy with the tools under
`Tools\`.

Evidence markers: `[V]` — verified against the EXE/data, `[G]` — estimate or prototype simplification,
`[U]` — unknown.

## Diagnosis: what was wrong (V)

| was | why this is wrong |
|---|---|
| every ship was drawn with the record `STAR401#193..#224` (23×23, 32 "directions") | `STAR401` is the **HyperMelee screen background** (its `#0` is a 640×480 picture with a 768-byte palette of its own). Ship sprites live in files of **their own** — `STAR003`, `STAR016`, … — one file per race, 64 directions, ~56×130 px |
| the palette was taken from `STAR000#0`, the sprite from `STAR401` | the melee artwork (`STAR001`…`STAR029`) contains no palettes at all; the only palette of the scene is `STAR000#0` (installed by `game_main_loop` through `read_picture_header(0)`), while the `STAR401` sprite expects a different one → "wrong palette" |
| "the planet is trying to shoot" | the ship and its projectiles were drawn with **one** sprite: that same sprite looked like a planet, and the "shots" flew out of it |
| there was no scene | the battle has no starfield, no planet and no asteroids, although the game draws them all (`melee_render_2d_scene` 0x3F190) |

## The sprite-set table `&PTR_s_<NULL>_000c1994` (V)

All battle graphics come from a table of **93 sets** (record size **0x17** bytes):

```
+0x00  char* name          ("Colony Ship", "Planet", "Asteroid1", …)
+0x04  u8    sprites per frame: 64 ('@') = 64 directions, 1 = no rotation
+0x05  u8    animation frame count
+0x06  u32   picture-id of the FLAT view (file << 16 | record)
+0x0A  u32   picture-id of the ISOMETRIC view
+0x0E  ptr   frame array of the flat view (0x1E bytes per frame, filled at load time)
+0x12  ptr   frame array of the iso view
```

> **Correction.** The `+0x0A` field was once described as "the picture-id of the mask". That is wrong:
> it is the **second, isometric set**. `sprite_set_load_frames` 0x3E3D0 loads **both** frame arrays,
> `melee_render_2d_scene` 0x3F190 takes `set+0x0E` (flat) and `melee_render_iso_scene` 0x40810 takes
> **`set+0x12`** (line 41543). So the game holds **two different pictures** of the same ship.

Readers and loaders: `sprite_sets_preload_list` 0x3E7B0, `entity_set_sprite_set` 0x3E7E0,
`sprite_set_load_frames` 0x3E3D0, `entity_get_sprite_set_idx` 0x3E820, `sprite_sets_free_all` 0x3E770
(loop over 0x5D sets). The frames lie in the PIC file **consecutively**: frame `i`, direction `d` →
record `pic + i·spf + d`.

**Two sets per race (V).** For ships the iso file is **100 + the flat one**: Chmmr `STAR002` →
`STAR102`, Human `STAR003` → `STAR103`, … Herald `STAR029` → `STAR129`. These are exactly the directories
that get unpacked: `sc3_assets\png\STAR0NN_<race>_G` (flat) and `STAR1NN_<race>ISO_G` (isometric). Other
sets: explosions — `STAR100` (one file for both views); planets, asteroids and effects — `STAR101`
("Planets_FrontTexture", where `melee_battle_background_setup` also writes a random planet into `+0x0A`).

The art really differs: Colony `STAR016#16` = 151×56, iso `STAR116#16` = 152×49; Chmmr `STAR002#0` =
110×115, iso `STAR102#0` = 122×35 (the iso art is rendered from a higher camera, hence "flattened").

Ships (27 classes) — the set comes from the class record field `+0x4B` (see `docs/melee/ships.md`):

| class | set | file | class | set | file |
|---|---|---|---|---|---|
| 0 Arilou | 14 Arilou Ship | `STAR014` | 13 Mycon | 56 Mycon Ship | `STAR004` |
| 1 Chmmr | 16 Chmmr Ship | `STAR002` | 14 Orz | 59 Orz Ship | `STAR008` |
| 2 Clairconctlar | 20 Clair Ship | `STAR015` | 15 Owa | 65 Owa Ship | `STAR022` |
| 3 Colony | 23 Colony Ship | `STAR016` | 16 Pkunk | 69 Pkunk Ship | `STAR012` |
| 4 Daktaklakpak | 29 Dak Ship | `STAR017` | 17 Ploxis | 71 Ploxis Ship | `STAR024` |
| 5 Doog | 34 Doog Ship | `STAR018` | 18 Spathi | 75 Spathi Ship | `STAR009` |
| 6 Exquivan | 36 Exquivan Ship | `STAR019` | 19 Syreen | 77 Syreen Ship | `STAR013` |
| 7 Harika | 38 Harika Ship | `STAR020` | 20 Ur-Quan Kzer-Za | 79 Urquan Ship | `STAR005` |
| 8 Herald | 41 Herald Ship | `STAR029` | 21 Utwig | 83 Utwig Ship | `STAR011` |
| 9 Human | 43 Human Ship | `STAR003` | 22 Vux | 85 Vux Ship | `STAR006` |
| 10 Kohr-Ah | 46 Kohrah Ship | `STAR010` | 23 Vyro-Ingo | 87 Vyro-Ingo Ship | `STAR026` |
| 11 K'tang | 50 K'tang Ship | `STAR028` | 24 Xchagger | 90 Xchagger Ship | `STAR027` |
| 12 LK | 54 LK Ship | `STAR021` | 25/26 variants | 33 Deep Children / 74 Ploxis CEO | `STAR004`/`STAR025` |

The remaining sets are projectiles and effects (`Human Missile` 44, `Mycon Plasma` 57, `Kohrah Buzzsaw`
47, `Hit` 7, `Ship Explosion` 8, `Explosion 1…5` 9–13, …), asteroids 3/4, "Planet" 2; the stars are
outside the table (`STAR001#0..#8`).

## Frame direction, transparency, palette (V)

* **frame from the angle**: `melee_render_2d_scene` 0x3F190 uses
  `((obj->angle + 0x42) & 0xFF) >> 2` (for a set with `spf = 64`);
* **projectiles store their angle shifted by −0x80**: `weapon_spawn_missile` 0x49DB0 writes
  `obj+0x1E = desc+0x12`, and the shot handlers put `ship_angle − 0x80` there
  (`local_2a = *(char *)(param_1 + 0x1e) + -0x80`). Therefore a projectile frame is
  `((angle − 0x3E) & 0xFF) >> 2`;
* **direction checked against the data**: for the "Human Ship"/"Human Missile" sprites the frame with the
  wide bbox (`angle 0` → frame 16 = 130×55) has its **pixel mass shifted towards the tail** (2227 on the
  left against 1954 on the right for the ship; for the missile on the "flying right" frame 48 — 220
  against 144), i.e. the nose points in the direction of travel ✓;
* **transparency** — index **0xFF** (`melee_blit_sprite_scaled` 0x410A0: `if (*p != -1) *dst = *p`);
* **centring**: `melee_rescale_sprite_set` 0x3DD10 writes `0x140 − w/2` and `0xF0 − h/2` into the frame
  header, and the blit subtracts `0x140/0xF0` → the (x, y) passed to the blit is the **centre** of the
  sprite;
* **palette** — one for the whole scene, `STAR000#0` (`read_picture_header(0)` in `game_main_loop`); the
  melee records carry no palettes of their own at all.

## Camera, zoom and sprite scale (V)

`melee_render_2d_scene` 0x3F190 + `melee_camera_center_on_ships` 0x3F000:

```
camera centre = the midpoint between the ships (with the ±5000 world wraparound)
d             = max(|dx|, |dy|)
smooth zoom (default, DAT_000c197e = 1, F7 toggles):
              view = d·3/2, clamped to [1250, 5000];  scale = 125000/view
stepped (DAT_000c197e = 0):
              d < 0x4E2 (1250) → view 1250, sprites 100 %
              d < 0x9C4 (2500) → view 2500, sprites  50 %
              otherwise        → view 5000, sprites  25 %
screen: sx = 320 + dx·456/view,  sy = 252 + dy·456/view   (456×456 field at (92,24))
```

So `scale % = 125000 / view`, and one sprite pixel equals **2.744** world units (the same constant
`0x2BDC1/0x10000` as in the weapon "muzzle"). The world is a 10000×10000 torus; projectiles and ships wrap
around.

At **25 %** (view 5000) the objects take exactly the sizes seen in the reference frame
`Pics\Screens\Battle_two_ships.png`: the planet 98 px → 24–26 px, an asteroid 39×33 → 9×8…10×9, the stars
5×5/3×3. That is precisely how that frame was identified as a battle at 25 % zoom.

## Isometric view — the default (V)

In the shipped image the view flag `DAT_000c197c` is **1** to begin with (`obj2_full.bin`, `0xC197C`), and
`melee_frame_step` 0x3FBE0 selects:

```c
if (DAT_000c197c == 0) { ... melee_render_2d_scene(...) }   // flat view
else                   { ... melee_camera_iso_update(...) } // isometric
```

that is, **the DOS build of the battle is always isometric**; `F5` (`melee_hotkey_handler` 0x3F770, key
code 0x13F) switches iso ↔ flat, `F6` toggles the grid, `F7`/`F8` toggle zoom smoothing (flat view only).

**The iso camera** — `melee_camera_iso_update` 0x40FA0: the centre is the midpoint between the ships; the
"depth" `DAT_000e9044` is the distance between them, clamped to **[700, 3000]** (anything `≥ 0xBB9` = 3001
is taken as 3000). The remaining parameters come from `melee_view_reset`: `DAT_000e9046` = 0x0E (camera
pitch 14/256 of a turn), `DAT_000e9040` = 0x2800 (10240 — the camera distance), `DAT_000e9038`/`0x903C` =
0, camera rotation `DAT_000c2210 = -0x40`.

**Projection** — `melee_iso_project` 0x405B0 (the camera rotation is fixed, so the world axes coincide
with the view axes):

```
dx, dy = (x − cam_x, y − cam_y) with wraparound
ux = dy          (depth),  uy = dx          (across)
denom = EYE − ux·cos(pitch)                   EYE = 10240, pitch = 14/256
sx = uy·EYE/denom · 310 / depth + 319         (310 = 0x136 — the focal length)
sy = EYE·ux·sin(pitch)/denom · 310 / depth + 252
sprite scale % = ((sy>>2) + 122)·700 / depth, clamped to [10, 400]
```

So objects closer to the camera come out larger, and the "depth" is the distance between the ships
(700…3000): at 3500 units between ships the view yields ≈28.5 % — almost the 25 % of the flat view. In the
iso view the starfield uses `view = 5000 − 0x2399AC/depth` and derives the star size class from
`0x2399AC/depth` (25/50/100).

**Sprites — two sets (V).** Separate "iso sets" do exist in the `0xC1994` table: the field `+0x0A` is the
isometric picture (`STAR1NN`), and `melee_render_iso_scene` 0x40810 reads the frame array **`set+0x12`**,
while the flat renderer reads `set+0x0E`. The iso art is rendered from a higher camera, so its frames are
"flattened" (Colony 151×56 → 152×49, Chmmr 110×115 → 122×35); the frame direction is computed with the
same formula `((angle + 0x42) >> 2)`, because the camera rotation is `DAT_000c2210 = -0x40`.

## Battle frame rate (V)

`melee_frame_step` 0x3FBE0 limits a frame to `get_ticks() + 0x28` — **40 ms**, i.e. **25 frames per
second** (with `DAT_000c1206 != 0` there is no delay — the "fast" mode). An earlier estimate of 15 fps in
`shipdefs.FPS` was marked `[U]`; it is now 25 (V).

## Lasers (V): Vux green, Chmmr red

`weapon_spawn_laser` 0x49CC0 creates a `LASER` object (class 2 — "line"): its position is the ship plus the
**muzzle offset** `4·(+0x12)`, its colour is `+0x15` (`entity_set_color`), and the bolt speed is set by the
class handler (`sin/cos · 0x2940000 / 0x3840000 / 0x4200000`):

| class | race | colour (`+0x15`) | RGB (palette `STAR000#0`) | bolt speed |
|---|---|---|---|---|
| 0 | Arilou | 0x0E (14) | yellow (255,255,0) | 660 units/frame |
| 1 | Chmmr | 0x18…0x14 (24→20, cycling) | red → orange | 900 units/frame |
| 22 | Vux | 0x0A (10) | **green** (0,255,0) | 1056 units/frame |

The Chmmr colour table sits in ROM at `0x4A420` = `{0x18, 0x17, 0x16, 0x15, 0x14, …}`, indexed by
`def+0x1A`. A laser is drawn as a **line** from the current point back along the velocity vector
(`melee_render_2d_scene`: the class-2 branch — `draw_line`), which is why the "bolt" looks like a long beam.

## Battle music (V)

`melee_play_battle_music` 0x30060: without a network it plays **a random track from `DAT_000c1604` =
{29, 30}** provided neither of them is already playing (network — track `0x1D`, modem — `music_stop(-2)`).
`ship_death_sequence` 0x47490: when a ship dies the music is **cut** (`music_stop(-2)`) and the death sound
`shipdef+0x58` plays; when the next ship enters the field, `sfx_stop(-2)` runs and
`melee_play_battle_music` is called again. There is no separate "victor music" in the EXE: the battle track
continues, and after the battle HyperMelee restores the menu music (`melee_play_menu_music`).

## The scene: stars, planet, asteroids (V)

* **Starfield** — `melee_starfield_init` 0x478D0 (60 random points, `rand % 10000`) plus
  `melee_draw_starfield` 0x47970: three parallax layers with multipliers **0x72 / 0xE4 / 0x1C8**
  (114/228/456), centre `(0x140, 0xFE)` = (320, 254), wraparound ±5000; the star sprite is
  `STAR001#0..#8`, index = `size_class + 3·layer`, where the size class is 0 at 100 % zoom, 1 at 50 %, 2 at
  25 %.
* **Planet** — `FUN_00050770`: a "PLANET" object at **(875, 875)** world units (`0x36B00000`), hit points
  `+0x1F = 200`, class 4, set "Planet", collision handler `ship_on_hit`, and a per-frame handler —
  **`FUN_00050550` (gravity)**. `melee_battle_background_setup` 0x3DFA0 swaps the planet picture for a
  random one, `STAR001#(0x0B + rand%99)` = records 11…109 (99 planets of 98×98).
* **Gravity** — `FUN_00050550` 0x50550: if a "massive" object (`+0x22+1 > 100`; for the planet
  `+0x22 = +0x1F = 200`) is closer than **400** units (`DAT_000c1216`), a velocity with acceleration **4**
  (`DAT_000c1214`) is added towards it — **attraction**, not repulsion; the ship gets the flags
  `def+0x17 &= 0x7F` and `def+0x18 |= 1` set.
* **Hitting the planet** — through `ship_on_hit` 0x471F0: `100 < planet->+0x22` →
  `entity_take_damage(ship, ship->+0x1F >> 2)`; a ship's `+0x1F` is not set → 0 → a minimum of **1 crew
  member per touch**. A run of touches kills the ship.
* **Asteroids** — `FUN_000508A0` (called `DAT_000c120C = 5` times on entering a battle): set 3 or 4, speed
  `((rand&7)·4 + 0x10)` = 16…44 units per frame, 32 animation frames, hit points 1, "damage" `+0x22 = 3`
  (so they do no damage to ships themselves — `ship_on_hit` requires `> 100`), but they die from a single
  hit.

## What the prototype does

| file | what |
|---|---|
| `Tools\game_sim\melee_sprites.py` (**new**) | the table of 93 sets (`0xC1994`) plus `read_table`/`verify` (cross-check against `obj2_full.bin`), `ship_set(cls)` (`+0x4B`), `direction_index(angle)`, `picture(set, frame, direction, iso=False)` (iso — field `+0x0A`), `dir_picture(..., iso)`, `image(..., iso)`, `has_iso`; `--selftest` 32/32, `--verify` OK |
| `Tools\game_sim\battle.py` | **a 10000×10000 world** with wraparound; camera per `melee_render_2d_scene` (smooth zoom by default, stepped 1250/2500/5000 → 100/50/25 %), screen 456×456 at (92,24); **isometric by default** (V: `DAT_000c197c = 1`) — `melee_iso_project`, depth 700…3000, sprite scale from the depth; **ship/projectile/asteroid/planet are drawn with their own set for the current view** (`Ship.iso_view` → `+0x06`/`+0x0A`; planet: `STAR001#11…109` / `STAR101#0…98`); lasers as lines in the class colour (Vux 10 — green, Chmmr 0x18…0x14 — red, Arilou 14 — yellow); 60 stars, a planet with attraction (400/4) and −1 crew per touch, 5 asteroids; a hit is the oriented rectangle of the frame |
| `Tools\game_sim\music.py` | `BATTLE_TRACKS = (29, 30)` and `Music.battle()` / `Music.stop_all()` — `melee_play_battle_music` 0x30060 and `music_stop(-2)` (V) |
| `Tools\game_sim\app.py` | `App.start_battle_ui()`: creates the battle and starts the **battle music**; when a ship dies the music stops, when the next one enters the battle track resumes, at the end of the battle it returns to HyperMelee and the menu music; self-test blocks "battle sprites" (including the isometry and the lasers), "battle view" (isometric by default, F5) and "battle music" |
| `docs/subsystems/screens.md` | the "(scene)" unknown is closed: planet, asteroids and stars are explained |

The "sizes as in the reference frame" check (`--selftest`, the "battle sprites" block): at the starting
distance of 3500 units the camera yields view 5000 and 25 % — the planet 97×98 → **24×24**, an asteroid
39×33 → **9×8**, the stars **5×5/3×3**, a ship 151×56 → **37×14** — the same dimensions as the objects of
`Battle_two_ships.png`. In the prototype the ships stand 700 units away from the planet (outside the
attraction radius) so that it remains visible in the frame and does not interfere with the engagement; the
AI steers the ship away once it enters the attraction radius **[G]**.

## What remains / simplifications

* **[G]** a hit is the oriented rectangle of the frame, not a mask (this was **closed later**:
  `melee_check_collision` 0x3D140 was decoded and implemented in `melee_collision.py` + `battle.py`, see
  `docs/melee/collision.md`; the rectangle survives only as the fallback path when no mask is available);
* **[U]** `melee_view_reset` is called on every redraw — its exact relation to `F7`/`F8` (zoom smoothing)
  has not been checked on a live frame;
* **[G]** lasers: the beam length and the bolt lifetime follow the class speed; the masks and the `+0x23`
  animation of the laser object are not modelled;
* **[G]** the effect sets are unused: `Hit` 7 (hit flash), `Ship Explosion` 8, `Explosion 1…5` 9–13,
  `WEAPON BLAST`, `ION TRAIL` (`ship_ion_trail` 0x46C20), the "muzzle" (`Chmmr Muzzle Flash` and others);
* **[G]** asteroid animation (one frame every 3 frames), the initial positions and the flight pattern of
  the asteroids (in the game they spawn at the edge of the world and fly off);
* **[U]** planet selection per system/fleet (in the game the planet picture is random, `rand % 99`);
* **[G]** the AI avoids the planet (the EXE has no such rule — this is a safeguard of the prototype);
* **ship selection** (0x3BDA0) is decoded and implemented separately — see
  `docs/melee/ship-select-and-fleet.md`, `fleet_slots.py` (fleet cells, class icons, crew, blinking).
  `Battle` takes its ship from the **selected fleet cell** (`Fleet.select`), like
  `melee_launch_next_ship` 0x44F50, instead of "the first in the list".

## Commands

```powershell
py Tools\game_sim\melee_sprites.py             # the sprite-set table
py Tools\game_sim\melee_sprites.py --selftest  # 32 checks
py Tools\game_sim\melee_sprites.py --verify    # cross-check against obj2_full.bin
py Tools\game_sim\app.py --screen battle       # battle: W/S/A/D, Space, E, P, F5
py Tools\game_sim\app.py --shot out.png --screen battle   # the reference HUD frame
```
