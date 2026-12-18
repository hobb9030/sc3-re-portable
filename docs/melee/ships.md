# Melee Ship Classes: the `&PTR_DAT_000c1218` Record Table

This document describes the **Melee ship-class table** — the static data that the game copies into a
ship's working block. It is the first stage of the Melee track (HyperMelee/Melee, XL) tracked in
`KNOWN-ISSUES.md`: without these numbers neither the physics, nor the HUD, nor the special weapons can
be reproduced. Implementation: `Tools\game_sim\shipdefs.py` (table + parser + `--verify` + `--selftest`).
Evidence markers: `[V]` — verified against the disassembly/data, `[G]` — estimate, `[U]` — unknown.
Sprite sheets, sounds and the reference screenshots mentioned below are **not** published with this
repository: every table here is complete, and the underlying data is regenerated locally from the
reader's own game copy (the decompiled EXE and `obj2_full.bin`).

## Where the table lives (V)

An array of **29 pointers** in obj2 at VA **0xC1218** … `0xC1287` (the last element is `0xC1288`). Each
pointer is the VA of the start of a record; **27** records are usable (classes 0…26),
`[27] = 0xFFFFFFFF`, `[28] = 0`.

```
0xC1218: B0 2D 0C 00  → 0x0C2DB0 (class 0)
0xC121C: 0C 2E 0C 00  → 0x0C2E0C (class 1)
...
0xC1284: 70 0C 0C 00  → class 26
0xC1288: FF FF FF FF  → class 27 does not exist
```

The records are **not aligned** to a fixed stride: the distances between neighbouring pointers are 92,
100, 124, 184 bytes — there are "tails" between the records. Read them only through the pointers.

## Record size: 90 bytes (V)

`melee_launch` (0x45380) copies the record into the ship's working block:

```c
puVar9 = (ushort *)(&PTR_DAT_000c1218)[sVar6];
puVar10 = puVar8;
for (iVar7 = 0x16; iVar7 != 0; iVar7 = iVar7 + -1) {   // 22 dword = 88 bytes
    *(undefined4 *)puVar10 = *(undefined4 *)puVar9;
    puVar9 = puVar9 + 2;                                // ushort* += 2 → +4 bytes
    puVar10 = puVar10 + 2;
}
*puVar10 = *puVar9;                                     // one more word → 90 bytes
```

The working block *is* the "ship def": the object points at it through `+0x3F`
(`*(int *)(param_1 + 0x3f)` in every handler), and `melee_spawn_ship` 0x47710 appends the service
fields (`+0x1C`, `+0x2B`, `+0x2C`, `+0x3F`).

## Field map (V)

