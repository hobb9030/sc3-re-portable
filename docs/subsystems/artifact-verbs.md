# Artifact verbs: the object menu, the inventory of 70 verbs and how they execute

This document covers the artifact verb system of the Orbit interface: `orbit_object_menu` 0x1CA90, which reads four
function pointers per object record (`+0x12`/`+0x16`/`0x1A`/`+0x1E`), calls each of them in **mode 0** to obtain the
menu label (a NULL return hides the item, a leading `!` marks it disabled) and in **mode 1** to execute it; the
inventory we recovered (61 objects, 111 non-empty (object, slot) pairs, 70 distinct functions classified into 28
examine-text, 6 text+state, 19 dialog, 4 assemble, 3 ultron-fix and 6 other); the state semantics (`0xFFFF` — the
object is the player's, `0xFFFE` — spent/used, a planet id — stored in that colony); the text channel the verbs write
into (the rect (3,180)-(597,231), font 1, colour 0xF, four lines, `- MORE -`); and the primitives they build on
(`object_consume`, `obj_mark_used`, `obj_assign_to_planet`, the event queue 0x122D0/0x12360/0x12960/0x12CD0,
`assemble_sentience_collector`, `repair_ultron`). Markers: `[V]` — verified in the decompiler/data, `[G]` —
hypothesis, `[U]` — not established.

Sources: `SC3_analysis\decomp\sc3_decompiled.c` (line references below are to that file), the `obj2_full.bin` dumps,
`names_world.csv`, and the start save `sc3_game\RESTART.DAT`. Related reading: `docs/subsystems/screens.md` (the
`orbit_object_menu` verb menu on the orbit screen), `docs/subsystems/orbit-and-panels.md` (the transfer panels, the
colony economy and the panel frames), `docs/data-formats/save-files.md` (the OBJS block of the save),
`docs/reverse-engineering/function-map.md`.

---

## 1. How a verb works in the original `[V]`

Clicking an item cell in the orbit panel (cells 3…0x10) opens `orbit_object_menu` 0x1CA90 (decompiler, line 11063):

1. `DAT_000b49bf = (&DAT_000e1490)[(slot − 3)·2]` — the **id of the object under the cursor** is stored in a global
   (the byte `0xB49BF`, immediately before the object table); the common verbs read it (`artifact_examine_effects`
   and others);
2. **4 pointers** are taken from the object record `object_get(id)` — the fields `+0x12`, `+0x16`, `+0x1A`, `+0x1E`;
   each is called with `mode = 0`:
   - it returned **NULL** → the item is **not shown** (a shorter menu). In practice none of the 70 verbs returns
     NULL in mode 0 — all 111 slots have a label, and "disabled" is expressed only by the `'!'` prefix;
   - the string starts with `'!'` → the item is **inactive** (colour 7) and the text is shown without the `'!'`;
   - otherwise — an active item (colour 0xF, 0xE under the cursor);
3. on a click the same function is called with `mode = 1` — execution; the items are ordered **by slot**.

Two consequences for the prototype:

- **the label is dynamic**: the verb itself produces it from the world state. **28 of the 70** functions have a
  state-dependent label (for instance `artifact_revive` → `Revive` / `!Revive`, `artifact_power_toggle` →
  `Turn on` / `Turn off`, `ultron_repair` → `Fix` / `!Fix`);
- our `VERB_LABELS` table (70 entries in `verbs.py`) is a **snapshot of one branch**; at run time it has to be
  replaced by a call to the handler in mode 0, keeping the table only as a fallback for unimplemented verbs. We
  checked `[V]`: all 70 of our labels match one of the EXE branches — **0 discrepancies** — so the table is correct
  as "one of the branches" but not as "the current label".

## 2. Inventory `[V]`

| what | how many |
|---|---|
| object records in the table `0xB49C0` | 123 |
| objects with at least one verb | **61** |
| non-empty (object, slot) pairs | **111** |
| distinct function pointers | **70** |
| of those already implemented (ICOM) | 2 (`obj_verb_icom_examine` 0x29C60, `obj_verb_icom_talk` 0x29C90) |
| text strings printed by verbs | 37 (average 95 chars, longest 307) |
| dialog nodes called by verbs | 22 (see §6) |
| functions with a conditional label | 28 |

Classes (by what `mode 1` does):

| class | functions | what they do |
|---|---|---|
| examine-text | 28 | a single `text_printf(<string>)` (2 of them pick the string by a story flag) |
| examine-text + state | 6 | text plus flags/counters (Plasma Regroover, Brass Ratchet, Sun Device…) |
| examine-text + dialog | 4 | text and `race_dialog_start` (Launch, Transport to CUD) |
| examine-dialog | 19 | only `race_dialog_start(race, node)` |
| assemble | 4 | `assemble_sentience_collector` (4 parts → Sentience Energy Collector) |
| ultron-fix | 3 | `repair_ultron` (Ivory Sheath + Marble Flange + Plate Crystal → Ultron) |
| other | 6 | modal window, `FUN_0002ac00` (matrix merge), event queue |

## 3. Full table of the 70 verbs

"Objects" are ids from the object table; "text" is the beginning of the printed string.

| address | function | label (mode 0) | objects | text | effect (mode 1) |
|---|---|---|---|---|---|
| 0x29C60 | `obj_verb_icom_examine` | Examine | 0x37 | "ICOM is operating normally." | — |
| 0x29C90 | `obj_verb_icom_talk` | Talk to | 0x37 | — | dialog 0x0B→0xD2B |
| 0x29D20 | `obj_verb_ebon_hinge_examine` | Examine | 0x64 | "How this object could be called an Ebon Hinge…" | — |
| 0x29D50 | `obj_verb_ebon_hinge_assemble` | Assemble / !Assemble | 0x64 | — | `assemble_sentience_collector` |
| 0x29DB0 | `obj_verb_thresher_examine` | Examine | 0x5B | — | nested dialog 0x0A→0x54C |
| 0x29DE0 | `obj_verb_thresher_assemble` | Assemble / !Assemble | 0x5B | — | `assemble_sentience_collector` |
| 0x29E40 | `obj_verb_collator_examine` | Examine | 0x5C | "It's the Sentience Collator…" | — |
| 0x29E70 | `FUN_00029e70` | Assemble / !Assemble | 0x5C | — | `assemble_sentience_collector` |
| 0x29ED0 | `FUN_00029ed0` | Examine | 0x5D | "It's the incredible Sentience Notation Device…" | — |
| 0x29F00 | `FUN_00029f00` | Assemble / !Assemble | 0x5D | — | `assemble_sentience_collector` |
| 0x29F60 | `FUN_00029f60` | Examine | 0x58 | "It's the wonderful Plasma Regroover…" | — |
| 0x29F90 | `FUN_00029f90` | Activate / !Activate | 0x58 | "The Plasma Regroover frees the Deep Child…" | object flag 0x80, `colony_set_race`, `colony_reset_priority`, `fleet_set_side` |
| 0x2A110 | `obj_verb_sheath_examine` | Examine | 0x60 | "It's the glistening white Ivory Sheath…" | — |
| 0x2A140 | `obj_verb_ultron_fix` | Fix Ultron with / !Fix Ultron with / !Use | 0x60 | — | `repair_ultron` |
| 0x2A1A0 | `obj_verb_flange_examine` | Examine | 0x61 | "The marbled surface of this strange object…" | — |
| 0x2A1D0 | `FUN_0002a1d0` | Fix Ultron with / !Fix Ultron with / !Use | 0x61 | — | `repair_ultron` |
| 0x2A230 | `obj_verb_crystal_examine` | Examine | 0x62 | "The interesting dish-shaped Plate Crystal…" | — |
| 0x2A260 | `FUN_0002a260` | Fix Ultron with / !Fix Ultron with / !Use | 0x62 | — | `repair_ultron` |
| 0x2A2C0 | `FUN_0002a2c0` | Examine | 0x63 | "You gaze with pride at the beautiful Red Spiral Rail…" | — |
| 0x2A2F0 | `FUN_0002a2f0` | Examine | 0x5F | "It's the empty Xchagger Ship Hives." | — |
| 0x2A320 | `FUN_0002a320` | Examine | 0x38 | "It's the elusive Variance Key to the C.U.D. …" | — |
| 0x2A350 | `FUN_0002a350` | Use / !Use | 0x38 | — | dialog 0x0A→0x532/0x52C (by flag) |
| 0x2A3C0 | `FUN_0002a3c0` | Examine | 0x39 | — | dialog 0x0A→0x53A |
| 0x2A3F0 | `artifact_revive` | Revive / !Revive | 0x39 | — | dialog 0x0A→0x53B + `FUN_000297d0` (the crew/capacity of ship type 0x14) |
| 0x2A480 | `FUN_0002a480` | Examine | 0x3B | "Thank goodness you've got the Daktaklakpak Translation Filter…" | — |
| 0x2A4B0 | `FUN_0002a4b0` | Examine | 0x3C | "These Mmrnmhrm parts are severely damaged." | — |
| 0x2A4E0 | `FUN_0002a4e0` | Examine | 0x3D | "This data pack contains the unfathomable…" | — |
| 0x2A510 | `FUN_0002a510` | Research using ship's computer | 0x3D | — | modal window `FUN_000601e0` (a long text) |
| 0x2A530 | `FUN_0002a530` | Examine | 0x3E | the text depends on the flag `DAT_000b48ad` | — |
| 0x2A570 | `FUN_0002a570` | Activate / !Activate | 0x3E | "You activate the data pack. It quietly hums." | `race_set_flag(0x04, 0x20)` |
| 0x2A5E0 | `FUN_0002a5e0` | Deactivate / !Deactivate | 0x3E | "You deactivate the data pack…" | clears the story flag `DAT_000b48B4` |
| 0x2A620 | `FUN_0002a620` | Examine | 0x59 | — | dialog 0x0A→0x51A |
| 0x2A650 | `FUN_0002a650` | Fix Ultron with / !Fix Ultron with | 0x59 | "Your tech team uses the Brass Ratchet…" | object flag 0x80, spends `Y` |
| 0x2A6C0 | `FUN_0002a6c0` | Examine | 0x40 | "As far as you're able to tell, these Mmrnmhrm…" | — |
| 0x2A6F0 | `FUN_0002a6f0` | Examine | 0x41, 0x42 | "It's a conc rock." | — |
| 0x2A770 | `FUN_0002a770` | Examine | 0x45 | — | dialog 0x0A→0x4E2 |
| 0x2A7A0 | `FUN_0002a7a0` | Collect anti-matter with / !… | 0x45 | — | `artifact_skim_rainbow_world` |
| 0x2A820 | `FUN_0002a820` | Examine | 0x44 | — | dialog 0x0A→0x4E1 |
| 0x2A850 | `FUN_0002a850` | Use / !Use | 0x44 | — | `artifact_skim_rainbow_world` |
| 0x2A8D0 | `FUN_0002a8d0` | Examine | 0x49 | — | dialog 0x0A→a node chosen by flag |
| 0x2A910 | `FUN_0002a910` | Examine | 0x4B | "Gazing at the mysterious Sun Device…" | — |
| 0x2A940 | `artifact_activate_mmrnmhrm_device` | Activate / !Activate | 0x4B | "Your tech team places the repaired Mmrnmhrm…" | spends `@ I K W`, `colony_set_rate_all_race`, dialog 0x01→0xB6, wait for input |
| 0x2AA60 | `FUN_0002aa60` | Examine | 0x4D | — | dialog 0x0A→0x4CE |
| 0x2AAD0 | `ultron_repair` | Fix / !Fix | 0x4D | "Your tech team uses the Brass Ratchet…" | spends `Y` `a` `b` and the `` ` `` item, flag 0x40 |
| 0x2ABD0 | `FUN_0002abd0` | Examine | 0x4E | "The odd-looking Vux Encrustation Matrix…" | — |
| 0x2AC30 | `FUN_0002ac30` | Combine with Vyro-Ingo Matrix / !Use | 0x4E | — | `FUN_0002ac00` (matrix merge) |
| 0x2AC70 | `FUN_0002ac70` | Examine | 0x4F | "The Vyro-Ingo Encrustation Matrix contains…" | — |
| 0x2ACA0 | `FUN_0002aca0` | Combine with Vux Matrix / !Use | 0x4F | — | `FUN_0002ac00` |
| 0x2ACE0 | `FUN_0002ace0` | Examine | 0x50 | "It's the fused encrustation matrix…" | — |
| 0x2AD10 | `FUN_0002ad10` | Examine | 0x51 | — | dialog 0x0A→0x4DF |
| 0x2AD40 | `FUN_0002ad40` | Use / !Use | 0x51 | — | planet flag, `fleet_get_or_create` + `fleet_add_ship(0x1C)`, `colony_reset_priority`, spends `Q R V _` |
| 0x2AE20 | `FUN_0002ae20` | Examine | 0x52 | "These are the comatose bodies the Harika…" | — |
| 0x2AE50 | `FUN_0002ae50` | Examine | 0x53 | — | dialog 0x0A→0x4E3 |
| 0x2AE80 | `artifact_jettison` | Jettison / !Jettison | 0x53 | — | spends `S`, `queue_schedule_event(0x12960)`, `encounter_start_dialog` |
| 0x2AF20 | `FUN_0002af20` | Examine | 0x54 | — | dialog 0x0A→0x4AB |
| 0x2AF50 | `artifact_power_toggle` | Turn on / Turn off | 0x54 | — | object flag `T` 0x40 (a toggle), dialog 0x0A→0x4B0 |
| 0x2B030 | `FUN_0002b030` | Examine | 0x55 | "It's an Overlord-seeking Larvacide Missile…" | — |
| 0x2B060 | `artifact_launch_larvacide` | Launch / !Launch | 0x55 | "Your tech team launches the missile…" | spends `U`, dialog 0x0D→0x5F8, wait for input |
| 0x2B0C0 | `FUN_0002b0c0` | Examine | 0x56 | "You gaze with pride at the serum…" | — |
| 0x2B0F0 | `artifact_use_serum` | Use / !Use | 0x56 | — | planet flag, `colony_reset_priority`, `queue_schedule_event(0x12360)`, dialog 0x0A→0x4DE |
| 0x2B190 | `FUN_0002b190` | Examine | 0x5A | — | dialog 0x0A→a node chosen by flag |
| 0x2B1E0 | `FUN_0002b1e0` | Examine | 0x65 | "It's an Ortog, sir." | — |
| 0x2B210 | `artifact_transport_ortog` | Transport to CUD / !… | 0x65 | "Your tech team sends the docile Ortog…" | spends `e`, dialog 0x10→a node |
| 0x2B290 | `FUN_0002b290` | Examine | 0x57 | — | dialog 0x0A→a node chosen by flag |
| 0x2B2E0 | `FUN_0002b2e0` | Examine | 0x4C | — | dialog 0x0A→0x4FE |
| 0x2B310 | `artifact_transport_to_surface` | Transport to surface / !Transport | 0x4C | — | spends `L`, `queue_schedule_event(0x122D0)` |
| 0x2B360 | `FUN_0002b360` | Examine | 0x5E | "The sentience collection device…" | — |
| 0x2B390 | `artifact_discharge_sentience` | Discharge sentience / !Discharge | 0x5E | "You discharge the collected sentience…" | `queue_cancel_event(0x12CD0)` |
| 0x2B3E0 | `artifact_examine_effects` | Examine | 0x66…0x7A (21) | "This artifact's utility remains a mystery." / "This artifact has not yet been fully researched." / "This Precursor arfifact enables the production of %s ships with a %s." (sic) | — |
| 0x2B4C0 | `artifact_research_at_colony` | Research / !Research | 0x66…0x7A (21) | "You transport the artifact to the colony for extensive research." | `object_assign_to_planet(planet, object)` — the artifact goes to the colony |

## 4. Object state: what "present" means `[V]`

The first word of an object record (`+0`, u16, in the OBJS block of the save from `0x3018`, 8 bytes per object):

| value | meaning | who sets it |
|---|---|---|
| `0xFFFF` | **the object is the player's** (in the inventory) → visible in the panel, verbs available | `object_consume` 0x29AC0 (take: `*obj=0xFFFF` + flag 4 + `ui_post_event(0x4000)`) |
| `0xFFFE` | **spent/used** — unavailable | `object_mark_used` 0x29B00 |
| a planet id | **stored in that colony** (the artifact was handed in for research) | `object_assign_to_planet` 0x29B30 (`object_mark_used` + `colony_store_object` + `(&object_table)[id·0x11] = planet`) |

Proof: `orbit_view_build_lists` 0x1B8D0 puts an object into the cell list on the condition
`*object_get(id) == 0xFFFF` (and `cat == 1`/`2`), so it is **0xFFFF that means "in the inventory"**.

That is why the names in `names_world.csv` are misleading: `object_is_absent` 0x29AA0 actually tests
`state == 0xFFFF`, i.e. "**the object is the player's**" (it is called 68 times — for instance
`obj_verb_ebon_hinge_assemble` requires all 4 parts to be the player's). The prototype already implements this
correctly (`world.present_objects` = `state == 0xFFFF` in `world.py`), and the CSV comment needs fixing the next
time the notes are touched.

**Consequence for acceptance:** in the start save only **ICOM 0x37** of the verb objects is "in hand" (the other 60
objects are `0xFFFE` — their part of the story has not been reached yet), plus the resources `0x36/0x47/0x48` and 24
crew objects. So the verb tests have to **hand out the items themselves** (`objects[id]["state"] = 0xFFFF`), exactly
as the game does when an item is received `[G]`.

## 5. Where a verb's text goes `[V]`

`text_printf` 0x69D60 is a **printf onto a text context**: `text_get(id)` → `%`-specifier parsing → character-by-
character output through `text_context_write` 0x69870 (word wrap, tabs, `text_context_newline` 0x69520 with
scrolling and `- MORE -` when the text does not fit).

The active context is set by the screen: `orbit_view_build_widgets` 0x1B490 does
`push_text_context(3, 0xB4, 0x255, 0xE7)` — the **region (3,180)-(597,231)** of the orbit screen — and
`set_text_context(idx, font 1, color 0xF, bg 0)`. So a verb's text is printed as a **strip above the planet
surface**, font 1 (line height **12** px), colour **0xF**.

The capacity of the strip: 52 px → **4 lines**, width 594 px → about 98 characters per line. The 37 verb texts have an
average of 95 and a maximum of 307 characters, so most of them fit, while the longest ones (and the texts from
`FUN_000601E0`) need wrapping/scrolling.

Long texts go through the **modal window** `FUN_000601e0` 0x601E0: palette darkening, `clear_screen`, picture 1,
`push_text_context(0x50,0x78,0x230,0x140)` = (80,120)-(560,320), the text, **waiting for an event** (`poll_event`
until a click), then `pop_text_context`. It is called by the verb `Research using ship's computer` (0x3D, the
Precursor Data Pack).

