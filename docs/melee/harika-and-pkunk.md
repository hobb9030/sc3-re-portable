# Harika Flame and the Pkunk Phoenix

Two race mechanics that share one thing: both are driven from outside the ordinary firing path. The
Harika (class 7) has a per-frame `+0x2F` handler that performs a **dash** — it temporarily overwrites the
ship's speed and acceleration, spends one crew member and leaves a `Harika Flame` object (set 40) at the
stern — plus a passive crew **regeneration** handler at `+0x33` (one crew per 74 frames). The Pkunk
(class 16) has no per-frame trigger at all for its mechanic: its set-69 **phoenix** is wired into the
ship's **death handler** (`obj+0x18`), which `FUN_000526F0` replaces with itself, so that instead of
dying the ship gets a fresh crew, a restored mobility record, a random 16-aligned angle, four shadows and
a teleport into a free spot. Evidence markers: `[V]` — verified against the EXE/data, `[G]` — estimate or
prototype simplification, `[U]` — unknown. Sources: `SC3_analysis\decomp\sc3_decompiled.c` —
`FUN_0004e1f0` 0x4E1F0 (the Harika per-frame `+0x2F`), `FUN_0004e350` 0x4E350 (the flame updater),
`FUN_0004e6d0` 0x4E6D0 (the Harika `+0x33`), `ship_apply_thrust` 0x46950, `ship_add_crew`,
`ship_add_energy` 0x46770, `entity_set_sprite_set` 0x3E7E0; `FUN_000526f0` 0x526F0 (the ship death
handler), `FUN_00052820` 0x52820, `FUN_000528c0` 0x528C0 (shadows), `FUN_00052880` 0x52880,
`FUN_00052a90` 0x52A90 (the phoenix frame handler), `FUN_00052be0` 0x52BE0 (its special weapon),
`FUN_00052590` 0x52590 (its weapon), `FUN_00050550`/`FUN_00050700` (the free-point checks),
`melee_entity_update` 0x44AC0; the class records — `shipdefs.py` (Harika/Yorn Ravager, class 7), the
sets — `melee_sprites.py`. Sprite sheets, sounds and reference screenshots are **not** published with
this repository: that data is regenerated locally from the reader's own game copy.

## Set 40 `Harika Flame` (V)

| set | name | `spf` | frames | picture |
|---|---|---|---|---|
| **40** | `Harika Flame` | **64** | 1 | `STAR020#0x80` |

64 directions and a single frame — so the flame is drawn **along the ship's heading** and has no
animation. In iso view the set has its own second picture-id (`+0x0A`), like all ship sets.

## The Harika `+0x33` is passive regeneration, not a spell (V)

`FUN_0004E6D0` (70 bytes) is the `+0x33` handler, which the game calls **every frame**
(`ship_update_weapons` calls `+0x33` regardless of the keys — see `docs/melee/weapons.md`):

```
iVar1 = def;
if (def+0x2B < def+0x2C) {                 // crew < maximum
    if (def+0x27 != 0) { def+0x27 -= 1; return; }   // the counter is still ticking
    ship_add_crew(def, +1);
    play_sfx(def+0x56);
}
def+0x27 = 0x4A;                            // 74 frames until the next +1
```

That is, the Harika **restores 1 crew every 74 frames by itself**, until the maximum is reached; no key
is needed. The earlier `SPECIALS` entry (`melee_weapons.py`: class 7, `kind = "heal"`, `cost = 0`,
`cd = 74`) described exactly this counter but treated it as "special-weapon delay on a key" —
**[corrected]** here: `def+0x27` is the regeneration period; the "key delay" of the Harika is a different
field (`def+0x1A = 7`, see below).

## The Harika `+0x2F` — the dash with the flame (V)

`FUN_0004E1F0` is the per-frame `+0x2F` handler:

```
iVar3 = def;
if ((def+0x17 & 0x10) != 0 && def+0x1A == 0) {          // "special" pressed, no pause
    if (def+0x2D < 0) { ship_add_energy(def, 0); }      // negative energy — only level it
    else if (1 < def+0x2B) {                            // crew > 1
        ship_add_energy(def, 0);
        ship_add_crew(def, -1);                         //   −1 crew
        def+0x17 &= 0x3F;                               //   clear the thrust bits 0x40/0x80
        if (obj+0x25 == 0) obj+0x25 = 1;
        uVar1 = def+0x1E; def+0x1E = 0x0C;              //   acceleration 12 (was 1)
        uVar2 = def+0x1D; def+0x1D = 0x48;              //   speed        72 (was 20)
        uVar4 = ship_apply_thrust(obj);                 //   ONE thrust impulse
        def+0x1E = uVar1; def+0x1D = uVar2;             //   restore the values
        def+0x17 = (def+0x17 & 0xFE3F) | uVar4;
        ... look for an object "own flame" (set 0x28 = 40 and the same side) ...
        if (!found) {
            puVar5 = melee_object_new("Harika Flame");
            puVar5+0x1C = obj+0x1C & 3 | 0x540;         //   flags
            puVar5+0x37 = obj+0x37; puVar5+0x3B = obj+0x3B;
            puVar5+0x3F = def;                          //   reference to the ship
            puVar5+0x1E = obj+0x1E;                     //   angle
            puVar5[3]   = FUN_0004E350;                 //   the "stay at the stern" updater
            entity_set_class(puVar5, 4);
            entity_set_sprite_set(puVar5, 0x28);        //   set 40
            melee_object_append(puVar5);
        }
        puVar5+0x20 = 0x14;                             //   20 frames of life
        play_sfx(def+0x54, 1);
        def+0x1A = 7;                                   //   a 7-frame pause
    }
}
```

The numbers (the Harika record: speed `+0x1D = 20`, acceleration `+0x1E = 1`):

| field | normally | on the dash frame | in world units (`2·value`) |
|---|---|---|---|
| `+0x1D` speed | 20 | **0x48 = 72** | limit 40 → **144** units/frame |
| `+0x1E` acceleration | 1 | **0x0C = 12** | increment 2 → **24** units/frame² |

So the dash delivers an impulse **12 times** larger than ordinary thrust and allows the ship to
accelerate beyond the normal limit for one frame (the limit is taken from the temporary `+0x1D`).

## The flame updater `FUN_0004E350` (V)

```
iVar1 = def+0x12;                    // the "target" object = the owner ship
if (obj+0x3F && iVar1) {
    if (obj+0x1E != iVar1+0x1E) { obj+0x1E = iVar1+0x1E; obj+0x1C |= 0x20; }  // angle from the ship
    obj+0x37 = iVar1+0x37; obj+0x3B = iVar1+0x3B;                             // position from the ship
}
```

While the flame is alive it receives the ship's **angle and position** every frame — so it hangs behind
the stern and turns with the ship. Bit `0x20` in `obj+0x1C` means "recompute the sprite frame" (the set
has 64 directions, so the frame depends on the angle).

## `def+0x27` is a per-class counter, not one field with one meaning (V)

The same field `+0x27` is used **differently** depending on the class handler:

| class | handler | meaning of `+0x27` |
|---|---|---|
| 17 Ploxis | `FUN_00052F30` | **shield pulse duration** (12 frames, see `docs/melee/shields.md`) |
| 7 Harika | `FUN_0004E6D0` | **crew regeneration period** (74 frames) |

That is why `shipdefs` names the field neutrally (`aux27`) and why `docs/melee/ships.md` marks it as a
"handler counter" — both uses are now known.

## Prototype — Harika flame (N76, V)

**`battle.py`:**