| Offset | Type | Field | Read by |
|---|---|---|---|
| `+0x00` | u16 | type = class + 1 | `melee_draw_hud_ships`: `get_cached_picture(0xC16AC + (type−1)·0x16)` |
| `+0x02` | char* | race ("Human") | `melee_fleet_list_*` 0x36350 |
| `+0x06` | char* | ship name ("Cruiser") | same |
| `+0x0A` | u32 | 0 | — |
| `+0x0E` | char* | AI pilot name ("Buck Rogers") | fleet list in HyperMelee |
| `+0x12` | u32 | 0 | — |
| `+0x16` | u8 | input: bit 0/1 — turn, 4 — thrust, 8 — fire | `ship_update_movement` 0x46FD0, `ship_update_weapons` 0x47130 |
| `+0x17` | u16 | state: 0x20 — "no energy", 0x100 — "warp" | `ship_apply_thrust` 0x46950, `ship_death_sequence` 0x47490 |
| `+0x18` | u8 | flag (bit 1 is cleared when `+0x58` is played) | `ship_death_sequence` |
| `+0x19` | i8 | weapon reload counter (reloaded from `+0x26`) | `ship_update_weapons` |
| `+0x1A` | i8 | second counter (weapon mode) | `ship_update_weapons` |
| `+0x1B` | i8 | regeneration delay (reloaded from `+0x22`) | `ship_add_energy` 0x46770 |
| `+0x1C` | u8 | 0 in every record; a byte from the queue at spawn time | `melee_spawn_ship`, handlers (`(def+0x1C != 0) + 2`) |
| `+0x1D` | u8 | **max speed** | `ship_apply_thrust`: `*(byte)(def+0x1D) * 2` in 16.16 |
| `+0x1E` | u8 | **acceleration per frame** | `ship_apply_thrust`: `*(byte)(def+0x1E) * 2` |
| `+0x1F` | i8 | **energy regeneration per frame** | `ship_update_movement`: `ship_add_energy(def, +0x1F)` |
| `+0x20` | i8 | **shot cost** | `ship_update_weapons`: `ship_add_energy(def, −0x20)` |
| `+0x21` | u8 | [U] (handlers write 1) | — |
| `+0x22` | u8 | **regeneration delay** after a shot | `ship_add_energy`: `def+0x1B = def+0x22` |
| `+0x23` | i8 | pause between turns (frames) | `ship_update_movement` |
| `+0x24` | i8 | **turn step** per frame (1/256 of a revolution) | `ship_update_movement` |
| `+0x25` | i8 | pause between thrust activations | `ship_update_movement` |
| `+0x26` | i8 | **delay between shots** (frames) | `ship_update_weapons` |
| `+0x27` | u8 | [U] (handler counter, zeroed / set to 0x0E) | — |
| `+0x28` | u8 | [U] (handlers write 2/5/6) | — |
| `+0x29` | u16 | class flags; only the low 2 bits reach the object (`& 3 \| 0x10C`) | `melee_spawn_ship` |
| `+0x2A` | u8 | [U] | — |
| `+0x2B` | i8 | **crew** (start value = from the queue) | `ship_add_crew` 0x467E0, `entity_take_damage` 0x46830 |
| `+0x2C` | i8 | **max crew** (`max(+0x2C, crew from the queue)`) | `melee_spawn_ship`, HUD |
| `+0x2D` | i8 | **energy** | `ship_add_energy` |
| `+0x2E` | i8 | **max energy** | `ship_add_energy`, HUD |
| `+0x2F` | code* | per-frame handler | `ship_update_movement`: `if (def+0x2F) call` |
| `+0x33` | code* | special-weapon handler | `ship_update_weapons`: `if (def+0x33) call` |
| `+0x37` | code* | **shot**: returns an array of objects (count in the low byte) | `ship_update_weapons` |
| `+0x3B` | code* | ship initialiser at spawn time | `melee_spawn_ship`: `(**(code**)(def+0x3B))(obj)` |
| `+0x3F` | u32 | overwritten with a back-reference to the object | — |
| `+0x43` | code* | [U] handler, non-zero in almost every record | — |
| `+0x4B` | 5×u8 | **sprite sets** | `sprite_sets_preload_list(def+0x4B, 5)` |
| `+0x50` | 4×u16 | **shot sounds** | `sfx_prepare_list(def+0x50, 4)`, `play_sfx(def+0x50)` |
| `+0x58` | u16 | **death sound** | `ship_death_sequence`: `play_sfx(def+0x58)` |

The values of `+0x1D/+0x1E/+0x22/+0x2D/+0x2E` are a **template**: the initialiser (`+0x3B`) may
overwrite them. Example (V): class 9 (Human Cruiser), `FUN_0004EE40` sets speed `0x1C` = 28 (24 in the
record), regeneration delay 5, max energy `0x18` = 24 and current energy 24 (18 in the record).

## Two dictionaries: sounds and HUD pictures (V)

The sounds are taken from the record and match `Tools\game_sim\sfx.py` (`SHIP_SOUNDS`) exactly:

| class | `+0x50…+0x56` | `+0x58` |
|---|---|---|
| 3 Colony | 3720, 0, 3715, 0 | 3803 |
| 4 Daktaklakpak | 3716, 3717, 3718, 3719 | 3804 |
| 9 Human | 3731, 0, 3732, 0 | 3809 |
| 20 Ur-Quan Kzer-Za | 3779, 3781, 3780, 3782 | 3820 |