`FUN_00015fd0` 0x15FD0 (called by Assemble/Launch/Activate) — "wait for input": it changes the cursor and spins
`ui_get_event(5)` until a click (or a timeout), returning the event code.

The prototype at that point sent a verb's text to `App.message` (a single line at (8,8), colour 0x1E) — an `[G]`
stub: no (3,180)-(597,231) strip, no wrapping.

## 6. The dialogs the verbs call `[V]`

| race | nodes | verbs |
|---|---|---|
| `'\n'` = 0x0A (own race: "the tech team reports") | 0x4AB, 0x4B0, 0x4CE, 0x4DE, 0x4DF, 0x4E0, 0x4E1, 0x4E2, 0x4E3, 0x4FE, 0x51A, 0x532/0x52C, 0x53A, 0x53B, 0x550, 0x54C (nested) | 19 "Examine" verbs + Assemble + Use/Turn on |
| `'\v'` = 0x0B (ICOM) | 0xD2B (already done), 0xDAC (in the serum event queue) | Talk to, Use serum |
| `'\x01'` = 0x01 | 0xB6 | Sun Device (Activate) |
| `'\r'` = 0x0D | 0x5F8 | Larvacide (Launch) |
| `'\x10'` = 0x10 | a node chosen by flag | Ortog (Transport to CUD) |

