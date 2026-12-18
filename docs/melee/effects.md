# Melee Effects: Impact Flashes, Ship Explosions, Muzzles and Race Shot Deaths

This document dissects the **effect sets of the battle scene** and the code that spawns them: the flash
at the impact point (`Hit` 7), the death of a ship (`Ship Explosion` 8 plus the `Explosion 1…5`
debris sets 9…13 picked through the table `0xC2DA8`), the rubble of an asteroid (`Asteroid
Explosion` 5), the muzzle flashes of individual races (`Chmmr Muzzle Flash` 17, `Orz Muzzle Flash` 64),
the ion trail left by a warp, and the race-specific death sets of projectiles (Human 45, Kohr-Ah 48,
Mycon 58, Orz 62, Owa 67, Urquan 81). The pipeline itself is `projectile_impact` 0x49AF0: the
projectile takes damage, plays `0xE76 + damage/2`, fades out (`flags |= 0xC0`) and leaves a `WEAPON
BLAST` in the sprite set stored in **`shot+0x47`** — which is also how a projectile killed by another
projectile (`WEAPON BLAST` = shot against shot) looks. Evidence markers: `[V]` — verified against the
EXE/data, `[G]` — an estimate or simplification of the prototype, `[U]` — unknown. Source of the
evidence: the decompiled EXE (`projectile_impact` 0x49AF0, `weapon_spawn_missile` 0x49DB0,
`weapon_spawn_laser` 0x49CC0, `ship_start_explosion` 0x47670, `ship_spawn_explosion` 0x472A0,
`ship_death_sequence` 0x47490, `entity_play_animation` 0x47270, `ship_ion_trail` 0x46C20,
`ship_warp_update` 0x46D60, `FUN_00050800` 0x50800) and the data — the sprite-set table `0xC1994` and
the table `0xC2DA8` inside `obj2_full.bin`. Sprite sheets, sounds and reference screenshots are not
published with this repository: the decompiled EXE, the data files, the sprite sets and the audio are
all regenerated locally from the reader's own game copy.

## The effect sprite sets (V)

Out of the table of 93 sprite sets (see `docs/melee/scene.md`):

| set | name | `spf` | frames | image | where it is used |
|---|---|---|---|---|---|
| **1** | `Point Object` | 1 | 1 | `STAR001#9` 6×6 | ion-trail dot (`entity_set_class(obj,1)`) |
| **7** | **`Hit`** | **64** | 1 | `STAR001#0xB1` 22×18 | **impact flash** — the frame follows the projectile's direction |
| **8** | `Ship Explosion` | 1 | 9 | `STAR001#0xF1` 6×6… | ship explosion (large clumps, animated) |
| **9** | `Explosion 1` | 1 | 10 | `STAR100#0` 7×6 | explosion debris |
| **10** | `Explosion 2` | 1 | 10 | `STAR100#0x0A` 11×10 | explosion debris |
| **11** | `Explosion 3` | 1 | 10 | `STAR100#0x14` 19×20 | explosion debris |
| **12** | `Explosion 4` | 1 | 10 | `STAR100#0x1E` 8×7 | explosion debris |
| **13** | `Explosion 5` | 1 | 20 | `STAR100#0x28` 11×12 | explosion debris |
| 17 | `Chmmr Muzzle Flash` | 64 | 1 | `STAR002#0x40` 6×17 | the Chmmr "muzzle" (see `docs/melee/weapons.md`) |
| 18 | `Chmmr Laser Ions` | 1 | 9 | `STAR002#0x80` 12×18 | Chmmr laser trail |

The table **`0xC2DA8`** (5 bytes) = **[9, 10, 11, 12, 13]** — `ship_spawn_explosion` takes the set of
the next explosion piece from it (randomly, `rand % 5`).

## The impact pipeline: `projectile_impact` 0x49AF0 (V)

