# The launcher and `sc3_port.cfg` (PORT-ONLY)

Two things a portable copy needs and the original never did: **where the game
is**, and **a way to say so**.  The retail game was installed by its own
installer and started by its own launcher; its data drives came from
`LEGEND.INI`'s `PICDATA` / `VOCDATA` / `QDATA`, and `C:\SC3\` was a compile-time
constant.  A copy of this port is unzipped wherever someone wants it, so both
have to be answered by the program.

Nothing in this document is a port of `../src`: the launcher is port-only code,
and it lives in `src/port/` (plus its two helpers in `src/core/`, `sc3_cfg.c`
and `sc3_font8.c`) to make that obvious.

## 1. What starting the program means

```
sc3_portable.exe                     no mode at all - an *installed* start:
                                     the launcher, **every** time.  Play
                                     enters the game; the cursor is already
                                     on it when the folders are good.
sc3_portable.exe --play              the game, from LEGEND.INI's paths as before
sc3_portable.exe --launcher          the launcher, whatever the cfg says
sc3_portable.exe --demo              the port's own frame loop (starfield + a
                                     ring): a self check, needs no game data
sc3_portable.exe --selftest          the test suite, as before
sc3_portable.exe --cfg FILE          read another configuration file
```

Before this, the *default* was `--demo`: a player who started the executable saw
a spinning ring and pixel rain that have nothing to do with the game, and the
game only started with `--play`, with `SC3_ROOT` set, or with `sc3_data\` under
the working directory.  `--demo` is still there - it is a genuinely useful
self-check on a machine without the game - but it is now a mode one asks for.

**Headless (`--backend null`) never starts a game from the launcher.**  There is
no hand to press Play with, so the screen validates what it was given, prints
`launcher: action=play …` or `launcher: action=quit reason=…`, and exits.  That
is the form `ctest` runs; a headless *game* is what `--play` is for.

## 2. The file

`sc3_port.cfg`, written next to `sc3_portable.exe`:

```ini
version=1

[paths]
root=G:\Games\SC3
game_dir=G:\Games\SC3\sc3_game
data_dir=G:\Games\SC3\sc3_data
volume=G:\Games\SC3\sc3_data\STARCON3.001

