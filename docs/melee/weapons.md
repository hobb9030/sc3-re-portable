# Melee Special Weapons: the `+0x33` and `+0x2F` Handlers

This document dissects the **special weapons** of the Melee ships — the item that was still open in the
armament section of `docs/melee/ships.md`. In short: a special weapon is **not a separate mechanism**,
it is just one more handler in the class record. It is called **every frame**, checks the key itself
(input bit `0x10`), checks its own delay (`+0x1A`) and spends energy through `ship_add_energy`. There is
no "special weapon code" above the handler. The material covers the per-frame invocation from
`ship_update_weapons` 0x47130, the fields the handlers read, the table of 24 handlers with their price,
delay, effect and internal functions, the per-class map of the per-frame `+0x2F` handlers, and the
projectile field correction (`desc+0x0E` = durability, `desc+0x10` = damage). Evidence markers: `[V]` —
verified against the decompiler/data, `[G]` — estimate, `[U]` — unknown. Source of the evidence: the
decompiled EXE and the `obj2_full.bin` data, both regenerated locally from the reader's own game copy
and not published with this repository.

## How the game invokes a special weapon (V)

| step | function | what it does |
|---|---|---|
| 1 | `player1_button_state` 0x41D40 / `player2_button_state` 0x41DC0 | 5 device buttons → bits **1** (left), **2** (right), **4** (thrust), **8** (fire), **10** (special) |
| 2 | `FUN_00041e20` 0x41E20 | mouse: LMB → `DAT_000f8462` (fire), RMB → `DAT_000f8460` (special) |
| 3 | `melee_poll_player_input` 0x41F00 | polls both players; it overrides nothing, it only forwards |
| 4 | `melee_read_ship_controls` 0x48D80 | reads keyboard/joystick by the player's configuration and writes the mask into **`shipdef+0x16`** |
| 5 | `ship_update_movement` 0x46FD0 | `def+0x17 = def+0x17 & 0xE0; def+0x17 \|= def+0x16 & 0x1F` — the low 5 bits of `+0x17` = "this frame's input" |
| 6 | `ship_update_weapons` 0x47130 | after the shot (bit 8) it **unconditionally** calls `if (def+0x33) (**(code **)(def+0x33))(obj)` |

The `ship_update_weapons` fragment (V):

```c
if (*(char *)(iVar1 + 0x2b) != '\0') {          // crew > 0
    ...                                          // shot on bit 8, price +0x20, delay +0x26
    if ('\0' < *(char *)(iVar1 + 0x1a)) {        // +0x1a — the special-weapon counter
        *(char *)(iVar1 + 0x1a) = *(char *)(iVar1 + 0x1a) + -1;
    }
    if (*(int *)(iVar1 + 0x33) != 0) {
        (**(code **)(iVar1 + 0x33))(param_1);    // special weapon — every frame
    }
}
```

Three important consequences follow:

1. **the handler decides for itself when to fire** — all 24 handlers start by checking
   `(def+0x17 & 0x10) != 0` (the key) and `def+0x1A == 0` (the delay);
2. **the key must be held** — the handler fires on any frame where bit 0x10 is set; most of them set
   `+0x1A = N` after firing, so a burst happens no more often than once every N frames;
3. **`+0x1A` is a per-class counter**, not a dedicated "special weapon" field: `ship_update_weapons`
   decrements it, and the handlers use it as their timer.

`melee_spawn_ship` 0x47710 zeroes `def+0x16`, `def+0x19`, `def+0x1A`, `def+0x1B` when a ship enters the
field (V) — so the delay does not carry over from the previous battle.

The price is spent **through the same function** as a shot: `ship_add_energy(def, −N)` returns 0 if
there is not enough energy (the game then sets the "no energy" flag `+0x17 & 0x20` and the action does
not happen). Classes 13/25 (Mycon) ask for `−0x28` = **−40** with a maximum of 40 — i.e. "the whole
reserve".

## Fields the handlers read (V)

