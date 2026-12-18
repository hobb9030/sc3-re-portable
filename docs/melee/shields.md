# Melee Shields: Ploxis, Utwig and LK Sanctorum

Three Melee classes have a "shield", and all three are built differently. The Ploxis shield (sets 71/73)
is the only race mechanic that changes the **rules**: it does not merely absorb damage — it **reflects
the projectile back into its owner**, pays for that with energy, and **swaps the sprite set of the ship
itself**. The Utwig Jugger (21) is a cheaper long shield that accumulates the absorbed damage and pays
for it with energy — "fuel instead of armour". The LK Sanctorum (12) is a short **bubble** that turns the
ship's object into a circle (class 3) with a pulsing colour. This document dissects all three, compares
them side by side and records what the prototype implements. Evidence markers: `[V]` — verified against
the EXE/data, `[G]` — estimate/prototype simplification, `[U]` — unknown. Sources:
`SC3_analysis\decomp\sc3_decompiled.c` — `FUN_00052f30` 0x52F30 (the Ploxis per-frame `+0x2F`),
`FUN_00053020` 0x53020 (the Ploxis hit handler `obj+0x14`), `FUN_0004ff90` 0x4FF90 (the LK per-frame
`+0x2F`), `FUN_000500e0` 0x500E0 (the LK `+0x33` — empty), `FUN_00054b00` 0x54B00 (the Utwig per-frame
`+0x2F`), `FUN_00054ab0` 0x54AB0 (the Utwig hit handler), `ship_on_hit` 0x471F0, `ship_add_energy`
0x46770, `entity_set_sprite_set` 0x3E7E0, `entity_set_class` 0x3E850, `entity_set_color`,
`melee_check_collision` 0x3D140 (categories `DAT_000c1970`); the class record — `shipdefs.py`
(`&PTR_DAT_000c1218`), the sets — `melee_sprites.py` (table `0xC1994`). Sprite sheets, sounds and
reference screenshots are **not** published with this repository: that data is regenerated locally from
the reader's own game copy.

## Ploxis: sets 71 and 73 are the ship itself (V)

| set | name | `spf` | frames | picture (flat / iso) |
|---|---|---|---|---|
| **71** | `Ploxis Ship` | 64 | 1 | `STAR024#0` / `STAR124#0` |
| 72 | `Ploxis Missile` | 64 | 1 | `STAR024#0x40` / `STAR124#0x40` |
| **73** | `Ploxis Shield` | 64 | 1 | `STAR024#0x80` / `STAR124#0x80` |

The Ploxis class record (`+0x4B…`) holds `[71, 72, 73, 0, 0]`, that is **the ship's main set is 71
itself**. So "raise the shield" = call `entity_set_sprite_set(obj, 0x49)`: the ship object starts being
drawn with set 73 in the same direction (the frame is computed from the same angle
`((angle + 0x42) >> 2)`), and "lower" = restore 0x47 (71). Both sets have identical sprite sizes (the
ship frame with and without the shield field).

## The Ploxis per-frame handler `FUN_00052F30` (V)

```
iVar1 = obj+0x3F                       // class record
if (obj+0x1C & 8) obj+0x14 = FUN_00053020   // shield "engaged" — install its own hit handler
if (2 < obj+0x20) {                    // accumulated absorbed damage
    ship_add_energy(iVar1, 2 - obj+0x20);          // charge it as energy
    play_sfx(def+0x56);
}
if (!(def+0x17 & 0x10)) def+0x1A = 0;   // special key released — the pulse dies
else if (def+0x1A % 6 == 0) {           // every 6 frames of holding
    cVar2 = ship_add_energy(iVar1, -2); // pay 2 energy
    if (cVar2 && def+0x1A == 0) {
        def+0x1A = def+0x27;            // ← pulse duration from the record field
        play_sfx(def+0x54);
    }
}
if (def+0x1A == 0) { entity_set_sprite_set(obj, 0x47); obj+0x20 = 1; return; }  // shield down
entity_set_sprite_set(obj, 0x49);                                          // shield up
if (def+0x19 == 0) def+0x19 = 1;
obj+0x20 = 2;
```

The fields:

