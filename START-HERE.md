# START HERE

You are looking at a **port of Star Control 3's engine to portable C** (Windows,
32-bit, C11).  This file is the orientation for a new session — human or agent —
that has this repository and nothing else.  Read it once, then work from
`portable_docs/SESSION-START.md` (§0 is the current state box) and
`portable_docs/STATUS.md` (what is verified, what is left, the traps).

---

## 1. What this repository is

| | |
|---|---|
| what | `sc3_portable`: the engine of the DOS game Star Control 3 (1996), re-implemented in C11 |
| how it is written | body for body from a reverse-engineering reconstruction that rebuilds the retail `SC3.EXE` byte-for-byte — **not** from a decompiler, and never "from how it looks" (see §6) |
| what it does today | the whole start-up chain, the menu, New Game/Load/Save, the galaxy map, the system screen, the orbit view, the colony screen, conversations with 27 races (voices, moving heads), the five-act plot, the economy, the credits, the help screens, and HyperMelee battles (AI vs AI, human vs human, isometric or flat) |
| how it is checked | a self test (`src/game/game_selftest.c`, **3417 checks**) and a differential harness (`portable_docs/ORACLE.md`) that compares the port with the DOS build frame by frame and byte by byte |
| where the state lives | `portable_docs/SESSION-START.md` (the box), `portable_docs/STATUS.md` (verified / open / traps), `portable_docs/ROADMAP.md` (the plan) |

The code is in `src/`, the headers in `include/sc3/`, the tests in `tests/` and
`src/game/game_selftest.c`, the Python tools in `tools/`, the build files at the
top (`CMakeLists.txt`, `CMakePresets.json`, `build_win32.bat`).  The research
documentation of the game itself is in `docs/` (start at `docs/README.md`); the
port's own documentation is in `portable_docs/`.

## 2. What this repository does **not** contain, and why

Everything below is *outside* the tree on purpose.  Nothing in the build needs
it; the game and half of the tests do.

| missing | what it is | what happens without it |
|---|---|---|
| **The game data and the image** — a legally owned copy of Star Control 3: `SC3.EXE`, the CD's `STARnnn.PIC`, `SC3STR.DAT`, `STARnnn.Q`, `*.VOC`, `GM.XMI`, and a game directory with `LEGEND.INI` + `RESTART.DAT` | the retail game.  The port reads its tables, addresses, pictures, strings and sound out of these files **at run time** (`--data`, `--game-dir`, `--exe`) | the port builds but cannot run ("`SC3.EXE` was not found"); the tests that read the image skip themselves and `ctest` reports them as skipped |
| **The reconstruction** — the `src/`, `src/wip/`, `src/names.csv`, `Tools/rebuild/disasm.py` of the reverse-engineering project (`../src` and `../Tools` from here) | the *only* source a function body may be copied from (`portable_docs/SOURCES.md`), plus the symbol table and the disassembler | you can still fix and extend the port's own code, but **you cannot port a new body of the original** and the generators (`tools/ledger.py`, `tools/unported.py`, `tools/audit.py`) cannot re-check the tree |
| **SDL3 3.4.20** (the official `SDL3-devel-*-VC.zip`, unpacked next to this directory) | the SDL3 backend | optional: the **Win32** backend needs nothing, and the **headless** (`null`) backend is what everything is tested through |
| **The game's music driver** - `MDI.INI` and the `.MDI` it names (`SBLASTER.MDI` in the shipped set) with `SAMPLE.OPL`, in the game directory (they come with the game) | the music: the port runs the original's XMIDI sequencer and that driver into an OPL3 emulation in real time (`portable_docs/AUDIO-SOURCES.md`, "the music") | no music; stderr says why and the game runs |
| **Build outputs, dumps, snapshots, logs** (`build/`) | scratch | re-created by the build |
| **The screenshots** the documentation used to point at under `shots/` | frames of the running game's own artwork | take your own with `--dump out.ppm` (the tools convert it: `py tools\ppm2png.py`) |

The game data is the user's own copy; **do not add it to this repository** (§7).

## 3. Build and run

**First, a path map.**  The documents in `portable_docs/` were written inside the
project's own tree, where the port lived in a subdirectory.  Here the port *is*
the repository root, so read their paths like this:

