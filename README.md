# sc3re-portable — a portable Star Control 3 engine

**A from-scratch C11 re-implementation of the engine of *Star Control 3* (Accolade /
Toys for Bob, 1996).** It runs the game's own start-up chain, the main menu, the galaxy
map, the system screen, the orbit view, the colony screen, the five-act plot with its
27 races' conversations (voices, moving heads), the help screens, the credits and the
HyperMelee battle (a real fight, isometric or flat, computer or two players) — over the
**original game data**, which it reads from your own copy of the game at run time.

It is a port in the strict sense: the code is translated body for body from a
reverse-engineering reconstruction that rebuilds the retail `SC3.EXE` byte for byte
(that reconstruction is the companion repository, `sc3re-dos`), and every module is
pinned by a self test against an independent reference — the image's own tables, the
original's assembly, or a Python implementation written beside the disassembler.

**If you want to help or contribute with the project, contact me by email at hobb90922@gmail.com**

| | |
|---|---|
| language / toolchain | C11; Visual Studio (x86), CMake ≥ 3.20; `build_win32.bat` is the one command |
| backends | `win32` (no dependency at all), `sdl3` (needs the SDL3 3.4.20 development package), `null` (headless — what the tests and scripts use) |
| platforms | Windows, 32-bit. Linux and 64-bit are not targets: the port mirrors the original's data model (4-byte pointers, the image's absolute addresses) and the tests compare 32-bit arithmetic |
| state | the whole of the original's code is ported — 549 source files of the reconstruction, 0 bodies left; **3417 self-test checks, 0 failures; ctest 3/3; 0 warnings**; the start-up save is the retail `RESTART.DAT` **byte for byte** |

## Just play it

```
sc3_portable.exe
```

It opens the **launcher**: point it at your own copy of the game (the folder with
`SC3.EXE` and the folder with `STAR000.PIC`), press **Play**, and it remembers the answer
in `sc3_port.cfg` next to the executable.  The run log and the port's own `LEGEND.INI`
live next to the executable, never in your game folder; the saves are the game's own
and stay with it.

* `sc3_portable.exe --launcher` — ask again (another copy of the game, another window
  size, the sound muted for one session).
* `sc3_portable.exe --demo` — the port's own frame loop: a self check that needs no game
  data at all.
* `sc3_portable.exe --play …`, `--selftest`, `--help` — every screen and instrument.
* `sc3_portable.exe --unpack-volume` — write the game half out of the retail CD's
  `STARCON3.001` into the folder next to the executable (one click on the launcher's
  **Unpack** does the same).

The launcher, the configuration file and the rule for which setting lives where are
described in [`portable_docs/LAUNCHER.md`](portable_docs/LAUNCHER.md).

## Build and check

You need:

* **Windows**, the **x86** build tools of Visual Studio (any edition) and **CMake ≥ 3.20**;
* **Python 3.13** for the helper scripts, used as `py` (ctest and `build_win32.bat` call it);
* **your own copy of Star Control 3** to run the game and the data-layer tests — the
  build itself needs it only for the oracle step.

```bat
build_win32.bat test
::   0 warnings, "100% tests passed out of 3",
::   "save oracle: the start-up save matches the retail RESTART.DAT byte for byte"
build\win32\bin\Release\sc3_tests.exe
::   checks: 3417, failures: 0
```

Without the game data the C code still builds and the suite still runs — the tests that
need the image skip themselves (`ctest` reports them as skipped, exit code 77).

The gate finds the game by itself when it sits as `sc3_game\` beside the repository, or
through the environment: `SC3_ROOT` is a folder that contains `sc3_game\SC3.EXE` (and
`sc3_data\` for the CD data), and `SC3_INI_HOME` names the folder that holds the port's
own `LEGEND.INI` for the tests.  With the game in place the gate reads:

```
checks: 3417, failures: 0
save oracle: the start-up save matches the retail RESTART.DAT byte for byte
```

Point the tests and the drivers at your own copy:

```bat
set SC3_DATA=G:\my\sc3_data
set SC3_GAME=G:\my\sc3_game

:: the engine, headless, from the main menu into the game:
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --data %SC3_DATA% --game-dir %SC3_GAME% --exe %SC3_GAME%\SC3.EXE --frames 300
:: the scripted playthrough (the state file it ends with is a pinned acceptance):
build\win32\bin\Release\sc3_portable.exe --backend null --play --script --menu-choice 1 ^
    --data %SC3_DATA% --game-dir %SC3_GAME% --exe %SC3_GAME%\SC3.EXE --frames 600