The HUD pictures are two separate tables with stride **0x16** (`melee_draw_hud_ships` 0x3ED30), index =
`type − 1` = class number: `DAT_000c16ac` → 20×20 sprite (`0x4D, 0x4E, 0x4F, 0x50, 0x51, …, 0x54`/`0x62`
for variants 25/26), `DAT_000c16b0` → 24×20 icon (`0x6B … 0x86`, `0x72`/`0x7F` for the variants). The
values are `shipdefs.HUD_SPRITES` / `HUD_ICONS`.

## Reference frame `Battle_two_ships.png` is class 3 plus class 4 (V, correction)

Earlier, in `docs/subsystems/screens.md` and in `battle.py`, the reference frame was labelled
"class 9 / class 4", and the crew values (40/10) were considered hand-picked. It is now clear: **the
crew and energy of the reference frame are exactly the values of the class records**.

* player 0 — **class 3 (Colony)**: the record gives 40 crew, 10 energy; HUD sprite `0x50`, icon `0x6E`;
  bar width `(40+10)·2 + 0x36 = 154` px — matches the black backing of the reference frame (x 12…163)
  and the icon position (x 116…139);
* player 1 — **class 4 (Daktaklakpak Vivisector)**: 20/20 crew, 10/10 energy, sprite `0x51`, icon
  `0x6F`.

Picture check: the reference icon of player 0 is **byte-identical** to `STAR000#0x6E` (0 mismatches out
of 480 px), while `0x75` (class 9) gives 121 mismatches. Sprites `0x57` and `0x50` turned out to be
identical pictures — which is why the earlier "class 9" label matched pixel-wise and went unnoticed.

Consequence: `battle.py` takes its demo ships from `shipdefs.def_ship(3/4)`; the reference metric is
unchanged — **index 0.9971**, palette 255/256, ΔRGB 0.26.

## The class table (V)

All 27 records (generated by `py Tools\game_sim\shipdefs.py`):

```
cls type race                ship           speed accel regen cost delay turn fire crew/max  energy/max
 0   1  Ariloulaleelay      Skiff           40  40   1     2      6   12    1   6/6      20/20
 1   2  Chmmr               Avatar          35   7   1     2      1    4    0  42/42     42/42
 2   3  Clairconctlar       Pinnacle        26   5   1     5      5    4    6  40/40     20/20
 3   4  Colony              —               30   6   2     1      6    4    3  40/40     10/10
 4   5  Daktaklakpak        Vivisector      40   3   1     5      7    8   49  20/20     10/10
 5   6  Doog                Constructor     24   3   1     1      9    4    0  40/40     10/10
 6   7  Exquivan            Enigma          35   7   1     3      7    8    8  20/20     10/10
 7   8  Harika/Yorn         Ravager         20   1   2     5      4    8   11  20/20     10/10
 8   9  Herald              Eradicator      30   1   1    10      4    4   11  42/42     42/42
 9  10  Human               Cruiser         24   3   1     9      8    8   10  18/18     18/18
10  11  Ur-Quan Kohr-Ah     Marauder        30   6   1     6      4    4    6  42/42     42/42
11  12  K'tang              Crippler        25   1   1     4      2    4    4  20/20     20/20
12  13  LK                  Sanctorum       30   2   1     1      7    8    0  20/20     20/20
13  14  Mycon               Podship         27   9   1    20      4    4    5  20/20     40/40
14  15  Orz                 Nemesis         35   5   1     6      6    8    4  16/16     20/20
15  16  Owa                 Voyager         25   1   1    10      7    4   12  20/20     20/20
16  17  Pkunk               Fury            64  16   0     1      0   12    0   8/8      12/12
17  18  Ploxis              Plunderer       36   3   1     5      3    8    7   4/4      20/20
18  19  Spathi              Eluder          48  12   1     2     10    8    0  30/30     10/10
19  20  Syreen              Penetrator      36   9   1     1      6    8    8  12/42     16/16
20  21  Ur-Quan Kzer-Za     Dreadnought     30   6   1     6      4    4    6  42/42     42/42
21  22  Utwig               Jugger          36   6   0     0    255    8    7  20/20     10/20
22  23  Vux                 Intruder        21   7   1     1      8    3    0  20/20     40/40
23  24  Vyro-Ingo           Invader         45   3   1     1      6    8    3  10/10     10/10
24  25  Xchagger            Exclave         25   1   1     1      3    4    0  20/20     10/10
25  26  Mycon (variant)     Podship         27   9   1    20      4    4    5  20/20     40/40
26  27  Colony (variant)    —               30   6   2     1      6    4    3  40/40     20/20
```