The infrastructure already existed in the prototype: `DL.DialogSession(world, race, planet)` plus `App.start_dialog`
and `App.start_icom` (race 0x0B → 0xD2B). What was needed is a common entry point
`App.start_verb_dialog(race, node)` with a return to the orbit screen.

## 7. Verb primitives and what the prototype has

| original | what it does | in the prototype |
|---|---|---|
| `object_test_flag` 0x292F0 / `object_set_flag` 0x292D0 | u16 flags at `+8` (0x20 "researched", 0x40, 0x80, 0x4 "new") | the `flags` field exists; no helpers — add `World.obj_flag/obj_set_flag` |
| `object_is_absent` 0x29AA0 | `state == 0xFFFF` ("the player's") | `world.present_objects` / a `state` check |
| `object_consume` 0x29AC0 | "take": `state = 0xFFFF` + flag 4 + event 0x4000 | only inside `economy.py` (artifact collection) — needs a public API |
| `object_mark_used` 0x29B00 | "spend": `state = 0xFFFE` | absent |
| `object_assign_to_planet` 0x29B30 | into a colony: `colony_can_host_object` + sound 0xF21 + `colony_store_object` + `state = planet` | absent |
| `planet_set_flag` / `race_set_flag` | planet/race flags (u16) | the `flags` fields of planets/races exist |
| `colony_set_race` / `colony_set_rate_all_race` / `colony_reset_priority` | editing the colony record | `colony.py` can write the fields |
| `fleet_get_or_create` / `fleet_add_ship` / `fleet_set_side` | fleets | `world.fleet_add_ship`, `world.fleets` exist |
| `queue_schedule_event(cb, delay)` 0x10030 / `queue_cancel_event(cb)` 0x100D0 | a queue of 32 deferred events (ticks 1/5/8/10) | `world.events` is a log, there is no scheduler — add `world.schedule(cb, delay)` to `advance` |
| `play_sfx(0xF21, 1)` | action sound | `world.sounds` (a queue) exists |
| `text_printf` | text into the orbit context | `App.message` (a stub) |
| `race_dialog_start` / `dialog_run_nested` | dialog | `DL.DialogSession` exists |
| `FUN_000601e0` | modal text window with a wait for input | absent |
| `assemble_sentience_collector` 0x29CC0 | text + spend `d [ \ ]` + take `^` + dialog 0x0A→0x550 | absent |
| `repair_ultron` 0x2A0B0 | text + spend `` ` a b `` + flag `M` 0x40 + dialog 0x0A→0x4CE | absent |
| `artifact_skim_rainbow_world` 0x2A720 | `obj[0x53][+0xA] += 10` (up to 0x5A), planet flag 0x1000, text with `%d%%` | absent |
| `FUN_000297d0` | ship crew/capacity by type and race (Revive) | absent (there is a similar crew computation in `transfer.py`) |
| `FUN_0002AC00` | matrix merge (Vux + Vyro-Ingo → Combined) | absent |
| story globals `DAT_000b4850/52/83/84/86/99/9A/AD/B4/C8/D0/E1/49BF` and others | progress latches (which dialogs/texts to show) | `[G]`: keep a `world.story = {}` and use it by name |

## 8. The event queue that the verbs feed `[V]`

| callback | scheduled by | what it does |
|---|---|---|
| 0x122D0 | `artifact_transport_to_surface` | dialog 0x0A→0x4FF, takes `0x3D`, colony rates to race 0x13, flag `DAT_000b4900` |
| 0x12360 | `artifact_use_serum` | dialog 0x0B (ICOM)→0xDAC |
| 0x12960 | `artifact_jettison` | creates a **hostile fleet** of 12 ships of type 0x11 and schedules its own events 0x12AF0/0x12B10 |
| 0x12CD0 | `artifact_discharge_sentience` (cancel) | `interface_push`, message 0x394/0x393, credits `FUN_00013ff0` or `game_over_show(7)` |

## 9. Implementation plan and effort

The work was split by class, in this order (it is the order that also gives the biggest visible gain):

| sprint | functions | code work |
|---|---|---|
| 1 | 34 | object API + text channel + table of 37 texts + a test block |
| 2 | 23 | entry into a dialog from a verb + 22 nodes |
| 3 | 7 | 3 shared functions (`assemble`, `repair_ultron`, matrix merge) |
| 4 | 6 | event scheduler, modal window, fleet/colony effects |

Sprint 1 closes **all "Examine" items — 61 of the 111 menu slots (55 %)** (34 of the 70 functions), after which no
menu in the game is "empty" any more; the actions (43 slots) and assembly/repair (7) come after it.

## 10. What has been implemented

**Sprint 1 — infrastructure and text verbs.**

| file | what was added |
|---|---|
| `world.py` | the object state API of §4: `obj_held` (`object_is_absent` 0x29AA0), `obj_where`, `obj_flag`/`obj_set_flag` (0x292F0/0x292D0), `race_flag`/`race_set_flag` (0x28500/0x28540; bit 0 — "race met" `[G]`), `planet_flag`/`planet_set_flag`, `story`/`story_set` (the `DAT_000b48xx` globals) |
| `verbs.py` | `VERB_TEXTS` — 26 texts transcribed verbatim from the decompiler; `ARTIFACT_EFFECTS` — the table `0xB5A18` (object → race → fleet bonus) and the three texts of `artifact_examine_effects`; a `Verb` class (`label` = mode 0, `run` = mode 1) and `VERB_FUNCS` — **29 handlers** (26 text ones + ICOM `Examine`/`Talk to` + `0x2A530` with a story-flag text + `0x2B3E0` with the artifact effect). `items_of(obj, app)` takes the label from the verb; for unimplemented verbs it uses the static `VERB_LABELS` label and marks the item **inactive** `[G]` |
| `app.py` | `TEXT_BOX (3,180)-(597,231)`, `TEXT_ROWS 4`, `MORE_MARK`; `App.text_wrap` (word wrap over 594 px), `say` (a verb's text into the context), `text_view`/`text_next_page` (`- MORE -`), `_draw_text_context` (font 1, colour 0xF, 12 px step; called from `draw_orbit` after the surface); `run_verb` dispatches by verb function address; a click inside the strip turns pages `[G]` |

Acceptance: `--selftest` **47 → 48**, a new "verb text" block — the menu of `0x38` (`Examine` active, `Use`
inactive), the "Variance Key" text in the context with the object unchanged, 962 px of text in colour 0xF inside the
strip, the three branches of the artifact effect ("not researched" / "mystery" / "Chmmr ships with a faster turning
rate"), word wrap and `- MORE -`, a stub verb writing to the log. Reference frames without regression; `intro_sim`
24/24; `plasma` 5/5; GUI smoke of the panels — exit 0. The ICOM special case in `run_verb` was removed (it now goes
through `VERB_FUNCS`), and the orbit-panel test now checks `App.text_lines`.

**Sprint 2 — dialog verbs.**

| file | what was added |
|---|---|
| `dialog.py` | `DialogSession.text()` — the text of the current node (for checks and the log) |
| `app.py` | `App.start_verb_dialog(race, node)` — a dialog started from a verb: a `DialogSession` with an explicit race, the slot's music, `screen = 'dialog'`, and a return to the orbit screen through `end_dialog` |
| `verbs.py` | `STORY_FLAGS` (`DAT_000b48AD` → `daktaklakpak_code`, `DAT_000b4899` → `b4899` `[U]`), the `VERB_DIALOGS` table (10 "Examine" verbs with a fixed node) and three handlers whose node depends on a flag: `0x2A8D0` (0x4B8/0x4BA by `DAT_000b4899`), `0x2B190` (0x542/0x543 by object flag `Z` 0x40), `0x2B290` (0x4BB/0x4BD by object flag `W` 0x40). In total `VERB_FUNCS` — **42 handlers** (29 + 13 dialog ones) |

The nodes (race `'\n'` = 0x0A, "the tech team reports"): 0x4AB Chmmr Bifurcator, 0x4B8/0x4BA Sleeping Chenjesu,
0x4BB/0x4BD Mother Ark, 0x4CE Ultron, 0x4DF Xchagger Absorber, 0x4E1 Anti-Matter Scoop, 0x4E2 Exploration Vessel,
0x4E3 Containment Grid, 0x4FE Tech Team, 0x51A Brass Ratchet, 0x53A Cryogenic Ploxis, 0x542/0x543 Signal Deflector,
0x54C Sentience Thresher (`dialog_run_nested`).

Acceptance: `--selftest` **48 → 49**, a "verb dialog" block — the Bifurcator opens node 0x4AB of race 0x0A and
returns to the orbit screen; the Deflector goes 0x542 → 0x543 after flag `Z` 0x40 ("Modified Signal Deflector"); the
Chenjesu goes 0x4B8 → 0x4BA after `DAT_000b4899` ("Those Syreen know their stuff…"); no verb text leaks into the
orbit context while a dialog is open; ICOM still opens its own screen (`icom.py`) rather than a race 0x0A dialog.
References, `intro_sim`/`plasma` and the GUI smoke — no regression.

**Sprint 3 — assembly and repair.**

| file | what was added |
|---|---|
| `world.py` | `obj_take` (`object_consume` 0x29AC0: `state = 0xFFFF` + flag 4 + event 0x4000) and `obj_mark_used` (`object_mark_used` 0x29B00: `state = 0xFFFE`) |
| `verbs.py` | 11 handlers: `assemble_sentience_collector` 0x29CC0 (4 verbs — 0x29D50/0x29DE0/0x29E70/0x29F00), `repair_ultron` 0x2A0B0 (3 — 0x2A140/0x2A1D0/0x2A260), Brass Ratchet 0x2A650, `ultron_repair` 0x2AAD0, the matrix merge `FUN_0002AC00` 0x2AC00 (0x2AC30/0x2ACA0); the texts and label conditions verbatim from the EXE. `VERB_FUNCS` — **53 handlers** |

The logic `[V]`:

- **Assemble** — the label is "Assemble" only when all 4 parts are in hand (`d` 0x64 Ebon Hinge, `[` 0x5B Thresher,
  `\` 0x5C Collator, `]` 0x5D Notation); the effect: the 4 parts → `0xFFFE`, a text, `^` (0x5E Sentient Energy
  Collector) → into the inventory, dialog 0x0A→0x550. `FUN_00015fd0(0)` (waiting for a click) is not needed in the
  prototype `[G]`.
- **Fix Ultron with** (the 3 part verbs) — "!Use" when the Ultron (`M` 0x4D) is not the player's; "Fix Ultron with"
  when all 3 parts are in hand (`` ` `` 0x60 Ivory Sheath, `a` 0x61 Marble Flange, `b` 0x62 Plate Crystal); the
  effect: the parts → `0xFFFE`, a text, the Ultron receives flag **0x40**, dialog 0x0A→0x4CE.