```

`--help` lists every switch — there is one per screen and instrument (`--orbit`,
`--system-screen`, `--dialog`, `--movie`, `--melee`, `--help-screen`, `--trace`,
`--dump`, …); they are the project's instruments, and
[`portable_docs/SESSION-START.md`](portable_docs/SESSION-START.md) §2 documents the
reproducible ones.

## Start here

[`START-HERE.md`](START-HERE.md) is the orientation for a new session: what is in this
repository, what it **needs from outside** (the game data and the reconstruction are not
here, and cannot be), how to build it, what to read in what order, and what is still
open.

## Layout

| path | what is there |
|---|---|
| `src/` | the port: `main.c` (every `--switch`, the frame pump), `core/` (fixed-point math, the clock, paths, the framebuffer, the mixer), `format/` (the LE loader, `.PIC`, `.Q`, ADPCM, `SC3STR.DAT`), `platform/{win32,sdl3,null}/`, `game/` (the engine and the self test), `port/` (the launcher) |
| `include/sc3/` | the portable headers of the core |
| `tests/` | the ctest entry point |
| `tools/` | the oracle (compares the port with the DOS build), the ledger and audit generators, `dump_va.py`, `ppm2png.py` |
| `cmake/` | the CMake modules |
| `portable_docs/` | **the port's own documentation**: state, known issues, the oracle, the porting recipe, the journal.  Start at `portable_docs/SESSION-START.md` |
| `docs/` | **the research documentation** of the game: the LE image, the data formats, the subsystems, the Melee battle.  Start at `docs/README.md` |
| `build/` | build output (not in the repository) |

## Documentation

| file | what |
|---|---|
| [`START-HERE.md`](START-HERE.md) | orientation: what this is, what is not here, how to build, the map of the code, the rules |
| [`portable_docs/KNOWN-ISSUES.md`](portable_docs/KNOWN-ISSUES.md) | the bug register: what a player has seen wrong, the code it lands in, how to settle each one |
| [`portable_docs/STATUS.md`](portable_docs/STATUS.md) | what is verified (with the reference it was checked against), what is left, the traps found the hard way |
| [`portable_docs/SESSION-START.md`](portable_docs/SESSION-START.md) | the box with the current state, the commands and the numbers to expect, the plan |
| [`portable_docs/README.md`](portable_docs/README.md) | what works today, module by module, with the command that shows it |
| [`portable_docs/PORTING.md`](portable_docs/PORTING.md) | the recipe for moving one more function into the port |
| [`portable_docs/ORACLE.md`](portable_docs/ORACLE.md) | the differential harness: the port against the DOS build, frame by frame and byte by byte |
| [`portable_docs/LAUNCHER.md`](portable_docs/LAUNCHER.md) | the launcher, `sc3_port.cfg`, and who owns which setting (`sc3_port.cfg` vs `LEGEND.INI`) |
| [`portable_docs/SOURCES.md`](portable_docs/SOURCES.md) | where code may come from — one page, not negotiable |
| [`portable_docs/ROADMAP.md`](portable_docs/ROADMAP.md) | the phases and the gate each one must pass |
| [`portable_docs/HYBRID-RECOVERY-PLAN.md`](portable_docs/HYBRID-RECOVERY-PLAN.md) | the journal: one section per session, what was found, measured, fixed |
| [`docs/README.md`](docs/README.md) | the research documentation of the game: formats, subsystems, Melee, reverse engineering |

## Legal

This repository contains **no game data and no part of the original game**: no `SC3.EXE`,
no `.PIC`/`.PAL`/`.Q`/`.VOC`/`.XMI` files, no save files, no decompiler output. It is an
independent re-implementation that requires the user's own legally obtained copy of
*Star Control 3* to run. See [`LICENSE-NOTICE.md`](LICENSE-NOTICE.md).

The port's code is MIT ([`LICENSE`](LICENSE)), the documentation CC BY 4.0
([`LICENSE-docs`](LICENSE-docs)); the one vendored library, Nuked-OPL3 (the OPL3 chip of
the music, `src/third_party/nuked_opl3/`), is LGPL-2.1-or-later and keeps its own licence
file.

## Authors

* **[sas1024]**
* **[AphexSign]**

## Acknowledgements

* The [old-games.ru](http://www.old-games.ru/) community, for hosting the study of a game
  that would otherwise be forgotten.
* The `retrokit` project (Apache-2.0) — headless Ghidra 12.x with an LE/LX loader, which
  made the original analysis practical.
* The Nuked-OPL3 and DOSBox-X authors, whose emulation is the reference for audio and for
  running the original game.