* constants `HARIKA_CLASS = 7`, `HARIKA_FLAME_SET = 40`, `HARIKA_FLAME_FRAMES = 0x14` (20),
  `HARIKA_FLAME_CD = 7`, `HARIKA_CREW_COST = 1`, `HARIKA_BOOST_SPEED = 2·0x48` (144),
  `HARIKA_BOOST_ACCEL = 2·0x0C` (24), `HARIKA_REGEN_FRAMES = 0x4A` (74), `HARIKA_SOUND_BOOST = 2`
  (`def+0x54`), `HARIKA_SOUND_REGEN = 3` (`def+0x56`);
* `Ship` has the fields `flame` (flame frames) and `special_regen_cd` (`def+0x27`), ticked in `step`;
* **`Ship.harika_boost()`** — the dash: `−1` crew, temporarily `speed = 144`/`accel = 24`, one
  `_thrust(1)`, restore the values, `flame = 20`;
* **`Ship.can_special()`** — for class 7 it no longer looks at "crew = maximum" (that was the heal
  check) but requires **crew > 1**; `try_special` sets a **7**-frame pause (`def+0x1A`), not 74;
* **`Effect.track(ship)`** — the effect stays behind the stern (angle and position from the ship), like
  `FUN_0004E350`; `_advance_effects` repositions such effects before the step (`Effect.follow`);
* **`Battle.spawn_flame(ship)`** — set 40, 20 frames, **reusing** an already hanging flame (extending
  `+0x20 = 0x14`, as the game does), otherwise creating a new one;
* **`Battle._harika_tick(ship)`** — the passive `+0x33` regeneration: `+1` crew every 74 frames with
  sound `def+0x56`, while the crew is below the maximum;
* `_apply_special` for the Harika (`kind == "heal"`) calls `harika_boost()` + `spawn_flame` + sound
  `def+0x54` instead of an instant "+crew".

**Checks.** `app.py --selftest` 74 → **75**, a new "Harika flame" block: the dash (crew 10 → 9, pause 7,
speed 0 → 24 in one frame, set-40 flame for 20 frames), "behind the stern" (after turning the ship by 64
the flame's angle matched the heading, and the projection of the offset onto the heading = **−60**
units, i.e. the flame is behind), extension (a second dash does not multiply objects — one flame, 20
frames again), regeneration (crew 5 → 8 over 160 frames, counter 65), "no dash with crew 1", "the flame
goes out after 20 frames". Live run of Harika against Human, 600 frames — 1.51 ms/frame.

## The Pkunk ship death handler (V)