Classes 25 and 26 are variants of Mycon/Colony: they differ in the death sound (3825/3826), the sprite
set (`+0x4B`) and the handlers, but not in characteristics (the Colony variant has 20 energy instead of
10).

Observations (V, from the data): Pkunk Fury is the fastest (64) and has no regeneration; Utwig Jugger
has `+0x22` = 255 (energy regeneration effectively disabled); Syreen has 12 starting crew with a
maximum of 42 (the "steal" shield); Mycon fires for 20 energy out of 40; 6 classes (`9, 13, 18, 19,
20, 25`) have no per-frame handler (`+0x2F` = 0), 3 (`0, 14, 21`) have no special weapon (`+0x33` = 0),
but the shot handler `+0x37` is present in all 27.

## The handlers are obj1 code (V)

The five pointers `+0x2F/+0x33/+0x37/+0x3B/+0x43` point at obj1 code (0x04A040…0x055930). Verified: the
addresses hold x86 prologues (`53 52 8B 50 3F …`), and they appear in the decompilation as
`FUN_0004xxxx` with `callers=0` — nothing calls them directly, only through the class record. That is
why their names are "faceless", but the bodies are readable: for example `FUN_0004ECD0` (Human Cruiser
shot) creates an object with `weapon_spawn_missile` named **"Human Missile"**, and `FUN_0004EE40` (the
Human initialiser) fixes up speed and energy.

Porting these 27×5 functions into the prototype is stages 2–4 of the Melee track; here they are needed
as **identifier addresses** for a behaviour (they live in the `fn_*` fields of `shipdefs`).

## Converting to prototype units (V/U)

`ship_apply_thrust` multiplies the speed/acceleration byte by 2 and works in 16.16; **one melee world
unit = one screen pixel** (V): `melee_world_to_screen_x` 0x3E010 gives
`screen = DAT_000c198c/2 + world − camera·0x10000`, the world is a torus wrapping at ±5000 units
(threshold `0x13880000`), the camera follows the ships (`melee_camera_center_on_ships` 0x3F000);
start positions are `(short)rnd % 10000 << 16` (`melee_spawn_ship`).

Hence `speed_per_frame = 2·speed` px and `turn_step = turn_rate` (1/256 of a revolution per frame).

The melee scene frame rate is `[V]` (`melee_frame_step` 0x3FBE0 limits a frame to `get_ticks() + 0x28` =
40 ms → **25 fps**; `shipdefs.FPS = 25`, see `docs/melee/scene.md`); `shipdefs.proto_params(cls,
fps=None)` returns both the per-frame values (`speed_per_frame`, `accel_per_frame`, `turn_step`) and
px/s. The ordering is preserved: Pkunk (64) is more than twice as fast as Colony (30).

## Combat physics (stage 2 — done)

`battle.py` was rewritten as a **frame-based** model: the parameters come from the class record, and
the counters tick in frames, as in the game.

| mechanic | original | record field | in the prototype |
|---|---|---|---|
| max speed | `ship_apply_thrust` 0x46950: `(byte)·2` in 16.16 | `+0x1D` | `Ship.speed = 2·speed` px/frame |
| acceleration | same: `(byte)·2` | `+0x1E` | `Ship.accel = 2·accel` px/frame² |
| turn step | `ship_update_movement` 0x46FD0: `angle ±= (char)` | `+0x24` | `Ship.turn_step` (1/256) |
| turn pause | `obj+0x23 = def+0x23` after a turn | `+0x23` | `Ship.turn_cd` |
| thrust pause | `obj+0x25 = def+0x25`, the thrust frame is skipped | `+0x25` | `Ship.thrust_cd` |
| regeneration | `ship_add_energy(def, +(char))` | `+0x1F` | `Ship.regen` |
| regeneration delay | `def+0x1B = def+0x22` after any successful shift | `+0x22` | `Ship.regen_cd` |
| shot cost | `ship_add_energy(def, −(char))` | `+0x20` | `Ship.shot_cost` |
| reload | `def+0x19 = def+0x26` | `+0x26` | `Ship.cooldown` (frames) |
| crew / maximum | `ship_add_crew` 0x467E0 | `+0x2B/+0x2C` | `Ship.crew/max_crew` |
| energy / maximum | `ship_add_energy` | `+0x2D/+0x2E` | `Ship.energy/max_energy` |

