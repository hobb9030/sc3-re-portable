# Where the code comes from

**Read this before writing the first line of a new module.** One page, one rule:

> **Only code that has been verified may be ported.**  That means `../src` (the
> reconstruction that rebuilds byte-for-byte) and `../src/wip` (the drafts
> `Tools/rebuild/equiv.py` calls equivalent).  Everything else in the tree is for
> *addresses, layouts, numbers and cross-checks* — never for a function's body, and
> never for "how it works".

`sc3analysis/` — the decompilation in `sc3analysis/decomp/sc3_decompiled.c` above
all — **is not a source for this port.**  It is not a fallback, not a shortcut and
not "just to look up an address".  The sections below say why, what to use instead,
and what going there cost the last time it happened.

## Provenance: which artefact is which (do not confuse the two)

| artefact | what it is | role here |
|---|---|---|
| `src/`, `src/wip/` | **the reconstruction** — the reverse-engineering reconstruction that rebuilds `SC3.EXE` byte-for-byte | **the only source of bodies** |
| `Tools/game_sim/`, `Tools/intro_sim/`, `Tools/dialog_sim/` | **the research prototype** — a Python prototype written *from* that reconstruction | a cross-check for tests; **never** a source of logic and never to be quoted as the decompilation |
| `sc3analysis/` | the decompiler's output | nothing at all |

So "the decompilation said so" always means `src/`/`src/wip/` (the reconstruction), and a
`Tools/game_sim/*.py` number is this port's own earlier guess until
`dump_va.py`/`disasm.py` shows it in the image.

## The sources, by what they may be used for

