# Toolchain: headless Ghidra, an LE/LX loader and the `retrokit` MCP server

This document describes the external reverse-engineering toolchain used to turn `SC3.EXE` into a readable Ghidra project. That toolchain is **retro-kit** (`retrokit`), an independent open-source pipeline for 32-bit games of 1993–2010 built on headless Ghidra: it imports the LE/Linear Executable with its own loader, applies the fixups, recovers functions from fixup targets, recovers strings, prototypes and library signatures, exports a flat `.c` plus index files, and can be driven by an agent over an MCP server. It is the "method" of this project. The toolchain is **not vendored** into this repository: no part of `retrokit` is copied here, the repository only links to it upstream (Apache-2.0, © its authors), and what follows is the practical recipe — how to install it and run it against `SC3.EXE`, the Ghidra recipe, and the workspace caveats observed on this game.

> Upstream: <URL to be added by the maintainer>

`retrokit` is licensed **Apache-2.0** and lives in its own repository; a local `retrokit\` directory is just a checkout of it. Everything below about commands, its own docs (`retrokit\README.md`, `retrokit\docs\…`) and its directory layout refers to that upstream checkout, not to files shipped here.

## 1. What it is and what it runs on

| Property | Value |
|----------|-------|
| Project | retro-kit, `git describe` = `v0.2.0-2-g57470fd` (2 commits after the v0.2.0 release), license Apache-2.0 |
| Formats | DOS **LE/LX** (DOS/4GW, DOS/32A, PMODE/W, CauseWay, DOS/4G bind, OS/2 LX, VxD) on Watcom; Win32 **PE** (MSVC) |
| Dependencies | Ghidra 12.x, JDK 21+, Python 3.10+, `capstone` (the only runtime dependency) |
| What it provides | its own LE/LX loader for Ghidra + cspecs for both Watcom calling conventions; function recovery from fixups; strings, prototypes, library signatures; `.c` export + indexes (`functions.csv`, `calls.txt`, `strings.txt`, `fixups.txt`, `imports.txt`) |
| For agents | MCP server (`retrokit mcp <workspace>`, stdio, no third-party packages) |

## 2. Why Ghidra and not IDA

For this game IDA is not needed and adds nothing:

- LE/Linear Executable (DOS/4GW BW-bound) is opened in Ghidra by **retrokit's own loader**, which applies 19 224 fixups and sets object permissions — without that the decompiler does not see code references to strings/data. In IDA this needs a separate LE loader and manual setup.
- The Watcom calling convention (`__watcall`/`__watcall_stack`) already exists in retrokit as two cspecs and is detected automatically; in IDA it has to be described by hand.
- Export to a flat `.c` plus indexes (`functions.csv`, `fixups.txt`, `strings.txt`) and the MCP server are designed for agent-driven work; IDA has no comparable "text" interface.
- A second tool would only add address discrepancies with nothing to cross-check.

## 3. Commands (what is available)

| Command | Purpose |
|---------|---------|
| `doctor` | environment check (Python, Ghidra, Java, loader, cspec) |
| `install-loader` | build and install the LE/LX loader + cspecs into Ghidra (once per Ghidra installation) |
| `info EXE` | format, extender, compiler, calling convention, libraries used |
| `analyze EXE` | full pipeline → `EXE_analysis\` (import, analysis, strings, prototypes, export) |
| `reexport`, `names`, `show`, `tables` | re-export, apply `names_*.csv` names, print functions, pointer tables |
| `entries`, `modules`, `classes`, `libs`, `sigs` | PE functions without references, module map by assert strings, C++ classes (RTTI), library catalogue, signatures |
| `mcp` | MCP server over workspaces (stdio) |
| `convert`, `le`, `rnc`, `flic`, `strings`, `match` | convert XMIDI/HMI/VOC/Smacker/FLIC, read LE tables, RNC, FLIC, string inventory, carry names between EXEs |

Anchor: the full `--help` text and the pipeline logic live in `retrokit\cli.py`, `retrokit\pipeline.py` (upstream checkout).

## 4. Built-in documentation (mandatory reading)

| File | About |
|------|-------|
| `retrokit\README.md` | overview, installation, workspace layout, what the pipeline does |
| `retrokit\AGENTS.md` | how an agent should work with a workspace (MCP or files) |
| `retrokit\docs\WORKFLOW.md` | **the full methodology**: identification, cspec/calling conventions, the LE pipeline, searching through megabytes of C, data formats, porting to a second EXE version, porting the result |
| `retrokit\docs\MCP.md` | MCP server: tools and their parameters |
| `retrokit\docs\AGENT_PROMPTS.md` | task templates for agents (structure, world generator, entities/AI, rendering) |
| `retrokit\docs\ROADMAP.md`, `docs\MAINTAINING.md` | plans and maintenance |

Useful `WORKFLOW.md` sections for SC3: §0–1 (identifying LE and choosing `__watcall` vs `__watcall_stack`; on SC3 it is usually the stack convention — `ADD ESP,n`), §2 (order of passes), §3 (navigating code via `strings.txt`/`fixups.txt`), §4 (data formats).

## 5. Directory layout

```
retrokit\
  retrokit\            Python package (cli.py, pipeline.py, formats.py, sigs.py, fuzzy.py,
                       libs.py, media.py, mcp_server.py, ...)
    ghidra_scripts\    Java scripts for headless Ghidra (CreateFunctionsFromFixups,
                       MarkStringsConstant, ApplyStackConvention, RecoverPrototypes,
                       ExportDecompiled, DumpFixups, ...)
    le-loader\         LE/LX loader for Ghidra (Java) + Watcom cspec (data\languages)
    sigs\              ready-made library signatures (Watcom RTL, math, zlib, libjpeg)
    knowledge\         libraries.json + prototypes (watcom_clib.h, win32\…)
    tools\             standalone utilities (le.py, flic.py, rnc.py, find_tables.py, ...)
  scripts\             build_sigs.py, gen_com.py
  tests\               synthetic tests and baseline
  docs\                WORKFLOW, MCP, AGENT_PROMPTS, ROADMAP, MAINTAINING