| field | meaning |
|---|---|
| `def+0x27` | **shield pulse duration**; for Ploxis (class 17) = **12** frames (`shipdefs.aux27`) |
| `def+0x1A` | pulse counter — the same one as the "special-weapon delay" in `ship_update_weapons` (in the prototype `Ship.sp_cd`) |
| `def+0x2D` / `def+0x2E` | **current / maximum energy** (`shipdefs.energy` / `energy_max`); for Ploxis 20/20 |
| `obj+0x20` | shield state: **1** — down, **2** — up, **> 2** — accumulated absorbed damage |
| `def+0x19` | "the shield has already been raised" flag |
| `def+0x54`, `def+0x56` | the switch-on and the charge-off sounds (`sfx.ship_sound(cls, 2)` and `(cls, 3)`; for Ploxis 3772 and 3773) |

Net effect: **every press = a 12-frame pulse for 2 energy**; while the key is held the energy is
charged 2 per 6 frames, and the absorbed damage is additionally charged as energy on the following
frame.

## The Ploxis hit handler `FUN_00053020` (V)

It is installed at `obj+0x14` while the object has bit 0x8 raised. The logic:

```
if (obj+0x20 > 1 && (projectile+0x1C >> 8 & 4) && projectile+0x22 != 0 && obj+0x3F != 0) {
    if (projectile+0x22 <= def+0x2D) {       // damage does not exceed the current energy
        obj+0x20 += projectile+0x22;         // accumulate the "debt" — charged next frame
        projectile+0x1E -= 0x80;             // projectile angle −: a 180° turn
        projectile+0x26 -= 0x80;             // velocity vector −: fly back
        ... recompute the speed through the cos/sin tables ...
        projectile+0x43 = 0; projectile+0x1C ^= 3;  // ← the projectile CHANGED SIDE
        projectile+0x1C |= 0x80;             // "already hit"
        return;                              // no damage to the ship
    }
    obj+0x20 = 1; entity_set_sprite_set(obj, 0x47);   // the shield collapses
    projectile+0x22 -= def+0x2D;  def+0x2D = 0;       // damage reduced by the remaining energy
    ship_on_hit(obj, projectile);                     // and only now it hits the hull
    return;
}
ship_on_hit(obj, projectile);
```

Three consequences:

1. **A reflected projectile is now the shield-bearer's projectile**: the side flag `obj+0x1C` is toggled
   `^= 3`, so from then on it hits whoever fired it.
2. **The shield "spends" nothing at the moment of the hit** — the energy leaves one frame later, in
   `FUN_00052F30` (`ship_add_energy(2 − obj+0x20)`), so absorption happens "on credit", but the next
   frame clears the credit.
3. **The turn-around only works for a hit "in the face"**: before rotating, the difference between the
   impact angle and the projectile angle is computed, and the rotation is performed only when
   `0x40 < diff < 0xC0`. This can be read as "the shield holds only the frontal hemisphere".

The `obj+0x22` (damage) threshold for ordinary projectiles is 1…21 and the Ploxis energy is 20 — so the
Ploxis shield holds almost any single shot but **not** a heavy charge (the game has them: the Vyro-Ingo
mine's `+0x22 = 6` passes; damage above the energy reserve only appears with "big" projectiles, e.g.
Mycon plasma with 4×N damage).

## LK Sanctorum — the "bubble" (V)

`FUN_0004FF90` keeps the whole state in `obj+0x20`:

```
uVar1 = obj+0x20;                      // 1 — no shield, 2 — on, > 2 — "states"
if (!(obj+0x1C & 8)) {                 // the object is not "frozen"
    if (uVar1 > 1) {
        obj+0x20 = uVar1 - 1;          // ← the state ticks down
        if (uVar1 == 2) {              // the last state
            entity_set_class(obj, 4);  //   shield removed (class "projectile/sprite")
            flags = (flags & 0x9F);    //   clear 0x40/0x20
            obj+0x20 = 1;
            flags |= 0x20;
        } else {                       // colour pulse
            cVar4 = entity_get_color(obj);
            if (def+0x27 == 0) { c = cVar4 + 1; if (c > 0x1D) { c = 0x1C; def+0x27 = 1; } }
            else               { c = cVar4 - 1; if (c < 0x18) { c = 0x19; def+0x27 = 0; } }
            entity_set_color(obj, c);
        }
    }
    if ((def+0x16 & 8) && def+0x2D > 0) {   // "fire" pressed while energy is alive
        entity_set_class(obj, 4); obj+0x20 = 1; …; return;   // the shield is removed
    }
    if (def+0x1A == 0 && (def+0x16 & 0x10) && obj+0x20 < 3) {   // the special-weapon key
        if (ship_add_energy(def, -2) != 0) {                    // pay 2 energy
            if (obj+0x20 == 1) {
                flags |= 0x60;
                entity_set_color(obj, 0x18);                    // colour 0x18
                entity_set_class(obj, 3);                       // class 3 — a CIRCLE
                play_sfx(def+0x54);
            }
            obj+0x20 = 6;                                       // 6 states
            def+0x1A = 2;                                       // a 2-frame pause
        }
    }
}
```

