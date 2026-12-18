# Melee Collision: Object Classes, Frame Masks, Rays, Bounce and Damage

This document explains **how the game decides that two battle objects have collided** — not with the
axis-oriented rectangle the prototype used at first, but with the game's own object-class rule: every
entity carries a class byte at `+0x4B`, the class is projected onto a collision *category* through the
table `DAT_000c1970` (`1/4/2/4/4`), and the two categories are OR-ed into one mode (`≤ 3` — no
collision at all, `4` — per-pixel mask test over six substeps, `6` — ray test). The document also
covers what happens *after* a contact: the hit handler `ship_on_hit` 0x471F0, which spends crew only
when the **other** object's `+0x22` exceeds **100**, the knock impulse modelled as
`SOLID_KNOCK = 24` world units per frame because the real bounce function `FUN_0003d890` is missing
from the decompilation **[U]**, the asteroid bounce cooldown, and the ship-vs-ship pass. Evidence
markers: `[V]` — verified against the EXE/data, `[G]` — an estimate or simplification of the
prototype, `[U]` — unknown. Source of the evidence: the decompiled EXE (`melee_check_collision`
0x3D140, `melee_sprites_overlap` 0x3FE10, `melee_ray_hit_test` 0x400A0, `entity_get_sprite_rect`
0x3E920, `entity_set_class` 0x3E850, `entity_get_class` 0x3E8A0, `melee_entity_collisions`,
`FUN_00048120`, `ship_on_hit` 0x471F0) and the `obj2_full.bin` data, both regenerated locally from
the reader's own game copy and not published with this repository.

## Object classes `obj+0x4B` (V)

Every object has a "class" byte at `+0x4B` — written by `entity_set_class` 0x3E850 and read by
`entity_get_class` 0x3E8A0:

| class | what it is | specifics |
|---|---|---|
| 0 | point | no sprite |
| 1 | sprite | `entity_set_sprite_set(obj, 1)` — the `Point Object` set |
| 2 | **line/circle** | `+0x48 = 0xBDC1` (half-width of the line), no frame rect |
| 3, 4 | **projectile** | class 3 — laser (`weapon_spawn_laser`), class 4 — missile (`weapon_spawn_missile`) |

Do not confuse this byte with the "ship class" (`&PTR_DAT_000c1218`, `shipdefs.py`) or with the
sprite-set index (`entity_get_sprite_set_idx` derives that one from the pointer at `+0x4C`).

## Collision category: `DAT_000c1970` and the `cat = a|b` rule (V)

`DAT_000c1970[class]` — one byte per class; in the image (at 0xC1970):

```
0xC1970: 01 04 02 04 04 | 00 00 00 00 00 00 00 01 00 01 00 00 00 00 78 ...
         cls 0  cls 1  cls 2  cls 3  cls 4
```

| class | 0 point | 1 sprite | 2 line | 3 projectile | 4 projectile |
|---|---|---|---|---|---|
| category | **1** | **4** | **2** | **4** | **4** |

The table only needs five classes (0…4) — past that the image already holds other data (from
`0xC1994` the sprite-set table begins, see `docs/melee/scene.md`).

**Rule (V, `melee_check_collision`):**

```
cat = CATEGORY[class A] | CATEGORY[class B]
cat ≤ 3 (0…3)  → no collision            (point/line in any combination)
cat == 4       → per-pixel mask test     (sprite ↔ sprite/projectile, projectile ↔ projectile)
cat == 6       → ray test                (sprite ↔ line, projectile ↔ line)
cat == 5, 7+   → no collision            (in particular point ↔ sprite = 5)
```

In other words: **ships and asteroids are "sprites" (category 4), laser beams are "lines" (2), and
"points" collide with nothing**. The `2|2` and `2|1` pairs never collide at all.

The same rule as a matrix for our entities:

| A \ B | point (0) | sprite (1) | line (2) | projectile (3/4) |
|---|---|---|---|---|
| **sprite (1)** | no (5) | **pixels (4)** | **ray (6)** | **pixels (4)** |
| **line (2)** | no (3) | **ray (6)** | no (2) | **ray (6)** |
| **projectile (3/4)** | no (5) | **pixels (4)** | **ray (6)** | **pixels (4)** |

That is: **ship/asteroid/planet is class 1** (they have a frame), **laser is class 2** (a line, no
frame), **projectile is class 4**. Ship ↔ projectile = pixels (masks over 6 substeps), ship ↔ laser =
ray against the ship's mask, ship ↔ asteroid = pixels.

## Early exits (V)

1. `|Δx| ≥ 0x2710000` or `|Δy| ≥ 0x2710000` (16.16) → immediately "no". That is **625 world units** —
   twice the longest hull.
2. the axis-aligned bounding boxes (AABB) of the two objects must overlap.

## The frame rect (V, `entity_get_sprite_rect` 0x3E920)

```
if obj+0x48 (line/circle) ≥ 1 → a square box from +0x48, no frame (NULL)
otherwise the frame of the current set/direction (for sets with 64 directions — by angle):
    x1 = (frame.x − 0x140) · 2.741      y1 = (frame.y − 0x0F0) · 2.741
    x2 = (frame.x − 0x140 + w) · 2.741  y2 = (frame.y − 0x0F0 + h) · 2.741
```

`0x2BDC1/0x10000 = 2.741` world units per pixel — the same constant as `UNIT_PER_PX` in `battle.py`
and as in the camera (`docs/melee/scene.md`). `melee_rescale_sprite_set` centres the frames
(`0x140 − w/2`), so the rect is symmetric about the position.

## The per-pixel test (V, `melee_sprites_overlap` 0x3FE10)

```
w = (x2 − x1 + 1) · 0x5D63 >> 16     (0x5D63 = 23907 ≈ 65536/2.741)
h = (y2 − y1 + 1) · 0x5D63 >> 16
if w ≤ 0 or h ≤ 0 → no hit
if w·h > 0x1FA4 (8100 px²) → immediate "hit", the point is the centre of the rect
otherwise: rect A is copied row by row into the buffer at 0xE6070 and compared with rect B:
           a hit wherever BOTH pixels ≠ 0xFF (transparency)
```

The `cat == 4` branch of `melee_check_collision` runs this **in 6 substeps**: the positions of both
objects are advanced by `1/6` of their "speed" (`+0x27`/`+0x2B` — displacement per frame), for up to
`param_3·6` steps; the returned "force" is `(step + 5) / 6`.

## The ray test (V, `melee_ray_hit_test` 0x400A0)

Bresenham: the path of the object is walked in **1-pixel** steps (`0x2BDC1` in 16.16), the mask pixel
is read at every step; the first opaque one (`≠ 0xFF`) is the hit and its coordinate is written to
`param_8` (for a projectile those are fields `+0x37`/`+0x3B`). The "hit force" in 0x3D140 is
`(step + 3) >> 2`; when a class-2 object is hit, the offsets `+0x27/+0x2B = point − frame` are written
into it as well.

This is exactly what a **laser beam** needs (class 2): the beam is a line, and its thickness comes from
`+0x48`.

## Who calls it in the game (V)

* `melee_entity_collisions` (`0x44BE0`; decompiled lines 46512–46600) walks the objects and calls
  `melee_check_collision(obj, other, …)`; when the result is **exactly 1** ("touch"), the `+0x14`
  handler is called on **both** objects — for a ship/asteroid that is `FUN_0003d890` (**bounce**).
  Conditions: at least one of the pair has `+0x22` (damage) ≠ 0, the objects are not "already blowing
  up" (`+0x20 < 2` with flag 8), and so on.
* The substep test (`FUN_00048120`, 49380) checks a fast object several times along its per-frame path
  (at most `+0x08` steps); each step shifts the positions and calls `melee_check_collision` again,
  and the number of the step that produced the hit is returned.