| source | may be used for | may **not** be used for |
|---|---|---|
| `sc3_game/SC3.EXE` (the player's own image) | **the authority**: every number, layout, initial value and address | — |
| `src/names.csv` (443 functions, 561 data symbols) | the name → address/kind table: `addr,name,kind,note`, addresses in hex **without leading zeros** (`c1904,melee_slot_pos,data,"struct point[25]: …"`) | — |
| `Tools/rebuild/disasm.py` | *"the view to write C from"* (its own header): the machine code of a function with symbolic names, struct field comments and a prototype.  Needs `capstone` (installed: 5.0.7) | — |
| `src/*.c`, `src/*.h` | **bodies to copy**, and the declarations/struct layouts that go with them | treating a name in a `.h` as its address (the address is in `names.csv`) |
| `src/wip/*.c` | **bodies to copy** when `equiv.py` has a verdict for them (`PORTING.md`, contract item 2: ~37 % of the game's code is here) | a draft nobody checked, or a draft's *deviation* silently kept |
| `Tools/sc3_formats/*.py`, `Tools/vox_extractor2/`, `tools/audio_ref.py`, `src_portable/tools/*.py` | **test references**: independent implementations the self tests compare against | port bodies |
| `src_portable/tools/dump_va.py VA COUNT` | the bytes of the image at an address (layouts, tables, initial values) | — |
| `Tools/game_sim/*.py` | a *cross-check* for a test, never a source of logic — the earlier research prototype, itself derived from the decompilation, so any number it asserts must also be visible in the image (`dump_va.py`/`disasm.py`) before it becomes a test | port bodies, or an argument for a behaviour |
| **`sc3analysis/`** (decomp, notes, `_names_all.csv`) | **nothing** | bodies, control flow, addresses, "what it does" |

## Why the decompilation is out

1. **It cannot be compiled.**  Every reference is an absolute virtual address
   (`DAT_000e5894`, `(&DAT_000c1284)[i * 0x1c]`), so a body taken from it would
   have to be rewritten anyway — and the rewriting is where the bugs come from.
2. **It is a derivative, not a source.**  It is a decompiler's rendering of the
   same bytes `Tools/rebuild/disasm.py` shows, with the same names from
   `src/names.csv`.  Every fact in it is available from those two, more reliably —
   `disasm.py` gives the real operand and the real stride, the decompiler guesses
   at types and folds branches.
3. **It destroys comparability.**  The port's whole design is that a ported body
   reads like `../src`'s (`STATUS.md`, "The porting tax"): same names, same field
   names, same statement order, so the next session can diff the two.  A body
   written from the decompilation carries `local_2c`, `uVar9`, `undefined4`,
   `unaff_ESI` for ever, and that diff becomes impossible.
4. **Nothing verifies it.**  `../src` is verified by the byte-exact rebuild and
   `equiv.py`; the image is verified by being the image.  A decompilation is
   verified by nothing at all.
5. **The notes copies are stale.**  `sc3analysis/notes/*.csv` (including
   `_names_all.csv` and `names_melee.csv`) are *analysis notes*, not the symbol
   table: they do not carry most data symbols.  The symbol table is `src/names.csv`.

## The mistake that produced this document

Session P6b (the ship-select screen), verbatim:

* Goal: the addresses of the fleet screen's globals, then the branch order of
  `melee_launch_next_ship`.
* What was done: `sc3analysis/decomp/sc3_decompiled.c` was opened, the decompiled
  `melee_ship_select_screen` and `melee_launch_next_ship` bodies were read, and
  `DAT_000c1904` / `DAT_000c169e` / `DAT_000c169c` were picked out of them.
* What should have been done — all three answers were already in the tree:

  ```
  src/names.csv:
    c1904,melee_slot_pos,data,"struct point[25]: the screen positions of the fleet slots"
    c169e,melee_edit_side,data,"unsigned short: the side whose fleet is being edited (0, 1)"
    c169c,melee_class_count,data,"short: the number of ship classes available in the fleet editor"
    c16a0,melee_catalogue_top,data,"unsigned short[2]: the first class shown in the catalogue"
    c16a4,melee_class_info,data,"struct melee_class[27] (0x16 bytes: +0 sprite, +4 icon, …)"
    c18f6,melee_catalogue_brake_dist,data,"unsigned short[]: the braking distance per step / 4"
    e5fe0,melee_catalogue_offset,data / e5fe2,…,buttons / e5fe4,…,step / e5fe6,…,hilite

  py Tools\rebuild\disasm.py melee_ship_select_screen
    03c30f  668b3cb504190c00 mov  di, word ptr [esi*4 + melee_slot_pos]
    03c31a  668b34b506190c00 mov  si, word ptr [esi*4 + melee_slot_pos+0x2]

  src/wip/mlaunwip.c:106-123   the kind == 4 / kind < 5 && !dat_0c1207 branch order
  ```

* Cost: an hour, and a port body that started to look decompiler-shaped before it
  was caught.  Two grep gotchas came out of it and are worth remembering:
  **addresses in `src/names.csv` have no leading zeros** (search `c1904`, not
  `^000C1904` or `^000c1904`), and the `sc3analysis/notes/` copies will not have
  the row at all.

## The recipe, with the sources filled in

`PORTING.md` is the porting recipe; this is the same list with *where each answer
comes from* made explicit.

1. **Find the function** in `src/names.csv` → its address and note.
2. **Read its machine code**: `py Tools\rebuild\disasm.py <name>` → the operands,
   the strides, the data it touches (named), the prototype.  Redirect to a file
   under `build/scratch/` and read the file — a pipe (`| Select-String`) deadlocks
   under the agent sandbox.
3. **Take the body** from `src/<file>.c`; if there is none, from
   `src/wip/<file>.c` — and if the draft is not `equiv.py`-verified, or deviates
   anywhere, say where in a comment next to the code.
4. **Bind the globals**: the address from step 1, resolved once in
   `*_init_world(&data)`; read and write the image's bytes in place (`MB`/`MW`/`MD`
   of `game_melee_battle.h`), never copy game data into the repository.
5. **Keep the packing**: any struct that views a record of the image goes inside
   `SC3_PACK_PUSH`/`SC3_PACK_POP`.
6. **Test against an independent reference** (the image's numbers through
   `dump_va.py`, a Python reference, or the original's own tables), and check once
   that the test *fails* when the code is wrong.
7. **Gate**: `build_win32.bat test` → 0 warnings, `ctest` 2/2, `--selftest`
   0 failures, nothing hangs headless.

## Red flags

Stop and re-check when any of these is true:

* You are about to open `sc3analysis/…`.  → `src/names.csv` first, then
  `disasm.py`, then `build/scratch/` dumps.
* You are typing `DAT_000xxxxx`, `local_2c`, `uVar3`, `undefined4`, `param_1`,
  `unaff_SI` into port code.  → wrong source; the body comes from `../src`.
* A symbol "is not in the symbol table".  → search without leading zeros
  (`c1904`), and try the other spelling (`melee_slot_pos`, `slot_pos`); 561 data
  symbols are there.
* You are explaining behaviour from a Python simulation.  → it is a cross-check
  only: find the same number in the image before it goes into a test.
* You are porting something that exists neither in `../src` nor in `../src/wip`,
  and `disasm.py` does not settle it.  → **ask the human.**  Do not decompile
  "just this once".

## Where each usual question is answered

| question | answer lives in |
|---|---|
| what is this address / how big is this table? | `src/names.csv`, then `tools/dump_va.py`, then `disasm.py` |
| what does this function do, exactly? | `src/` (byte identical) → `src/wip/` (`equiv.py`) → `disasm.py` |
| how do I prove my port is right? | an independent reference: the image's own numbers, `Tools/sc3_formats/*.py`, `tools/audio_ref.py`, or the original's tables |
| what is still missing? | `game_hooks.h` (the single list), `STATUS.md`'s "Next", `ROADMAP.md` |
