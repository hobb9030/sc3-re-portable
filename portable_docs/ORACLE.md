# The oracle: comparing the port with a running copy of the game

Every ported function is verified *locally* — `Tools/rebuild/equiv.py` runs it
next to the image's own code, the self test compares its numbers with the bytes
of `SC3.EXE` — and nothing verified the port **as a whole**.  That gap is why the
port behaved "like a prototype": a collection of locally correct functions, with
no measurement of whether a *run* of the game matches a run of the original.

This document describes the instrument that closes the gap, and the first thing
it found.

## What a trace is

`sc3_portable.exe --trace FILE` writes one line per frame (and one per state
change) to `FILE`.  The format is text, LF, one record per line, `#` starts a
comment:

| tag | what it records |
|---|---|
| `#` | `# sc3trace 1` — the header |
| `F <n> mode= day= time= rng= colonies=` | one frame of the interface loop (`game_interface_loop`) |
| `M <n> mframe= loop= rng= objs= hash= state= abort= quit= paused= a= b= s0=… s1=…` | one simulated frame of the melee wrapper: the RNG value, the melee's counters, the FNV-1a hash of the object list (class, facing, hit points, colour, position, velocity, flags, life, wait counters), and the two ships' keys/crew/energy/f47/f1d/f1e |
| `B 0 ticks= rng=` / `B 1 seed= rng=` | a battle begins — the RNG is reseeded from the clock here, which is the original's own behaviour |
| `O+ live= name=` / `O- live= name= cls=` | the object pool hands an object out / takes it back (weapons, ion trails, effects) |
| `A rng= … crew= f47= f49= ww= sw= keys=` | exactly what the class AI is handed: the three target slots (mode, angle, distance, present) |
| `S rng= … name= flags= mass= life= vang= …` | one candidate the AI's scan looks at, with every field the branches read |
| `W in …` / `W o0 …` / `W hit0 …` | a trial shot: the weapon's objects and the collision's answer |
| `C kind= … sa= sb= …` | the inputs of `melee_check_collision` |

The tags below `M` are diagnostic levels: they are off unless the trace is on,
they cost one `game_trace_enabled()` test per call, and they exist because the
first divergence had to be chased from "an object count differs" down to "this
pixel test read the wrong byte".

The trace never changes the game: `game_trace_line` formats into a file and
returns, and every call site is guarded by `game_trace_enabled()`.

## The comparer

```bat
build\win32\bin\Release\sc3_portable.exe --backend null --melee --loop ^
    --fleet 2 --seed 1234 --data ..\sc3_game --frames 1 --trace a.trace
:: ... the same command again into b.trace ...
py tools\oracle\compare.py a.trace b.trace
```

It walks the two files line by line and stops at the **first** differing record,
naming the fields (`rng=`, `objs=`) or, for the positional records, the token
(`token 4 A=3,0,65535,0 B=1,168,1,1`).  Everything after that record is a
consequence; comparing only the final state would say "different" and nothing
else.  Exit codes: 0 agree, 1 differ, 2 unreadable.

## What it found: the port was not even self-consistent

The known open bug was `--melee --loop` not being repeatable: 2278 frames of the
wrapper usually, 2438 about one run in four, with the same seed — and the notes
insisted it was not the seed (a pinned seed and a frozen clock both changed
nothing).

The trace, run eight and then thirty times, gave the same answer every time until
it did not.  Then the walk down the records:

1. **`objs=34` against `objs=35`** at frame 1352, `hash=` differing, everything
   before it byte identical — one extra object.
2. `O+`/`O-`: the extra object was an **ion trail**.  The trail is spawned by a
   thrusting ship, so the ship's keys were the suspect.
3. `M`: the ships' `keys` differed — `0x90` against `0x84`, i.e. *thrust* held in
   one run and not in the other — with the object hash, the RNG value and every
   other traced field identical.
4. `A`: the class AI was handed a different *threat slot* (`3,0,65535,0` against
   `1,168,1,1`) although every candidate (`S`) was identical.
5. `W`: the trial shot's own object was identical, and `sub_0480a0` answered
   **1** in one run and **0** in the other.