* A result `> 1` is the "hit force" (for the pixel test `(step+5)/6`, for the ray `(step+3)>>2`).

## Damage: `ship_on_hit` 0x471F0 (V)

An object has a hit handler at `+0x14`; for a ship it is installed by `melee_spawn_ship` 0x47710
(`puVar4[5] = ship_on_hit`). The collision passes are:

* `melee_collision_pass` (46605) — over every object with the `+0x1C` flags: `melee_entity_update`,
  then `melee_entity_collisions(next, obj, 1, 0x800)` (flag mask `0x800`);
* `melee_update_world` 0x44E40 — the same with mask `0x1800`, then objects with flag `0x10` are
  removed.

In `melee_entity_collisions` a pair is tested only if `(a.+0x22 ≠ 0 || b.+0x22 ≠ 0)` (at least one
"damage" value is non-zero), neither has the `0x50` flags, and neither is already dying
(`+0x20 < 2` with flag 8). With `melee_check_collision == 1` ("touch") the `+0x14` handler runs on
**both** objects.

```c
void ship_on_hit(me, other) {
    if ((other.+0x1C >> 8 & 4) == 0) {        // the "other" has no flag 0x400
        me.+0x1C |= 0x80;                     // "under hit"
        if (100 < (me.+0x22)) {               // ← threshold: the other's damage > 100
            dmg = max(1, me.+0x1F >> 2);      // +0x1F is 0 for us → 1
            entity_take_damage(me, dmg);
            play_sfx(0xE76 + dmg/2, 1);       // never above 0xE79
        }
    }
}
```

So **a collision by itself does no damage**: the other object's "damage" must be greater than **100**.
On ships `+0x22` is the regeneration delay (1…40), on asteroids it is 0, on projectiles 1…20 — the
threshold is never reached.

**Conclusion (V).** The rules "asteroids do not damage ships" and "ships do not cripple each other by
ramming" are **not** a simplification of the prototype, they are the behaviour of the original.
Collision damage in the game is the business of objects with "projectile-grade" damage above 100 (heavy
shells, for instance), not of hulls.

## Impulse (V/[G])

The bounce function that the header of `melee_entity_collisions` refers to (`FUN_0003d890`) is
**absent from the decompilation** — only a mention inside a comment generated from
`names_melee.csv` survives (the names table calls it `melee_collision_response`, see
`docs/reverse-engineering/function-map.md`) — **[U]**. The impulse in the prototype is therefore a
model:

* when a ship collides with a solid object (an asteroid, another ship) it is pushed out along the
  normal by the sum of the radii and receives a **velocity increment** `SOLID_KNOCK = 24` units per
  frame along that normal (the second ship gets the opposite one);
* the speed is clamped to the ship's maximum speed (`ship.speed`), so that a bounce cannot push the
  hull beyond its rated speed;
* a pause of `ASTEROID_BOUNCE_CD = 10` frames keeps the ship from trembling in contact.

## The prototype: pixel masks and rays

New module **`Tools\game_sim\melee_collision.py`** (`--selftest` **21/21**, `--verify` compares
`DAT_000c1970` against `obj2_full.bin`):

```
CLS_POINT/CLS_SPRITE/CLS_CIRCLE/CLS_SHOT/CLS_SHOT2   classes 0…4
CATEGORY = (1, 4, 2, 4, 4)                          categories (`DAT_000c1970`)
FAR_LIMIT = 625, UNIT_PER_PX = 2.741, BIG_AREA = 8100, SWEEP_STEPS = 6
category / can_collide / too_far
mask_pixels / mask_rows / frame_rect / rect_overlap
mask_overlap(…)   melee_sprites_overlap: AABB → area → per pixel
ray_hit(…)        melee_ray_hit_test: Bresenham over the mask, 1 px step
hit_force(step)   (step + 3) >> 2
```

