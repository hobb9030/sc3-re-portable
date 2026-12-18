# Legal notice — this repository holds code, not the game

`sc3_portable` is a **non-commercial, research-oriented re-implementation** of the
engine of the 1996 DOS game *Star Control 3*.  It exists to document how the game
works and to let its owner play it on a modern machine, from data the owner
already has.

It is **not** a remake, **not** a distribution of the game, and **not** a way to
obtain the game.

## 1. Nothing from the original game is in this repository

No file of the original game is included, and none will be accepted:

| not included | what it would be |
|---|---|
| `SC3.EXE`, `*.EXE`, `*.DLL`, `*.PIF` | the game binary and its loader |
| `*.PIC`, `*.Q`, `*.VOC`, `*.XMI`, `*.FNT`, `*.PAL`, `*.FLC` | artwork, cut-scenes, music, voice, fonts |
| `RESTART.DAT`, `STARnnn.SAV`, `SC3STR.DAT`, `LEGEND.INI` | scenario, saves, text database, settings |
| decoded `*.PNG`, `*.WAV`, `*.MID` of any of the above | the same content after decoding |
| decompiler output and disassembly dumps of the game | they embed a copy of the game's code |
| patched or relinked executables | any modified copy of the game itself |
| the rendered music (`seq_NN_driver.wav`) | a rendering of the game's own music driver's output |
| `*.MDI`, `SAMPLE.OPL`, `MDI.INI` | the game's AIL music driver and its timbres - the port loads and *runs* the user's own copy |

The port reads all of that from **the user's own copy at run time** (`--data`,
`--game-dir`, `--exe`) and never writes game content into the tree.  The build
outputs (`build/`) are ignored by git.

### The four illustrative frames under `docs/img/`

`colony-screen.png`, `dialog.png`, `melee-battle.png` and `system-screen.png` are the
project's **own renders** of the game's screens: the port (and the simulator it is
checked against) draws them from a user's own copy of the data, and they illustrate
the documentation only.  They are not game files in themselves and the engine does not
read them; the rest of the documentation does not depend on them, and they can be
regenerated (`--dump`) or removed at any time.

## 2. You must own the game

The engine needs a legally obtained copy of *Star Control 3* (Accolade, 1996) to
do anything.  Without it the code compiles and the self test runs, and the parts
that read the game skip themselves.

## 3. Rights and ownership

*Star Control*, *Star Control 3* and all related titles, characters, artwork,
audio, text and code are the property of their respective rightsholders.  This
project claims **no rights** over the game, its assets, its text or its code; it
is **not affiliated with, endorsed by or sponsored by** any rightsholder.  It
does not attempt to establish who owns what, and it does not distribute anything
that is theirs.

The project's own code and documentation are published under the **MIT licence**
(`LICENSE`), documentation under `LICENSE-docs`.

## 4. What the code contains

The C sources were written by the project's contributors as a translation of a
reverse-engineering reconstruction of the original's behaviour (see
`portable_docs/SOURCES.md`).  They contain no strings, artwork, audio or binary
content copied from the game.  They *do* contain the game's own numbers —
addresses, table layouts, constants — because that is what a re-implementation
of a data-driven engine is: the data stays in the user's copy, the code that
interprets it is here.

## 5. Third-party code in this tree

One component is not the project's own and keeps its own licence:

| what | where | licence | version |
|---|---|---|---|
| **Nuked-OPL3** (Nuke.YKT), the OPL3 chip the music driver writes to | `src/third_party/nuked_opl3/` (`opl3.c`, `opl3.h`, its `LICENSE`) | **LGPL-2.1-or-later** | upstream `nukeykt/Nuked-OPL3`, commit `765ec962e473aeb767e4cba74ffdc8f588ffbfe8` (2026-08-24, "version 1.8"), unmodified |

It is built as a library of its own (`nuked_opl3` in `CMakeLists.txt`) and
linked statically into the executables.  The rest of the port stays MIT; the
LGPL's conditions for a static link are met by the tree itself, which ships the
complete source of both the library and the program that uses it, so anyone can
rebuild the executables against a modified Nuked-OPL3.  To update it, replace the
three files with another upstream commit and change the line above.

## 6. If you are a rightsholder

Open an issue and the material in question will be removed immediately.  The
tree is designed to degrade gracefully: the engine without its data files is
inert.

---

★ *Star Control* is a trademark of its respective owners.  This project is a
fan-made, non-commercial effort, published in the hope that it is useful for
preservation and study, and with the intent to cause no harm to the market for
the original game.