[port]
backend=auto
scale=2
skip_intro=1
audio=as-is
log=
```

| key | what it is |
|---|---|
| `root` | the folder the player picked, kept only so the launcher can show it |
| `game_dir` | `SC3.EXE`, `*.FNT`, `SC3STR.DAT`, `STAR001.VOC`, `GM.XMI` |
| `data_dir` | `STAR###.PIC`, the `Q\` movies, the rest of the CD |
| `volume` | `STARCON3.001`, the retail CD's packed game half; empty = it is looked for |
| `backend` | `auto` \| `win32` \| `sdl3` \| `null` |
| `scale` | 1..3, the window is 640x480 times this |
| `skip_intro` | 1 = no splash and no start-up messages |
| `audio` | `as-is` (the game's own settings) or `muted` (this run only) |
| `log` | the run log; empty = next to the cfg |

Rules the file keeps:

* **Written atomically** - a `.tmp`, then a rename - so a crash while saving
  cannot leave half a config behind.
* **Where it goes**: next to the executable when that directory takes files,
  else the current directory, else `%APPDATA%\sc3_portable`.  The launcher prints
  the path it wrote.  (`sc3_cfg_home`.)
* **Unknown keys are ignored**, and a file whose `version` is *newer* than this
  build is read but never overwritten: an older executable must not silently eat
  a newer one's settings.
* **A hand-edited file is honoured**: one `key=value` per line, `;` and `#`
  start a comment, `[sections]` are decoration, white space around a key or a
  value is dropped and nothing else is.  A path with spaces is the normal case.
* **The command line still wins**, per run: `--exe`, `--data`, `--scale`,
  `--backend`, `--no-intro` override the file without rewriting it.

## 3. The screen

```
Star Control 3 - portable core
Point the port at your own copy of the game, then Play.
The answer is remembered in sc3_port.cfg next to the exe.
────────────────────────────────────────────────────────────────
game folder   G:\Games\SC3\sc3_game                    [ ok ]
data folder   G:\Games\SC3\sc3_data                    [ ok ]
window        2x  (1280x960)
intro         skipped
sound         as the game says
                                  [ Play ] [ Continue ] [ Quit ]
SC3.EXE found   SC3STR.DAT found   fonts 6   STAR000.PIC found   saves writable
1 save file(s) in the save folder
────────────────────────────────────────────────────────────────
Up/Down move   Left/Right change   Enter opens   Esc quits
```

* **Up/Down** move, **Left/Right** change a value, **Enter** opens a folder or
  presses a button, **Space** toggles, **Esc** quits.  A click selects a row;
  a second click (or any click on a button) acts.
* The folder browser starts where the folder already points (or at the
  executable's directory), lists `.. (up one level)`, `> use this folder <` and
  then the subdirectories.  `sc3_path_dir_first` walks directories only - the
  save list's `sc3_path_find_first` deliberately reports files only.
* The three checks under the buttons are the questions a player asks when the
  game does not start, in the words of what was looked for.  A refused button
  writes its reason on the last line instead of doing nothing.
* **`Unpack`** writes the retail CD's packed game half into the folder this
  executable is in - see §8.  It is lit only when there is a `STARCON3.001` to read
  *and* the folder is missing the game half, and the line under the checks says
  which of the two it is: `game half: not unpacked - 48 files inside STARCON3.001,
  press Unpack`, then `game half: unpacked in <folder>`.
* `Continue` passes the game's own `load` entry, so it opens the game's Load
  dialog; it is greyed out when the game folder has no `*.SAV`.  The saves
  are the game's own - `resolve_save_path` writes them into the game folder,
  which is why there is no save folder to choose.

Drawn with the surface primitives and the port's own 8x8 font
(`src/core/sc3_font8.c`), because it has to work *before* the game's `*.FNT`
files are known: the game's font module cannot be used, and the game's video
module belongs to a game that has not started.  The palette is the same grey /
blue / warm ramp the demo loop uses, so a machine without the game still shows
one style.  No game art is involved - see `LICENSE-NOTICE.md`.

## 4. Who owns which setting

This is the rule that keeps two files from fighting over one value:

> **`sc3_port.cfg` owns where the game is and how the port shows it.
> `LEGEND.INI` owns how the game plays.**

| setting | owner | why |
|---|---|---|
| game / data folders | **cfg** | they must be known *before* `LEGEND.INI` can be read - the INI is found through the game folder |
| backend, window scale | **cfg** | port-only; the game is 640x480 by construction |
| skip the intro | **cfg** | a decision taken before the start (`TWI` in `LEGEND.INI` still works) |
| `audio=muted` | **cfg**, as an override | silences the three channels *after* the game read its own options; the file keeps what the game's panel wrote |
| the run log | **cfg** | port-only |
| music / sound / voice on-off, the three volumes, "text with voice" | **`LEGEND.INI` `CONFIG=`** | already read by `load_audio_options` and already edited by the game's own panel |
| galaxy map filters (`SECTOR`) | **`LEGEND.INI`** | the game's own map screen |
| `PLAYER1=` / `PLAYER2=` key layouts, modem | **`LEGEND.INI`** | the HyperMelee screens' own |
| graphics `MODE` | **`LEGEND.INI`** | the game's own |

Nothing is duplicated and nothing is duplicated *by the launcher* either: the
volumes and the switches are edited where the game has always edited them, in
its own in-game menu (Volume), so there is no "which file wins" to document or
to get wrong.

## 5. Where `LEGEND.INI` lives now

The port keeps its own copy, **next to `sc3_port.cfg`** (`game_files_ini_home`).
The player's file in the game folder is read once, as the seed, and then only
read.

Why: the original wrote its INI into its install directory (`menu_str(SC3_MENU_STR_HOME)`,
`C:\SC3\`), and `ini_save` resolved a bare `"LEGEND.INI"` against the *game*
directory.  A run of this port therefore rewrote the player's 100-byte file into
whatever the session's settings came to - 206 bytes, with `PLAYER1=`,
`PLAYER2=AWESOME` and `SECTOR=1 1 1 0 0 0` - which is also why 8 checks of
`sc3_tests` failed in a tree that had been played (see the parent project's
`docs/82` §82.6).  Now the game tree stays byte-identical, the port works on a
read-only install, and "delete the folder and it is gone" stays true.

`SC3_INI_HOME=<dir>` names the same directory from the environment - that is how
a test run or a CI job checks the suite against the *reference* INI without
touching anybody's game tree.

## 6. Self checks

`ctest` runs three tests:

| test | what it pins |
|---|---|
| `sc3_selftest` | the suite, including `test_cfg_and_launcher` (below) |
| `sc3_frames` | `--demo --backend null --frames 30` - the frame loop still runs |
| `sc3_launcher` | `--launcher --backend null --cfg …`: a cfg that points at no game must answer `action=quit` and name the reason |

`test_cfg_and_launcher` (in `src/core/sc3_selftest.c`) drives the model, not the
pixels: the round trip (`format` -> `parse` keeps every field), a path with
spaces and a trailing separator, the clamps, "a newer file is never
overwritten", the folder walk, the parent/normalize rules, the 8x8 font's cells,
and the state machine - `Right` raises the scale and wraps, `Enter` toggles the
intro, `Play` is refused while the folders are missing *and says why*, `Enter` on
a folder row opens the browser, `Esc` closes it, `Quit` answers quit.  With the
game next to the tree it also validates the shipped folders and presses Play.

`test_pvl_unpack` builds a **container of its own** inside the test - nine records,
the members STORED deflate blocks - so the unpack path is pinned without a byte of
game data: every member lands with its recorded CRC-32, a second run writes
nothing, a damaged file of ours is repaired, and an existing `LEGEND.INI` is never
restored over the player's copy (§8).  `test_pvl` next to it does the same for the
coder, and against the retail volume when one sits beside the game tree.

## 8. The retail CD's packed game half

The one thing the port could not do on its own was read the CD without installing
it: the game half (46 files, 2 177 025 bytes) lives inside `STARCON3.001`, and
**nothing of it is loose on the disc** - measured over the disc's 738 files, the
volume's 46 names do not appear once.  So the launcher has one optional step:

> **`Unpack`** writes those 46 files into the folder `sc3_portable.exe` is in.

That is the whole model: the folder the player chose for the executable *is* the
game folder, the disc only ever supplies its loose data half (`STAR###.PIC`, `Q\`),
and after one unpack nothing else is needed from the installer.  What the step
guarantees:

* **it verifies**: every member is decoded and checked against the CRC-32 its
  59-byte record carries (`sc3_pvl_read`), and a member already present with the
  right size *and* CRC-32 is left alone - so running it twice writes nothing
  (`unpack: 0 file(s), 0 byte(s), 45 kept, 1 seed(s) left alone`);
* **it is atomic per file**: `NAME.part`, then a rename, so an interrupted run
  leaves no half file under a real name and the next run overwrites the leftover;
* **`LEGEND.INI` is only ever created, never restored**.  The game rewrites it (the
  disc's 49 bytes become a played game's 100+) and it is the file the port seeds
  its own copy from, so restoring it by CRC-32 would throw the player's settings
  away every time.  It is counted as a *seed* in the report instead;
* **nothing else in the folder is touched**: not the saves, not the logs, not a
  file of the player's with a name the volume does not carry;
* **a folder that does not take files** (a disc, Program Files) becomes
  `%LOCALAPPDATA%\sc3_portable\game`, created on demand - `sc3_cfg_unpack_dir`,
  the same rule `sc3_cfg_home` applies to the configuration file;
* two records may name one file (`SAMPLE.AD` and `SAMPLE.OPL` each appear twice on
  the retail disc, with identical blocks): each name is written once.

Without a window, and for scripts and tests:

```
sc3_portable.exe --unpack-volume [--volume O:\STARCON3.001] [--unpack-to DIR]
    unpack: 46 file(s), 2177025 byte(s), 0 kept, 0 seed(s) left alone -> <dir>
    exit 0 = all written or already correct, 1 = one failed (named), 2 = no volume
```

The volume is looked for as `<data_dir>\STARCON3.001` first - the disc, where it
lives - then next to the executable, then in the game folder; each candidate is
*parsed*, so a file of the wrong shape is not accepted, and the one that was found
is remembered in the cfg.  `sc3_cfg_probe_disc` can also hand over the CD's drive
letter: it walks the drives for a root holding `STAR000.PIC` and `Q\`, which is the
question the retail launcher's `autorun.loc` asked.

## 7. Traps

* **The launcher must not need the game.**  Its font, its palette and its
  drawing are the port's own; `sc3_portable.exe --launcher` has to work on a
  machine that has no `SC3.EXE` at all.
* **`--demo` had to be named in `ctest`.**  `sc3_frames` used to rely on the
  demo being the default; with the installed start it says `--demo` itself.
* **Paths are ASCII.**  Every file call in this port is `fopen` /
  `FindFirstFileA`, so a path outside ASCII - a Cyrillic folder name, most
  often - cannot be opened.  `sc3_cfg_ascii_safe` exists so the launcher can say
  so; a full wide-character path layer is a separate job.
* **Do not write into the game folder.**  The cfg, the log, the saves and
  `LEGEND.INI` all live next to the executable.
* **There is one window per process.**  The launcher opens it and the game plays
  in it: `win_init` reuses the window when the geometry matches, and the
  launcher does **not** close it.  Both halves are load-bearing.  Re-creating
  the window threw away the back buffer, its colour table and every frame in
  it, and the game went on presenting into a fresh, zeroed buffer while the
  window showed something else — first white (an unblitted window), then black
  (a blit of the empty buffer).  And a window class stays registered for the
  whole process, so `RegisterClassA` answers `ERROR_CLASS_ALREADY_EXISTS`
  (1410) on the second call: treating that as a failure made Play exit the
  program with its reason printed into a console that closed with it.
* **The window has to repaint itself, and the chain has to present while it
  waits.**  A window holds only what was last blitted into it, so
  `WM_PAINT`/`WM_ERASEBKGND`/`WM_SIZE` answer from the DIB (`win_blit_now`),
  `win_init` blits one frame of palette entry 0 before anybody presents, and
  `startup_wait` presents every ~16 ms: the splash and the three start-up
  messages are 5.5 s in which the game draws nothing, and a repaint in that gap
  used to leave the window empty.
* **`SC3_PRESENT_TRACE=<file>` answers "sound, but no picture".**  Per presented
  frame it records the palette (near-white entries, the first few), how many
  back-buffer pixels are not black, and - every hundredth - whether the window
  DC still shows that buffer: `verify N: window 640x480 match 4800/4800 white 0`.
  The run log then carries `play: N frame(s) presented`, so a report of an empty
  window can be settled from the log alone.
* **A failed start is written to the run log** (`sc3_portable.log` next to the
  executable), not only to stderr, for the same reason.
* **A test run writes `LEGEND.INI`, so a gate needs `SC3_INI_HOME`.**  The suite
  does not go through `main`, so it has no cfg to take the home from: without
  `SC3_INI_HOME` its INI writer lands in the *game* directory and the reference
  file is rewritten by the run itself - after which `test_ini` and
  `test_player_cfg` fail on the next run with a text that is no longer the
  retail one.  That is the §82.6 defect reproduced on a scratch tree; the
  recipe is `SC3_ROOT=<game root> SC3_INI_HOME=<dir with the reference INI>`.
* **A closed window must not poison the next one.**  `WM_DESTROY` used to call
  `PostQuitMessage`, and the port has no `GetMessage` loop: the stray WM_QUIT
  was read by the next window's first `poll` as "the player closed it".  That
  is why changing the scale (which rebuilds the window) came up black until
  the program was restarted.  `win_init` also drains the queue before it opens
  a window.
* **`sc3_cfg_save` refuses a newer file**; do not "fix" that by bumping the
  version - bump it only when a key's meaning changes.