**`battle.py`** — hits instead of a rectangle:

* `Battle.shot_hits(shot, obj)` — the 625-unit early exit, then:
  * **sprite projectile** (category 4) → `Battle.swept_mask_hit`: the masks of the projectile and of
    the target are compared in **6 substeps** of its motion (`cat == 4`, V);
  * **laser** (`Shot.kind == "laser"`, class 2) → `Battle.segment_vs_mask`: a ray against the target's
    mask (`melee_ray_hit_test`, V), with an AABB prefilter (a segment 1 px "thick");
* `Shot.image()` — the projectile's frame image used for the mask;
* asteroids catch a projectile with the same test (it used to be "distance to centre ≤ radius");
* `Ship.contains_segment` survives as the fallback path (when there is no mask); it no longer decides
  anything in battle.

## The prototype: object classes

The collision rule now works **by object class** (`+0x4B`) instead of by projectile type:

* `melee_collision.py`: `entity_class(kind)` maps an entity kind to a class — `"ship"`/`"asteroid"`/
  `"planet"`/`"trail"` → **1**, `"laser"` → **2**, `"missile"`/`"effect"` → **4**, `"point"` → **0**;
  `mode_for(kind_a, kind_b)` → `"pixel"` / `"ray"` / `None` is a wrapper over `can_collide`;
  `--selftest` 21 → **23** (entity classes and collision routes).