| written in the documents | here |
|---|---|
| `cd src_portable`, `src_portable/portable_docs/…`, `src_portable/tools/…` | this directory (`cd` to the repository root) |
| `build\win32\…`, `build\win32\bin\Release\sc3_portable.exe` | the same, after one build |
| `build\scratch\…` (logs, dumps, traces) | scratch output — just create it |
| `../src`, `../src/wip`, `../src/names.csv` | **not here**: the verified reconstruction (§2) |
| `../Tools/rebuild/disasm.py`, `../Tools/sc3_formats/*` | **not here**: the disassembler and the format references |
| `../sc3_game`, `../sc3_data`, `../sc3_assets` | **not here**: your own copy of the game |
| `../milestones/…` | **not here**: the project's local snapshots |
| `build\scratch\genweapons.py`, `build\scratch\palcheck.py` | kept as `tools/generators/genweapons.py` and `tools/generators/palcheck.py` (they generated `src/game/game_melee_w_*.c` and measured palettes; they need the reconstruction to run) |

Requirements: Visual Studio (any edition, the x86 tools), CMake ≥ 3.20,
Python 3.13 for the tools (used as `py`).  Windows.

```bat
build_win32.bat test          :: configure + build Release + ctest + the save oracle
build_win32.bat Release       :: build only
build_win32.bat               :: *** Debug ***  (the Release exe stays old - check timestamps)
```

Expected, unchanged for months unless something is broken:

```
0 warnings
100% tests passed out of 3
save oracle: the start-up save matches the retail RESTART.DAT byte for byte
```

and from the test runner itself (`build\win32\bin\Release\sc3_tests.exe`):

```
checks: 3417, failures: 0
```

Both of those need the game; without it the runner prints
`SKIPPED: no SC3.EXE to check the data layer against` and exits with 77, which
`ctest` reports as *skipped* — a green gate that did not test the data layer.

**The tests and the drivers need the game.**  Point them at your own copy:

```bat
set SC3_DATA=G:\my\sc3_data
set SC3_GAME=G:\my\sc3_game
:: the engine, headless, from the main menu into the game (300 frames):
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --data %SC3_DATA% --game-dir %SC3_GAME% --exe %SC3_GAME%\SC3.EXE --frames 300
:: a whole AI-vs-AI battle, deterministic (2119 frames to a winner):
build\win32\bin\Release\sc3_portable.exe --melee --autoplay 3000 --fleet 2 --seed 1234 ^
    --data %SC3_GAME% --frames 1
:: and with a window, which is the point of the whole thing:
build\win32\bin\Release\sc3_portable.exe --play --data %SC3_DATA% --game-dir %SC3_GAME%
```

**When something goes wrong in a game.**  Every run writes `sc3_portable.log`
into the game directory (`--game-dir`; `--log FILE` names another file): the
screens, conversations, battles, saves/loads and story events of the session.  A
crash also writes `sc3_crash.txt` next to it (the exception, the stack - with
function names and lines when `sc3_portable.pdb` lies next to the exe, which the
Release build produces - and the last 64 steps the game took) plus a minidump
`sc3_crash.dmp`, and shows a message box.  Those two text files are what a bug
report needs.  `--crash-test` checks the reporter; `portable_docs/KNOWN-ISSUES.md`
section E has the details.

The runner searches for the image itself when it sits next to the tree
(`../sc3_game/SC3.EXE`, `../sc3_data`), which is how the original development
tree is laid out.  `--help` lists every switch (there are many, one per screen:
`--orbit`, `--system-screen`, `--dialog`, `--movie`, `--melee`, `--help-screen`,
`--play --script`, `--trace`, `--dump`, …) — they are the project's instruments,
and `portable_docs/SESSION-START.md` §2 documents the reproducible ones.

Toolchain notes that cost hours before: the Visual Studio generator is used on
purpose (Ninja silently stops rebuilding when a header changes on a localised
Visual Studio); `cmake --build build\win32 --config Release` is the direct call;
and in a sandboxed agent session, redirect output to a file instead of piping it.

## 4. Where the truth is — read in this order

0. **`portable_docs/KNOWN-ISSUES.md`** — what a player has seen wrong, right now:
   seven reports, each with the code it lands in, a severity, a confidence, the
   way to settle it, and a list of the spots where the port may have read the
   original wrong or invented the logic.  If you are here to **fix the game**,
   start with this one.
