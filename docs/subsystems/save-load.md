# Saving and loading a game: `save_game` 0x17FC0 / `load_game` 0x180D0

This document takes the save system apart: how `save_game` 0x17FC0 writes an **untagged** chain
of blocks (`HEADER` 0x50 → `GOLB` → `DIAG` → `QUEU` → `SYST` → `PLAN` → `RACE` → `OBJS` →
`DIGS` → `COLO` → `FLEE`) terminated by the stamp `0x42861537`, how `load_game` 0x180D0 reads
it back in the same order and warns on a bad stamp, what the 0x50-byte header (the save name
built from `clock_format()`) and the `STAR%03d.SAV` naming are, how the save/load dialogs build
their slot list with `enum_save_files` 0x17430 and `ui_select_from_list` 0x176A0, and what the
prototype does instead — its own documented JSON container `sc3sim-save/1` with the game's
section names plus `TIME` and `STORY`.

Markers: `[V]` — taken from the code or the data and verified, `[G]` — hypothesis or
prototype simplification, `[U]` — not established.

> Save files are **not** published with this repository. The prototype writes its own saves into
> `sc3_game\SAVES\`, and both the game's own `STAR0nn.SAV` files and those prototype saves are
> produced locally from the reader's own copy of the game.

## 1. How the original does it `[V]`

`save_game` 0x17FC0 calls the block writers **one after another**, and `save_register_chunk`
0x181F0 simply calls the function it was given (the tag is ignored):

```c
save_register_chunk(0,     save_chunk_header);   // 0x50 bytes of header
save_register_chunk("GOLB", save_chunk_golb);    // 0x29240 — story globals
save_register_chunk("DIAG", save_chunk_diag);
save_register_chunk("QUEU", save_chunk_queu);    // 0x10230 — deferred-event queue
save_register_chunk("SYST", save_chunk_syst);    // 0x28A30
save_register_chunk("PLAN", save_chunk_plan);    // 0x2B930
save_register_chunk("RACE", save_chunk_race);    // 0x287A0
save_register_chunk("OBJS", save_chunk_objs);    // 0x29B90 — 8 bytes per object (state/flags/count)
save_register_chunk("DIGS", save_chunk_digs);    // 0x282E0
save_register_chunk("COLO", save_chunk_colo);    // 0x2E980
save_register_chunk("FLEE", save_chunk_flee);    // 0x2CEB0 — fleets and ships
save_register_chunk("END!", 0);                  // end-of-list marker, writes nothing
save_write_raw(local_c, 4);                      // prints 0x42861537
```

`load_game` 0x180D0 registers the reads in the same order and verifies the stamp
(`local_c != 0x42861537` → `"WARNING: BAD SAVE DATA"`), then calls `restore_loaded_view()`.
There are **no tags in the file** — the layout is defined purely by the order of the blocks and
their fixed sizes.

The 0x50-byte header holds the **save name**: `save_game_dialog` 0x17CB0 takes
`clock_format()` ("Day N, MMM:SS") and appends service text. The save directory is
`set_save_dir("STAR")` and the file names are `STAR%03d.SAV` (`build_asset_path(5, id)`,
kind 5 → the extension `SAV`).

The slot list is built by `enum_save_files` 0x17430: it reads the 0x50-byte headers, sorts them
by number and, when saving, inserts the row `[New Save File]`; the choice is made with
`ui_select_from_list` 0x176A0 (highlight colour 0xE, scrolling). `load_game_dialog` 0x17E20 is
the same without the "new file" row.

**Important for this project:** `sc3_game\` already contains the **real** game saves
(`STAR001.SAV` … `STAR032.SAV`, the EXE format, 22–30 KB). Nothing may be written there — the
prototype uses its own directory `sc3_game\SAVES\`.

## 2. The prototype's format `[G]`

`Tools\game_sim\savegame.py` writes a JSON document `sc3sim-save/1` with the same section names
in the same order:

| section | contents | original |
|---|---|---|
| `header` | `{name, clock, day, system}` — what the slot list shows | `save_chunk_header` (0x50 bytes) |
| `GOLB` | story globals (`world.globals`, 106 records) | `save_chunk_golb` |
| `SYST` | the current system, the map rotation angle | `save_chunk_syst` |
| `PLAN` | per planet: `flags`, `visited`, gases/temperatures after terraforming | `save_chunk_plan` |
| `RACE` | race classes | `save_chunk_race` |
| `OBJS` | 123 objects: `state`, `flags`, `count` | `save_chunk_objs` |
| `DIGS` | dig sites | `save_chunk_digs` |
| `COLO` + `COLO_STATE` | colonies and their "combat" records (`DAT_000b0018`) | `save_chunk_colo` |
| `FLEE` | fleets and ships (crew / `flag2` / `upgrade`, handlers) | `save_chunk_flee` |
| `QUEU` | the deferred-event queue, the redraw queue, the log | `save_chunk_queu` |
| `TIME` | the clock (`day/time/speed/frac/paused/clock_ms`), production phase, RNG, fuel | part of `GOLB` and derived state |
| `STORY` | `story_flags`, `race_flags` | part of `GOLB` |

There is no byte-for-byte compatibility with the EXE (the game stores DOS memory structures, the
prototype stores dictionaries) — a deliberate decision: the format is documented, the version
sits in the `format` field, and the stamp `0x42861537` is kept in `stamp`.

API: `slot_path(n)` → `sc3_game\SAVES\STAR00n.SAV`; `list_saves()` → `[(slot, path, header)]`;
`save(world, slot, name)`; `load(slot)`; `load_into(world, slot)`; `encode`/`apply`;
`any_save_exists()`; the CLI options `--list` and `--selftest` (a round-trip save with 11
checks).

## 3. The interface `[V]`

* `App.open_save_dialog(kind)` — the prototype's `enum_save_files`: for `save` the list holds 5
  slots (empty ones marked "empty"), for `load` only occupied ones; if there is nothing to load,
  a message is shown and the dialog is refused.
* `App.draw_save_dialog` — a frame with the title `Save Game`/`Load Game` at `(60,30)`
  (`ui_draw_titled_dialog` 0x175C0), rows in font 1, the selected row in colour `0xE`.
* `App.save_dialog_click` / `save_dialog_key` — a click on a row, `↑/↓`, `Enter`, `Esc`.
* `App.save_slot(slot)` → `save_game`: writes the file, the name is `clock_format()`.
* `App.load_slot(slot)` → `load_game` + `restore_loaded_view`: reads the slot, drops the caches
  (`colony_col`, `_plasma`, `_hostiles_seen`, the fleet selection) and returns to the system
  screen.
* Settings: the **Save** item opens the dialog; the **Load** item is active only when saves
  exist (`any_save_file_exists` → `widget1_set_flags(1,2,…)`), otherwise a message "there are no
  saved games" is shown. The `Load` icon in the menu is drawn by the same criterion.

## 4. Checks `[V]`

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\savegame.py --selftest      # 11 checks: story/race/rotation/fuel/objects/
                                              # ships/queu/planet/fleets/colonies/clock
py Tools\game_sim\savegame.py --list
py Tools\game_sim\app.py --selftest           # 60 of 60
```