* `battle.py`: `Ship.entity_kind = "ship"`, `WorldObject.entity_kind = "planet"`,
  `Asteroid.entity_kind = "asteroid"`, `Shot.entity_kind = "laser"|"missile"` (from the `kind` field);
  `Battle.shot_hits` no longer looks at the projectile type but asks
  **`MC.mode_for(shot.entity_kind, obj.entity_kind)`**: `"ray"` → ray against the target's mask,
  `"pixel"` → per-pixel mask overlap over 6 substeps (as before, but now the choice follows the
  game's own rule);
* a new `Battle._ship_asteroid_collisions()` (called from `_frame` after `_advance_asteroids`): for
  every ship ↔ asteroid pair the mode is `can_collide(1, 1) = "pixel"` → mask overlap → the ship is
  **pushed out** of the asteroid along the normal between the centres by `a.radius() + ship.radius()`,
  and a pause of `ASTEROID_BOUNCE_CD = 10` frames is set **[G]** (so it does not "shiver"); no damage
  is dealt **[G]**;
* `Ship` gained a `bounce_cd` field (ticked in `Ship.step`); when the centres coincide the push
  direction falls back to `+X` (protection against a division by zero).

## The prototype: knock impulse, collision damage and ship-vs-ship

`battle.py`:

* `SOLID_KNOCK = 24.0` (the impulse, [G]) and `RAM_DAMAGE_MIN = 100` (the `ship_on_hit` threshold, V);
* `Battle.collision_damage(other)` — the `ship_on_hit` rule: returns **1** and plays sound
  `0xE76 + damage/2` (≤ 0xE79) only when `other.damage > 100`, otherwise **0**;
* `_ship_asteroid_collisions` — after the push-out it adds the impulse along the normal and applies
  `collision_damage(asteroid)` (normally 0);
* a new `_ship_ship_collision` — ship ↔ ship (class 1 + class 1 = pixels): the masks are checked, on
  overlap both ships get opposite impulses and the pause; no damage (their "damage" ≤ 40 < 100, V);
* both methods are called from `_frame` after `_advance_asteroids`.

## Checks

`app.py --selftest` grew 69 → **70** with the "hit mask" block, which proves that the mask is what is
actually evaluated:

* a ray through the centre of the frame — a hit;
* a ray through a **transparent gap** in a row of the frame (30 px transparent in a row) — a **miss**,
  even though the old rectangle test calls that same segment a hit;
* a target 900 units away — the 625 early exit (`False`);
* an asteroid is caught by a projectile passing straight through it and is not caught 400 units to the
  side.

Then 70 → **71** → **72** with the "object classes" block:

* `entity_kind` of ship / planet / asteroid / laser / projectile = `ship` / `planet` / `asteroid` /
  `laser` / `missile`;
* `mode_for` routes: `("pixel", "ray", "pixel", None)` for ship ↔ projectile, ship ↔ laser,
  ship ↔ asteroid, laser ↔ laser;
* bounce: an asteroid placed on the ship pushes it out by **201 units**, the crew does not change
  (40 → 40), the pause is set, and a repeated call during the pause does nothing;
* **impulse** — on a second collision (after the pause is reset) the ship's speed changes by 24 units
  per frame;
* **damage** — `collision_damage` gives **1** for an object with `damage = 101`, **0** for
  `damage = 4` and **0** for an asteroid;
* **ship ↔ ship** — the speeds of both change, the crew does not.

The earlier checks stayed green: "hit mask" (a ray through a gap passes by), "effects", "battle
sprites" (asteroids still "deal no damage to ships").

## Simplifications [G]

* in the per-pixel test only the projectile moves (in the game both objects are shifted);
* our objects originally had no "class" field — the mode was derived from the projectile type
  (`laser` → ray, otherwise masks) instead of from `DAT_000c1970` (the table and the `can_collide`
  rule are implemented and verified, but are not yet what battle used at that point);
* the "hit force" of 0x3D140 does not affect damage (damage comes from the weapon record);
* the bounce only pushes the ship out; `FUN_0003d890` also changes the velocities of both objects, and
  ours is a model.

## Remaining work (by priority)

1. **`FUN_0003d890` (bounce)** — locate it in the image through the call table (the decompilation does
   not contain the function; it may be inlined into `melee_entity_collisions`), then replace the
   modelled impulse with the exact formula.
2. **Damage and impulse on a bounce** — the game changes both velocities; we only push out **[G]**. In
   the game a ship hit this way loses crew (`ship_on_hit`), but in the reference tests asteroids "deal
   no damage" — decide what counts as correct and update the test.
3. **Damage from "heavy" projectiles** (`+0x22 > 100`) — our weapon table has none (`melee_weapons`:
   damage 1…21); check whether the game has projectiles with damage > 100.
4. **The object class of our entities** — so that the `can_collide` rule drives battle exactly as in
   the game (at this point the class is inferred from the entity kind).
5. **Effect sets** — `Hit` 7 (the flash at the hit point, which `mask_overlap`/`ray_hit` now return),
   `Ship Explosion` 8, `Explosion 1…5` 9–13, the muzzle (`Chmmr Muzzle Flash`), `ION TRAIL`
   (`ship_ion_trail` 0x46C20); see `docs/melee/effects.md`.
6. **Smooth catalogue scrolling** (`fleet_catalogue_scroll` 0x39510 + `melee_fleet_list_navigate`
   0x39A50) and the `fleet_slot_flash` 0x38C70 flashes; the exact speed is
   `FLEET_SCROLL_ROWS_PER_S = 0.71` (2 px / 80 ms).
7. **Projectile explosions of the remaining races** (see `docs/melee/effects.md`): Chmmr 18/19,
   Harika 40, Pkunk 69, Ploxis 71/73, Kzer-Za 82.
8. `[G]` simplifications of the special weapons (see `docs/melee/weapons.md`); `[U]` items about
   saves (`DIAG`/`QUEU`, loading the game's own saves, the overwrite overlay, ship-record fields
   `+0x21/+0x27/+0x28/+0x2A`).

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\melee_collision.py --selftest   # 23 of 23 (classes and collision routes)
py Tools\game_sim\melee_collision.py --verify     # category table against obj2_full.bin
py Tools\game_sim\app.py --screen battle          # battle: pixel masks, bounce with impulse
py Tools\game_sim\app.py --selftest               # 72 of 72 ("object classes" block)
```