What follows from the handler code (V):

* **inertia has no friction** — the velocity vector is preserved until thrust is applied (friction was
  removed in the prototype, `step()` moves the ship by `v` px per frame);
* **thrust does not happen every frame**: while `obj+0x25 != 0` the thrust frame is skipped, so the
  effective acceleration is `accel/(thrust_delay+1)`; class 3 (Colony) has a pause of **2**, class 16
  (Pkunk) — of **0**;
* **turning only by input bits 0/1 and with a pause**; the pause ticks while the player holds the turn;
  the step is an integer number of 1/256, i.e. the ship can aim only to within `turn_rate/2` (Colony 4
  → ±2 units = ±2.8°);
* **regeneration comes in "batches"**: a successful energy shift sets the delay `+0x22`, so the actual
  inflow is `regen/(recharge_delay+1)` per frame (Colony: 2/7);
* **firing is possible only with crew > 0** and energy ≥ cost (otherwise the game sets the "no energy"
  flag `+0x17 & 0x20`).

**Prototype simplifications ([G]/[U]).**

* melee frame rate — **V: 25 fps** (`get_ticks()+0x28` = 40 ms, `shipdefs.FPS`); the isometric view is
  the default view (`docs/melee/scene.md`);
* projectile speed, damage and projectile count — **from the class handler** (see the weapon table
  below); the homing turn `HOMING_TURN` = 0.3 rad/frame for the classes with a movement handler is
  **[G]** (each race has its own law, `FUN_0004EA70` and others);
* a hit is tested **as a segment** "previous position → new position": projectiles travel up to
  240 px/frame, so a point test would skip them — **[G]**;
* world torus: the camera is static in the prototype (otherwise the reference frame would shift), and a
  ship leaving the clip is moved to the opposite side — **[G]**;
* thrust reverse (S) is a prototype extension, the record only has the thrust bit `0x04` **[G]**.

Checks: the "combat physics" block in `app.py --selftest` (acceleration/thrust pause, turn step, cost
and reload, regeneration with delay, inertia, swept hit) and the combat runs: class 3 versus class 4
reaches a victory (≈70 s, 25–27 hits out of 72 shots), class 16 versus 20 as well (≈56 s). The reference
combat metric is unchanged — **0.9971**.

## Armament (stage 3 — done; the fields were corrected in the process)

`ship_update_weapons` 0x47130 calls the **class shot handler** —
`(&PTR_DAT_000c1218)[cls] + 0x37`. Each handler fills in a "shot description" structure and calls one of
two constructors:

* **`weapon_spawn_missile` 0x49DB0** — a `MISSILE` object: speed = **2·(+0x0C)** world units per frame,
  **durability** `+0x0E` → `obj+0x1F`, **damage** `+0x10` → `obj+0x22`, sprite set `+0x1B` (`def+0x4C`
  for classes 3 and 26), movement handler `+0x15`;
* **`weapon_spawn_laser` 0x49CC0** — a `LASER` object (class 2): speed = **4·(+0x12)** per frame,
  durability and damage are hard-coded `obj+0x1F = obj+0x22 = 1`, `+0x15` is a **colour**, not a
  handler.

> **Correction (V, `docs/melee/weapons.md`).** This document earlier said "`+0x0E` — damage type →
> `obj+0x22`, `+0x10` — flags". That is wrong: the constructor writes `obj+0x1F = desc+0x0E`,
> `obj+0x22 = desc+0x10`; `projectile_impact` 0x49AF0 takes the **damage** from `obj+0x22`
> (= `desc+0x10`), and `entity_take_damage` 0x46830 decrements `obj+0x1F` (= `desc+0x0E`,
> **durability**) for a non-ship object. So `+0x0E` is the projectile's durability (how many hits it
> survives) and `+0x10` is the damage dealt to crew.