| field | meaning | used by |
|---|---|---|
| `+0x17` low 5 bits | this frame's input (1/2 — turn, 4 — thrust, 8 — fire, **0x10 — special**) | all `+0x33`/`+0x2F` handlers |
| `+0x1A` | special-weapon delay (frames) | `ship_update_weapons` (decrements), handlers (set it) |
| `+0x27` | **for most classes, "frames of delay after the special weapon"** (value from the record); for Pkunk/Skiff/Ploxis/Utwig it is an ordinary counter | handlers (`+0x1a = +0x27`) |
| `+0x18` | mode bits (for Kohr-Ah bit 8 — "FRIED enabled") | Kohr-Ah |
| object `+0x20` | counter/"charge" (animation frames, damage absorbed by a shield) | Utwig, Ploxis, LK, Herald |
| `+0x2D/+0x2E` | energy/maximum | special-weapon price |

The `+0x27` values from the records (V, checked against `obj2_full.bin`):

```
cls    0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26
+0x27  2  0  2  0 10 19 11  7  7  5  9  4  2  0  8  4 16 12  7 20  9 12  7  7  4  0  0
```

6 classes (`0, 3, 13, 25, 26` and `1`) have a zero special-weapon delay (or the handler sets it itself:
Daktaklakpak 10, Kohr-Ah 9, K'tang 4, Exquivan 11, Xchagger 4, Vyro-Ingo 7, Pkunk 16, LK/Skiff 2).

## Table of the 24 `+0x33` handlers (V)

3 classes have no `+0x33` handler at all (`0` Ariloulaleelay, `14` Orz, `21` Utwig) — their special
weapon lives in the per-frame `+0x2F` handler. A further 4 classes have a handler but it is **empty**
(`8` Herald, `12` LK, `17` Ploxis, plus the `26` Colony variant, which calls its own function) — more
precisely, for Herald `+0x33` is a one-byte `return` and the special weapon is implemented in `+0x2F`;
for LK and Ploxis it is the other way round: `+0x33` is empty and the special weapon is in `+0x2F`.

| cls | race | `+0x33` | price | delay | what it does (V) |
|---|---|---|---|---|---|
| 0 | Ariloulaleelay | — (in `+0x2F`) | 3 | 2 | phase jump: sprite set `+0x4D`, object flags `\|= 0x460`, counter `+0x20 = 5`, then a random position (teleport) |
| 1 | Chmmr | `FUN_0004A720` | 1 | 0 | **tractor beam**: 5 `CHMMR TRACTOR BEAM` objects (offsets `0xC2E66` = 32/68/112/168/240) + `CHMMR MUZZLE FLASH`, pulls the opponent's ship (adds velocity to it) |
| 2 | Clairconctlar | `FUN_0004B870` → `FUN_0004B420` | 4 | `+0x27` = 2 | 1 projectile: speed 60, durability 2, damage 0, sprite `0x16`, 64 frames, handler `FUN_0004B720` |
| 3 | Colony | `FUN_0004BCC0` → `FUN_0004B9C0` | 2 | `+0x27` = 0 | **2 projectiles** at the nearest objects: speed 160, durability 1, damage 1, sprite `0x1C`, 8 frames |
| 4 | Daktaklakpak | `FUN_0004C720` → `FUN_0004BD60` | 3 | **10** | "vivisector" projectile: speed 120, durability 4, damage 1, sprite `0x1F`, 64 frames, handler `FUN_0004C420` → on impact it creates a **`Dak Grabber`**, which latches onto the ship and removes 1 crew at a time |
| 5 | Doog | `FUN_0004CA30` | 2 | `+0x27` = 19 | **repair**: `+1` crew (only if `+0x2B < +0x2C`) |
| 6 | Exquivan | `FUN_0004D560` | 5 | 11 | **teleport the opponent**: moves a foreign ship to a random point (up to 0x100 attempts without overlaps) |
| 7 | Harika/Yorn | `FUN_0004E6D0` | 0 | `+0x27` timer `0x4A` = 74 | passive regeneration: `+1` crew every 74 frames (while `+0x2B < +0x2C`) |
| 8 | Herald | `FUN_0004EA20` (empty) | — | — | special weapon is in `+0x2F` |
| 9 | Human | `FUN_0004EE10` → `FUN_0004EAF0` | 2 | `+0x27` = 5 | **point defence**: shoots down objects around the ship with a laser (radius ≈ 685 px), pays once per call |
| 10 | Ur-Quan Kohr-Ah | `FUN_0004F500` → `FUN_0004F410` | **−21** | 9 | "FRIED" projectile: speed 32, durability 100 (cannot be shot down), damage 3, sprite `0x31`, 23 frames, handler `FUN_0004F3A0`; sets `+0x18` bit 8 while fire is held |
| 11 | K'tang | `FUN_0004FC60` → `FUN_0004F760` | 5 | 4 | homing projectile: speed 100, durability 4, damage 0, sprite `0x33`; its handler `FUN_0004FAF0` leaves a mine "double" `K'TANG MINE GHOST` at close range |
| 12 | LK | `FUN_000500E0` (empty) | — | — | special weapon is in `+0x2F` |
| 13 | Mycon | `FUN_000504B0` | **−40** | `+0x27` = 0 | **crew growth**: `+min(4, shortfall)` crew |
| 14 | Orz | — (in `+0x2F`) | 0 | — | `ORZ TURRET` — a turret that fires "marines" (`ORZ MARINE`, removes crew) |
| 15 | Owa | `FUN_000524B0` → `FUN_00051CE0` | 4 | `+0x27` = 4 | projectile: speed 240, durability 1, damage 0, sprite `0x44`, 10 frames |
| 16 | Pkunk | `FUN_00052BE0` | **+2** (grants) | 16 | "song": plays a random sound from `0xC3456` (13 sounds 3758…3770), energy **+2** (no combat effect) |
| 17 | Ploxis | `FUN_00053010` (empty) | — | — | special weapon is in `+0x2F` — the shield |
| 18 | Spathi | `FUN_00053900` → `FUN_000536B0` | 3 | 7 (`DAT_000c3557`) | homing projectile: speed 64, durability 1, damage 2, sprite `0x4C`, 30 frames |
| 19 | Syreen | `FUN_00053D50` → `FUN_00053B90` | 5 | `+0x27` = 20 | creates `SYREEN CREW GHOST` — a ghost that steals the opponent's crew |
| 20 | Ur-Quan Kzer-Za | `FUN_000546F0` → `FUN_000543C0` | 8 | 9 | **launch a fighter** `URQUAN FIGHTER` (requires `crew > 1`, spends 1 crew) |
| 21 | Utwig | — (in `+0x2F`) | 1 every 6 frames | — | **shield**: while the special key is held, absorbed damage accumulates in `+0x20` |
| 22 | Vux | `FUN_00054F80` → `FUN_00054D80` | 2 | `+0x27` = 7 | projectile: speed 100, durability 1, damage 0, sprite `0x56`, 80 frames, handler `FUN_00054C80` |
| 23 | Vyro-Ingo | `FUN_000556C0` → `FUN_000551C0` | 5 | 7 | **mine**: speed 0, durability 100, damage 6, sprite `0x59`, 200 frames |
| 24 | Xchagger | `FUN_00055CE0` → `FUN_00055890` | 3 | 4 | projectile: speed 240, durability 1, damage 0, sprite `0x5C`, 10 frames |
| 25 | Mycon (variant) | `FUN_0004DB30` | −40 | 0 | same as 13 |
| 26 | Colony (variant) | `FUN_000535F0` → `FUN_000532F0` | 2 | 0 | projectile: speed 160, durability 1, damage 1, sprite `0x1C`, 5 frames |

**About damage 0 on some projectiles (V, an important subtlety).** In the `+0x37` handler the
constructor reads the description fields as follows (see `weapon_spawn_missile` 0x49DB0):
`obj+0x1F = desc+0x0E`, `obj+0x22 = desc+0x10`. And `projectile_impact` 0x49AF0 takes the damage from
**`obj+0x22`** (`entity_take_damage(target, *(char*)(projectile+0x22))`), while for a non-ship object
`entity_take_damage` 0x46830 decrements **`+0x1F`** — that is, `desc+0x0E` is the projectile's
**durability** (how many times it can be shot down) and `desc+0x10` is the **damage**. The two fields
were labelled the other way round in `docs/melee/ships.md` and in the prototype.

Hence the "damage 0 projectiles": for K'tang/Owa/Vux/Xchagger/Clairconctlar `desc+0x10 = 0`, and the
effect goes through **their handler** (`FUN_0004FAF0`, `FUN_000523E0`, `FUN_00054C80`, `FUN_0004B720`,
…): they are not "dummies" but carrier projectiles with behaviour of their own **[U]** — they do not
need to be ported one-to-one into the prototype, it is enough to mark their `kind`.

## Special weapons that live in the per-frame `+0x2F` (V)

5 classes have no `+0x33` at all or an empty one, and their special weapon is implemented in `+0x2F`
(which is called from `ship_update_movement` every frame and **also** reads `+0x17 & 0x10`):

| cls | handler | how it works |
|---|---|---|
| 0 Ariloulaleelay | `FUN_0004A220` (431 bytes) | bit 0x10 + `+0x1A == 0` → `ship_add_energy(−3)`, sprite set `+0x4D`, flags `\|= 0x460`, `+0x20 = 5`, sound `+0x54`, `+0x1A = 2`; then in that state it cycles frames and moves the ship to a random point |
| 7 Harika/Yorn | `FUN_0004E1F0` (351) | bit 0x10 + `+0x1A == 0` + `crew > 1` → spends **1 crew**, applies thrust with temporary `+0x1D = 0x48`/`+0x1E = 0x0C`, creates a `Harika Flame` object, `+0x1A = 7` |
| 12 LK | `FUN_0004FF90` (336) | bit 0x10 + energy ≥ 2 → the object gets class 3 and colour `0x18`, flags `\|= 0x60`, `+0x20 = 6`, `+0x1A = 2`; over the next 6 frames the colour pulses `0x19…0x1D` — a "shield/pulse" |
| 14 Orz | `FUN_00051B10` (205) | bit 0x10 **and** turn bits 1/2 → creates an `ORZ TURRET` (handler `FUN_00051660`; the same code fires `ORZ MARINE` and removes 1 crew from the ship) |
| 17 Ploxis | `FUN_00052F30` (224) | like Utwig: while the object is in "mode" (`flags&8`) it holds a `+0x1A` timer, spends `−2` energy per cycle, switches sprite sets `0x47`/`0x49`, and replaces the collision handler with `FUN_00053020` (shield) |
| 21 Utwig | `FUN_00054B00` (306) | like Ploxis: while the special key is held (bit 0x10) it spends `−1` energy every 6 frames; the collision handler `FUN_00054AB0`: **all projectile damage accumulates in `+0x20`**, no crew is spent |

## The per-frame `+0x2F` handlers: map (V)

`+0x2F` is called from `ship_update_movement` 0x46FD0 every frame (including on the "warp" branch). 6
classes have none (`9, 13, 18, 19, 20, 25`). The rest:

| cls | `+0x2F` | size | what it does |
|---|---|---|---|
| 0 | `FUN_0004A220` | 431 | special weapon (teleport) |
| 1 | `FUN_0004AF70` | 83 | creates `CHMMR SPAWN ZAPSATS` (class 0), then **zeroes `def+0x2F`** — a one-shot initialiser |
| 2 | `FUN_0004B710` | 1 | empty |
| 3 | `FUN_0004BCB0` | 1 | empty |
| 4 | `FUN_0004C290` | 114 | `+0x27 = 0`; when the reload is over (`+0x19 == 1`) it gives the ship back sprite set `0x1D` and the `ship_on_hit` handler; a sound when firing without energy |
| 5 | `FUN_0004C9F0` | 59 | while the special key is held **or** the delay is running — clears the fire bits (`+0x17 &= 0xF7`, `+0x16 &= 0xF7`) |
| 6 | `FUN_0004CC80` | 8 | `+0x27 = 0` |
| 7 | `FUN_0004E1F0` | 351 | special weapon (flame) |
| 8 | `FUN_0004E8F0` | 304 | while the object is class 3 — cycles the colour `0x00…0x24`; bit 0x10 + `−5` energy → colour `0x20`, class 3, `+0x1A = +0x27`; otherwise it restores class 4 |
| 10 | `FUN_0004F570` | 54 | `+0x27 = 0`; holds `+0x19 = 1` while fire and flag `0x800` are set — blocks firing in FRIED mode |
| 11 | `FUN_0004FAE0` | 8 | `+0x27 = 0` |
| 12 | `FUN_0004FF90` | 336 | special weapon (shield pulse) |
| 14 | `FUN_00051B10` | 205 | special weapon (turret) |
| 15 | `FUN_00051F70` | 1 | empty |
| 16 | `FUN_00052A90` | 334 | **resurrection**: when the object is "dead" (flag 8) — with a chance of ≈ 25 % (`rand/0x147 < 0x33`) it creates `PKUNK PHOENIX`, sound 0xEAD, and the ship is alive again |
| 17 | `FUN_00052F30` | 224 | special weapon (shield) |
| 21 | `FUN_00054B00` | 306 | special weapon (shield) |
| 22 | `FUN_00054FE0` | 284 | in "flag 8" mode it moves the object to a random spot near its owner |
| 23 | `FUN_000553A0` | 27 | replaces the collision handler with `FUN_00055470` |
| 24 | `FUN_00055B50` | 1 | empty |
| 26 | `FUN_000535E0` | 1 | empty |

## **Correction:** `desc+0x0E` is projectile durability, `desc+0x10` is damage (V)

This was a mistake in `docs/melee/ships.md` and in `melee_weapons.py`/`battle.py` (the "damage" field
was taken from `desc+0x0E`). The proof is in the constructors and in the impact handler:

```c
// weapon_spawn_missile 0x49DB0
*(undefined1 *)((int)puVar4 + 0x1f) = *(undefined1 *)((int)param_1 + 0xe);  // +0x1f = desc+0x0E
*(char *)((int)puVar4 + 0x22) = (char)param_1[4];                            // +0x22 = desc+0x10

// projectile_impact 0x49AF0
cVar3 = *(char *)(param_1 + 0x22);              // param_1 — the projectile
entity_take_damage(param_2, cVar3);              // damage = +0x22 = desc+0x10

// entity_take_damage 0x46830
if ((*(ushort *)(param_1 + 0x1c) & 4) == 0) {    // not a ship (projectile/object)
    if (*(byte *)(param_1 + 0x22) < 0x65) {
        if ((int)param_2 < (int)(uint)*(byte *)(param_1 + 0x1f)) {
            *(byte *)(param_1 + 0x1f) -= param_2;   // +0x1f = desc+0x0E is decremented
            return;                                 // → this is DURABILITY
        }
        ... flag 0x40 (destroyed)
} else {
    cVar1 = ship_add_crew(*(int *)(param_1 + 0x3f), -param_2);   // ship: crew −= damage
}
```

Corroboration from the other side: `weapon_spawn_laser` 0x49CC0 hard-codes `obj+0x1F = 1` and
`obj+0x22 = 1` — a laser is both "pierced" by a single hit and deals 1 damage; `docs/melee/ships.md`
already noted that for a laser "damage is hard-coded `obj+0x22 = 1`", which now lines up with **damage**.

Consequences (V, from the data):

| class | race | durability (`+0x0E`) | damage (`+0x10`) |
|---|---|---|---|
| 2 | Clairconctlar | 4 | 5 |
| 3 | Colony | 1 | 2 |
| 4 | Daktaklakpak | — (does not fire; special projectile 4/1) | — |
| 6 | Exquivan | 2 | 1 |
| 7 | Harika/Yorn | 1 | 4 (in the salvo of 5: 2, 2, 4, 4, 4) |
| 8 | Herald | **12** | 4 |
| 9 | Human | 1 | 4 |
| 10 | Ur-Quan Kohr-Ah | 10 | 4 |
| 11 | K'tang | 1 | 2 (3 for player 2) |
| 12 | LK | 1 | 1 (2 for player 2) |
| 13 | Mycon | 10 | 10 |
| 14 | Orz | 2 | 3 |
| 15 | Owa | 2 | 4 |
| 16 | Pkunk | 1 | 1 |
| 17 | Ploxis | 1 | 2 |
| 18 | Spathi | 1 | 1 |
| 19 | Syreen | 1 | 2 |
| 20 | Ur-Quan Kzer-Za | 10 | 6 |
| 21 | Utwig | 1 | 1 |
| 23 | Vyro-Ingo | 100 | 4 |
| 24 | Xchagger | 1 | 1 (2 for player 2) |
| 25 | Mycon (variant) | 10 | 10 |
| 26 | Colony (variant) | 1 | 4 |

(the laser classes 0, 1, 22 — always 1/1)

For classes 11, 12, 24 the damage is computed as `(def+0x1C != 0) + N`, i.e. it depends on the byte that
`melee_spawn_ship` takes from the ship queue (V); the table records the value for `def+0x1C == 0`, and
the discrepancy is noted in `melee_weapons.py`.

So **durability** is "how many laser hits (damage 1) the projectile survives": Herald (12) and both
Ur-Quan (10) are almost impossible to shoot down, the Vyro-Ingo mine (100) practically is;
**damage** is how much crew a hit removes.

## Data found along the way (V)

| address | what | values |
|---|---|---|
| `0xC2E66` | offsets of the 5 Chmmr tractor beams (words) | 32, 68, 112, 168, 240 |
| `0xC3456` | the Pkunk "songs" (13 sounds) | 3758…3770 |
| `0xC2DD7` | Skiff special-weapon delay | 2 |
| `0xC3557` | Spathi special-weapon delay | 7 |
| `0xC2E5E` | Chmmr sounds next to the tractor | 0xE7D (3709), 0xE7E (3710) |

## What this means for the prototype

**The model (V, from the invocation above).** A special weapon in the prototype is:

* the input bit **`0x10`** (in `battle.Ship` — a separate flag, not part of `fire`);
* a counter **`sp_cd`** (`def+0x1A`) that ticks every frame and blocks the call;
* an energy check **`ship_add_energy(def, −cost)`**: not enough → the "no energy" flag and nothing
  happens;
* the **class effect** from the `SPECIAL` table (`Tools\game_sim\melee_weapons.py`).

**The `SPECIAL` table (V).** Per class: `kind`, `cost`, `cd` (frames), and for projectile specials —
`count/speed/hp/damage/sprite/anim/handler`, as for `+0x37`. The `--verify` cross-check parses the
`+0x33` handlers from the decompilation: `ship_add_energy(x, −N)` → price, `+0x1a = N | +0x27 | DAT_…` →
delay.

**Effect kinds (in the prototype).**

| kind | classes | what the prototype does |
|---|---|---|
| `shot` | 2, 3, 10, 11, 15, 18, 22, 24, 26 | a salvo of `count` projectiles with the special-weapon parameters |
| `mine` | 23 | a projectile with speed 0 (stands still) |
| `heal` | 5, 13, 25 | `+N` crew (not above the maximum) |
| `point_defense` | 9 | shoots down the nearest enemy projectiles (by their durability) |
| `tractor` | 1 | pulls the opponent's ship (adds velocity to it) |
| `teleport` | 6 | moves the opponent's ship to a random point |
| `fighter` | 20 | launches a fighter projectile, spends 1 crew |
| `song` | 16 | `+2` energy (free) |
| `shield` | 12, 17, 21 | while the key is held, projectile damage does not reach the crew (it accumulates as "charge") |
| `phase` | 0 | brief invulnerability/teleport |
| `none` | 8, 14, 19, 4 (partly) | nothing (Herald/Orz in the prototype have no special weapon) |

The unique mechanics (Dak Grabber, K'tang ghost, Syreen ghost, Pkunk Phoenix, Xchagger) are marked
`[G]/[U]` and are implemented in a simplified way — but `cost`/`cd`/class presence come from the EXE
**[V]**.

**Prototype simplifications.**

* the special-weapon key is **`E`** (in the original it is the 5th joystick button / the right mouse
  button; which keyboard key it is depends on the game's settings **[U]**);
* "holding" is not modelled: one frame with bit 0x10 = one attempt (in the original the handler is
  called every frame, so a burst is paced by `+0x1A`);
* special-weapon projectiles use the same prototype rules instead of movement handlers (homing only
  where `handler != 0`);
* the `shield`/`phase` effects — duration in frames **[G]**;
* Dak Grabber / ghost objects / Phoenix — simplified **[G]**.

## Commands

```powershell
py Tools\game_sim\melee_weapons.py            # armament table + special weapons
py Tools\game_sim\melee_weapons.py --selftest # table checks
py Tools\game_sim\melee_weapons.py --verify   # cross-check +0x37 and +0x33 against the decompilation
py Tools\game_sim\app.py --screen battle      # battle: Space — fire, E — special weapon
```