```
1. entity_take_damage(target, damage)       — damage = projectile+0x22
2. sound: 0xE76 + damage/2, never above 0xE79 — `play_sfx`
3. the projectile fades out: flags |= 0xC0    — (class 2 — a laser — is removed outright)
4. a "WEAPON BLAST" object is created:
      class 4 (projectile-effect), position = the impact point,
      sprite set = projectile+0x47, frame by the projectile's angle (`+0x1E`),
      if the set has ≥ 2 frames → `entity_play_animation` (animation),
      otherwise a static frame;  lifetime = `+0x08` frames
```

The key field is **`projectile+0x47`**: on a projectile it is taken from the shot description
(`weapon_spawn_missile`: `desc[7]`, and if that is 0 — **7**); `weapon_spawn_laser` writes
`+0x47 = 7` unconditionally. So **the impact flash is always the `Hit` set (7)**, and the frame is
chosen by the projectile's direction (`Hit` has 64 directions) — with the same `−0x80` shift as the
projectile sprites themselves (`docs/melee/scene.md`).

## `WEAPON BLAST` — projectile against projectile (V)

`projectile_impact` 0x49AF0 together with `FUN_00051f80`/`FUN_00051660` shows the same scheme: if a
projectile's `+0x1F` (durability) reaches 0 when it meets another projectile, it fades out
(`flags |= 0xC0`), sound `0xE76 + damage/2` (≤ `0xE79`) plays and a `WEAPON BLAST` is created at the
meeting point with the set from **`projectile+0x47`**, animated (`entity_play_animation`). This is
exactly how the Human point defence works: its laser removes one point of durability from the incoming
projectile and a `WEAPON BLAST` flashes in its place.

## The ship explosion: start (V, `ship_start_explosion` 0x47670)

```
music_stop(-2); the "other" ship loses flag 2, ours gains it;
energy → 0 (ship_add_energy(−energy));
obj+0x20 = 0x24 (36)            — death timer in frames
obj+0x0C = ship_spawn_explosion — per-frame handler
obj+0x18 = ship_death_sequence  — end handler
flags: (+0x1C & 0xFB AF) | 0x440;  speed → 0 (vec_zero)
play_sfx(0xE7A)
```

## The ship explosion: the per-frame profile (V, `ship_spawn_explosion` 0x472A0)

The handler computes `elapsed = 0x24 − obj+0x20` and spawns:

| elapsed frames | pieces per frame |
|---|---|
| 0…2 | **1** |
| 3…5 | **2** |
| 6…14 | **3** |
| **15** | **0** — and `entity_set_class(obj, 0)`: the ship **stops being drawn** |
| 16…17 | **3** |
| 18…19 | **2** |
| 20…24 | **1** |
| **25** | **0** — the handler is removed (`+0x0C = 0`) |
| > 25 | 3 (per the code), but the handler is already gone |

So the death profile spans **26 frames (0…25)** and produces 1·3 + 2·3 + 3·9 + 3·2 + 2·2 + 1·5 =
**51 pieces** over frames 0…24. After that
`ship_death_sequence` 0x47490 waits another `12 + duration of the death sound` frames and only then
calls `melee_launch_next_ship` (the next ship of the fleet) or declares victory.

Every piece is an `EXPLOSION` object:

```
class 4; set = 0xC2DA8[rand % 5]  → `Explosion 1…5` (9…13);
position = ship + offset (radius rand%8·10, in 2/3 of the cases +0x20) at a random angle;
speed = rand%5·10 at a random angle;  +0x08 = 9 frames of lifetime;
handler — entity_play_animation (the frame changes on timer +0x23)
```

Overall a death produces about **30+ pieces**; the ship disappears on frame 15, and
`ship_death_sequence` waits `0x0C + the duration of the death sound` frames before handing over to the
next ship of the fleet — or announcing victory.

## Asteroid rubble: set 5 (V, `FUN_00050800` 0x50800)

When an asteroid dies one object is created — **`ASTEROID RUBBLE`**: class 4, set **5
`Asteroid Explosion`**, `+0x08 = 5` frames, `entity_play_animation`; position = the asteroid's
position.

## Muzzles: Chmmr and Orz (V)

In the table of 93 sets some sets belong to a particular race:

| set | name | `spf` | frames | where it is enabled |
|---|---|---|---|---|
| **17** | **`Chmmr Muzzle Flash`** | 64 | 1 | the Chmmr handler `FUN_0004A720`, when firing a **laser** |
| 18 | `Chmmr Laser Ions` | 1 | 9 | same place (the Chmmr laser trail) |
| **64** | **`Orz Muzzle Flash`** | 1 | 4 | the Orz handler, when firing a **projectile** |
| 5 | `Asteroid Explosion` | 1 | 5 | `FUN_00050800` — the `ASTEROID RUBBLE` object |
| 45 | `Human Missile Explosion` | 1 | 8 | the Human missile handler |
| 58 | `Mycon Explosion` | 1 | 8 | the Mycon handler |
| 62 | `Orz Shell Explosion` | 1 | 6 | the Orz handler |
| 81 | `Urquan Blast` | 1 | 8 | the Kzer-Za handler |

**Chmmr** (`FUN_0004A720`, around line 51293):

```
if the ship has the "fire" bit this frame (obj+0x17 & 8):
    a "CHMMR MUZZLE FLASH" object is created only if
    the last created object is a projectile (melee_object_last):
      * it is not the ship itself, * same side (flags & 3),
      * the projectile carries flag 8,  * its class = 2 (laser),
      * shipdef+0x1A & 1 == 0 (no "second" mode)
    the object: set 0x11 = 17, class 4, +0x08 = 1 (lives 1 frame),
            position = ship +0x37/+0x3B, angle = the ship's angle
```

**Orz** (around line 57449): the same "fire + last object on the same side" condition, but the
projectile's class must be **4** (an ordinary projectile) — and the `ORZ MUZZLE FLASH` object gets set
**0x40 = 64**, `+0x08 = 4` (4 frames). Its position is computed from the **projectile's** position
(shifted 8 units back along the course and 76 units forward — effectively "at the muzzle").

The result: a muzzle is not a general effect but **the flash of one specific race inside its own fire
handler** — Chmmr on a laser, Orz on a projectile. As mentioned above, **`WEAPON BLAST`** (53609) is
*not* a muzzle: it is the explosion of a projectile against a projectile.

## The ion trail (V, `ship_ion_trail` 0x46C20 + `ship_warp_update` 0x46D60)