The "save/load" block of `--selftest`: the Save dialog from Settings → writing into a slot →
editing the world (fuel/rotation/flag/object) → the Load dialog → every value restored → `Esc`
closes the dialog → "Load" is available while the slot exists. The slot is restored (or
deleted) after the check.

Screen reference frames unchanged (menu 0.9998 / map 0.9761 / system 0.9997 / orbit 0.8876 /
colony 0.9989 / icom 0.9996 / prebattle 0.9963 / battle 0.9971); the settings/orbit/system
smoke runs exit 0.

## 5. Open points `[U]`

1. **[U]** The save name in the game is not only `clock_format()`: service text is appended to
   the header (the decompiler shows strings copied in 2-byte steps); the exact shape of that
   line was not confirmed.
2. **[U]** `DIAG` (the diagnostic block) and the inner part of `QUEU` are not modelled in the
   prototype — its `QUEU` section holds only deferred events and logs.
3. **[U]** Loading the **game's own** saves (`sc3_game\STAR0xx.SAV`) is not supported: they are
   in the EXE format with a constant block layout. If wanted, they can be read as a starting
   save (`world.load_*` already does that for `RESTART.DAT`) — that needs `load_chunk_*` decoded
   field by field.
4. **[G]** The "Overwrite previous saved game?" overlay (`save_game_dialog`) is missing in the
   prototype: choosing an occupied slot overwrites it immediately.