Description structure: `+0x00/+0x04` x/y (16.16), `+0x08` flags, `+0x0A` word "recoil" (shift of the
spawn point backwards), `+0x0C` speed, `+0x0E` **durability**, `+0x10` **damage**, `+0x12` angle, `+0x13`
frame, `+0x15` handler, `+0x19` sprite frame number, `+0x1B/+0x1C` sprite sets.

The table was taken from the decompilation (`Tools\game_sim\melee_weapons.py`, `--verify` checks it back
against `sc3_decompiled.c`):

```
cls race              type     n durability damage px/frame sprite handler    frame
 0  Ariloulaleelay     laser    1    1    1     60      -      -          -
 1  Chmmr              laser    1    1    1    120      -      -          -
 2  Clairconctlar      missile  5    4    5    160    0x15    -          8
 3  Colony             missile  1    1    2    160  def+4C  FUN_004BC00  15
 4  Daktaklakpak       —        —    —    —      —      —      —          —
 5  Doog               missile  1    1    1    160    0x23    -         15
 6  Exquivan           missile  1    2    1     70    0x25  FUN_004CC90  64
 7  Harika/Yorn        missile  5    1    4     80    0x27    -         30
 8  Herald             missile  1   12    4    240    0x2A    -         15
 9  Human              missile  1    1    4     80  0x2C/2D FUN_004EA70  60
10  Ur-Quan Kohr-Ah     missile  1   10    4    128    0x2F  FUN_004F0C0  64
11  K'tang             missile  1    1    2    160    0x35    -         12
12  LK                 missile  1    1    1    120    0x37    -         15
13  Mycon              missile  1   10   10     64    0x39  FUN_0050120 130
14  Orz                missile  1    2    3    240  0x3C/3E   -         12
15  Owa                missile  1    2    4     80    0x42  FUN_0051F80  60
16  Pkunk              missile  1    1    1    192    0x46    -          5
17  Ploxis             missile  1    1    2     80    0x48  FUN_0052D50  60
18  Spathi             missile  1    1    1    240    0x06    -         10
19  Syreen             missile  1    1    2    240    0x4E    -         10
20  Ur-Quan Kzer-Za     missile  1   10    6    160  0x50/51   -         20
21  Utwig              missile  2    1    1    240    0x54    -         10
22  Vux                laser    1    1    1    156      -      -          -
23  Vyro-Ingo          missile  1  100    4      0    0x58  FUN_00553C0   4
24  Xchagger           missile  2    1    1    160    0x5B    -         10
25  Mycon (variant)    missile  1   10   10     64    0x39  FUN_004D7A0 130
26  Colony (variant)   missile  1    1    4    200  def+4C  FUN_0053530  15
```

What follows from this (V, from the data):

* **speeds from 60 to 240 px/frame** — for Herald, Orz, Spathi, Syreen, Utwig (240) the projectile is
  almost twice as fast as any ship (max. 128 for Pkunk);
* **durability** from 1 (Human, Colony) to 12 (Herald) and 100 (Vyro-Ingo mine) — that is how many hits
  (laser = 1) the projectile survives; **damage** from 1 (Pkunk, Spathi, Utwig) to 10 (Mycon) and 6
  (Ur-Quan Kzer-Za);
* **salvos**: Clairconctlar and Harika/Yorn fire **5** projectiles each, Utwig and Xchagger — **2**
  each (their handlers call the constructor in a loop), while LK fires **one** (an earlier revision
  wrongly had 2: the value had not been taken from `FUN_0004FD60`);
* **Vyro-Ingo mine**: speed `+0x0C` = 0 plus its own movement handler — the projectile stands still
  (it lives 10 s in the prototype);
* **10 classes** have a `+0x15` handler (3, 6, 9, 10, 13, 15, 17, 23, 25, 26) — their projectiles are
  "guided": in the prototype this is homing **[G]**;
* **Daktaklakpak (class 4) does not fire**: `+0x37` = `FUN_0004BD20` (61 bytes) only toggles the sprite
  set 0x1D↔0x1E; its attack goes through the handlers `+0x33` (special weapon) and `+0x2F` (per-frame);