So for LK:

| parameter | value |
|---|---|
| price | **2 energy** (`ship_add_energy(def, -2)`) |
| duration | `obj+0x20 = 6` → it dies when that reaches 2, i.e. **5 frames** |
| appearance | object class **3** ("line/circle" in `DAT_000c1970`, see `docs/melee/collision.md`) + a colour pulsing **0x18…0x1D** |
| pause | `def+0x1A = 2` frames |
| removal | pressing "fire" again (`def+0x16 & 8`) while energy is alive |
| `+0x33` | `FUN_000500E0` — an **empty handler**: LK has no special-weapon shot |

**What the bubble does to hits** is not stated explicitly [U]: the object switches its **class to 3**,
so hits are computed as "line/circle" (`can_collide`: cat(3) = 2) instead of the sprite mask. That is,
the bubble is a **larger and differently shaped hit area**. The prototype adopts the model "while the
bubble is up, shots are extinguished" `[G]`.

## Utwig Jugger — a shield paid for with energy (V)

`FUN_00054B00` is almost a copy of the Ploxis shield, but **cheaper and without reflection**:

```
if (obj+0x1C & 8) obj+0x14 = FUN_00054AB0;        // its own hit handler
if (obj+0x20 > 2) {                                // accumulated damage
    ship_add_energy(def, obj+0x20 - 2);            // ← charge it as energy
    play_sfx(0xEC8);
}
if (!(def+0x17 & 0x10)) def+0x1A = 0;              // key released
else if (def+0x1A % 6 == 0) {                      // once every 6 frames
    cVar2 = ship_add_energy(def, -1);              // ← pay 1 energy (Ploxis pays 2!)
    if (!cVar2) def+0x29 &= 0xF7EF;                //   no energy — clear the flags
    else if (def+0x1A == 0) { def+0x1A = def+0x27; play_sfx(0xEC8); }   // duration
}
if (def+0x1A == 0) {                               // shield down
    entity_set_color(obj, 0x78);
    entity_set_class(obj, 4);
    obj+0x20 = 1;
} else {                                           // shield up
    def+0x19 = 1;
    c = entity_get_color(obj);
    if (c < 0x78) { if (c < 0x2E) { c += 1; if (c == 0x2B) c = 0x2C; } else c = 0x78; }
    else          { c += 2; if (c > 0x7E) c = 0x2A; }
    entity_set_color(obj, c);
    entity_set_class(obj, 3);                      // class 3 — a circle
    obj+0x20 = 2;
}
```

`FUN_00054AB0` is the hit handler:

```
if (obj+0x20 > 1 && (projectile.+0x1C >> 8 & 4) && projectile.+0x22 != 0)
    obj+0x20 += projectile.+0x22;      // accumulate the damage as a "debt"
ship_on_hit(obj, projectile);          // and still call the standard handler
```

`ship_on_hit` (the collision rule, see `docs/melee/collision.md`) only deals damage when the projectile
has `+0x22 > 100` — ordinary shots are 1…21, so **the hull does not suffer**, and the "debt" `obj+0x20`
is charged as energy on the next frame. That is, the Utwig shield is **"fuel instead of armour"**: while
there is energy, hits are free.

| parameter | value |
|---|---|
| price | **1 energy** per pulse (Ploxis pays 2) |
| duration | `def+0x1A = def+0x27`; for Utwig `aux27 = 12` frames |
| while held | another 1 energy every 6 frames |
| appearance | class **3** (circle) + colour **0x2A…0x7E**; without the shield — colour `0x78` |
| absorption | damage accumulates in `obj+0x20` and is charged as energy (`obj+0x20 − 2`) |
| reflection | **none** (unlike Ploxis) |

## Comparison of the three shields (V)