```

## 6. State in this project [V]

- The analysis was made with Ghidra **12.1.4** and the `retrokit-le-loader` extension installed; a repeated `install-loader` is only needed after a Ghidra upgrade.
- Python 3.13 with **`capstone`** and **`unicorn`** (needed for the reference runs); `retrokit` is not installed — running from the checkout works:

```powershell
cd retrokit
$env:GHIDRA_INSTALL_DIR = '<Ghidra installation>'
py -m retrokit doctor
py -m retrokit info ..\sc3_game\SC3.EXE
```

- Verified `info` output: `LE, 1 189 325 bytes`, extender **Phar Lap (DOS/4G)**, compiler **Watcom C/C++**, object 1 `0x10000`/`0x81935`/`0x2045`, object 2 `0xA0000`/`0x7DAB0`/`0x2043`, libraries: Watcom RTL 1994, Miles AIL, DIGPAK/MIDPAK, VESA/UniVBE.
- **The calling convention is register-based (`watcomreg`)**, determined automatically: 11 706 direct calls, in 76% (8 947) the arguments are prepared in EAX/EDX/EBX/ECX, `ADD ESP,n` appears in only 10% (1 145). For comparison: the old manual disassembly ran with `-cspec gcc`, i.e. with the stack convention — call arguments were lost there.

## 6.1 Primary analysis completed [V]

Workspace: `SC3_analysis\` (created by `py -m retrokit analyze ..\sc3_game\SC3.EXE -o ..\SC3_analysis`).

| Stage | Result |
|-------|--------|
| Import by the LE loader | `2 objects, 194 pages, 19225 fixups`, applied `sel16 1, off32 19224`; language `x86:LE:32:default:watcomreg` |
| Functions from fixup targets | 1 133 functions (356 new disassemblies), 62 switch tables / 537 cases; a second pass added 2 more |
| Library signatures | 68 functions named (11 exact, 57 by similarity) |
| Strings | 72 short strings defined, 1 784 marked `constant` |
| Prototypes | 115 functions with a parameter count derived from stack cleanup (6 varargs), **2 850 functions with prototypes over 33 levels of the call graph** |
| Export | **2 894 functions**, `sc3_decompiled.c` = 3 431 659 B, `fixups.txt` 19 219 records, `strings.txt` 1 788 strings, `calls.txt` |
| Pointer tables | 1 461 function pointers in data, 179 contiguous tables (largest `@0xCA9E8`, 667 entries) |
| Noise metrics | `unaff_` 2 628, `extraout_` 543, `undefined8` 2 |

What the decompilation shows (checked in `decomp\sc3_decompiled.c`):

- the anchors matched: `_entry` @ `0x66A8C`, `__CMain` @ `0x793B4`;
- strings appear as literals where the code takes their address directly
  (`"No memory for text data"`, `"Can\'t open file %s"`, `"ERROR: No space for text %d + %d >= %d"`);
- `PRELOAD` (`0xA01C4`) is addressed as DATA from `FUN_00013af0` — matching the old notes;
- pool strings that are reachable only through pointers in `obj2` (1 039 of 1 279 according to the old notes) are not printed as literals — the code reads the pointer from data; this is expected.

## 6.2 New compared with the old notes

Earlier, pre-LE string-limit findings declared the string `ERROR: No space for text %d + %d >= %d` dead (0 xref). In the correct LE image with fixups it is **alive**:

- `FUN_000130b0` — text subsystem initialisation: opens `SC3STR.DAT`, reads the segment table into `DAT_000dfe40`, sets the limit `DAT_000e0564 = 0xC00` (3072) with degradation by 0x100 on memory shortage, allocates the buffers (`No memory for text data`);
- `FUN_000136c0` — reads records and checks for overflow: `used + need >= limit` → prints `ERROR: No space for text …`; `DAT_000e0562` = "used", `DAT_000e0564` = limit;
- both are variables in object 2 BSS (VA `0xE0562`/`0xE0564`), i.e. the limit **is computed at runtime** and is not a constant inside the EXE.

Conclusion: the earlier assumption "the limit does not get in the way, the string is dead" is wrong — a text edit has to take the live check into account (although the limit itself applies to `SC3STR.DAT`).

## 6.3 Operational detail: Ghidra and the sandbox

Under the harness sandbox (writes only into the working directory) Ghidra crashes on start: `LaunchSupport` writes `%APPDATA%\ghidra\ghidra_12.1.4_PUBLIC\java_home.save` and without it does not find the JDK. The fix — redirect its directories into the workspace before launch:

```powershell
$base = 'SC3_analysis\.ghidra_home'
New-Item -ItemType Directory -Force -Path "$base\roaming","$base\local","$base\temp" | Out-Null
$env:APPDATA = "$base\roaming"; $env:LOCALAPPDATA = "$base\local"; $env:TEMP = "$base\temp"; $env:TMP = "$base\temp"
```

## 6.4 Name annotation progress (live status)

Names accumulate in `SC3_analysis\notes\names_<topic>.csv` (`addr,name,V|G,comment`) and are applied with a single command `py -m retrokit names ..\SC3_analysis` (re-export takes ~6–8 minutes).

| Names file | Rows | What it covers |
|------------|------|----------------|
| `notes\sigs\names_sigs.csv` | 68 | Watcom RTL (automatic, by signatures) |
| `notes\names_startup.csv` | 53 | entry chain `_entry → cstart_main → __CMain → main`, path initialisation from `LEGEND.INI`, text DB, `save_game`/`load_game` and 10 chunk pairs, INI/timers/input |
| `notes\names_saveload.csv` | 9 | `load_read_raw`, `restore_loaded_view`, `printf`, index wrappers `*_handle` |
| `notes\names_runtime.csv` | 8 | `malloc`, `free`, `sprintf`, `strstr`, `atoi`, `kbhit`, `getch`, `dos_int_call` |
| `notes\names_text.csv` | 5 | `text_get`, `text_decompress`, `gw_fread`, `char_width`, `text_width` |
| `notes\names_core2.csv` | 3 | `text_printf`, `load_ini_and_cmdline_overrides`, `ungetch` |
| `notes\names_ail.csv` | 58 | Miles AIL 3.03 API from the functions' own usage strings [V] |
| `notes\names_data.csv` | 18 | data labels: world/button tables, `ini_text`, `cmdline_overrides`, `screen_surface`, `world_day/time` |
| `notes\names_ui.csv` | 83 | menus, dialogs, help, input, save/load dialogs |
| `notes\names_audio.csv` | 58 | Miles AIL: music, effects, voice, ADPCM |
| `notes\names_video.csv` | 105 | modes, palette, sprites, text, frame presentation |
| `notes\names_world.csv` | 185 | map, systems/planets, economy, fleets, event queue |

Status: **574 addresses in the CSVs**: 68 signatures (11 [V] / 57 [G]) + 506 from annotation (325 [V] / 181 [G]), applied in two passes; **1 203 functions with meaningful names** out of 2 894 (~42 %). The consolidated map of subsystems and structures is in [function-map.md](reverse-engineering/function-map.md). Names-file validation — `SC3_analysis\notes\_validate_names.py` (addresses, identifiers, conflicts; currently clean).

Useful facts obtained while annotating:

- the asset path is built by `build_asset_path` (`%s%03d.%s`), and the asset-kind table (`0xac1e4`) is: `0=PIC`, `1=RGN`, `2=FNT`, `3=VOC`, `4=Q`, `5=SAV` — i.e. `Q` containers (video+sound) are addressed by number, for example `FUN_00066e20(4, 0x38d)` = Q movie #909;
- **save-file format**: `[u32 marker 0x42861537][0x50-byte header (chunk 0)][chunks]`, chunk order `GOLB DIAG QUEU SYST PLAN RACE OBJS DIGS COLO FLEE`, terminator `END!`; `load_game` checks the marker and prints `WARNING: BAD SAVE DATA`, then `restore_loaded_view` (screen/subsystem choice by `DAT_000aee98`). `QUEU` = 4 bytes + 32 records `{ptr→offset, int}` (stride 8); `SYST` = records of 26 bytes (three u16) at `0xB3AF0`;
- `save_write_raw`/`load_read_raw` can write not only to a file but also to memory (`DAT_000b0008 + DAT_000b000c`) — probably for intermediate assembly/verification of blocks;
- `file_exists` = `access(path, R_OK) == 0` (via `FUN_00079645(name, 4)`);
- save/load UI: `FUN_00017cb0` (`"Save Game"`, "Overwrite previous saved game?") and `FUN_00017e20` (`"Load game:"`) — candidates for the names `save_game_dialog`/`load_game_dialog`.

Operational detail: `ApplyNames` runs **after** `ApplyLibraryPrototypes` within one pass, so prototypes for the library functions just named (`malloc`, `sprintf`, …) appear on the **next** re-export — that is normal, a second pass is enough.

## 7. What to do next (order from WORKFLOW)

1. For agent-driven work: `py -m retrokit mcp ..\SC3_analysis` (stdio), or work through the files directly.
2. Function names — in `notes\names_<topic>.csv` (`addr,name,V|G,comment`), applied by: `py -m retrokit names ..\SC3_analysis` (re-export).
3. Start annotation from `__CMain` → `main`, then the data loaders (`FUN_000130b0`, `FUN_00013af0`, `FUN_000136c0`), then follow `strings.txt`/`fixups.txt` into the subsystems.

Pitfall notes (from `WORKFLOW.md`, important for SC3): a wrong cspec throws away call arguments; a "no-return" flag tears the callers apart; data blocks must be `rw`, otherwise the decompiler substitutes constants for globals. In a hand-built SC3 Ghidra project the blocks had to be laid out by hand with a `SC3Prep.java` script — the current approach through the loader handles that.

## 8. Legal framework (from `AGENTS.md`)

Decompiled game code and game data belong to the rights holder: keep them only inside the working directory (workspace), never move them into issues or the repository. Library signatures may only come from open/free sources.
