# Research documentation — the original game, studied

Everything here is the project's own English write-up of the original 1996 DOS game
*Star Control 3*: its behaviour, the formats it uses, and the executable the port was
translated from.  No game data is published — every table is documented so that it can
be regenerated locally from your own copy of the game.

These are the **research** documents, shared with the companion repository `sc3re-dos`;
the port's own documentation (state, known issues, the oracle, the porting recipe) is in
[`../portable_docs/`](../portable_docs/README.md).  Paths such as `Tools/game_sim/`,
`harness/prepare.py` or `src_reconstructed/` inside these documents name tools and trees
of the research project they come from; they are not part of this repository.

## Start here

| document | what it gives you |
|---|---|
| [`project-overview.md`](project-overview.md) | the map of the whole project: what exists, what it is for, how the pieces relate |
| [`glossary.md`](glossary.md) | the vocabulary: LE image, object, page, fixup, palette LUT, `[V]`/`[G]`/`[U]` markers |
| [`game-and-binaries.md`](game-and-binaries.md) | what the game ships: executables, `GM.XMI`, `SC3STR.DAT`, drivers, data files |
| [`toolchain.md`](toolchain.md) | the external reverse-engineering toolchain (`retrokit`, Ghidra) and how to use it |

## Formats

| document | contents |
|---|---|
| [`reverse-engineering/le-executable-and-loader.md`](reverse-engineering/le-executable-and-loader.md) | the LE image: nested MZ, header, page map, object table, 19 219 fixup records, string pool, the VA <-> file mapping — the format the port's own loader (`src/format/`) reads |
| [`data-formats/images-and-palettes.md`](data-formats/images-and-palettes.md) | `.PIC` container, LZ + Huffman decoder, palette model, per-screen palettes, the decoded-pack inventory |
| [`data-formats/rendering-rules.md`](data-formats/rendering-rules.md) | the nine rendering rules R1-R9 and the "screen -> palette" table |
| [`data-formats/audio.md`](data-formats/audio.md) | XMIDI dialect, race -> track table, OPL patch bank, offline rendering through the emulated `SBLASTER.MDI` |
| [`data-formats/text-strings.md`](data-formats/text-strings.md) | `SC3STR.DAT`, Q-containers, the in-EXE string pool, the `Qtool` utility |
| [`data-formats/save-files.md`](data-formats/save-files.md) | the save format: untagged block chain, field maps, cross-check with a third-party save editor |

## Subsystems

| document | contents |
|---|---|
| [`subsystems/gameplay-world.md`](subsystems/gameplay-world.md) | the world model and the rules the original applies: systems, planets, colonies, fleets, clock, screen map |
| [`subsystems/screens.md`](subsystems/screens.md) | the layout of every screen, reproduced from the code (rects, picture ids, hit boxes, metrics) |
| [`subsystems/system-screen.md`](subsystems/system-screen.md) | the System screen in detail: draw order, PLAN data, radar as a flight console, fleet window |
| [`subsystems/orbit-and-panels.md`](subsystems/orbit-and-panels.md) | the orbit panels: crew/RU transfer, colony creation, dig sites, starbase upgrades, panel anchoring and group frames |
| [`subsystems/artifact-verbs.md`](subsystems/artifact-verbs.md) | artifact verbs: the 70 handlers, item state semantics, the text channel, scheduled events |
| [`subsystems/dialogs.md`](subsystems/dialogs.md) | the dialog engine: 3 501 nodes, choice lists, portraits, voice-over, dynamic transitions |
| [`subsystems/story-chain.md`](subsystems/story-chain.md) | the story chain: message movies, scheduled events, fleet handlers, the two endings |
| [`subsystems/audio-sfx.md`](subsystems/audio-sfx.md) | sound effects: the VOC bank, the id table 0xF10...0xF23, the mixer, the Volume Control screen |
| [`subsystems/save-load.md`](subsystems/save-load.md) | saving and loading in the game and in the prototype |

## Melee (the battle system)