`ship_warp_update` (a ship's warp) installs `ship_ion_trail` as the handler of the new object:

```
if the ship has flag 4 (alive):
    an "ION TRAIL" is created: class 1 (sprite → set `Point Object` 1),
    position = ship position − offset aft (the "bottom" frame, entity_sprite_bottom_offset),
    colour = 0x12 (`entity_set_color`), lifetime 1 frame, flag |= 8
otherwise (this is the trail itself):
    colour += 1, while < 0x1E → the dot "fades" into the background
```

So the trail is a chain of dots in colours **0x12 → 0x1E** that appears during a warp/phase.

## Race-specific shot effects (V)

Out of the table of 93 sets (the set names say whose they are):

| set | name | `spf` | frames | image |
|---|---|---|---|---|
| 17 | `Chmmr Muzzle Flash` | 64 | 1 | `STAR002#0x40` |
| **18** | **`Chmmr Laser Ions`** | 1 | 9 | `STAR002#0x80` |
| 19 | `Chmmr Zapsat` | 1 | 8 | `STAR002#0x89` |
| 40 | `Harika Flame` | 64 | 1 | `STAR020#0x80` |
| **45** | **`Human Missile Explosion`** | 1 | 8 | `STAR003#0x80` |
| **48** | **`Kohrah Buzzsaw Splinter`** | 1 | 6 | `STAR010#0x43` |
| **58** | **`Mycon Explosion`** | 1 | 8 | `STAR004#0x4A` |
| 61 | `Orz Marine` | 1 | 2 | `STAR008#0x86` |
| **62** | **`Orz Shell Explosion`** | 1 | 6 | `STAR008#0x80` |
| 63 | `Orz Turret` | 64 | 1 | `STAR008#0x88` |
| 64 | `Orz Muzzle Flash` | 1 | 4 | `STAR008#0xC8` |
| **67** | **`Owa Warhead`** | 64 | 1 | `STAR023#0x40` |
| 69 | `Pkunk Ship` (Phoenix) | 64 | 1 | `STAR012#0` |
| 71 | `Ploxis Ship` | 64 | 1 | `STAR024#0` |
| 73 | `Ploxis Shield` | 64 | 1 | `STAR024#0x80` |
| **81** | **`Urquan Blast`** | 1 | 8 | `STAR005#0x80` |
| 82 | `Urquan Fighter` | 64 | 1 | `STAR005#0x88` |

The ship classes and their fire handlers are already indexed in `melee_weapons.py` (`+0x37`): Human —
9, Kohr-Ah — 10, Mycon — 13, Orz — 14, Owa — 15, Kzer-Za — 20, Harika — 7, Chmmr — 1.

The general pipeline is the one described above (`projectile_impact` 0x49AF0): on a hit the projectile
fades out (`flags |= 0xC0`) and a `WEAPON BLAST` with the set from **`projectile+0x47`** is born at the
impact point (by default `desc[7]`, and if that is 0 — **7 `Hit`**). For some races **their own**
projectile upgrade runs inside their handler — the projectile either receives the race's set
immediately or turns into it at the end:

* **Mycon** (`FUN_0004d8a0` / `FUN_00050220`): after a hit the object is repainted into set
  **0x3A = 58 `Mycon Explosion`**, frames `+0x08 = (force·8+9)/10·2−1`, and the handler `FUN_0004d860`
  cycles the frames — i.e. the plasma ball **bursts into clumps**;
* **Orz** (`FUN_00051660`): projectiles/turrets use sets **61 `Orz Marine`**, **63 `Orz Turret`**,
  **64 `Orz Muzzle Flash`**; the shell (`Shell`) on detonation — **62 `Orz Shell Explosion`**
  (6 frames);
* **Chmmr** (`FUN_0004a460`, `FUN_0004ae40`): the laser trail — **18 `Chmmr Laser Ions`** (9 frames),
  the "zap" special weapon — **19 `Chmmr Zapsat`** (8 frames);
* **Kohr-Ah** (`FUN_0004f060`): a buzzsaw on detonation becomes an object with set
  **0x30 = 48 `Kohrah Buzzsaw Splinter`**, `+0x08 = 5` frames;
* **Owa** (`FUN_00051f80` — this is **its** handler `0x051F80` from `melee_weapons.py`): set
  **67 `Owa Warhead`** (64 directions) is assigned right in the handler;
* **Harika** (`FUN_0004e1f0`): the flame — **40 `Harika Flame`** (64 directions);
* **Kzer-Za** (`FUN_000541c0`, `FUN_000543c0`): **81 `Urquan Blast`** (8 frames) and
  **82 `Urquan Fighter`** (64 directions) — the fighter.

The full "class → set" correspondence is spread over dozens of functions (most handlers carry no set at
all — the effect is assigned by the **projectile updater**, which is not always visible in the
decompilation as a separate function), so the table above rests on the **set name and frame counts**
rather than on a trace of every call site.

## Prototype: effect objects, impact flashes, explosions, the ion trail

`battle.py`:

* a new class **`Effect(WorldObject)`** — a scene effect: sprite set, frame (by direction for sets with
  64 `spf`), frame timer, lifetime, optional colour (for trail dots) and fade; `picture()`/`step()`;
  `Battle.effects` — the list, ticked in `_advance_effects`, drawn **in the common depth order** of the
  scene;
* the **impact flash** `Battle.spawn_hit(x, y, angle)` — set **`HIT_SET = 7`**, frame by the
  projectile's angle (`angle − 0x80`), 2 frames of life; called from `_advance_shots` at the **impact
  point the mask returned** (see `docs/melee/collision.md`) — for a ship and for an asteroid;
* the **explosion** `Battle.spawn_explosion(x, y, count)` — pieces from **`EXPLOSION_SETS` (9…13)**,
  scatter with radius `rand%8·10 (+0x20)`, speed `rand%5·10`, lifetime **9** frames; on a ship's death
  — 12 pieces plus one object of set **`SHIP_EXPLOSION_SET = 8`** (9 frames); on an asteroid's death —
  3 pieces;
* the **ion trail** `Battle.spawn_warp_trail(ship)` — dots of set 1 in colour
  **`ION_TRAIL_COLOR = 0x12`** behind the stern, fading by +1 per frame; called for the `teleport`
  special weapon (Orz) and `phase` (Utwig) — what `ship_warp_update` 0x46D60 does in the game;
* `_ship_destroyed` now spawns an explosion (before, it only played sounds).

## Prototype: muzzle flashes, the per-frame explosion profile, asteroid rubble

`battle.py`:

* **muzzle** — `Battle.spawn_muzzle(ship, set_id)`: a flash at the ship's **nose** (position = centre +
  heading·(half the frame length + 20)), angle = the ship's heading; the tables
  `MUZZLE_BY_CLASS = {1: 17, 14: 64}` (Chmmr → `Chmmr Muzzle Flash`, Orz → `Orz Muzzle Flash`) and
  `MUZZLE_CLASS_EXPECT = {1: True, 14: False}` (Chmmr only with a **laser**, Orz with a
  **projectile**); called from `_spawn_shot` when firing (not for special weapons); lifetime **1**
  frame for Chmmr, **4** for Orz (matching `+0x08` in the game);