1. **`portable_docs/SESSION-START.md`** — the box (§0), the green baseline and
   every instrument (§2), the plan to the finish line (§4a).
2. **`portable_docs/STATUS.md`** — *What is verified* (each row names the
   independent reference it was compared with), *Next* (the open items in
   order), *Traps found the hard way* (**read this before touching anything**;
   it is the memory of every defect that took a day).
3. **`portable_docs/SOURCES.md`** — one page, not negotiable: which source a
   ported body may come from, and why the decompilation is not one of them.
4. **`portable_docs/PORTING.md`** — how one function moves in: find it, read its
   machine code, copy the body, bind the image's globals, pack the structs,
   pin it with a test, pass the gate.
5. **`portable_docs/ROADMAP.md`** — the phases and the "definition of done".
6. **`portable_docs/README.md`** — module by module, with the command that shows
   each one working.
7. **`portable_docs/ORACLE.md`** — the differential harness and the defects it
   found; how to compare against the DOS build.
8. Generated records (need the reconstruction to regenerate):
   `PORTING-LEDGER.md` (one row per file of the original, 549 files, all
   ported), `PORTING-BACKLOG.md` (the audit of what is left — nothing is),
   `UNPORTED.md` (the raw name diff).

`portable_docs/HYBRID-RECOVERY-PLAN.md` is the journal: one section per session,
what was found, what was measured, what was fixed.  When a row in `STATUS.md`
looks arbitrary, the reason is in there.

## 5. The map of the code

`portable_docs/README.md` documents every module by name, with the command that
shows it working and the address of the original function it came from.  This is
the short version, for finding your way in:

| path | what lives there |
|---|---|
| `src/main.c` | the **driver**: every `--switch` (one per screen and instrument), the frame pump (`play_pump_*`), the present hooks — the file to add a new way of driving the engine |
| `src/core/` | fixed-point math, the clock, paths, the framebuffer surface, the mixer, the test harness' core |
| `src/format/` | the file formats: the LE (DOS `SC3.EXE`) loader and its relocations, LZ/Huffman pictures, the `.Q` movie/`.Q`-clip decoder, ADPCM voice, `SC3STR.DAT` |
| `src/platform/{win32,sdl3,null}/` | the three backends: window, input, sound, clock source |
| `src/game/game_startup.c` | the DOS `main`'s chain: splash, messages, the start-up save, the menu |
| `game_iface.c` | the **interface**: the mode machine, the push/pop stack, the frame loop, the panel buttons |
| `game_galaxy.c`, `game_system.c`, `game_orbit*.c`, `game_colony*.c` | the four screens (map, system/radar, orbit view + its dialogs, colony) |
| `game_dialog.c`, `game_dialog_slots.c` | the conversation engine, and the 27 races' own slots and handlers |
| `game_story.c`, `game_encounter.c`, `game_fleet.c` | the plot's five acts, its events and hooks, meetings and battles, fleets and ships |
| `game_melee*.c` | the battle: arena and view, isometric renderer, the round loop, the HUD, the AI, weapons, collisions, the fleet editor, the menu bar, the screen |
| `game_audio*.c`, `game_movie.c`, `game_credits.c`, `game_uihelp.c`, `game_ini.c`, `game_gameover.c` | the rest of the game's subsystems |
| `game_widget.c`, `game_draw.c`, `game_tctx.c`, `game_video.c` | the drawing layer: widgets, blits and clips, text contexts, palettes |
| `game_selftest.c` | **every check** (3417 of them) — this is the file a fix adds to |
| `game_hooks.c` / `game_hooks.h` | the single list of what is still a stand-in, with a counter per call |
| `tests/test_main.c` | the ctest entry point (the crash trace, the skip exit code) |
| `tools/` | the Python tools: the ledger and the audit (need the reconstruction), the oracle (compares with the DOS build), `dump_va.py` (bytes of the image), `ppm2png.py` |

## 6. The rules that keep this tree alive

* **A body is copied, not invented.**  A ported function comes from the
  reconstruction (`../src`, byte-identical) or from its checked drafts
  (`../src/wip`, `Tools/rebuild/equiv.py`).  Addresses, table sizes and layouts
  come from `src/names.csv` and `Tools/rebuild/disasm.py`.  A decompiler's
  output is **not** a source (see `SOURCES.md` for the hour it cost).
