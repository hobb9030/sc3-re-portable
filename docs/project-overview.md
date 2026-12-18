# Project overview: directory map, target-binary facts and environment

This is the map of the project: which directory plays which role, how the pieces feed each other, the anchor facts about the target binary, and the state of the analysis environment. The goal of the project is to **reverse and reconstruct `sc3_game\SC3.EXE`** (Star Control 3, DOS, 1996: LE format under DOS/4GW, Watcom C/C++), preserving and reusing the work of earlier stages (Ghidra decompilation, data-format utilities). Only our own code and this English documentation are published — no game assets are redistributed, so `sc3_game\` is referenced here purely as the analysis target.

## 1. How everything fits together

```text
             ┌──────────────────────────────────────────────────────────┐
   TARGET    │sc3_game\                                                 │
             │SC3.EXE  — LE, Watcom, ENG (MD5 33C3EED1…)                │
             │SC3STR.DAT, fonts, sound drivers                          │
             └────────────────┬───────────────────────────────┬─────────┘
                              │ reverse                       │ run / verify builds
             ┌────────────────┬───────────────┐     ┌─────────┬─────────┐
             │retrokit\                       │     │DOSBox-X\          │
             │method: headless Ghidra 12.x    │     │dosbox-x.exe +     │
             │LE/LX loader + Watcom cspec     │     │conf (no mounts    │
             │analyze / MCP / signatures      │     │configured)        │
             └────────────────┬───────────────┘     └───────────────────┘
                              │ analysis results
             ┌────────────────┬───────────────┐     ┌───────────────────┐
             │SC3_analysis\                   │     │Tools\             │
             │decomp\*.c, functions.csv,      │ ◄─► │Qtool (Java):      │
             │fixups.txt, calls.txt, strings, │     │SC3STR.DAT, QU;    │
             │Ghidra project, notes\          │     │VOC: voc_extractor,│
             └────────────────────────────────┘     │sc3devoc.py        │
                                                    └───────────────────┘
```

What the arrows mean:

- `sc3_game` — the **input** and at the same time the target artifact: every finding is checked against it.
- `retrokit` — the **method**: turns the EXE into a Ghidra project and into text (`decomp\*.c`, `functions.csv`, `fixups.txt`), and hands data to agents over MCP.
- `SC3_analysis` — the **results**: the decompiled functions, the call graph and the string pool in a form the tools can read.
- `Tools` — **utilities / data-format specifications** (texts `SC3STR.DAT`, Q archives, VOC voice-over); in places they contain a better breakdown of the structures than the notes do.
- `DOSBox-X` — the **test bench** (running the game and the builds).

## 2. Folders

| Folder | Role | Key facts | State |
|--------|------|-----------|-------|
| `sc3_game\` | Target game (ENG) | `SC3.EXE` 1 189 325 B, LE, Watcom; `SC3STR.DAT` 316 927 B (compressed); no CD data — the paths in `LEGEND.INI` point to `D:\` | original state, never modified |
| `retrokit\` | Reverse-engineering tool | git checkout `v0.2.0-2-g57470fd` (2 commits after the v0.2.0 release), Apache-2.0, Python ≥3.10 + Ghidra 12.x + capstone; MCP server | runs from the checkout (`py -m retrokit`); `capstone` (for `--cspec auto`/`match`) and `GHIDRA_INSTALL_DIR` must be present, see *Environment state* |
| `Tools\` | Format utilities | `Qtool` (Maven/Java, built into `target\classes`), `voc_extractor` (unvoc.py + devoc.exe + `FileStructure.xlsx`), `vox_extractor2\sc3devoc.py` | sources in place, the `target\classes` build exists |
| `DOSBox-X\` | Runtime environment | `dosbox-x.exe` (23 MB), `dosbox-x.conf` — the `[autoexec]` section **is empty**, there is no `mount` | ready to run once the mounts are configured |
| `SC3_analysis\` | **Primary-analysis workspace** | `decomp\`: 2 894 functions, 3.43 MB of C, `functions.csv`, `fixups.txt` (19 219), `strings.txt` (1 788), `calls.txt`; `ghidra_project\Game.gpr`; `notes\`, `logs\` | ready — the `retrokit analyze` run succeeded (see `docs/toolchain.md`) |

## 3. Anchor facts about the target binary

Verified with `retrokit info`, by parsing the headers and by cross-checking the MD5:

| Property | Value |
|----------|-------|
| File | `sc3_game\SC3.EXE`, 1 189 325 B (`0x1225CD`), MD5 `33C3EED1C80033C75EDEBF759366A7C2` |
| Format | LE (Linear Executable), DOS/4G **BW-bound** (chain MZ → BW → nested MZ → LE) |
| Nested MZ / LE header | `0x352A4` / `0x37C3C` |
| Page data | **`0x60CA4`** (LE offsets are counted from the nested MZ) |
| Object 1 (code) | VA `0x10000`, vsize `0x81935`, 130 pages, flags `0x2045` |
| Object 2 (data) | VA `0xA0000`, vsize `0x7DAB0`, 64 pages (the last one `0x929`), flags `0x2043`; BSS after `0xE0000` |
| Entry | EIP `0x56A8C` (object 1) → VA `0x66A8C` |
| Fixups | ≈19 224 (the notes record 19 223 / 19 224 / 19 225) |
| BWP overlay (DOS/4GW loader) | `0xF474`, `VMM.EXP` at `0xF4E4` |
| Text pool | file `0xE2E68–0xEE894` (47 660 B) → VA `0xA01C4–0xABBF0`, inside object 2 |
| Compiler/libraries | Watcom C/C++ (RTL 1994), Miles Sound System/AIL, DIGPAK/MIDPAK, VESA/UniVBE |

File ↔ VA conversion (useful when working with Ghidra):

- object 1: `VA = 0x10000 + (file − 0x60CA4)`
- object 2: `VA = 0xA0000 + (file − 0xE2CA4)`

## 4. What the analysis needs

| Component | What it needs |
|-----------|---------------|
| Ghidra | 12.x (the analysis was made with 12.1.4), with the `retrokit-le-loader` extension installed |
| JDK | 21 — Ghidra's own requirement; `GHIDRA_INSTALL_DIR` points at the Ghidra installation |
| Python | 3.13 (`py`), plus `capstone` (for `--cspec auto` and `match`) and `unicorn` (the reference runs) |
| `retrokit` | not installed via pip; run from its checkout: `cd retrokit; py -m retrokit …` |
| Analysis workspace | `SC3_analysis\` — the primary decompilation (see `docs/toolchain.md`) |

Minimal bring-up (from the project root):

```powershell
$env:GHIDRA_INSTALL_DIR = '<Ghidra installation>'
cd retrokit
py -m retrokit doctor
py -m retrokit info ..\sc3_game\SC3.EXE         # LE, DOS/4G BW-bound, Watcom, watcomreg
```

`retrokit analyze ..\sc3_game\SC3.EXE -o ..\SC3_analysis` — the result is in
`SC3_analysis\` (pipeline and operational details in `docs/toolchain.md`).

Ghidra writes its settings to `%APPDATA%\ghidra` (outside the working directory); under a
sandbox the directories are redirected into the workspace (`.ghidra_home\`, see
`docs/toolchain.md`).

## 5. Where to look next

- What exactly is in the target folder and how the EXE is laid out → `docs/game-and-binaries.md`
- How to reproduce/extend the analysis → `docs/toolchain.md`
- What is already known about LE and the string pool → `docs/reverse-engineering/le-executable-and-loader.md` and `docs/data-formats/text-strings.md`
- Data-format breakdown done with the utilities → `docs/data-formats/text-strings.md`