* for the laser classes `+0x15` is a **colour** (10 for Vux), not a handler: lasers fly straight.

**Prototype simplifications.** Speed/durability/damage/projectile count come from the table (V); the
salvo spread `SALVO_SPREAD` = 0.06 rad is **[G]** (in the handlers the projectile positions are placed
individually); the homing turn `HOMING_TURN` = 0.3 rad/frame is **[G]** (each race has its own law); the
mine lives 10 s **[G]**. Damage is taken from `desc+0x10` (V), and durability is used by the Human point
defence (`docs/melee/weapons.md`).

The "combat weapons" test in `app.py --selftest`: Human 80 px/frame, durability 1, damage 4; Herald
240 px/frame, durability 12, damage 4; class 2 salvo = 5 projectiles; class 23 mine (speed 0, durability
100, damage 4); a Human hit removes exactly 4 crew; class 4 has no weapon. `melee_weapons.py
--selftest` — 31 checks, `--verify` — cross-check against the decompilation (armament and special
weapons).

## HyperMelee fleets and auto-resolve (stages 4–5 — done)

**Fleet (V).** Each player has their own fleet:

* `DAT_000c162c` — the **slots**: 25 ships of 2 bytes each (`0x32` bytes per player); a slot holds the
  ship **class**, `0xFFFF` = empty;
* `DAT_000c1288` — fleet state (`0x1c` bytes): `+0` the count, then per-class counters;
* `DAT_000c1694` — the player's **points** (start **2500** each);
* `DAT_000c1284` — the selected slot; `DAT_000e5e50` — the per-ship crew queue.

**Class cost and availability (V).** Record `0xC16B6 + cls·0x16`: `+0x00` u8 — availability (0 for the
variants 25/26), `+0x02` u16 — **cost in points**: Colony 90, Human 27, Herald 57, Vyro-Ingo 10, Utwig
76, Pkunk 52, Chmmr 65, Spathi 53 (the full table is in `Tools\game_sim\melee_fleet.py`).

**Fleet generation (V, `melee_fleet_generate` 0x45310).** Up to 25 random available classes; before
adding, the check `opp_points < cost + own_points → break`, after it — `own_points >= opp_points →
break`. That is, **the fleet is built exactly up to the opponent's points**.

**Auto-resolve (V, `battle_autoresolve` 0x2CC00 + `battle_duel_round` 0x2CDA0).**

1. a random ship of the attacker from the first fleet;
2. the responder is the strongest one by the `battle_matrix` (address **`0xC0B68`**, stride `0x1D`):
   `max matrix[attacker][defender]`;
3. the duel: `chance = max(10, matrix[a][b])` and `max(10, matrix[b][a])`, the sides strike in turn,
   damage `(rand()%100 · 10 · chance + 5000) / 10000` to the opponent's crew, until one side runs out
   of crew;
4. the losing ship is removed, repeat from step 1; the losing fleet is destroyed.

Strength matrix (V): Spathi is the strongest (66…79), Chmmr 41…50, Ur-Quan 33…41, Colony 17…23,
Vyro-Ingo 4…15; K'tang and Pkunk are zeros (raised to 10 in the duel).

**What the prototype implements.**