* **The game's data lives in the image.**  The port binds the image's own bytes
  in place (`MB`/`MW`/`MD`) and never copies game data into the repository.
* **Every fix is pinned by a check that fails when the code is wrong**, and the
  reference for the check is independent (the image's numbers, the original's
  assembly, a Python implementation written from it).  A test that cannot fail is
  not a test; when the fix is in the tests' own plumbing, make the failure first.
* **The gate is the definition of done**: 0 warnings, ctest 3/3, 0 failures in
  the suite, the pinned numbers of `SESSION-START.md` §2 unchanged, and the
  scripted playthrough's state file reproduced byte for byte.
* **Build files only at the top level.**  Everything generated goes to `build/`
  (and `build/scratch/` for logs, dumps and traces).  Cleaning this top level
  with a wildcard is what deleted the documentation twice.
* **Snapshots** of the tree live beside it (`../milestones/`), not in it.

## 7. Legal

This is an independent re-implementation.  It is not a copy of the game and it
ships no part of it: no `SC3.EXE`, no pictures, no sounds, no music, no save
files, no decompiler output.  To run it the user must own Star Control 3, and
the port reads that copy's data at run time.  Do not add game data, generated
renders of the game's music, or any material derived from the original's
executable or assets to this repository; the code is the contribution.
See `LICENSE-NOTICE.md`.

## 8. What is open right now (one screen)

> **The full register is `portable_docs/KNOWN-ISSUES.md`** — the player's seven
> reports, each with the code it lands in, a severity and a confidence, the way to
> settle it, and a list of the places where the port may have read the original
> wrong or invented the logic.  Read it before touching a screen.

* **A won battle in the campaign** crashed the game right after the victory
  tune.  The cause (2026-12-04): the battle kept its own, empty copy of the
  roster array the encounter fills, and the crew written back at the end of a
  round went through NULL (KNOWN-ISSUES A2).  Fixed - one array, the image's -
  and checked headless under AddressSanitizer; it needs a **retest** from a
  player.  The same run found LEGEND.INI lines written without CR LF (a heap
  overflow in `ini_delete`), also fixed.  If anything still crashes, the
  instrument is `SC3_CRASH_TRACE=1` plus the per-executable map
  (`build\win32\sc3_portable.map`).
* **An artifact founded a colony instead of a dig site** (A4): the inverted flag
  test is fixed; it needs a retest too.
* **The system screen's fleet window** used to lose the selected fleet on the
  mouse-up of the very click that selected it (a right/left button mix-up in one
  flag).  Fixed and pinned; the player should try moving a friendly fleet from
  planet to planet.
* **The soak (P8)**: a few thousand frames of `--play` with `--trace`, watching
  for a crash and for counts that grow.  Nobody has run it to the end yet.
* **H3.3** (voice volume against the master) is a decision, not a body.
* **Five counted stand-ins** remain in `src/game/game_hooks.c` (three
  `set_cursor_*`, `sub_015fd0`, `orbit_planet_mark`) plus the dialogue's four
  routing functions — see `STATUS.md`.
* **A rare `sc3_selftest` SegFault** (one ctest run in ~35, never repeated):
  a likely cause was found on 2026-12-04 - AddressSanitizer showed tests drawing
  from an image an earlier test had closed (the random generator, the plasma map,
  the melee's binding); the generator is unbound after every test now, the melee
  at `game_melee_shutdown`, and the suite runs clean under AddressSanitizer.
  See KNOWN-ISSUES §D.
* The isometric battle view and the credits were **watched and heard by the
  player on 2026-11-28** and pronounced good; their headless pins stay.

## 9. The first hour, concretely

1. `build_win32.bat test` and compare every line with §3 above.  A number that
   differs means the tree moved, not that the tree is better.
2. Read `portable_docs/STATUS.md`'s *Traps found the hard way*.  It is the
   cheapest hour in the project.
3. Run one screen with your own data (`--backend null --play --menu-choice 1
   --data …`, `--melee --autoplay 3000 --fleet 2 --seed 1234`, `--orbit --system
   61 …`) and see the thing move.
4. Take one item from `STATUS.md`'s *Next* — the soak needs no player and
   produces new information; the campaign retest needs one.
5. Before you change a line: find the body in the reconstruction, read the
   original's machine code for it, and write down which reference will prove
   your version right.  Then write that check first.