- **Brass Ratchet** 0x2A650 — active only once the Ultron already has flag 0x40; it spends **itself** (`Y` 0x59 →
  `0xFFFE`), prints a text, and the Ultron receives flag **0x80**.
- **Fix** on the Ultron itself 0x2AAD0 — two branches: the 3 parts (flag 0x40), or the Brass Ratchet with flag 0x40
  (flag 0x80); otherwise "!Fix".
- **Combine with … Matrix** (0x2AC30/0x2ACA0) — needs the other matrix in hand **and** the story flag
  `DAT_000b48E1`; the effect: `O` (0x4F) and `N` (0x4E) → `0xFFFE`, `P` (0x50 Combined) → into the inventory, dialog
  0x0A→0x517.

Acceptance: `--selftest` **49 → 50**, a "verb assembly" block — `Assemble` switches on and off with the presence of a
part, assembling yields `0x5E` with flag 4 and node 0x550; `Fix Ultron with` → flag 0x40 and node 0x4CE; the Brass
Ratchet spends itself and sets 0x80; "Fix" on the Ultron works in both branches; the matrix merge yields 0x50 and
node 0x517. References, `intro_sim` 24/24, `plasma` 5/5 and the GUI smoke — no regression.

**Sprint 4 — all 70 verbs execute.**

