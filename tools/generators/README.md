# Generators and instruments kept from the development tree

These two scripts are the ones the documentation cites by their old scratch paths
(`portable_docs/STATUS.md`, `HYBRID-RECOVERY-PLAN.md`).

| script | was | what it does |
|---|---|---|
| `genweapons.py` | `build/scratch/genweapons.py` | generated the port's weapons module — `src/game/game_melee_w_*.c`, 286 functions — mechanically from the reconstruction's 70 `w4*/w5*/projimp/chmmr` files: renames the battle's structs, turns every global into a macro over the image's own bytes, keeps the function bodies verbatim. It needs the reconstruction (`../src`); run it as `py genweapons.py <reconstruction>\src <this repo>\src\game`. |
| `palcheck.py` | `build/scratch/palcheck.py` | the palette measurement behind the ICOM dialogue fix: reads a `STARnnn.PIC` pack from the game's data and prints the size and contents of each picture's palette chunk, so "which picture owns entries 0..0x2F" is a number, not an opinion. It needs the game data. |

Both are development instruments, not part of the build: nothing in `CMakeLists.txt`
runs them. They are here because a session that has to **re-derive** one of those
two results needs the exact tool that produced the first one.