| document | contents |
|---|---|
| [`melee/ships.md`](melee/ships.md) | the 27 ship classes and their 90-byte records, HUD, frame physics, fleet data, auto-resolve matrix |
| [`melee/weapons.md`](melee/weapons.md) | weapons and special weapons: the projectile description, 24 special handlers, per-class map |
| [`melee/scene.md`](melee/scene.md) | the battle scene: 93 sprite sets, frame selection, camera, isometric projection, starfield, planet, lasers, music, 25 fps |
| [`melee/ship-select-and-fleet.md`](melee/ship-select-and-fleet.md) | the ship-selection screen, the fleet-setup screen (catalogue, 2 500-point score), smooth catalogue scrolling |
| [`melee/collision.md`](melee/collision.md) | object classes and the collision matrix, pixel masks, ray hits, bounce and contact damage |
| [`melee/effects.md`](melee/effects.md) | effect sets, the impact pipeline, the explosion profile, muzzle flashes, per-race shot deaths |
| [`melee/race-objects.md`](melee/race-objects.md) | what the "race sets" really are: laser sparks, fighters, Chmmr zapsats and the Melee object layout |
| [`melee/shields.md`](melee/shields.md) | the three shields: Ploxis (reflect), Utwig (absorb), LK (bubble), compared side by side |
| [`melee/harika-and-pkunk.md`](melee/harika-and-pkunk.md) | Harika dash + regeneration, Pkunk phoenix rebirth |
| [`melee/controls.md`](melee/controls.md) | battle input: two players, keyboard-layout independence, hints, focus |

## Reverse engineering

| document | contents |
|---|---|
| [`reverse-engineering/function-map.md`](reverse-engineering/function-map.md) | the 1 203 named functions (of 2 894) by subsystem, with addresses — the name a ported function carries in `src/game/` is the one in this map |
| [`reverse-engineering/function-index.csv`](reverse-engineering/function-index.csv) | **machine-readable index** of every function: `address,name,module,file,size,callers,callees,evidence` — 2 317 rows |
| [`reverse-engineering/calls.txt`](reverse-engineering/calls.txt) | **the call graph**: 7 174 edges, `caller -> callee`, addresses plus names |
| [`reverse-engineering/source-tree.md`](reverse-engineering/source-tree.md) | the reconstructed source tree and its rules (the companion `sc3re-dos` repository) |
| [`reverse-engineering/le-executable-and-loader.md`](reverse-engineering/le-executable-and-loader.md) | the executable format and how to reproduce the analysis |

## Where the port itself is documented

| document | contents |
|---|---|
| [`../README.md`](../README.md) | what this repository is, the build, how to play |
| [`../START-HERE.md`](../START-HERE.md) | the orientation for a new session |
| [`../portable_docs/SESSION-START.md`](../portable_docs/SESSION-START.md) | the current state box, the commands, the numbers to expect |
| [`../portable_docs/STATUS.md`](../portable_docs/STATUS.md) | what is verified, against which reference, and the traps |
| [`../portable_docs/KNOWN-ISSUES.md`](../portable_docs/KNOWN-ISSUES.md) | the defect register |
| [`../portable_docs/ORACLE.md`](../portable_docs/ORACLE.md) | the differential harness against the DOS build |

## Reading paths

* **I want to understand the executable** — `reverse-engineering/le-executable-and-loader.md`
  → `reverse-engineering/function-map.md` → `reverse-engineering/source-tree.md`.
* **I want to work on Melee** — `melee/ships.md` → `melee/weapons.md` →
  `melee/collision.md` → `melee/effects.md` → `melee/scene.md`.
* **I want to work on formats** — `data-formats/images-and-palettes.md` →
  `data-formats/rendering-rules.md` → `data-formats/audio.md` →
  `data-formats/text-strings.md`.
* **I want to work on the interface** — `subsystems/screens.md` →
  `subsystems/system-screen.md` → `subsystems/orbit-and-panels.md`.

## Conventions used in these documents

* Hex offsets are file offsets; `0x...` addresses are virtual addresses of the
  original image unless stated otherwise.
* `[V]` — verified in the code, in the data, or measured on a frame.
  `[G]` — inferred from surrounding code, plausible but not proven.
  `[U]` — unknown; the code is missing or has not been found yet.
* `Tools\...` paths refer to the research project these documents come from. Game files
  are never referenced as included content: they are what *you* supply.