* **the explosion profile** — `Battle.explosion_count(frame)` from the table
  `EXPLOSION_PROFILE = ((0,3,1),(3,6,2),(6,15,3),(15,16,0),(16,18,3),(18,20,2),(20,25,1),(25,26,0))`,
  plus `Battle.wrecks` (a dying ship: frame counter, "hidden" flag) and `_advance_wrecks()`: 1…3
  pieces per frame, the ship stops being drawn on frame **15**, the record is dropped after
  `WRECK_END + WRECK_LINGER = 25 + 12`; the dying ship is drawn in the common depth order as a
  "wreck";
* **asteroid** — instead of three `Explosion` pieces there is now one object of set
  **`ASTEROID_EXPLOSION_SET = 5`** for **5** frames (`ASTEROID RUBBLE`, V);
* `_ship_destroyed` no longer spawns 12 pieces at once: it creates a `wreck` (the per-frame profile)
  and keeps a large `Ship Explosion` 8 clump at the centre **[U]** — no direct call to set 8 was found
  in the decompilation; the name and the 9 frames fit.

## Prototype: race shot-death sets and `WEAPON BLAST`

`battle.py`:

* `Shot.cls` — the class of the owner ship (set in `_spawn_shot`);
* the **table of race explosions** `SHOT_DEATH_SET = {9: 45, 10: 48, 13: 58, 14: 62, 15: 67, 20: 81}`
  — Human `Human Missile Explosion` (8 frames), Kohr-Ah `Kohrah Buzzsaw Splinter` (6), Mycon
  `Mycon Explosion` (8), Orz `Orz Shell Explosion` (6), Owa `Owa Warhead` (1), Kzer-Za
  `Urquan Blast` (8);