| | Ploxis (17) | Utwig (21) | LK (12) |
|---|---|---|---|
| price | 2 energy | **1** energy | 2 energy |
| duration | `+0x27` = 12 frames | `+0x27` = 12 frames | 6 "states" ≈ 5 frames |
| sprite | set **73** `Ploxis Shield` | — | — |
| object class | 1 (sprite) | **3** (circle) | **3** (circle) |
| colour | — | 0x2A…0x7E | 0x18…0x1D |
| absorption | damage ≤ energy, **180° reflection** | damage accumulates → energy | absorption (model `[G]`) |
| collapse | when damage > energy | when damage > energy | when the states run out |

## Prototype — Ploxis shield (N75, V)

**`battle.py`:**

* constants `PLOXIS_CLASS = 17`, `PLOXIS_SHIP_SET = 71`, `PLOXIS_SHIELD_SET = 73`,
  `PLOXIS_SHIELD_COST = 2`, `PLOXIS_SOUND_START = 2`, `PLOXIS_SOUND_ABSORB = 3`,
  `PLOXIS_SHIELD_FRAMES = 12` (a fallback in case the `aux27` field is empty);
* `Ship` gained `shield_set` (0 = the ordinary set) and `pending_drain` (the energy debt);
* **`Ship.picture()`** draws the set `shield_set or sprite_set` — that is 73 while the shield is up and
  71 at rest (the frame from the same angle; both sets have a flat and an iso view);
* **`Battle._ploxis_shield_tick(ship)`** (called every frame for both ships): charges `pending_drain`
  as energy with sound `def+0x56`, sets `shield_set = 73` while `sp_cd > 0`, and zeroes the generic
  `[G]` shield (`Ship.shield`) so that only the Ploxis path accounts for absorption;
* **`_apply_special`, `kind == "shield"`**: for class 17 — a pulse of `sp_cd = aux27` (12) frames for
  2 energy (the price is already charged in `try_special`) and sound `def+0x54`; for LK/Utwig the old
  `[G]` stub remains;
* **`Battle._ploxis_reflect(victim, shot)`** — in `_advance_shots`, before the impact flash: if the
  shield is up and `damage <= energy`, the projectile is turned around (`vx, vy` change sign), **the
  side passes to the shield bearer**, the position is moved outside the hull (otherwise the next frame
  would produce a false re-contact), and the damage accumulates in `pending_drain`; the impact effect
  is not drawn (the game has none either — `+0x14` fires instead of `projectile_impact`);
* **`Battle._ploxis_collapse(victim, shot)`** — if the damage exceeds the energy: the shield collapses
  (`sp_cd = 0`, set 71), the energy is zeroed, the remainder is subtracted from the damage, and the
  ordinary path (flash + hull damage) follows.

**`shipdefs.py`:** field `+0x27` is no longer `[U]` — it is the shield pulse duration (12 for Ploxis);
`+0x2D/+0x2E` were already marked as energy/maximum.

**Checks.** `app.py --selftest` 73 → **74**, a new "Ploxis shield" block: switching on (energy 20 → 18
for a 12-frame pulse, the sprite changes from set 71 to 73), reflection (the enemy projectile became
ours, `vx` changed sign, the energy did not change at the moment of the hit), charging (18 → 16 on the
next frame), collapse (damage 26: the shield is off, energy 0, the remaining 8 went into the hull),
"the shield does not switch on for other classes". Live run of Ploxis against Human, 600 frames —
0.89 ms/frame, no exceptions.

## Prototype — LK and Utwig shields (N79, V)

**`battle.py`:**

* constants `LK_CLASS = 12`, `UTWIG_CLASS = 21`, `LK_SHIELD_COST = 2`, `LK_SHIELD_STATES = 6`,
  `LK_SHIELD_COLOR = 0x18`, `LK_SHIELD_COLOR_MAX = 0x1D`, `UTWIG_SHIELD_COST = 1`,
  `UTWIG_SHIELD_COLOR_MIN = 0x2A`, `UTWIG_SHIELD_COLOR_MAX = 0x7E`, `UTWIG_SHIELD_COLOR_OFF = 0x78`,
  `UTWIG_SHIELD_SOUND = 0xEC8`, `SHIELD_RING_STEP = 0x20`, `SHIELD_RING_K = 1.25 [G]`;
* `Ship` gained `shield_pulse` (the LK bubble states), `shield_color` (the shield colour) and
  `shield_dir` (the pulse direction); `pending_drain` (from N75) is reused;