| file | what was added |
|---|---|
| `world.py` | `colony_can_host_object` 0x2DC40 (own side + a free slot), `obj_assign_to_planet` 0x29B30 (sound 0xF21 + `mark_used` + `+0x1E` = id + `state` = planet id) `colony_set_race`/`colony_reset_priority`/`colony_set_rate_all_race`, the event queue `schedule`/`unschedule`/`tick_scheduled` (`queue_schedule_event` 0x10030 / `queue_cancel_event` 0x100D0, a 100 ms tick `[G]`), `races_met`/`race_met_enough` 0x28F80 |
| `app.py` | the modal text window `show_text_window` (`FUN_000601E0` 0x601E0: frame (80,120)-(560,320), font 1, waits for a click `[G]`) plus drawing it over the frame and closing it on a click; `advance` now runs the event queue and calls `verbs.run_scheduled` |
| `verbs.py` | 17 more verbs: Research 0x2B4C0, Revive 0x2A3F0, Use Variance Key 0x2A350, Activate/Deactivate of the data pack 0x2A570/0x2A5E0, Turn on/off 0x2AF50, Launch 0x2B060, Serum 0x2B0F0, Transport to surface 0x2B310 and to CUD 0x2B210, Discharge 0x2B390, Jettison 0x2AE80, Plasma Regroover 0x29F90, Sun Device 0x2A940, Xchagger Absorber 0x2AD40, "Research using ship's computer" 0x2A510, Rainbow-world 0x2A7A0/0x2A850, Ultron Examine 0x2AA60; plus the deferred callbacks `SCHEDULED` (0x122D0, 0x12360, 0x12960, 0x12CD0). **`VERB_FUNCS` — 70 of 70** |

