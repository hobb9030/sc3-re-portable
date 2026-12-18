# Melee Race Objects: Sparks, Zapsats, Flame, Phoenix, Shield and Fighters

The investigation started from a question phrased as "the shot explosions of the remaining races"
(Chmmr 18/19, Harika 40, Pkunk 69, Ploxis 71/73, Kzer-Za 82). Tracing the decompilation showed that
**these six sets have nothing to do with a shot explosion** — they are separate race objects. This
document covers the "shot death effect" mechanism (`obj+0x47`), the nature of each of the six sets, the
Melee entity update layout that ties the whole chain together (frame handler `+0x0C`, pre-frame handler
`+0x10`, hit handler `+0x14`, death handler `+0x18`, lifetime counter `+0x20` — with the correction that
earlier material labelled that counter `+0x08`), the Chmmr laser sparks (set 18) and zapsats (set 19) and
the Kzer-Za fighters (set 82) in detail, and what the prototype implements. Evidence markers: `[V]` —
verified against the EXE/data, `[G]` — estimate/prototype simplification, `[U]` — unknown. Sources:
`SC3_analysis\decomp\sc3_decompiled.c` — `projectile_impact` 0x49AF0 (50582), `weapon_spawn_missile`
0x49DB0, `weapon_spawn_laser` 0x49CC0, `entity_set_sprite_set` 0x3E7E0, `melee_entity_update` 0x44AC0,
`FUN_00044bb0` 0x44BB0, `melee_entity_collisions` 0x44BE0, `ship_update_movement` 0x46FD0, the class
handlers `FUN_0004A460`, `FUN_0004A5E0`, `FUN_0004AE40`, `FUN_0004AF70`, `FUN_0004E1F0`,
`FUN_0004E350`, `FUN_000526F0`, `FUN_00052820`, `FUN_000528C0`, `FUN_00052A90`, `FUN_00052F30`,
`FUN_00053020`, `FUN_00053E90`, `FUN_00053F60`, `FUN_000541C0`, `FUN_000543C0`, `FUN_0004aaa0`
0x4AAA0, `FUN_0004ad80` 0x4AD80, `FUN_0004abe0` 0x4ABE0, `FUN_0004ade0` 0x4ADE0, `FUN_0004a430`
0x4A430; data — the set table `0xC1994` (`melee_sprites.py`). Sprite sheets, sounds and reference
screenshots are **not** published with this repository: that data is regenerated locally from the
reader's own game copy.

## How a projectile gets its "death effect" — and why race explosions do not exist (V)

The effect left at the place where a projectile dies is set by the **object byte `+0x47`** (see the
effects document). In the decompilation that byte is written in only five places:

| location | value | who |
|---|---|---|
| `weapon_spawn_laser` 0x49CC0 | `+0x47 = 7` always | all **lasers** (Arilou 0, Chmmr 1, Vux 22) and the fighter's laser |
| `weapon_spawn_missile` 0x49DB0 | `desc[7]` (byte `+0x1C` of the description), if 0 → **7** | all missiles/projectiles |
| `FUN_00051F80` (Owa) | `7` on a projectile hit | Owa |
| `FUN_000543C0` (Kzer-Za) | `7` on the fighter | Kzer-Za |
| `projectile_impact` 0x49AF0 | **reads** `obj+0x47` | "WEAPON BLAST" |

`projectile_impact` creates the "WEAPON BLAST" object with the set taken from `obj+0x47`; if that set
has `+0x05` (frames) ≥ 2 it enables `entity_play_animation`, otherwise it sets `+0x20 = 1` (labelled
`+0x08` in the earlier material — see the correction below). That is, **for most classes a projectile
simply produces "Hit" 7 on death** (a single flash along the direction of travel), while the "race"
sets 45 / 48 / 58 / 62 / 67 / 81 appear because the handlers of **those** races repaint an
already-flying projectile into their own set (Mycon `FUN_0004D8A0`, Kohr-Ah `FUN_0004F060`, Owa
`FUN_00051F80`, Orz `FUN_00051660`, Chmmr/Kzer-Za — helper functions).