* **`Battle._lk_shield_tick`** — ticks the states 6 → 1 with a colour pulse 0x18…0x1D;
* **`Battle._utwig_shield_tick`** — charges the debt with sound `0xEC8`, pulses the colour 0x2A…0x7E while
  `sp_cd > 0`, otherwise colour 0;
* **`Battle._shield_absorb(victim, shot)`** — in `_advance_shots` **after** the Ploxis shield: the LK
  bubble extinguishes the shot; the Utwig shield accumulates the damage in `pending_drain`, and if the
  damage exceeds the energy the shield collapses and the damage goes to the hull;
* **`_apply_special`, `kind == "shield"`**: for class 12 — `shield_pulse = 6` and colour 0x18 (the
  2-energy price and the 2-frame pause are already in `try_special` from the `melee_weapons` table);
  for class 21 — `sp_cd = aux27` (12) and colour 0x2A (the 1-energy price comes from the table);
* **`Battle._draw_shield_ring`** — a ring of 8 segments in `shield_color` around the ship (radius 1.25 of
  the hull radius), a `[G]` rendering of class 3 + colour;
* the generic `Ship.shield` remains only as a fallback for the other classes (the `[G]` branch in
  `_advance_shots` is now unreachable for 12/17/21).

**Checks.** `app.py --selftest` 77 → **78**, a new "LK/Utwig shields" block: LK — switching on (energy
20 → 18, states (6, 0x18)), pulsing colours 25/26/27/28, removal after 5 frames; the bubble
extinguishes a shot (the crew is unchanged), without the bubble — damage 3; Utwig — switching on
(energy 20 → 19, 12 frames, colour in 0x2A…0x7E), absorption (the crew is unchanged, debt 4), charging
(energy −4), collapse when the energy is insufficient; the ring is drawn (a 60 px difference in the
frame).

## Simplifications [G]

* **The frontal hemisphere** (`0x40 < diff < 0xC0`) is not checked — any hit is reflected as long as
  there is enough energy.
* **Holding the key** is not modelled: the prototype gives one pulse per press (`SPECIAL_KEY`), so
  "2 energy every 6 frames" reduces to "2 energy per pulse".
* **`def+0x19`** (the "shield has already been raised" flag) is not needed: the prototype has no
  separate "the shield was used" state.
* **The angles `+0x1E/+0x26`** are not duplicated in the prototype object: `Shot.angle()` is computed
  from the velocity vector, so the turn-around reduces to a sign change of `vx/vy`.
* The position after reflection is moved out to `radius() + 4 px` (the game corrects through
  `+0x37/+0x3B` by the step length) — numerically different, same effect.
* The **LK bubble** in the game is a class change to 3 (a circle), i.e. a change of the shape and size
  of the hit area plus implicit absorption; the prototype adopts "while the bubble is up, shots are
  extinguished".
* The **shield ring** is drawn as 8 segments (in the game the circle is drawn by the engine's class-3
  branch).
* **Holding the key** (1 energy every 6 frames for Utwig, a repeated trigger for LK) is not modelled:
  one pulse per press (`SPECIAL_KEY`).
* **Utwig with insufficient energy**: in the game `ship_on_hit` (damage ≤ 100 does not pass); in the
  prototype, after the shield collapses the damage goes into the hull in full — a deliberate
  simplification, otherwise the shield would be endlessly free.
* `entity_set_color(0x78)` "no shield" is not used as a colour (the prototype uses 0 = do not draw).

## What remains

1. `FUN_0003d890` — the exact bounce formula (absent from the decompilation, [U]).
2. The exact fleet-catalogue scroll speed (`FLEET_SCROLL_ROWS_PER_S`, 0.71 rows/s).
3. `[G]` simplifications of the special weapons (see `docs/melee/weapons.md`); `[U]` around the save
   files (`DIAG`/`QUEU`, record fields `+0x21/+0x28/+0x2A`).
4. Minor `[G]` items: the zapsat point-defence beam is not drawn; the 4-frame satellite "remains" are
   not modelled; the Pkunk shadows are ordinary sprites; the shield ring is 8 segments.
5. Outside combat: a live OPL (`sc3opl.dll`) in the mixer, and the Volume Control screen already exists.

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\app.py --screen battle     # battle: the Ploxis shield shows as a different sprite, the LK bubble and the Utwig shield as a ring
py Tools\game_sim\app.py --selftest          # 78 of 78 (Ploxis, LK and Utwig shield blocks)
py Tools\game_sim\shipdefs.py                # class table: aux27 = shield pulse duration
```