| change | where |
|---|---|
| new module: `Fleet`/`FleetShip`, the `COST`/`AVAIL`/`MATRIX` tables, `generate` (up to the opponent's points), `duel_round`, `autoresolve`, `--selftest` (18 checks), `--verify` (cost, availability and the whole 29×29 matrix are checked against `obj2_full.bin`) | `Tools\game_sim\melee_fleet.py` |
| `Battle(fleets=…)`: ships come from the fleets, after a death the next ship enters the field (`melee_launch_next_ship` 0x44F50), the battle runs until a fleet is wiped out | `Tools\game_sim\battle.py` |
| HyperMelee: `App.melee_fleet(player)` (lazy generation), buttons 4/9 "Setup Player1/2 Fleet" rebuild the fleet, a fleet summary on screen, "Fight" → prebattle → battle with fleets, end of battle → back to HyperMelee | `Tools\game_sim\app.py` |
| fleet skirmish in the world: `App.fleet_battle` — auto-resolve by the strength matrix, the losing fleet is destroyed (`fleet_destroy`), the winner's crew is updated; a battle of **the player** (fleet 0) does not go to auto-resolve | `Tools\game_sim\app.py` |

**Simplifications.** "Setup Fleet" in the prototype **rebuilds** the fleet with the generator instead of
providing the screen editor `melee_fleet_setup_screen` 0x3A280 (which has a class-by-class list and the
points) — that is still outstanding; ship selection before a battle
(`melee_ship_select_screen` 0x3BDA0) is simplified: the first ship of the fleet is taken. The special
weapon `+0x33` and the per-frame handlers `+0x2F` are implemented — see the special-weapons section
below and `docs/melee/weapons.md`.

Tests: `melee_fleet.py --selftest` — 18 checks, `--verify` — OK; in `app.py --selftest` the "fleets"
block (generation, Setup Fleet, auto-resolve, ship chain, return to menu) and the "auto-resolve in the
world" block (fleet skirmish 71/72, refusal of auto-resolve for the player's fleet).

## Special weapons (stage 4 — done)

The full analysis is in `docs/melee/weapons.md`. In short (V):

* the `+0x33` handler is called **every frame** from `ship_update_weapons` and checks the key itself —
  input bit **`0x10`** (`def+0x17 & 0x10`), the `def+0x1A` delay and the price through
  `ship_add_energy(def, −N)`;
* the `SPECIALS` table in `melee_weapons.py`: 24 handlers, effect kind, price, delay; in 5 classes (`0,
  12, 14, 17, 21`) the special weapon lives in the per-frame `+0x2F` handler instead;
* `battle.Ship`: `sp_cd` (`+0x1A`), `try_special()`/`can_special()`, effect kinds
  (`shot/mine/heal/point_defense/tractor/teleport/fighter/steal/turret/song/shield/phase`); `Battle`
  applies the effect, the AI triggers the special weapon by simple rules **[G]**;
* the key in the prototype is **E**;
* the "combat special weapons" test in `app.py --selftest` (Daktaklakpak −3/10/120, Human shoots down a
  projectile, Mycon +4 for 40, Kohr-Ah −21/9, Pkunk +2, Herald without a special weapon, Kzer-Za
  fighter, Vyro-Ingo mine).

## What remains (stages 4–5 — partly)

1. ~~Class table~~ — **done** (`shipdefs.py`, field map above);
2. ~~Combat physics by the fields `+0x1D..+0x26`~~ — **done**;
3. ~~Projectile types by the 27 `+0x37` handlers~~ — **done**;
4. ~~Fleets (points, generation, auto-resolve)~~ — **done**; ~~special weapon `+0x33`~~ — **done** (see
   above and `docs/melee/weapons.md`); still outstanding: the **fleet editor**
   `melee_fleet_setup_screen` 0x3A280 and the **ship select screen** `melee_ship_select_screen` 0x3BDA0
   with pictures;
5. `[G]/[U]`: melee frame rate, salvo spread, projectile homing law, mine lifetime, auto-resolve rounds
   run without regard to fleet positions; the unique special-weapon effects (Dak Grabber, K'tang ghost,
   Syreen ghost, Pkunk Phoenix, Orz turret) are simplified — `docs/melee/weapons.md`.

## Commands

```powershell
py Tools\game_sim\shipdefs.py             # class table
py Tools\game_sim\shipdefs.py --selftest  # 35 checks
py Tools\game_sim\shipdefs.py --verify    # cross-check the built-in table against obj2_full.bin
py Tools\game_sim\melee_weapons.py        # tables: armament + special weapons
py Tools\game_sim\melee_weapons.py --selftest  # 31 checks
py Tools\game_sim\melee_weapons.py --verify    # cross-check `+0x37` and `+0x33` against the decompilation
py Tools\game_sim\melee_fleet.py          # fleets: cost, generation, auto-resolve
py Tools\game_sim\melee_fleet.py --selftest
py Tools\game_sim\melee_fleet.py --verify
py Tools\game_sim\app.py --screen hyper_melee --smoke 700
py Tools\game_sim\app.py --screen battle --smoke 700
```