`melee_entity_update` 0x44AC0 calls `obj+0x18` when the lifetime counter `+0x20` has reached 0. For a
ship that pointer is installed by `melee_spawn_ship`; the Pkunk **replaces** it — `FUN_000526F0`
contains the line `*(code **)(*(int *)(def + 0x12) + 0x18) = FUN_000526f0;` (that is "install myself
again" while the ship is not yet in the dying state).

`FUN_000526F0(obj)`:

```
iVar1 = obj+0x3F;                      // class record
if ((obj+0x1C & 4) == 0) {             // not "dying" yet — reinstall itself
    *(code **)(def+0x12 + 0x18) = FUN_000526f0;  return;
}
*(obj+0x22) = 1;
obj+0x1C = (obj+0x1C & 3) | 0x10C;     // change the side flags and "recompute the frame"
obj+0x0C = def+0x2F;  obj+0x10 = def+0x33;  obj+0x18 = def+0x37;   // SAVE the handlers
def+0x2F = FUN_00052A90;  def+0x33 = FUN_00052BE0;  def+0x37 = FUN_00052590;  // the phoenix handlers
def+0x2B = 8;        // crew
def+0x2D = 0x0C;     // energy
def+0x1D = 0x40;     // speed 64
def+0x1E = 0x10;     // acceleration 16
def+0x23 = 0; def+0x25 = 0; def+0x27 = 0; def+0x16 = 0; def+0x17 = 0;
def+0x1B = 0; def+0x19 = 0; def+0x1A = 0;
obj+0x23 = 0; obj+0x25 = 0; obj+0x20 = 1;
obj+0x1E = (rand & 0xFF) >> 4 << 4;    // a random angle, a multiple of 16
entity_set_class(obj, 4);
entity_set_sprite_set(obj, 0x45);      // set 69 "Pkunk Ship"
do {                                    // teleport while the point is occupied
    x = rand % 10000;  y = rand % 10000;
} while (FUN_00050550(obj) != 0 || FUN_00050700(obj) != 0);
obj+0x43 = def+0x12;                    // the "source" — the ship object
```

The point checks `FUN_00050550`/`FUN_00050700` are `melee_check_collision` against other objects: the
teleport repeats while the object **overlaps** something (a planet, an asteroid, a projectile). So the
phoenix appears in a "free" place.

**Important:** `def+0x1D = 0x40` (64) and `def+0x1E = 0x10` (16) are the **recorded Pkunk values** (the
class table has exactly 64/16 for the Fury). So the phoenix is not "faster" — it **restores the standard
mobility** and receives a full crew (8 of 8) and 12 energy (of 12).

## Phoenix states (V)

`FUN_00052A90` is the phoenix frame handler:

* if the object is dying again (`obj+0x1C & 8`): with probability `rand / 0x147 < 0x33` (≈16 %) a
  `"PKUNK PHOENIX"` object is born (class 0, `+0x20 = 1`, death handler `FUN_00052820`), inserted at the
  head of the list;
* if `obj+0x43 == 0` (no source ship) — `def+0x2F = 0` (the handler is removed);
* otherwise: `play_sfx(0xEAD)`, `obj+0x20 = 0x0C`, `entity_set_class(obj, 0)` (a point!),
  flags `| 0x460`, `vec_zero(obj+0x26)` (velocity to zero) and **4 times** `FUN_000528C0` at the angles
  `+0x20, +0x60, +0xA0, +0xE0` — the "shadows";
* when `def+0x2F != 0` and `obj+0x20 == 1` — again `entity_set_class(obj, 4)`,
  `entity_set_sprite_set(obj, 0x45)`, flags `& 0xFB9F | 0x20`, `def+0x2F = 0` — the transition is
  complete and the phoenix continues as an ordinary ship.

`FUN_000528C0` is a "shadow" (`"PKUNK SHADOW"`): an object of **class 3** (line/circle), set **69**,
`entity_set_color(0x13)`, `obj+0x20 = 1`, placed behind the phoenix at `(obj+0x20 − 1) · 0x50` = **80
units** (along its own axis); the updater is the same function (plus colour `+1` per frame up to `0x1D`
through `FUN_00052880`).

`FUN_00052820` is the death of the "phoenix object": `obj+0x20 = 1`, it clears flag `0x10`; if the ship's
crew is 0 and the source projectile's damage is ≤ 100 — it restores the saved handlers
(`def+0x2F/0x33/0x37` ← `obj+0x0C/0x10/0x18`) and installs `obj+0x18 = FUN_000526f0` again — so the
**revival can be repeated** (but `def+0x22 = 0x0B` — a counter/guard).

**Conclusion:** the Pkunk phoenix is not a "one-shot shield" but a full second life of the ship with a
full crew; on a second death the cycle can repeat (the prototype limits it to one revival `[G]` so that
the battle can end).

## Prototype — Pkunk phoenix (N78, V)

**`battle.py`:**

* constants `PKUNK_CLASS = 16`, `PHOENIX_SET = 69`, `PHOENIX_CREW = 8`, `PHOENIX_ENERGY = 0x0C`,
  `PHOENIX_SPEED = 2·0x40` (128), `PHOENIX_ACCEL = 2·0x10` (32), `PHOENIX_SHADOWS = 4`,
  `PHOENIX_SHADOW_STEP = 0x20`, `PHOENIX_SHADOW_TTL = 5 [G]`, `PHOENIX_SHADOW_COLOR = 0x13`,
  `PHOENIX_SOUND = 0xEAD`, `PHOENIX_MIN_DIST = 600 [G]`;
* `Ship` has `phoenix_set` (set 69 while the ship is a phoenix) and `phoenix_used` (the revival already
  happened); `Ship.picture()` takes `shield_set or phoenix_set or sprite_set`;
* **`Battle._pkunk_phoenix(ship)`** — an exact port of `FUN_000526F0`: crew 8, energy 12, speed and
  acceleration from the record, zeroing of the pauses and counters, a random angle aligned to 16,
  `alive = True`, a teleport to a free point (outside the planet's gravity, not on an asteroid, at least
  600 units from the opponent `[G]`), sound `0xEAD`, **4 shadows** (a set-69 `Effect`, 5 frames, colour
  `0x13`);
* **`Battle._ship_destroyed`**: at the very beginning — if `cls == 16` and `not phoenix_used`, the revival
  is invoked and the function returns (the explosion/music/defeat do not fire);
* the module header gained a phoenix section.

**Checks.** `app.py --selftest` 76 → **77**, a new "Pkunk phoenix" block: revival (crew 8, energy 12,
speed 128/32, sprite = set 69 at the current angle, no victory), teleport (4165 > 400 to the planet,
5121 ≥ 600 to the enemy, the position changed), 4 set-69 shadows of 5 frames each, sound `0xEAD` in the
list of played sounds, a second death is final (the ship is dead, victory is awarded, 1 "wreck"), other
classes have no phoenix, the shadows fade.

## Simplifications [G]

* **`ship_apply_thrust(obj)`** in the game applies thrust in the **input** direction (the bits of
  `def+0x17`), while the prototype always gives an impulse **forward** — a dash "along the heading".
* The `def+0x2D < 0` check (negative energy) is not modelled: in the prototype energy never goes
  negative.
* The `obj+0x19`/`obj+0x25` flag (frame recompute) is not needed: `Effect.picture()` computes the frame
  from `angle` every time.
* Regeneration runs only on a combat frame (`_harika_tick` in `_frame`), while in the game `+0x33` is
  called for the ship every frame even if it does not move — there is no difference, since the combat
  frame is the unit of time.
* **One revival** (`phoenix_used`): in the game the cycle can repeat through "PKUNK PHOENIX" +
  `FUN_00052820`, otherwise a battle against the Pkunk might never end.
* **Shadows** are drawn as ordinary set-69 sprites (in the game they are class 3 with colour `0x13`,
  i.e. a silhouette) and live 5 frames (`+0x20 = 1` in the game extinguishes them right after the
  frame).
* **The phoenix's weapon and special weapon** (`FUN_00052590` and `FUN_00052BE0`) are not swapped: the
  prototype keeps the table ones (`melee_weapons`), and the Pkunk `+0x33` is already implemented as
  "song" (+2 energy).
* The **teleport** in the prototype additionally avoids the opponent (`PHOENIX_MIN_DIST`); the game only
  checks overlap with objects.
* The phoenix's object class stays `"ship"`: in the game it is `4` (a projectile), which is why the
  phoenix does not collide with ships — not critical for the prototype.

## What remains

1. `FUN_0003d890` — the exact bounce formula (absent from the decompilation, [U]).
2. The exact fleet-catalogue scroll speed (`FLEET_SCROLL_ROWS_PER_S`, 0.71 rows/s).
3. `[G]` simplifications of the special weapons (see `docs/melee/weapons.md`); `[U]` around the save
   files (`DIAG`/`QUEU`, record fields `+0x21/+0x28/+0x2A`).
4. Other `[G]` items: the zapsat point-defence beam is not drawn and the satellite "remains" (4 frames)
   are not modelled — see `docs/melee/race-objects.md`.

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\app.py --screen battle     # battle: the Harika dash with the flame behind the stern, the Pkunk reviving as a phoenix
py Tools\game_sim\app.py --selftest          # 77 of 77 (Harika flame and Pkunk phoenix blocks)
py Tools\game_sim\melee_weapons.py           # special-weapon table (class 7 — heal/regen)
```