* `Battle.spawn_shot_death(shot)` — the effect of the race's set at the point where the projectile
  dies (frame by direction, lifetime = the set's frame count, animation frame by frame);
* it is called **on a hit** (together with the general `Hit` 7 flash), **on lifetime expiry** and
  **when shot down by point defence** — i.e. the Human `WEAPON BLAST` is now visible.

## Checks

`app.py --selftest` grew 70 → **71** with the "effects" block:

* the flash — set 7, 2 frames, fades out;
* the explosion — 6 pieces from sets 9…13, 9 frames each, they scatter;
* a ship's death — `Ship Explosion` (8) plus exactly 12 `Explosion` pieces;
* the ion trail — 5 dots of colour 0x12, over 5 frames the colour goes 0x12→0x17, 10 frames of life;
* the effect is visible in a battle frame (comparing a frame with and without the effect — 10 px
  difference in a ±30 px window).

A live run (`seed=3`, 41 frames to victory, 2.6 ms per frame): 12 `Hit` flashes, 1 `Ship Explosion`,
12 `Explosion` pieces, 23 effects at the peak — no leak.

Then the same 71 with the extended "effects" block:

* death — `Ship Explosion` on the death frame, the profile gives `1 / 3 / 0 / 0` pieces on frames
  `0 / 6 / 15 / 25`, **51** pieces over 26 frames in total, the wreck is hidden;
* the muzzle — Chmmr (`cls 1`) yields exactly set **17**, Orz (`cls 14`) exactly **64**;
* "asteroid shards" — when an asteroid dies set **5** appears and the asteroid count drops to 4.

And still 71 with the "race explosions" item: for classes 9 / 13 / 14 / 20 the projectile after firing
yields exactly set **45 / 58 / 62 / 81**.

## Simplifications [G]

* explosion pieces are spawned **in a batch** (12 at once) rather than 1…3 per frame with the 0…25
  frame profile; the ship disappears immediately instead of on frame 15 (visually the pieces replace
  it). Both points were then fixed: the per-frame profile and the hidden wreck are implemented;
* piece offsets/speeds use the same formulas (`rand%8·10 + 0x20`, `rand%5·10`), but with the
  prototype's RNG instead of `melee_rand`;
* the muzzle (`Chmmr Muzzle Flash` 17 / `Laser Ions` 18) is not a general effect: in the game it is
  enabled only inside the Chmmr/Orz handlers (`melee_object_new("CHMMR MUZZLE FLASH")`), and the
  prototype reproduces just those two races;
* `Hit`/`Explosion` are drawn in the view's screen scale (in the game they also go through the common
  blit);
* the race table covers six races with unambiguous set names; for the other classes (Arilou, Chmmr,
  Clairconctlar, Colony, Doog, Exquivan, Harika, Herald, K'tang, LK, Pkunk, Ploxis, Spathi, Syreen,
  the Kzer-Za fighter, Utwig, Vux, Vyro-Ingo, Xchagger) a projectile explosion is not drawn — in the
  game their sets (`Chmmr Laser Ions` 18, `Harika Flame` 40, `Urquan Fighter` 82 and so on) are
  enabled inside the handlers of the specific weapon types;
* `WEAPON BLAST` uses the `Hit` set 7 (as `desc[7]` by default), without checking `+0x47` on each
  projectile;
* race sets with 64 directions (Owa 67, Harika 40, Kzer-Za 82) are drawn as one frame by the
  projectile's direction — they have no animation in the game either.

## Remaining work (by priority)

1. **Exact projectile handlers** for the other races (`FUN_0004xxx`) — so that an explosion appears for
   all 27 classes, not for six. `CHMMR MUZZLE FLASH` (line 51300), `ORZ MUZZLE FLASH` (57456) and
   `WEAPON BLAST` (53609) are the entry points; the remaining sets (`Chmmr Laser Ions` 18,
   `Human Missile Explosion` 45, `Mycon Explosion` 58, `Orz Shell Explosion` 62, `Urquan Blast` 81)
   are enabled inside their own fire/hit handlers (see `docs/melee/weapons.md`).
2. **Smooth fleet catalogue scrolling** (`fleet_catalogue_scroll` 0x39510 + `melee_fleet_list_navigate`
   0x39A50) and the `fleet_slot_flash` 0x38C70 flashes.
3. **The object class of the prototype entities** (`+0x4B`) for the `can_collide` rule (see
   `docs/melee/collision.md`); `[G]` simplifications of the special weapons (`docs/melee/weapons.md`);
   `[U]` items about saves (`DIAG`/`QUEU`, loading the game's own saves, ship-record fields
   `+0x21/+0x27/+0x28/+0x2A`).

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\app.py --screen battle      # battle: flashes, explosions, warp trail, muzzles
py Tools\game_sim\app.py --selftest           # 71 of 71 ("effects" block)
py Tools\game_sim\melee_sprites.py            # the set table (which effects exist, with race names)
```