Fixed along the way (things done incorrectly in sprints 1–2):

- `0x2A5E0` (Deactivate) is not "just a text": its label "Deactivate"/"!Deactivate" depends on the story flag
  `DAT_000b48B4`, and running it **clears** that flag;
- `0x2AA60` (Ultron Examine) is not "always a dialog": with flag 0x40 and without 0x80 it opens dialog 0x4CE, with
  0x80 it prints "It's the repaired Ultron. Everything looks A-OK.", otherwise "It's the damaged Ultron.".

Key facts of the sprint `[V]`:

- **Research** — `colony_can_host_object` plus the absence of flag 0x20; the effect: a text + `object_assign_to_planet`
  (`state` = the planet id, the colony receives `+0x1E`, sound 0xF21 3873);
- **Revive** — requires a ship of type 0x14; the effect: `DAT_000b490A = 1`, dialog 0x53B, and the ship's crew is
  written with `FUN_000297d0(0x14, race)` (see the correction in §13 item 3);
- **Use Variance Key** — planet 0xAA and the Ortog (`e` 0x65); node 0x52C, and 0x532 once the flag `DAT_000b4886`
  is set; it sets `DAT_000b4884`;
- **Transport to CUD** — the same flag 0x4884 + 0xAA + the Ortog; spends `e`, sets `DAT_000b4886`; the node of race
  0x10 has not been recovered `[U]`;
