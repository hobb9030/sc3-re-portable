# Packaging the port for publication (`src_portable_og/`)

`../src_portable_og/` is the **upload copy**: the port alone, as a self-contained
repository for someone (or something) that has to keep fixing it without the rest
of this project.  This page is how it is made and what to redo when the tree moves.

## What goes in

| included | why |
|---|---|
| `src/`, `include/`, `tests/`, `cmake/` | the code, the headers, the ctest entry point, the CMake modules |
| `src/port/` | **PORT-ONLY** code: the launcher (`sc3_launcher.c`).  Its two helpers live in `src/core/` - `sc3_cfg.c` (`sc3_port.cfg`) and `sc3_font8.c` (the 8x8 font the launcher draws with before the game's `*.FNT` files are known) |
| `CMakeLists.txt`, `CMakePresets.json`, `build_win32.bat` | the build, exactly as this tree uses it |
| `tools/` (without `__pycache__`) | the oracle, `dump_va.py`, the ledger/audit generators, `ppm2png.py` |
| `tools/generators/` | `genweapons.py` and `palcheck.py` under a real name (here they live in `build/scratch/` and are cited by the docs as such) |
| `portable_docs/` (all 15) | the documentation is the product: state, traps, recipe, journal, and `KNOWN-ISSUES.md` — the register of what a player has seen wrong |
| `LICENSE`, `LICENSE-docs` | MIT, as the parent project |
| **new**: `START-HERE.md` | the orientation a stranger needs: what this is, what is *not* here, how to build, the map of the code, the rules |
| **new**: `README.md` (root) | the front page for a repository |
| **new**: `LICENSE-NOTICE.md` | what is deliberately absent (no game data, no screenshots, no renders) and why |
| **new**: `.gitignore` | build output, dumps, **and the game's file types**, so they cannot be committed by accident |

## What stays out, and why

* `build/` — build output, ~63 GB of CMake tree, logs, dumps, traces.  Scratch.
* `probe6.conf` — a DOSBox-X config with absolute local paths.
* `shots/*.ppm` (the dumps) and `shots/*.png` (the same frames converted): the
  `.ppm` are generated output, the `.png` are frames of the game's own artwork,
  and the project's own `LEGAL.md` does not accept derived art.  The one doc line
  that pointed at a screenshot now says how to regenerate one (`--dump`).
* `../milestones/` — the local snapshots (also derived, and large).
* Anything from the game or from the reconstruction — see `LICENSE-NOTICE.md`.

## The deliberate edit list (the copy is not a blind `robocopy`)

When refreshing the package, these files differ from the development tree on
purpose:

| file | difference |
|---|---|
| `README.md` (root) | rewritten as the repository's front page (the development tree's `README.md` is a pointer into `portable_docs/`) |
| `START-HERE.md` | new file, no counterpart here |
| `LICENSE-NOTICE.md`, `.gitignore` | new files |
| `portable_docs/SESSION-START.md` | the first block points a first-time reader at `../START-HERE.md`, and the §1 row that describes this very copy (`src_portable_og/`) is left out — a reader of the package does not need to be told how it is packaged |
| `portable_docs/README.md` | the `shots/orbit_colony_transfer.png` reference replaced by the `--dump` recipe |
| `portable_docs/STATUS.md` | one line about the recovery of deleted docs: the local session-directory name is genericised |
| `tools/generators/genweapons.py` | its two hardcoded absolute paths became `dirname`-derived defaults plus two command-line arguments |
| (absent) `shots/` | see above |

Everything else is byte-identical to this tree — verified by hashing `src/`,
`include/`, `tests/` and `cmake/` against the copy.

## Refreshing it

1. Copy the tree (code, docs, build files, `tools/` without `__pycache__`) over
   `../src_portable_og/`, leaving its own `README.md`, `START-HERE.md`,
   `LICENSE-NOTICE.md` and `.gitignore` alone.
2. Re-apply the seven rows of the edit list above.
3. Build it *as a stranger would* (`build_win32.bat test` inside the copy): it
   must give 0 warnings, `100% tests passed out of 2`, and — with the game data
   next to it — the byte-for-byte save oracle and `checks: <n>, failures: 0`.
   A machine without the game must still build and report the suite as skipped.
4. Also configure once **without SDL3** (`-DSC3_SDL3=OFF`): the Win32-only build
   is the one a new user gets, and it must compile clean.
5. Delete the copy's `build/` before handing it over, and keep the checksums:
   `223 files, 3.9 MB` was the 2026-11-28 package (code + 15 documents + the four
   files listed above).  `KNOWN-ISSUES.md` is copied as-is: it is the same file in
   both trees, and it is the one document a new session must read before it
   touches a screen.

The gate of `ROADMAP.md` applies to the copy as much as to this tree: a package
whose numbers differ from `SESSION-START.md` §2 is a package that was built from
a tree nobody checked.