**Conclusion:** there is no list of "shot explosions for the other 20 classes" — they have no set at all
(7 = `Hit`). The corresponding open item of the effects document is closed: there is nothing left to
invent.

## What sets 18, 19, 40, 69, 71, 73 and 82 really are (V)

| set | name | where it is set | what it is |
|---|---|---|---|
| **18** | `Chmmr Laser Ions` | `FUN_0004A460` — the **updater of the Chmmr laser bolt** | sparks along the beam (class 4, 9 frames) |
| **19** | `Chmmr Zapsat` | `FUN_0004AE40` — the death handler of the "CHMMR SPAWN ZAPSATS" emitter | **3 orbital point-defence satellites** (class 4, 2 frames per image) |
| **40** | `Harika Flame` | `FUN_0004E1F0` — the Harika per-frame `+0x2F` | boost flame behind the stern (class 4, 20 frames) |
| 69 | `Pkunk Ship` | `FUN_000526F0`, `FUN_000528C0`, `FUN_00052A90` | the Pkunk "shadows" and "phoenix" (the ship's own sprite) |
| 71 | `Ploxis Ship` | `FUN_00052F30` (shield down), `FUN_00053020` | **the sprite of the Ploxis ship itself** |
| 73 | `Ploxis Shield` | `FUN_00052F30` (shield up) | the ship's sprite **with the shield** |
| **82** | `Urquan Fighter` | `FUN_000543C0` (launch), `FUN_000541C0` ("FIGHTER CRASH") | the Kzer-Za fighter (class 4, 400 frames) |

None of them is a "shot explosion". Details follow, set by set; sets 40, 69, 71 and 73 are covered in
full in `docs/melee/harika-and-pkunk.md` and `docs/melee/shields.md`.

## The Melee entity update layout — and the "`+0x08`" → "`+0x20`" correction (V)

`melee_entity_update` 0x44AC0 is the step of every combat object:

```
if (obj+0x20 == 0) {                  // the lifetime counter has reached zero
    if (obj+0x3F) melee_object_clear_owner(obj);
    obj+0x1C |= 0x10;                 // "dead"
    if (obj+0x18) (*(obj+0x18))(obj); // ← DEATH HANDLER, once
    if (DAT_000c1204) return;
}
if (!(obj+0x1C & 0x10)) {
    if (obj+0x1C & 8) { obj+0x37 = obj+0x2F; obj+0x3B = obj+0x33; }   // "frozen"
    if (obj+0x0C && !(obj+0x1C & 8)) (*(obj+0x0C))(obj);              // ← frame handler
    if (!(obj+0x1C & 0x2000)) { … obj+0x37 += obj+0x27; obj+0x3B += obj+0x2B; }  // movement
    if (obj+0x1C & 0x400) obj+0x20 -= 1;                              // ← the lifetime counter ticks
}
obj+0x1C = (obj+0x1C & 0xEF7F) | 0x800;
```

The object's handlers:

| field | when it is called | meaning |
|---|---|---|
| **`+0x0C`** | every frame | object update (movement, animation, behaviour) |
| **`+0x10`** | every frame, before movement (`FUN_00044bb0`: calls `+0x10`, then `+0x2F = +0x37`, `+0x33 = +0x3B`) | "pre-frame" handler; `+0x2F/+0x33` are the **previous position** |
| **`+0x14`** | on a collision (`melee_entity_collisions` 0x44BE0, on both sides) | hit |
| **`+0x18`** | **once**, when `+0x20` has reached 0 | death/finish |
| **`+0x20`** | — | **lifetime counter** (u16), decremented while flag `0x400` is set |

**Correction.** In the collision, effects, race-object (this document) and Harika material the lifetime
counter was labelled "`+0x08`" — a consequence of the write `*(undefined2 *)(puVar + 8) = N`, where
`puVar` is a pointer to `undefined4`, so index 8 = **byte 0x20**. The values and their meaning ("the
object lives this many frames") are correct everywhere; only the field label was wrong. Correct:
**`+0x20`** is the lifetime counter and `+0x08` is not used in those places.

## Chmmr laser sparks — set 18 (V)

`FUN_0004A5E0` is the Chmmr shot handler (`shipdef+0x37`): it builds the description and calls
`weapon_spawn_laser`, then attaches **its own updater** to the bolt
(`*(code **)(laser + 0x18) = FUN_0004A460`). The updater does this per frame:

1. `def+0x1A` (counter) = `obj+0x23`; it takes the target from `def+0x12`;
2. the distance from the **ship** to the bolt (`coord_delta_wrap_*`, in world units);
3. `melee_rand('\0') / 0x147 < 0x59` → **≈27 % per frame**;
4. **and only if** `0x30FF < dx² + dy²` (the beam has moved further than ≈111 world units / 40 px);
5. a `"CHMMR LASER ION SPOTS"` object is born: **class 4, set 18**, `+0x20 = 9` (frames),
   `+0x22 = 3`, flags `| 0x548`, speed a random `rand % (dist − 0x6F) + 0x70`, direction from the
   ship towards the bolt, updater `FUN_0004A430`.

So the sparks "trail" the bolt outwards from the ship — a visual trail of the laser. The other lasers
(Arilou 0, Vux 22) have no updater.

## Chmmr zapsats — set 19 (V)

The per-frame Chmmr handler (`shipdef+0x2F` = `FUN_0004AF70`) creates a `"CHMMR SPAWN ZAPSATS"`
object and **zeroes** `def+0x2F`, so the handler runs once per ship. That emitter is a fuse:

```
puVar2 = melee_object_new("CHMMR SPAWN ZAPSATS");
puVar2[8]  = 0x10;                     // +0x20 = 16-frame fuse
puVar2[6]  = FUN_0004AE40;             // +0x18 = the emitter's death handler
puVar2[i7] = flags & 3 | 0x548;        // +0x1C
puVar2+0x3F = def;                     // reference to the class record
entity_set_class(puVar2, 0);           // class 0 — a "point"
melee_object_append(puVar2);
*(undefined4 *)(def + 0x2f) = 0;       // ← the handler removes itself
```

`ship_update_movement` 0x46FD0 calls `def+0x2F` **every frame** (`(**(code **)(iVar3 + 0x2f))(obj)`)
while the pointer is non-zero, so **the emitter is created once per ship appearance** (a new ship from
the fleet gets a fresh copy of the record), lives 16 frames and spawns the satellites in its death.

### Birthing the satellites (`FUN_0004AE40`, V)

```
iVar2 = *(int *)(def + 0x12);          // the ship object
iVar8 = 1;
do {
    puVar6 = melee_object_new("CHMMR ZAPSAT");
    *(puVar6 + 0x1F) = 10;             // durability
    bVar5 = (byte)(iVar8 / 3);
    *(puVar6 + 0x22) = 10;             // damage
    *(puVar6 + 0x23) = bVar5;          // starting orbit phase
    pos = ship.pos + polar(bVar5, 0x1000000);   // radius 256 world units
    puVar6[3] = FUN_0004AAA0;          // +0x0C — satellite frame
    puVar6[4] = FUN_0004AD80;          // +0x10
    puVar6[5] = FUN_0004ADD0;          // +0x14 — hit (empty)
    puVar6[6] = FUN_0004ADE0;          // +0x18 — death
    *(puVar6 + 0x1C) = flags & 3 | 0x508;
    *(puVar6 + 0x20) = 2;              // counter
    entity_set_class(puVar6, 4);
    entity_set_sprite_set(puVar6, 0x13);   // set 19 "Chmmr Zapsat"
    melee_object_append(puVar6);
    iVar8 += 0x100;
} while (iVar8 != 0x301);
```

Iterations: `iVar8 = 1, 0x101, 0x201` → `bVar5 = (byte)(iVar8/3)` = **0, 0x55, 0xAB**
(0°, 120°, 240°) — three satellites around a circle. The earlier reading of "8 charges" was wrong:
there are **3** objects, and they are not projectiles but satellites.

### The satellite frame (`FUN_0004AAA0`, V)

* `obj+0x20 += 1` — the counter is **incremented**, not decremented (with flag 0x400 the engine
  subtracts one immediately afterwards → the satellite never dies by itself);
* `entity_next_frame` — the next picture of set 19 (8 frames);
* `obj+0x23 += 4` — the **orbit phase** per frame (a full turn in 64 frames = 2.56 s);
* target point: `ship.pos + polar(phase, 0x1000000)`, and the satellite turns towards it — that is, it
  **orbits the ship** at a radius of 256 world units (≈ 93 px);
* `def+0x29 |= 0x10` — the class record is marked "satellites active".

### Point defence (`FUN_0004AD80` + `FUN_0004ABE0`, V)

`FUN_0004AD80` (the `+0x10` handler) with `obj+0x25 == 0` creates a
"CHMMR SPAWN POINT DEFENSE" object (with `FUN_0004ABE0` in its `+0x18` and the satellite itself in
`+0x43`) and leaves `+0x25` alone; otherwise it just does `+0x25 -= 1`.

`FUN_0004ABE0` (the death of that object, i.e. on the next frame) walks **all** objects and picks:

* `(flags_a | flags_b) & 3 == 3` — opposite sides;
* `!(obj+0x1C & 0x50)` — the target is neither "spent" nor "absorbed";
* `+0x22 ≠ 0` on the target or the candidate — it carries damage (that is, it is a projectile, not an
  effect);
* `dist²(satellite, candidate) < 0x24001` → a **radius of 384 world units** (≈ 140 px);
* among the qualifying ones — the one with the **lowest durability** `+0x1F`, ties broken by distance.

The chosen target is hit with a laser: `weapon_spawn_laser` with the velocity vector "towards the
target" (`local_40 = target.x − satellite.x`, `local_3C = …y`), colour `desc+0x15 = 0x4D`, class 2
(a line), damage 1 — so the beam reaches the projectile effectively within one frame. After the salvo
the satellite is set to `+0x25 = 2` (a 2-frame pause → one salvo every **3** frames).

`FUN_0004ADE0` (the satellite's death) clears the flags `def+0x29 |= 0x10` / `def+0x2A |= 0x20`, sets
`+0x20 = 4`, `+0x23 = 1`, zeroes `+0x25` and `+0x18/+0x10/+0x14`, and moves the object to class 0 with
the simple handler `FUN_0004A430` (animation driven by `+0x23`/`+0x25`) — the satellite's "remains"
still blink for 4 frames.

## Harika flame — set 40 (V)

`FUN_0004E1F0` is the Harika per-frame `+0x2F` (class 7):

* it fires on input bit **0x10** (`def+0x17`) and while `def+0x1A == 0`;
* if `def+0x2D` (energy) is negative it merely calls `ship_add_energy(0)`;
* otherwise, if **crew > 1**: crew `−1`, `def+0x17 &= 0x3F`, `def+0x1A = 7` (a 7-frame pause),
  **temporarily** sets `def+0x1E = 0x0C` (acceleration 12) and `def+0x1D = 0x48` (speed 72), calls
  `ship_apply_thrust`, then restores the old values — this is a **dash** with a sharp acceleration;
* it looks among the objects for its own flame (`entity_get_sprite_set_idx == 0x28` and the same side);
  if not found it creates `"Harika Flame"`: class 4, **set 40**, flags `| 0x540`, copies the ship's
  position/velocity, and the updater `FUN_0004E350` **keeps the flame at the stern** (it rewrites the
  coordinates and the angle from the ship);
* `+0x20 = 0x14` (20 frames of life), sound `def+0x54`.

Full detail in `docs/melee/harika-and-pkunk.md`.

## Pkunk "shadows" and "phoenix" — set 69 (V)

`FUN_00052A90` is the Pkunk per-frame `+0x2F` (class 16) in "phoenix" mode:

* on input bit **0x08** with probability `rand / 0x147 < 0x33` (**≈16 %**) it spawns a
  `"PKUNK PHOENIX"` object (class 0, `+0x20 = 1`, updater `FUN_00052820`) and inserts it at the head of
  the object list;
* the transition into "phoenix": `play_sfx(0xEAD)`, `+0x20 = 0x0C` (12), `entity_set_class(obj, 0)`,
  flags `| 0x460`, then **4 times** calls `FUN_000528C0`, each time rotating `obj+0x1E` by
  `+0x20, +0x60, +0xA0, +0xE0` (45°, 135°, 225°, 315°);
* `FUN_000528C0` spawns `"PKUNK SHADOW"` — an object of **class 3** (line/circle), **set 69**,
  `entity_set_color(0x13)`, `+0x20 = 1`, and places it behind the ship
  (`(obj+0x20 − 1) · 0x50` = 80 units per step) with the updater `FUN_000528C0` + `FUN_00052880`
  (colour +1 per frame up to 0x1D);
* when `+0x20` reaches 1 — `entity_set_class(obj, 4)`, **set 69**, flags `& 0xFB9F`,
  `melee_draw_player_crew_bar(...)` — the ship "comes back" as the phoenix sprite.

So 69 is the sprite of the **ship itself** in the phoenix state plus its shadows. Full detail in
`docs/melee/harika-and-pkunk.md`.

## Ploxis shield — sets 71 and 73 (V)

`FUN_00052F30` is the Ploxis per-frame `+0x2F` (class 17):

* on bit **0x10** with `def+0x1A % 6 == 0` it spends **2 energy**; if the shield was down it sets
  `def+0x1A = def+0x27` (**shield duration**, record field `+0x27`) and plays sound `def+0x54`;
* `def+0x1A == 0` → **set 71** `Ploxis Ship`, `obj+0x20 = 1`; otherwise → **set 73**
  `Ploxis Shield`, `def+0x19 = 1`, `obj+0x20 = 2`;
* while `obj+0x20 > 2` — `ship_add_energy(2 − obj+0x20)` (**the shield charges energy**, one unit per
  absorbed unit) and sound `def+0x56`.

`FUN_00053020` is the hit handler (`obj+0x14`) with the shield up: if the projectile carries damage
(`+0x22 ≠ 0`) and the **damage ≤ the ship's current energy** (`def+0x2D`), the shield **absorbs** and
**reflects** the projectile: `obj+0x20 += damage`, the projectile's angle and velocity vector are
rotated by `−0x80` (180°), the side flag `+0x1C ^= 3`, `+0x43 = 0`; if the damage exceeds the energy
the shield collapses (`+0x20 = 1`, set 71), the damage is reduced by the remaining energy
(`def+0x2D = 0`) and `ship_on_hit` is called (exactly the collision-document rule:
`100 < other.+0x22`). Full detail in `docs/melee/shields.md`.

## Kzer-Za fighters — set 82 (V)

**Launch** — `FUN_000543C0` (this is `shipdef+0x33` of class 20): `n = (crew > 2) + 1`, that is
**2 fighters** if the crew is greater than 2 and one otherwise. For each one: `ship_add_crew(-1)`, an
`"URQUAN FIGHTER"` object — durability `+0x1F = 1`, damage `+0x22 = 0` (**ramming does not remove
crew**), `+0x25 = 7`, flags `| 0x4508`, `+0x20 = 400` (frames of life), class 4, **set 82**, handlers
`FUN_00053F60` (frame) / 0 (`+0x14`) / `FUN_000541C0` (hit), `+0x47 = 7`, speed
`vec_set_polar(…, 0x400000, …)` = **64** units/frame, starting angles ±0x20 off the heading.

**Flight** — `FUN_00053F60`: `def+0x27 += 1` (a counter of live fighters); if less than 7 frames of
life remain — return; otherwise it steers the fighter at the enemy ship (`def+0x12`), computing the
angle in steps of `>>4`, "wanders" by ±0xF00000 (15 units) and evades through `FUN_00049660`; when
`dist² < 0x14400` (**288** units) and `+0x25 == 0` — it sets `+0x10 = FUN_00053E90`.

**Attack** — `FUN_00053E90`: `weapon_spawn_laser` (speed `0x1800000` = **384**, muzzle offset 4,
colour `0x0E`, damage 1), `+0x10 = 0`, `+0x25 = 8`, sound `0xEC5`.

**Being shot down** — `FUN_000541C0`: if the striker's `+0x22 < 0x65` — an ordinary
`projectile_impact`; if it is **≥ 0x65** — a copy `"FIGHTER CRASH"` is born with set **82**, flags
`& 0xF7DF | 0x20`, a speed reflected sideways/backwards (`±0x40` off the angle) and sound `0xE76`.
Then, if the fighter has the "took a hit" bit (0x10) set: `+0x1F = 0`, `+0x20 = 0`, flag `| 0x40` and
**`def+0x27 -= 1`** (the "how many fighters are in the air" counter).

## Prototype — race objects, sparks and fighters (N74, V)

**`battle.py`:**

* constants `CHMMR_CLASS = 1`, `CHMMR_ION_SET = 18`, `CHMMR_ION_FRAMES = 9`,
  `CHMMR_ION_CHANCE = (89, 327)`, `CHMMR_ION_MIN_DIST2 = 0x30FF`; `KZER_ZA_CLASS = 20`,
  `FIGHTER_SET = 82`, `FIGHTER_LIFE = 400`, `FIGHTER_SPEED = 64.0`,
  `FIGHTER_ATTACK_DIST = 288.0`, `FIGHTER_LASER_SPEED = 384.0`, `FIGHTER_LASER_CD = 8`,
  `FIGHTER_LASER_COLOR = 0x0E`, `FIGHTER_MUZZLE = 4.0`, `FIGHTER_LAUNCH_OFFSET = 40.0 [G]`,
  `FIGHTER_CRASH_DAMAGE = 0x65`, `FIGHTER_CRASH_FRAMES = 4 [G]`;
* **`Battle.spawn_laser_ions(shot)`** — checks that this is a Chmmr laser (`shot.cls == 1`), that the
  beam has moved further than 111 units from the ship, rolls the "27 %" and places a set-18 `Effect`
  (9 frames) at a random point of the "ship → bolt" segment; it is called from `_advance_shots`;
* the **`Fighter`** class — a sprite object (set 82, 64 directions, `entity_kind = "missile"`, object
  class 4), fields `hp = 1`, `life = 400`, `cd`;
* **`Battle.spawn_fighters(ship)`** — 1–2 fighters, 1 crew each, starting angles ±45°;
  **`_advance_fighters()`** — chase the enemy ship, laser closer than 288 units with an 8-frame pause
  (sound 0xEC5), removal after 400 frames; **`_shot_vs_fighters(shot)`** — a frame-mask hit
  (class 4 ↔ 4 → pixels), death with a `Hit` 7 flash + set 82, and at damage `≥ 0x65` a
  "FIGHTER CRASH" (4 frames instead of 1);
* the Kzer-Za special weapon (`_apply_special`, `kind == "fighter"`) now **launches fighters** instead
  of "one projectile" (the previous `[G]` stub described in `docs/melee/weapons.md`);
* fighters were added to `_set_view`, `_frame` and `draw` (the common depth order);
* the module header has a new section, "Race objects, not shot explosions".

**Fixed:** `MUZZLE_SETS = (17, 18)` was wrong — the second "muzzle" set is **64** (`Orz Muzzle
Flash`), and 18 is the laser sparks (the effects document already counted it that way; the constant
was dead).

**Checks.** `app.py --selftest` 72 → **73**, a new "race objects" block: sparks (11 out of 60 attempts,
set 18, 9 frames; none at close range, none for Vux), fighters (2, crew 10 → 8, set 82, life 400),
the fighter laser (384 / damage 1 / colour 0x0E), being shot down (flash 7 + 82) and a 101-damage ram
("FIGHTER CRASH" 4 frames). Live run: 400 frames of Kzer-Za against Human — 2.21 ms/frame; Chmmr
during 30 frames of bolt flight produces 3 sparks.

## Prototype — zapsats (N77, V)

**`battle.py`:**

* constants `ZAPSAT_SET = 19`, `ZAPSAT_COUNT = 3`, `ZAPSAT_ANGLES = (0x00, 0x55, 0xAB)`,
  `ZAPSAT_FUSE = 0x10` (16), `ZAPSAT_ORBIT_R = 256.0`, `ZAPSAT_ORBIT_STEP = 4`,
  `ZAPSAT_RANGE2 = 0x24001` (384 units), `ZAPSAT_COOLDOWN = 2`, `ZAPSAT_LASER_COLOR = 0x4D`;
* `Ship` has `zapsat_fuse` (16 only for class 1, Chmmr), decremented in `_frame`, and on zero →
  `spawn_zapsats`;
* the **`Zapsat`** class — a satellite object: `owner`, `phase`, `cd`, set 19, object class 4;
* **`Battle.spawn_zapsats(ship)`** — 3 satellites at angles 0/0x55/0xAB;
* **`Battle._zapsats_tick()`** — phase `+4` per frame, position on the orbit of radius 256, animation
  of the set-19 frames, the `cd` pause and the point-defence call; the satellites leave together with
  the ship `[G]`;
* **`Battle._zapsat_point_defense(z)`** — picks the enemy projectile with the lowest durability within
  384 units, removes one durability point, removes the projectile at zero, draws a `Hit` 7 flash and
  the race's projectile explosion; sets `cd = 2` (one salvo every 3 frames);
* `_set_view` and `draw` include the satellites (set 19 is drawn by the frame direction);
* the module header section about race objects mentions the zapsats.

**Checks.** `app.py --selftest` 75 → **76**, a new "zapsats" block: a 16-frame fuse → 3 satellites of
set 19, the orbit (radius **256**, phase **+4**), defence (an enemy projectile 100 units away is shot
down, pause **2**), a tough projectile (hp 5 → 4), own and distant (700 units) ones are untouched, the
satellites disappear together with the ship, and non-Chmmr ships have no fuse.

## Simplifications [G]

* **The point-defence beam is not drawn**: in the game it is created as a laser object that reaches
  the target within a frame; in the prototype the durability is removed immediately and only the
  result is visible.
* **The salvo sound** is `0xEC5` (as for the fighter's shot); in the game the beam has its own sound
  `[G]`.
* **Satellite death** (`FUN_0004ADE0`, 4 frames of "remains") is not modelled: the satellites simply
  disappear together with the ship.
* **The flag `def+0x29 |= 0x10`** ("satellites active") is not needed: the ship → satellites link is
  kept in the prototype's `owner` field.
* **`obj+0x25`** ticks down in the game and overflows after 128 frames; in the prototype it is a plain
  3-frame pause counter.

## What remains

1. **The `SPECIALS` model for the zapsat emitter**: the emitter hangs on `shipdef+0x2F`
   (`FUN_0004AF70`), that is it is the ship's permanent "equipment" rather than the player's special
   weapon, so the prototype needs an "emitter object" concept.
2. `FUN_0003d890` — the exact bounce formula (absent from the decompilation, [U]).
3. The exact fleet-catalogue scroll speed (0.71 rows/s).
4. `[G]` simplifications of the special weapons (see `docs/melee/weapons.md`); `[U]` around the save
   files.

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\app.py --screen battle     # battle: Chmmr sparks and zapsats, fighters, explosions
py Tools\game_sim\app.py --selftest          # 76 of 76 (race objects and zapsats blocks)
py Tools\game_sim\melee_sprites.py           # set table (18/19/40/69/71/73/82)
```