- **Turn on/off** — object flag `T` (0x54) 0x40; nodes 0x4AD/0x4AE, and 0x4B0 when a Chmmr colony is in the system;
- **Launch** — only on planet 0x86; spends `U` (0x55), prints a text, dialog 0x0D→0x5F8;
- **Serum** — planet flag 0x800 → "Use"; the effect: dialog 0x4DE, the flag is cleared, race class 8 per
  `FUN_00011FB0` (planets 0x1A2/0x389 with flag 8), event 0x12360 (ICOM dialog 0x0B→0xDAC);
- **Absorber** — object `_` (0x5F) plus planet flag 0x800; the effect: dialog 0x4E0, `DAT_000b48D0 = 1`, the flag is
  cleared, `fleet_add_ship(0x1C)`, and under `FUN_00011FB0` — race class 8 = 0 and `Q V R _` are spent;
- **Rainbow world** (`artifact_skim_rainbow_world` 0x2A720) — `obj[0x53][+0xA] += 10` up to 0x5A, planet flag 0x1000,
  a text with `%d%%`; the conditions are planet flag 0x200 and `S D E` (0x53/0x44/0x45) in hand;
- **Jettison** — counter `S` > 99 and planet 0x3F5; spends `S` and schedules event 0x12960 (the hostile fleet —
  `[U]`);
