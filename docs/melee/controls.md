# Battle Controls: Movement and Two Weapons for Both Players

This document records the fix for a defect reported by a player — "during the battle I cannot control
my ship; I need access to movement and to firing both weapons for the first and the second player".
The cause was not the battle mechanics (those worked), it was **input**: the GUI pushed
`event.char` into `Battle.key()`, so a Cyrillic keyboard layout turned the physical `W` into `ц` and
the ship never saw `w`; the arrow keys were not mapped at all; `Enter` reset the battle; the second
weapon lived only on `E`; player 2 was always the AI, and the keyboard focus could stay on the log
panel. The fix is a single normalisation table `battle.KEY_ALIASES`, separate key sets for both
players (`P1_*`/`P2_*`, `Battle._player2_controls`, `Battle.p2_human` on `F2`), `R` for a restart,
on-screen hints (`show_hints`/`_draw_hints`), the `BATTLE_KEYS` keysym table in the GUI and an explicit
canvas focus. Evidence markers: `[V]` — verified, `[G]` — a prototype convention.

## The six reasons the ship did not respond (V)

1. **A Cyrillic keyboard layout.** The GUI passed a character from `event.char` into `Battle.key()`.
   With the Russian layout enabled the physical key `W` produces the symbol **`ц`**, so `self.keys`
   filled up with `ц` while `_player_controls` looked for `w` — the ship did not react.
2. **The arrow keys were not mapped at all**: `event.char` is empty for `Up/Down/Left/Right`, and the
   GUI's battle branch skipped them — the "natural" arrow-key control did not work.
3. **`Enter` reset the battle** (`Battle.key("\r")` → `__init__()`), so pressing Enter looked like
   "the ship disappeared / the battle restarted".
4. **The second weapon** (the special weapon `+0x33`) was reachable only through `E` — also a Latin
   key, and it was not labelled anywhere on screen.
5. **Player 2 was always the AI** — there was no switch to "human".
6. **The keyboard focus** could remain on the log panel (a tkinter `Text`), and key presses went there.

## The new key layout (G, covered by the selftest)

| action | player 1 (left side) | player 2 (after `F2`) |
|---|---|---|
| thrust forward | `W` or `↑` | `I` |
| thrust back | `S` or `↓` | `K` |
| turn left | `A` or `←` | `J` |
| turn right | `D` or `→` | `L` |
| **weapon 1** (primary, `+0x37`) | `Space` | `O` |
| **weapon 2** (special, `+0x33`) | `E`, `Enter` or `Shift` | `U` |
| pause | `P` | — |
| isometric / flat view | `F5` (or `V`) | — |
| restart | `R` | — |
| player 2: human ↔ AI | `F2` | — |
| quit | `Esc` | — |

The Cyrillic layout now behaves identically: the keys that the same physical keys produce under the
Russian layout — `ц/ы/ф/в/у` = `w/s/a/d/e`, `ш/л/о/д/щ/г` = `i/k/j/l/o/u` — are normalised by the
table `battle.KEY_ALIASES`, so the layout no longer affects anything.

**The second weapon of a class without a special effect** (Chmmr — "tractor", Pkunk — "song") does not
create a projectile: for those classes `+0x33` is an effect rather than a shot (see
`docs/melee/weapons.md`).

## Changes in the code

**`Tools\game_sim\battle.py`:**

* `KEY_ALIASES` — one "layout → token" table: Cyrillic → Latin, arrows
  (`\x00up/down/left/right`) → `w/s/a/d`, `Enter`/`Shift` (`\x00special`/`\x00shift`) → `e`;
* the key sets `P1_FORWARD/BACK/LEFT/RIGHT/FIRE/SPECIAL` and `P2_*`;
* `Battle.key()`: `R` — restart (`Enter` **no longer** resets the battle), `F2` — the player-2 mode,
  `P` — pause, `F5`/`V` — the view; `Battle.key_up()` releases a key through the same table;
* `Battle._player_controls()` reads the `P1_*` sets, `Battle._player2_controls()` the `P2_*` sets;
* `Battle.update()` — with `p2_human` (or `p1_ai=False`) the second ship is driven by a player:
  `_frame(c0, ai2, c1)`, where `_frame` gained a third parameter;
* `Battle.p2_human` and `Battle.show_hints` (default `False`); `_draw_hints()` draws two hint lines at
  the bottom of the screen plus a "P2: human/AI · PAUSED" line.

**`Tools\game_sim\app.py`:**

* the `gui()` function gained the table `BATTLE_KEYS`: `keysym → token` for `Up/Down/Left/Right`,
  `space`, `Return`/`KP_Enter`, `Shift_L/Shift_R`, `F2`, `F5` — arrows, space, Enter and Shift now work
  regardless of the layout;
* `on_key_release` uses the same table (otherwise a key "stuck");
* `App.start_battle_ui()` enables `show_hints` for an interactive run and writes a control hint into the
  log;
* `App.key()` handles the return codes in battle (`reset`, `pause`, `p2`, `view`) and logs messages;
* on entering a battle the GUI gives the focus to the play field (`canvas.focus_set()`) and to the
  window (`root.focus_force()`), so keys no longer go to the log panel.

## Checks

`py Tools\game_sim\app.py --selftest` — **79 of 79** (it was 78), with the new "controls" block:

| check | result |
|---|---|
| P1 thrust: `w`, `↑`, `ц` | all three produce the same motion (the ship moved, speed > 0) |
| P1 turn: `a`, `←`, `ф` | the angle changes in all three cases |
| P1 weapon 1 (`Space`) | 1 shot of side 0 |
| P1 weapon 2 (`E`, `Enter`, `Shift`) | 4 shots each (the Colony special weapon: 2 projectiles per frame) |
| P2 `F2` | `p2_human` toggles on and off |
| P2 movement `I`/`J` | ship 1 moves and turns |
| P2 weapon 1 (`O`) and 2 (`U`) | projectiles of side 1 appear |
| `Enter` does not reset, `R` restarts | `frames` unchanged / `frames == 0` |
| hints on screen | 624 px of difference in the bottom strip of the frame |

The battle reference frame did not change: `Battle_two_ships.png` — **0.9971** (ΔRGB 0.26, palette
255/256); the hints are drawn only when `show_hints` is on, and the reference frame is computed through
`BT.render()`.

## Remaining work

* The **Hyper Melee** menu still describes "Human/Keyboard/Joystick/Mouse" as the decorative buttons of
  the original (see `docs/subsystems/screens.md`) — the real choice of player 2 lives inside the battle
  (`F2`); the buttons could be wired to `battle.p2_human` if desired.
* Holding the special-weapon key (in the game the key is paid for while held, see
  `docs/melee/shields.md`) is not modelled in the prototype: one press = one impulse.
* `F6`/`F7`/`F8` (grid and zoom smoothing, see `docs/melee/scene.md`) are not exposed on the keyboard.

## Commands

```powershell
$env:PYTHONUTF8='1'
py Tools\game_sim\app.py --screen battle     # playable battle: W/A/S/D, Space, E/Enter, F2
py Tools\game_sim\app.py --selftest          # 79 of 79 ("controls" block)
```