6. `C`: `melee_check_collision` had the same kind, the same sprites (a hash of
   the sprite's pixels!), the same positions — and answered differently.

### The mechanism

`melee_ray_hit_test` (0x3FE10's neighbour, `wip/mpixwip.c`) clamps the ray's
start only *below zero*:

```c
px = (short)(fixmul(x0 - bx, 0x5D63) >> 16);
if (px < 0) px = 0;
py = (short)(fixmul(y0 - by, 0x5D63) >> 16);
if (py < 0) py = 0;
p = *sp->pixels + px + py * sp->w;      /* px/py are NOT bounded above */
```

so a ray that starts past the sprite's last row or column reads **behind the
sprite's pixel buffer**.  In DOS those bytes are part of the same memory block
and never change, so the original's answer is stable — a replay of the original
is repeatable.  On a host they are the next heap allocation: the answer changed
from run to run, one time in seven, and the whole battle went with it.

This is exactly the case `PORTING.md` item 5 covers ("a bounds check where the
original reads out of bounds, documented at each place").  The port now clamps
both ends of the start (and says so at the code), and the wrapper became
repeatable:

| run | before | after |
|---|---|---|
| `--melee --loop --fleet 2 --seed 1234` | 2278 frames usually, 2438 in ~1 run of 4 | **9810 frames on the reference data dir - the count follows the machine's clock (1455 on a five-file staging), so the port's oracle here is the `--trace` comparison and `--autoplay`'s 2119, not this number** |
| `--melee --autoplay 3000 --fleet 2 --seed 1234` | 2119, winner 1, 11 940 px, 120 colours | **unchanged** (that driver never reaches the wrapper's trial shot) |
| `--backend null --play --menu-choice 1 --frames 300` | 26 colonies, mode 1 | **unchanged** |

A self test pins the check: an 8-by-1 sprite whose last column is the only solid
one, in a 64-byte buffer of transparent slack, and a ray that starts five columns
past it — the clamped read tests the last column (a hit), an unclamped one reads
the slack (no hit).  The two checks fail when the clamp is removed.

### The second find, and why it was left explicit

`ship_ai_scan_targets` initialises its five target slots' `obj`, `dist` and
`mode` and leaves `f4` (+0x04) alone; the image's own code does the same (its
dwords at `[esp+eax*8+0x54]`/`+0x59`/`+0x5B`, and nothing at `+0x58`).  A slot
whose mode is never set therefore hands the class AI an **uninitialised angle** —
stable stack garbage under DOS, not on a host.  The port now sets it to 0 and
documents the place; it is the same class of problem as the ray's read, and it
was *not* the cause of the observed divergence (with it initialised, the
2278/2438 split persisted until the ray test was clamped).

## The DOS side

### The port's half: `--state-save` and `--state-save-startup`

```bat
:: the state right after init_game_subsystems - the moment the DOS main writes it
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --state-save G:\...\port-startup.sav --state-save-startup --data ..\sc3_game --frames 1
::   play: the state after init_game_subsystems: save_game -> G:\...\port-startup.sav
::   (a fresh state: this is the file to compare with the retail RESTART.DAT)
:: and the menu's New Game up to the prologue (a round trip through RESTART.DAT)
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --state-save G:\...\port-state.sav --data ..\sc3_game --frames 1
```

Both live in `main.c`'s `run_play`.  The startup mode is `ui_tooltip_free`,
`init_game_subsystems`, `save_game(F)`; the prologue mode adds
`read_picture_header(2)`, `load_game("RESTART.DAT")`, `sub_010320` and needs
`--menu-choice 1` so the headless dialog pump is installed (the prologue's six
messages otherwise wait for a player).  Both need an **absolute** path, because
`save_game` resolves its name through the game's save directory.

The third moment is the **scripted playthrough's** (`--play --script`,
`--state-save-loop F`): the loop saves the state it ends with, before the menu
frees the scenario.  There is no DOS build to compare against at that moment -
it is the port's own consistency check, and a strong one: two runs of the same
script, on two fresh stagings of the game directory, must save the same bytes
(`sha256 84093F9D...3724A6`, 22 390 bytes, re-pinned 2026-11-27).  Each screen is
also reached on a frame the second run repeats (`galaxy 1@1, system 2@5, orbit
1@56, colony 3@60, pump frames 156`), which is
what "plays identically" means for the adventure, the way the battle's `--trace`
records mean it for the melee (the *frame count* `--melee --loop` prints is the
machine's - it paced itself at 2816, 2302 and 9810 in one session - so the trace,
not the number, is the oracle).  `F` must be an **absolute** path: `save_game`
resolves its name through the game's save directory, so a relative one is
reported as saved and written nowhere.

**The file this channel writes is headerless, and that matters.**  A save written
while `save_header` is NULL (`--state-save-startup`, `--state-save-loop`, and the
DOS `main`'s own `save_game("RESTART.DAT")`) is 22 390 bytes; a save the *dialog*
writes has the 0x50-byte name in front and is 22 470.  The Load entry's dialog reads
a header because it always has one, so a headerless file is **not** a game the menu
can load - it is refused (see `STATUS.md`'s trap: it used to hang).  So this channel
is a *comparison* artefact, not a save to hand to the Load entry; for that, an F2
save (or the CD's own `STAR000.SAV`) is the file.

The state channel is the game's own save format: the retail game writes it, the
port writes it, `test_saveload` already checks the port's round trip byte for byte
(`STATUS.md`), and the two files are the whole game state - colonies, fleets,
ships, objects, dig sites, the event queue, the RNG.  The comparison is
`tools/oracle/compare.py`-style chunk by chunk, not a text trace.

### The in-image harness: abandoned, and what it taught

`tools/oracle/patch_image.py` + `oracle_patch.c` place a function inside the DOS
image and retarget `main`'s `call main_menu_loop` at it.  **It is abandoned**: it
never produced a file, and every conclusion it seemed to give was a broken
*measurement* (trap below), not the game.  It did leave facts worth keeping:

* the credits region **0x13FF0..0x14530 is one function** and the only code the
  scenario cannot reach - the patcher proves it by scanning every call/jmp rel32;
* the loader re-applies the region's **24 LE fixup records** to whatever sits at
  those addresses, so they are pointed at a dead pad at 0x14520 (the fixup count
  stays 19 225 - only the region's sources move);
* the code object's pages stay **read-only** at run time: the object table's
  writable bit (0x2045 -> 0x2047) does not survive into the pages, so a harness
  cannot keep state of its own;
* an **OMF public offset is not the function's start** (Watcom counts alignment
  bytes): one build landed 9 bytes late, on an `add [ecx+0x52],dl` that faulted.
  The entry is the opening `call ui_tooltip_free` walked back over the prologue;
* `AUTOTYPE` does not fire from `[autoexec]` in this DOSBox-X (four variants).

### The channel that works: the game's own `RESTART.DAT`

No patch is needed at all.  The DOS build writes the state itself: `main`
(0x12D40) ends `... -> init_game_subsystems -> save_game("RESTART.DAT") ->
shutdown_game_subsystems -> main_menu_loop`, so a plain run of `build/SC3.EXE`
under DOSBox-X writes `RESTART.DAT` about 9 s in (at `cycles=max`).  It is
**deterministic** - two runs give the same file - and byte-identical to the
shipped `sc3_game/RESTART.DAT`: sha256
`C1842734A038874855CDFC0EF2EBC078A9DB2C1E59B1151743314C71D4089FDD`, 22 390 bytes.

`--state-save-startup` is the port's half of it: `ui_tooltip_free`,
`init_game_subsystems`, `save_game(F)` - the same three calls, no load, no
prologue.  (Plain `--state-save` mirrors the menu's *New Game up to the prologue*
instead - `read_picture_header(2)`, `load_game("RESTART.DAT")`, `sub_010320` - and
that one is a round trip: it loads the retail file and writes it back, so it
agrees with it by construction.)

First comparison, chunk by chunk (the format is flat: GOLB 323, DIAG 8736, QUEU
260, SYST 792, PLAN 2056, RACE 145, OBJS 984, DIGS 336, COLO 4+26*0x50+4, FLEE,
stamp `0x42861537`):

| chunk | retail | port | |
|---|---|---|---|
| QUEU, SYST, PLAN, RACE, OBJS, DIGS, COLO | | | identical |
| GOLB | `3d` at +0x8 | `00` | one byte |
| DIAG | `01...` | zeros | the dialogue chunk, almost wholly different |
| FLEE | 6 666 bytes | 6 831 | **165 bytes too long** |
| STAMP | `37 15 86 42` | not at the same offset | only the FLEE shift |

So the port's *fresh initialisation* differs from the game's in three places -
and the DOS-side file is the reference for all three.

### The three divergences are closed: the file is byte-identical

All three were port-side bugs, and each one was a *real* defect of the app, not
an artefact of the comparison:

| divergence | cause | fix |
|---|---|---|
| GOLB `3d` vs `00` at +0x8 | record 2 of the save table at 0x28AFC is `0x0B4850` - `current_system`.  The image's own initialised value there is **0x3D** (Helios, where the story starts) and the original never writes that global before the first save; the port's driver overwrote it with its own default, `0` | `system_init` only forces it when the caller names one (`--system`), and `run_play` passes -1 when it is not given |
| DIAG all zeros | the port keeps the three flag tables in local arrays copied from the image, but `dialog_init` - the copy - was only ever called by the **tests**; the app's dialogue module was never bound, so `save_chunk_diag` wrote zeros | `system_init` binds the dialogue engine (`dialog_init(data)`, which also installs the ported slots); the stand-in for `dialog_palette_save` in `init_game_subsystems` became the real call |
| FLEE 6 831 vs 6 666 | `../src/fleet.c:44` asks the dig site before it adds its guard ship (`if (d && !d->collected)`); the port dropped that test, so three already-collected sites still got a fleet - and three extra ships with them | the test is back in `fleets_init_scenario`; the scenario is now 47 table fleets + 26 colony fleets + 25 guards = **98 fleets, 256 ships**, which is what the retail file holds |

Both fixes are visible in a *run*, not just in the save: `--play` used to report
201 unported calls and now reports **100** (the dialogue palette path was the
largest hole), and the three fleet/ship counts the self test asserted had encoded
the bug (101 / 259) - they read 98 / 256 now.

The comparison is a **gate step**: `tools/oracle/save_oracle.py` runs
`--state-save-startup` into a temporary file and compares it with the game's own
`RESTART.DAT` byte for byte (falling back to the known sha256), and
`build_win32.bat test` runs it after ctest.  A regression cannot pass silently
any more; the file is read-only on the game side, so the retail `RESTART.DAT` is
never touched.

### What to do next, in order

1. ~~**Close the three divergences** of the start-up save~~ - **done**, above:
   DIAG (the dialogue module was never bound by the app), FLEE (an already
   collected dig site still got its guard fleet) and GOLB (the driver overwrote
   the image's `current_system`).  The three are described in the table above.
2. ~~**Make it a test**, not a manual diff~~ - **done**:
   `tools/oracle/save_oracle.py`, run by `build_win32.bat test` after ctest.

3. **Then the same channel at other moments.**  The DOS game saves when the
   player asks it to (the save dialog) and at every start; a scripted save can
   also be produced by the port's own `--state-save` at any point, so the
   comparable moments are the start (this one) and any moment the DOS side can be
   made to save without input.  The scripted playthrough's `--state-save-loop` is
   the port-side half of that (below); the per-frame `--trace` stays a port-side
   tool until a DOS-side file channel exists - that is the part the abandoned
   harness was for.

4. **~~The scripted playthrough~~ - done.**  `--play --script` drives the
   game's own loop with a player's hand (the menu once, the galaxy map's System
   button, planet 461, the orbit view's Colony button, F2 and F3's dialogs), and
   the two runs agree on both the frame table and the end state.  What it found
   (four defects of the game itself) is `STATUS.md`'s "The scripted playthrough
   (S1)" section - a full run of the adventure was worth more than any number of
   per-screen frame dumps, exactly as this document's opening predicted.
## Traps learned here

* **A comparison that "differs in one byte" can be a whole missing subsystem.**
  GOLB's +0x8 was one byte - `current_system` - and DIAG was "almost wholly
  different": behind them sat a driver default overwriting the image's own
  initialised value, and a module (`dialog_init`) that only the tests ever bound.
  Read the *record* a byte belongs to before guessing at the mechanism.

* **A restored file keeps its old mtime.**  `Move-Item x.c.bak x.c` puts the
  *backup's* timestamp back, MSBuild then considers the object up to date, and a
  fix "does not work" while the binary still holds the old code.  After undoing
  an experiment, touch the file or rebuild from clean — and when a test that just
  failed suddenly passes, suspect the build before the test.
* **A test that passes both with and without the fix is not a test.**  The first
  version of the ray check put the solid pixel where the *unclamped* walk also
  reached it (the scan wraps into the next row of the buffer), so it proved
  nothing.  The version that stays must be the one that fails when the clamp is
  removed — checked, both ways.
* **Measuring the DOS build: the liveness signal is a file, not a process.**
  Four wrong conclusions in one session came from this: an `[autoexec]` that ends
  in `exit` dies when the *game* dies, so a live game and a live DOSBox look the
  same unless a marker file is read (`echo done>GAME-EXITED.TXT` after `SC3.EXE`);
  a staging directory without the game's files makes it exit in ~3 s; a patcher
  with two env switches staged the *unpatched* image (`ORACLE_NO_BLOB` returned
  before `ORACLE_CALL_TO_VA` was applied); and an invalid opcode (`0f 0b`) on
  `main`'s first instruction did not kill the run, so "the patched instruction is
  not executed" is not an inference liveness can support.  Always print and assert
  the staged bytes before a run.
* **Trace the field, not the theory.**  Three rounds of "it must be the seed",
  "it must be the clock", "it must be the AI's own state" were wrong; the record
  that said `keys=-112` against `keys=-124` was right.  Cheap, gated, ordered
  records beat a careful reading of the code.