- **Plasma Regroover** — flag `X` (0x58) 0x40 without 0x80 and a Mycon ship (type 0x0F) in the system; the effect: a
  text, ships of type 7 with side 0 `[G]`, the colony's race becomes 7, flag 0x80;
- **Sun Device** — objects `I` (0x49) and `@` (0x40) in hand, planet 0x1FD, flag `DAT_000b4899`; the effect:
  `I @ K W` are spent, a text, race-1 rates set to 100, race-1 colonies get population 200, dialog race 0x01→0xB6;
- **Discharge** — planet 0x403 and `race_met_enough` (> 12 races met); a text plus cancelling event 0x12CD0 and its
  scene (credits/game over) `[U]`;
- **Transport to surface** — planet 0x5C and flag `DAT_000b48C8`; spends `L` (0x4C) and schedules event 0x122D0
  (dialog 0x4FF, takes `0x3D`, rates to race 0x13, flag `DAT_000b4900`).

Acceptance: `--selftest` **50 → 51**, a "verb actions" block with **20 checks** (Research into a colony, Revive, Use
Key with its two nodes, Activate/Deactivate of the pack, the toggle, Launch, Serum with the fired event 0x12360,
Transport with event 0x122D0, Skim, Jettison with event 0x12960, Sun Device, Absorber, Plasma Regroover, the three
Ultron states, the modal window and its closing). References, `intro_sim` 24/24, `plasma` 5/5 and the GUI smoke — no
regression; the "verb text" block now checks coverage of **70 of 70**.

## 11. Acceptance criteria for the whole subsystem

Feed the items in: `0x37` (ICOM), `0x38` (Variance Key), `0x58` (Plasma Regroover), `0x66` (Precursor Artifact),
`0x64/0x5B/0x5C/0x5D` (the collector parts), `0x4D` + the 3 parts (Ultron) — all through `state = 0xFFFF`. Then:

1. the menu labels and activity match mode 0 (for `0x66`: "Examine" + "!Research" without flag 0x20, "Research" with
   it; for `0x4D`: "Fix" only after the Brass Ratchet);
2. after "Examine" the orbit context holds lines (wrapped at ≤ 98 characters, ≤ 4 lines, colour 0xF) and the object
   state is unchanged;
3. state effects: `Research` on `0x66` → `state == planet` (the artifact went to the colony and is no longer in the
   panel); `Assemble` → the 4 parts `0xFFFE`, `0x5E` = `0xFFFF`, dialog 0x550 opened; `Activate` on `0x58` → flag
   0x80 on the object `X`, the colony race becomes 7;
4. no regression: the reference frames and all earlier test blocks unchanged; the verb menu frame unchanged.

## 12. Where the text channel and the primitives ended up

`App.TEXT_BOX = (3,180)-(597,231)` with `TEXT_ROWS 4`, `MORE_MARK = '- MORE -'`, word wrap at 594 px, font 1, colour
0xF, 12 px line step, drawn from `draw_orbit` after the planet surface; a click inside the strip turns the page and
`text_next_page` re-renders. `App.message` (one line at (8,8), colour 0x1E) is kept only for service messages `[G]`.
The modal window is `App.show_text_window` — frame (80,120)-(560,320), font 1, closed by a click `[G]`. `App.say`
puts a verb's text into the orbit context; `App.text_lines` is what the tests read.

## 13. Open `[U]` / `[G]`

1. `[U]` **Story globals** (`DAT_000b4850/52/83/84/86/99/9A/AD/B4/C8/D0/E1`, `DAT_000b4900`, `DAT_000b490a`,
   `DAT_000b48e1`): which events set them — needed for the exact label conditions of about 10 verbs; for now `[G]` a
   "world story" dictionary.
2. `[U]` **`Cryogenic Ploxis` (`0x39`) in the start save**: `state = 0x03F0` (outside the 0xFFFF/0xFFFE/planet-id
   range). Either a special story state or a misread of the OBJS block — check against the live game.
3. `[V]` **`artifact_revive` + `FUN_000297d0` — closed.** There is no "tier": `pcVar1[1] = FUN_000297d0(0x14,
   pcVar1[3])` writes the ship's **crew** (`+1` — the crew, see the four-containers model in
   `docs/subsystems/orbit-and-panels.md`; the second argument is the upgrade), and `FUN_000297d0` 0x297D0 is a switch
   by class returning the **capacity** (class 0x14 → `FUN_000531f0`: `upgrade ? 8 : 4`), i.e. our
   `world.ship_crew`. Checked against the start save: for all 256 ships byte `+5` = `ship_crew(type, upgrade)`,
   0 discrepancies. The fix in `verbs.py::_revive`: `level = crew = ship_crew(0x14, upgrade)`.
4. `[U]` **`encounter_start_dialog` in Jettison** and the event chain 0x12960 → 0x12AF0/0x12B10: it interferes with
   the battle (12 ships of type 0x11) — that is already a story scene, so a stub that logs is acceptable.
5. `[G]` **`- MORE -`/scrolling** of the text context and the modal window with music and palette darkening are
   implemented in a simplified way (4 lines + scrolling, a "next" click).
6. `[U]` **`FUN_00015fd0`**: the exact semantics of the wait (which event code counts as "a click").
7. `[G]` The **sound** `play_sfx(0xF21)` when an artifact is sent to a colony — the prototype can queue it in
   `world.sounds` under the same id.
