# Starting a new session

> **First time in this repository?**  Read [`../START-HERE.md`](../START-HERE.md)
> once: it says what this tree is, what it needs from outside (the game data and
> the reconstruction are not in it), and how the paths written in these documents
> map onto it.  Then come back here.

**The objective of this session: finish `sc3_portable` so that it works as the
game.**  Not "more functions ported" — the thing in `build\win32\bin\Release`
should start like the DOS game, run the adventure and the melee, and be checked
against the original instead of looked at.  The order is in §4a; the work list is
`PORTING-BACKLOG.md` (what is really missing: work, renamed, replaced by design),
with `UNPORTED.md` as the raw name diff behind it.

## 0. Where the last session left it (read this box first)

> **The retail CD does not need to be installed any more.**  The container that holds the game half is solved: every member of `STARCON3.001` is a **raw DEFLATE stream**, each 59-byte record carries its file's CRC-32, and `src/format/sc3_pvl.c` decodes the whole volume - 48 of 48 members, every CRC-32 matched, pinned by `test_pvl` in the gate.  What is left is the launcher's one-time unpack into `<exe>\game\`; [`DISC-INSTALL-NEXT.md`](DISC-INSTALL-NEXT.md) §3 says how.



> **A folder made by `Unpack` could not start a new game - found and fixed
> 2026-12-08.**  The player's "the button presses and nothing happens" is *not* the first-run
> help screen.  New Game is `load_game("RESTART.DAT")`; the port's start-up chain writes
> that file only under the PORT-ONLY `--allow-startup-save`
> (`src/game/game_startup.c:657-664`), and a volume-fresh folder has none - the DOS `main`
> generates it, it is not one of the 46 members - so on a fresh install New Game returns
> to the menu in silence.  Measured on `_work3/unpack_demo` (48 files, no `*.SAV`, no
> `RESTART.DAT`): `--play --script --menu-choice 1` reports **`0 colonies`, `the loop ran
> 0 frame(s)`**; the same folder *with* a `RESTART.DAT` reports **`26 colonies`, `the loop
> ran 61 frame(s)`, mode 4**; and a pristine folder plus `--allow-startup-save` does the
> same and writes the file (22 390 B).  The other two findings are in `KNOWN-ISSUES.md`
> **A42**: the first-run help (`src/game/game_menubar.c:506-507`) ends in an unbounded
> `while (!poll_event());`, which a headless `--play` can never leave (this is also the
> "not settled" item of `KNOWN-ISSUES.md` D), and `Unpack` writes `data_dir=` **empty**
> into `sc3_port.cfg`, which can grey `Play` out.  Both were reproduced with a timeout
> from a pristine folder; the help page's own dump is **correct** (a 441 x 194 white-on-
> black box - "2 colours, 0 pictures" is right, not broken).  **Decisions taken by the
> human, 2026-12-08:** write `RESTART.DAT` **only when it is absent** (so the oracle's
> retail file is never overwritten and the gate does not move); give `play_pump_frame` a
> hand for the help wait instead of changing the game; and write the disc's folder into
> `data_dir` after an unpack.  **All three are in.**  A pristine 48-file folder now runs
> `--play --menu-choice 1 --frames 5` straight through to `26 colonies`, `last screen mode
> 1`, and the `RESTART.DAT` it writes is the retail file byte for byte (`C1842734…`), while
> a folder that already has one is never overwritten; the scripted run's screen frames are
> unchanged.  Gate: 3416 checks / 0 failures, ctest 3/3, 0 warnings, the oracle identical
> (`KNOWN-ISSUES.md` A42, "Fix").

> **The same first-run state also hid the voice switch - fixed 2026-12-08.**  A
> conversation's portrait stood still and said nothing, because `voice_on` was set to
> `voice_available && audio_voice_requested` (`game_audio.c:1240`) - an AND with the
> port's own `--audio` switch, a leftover of the P3 stand-in "the voice is off by
> default so that the dialogue keeps its text".  The original's rule, quoted in the
> comment above the line, is `voice_on = voice_available`; it is that again.  Every
> LEGEND.INI in this tree carries `CONFIG=1 1 ...`, which turns the voice back on, so
> the AND only showed in a folder whose LEGEND.INI has no CONFIG line - i.e. one made
> by Unpack.  `KNOWN-ISSUES.md` A43 has the measurement, the fix and what to do about
> a copy that played a session before it.

**The gate is green and there is no known red spot inside it: `3417` checks /
0 failures, ctest 3/3, 0 warnings, the start-up save byte-identical to the retail
`RESTART.DAT`, the ledger at 549 files / 0 bodies.**  (The count rose from 3132
with the launcher's own tests - `test_cfg_and_launcher`, `sc3_frames` now naming
`--demo`, and a third ctest case, `sc3_launcher`; see
[`LAUNCHER.md`](LAUNCHER.md).  The "every one of the 55 tests
passes on its own" claim was verified 2026-11-27 in the evening session; neither the
session of 2026-11-27 nor this one re-ran the sweep - the player asked for no long test
loops.  The `0 warnings` figure was re-checked 2026-11-28 with a **clean** Release
rebuild: an incremental build says nothing, and a *Debug* build does raise 10 `C4013`
"`abs`: no declaration" in `game_melee_w_049..055` - harmless, every call is `int`, but
it is a one-line `#include <stdlib.h>` in ten files nobody has done yet.)

**This session (2026-11-28, the "detached controls" session) took the player's four
verdicts and closed two of them with a defect each - both of the kind the headless gate
cannot see:**

1. **The campaign crash after a won battle - the previous session's fix never fired.**
   The player's verdict on the third attempt was "still crashes", and the reason is
   plain now: the fight happens in the **tail** of `race_dialog_start`, and
   `dialog_is_running()` answered from `tree_depth` - a count of *walks* - which is **0**
   there, because the slot's `run(node)` (the walk) has already returned.  So
   `event_battle_challenge` was told "no conversation is running" and nested ICOM's
   comment inside the conversation's own tail anyway: `dialog_challenge_defer`/`_take`
   were **dead code**.  `race_dialog_start` is a wrapper around
   `race_dialog_start_body` that counts the **calls** (`dialog_call_depth`), and the
   outermost wrapper starts the queued comment once the body has returned and the
   interface stack is back where the caller left it.  Pinned in `test_story` - ICOM's
   comment speaks and **every** line of the chain is said at `dialog_is_running() == 1`
   (a nested one says its lines at 2); a temporary "start it nested" build fails it.
2. **"The cursor is pushed away" was never the orbit view - it is the system screen's
   fleet window.**  The player's clarification ("I can click a friendly fleet, but then
   the controls detach and I cannot move it from planet to planet") named the screen, and
   the defect was one wrong button: `../src/svpick2.c:144` asks for `dat_0e2819`, which
   `../src/svpick.c:59` sets on `b == 2` - the **right** click - while the left *release*
   (0x0E2818) is the drag's flag two blocks below.  The port used `sv_release_left`, so
   **every left click on a radar fleet was undone by its own mouse-up**, and the next
   click on a planet then moved the *command* fleet.  Fixed, with the missing
   `0x0E2819` term in `system_view_refresh`'s redraw condition; pinned in `test_system`
   through a real mouse (`input_frame`: press, release, right click) - press picks,
   **release keeps**, a planet's dot sends *that* fleet, a right click de-activates.

**The player's other two verdicts: the isometric view and the credits are good** ("всё в
порядке") - both are closed in `STATUS.md` as seen-and-heard, with their headless pins
unchanged (`test_melee`'s iso frame, `test_credits`' present hook).

**What is still open:** the soak (P8 - the one item that needs no player), H3.3 (a
decision for the human), the five counted stand-ins, the rare `sc3_selftest` SegFault
(1 ctest run in ~35, never repeated), and one thing only the player can still settle: **a
retest of the campaign fight** - and if it crashes again, the stack is now capturable per
executable (`build\win32\sc3_portable.map`, `/OPT:NOICF` in Release, `SC3_CRASH_TRACE=1`).

**The player's own list of what is wrong with the game is `KNOWN-ISSUES.md`** (written
2026-11-28, after the session above).  Seven reports - the quadrant turning too fast, the
campaign crash, the music being a rendered WAV rather than an emulation, a **colony** being
founded where an artifact should be dug, the game's clock, battle glitches, untested
dialogues - each with the code it lands in, a severity, a confidence, the instrument that
settles it, and a list of the places where the port may have read the original wrong or
invented the logic.  **A session that is here to fix the game starts there**, not in the
"Next" list below; the two overlap in the campaign crash and in the fleet window.

**The session before that (2026-11-27, the "make the window work" session) took the
player's own reports, one after another, and each one was a defect the headless gate
cannot see:**

1. **The battle ran into a wall, drew nothing, and froze the window** - three defects
   of the window path: the port's clock only moved when a pump fed it (so a battle
   frame's `while (get_ticks() < NEXT_FRAME());` never ended), `melee_set_present` (the
   battle's only presenter) was installed by nobody in a `--play` run, and a window run
   was *frozen* rather than ended when `--frames` ran out.  Fixed; the pump now
   presents one frame per `PLAY_FRAME_MS` and a spent budget leaves the game the way
   Quit does.
2. **Every drawn object left a trail** - the image's `dat_0c198e` ("inverted play
   area", Alt-F6) is **1**, and it makes `melee_frame_step` skip the arena's clear in
   favour of a row-repaint path the port never implemented.  The flag is off at bind;
   `test_melee` paints the arena and draws a frame to prove both halves.
3. **The top HUD panel was a black square** - the port's blit honours the clip while
   the original's does not, and `melee_render_iso_scene` left the arena's clip set.
   It now ends with `reset_clip_rect()` like the flat renderer, and
   `SC3_TEST_DUMP=<file>` writes the frame the game drew (that is how it was measured).
4. **The controls stuck and the ship flew itself in a spiral** - the window backends
   never delivered a key *release* (`input_frame` now reconciles against
   `in->key_down[]`, both backends push `scan | 0x80`), and **Esc no longer kills the
   process** (it is the game's key).
5. **The isometric view is ported** - `game_melee_iso.c`, from `../src/wip/misowip.c`,
   `../src/misocam.c`, `../src/wip/misowp2.c` and `../src/miso.c`; the image's
   `dat_0c197c` is 1, so a battle **starts** isometric, F5 switches to the flat view,
   F6 the star plane.  `Tools/game_sim/battle.py`'s constants (`ISO_DEFAULT`,
   0x2800/0x0E/0xC0/310/(0x13F,0xFC)) are what `melee_view_reset` writes.
6. **The credits had no fade and no music** - the original's palette write *is* the DAC
   write, so `commit_palette`/`fade_in_palette`/`fade_out_palette` now call an
   embedder present hook (`game_video_set_present_hook`, installed by `run_play`), and
   `music_start` resets the *sequence* volume to full (the credits fade the old tune
   to 0 and then start track 6, which used to inherit the silence).
7. **A won battle in the campaign broke the game** - ICOM's post-battle comment is
   started *from inside* the conversation that fought; the port cannot nest its walk,
   so the comment is now **queued** (`dialog_challenge_defer`) and started after that
   conversation ends, and the interface push/pop is per call (locals).  The player's
   verdict on this is the first thing the next session needs.

**Two of the port's earlier defects were found from the player's own reports and are
fixed** (2026-11-27 evening; the numbers and the traps are in `STATUS.md` and
`HYBRID-RECOVERY-PLAN.md` §16-§17):

1. **The ICOM dialogue's palette.**  `../src/dlgeng.c:23` is
   `if (dialog_picture == 0x3200000)`, and the port asked `!= 0`; ICOM's screen
   (`STAR800#1`, `dialog_picture = 0x3200001`) carries a **full 768-byte palette** whose
   0..0x2F differ from the dialogue frame's 144-byte chunk in **47 of 48** entries, so
   the frame's colours were painted over the screen - **28.30 %** of that frame's
   pixels.  The fixed frame's colour profile is the player's own reference
   (`problems_img/Icom_correct_color.png`) to a tenth of a percent, and the route is a
   switch now: `--orbit --system 61 --orbit-verb 0x29C90`.
2. **Choosing the ships for a battle led nowhere.**  `run_play` handed
   `hyper_melee_set_frame_limit`/`melee_ui_set_frame_limit` to *every* run with
   `--frames` - and every documented invocation has it - so a **window** run's
   pre-battle screen was cut short by a budget whose way out is exactly **Esc**'s: the
   launch answers "no ship", the round is given up and the HyperMelee screen comes
   back.  The budgets now belong to `--backend null` and to `--hypermelee-fight` only,
   and `test_melee_launch_round` pins a human's launch (two humans, fleets built the
   way the editor builds them, a click on slot 0, `melee_state` 1, two objects).
   **This is the one fix of the session that wants a human's eye** - see §4a for the
   window invocation and try Fight the way a player does.
3. **The battle in a window: the window path's own three defects (2026-11-27, second
   round).**  Each was invisible to every headless run and each one alone stops a
   player's fight:
   * **the port's clock only moved when a pump fed it.**  `get_ticks()` is
     `sc3_clock_ms()`, changed only by `sc3_clock_update(platform->ticks_ms())` - and
     `../src/mframe.c` paces a battle frame with `while (get_ticks() < NEXT_FRAME());`,
     a busy wait on the original's PIT, which counts by itself.  A `--play` battle
     calls neither `ui_get_event` nor anything else that pumps, so the *second* battle
     frame waited for a clock that could not move.  The `win32` and `sdl3` backends now
     register their own clock (`sc3_clock_set_source`); the headless backend and the
     tests still feed time by hand, and **the pinned headless numbers did not move**
     (26 colonies / 300 frames / 9 story messages / 0 unported, re-run);
   * **the battle was never presented.**  `melee_frame_step` shows its frame through
     `melee_set_present`, and *nothing in the tree installed it* - only
     `--melee --loop`'s `melee_set_present(NULL)` and the tests' own hook.  `run_play`
     installs `play_melee_present` (the pump itself: poll, `input_frame`, present) for
     a window run only;
   * **a window run was frozen, not ended, when `--frames` ran out or the window
     closed.**  The pump returned 0 and with it went the input, the clock and the
     picture.  It now leaves the game the way Quit does (`play_request_stop`: a
     one-frame budget for the interface, the main menu, HyperMelee and the melee
     screens, plus `interface_stop()`) while still *framing the input*, so the
     unwinding screens' waits (`mouse_wait_release`) end; and the pump presents one
     frame per `PLAY_FRAME_MS`, so `--frames` counts game frames and not
     `ui_get_event` calls.
   Observed: a window run of the HyperMelee screen with `--frames 60` now reports
   `... left by budget` and ends (it hung for ever before), and the headless numbers
   above are unchanged.  **Not observed: the flight.**  The harness route
   (`--hypermelee-fight --hypermelee-fleets` on a staged copy) still hung before its
   own trace could say where, the end-to-end window runs were then stopped at the
   user's request, and two of them had run a *stale Release exe* (see the
   `build_win32.bat` trap in `STATUS.md`) - so the player's own way into the battle is
   still the thing that wants their eyes.
4. **The battle's pictures: the arena keeps a trail (2026-11-27, third round).**  The
   player's report of the first battle they could see: "the tiles leave a long trail of
   themselves - the stars, the planet and the ships".  The image's own `dat_0c198e`
   (the "inverted play area" of Alt-F6) is **1** in `SC3.EXE`'s data, and it makes
   `melee_frame_step` *skip* the arena's clear in favour of the original's "repaint the
   changed rows" path - which the port never implemented, so nothing was cleared at all
   and every frame landed on the last one.  The reference renderer settles it plainly:
   `Tools/game_sim/battle.py` clears the frame at the top of every frame
   (`scr.clear(0)`) and draws the scene from the state, with no such mode.  The port
   switches the flag off where the battle is bound (`game_melee_init`) and Alt-F6 no
   longer toggles it.  `test_melee` pins both halves by painting the arena and drawing
   one frame through `melee_frame_step`: with the image's flag more than 90 % of the
   paint survives, with the port's less than 1 %.  **A single dumped frame cannot show a
   trail** - the headless `--melee --dump` path never draws per frame.
5. **The battle's two views, and the controls (2026-11-27, fourth round).**
   * **The isometric view is ported.**  The image's own `dat_0c197c` is **1**, so a
     battle starts *isometric* and F5 switches to the flat view (the reference
     renderer says the same: `Tools/game_sim/battle.py`, `ISO_DEFAULT = True`).  The
     port had forced the flat view; it draws both now, from sources that already
     existed and were verified: `../src/wip/misowip.c` (`melee_iso_project` 0x405B0),
     `../src/misocam.c` (`melee_camera_iso_update` 0x40FA0, matched),
     `../src/wip/misowp2.c` (`melee_render_iso_scene` 0x40810) and `../src/miso.c`
     (the star plane of F6 and `melee_view_reset`'s camera: zoom 3000, pitch 0x0E,
     eye 0x2800).  The file is `src/game/game_melee_iso.c`; the iso pictures are the
     sprite sets' **second** set (`sets2`), and `test_melee` pins that the iso frame
     differs from the flat one, has pixels on it and clears the arena.
   * **The controls no longer stick.**  The window backends never delivered a key
     *release* - they queued presses only, while the original's int 9 is an interrupt
     that delivers every key-up - so `key_state[]` kept a touched key down for the
     whole session, and the battle's device functions read exactly that
     (`player1_button_state`'s `key_down`): the ship turned and thrusted by itself,
     the player's "it flies in a spiral".  `input_frame` now reconciles `key_state[]`
     against the backend's `in->key_down[]`, and both backends push the release
     (`scan | 0x80`).  In the same pass **Esc stopped killing the process** (it is the
     game's key: the melee leaves a battle with it) and F7 does nothing in the 3D view,
     as `../src/mhotkey.c` says.
6. **A won battle in the campaign, and the credits (2026-11-27, fifth round).**
   * **A conversation inside a conversation.**  Winning a campaign fight runs
     `event_battle_challenge(race)` -> `race_dialog_start(0xB, node)` - ICOM's comment
     on the battle - **from inside** the conversation that fought.  The engine kept one
     `dialog_pushed` flag, the inner call cleared it, and the outer conversation then
     skipped its `interface_pop`: the interface stayed pushed for ever (mode 0, the
     clock paused, no screen).  `race_dialog_start` now keeps this call's push and the
     caller's flag in **locals**, so each call pops exactly its own push.
   * **The credits' fade and music.**  The original's `set_palette_range` is the DAC
     write, so the reveal (`sub_013f60`, 32 steps of one colour) and both fade helpers
     are visible step by step; the port presented the LUT only with the next frame, so
     the line jumped in.  `game_video.h` has a port-only present hook now
     (`game_video_set_present_hook`), called per step by `commit_palette` and the fade
     helpers, installed by `run_play`; and `music_start` resets the *sequence* volume to
     0x7F - the credits fade the old tune to 0 and then start track 6, which inherited
     the 0 and played silently.
   * **The HUD's black square** was a clip, not a colour: the port's blit honours the
     clip rectangle and `melee_render_iso_scene` left the arena's one set, so the
     screen-space HUD above it was cut away.  `reset_clip_rect()` at its end, like the
     flat renderer.

**Three more defects came out of running the tests one at a time** (`SC3_ONLY_TEST`),
all real and all fixed: the whole-suite `0xC0000005` in `plasma_map_free` (`test_orbit`
never bound `plasma_init_world`, so the view freed through a closed image); the **hang**
in `melee_ship_select_screen` (`mouse_get_state` left its out-parameters unwritten while
the mouse had not been framed, so a posted click carried (-29812, 0); and no test set
the melee's frame budget, so a screen with an empty queue spun for ever); and
`text_context_write` writing a temporary NUL into the port's **own `const` literals**
(`draw_text_range` does what `../src/tctxrng.c` does, and the original's strings are
writable `_DATA` bytes while `null_text`/`empty_text` were `.rdata`).  The instruments
that found them are in the tree and cost nothing when unset: `SC3_ONLY_TEST`,
`SC3_FROM_TEST`, `SC3_HEAP_VALIDATE`, `SC3_CRASH_TRACE`, `SC3_PROGRESS`,
`SC3_MELEE_TRACE`, and the linker's `/MAP` (with `/OPT:NOICF` when a resolved frame
"cannot be that function").

**The rest of what the last two sessions closed** - each measured against a reference
and pinned by a test - is in `STATUS.md`'s "What is verified" and
`HYBRID-RECOVERY-PLAN.md` §14-§17: the colony screen's palette (`race_get_kind`'s jump
table), the blit's transparent colour (`0x0DC6D5 = 0xFF`), the planets' area and the
turning planet, the galaxy map's labels, a conversation as a **pushed view**, the
dialogue's frame through a clip, the INI loader's one-byte heap overflow, the melee's
launch screen, and the battle's own timeline (`SC3_MELEE_TRACE`: positions, velocities,
2 -> 26 objects in the air, 2119 frames to a winner with seed 1234).

**What is still open - and none of it is red in the gate:**

* **the campaign crash after a won battle - the nesting is removed, the verdict is
  the player's** (2026-11-27, sixth round).  A won fight runs ICOM's comment
  (`event_battle_challenge` -> `race_dialog_start(0xB, node)`) *from inside* the
  conversation that fought; the original nests that (`../src/dlgeng.c:162-171`), the
  port's engine could not (one slot of it runs a whole inner walk - text contexts,
  picture, palette, choice buffering - with the outer walk parked in
  `dialog_handle_slot`).  The comment is **queued now** (`dialog_challenge_defer`) and
  started when that conversation has ended, and the interface push/pop is per call
  (locals, not a flag).  Two reports of the crash came before this; the next session
  must ask the player whether the third one is gone, and if not, capture the stack:
  `SC3_CRASH_TRACE=1` now works in the **game** exe (`src/game/game_crash.c`), and the
  frames resolve through the linker's `/MAP`.
* **the orbit screen's allied fleet - "the cursor is pushed away"** (reported
  2026-11-27, not reproduced): no `mouse_warp` exists in the orbit code and
  `Tools/game_sim` has no such behaviour, so the question to the player is whether the
  pointer *jumps* when hovering the allied ships' icons, whether the *click* lands on
  the wrong thing, or whether the screen re-centres after a click.
* **the isometric view has never been watched**: it is ported and pinned headlessly
  (the frame differs from the flat one, has pixels, clears the arena), but how it
  *looks* - scale, sprites from `sets2`, the camera's zoom - is a question for an eye;
  the battle now *starts* in it (`dat_0c197c` = 1, F5 to the flat view, F6 the star
  plane).
* **the credits**: the reveal and the fade-out are now presented step by step and the
  music restarts at full volume; both are pinned only as far as the hook is concerned -
  the show itself wants an eye and an ear.
* **the rare `sc3_selftest` SegFault**: one ctest run in ~35 died at 4.2 s and never
  repeated (20 bare runs, 5 ctest runs, two further gates).  It is the crash this port
  has carried since S4; `STATUS.md`'s "Next" item 1 has the instruments to catch it
  (`SC3_CRASH_TRACE` + `/MAP`, a watchdog loop, `SC3_FROM_TEST` to bisect).
* **the window's five senses**: the intro at its real speed, the clock in the corner,
  a spoken line with its head moving, and the music (§4a's invocation matches the
  user's data layout).
* **H3.3** - the voice volume against the master - is a **decision for the human**.
* **the stand-ins**: 5 counted in `game_hooks.c` (three `set_cursor_*`,
  `sub_015fd0`, `orbit_planet_mark`) plus the dialogue's four routing functions.
* **the soak** (P8): a few thousand frames of `--play` with `--trace`, watching for a
  crash and for a colony/fleet/object count that grows.

What a new session should do, in order: **1.** run the gate of §2 and read the
numbers; **2.** ask the human for the three verdicts above (the campaign battle, the
orbit screen's cursor, how the isometric view and the credits look and sound) and
about H3.3; **3.** take the soak (P8) - it is the one open item that produces new
information without a player - and the stand-ins after it.

**What the session before that (2026-11-27, the screen-bug session) closed**, all
measured against a reference and pinned by a test - the detail is in `STATUS.md`'s
"What is verified" and `HYBRID-RECOVERY-PLAN.md` §14-§16:

* **the colony screen's palette**: `race_get_kind` (0x286E0) was invented from a
  struct field instead of the image's jump table (0x28668); kind 7 for the Humans
  walked off the four-dword `0x0B03D8` onto picture id 0 (`STAR000#0`) and its
  cached 768-byte palette was written over the colony's.  The frame went from 95.3 %
  of its pixels wrong to **0.99 %**;
* **the blit's transparent colour** is the image's byte at **0x0DC6D5 = 0xFF**, not
  0 - that single byte was framing every melee tile and hull, the fleet window and
  the colony's facility icons with a filled blue rectangle (it is most of the
  colony's 0.99 %, and it took the Helios system frame from 1.35 % to 0.74 %);
* **the planets' area** clears from the first planet's left edge (`x - r`, 63 for
  Helios), so the system's sun is no longer blacked out; and **the planet under the
  fleet turns** - its 32 frames were never `sprite_init`ed, so every `load_sprite`
  failed silently and the screen fell back to the static picture;
* **the galaxy map's labels**: the panel's height came from a *width*, the four icon
  rows were nested inside the colonies one, the fuel view's tint was missing and the
  fuel and artifact pictures were swapped;
* **a conversation is a view pushed on the interface stack** (`interface_push`/`pop`,
  `../src/dlgeng.c:72`/`:174`): without them nothing re-entered the screen when a
  dialogue ended, so it kept the dialogue's palette and pieces of its picture.  That
  re-pinned the scripted run: `system 2@5` (the screen is entered twice now, the
  second time by the pop's `ENTER_VIEW`), state `84093F9D...3724A6`.

What a new session should do, in order:

1. **Check the gate of §2** - the numbers there are exact; anything else means the
   tree moved under you.
2. **The screens a player reported** (`problems_img/` with `problems.md` beside it):
   **all of them are closed and measured** (the colony's palette, the dialogue's
   frame through a clip, the blit's transparent colour, the sun's area and the
   turning planet, the galaxy's labels, a conversation as a pushed view, and the
   ICOM dialogue's palette last) - the bullet lists above are the summary,
   `STATUS.md`'s "What is verified" has the numbers and the traps,
   `HYBRID-RECOVERY-PLAN.md` §14-§16 the account.  The folder also carries the
   references the reports were judged by (`Dialog_helios3_right.png`,
   `Icom_correct_color.png`, `PreBattle_Solve.png`, `Helios1_solve.png`).
3. **One report still needs a window**: **the battle** (`--hypermelee-fight` starts
   the fight and leaves it by budget now; whether it is *played* is the window's
   question), and the intro's real speed, the clock, the voice + the moving face and
   the music - the things a headless run cannot hear (§4a's list has the invocation
   for the user's own data layout).
4. **The stand-ins that are left** (5 in `game_hooks.c`, plus the dialogue's four
   routing functions): the three `set_cursor_*` (docs-only decision), `sub_015fd0`,
   `orbit_planet_mark`.  `load_player_configs`, the volume screen, the screenshot and
   the help screens are done.  What is genuinely open as *work* is H3.3 (voice ×
   master volume - a decision for the human) and H7's leftovers.
5. Netplay stays out (by design), and so does the byte-exactness of the port
   (its contract is behaviour - `PORTING.md`).

The short version of `STATUS.md` plus the habits that keep this tree alive.  Read
this first, then `SOURCES.md` (**where the code may come from** — one page, not
negotiable, read it before the first line of code), then `STATUS.md` (state,
numbers, traps), then `ROADMAP.md` (what is next, in order, with its gate), then
`PORTING.md` (how one more function moves in).

## 1. Where things are

| path | what |
|---|---|
| `src_portable/CMakeLists.txt`, `CMakePresets.json`, `build_win32.bat`, `.gitignore` | build files only — nothing else lives at that level |
| `src_portable/portable_docs/` | these documents (`ORACLE.md` is the differential harness and the bug it found; `UNPORTED.md` is the generated name diff against `../src`; **`PORTING-BACKLOG.md` is the audit of that diff** - the bodies to port, the ones the port has under another name, and the ones the host layer replaces; **`PORTING-LEDGER.md` is the file-level register** a session works from, one row per file of `../src`); `src_portable/README.md` is only a pointer here |
| `src_portable/src`, `include`, `tests`, `tools`, `cmake`, `shots` | the port (`tools/unported.py --md` regenerates `UNPORTED.md`, `tools/audit.py --md` the backlog, `tools/ledger.py --md` the ledger; `tools/ledger_notes.tsv` is the ledger's hand half) |
| `../src`, `../src/wip` | the reconstruction this is ported from — **the only sources of a function's body** (`SOURCES.md`) |
| `../src/names.csv`, `../Tools/rebuild/disasm.py` | the symbol table (443 functions, 561 data symbols) and the disassembler: every address, table size and layout comes from these |
| `src_portable/build/scratch/` | scratch output: logs, dumped frames, traces |
| `milestones/` | snapshots of the whole tree, each with a manifest and a restore script |

## 2. The green baseline — expect exactly this

```bat
cd src_portable
build_win32.bat test
::   0 warnings, "100% tests passed out of 2", then the save oracle:
::   "save oracle: the start-up save matches the retail RESTART.DAT byte for byte"
build\win32\bin\Release\sc3_tests.exe
::   checks: 3132, failures: 0        (~3.6-3.9 s; it used to die with
::   0xC0000374 about one run in ten - closed 2026-11-27 evening, an off-by-one in the INI
::   loader's terminator, STATUS.md's "Next" item 1 and the trap it left)
::   (3118 before 2026-11-28: +5 for the queued battle comment, +9 for the system
::   screen's fleet window)
::   env switches of the runner, free when unset:
::   SC3_ONLY_TEST=<substring>[,…]  run a subset of the tests (e.g. ini,player_cfg)
::   SC3_HEAP_VALIDATE=1            HeapValidate after every test (Windows' own
::                                  validator: the CRT's guard bytes never see a
::                                  heap-header overflow)
::   SC3_CRASH_TRACE=1              print the exception, a stack backtrace and the
::                                  image's base; resolve the frames through the
::                                  linker's /MAP (that is how the flake was named)
::   SC3_PROGRESS=1                 a line per section of the melee tests (a *hang*
::                                  prints no banner - this is how the click with the
::                                  garbage position was found)
::   SC3_HEAP_CHECK=1 / SC3_HEAP_ALWAYS=1  the debug CRT's own check (Debug build)
::   SC3_FROM_TEST=<substring>      skip every test before this one, then run the
::                                  rest: a bisect of an *interaction* (SC3_ONLY_TEST
::                                  changes what runs before the interesting test)
::   the melee and the battle have their own:
::   SC3_MELEE_TRACE=<file>         the arena every N frames (SC3_MELEE_TRACE_EVERY,
::                                  default 60): each ship's class, crew, energy,
::                                  position, velocity, angle and facing, plus the
::                                  object count - a fight as a timeline
::   SC3_TEST_DUMP=<file>           (tests) write the frame the game's own loop just
::                                  drew, as a PPM: a defect that is only "wrong on
::                                  the screen" - the black square that covered the
::                                  HUD, a view drawn at the wrong scale - is invisible
::                                  to a check and obvious to an eye.  Free when unset
::   and the *game* exe now has the crash trace too (2026-11-27, sixth round):
::   SC3_CRASH_TRACE=1              a Release build's exception prints its code, the
::                                  instruction, the image's base and a backtrace;
::                                  resolve the frames through the map of **that**
::                                  executable (2026-11-28: one map per target, so the
::                                  tests no longer overwrite the game's):
::                                  build\win32\sc3_portable.map for the game,
::                                  build\win32\sc3_tests.map for the runner, and
::                                  /OPT:NOICF in Release so a frame cannot land in a
::                                  folded body.  This is how the player's own crash is
::                                  to be captured:  $env:SC3_CRASH_TRACE=1  then the
::                                  same launch, and paste the SC3_CRASH_TRACE: lines
build\win32\bin\Release\sc3_portable.exe --melee --autoplay 3000 --fleet 2 --seed 1234 ^
    --data ..\sc3_game --frames 1
::   melee: autoplay: 2119 frame(s), over, winner 1, 2 object(s)   (the same twice)
::   the trace shows the ships starting still, moving by frame 120, 2 -> 26 objects
::   in the air, side 0's crew 30 -> 19 -> 2 -> 0, and the next pair launching
::   (the number is the *fight's*, so it did not move when the views changed: a
::   battle now starts in the isometric view - the image's `dat_0c197c` is 1 - and
::   F5 switches to the flat one, F6 the star plane; see `game_melee_iso.c`)
:: and the player's own way in, which a driver can now walk:
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 0 ^
    --hypermelee-fight --data ..\sc3_game --frames 300
::   play: hypermelee: pressing Fight, then "hypermelee 12 button(s), fight 0,
::   ships 0/0, ..., left by budget" - a *fresh* install has no fleets (no
::   FLEET00n.SAV), so Fight is off until the fleet editor fills them; a human's
::   launch is what test_melee_launch_round covers, end to end
:: and on a STAGED copy the harness can fill the fleet directory first, so it reaches
:: the launch screen itself (Fight is disabled while `FLEETnnn.SAV` is missing):
::   --hypermelee-fleets  writes two one-ship fleets exactly the way the editor's Save
::                        does (`fleet_roster_add_ship` + `fleet_save_file`) - INTO THE
::                        GAME DIRECTORY, so never point it at sc3_game;
::   --hypermelee-fight   then presses Fight and clicks slot 0 of the launch screen
::                        (both players default to a keyboard, so both choose)
:: and the driver's own trace of its pump, free when unset:
::   SC3_PLAY_TRACE=<n>   n lines: pump count, presented frames, HyperMelee frames,
::                        melee screens, `melee_state` and the harness's own state -
::                        the instrument a window run needs, because the driver's
::                        report is a report and not a trace
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 --data ..\sc3_game --frames 300
::   the whole DOS start-up chain (its three messages and the prologue's six now really play: 9 "story message(s)"), then 300 frames, 26 colonies, last screen mode 1, one
::   New Game, 0 unported calls, no hang
::   (`--no-intro` skips the splash and the three start-up messages; the chain's own
::   save line says "the start-up save is skipped" unless --allow-startup-save is given)
:: WARNING: --allow-startup-save writes RESTART.DAT into --game-dir, and the retail
:: file is the oracle's reference - stage a copy first (`build\scratch\stage` needs
:: SC3.EXE, SC3STR.DAT, LEGEND.INI and STAR000.PIC), never point it at sc3_game
build\win32\bin\Release\sc3_portable.exe --backend null --audio --sfx 0xF11 --seconds 3 --wav o.wav
::   captured ~30 000 frame(s), peak ~11 961, rms ~1704, and o.wav plays
:: the music (AUDIO-SOURCES.md, "the music"): the original's sequencer and the game's
:: own MDI driver (MDI.INI) into an OPL3 emulation, in real time - nothing to generate
build\win32\bin\Release\sc3_portable.exe --backend null --audio --music 22 --seconds 20 --wav m.wav
::   "music 22 requested, 32 sequence(s) in GM.XMI, and its render plays",
::   captured 441 344 frame(s) (20016 ms), peak 973, rms 195
::   (the limit is a budget of mixed frames, not wall time: the music loops for ever)
:: the music's register log against the retail chain (SC3.EXE's AIL + the .MDI in unicorn):
build\win32\bin\Release\sc3_portable.exe --music-regs 22 port.txt --seconds 60 --game-dir <game>
py tools\music_ref.py check 22 --seconds 60 --port build\win32\bin\Release\sc3_portable.exe --port-args "--game-dir <game>"
::   "EQUAL: ... lines, ... OPL writes" (needs the repository's venv: unicorn, capstone)
:: the battle (P4 + P5): an AI-vs-AI fight to a winner, the same twice with the same seed
build\win32\bin\Release\sc3_portable.exe --melee --autoplay 3000 --fleet 2 --seed 1234 --data ..\sc3_game --frames 1
::   melee: autoplay: 2119 frame(s), over, winner 1, 2 object(s)
:: the game's own wrapper (P6): rounds, frames, the pacing, the ship-select screen
build\win32\bin\Release\sc3_portable.exe --melee --loop --fleet 2 --seed 1234 --data ..\sc3_game --frames 1
::   melee: the loop ran 9810 frame(s) of the game's own wrapper
::   (the wrapper paces itself on the platform clock, so THIS number is the
::   machine's, not an oracle: it was 2816 in an earlier session and 1455 on a
::   five-file staging.  The pinned melee number is `--autoplay`'s 2119.  The
::   oracle compares the `--trace` records - ORACLE.md)
:: any run can write the state trace the oracle compares (ORACLE.md)
build\win32\bin\Release\sc3_portable.exe --backend null --melee --loop --fleet 2 ^
    --seed 1234 --data ..\sc3_game --frames 1 --trace a.trace
py tools\oracle\compare.py a.trace b.trace     :: "the traces agree" when it is repeatable
:: the oracle's state channel: the port saves the state after the prologue
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --state-save G:\path\port-state.sav --data ..\sc3_game --frames 1
:: and the moment the DOS build itself saves (its `main` writes RESTART.DAT):
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 1 ^
    --state-save G:\path\port-startup.sav --state-save-startup --data ..\sc3_game --frames 1
:: the retail file IS that state: the DOS build writes it on every start, and it is
:: deterministic - sha256 C1842734A038874855CDFC0EF2EBC078A9DB2C1E59B1151743314C71D4089FDD
:: the intro's own acceptance, in numbers (the length of every movie it plays -
:: `test_movie` pins the same nine and fails if a clip loops or stops early)
build\win32\bin\Release\sc3_portable.exe --backend null --movie 923 --frames 400 --data ..\sc3_data
::   movie: 139 frame(s) drawn, last frame 140      (STAR923.Q, 640x200)
build\win32\bin\Release\sc3_portable.exe --backend null --movie 924 --frames 400 --data ..\sc3_data
::   movie: 119 frame(s) drawn                     (640x480 - the clip that used to crash)
build\win32\bin\Release\sc3_portable.exe --backend null --movie 925 --frames 400 --data ..\sc3_data
::   movie:  90 frame(s) drawn
:: and the six prologue clips, same shape: 905 -> 267, 901 -> 99, 903 -> 240,
:: 906 -> 60, 902 -> 150, 904 -> 124
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 4 --frames 400 --data ..\sc3_game
::   exit 0, 3 story message(s)  (this run used to die silently, 0xC0000005)
:: the menu's Load entry, played by a hand (`play_pump_menu_load`): the load dialog
:: needs a save whose *shape* is the dialog's own - the 0x50-byte name header in
:: front of the chunks, which is what an F2 save writes (`sc3_game\STAR000.SAV` is
:: such a file; a `--state-save-loop` file is NOT - it is headerless like
:: `RESTART.DAT`, and it is refused rather than played)
build\win32\bin\Release\sc3_portable.exe --backend null --play --menu-choice 2 --no-intro ^
    --data ..\sc3_data --game-dir <staging with a 000.SAV> --exe <staging>\SC3.EXE --frames 60
::   the loop ran 60 frame(s), last screen mode 1, 26 colonies: a real game loaded
::   (without the hand the entry answered "no game was loaded" and the loop ran 0
::   frames; before the loader's guards a headerless file HUNG the game silently)
:: S1 of ORACLE.md: the scripted playthrough drives the game's own loop with a hand -
:: the menu, the galaxy map's System button, planet 461 of the system screen, the
:: orbit view's Colony button, F2 (save) and F3 (load).  Stage a copy first: the
:: save dialog writes its save into --game-dir, and the load dialog needs a save to
:: find.  The staging that reproduces the table is SC3.EXE, SC3STR.DAT, LEGEND.INI,
:: STAR000.PIC, GM.XMI, RESTART.DAT, a 000.SAV **and the six *.FNT files** (a copy of
:: build\scratch\stage_s1; without the fonts the screens' texts go to stderr)
build\win32\bin\Release\sc3_portable.exe --backend null --play --script --menu-choice 1 ^
    --seed 1234 --data ..\sc3_data --game-dir build\scratch\stage_a ^
    --exe build\scratch\stage_a\SC3.EXE --frames 200 --state-save-loop G:\path\run_a.sav
::   script: galaxy 1@1, system 2@5, orbit 1@56, colony 3@60, pump frames 156
::   (re-pinned 2026-11-27; the run needs 62 loop frames and ends with
::   interface_stop, so any --frames >= 100 gives this table.  --state-save-loop
::   must be an ABSOLUTE path: save_game resolves its name through the game's save
::   directory, and a relative one is written nowhere and reported as saved.)
::   the loop-end state is 22 390 bytes,
::   sha256 84093F9D9C2F9F896B8B08D71E9B1C648CCCA9B83F890A94362F93FD563724A6,
::   and two runs on two fresh stagings reproduce it byte for byte - that pair is
::   the point of S1, not the numbers themselves.
::   (The account of what the hand does, and the two port defects this run found
::   on the way - the pump's private clock and the one-frame click - are in
::   STATUS.md, "the scripted playthrough (S1)".)
:: the same run, and the frame of one screen in it (`--dump-mode`: 1 galaxy,
:: 2 system, 3 orbit, 4 colony, 6 menu).  Without it a `--dump` is whatever the run
:: ended on - the save/load dialogs, a 79.9 % black frame that once read as "the
:: colony screen draws nothing"
build\win32\bin\Release\sc3_portable.exe --backend null --play --script --menu-choice 1 ^
    --seed 1234 --data ..\sc3_data --game-dir build\scratch\stage_a ^
    --exe build\scratch\stage_a\SC3.EXE --frames 200 --dump c.ppm --dump-mode 4
::   dump=c.ppm colours=248, black 2.9 %   (2026-11-27, second session: it was
::   241 colours / 3.6 % and 95.3 % of the pixels wrong, because the frame was
::   presented with the menu background's palette - `race_get_kind` read a struct
::   field instead of the image's jump table, kind 7 walked off `0x0B03D8` onto
::   picture id 0, and the picture cache wrote STAR000#0's 768-byte palette over
::   the colony's.  The reference docs/img/colony-screen.png is 240 / 2.8 %.)
:: the dialogue screen, through the head's own animation: three frames, because
:: the interesting one is inside a clip (`--dump-mode 7` is the same idea for the
:: interface: 7 = the dialogue's screen, which is no interface mode)
build\win32\bin\Release\sc3_portable.exe --backend null --dialog --index 1108 --race 10 ^
    --data ..\sc3_data --game-dir ..\sc3_game --exe ..\sc3_game\SC3.EXE --frames 5 --dump d.ppm
::   d.ppm.open  the screen as it opens         243 colours, 1.2 % black
::   d.ppm       the frame INSIDE the first clip 242 colours, 1.6 % black
::              (the defect: 58.6 % black for the Humans, 51.3 % pure #0000FF for
::              the Daktaklakpak - a clip's palette chunk owns 0..0xF7 and its
::              0..0x2F are black, while the screen's frame picture owns 0..0x2F)
::   d.ppm.end   the screen the walk ends on    243 colours, 1.2 % black
:: and the same driver reaches the *nested* conversation a ship's unit opens
:: (`--nested`, the ICOM/thresher path, `../src/artverb1.c:90`):
build\win32\bin\Release\sc3_portable.exe --backend null --dialog --nested --index 0x54C ^
    --race 10 --data ..\sc3_data --game-dir ..\sc3_game --exe ..\sc3_game\SC3.EXE --frames 2
:: the *real* way into a conversation, with the orbit view under it: `--orbit-verb VA`
:: runs a unit's verb as its slot menu does (`art_verb_run(va, 1)`), and 0x29C90 is
:: ICOM's "Talk to" (`race_dialog_start(11, 0xD2B)`, picture STAR800#1).  This is the
:: route the 2026-11-27 handoff asked for and it is how the ICOM palette was settled
:: (2026-11-27 evening): the screen's 0..0x2F must be STAR800#1's own, and SC3_PAL_TRACE's
:: low sum says so - 14776 = #1's 756 bytes (16968 while the port restored the
:: frame's picture over it):
build\win32\bin\Release\sc3_portable.exe --backend null --orbit --system 61 --orbit-verb 0x29C90 ^
    --data ..\sc3_data --game-dir ..\sc3_game --exe ..\sc3_game\SC3.EXE --frames 2
::   "orbit: verb 0x29c90 is "Talk to"", then 4 line(s) and 3 choice list(s)
::   (nodes 3371 -> 3459 -> 3372, "ICOM online." .. "ICOM offline.")
::   (the `--backend null` matters: the conversation's headless chooser is installed only
::   for that backend, so without it the run opens a window and waits for the player -
::   which reads as a hang in a headless shell)
::   the diagnostics that made the dialogue measurable, all behind env switches and
::   free when they are unset:
::   SC3_PAL_TRACE=<file>   one line per reply: the twelve 0xFC..0xFF entries, the
::                          sum of the low range, and interface stack/running state
::   SC3_DLINE_DIR=<dir>    one frame per reply *as the player reads it*
::                          (textNNN.ppm + textidxNNN.pgm) - the band is restored
::                          at the end of a line, so a later dump has no text in it
::   SC3_IFACE_TRACE=<file> every interface event with mode, depth and whether a
::                          conversation is up
::   SC3_PIC_TRACE=<file>   every `read_picture_header` (id, pack, record, palette
::                          range) and every cache hit that restores a palette
:: the system screen with the fleet at a planet - the planet under the fleet turns
:: (`--orbit-at` sets `orbit_planet` without leaving for the orbit view, which
:: `--pick` does), and two frame budgets must differ inside the planet's box:
build\win32\bin\Release\sc3_portable.exe --backend null --system-screen 61 --orbit-at 458 ^
    --data ..\sc3_data --game-dir ..\sc3_game --exe ..\sc3_game\SC3.EXE --frames 30 --dump s30.ppm
build\win32\bin\Release\sc3_portable.exe --backend null --system-screen 61 --orbit-at 458 ^
    --data ..\sc3_data --game-dir ..\sc3_game --exe ..\sc3_game\SC3.EXE --frames 300 --dump s300.ppm
::   384 pixels differ, every one inside planet 458's box (x 66..91, y 80..106);
::   both match problems_img/Helios1_solve.png on 99.5 % of their pixels
py tools\unported.py --md portable_docs\UNPORTED.md   :: the work list, regenerated
:: the file-level ledger: one row per file of ../src, what is left in it, and the
:: hand verdicts - the file a session works from, so no file is walked twice
py tools\ledger.py --check                            :: 0 = the ledger agrees with the tree
py tools\ledger.py --slice W1                         :: what is left in one slice
py tools\ledger.py --md portable_docs\PORTING-LEDGER.md
:: the battle, as a timeline (driver-only instrument: SC3_MELEE_TRACE=<file>,
:: SC3_MELEE_TRACE_EVERY=<frames>, default 60).  Each sample is the two ships' class,
:: crew, energy, position, velocity, angle and facing plus the arena's object count -
:: the way to see that the fight *plays*, not just ends:
build\win32\bin\Release\sc3_portable.exe --melee --autoplay 3000 --fleet 2 --seed 1234 ^
    --data ..\sc3_game --frames 1
::   melee: autoplay: 2119 frame(s), over, winner 1, 2 object(s)
::   (the same seed and fleet twice: 2119 again; the trace shows positions and
::   velocities changing, 2 -> 26 objects in the air, crew and energy falling)
:: the help screens (P7): 55 pages of the main help, page 1 dumped
build\win32\bin\Release\sc3_portable.exe --backend null --help-screen 1 --help-page 1 --data ..\sc3_game --frames 60 --dump h.ppm
::   help-screen: 1, 55 page(s); 2 page(s) played, 1 picture(s), 1 wait(s); 73 colours
```

**3132 checks, 0 failures; ctest 2/2; the start-up save is the retail
`RESTART.DAT` byte for byte (22 390 bytes, sha256 `C1842734...4089FDD`, run by
`build_win32.bat test` through `tools/oracle/save_oracle.py`); 5 counted
stand-ins** in game_hooks.c (three `set_cursor_*`, `sub_015fd0`,
`orbit_planet_mark`), plus the dialogue's four routing functions.  The scripted run of §2 is the other half: every
screen reached on a frame a second run repeats, and the state it ends with is a
file a second run reproduces byte for byte.  `--play`'s "unported call(s)" reads
**0**, because the loop now calls the body it used to count (`sub_016b10`, the
audio options into LEGEND.INI) and because the menu no longer re-presses New Game
(see the trap in `STATUS.md`).
**Function coverage of `../src` (+`wip`): 2038 of 2338 distinct names (87.2 %),
300 without a port of the same name, 69 modules with something missing** —
`portable_docs/UNPORTED.md`, regenerated by `py tools/unported.py --md`; its
per-module lists are a checklist (a renamed body shows up as missing: `init_audio`
→ `audio_start`, `sub_0598c0` → `slot07_sub8c0`).  That checklist is audited:
**`PORTING-BACKLOG.md`** splits it and finds **no body left to port**: all 635
are either *renamed* (451: in the port under another name, matched by the call
graph, the slot-address rule or the `/* sub_XXXXXX */` marker) or *replaced* by
the host layer (184), and **`PORTING-LEDGER.md`** puts the same per *file* of
`../src`, which is what a session works from (549 files, **every one with nothing
left**).  The ledger's check is `py tools/ledger.py --check`; both documents are
generated, never edited.
P2 (the sound), P3 (the movies), P4 (the melee scene) and P5 (the melee game) are
done.  **P6 (the melee wrapper) is complete**: the game's own battle loop runs
(`--melee --loop`), and so do the ship-select screen every launch and round asks
(`game_melee_fleet.c`), the menu bar (`game_melee_menubar.c`), the fleet editor
(`game_melee_fleetset.c`), HyperMelee's own screen (`game_melee_hm.c`, which the
main menu opens), the setup dialog of a player's device (`game_melee_dev.c`) and
a meeting's fight (`encounter_run_melee`, the battle view entered hidden).
**P7 is in progress**: the game-over screen (`game_gameover.c`), the credits
(`game_credits.c`), LEGEND.INI (`game_ini.c`: the parser, the reader and the
writer) and the help screens (`game_uihelp.c`: the five functions of
`uihelp*.c` and the image's 174 pages) are in; what is left is the volume screen,
`load_player_configs`, the INI's path keys into the asset layer, and the screens'
leftovers (the galaxy map's icons and fuel ring, the marquee, the planet
tooltip, the colony's efficiency panel - see `ROADMAP.md`).

## 3. The first five minutes

**The first message of a session is an analysis, not code.**  Read the numbers in
?2 and this file, run the gate, and answer in prose: what is green, what the last
session left open, which slice you would take next and why.  Only then write code.
The reason is not ceremony - the last two sessions each found that the tree in
front of them disagreed with its own notes (a stale object file made a green tree
look red, and three "blocked" bodies were not blocked at all), and a run of the
gate plus a read of the numbers is what tells the two apart before an hour goes
into a bisect.

0. Read `SOURCES.md`.  It decides which text in the tree may become port code:
   `../src` (byte identical) and `../src/wip` (`equiv.py`) — and
   `sc3analysis/` is **not** a source, not even for an address.  Addresses and
   layouts come from `src/names.csv` (no leading zeros in its `addr` column) and
   `Tools/rebuild/disasm.py`.
1. `git status --short` — what the last session left uncommitted.
2. `cd milestones; .\restore.ps1` — which snapshots exist, and when.
3. Run the gate above *before* touching anything: a red gate at the start is not
   your bug, and knowing that saves an hour of bisecting.
4. `..\milestones\backup.ps1 -Label <what-you-are-about-to-do>` if the newest
   snapshot is older than the tree.

## 4. What is done, in the order it was taken — P2 .. P7

P2 (the sound) and P3 (the movies) are **done** and their gates are green.  The
sound is four modules (`game_audio.c`, `game_audio_ail.c`, `game_audio_bank.c`,
`sc3_mixer.c` + `sc3_adpcm.c`), with `portable_docs/AUDIO-SOURCES.md` saying what
is reconstructed and what is the port's own arithmetic; `--audio --sfx N |
--voice N | --music N [--wav out.wav]` is how it is checked without ears.

P3 added three:

| file | what |
|---|---|
| `src/format/sc3_qvideo.c` | the `.Q` frame decoder: a port of `Tools/sc3_formats/q_decode.py`, which is itself a port of the game's `q_frame_decode` (0x75E60) checked byte for byte against that code in an emulator - the 11-site FSM, the packed cell counter, the pattern table |
| `src/game/game_movie.c` | the player (`../src/qmovie.c`), `show_message_by_id` and the two fades (`../src/msgshow.c`), the dialogue's clips (`../src/dlgclip.c`) |
| `portable_docs/MOVIE-SOURCES.md` | what is reconstructed, what is the port's choice (the whole file in memory, the pace, the fade, the clip switch) |

`--qmovie FILE.Q [--index N --dump out.ppm]` decodes frame by frame and prints a
hash per frame; `--movie ID` plays `STAR<NNN>.Q` (found in the data directory or
its `Q` subdirectory) with its soundtrack.  The evidence is the CD's own film
library: **519 files, 17 403 frames, 0 differences** from the reference.

**P4 (the battle scene) and P5 (the battle game) followed**, both gates green:

| file | what |
|---|---|
| `src/game/game_melee.c`, `game_melee_view.c` | the object pool and the arena's wrap-around (`mobject.c`, `vecmath.c`), the camera (`mcamera.c`), the starfield (`mship4.c`), the scene renderer (`wip/mrendwip.c`), the HUD (`wip/mhudwip.c`), the crew bars (`mentity3.c`, `wip/mentiwp3.c`) |
| `src/game/game_melee_entity.c` | the 93 sprite sets (`sprset*.c`), the entity functions (`mentity*.c`), `fixsq`/`div64` |
| `src/game/game_melee_ship.c` | `mship*.c`, `wip/mthrust.c`, `wip/mshipwip.c`, `shiphit.c`, the launch and the fleet generator (`wip/mlaunwip.c`) |
| `src/game/game_melee_ai.c` | `mshipai*.c` and `wip/mshaiwip.c` |
| `src/game/game_melee_collide.c` | `wip/mcollwip.c`, `mpixhit.c`, `wip/mpixwip.c`, `mcollide.c` |
| `src/game/game_melee_classes.c` | the 27 templates out of the image and the hand-written behaviour table |
| `src/game/game_melee_battle.c` | the round: `mupdate*.c`, `mlaunch.c`, the frame loop of `wip/meleewip.c` |
| `src/game/game_melee_w_*.c` | the weapons module: 286 functions, generated from `../src`'s 97 files by `build/scratch/genweapons.py` |

The P6 modules:

| file | what |
|---|---|
| `src/game/game_melee_loop.c` | the game's own wrapper: `mloop.c`'s `game_main_loop`, `wip/meleewip.c`'s `game_frame_update`, `mframe.c`'s `melee_frame_step`, `mhotkey.c`'s keys, `melee.c`'s `melee_end` |
| `src/game/game_melee_fleet.c` | the fleet slots (`../src/mfleet2.c`, `fslotnr.c`), taking/removing a ship (`wip/mfgrbwip.c`), drawing it (`wip/mfltwip.c`), and `wip/mshslwip.c`'s `melee_ship_select_screen` |
| `src/game/game_melee_menubar.c` | HyperMelee's menu bar: `../src/menubar.c`, `wip/menubarwip.c`, `mchoice.c`, `meleemnu.c`, `mmenubar.c` - and `../src/keybtn.c`'s keyboard device with `wip/inputwip.c`'s mouse |
| `src/game/game_melee_fleetset.c` | the fleet editor: the catalogue (`../src/fcatrows.c`, `fcathov.c`, `wip/mfscrwip.c`, `wip/mfltwip.c`, `wip/mfnavwip.c`), the roster and scores (`mfleet3.c`, `mfleet2.c`), the whole screen (`mfleet4.c`), the fleet files and their dialogs (`mfltio.c`, `mfltdlg.c`), and `wip/mfsetwip.c`'s `melee_fleet_setup_screen` |
| `src/game/game_melee_hm.c` | HyperMelee's screen: `wip/hmscrwip.c`'s `hyper_melee_screen` (the twelve buttons' choices, the fleets, Fight → `game_main_loop`), `wip/mrestwip.c`'s "Restart Game?" box, `../src/radio.c`'s `melee_clear_screen` and the image's key names; the main menu opens it |
| `src/game/game_melee_dev.c` | the setup dialog of a player's device (`wip/mdevswip.c`'s `melee_device_setup_dialogs`) and its drawing pieces: `../src/setupdrw.c`, `radio.c`, `joycal.c`, `modemnum.c`, `wip/setupwip.c`, `wip/mmodmwip.c` (the keyboard's five actions, the mouse's two radio rows, the joystick's "no stick" box and the link's modem/cable screens) |

The P7 modules so far:

| file | what |
|---|---|
| `src/game/game_gameover.c` | `../src/gameover.c` (0x601B0-0x602A0): the 22 game-over texts (0xDBC24, "Something went wrong..." as the fallback) and the screen - the menu music, the black palette, picture 1, the text context, a key and the interface stopped |
| `src/game/game_credits.c` | `../src/wip/halfswip.c`'s `sub_013ff0` and `../src/halfspr.c`'s `sub_013df0`/`sub_013f60` with 0x13FB0 `palette_set_black`: the 0x110-entry credit table (0x0AE82C), the four corner pictures at half size (0x0AE80C), the colon lines and the slow call's four voice-overs |
| `src/game/game_ini.c` | `../src/ini.c`: LEGEND.INI's parser, reader (`ini_get_fallback`, the command line first) and writer (`ini_set`/`ini_delete`/`ini_save`) over game_files; the melee's `PLAYERn=` lines go through it and the game directory's LEGEND.INI is read at start-up |
| `src/game/game_uihelp.c` | `../src/uihelp.c`, `uihelp2.c`, `uihelp3.c` (0x16B90-0x1716A, five functions, all `equiv.py`-equivalent): the eight page lists of the image (174 pages), `ui_draw_help_frame`'s box/title/text/arrow, the waits, the page loop with its Esc, and `show_help_screen` over a saved frame; `--help-screen N [--help-page P]` draws a list |

**P7 is under way**: the game over screen (`game_gameover.c`), the credits
(`game_credits.c`), LEGEND.INI (`game_ini.c`) and the help screens
(`game_uihelp.c`) are in - their modules are in the table above; what P7 still
owns is the volume screen, `load_player_configs`, the INI's path keys into the
asset layer and the screens' leftovers (see `ROADMAP.md`'s P7).  The P6 narrative:
`game_frame_update`, `melee_frame_step`, the hot keys, `melee_end`), and that
loop runs a battle end to end - `--melee --loop --fleet 2 --seed 1234` reports
2816 frames at the time (the count is the machine's - see §2 and `STATUS.md`; the
trace is what the oracle compares).  **Then the ship-select screen**
(`src/game/game_melee_fleet.c`: `wip/mshslwip.c`'s `melee_ship_select_screen`,
the 25 fleet slots of `../src/mfleet2.c`/`fslotnr.c`, taking and removing a ship
with `wip/mfgrbwip.c`): every launch and every round asks it now, exactly as
`../src/wip/mlaunwip.c` does, and the self test drives it through the event queue
(Esc, clicks, the cursor keys) and pins the image's own numbers.  **Then the menu
bar** (`src/game/game_melee_menubar.c`: `../src/menubar.c`, `wip/menubarwip.c`,
`mchoice.c`, `meleemnu.c`, `mmenubar.c`): the twelve buttons of the right column,
the tooltips by a player's category, the two submenus, the whole-bar redraw, and
the keyboard's and the mouse's device functions (`../src/keybtn.c`,
`wip/inputwip.c`) the bar installs into the one `player_input` array.  **Then the
fleet editor** (`src/game/game_melee_fleetset.c`: the seven catalogue rows, the
scrolling and the arrows' navigation, the roster and the scores, the whole screen,
the fleet files and their two dialogs - four `equiv.py`-verified drafts and five
matched `../src` files).  **Then HyperMelee's own screen**
(`src/game/game_melee_hm.c`: `wip/hmscrwip.c`'s `hyper_melee_screen`, the restart
box of `wip/mrestwip.c` and `../src/radio.c`'s `melee_clear_screen`): the twelve
buttons' choices written into `player_input`, the fleet editor from 4/9, the
battle from F (a whole fight through `game_main_loop`, tested headless), and the
'Restart Game?' box - with the main menu calling it now (its stand-in is gone).
What the next session should take: **§4a**.  P6 is complete and P7's modules are
in (the game-over screen, the credits, LEGEND.INI, the help screens), so what P7
still owns is the volume screen, `load_player_configs`, the INI's path keys into
the asset layer, and the screens' leftovers (the galaxy map's icons and fuel ring,
the marquee, the planet tooltip, the colony's efficiency panel) — that is S3/S4
of §4a.  **The first slice is S1, the start-up chain**: it is the difference
between "a prototype with the right functions" and "the game".  The
`STATUS.md` "Next" table and `ROADMAP.md` carry the same list with each source's
size and what it needs; `UNPORTED.md` is the generated function-level work list.

`game_hooks.h` is the list of what is missing, and it must stay in step with
`game_hooks.c` (5 counted stand-ins today; P2 took 8 of them, P5 took none, P6
removed the melee set-up screen `hyper_melee_screen`, P7 the game-over screen,
the credits, LEGEND.INI and the help screens, and S4 took `gui_draw_tooltip` -
it draws the clock; the battle's two other stand-ins,
`melee_message_banner` and `present_screen_cursor`, live in `game_melee_ship.c`;
`game_hooks.c` keeps the *list* of the missing).

## 4a. The plan to the finish line — take these in order, one gate each

**S1 — the start-up chain: done** (`src/game/game_startup.c`; the ledger's W1 is
0 bodies left).  The port's driver used to jump straight to the menu; it now runs
the DOS `main` (0x12D40) and every body of it is ported: `system_init`,
`init_game_paths`, `detect_performance_mode`, the splash 0x8B with its two fades,
the three `show_message_by_id` calls, `music_play_with_trigger(0x19, 0)`,
`init_game_subsystems`, `save_game`, `shutdown_game_subsystems`,
`main_menu_loop`, `restore_text_mode`.  **S2 - the byte-exact state file: done.**  The port's start-up save is now the
retail `RESTART.DAT` byte for byte: 22 390 bytes, the same sha256, all eleven
chunks identical.  Three real bugs fell out of it - the dialogue engine was
only ever bound by the *tests* (its 8 736-byte DIAG chunk saved as zeros),
`fleets_init_scenario` dropped `../src/fleet.c:44`'s `!d->collected` test (3
fleets and 3 ships too many), and the driver overwrote the image's own
`current_system` (0x3D, Helios) with its default 0.  The comparison is a gate
step now (`tools/oracle/save_oracle.py`), and `--play` reports **100**
unported calls where it used to report 201.

**What is left is not porting.**  The ledger is empty (549 files, 0 bodies), the
start-up save is the retail file, the scripted playthrough of P8 is in
(`--play --script`, below) and the last two bodies that used to be stand-ins -
`load_player_configs` (H5.2) and the Load entry's dialog (H1.4) - are in as well;
what stands between the port and "a game that runs" is the soak and five counted
stand-ins:

* **S1 — the scripted playthrough: done.**  `--play --script` drives the game's
  own loop with a player's hand (the mouse, its clicks, its keys, and the two
  dialogs' event loops): the menu presses New Game once, the galaxy map's System
  button opens the system screen, a click on planet 461 flies the fleet there
  (`fleet_arrive` -> `orbit_enter_planet`), the system screen's Orbit button and
  the orbit view's Colony button reach the colony screen, F2 saves through the
  save dialog and F3 loads through the load dialog, and the run ends with
  `interface_stop`.  **Acceptance: each screen on a frame a second run repeats**
  (`galaxy 1@1, system 2@5, orbit 1@56, colony 3@60`, re-pinned 2026-11-27) **and
  `--state-save-loop` a file the second run reproduces byte for byte** (sha256
  `84093F9D...3724A6`; `--seed` pins the generator, the pump polls the backend and
  so the run has one deterministic 40 ms clock).  It found and closed four defects
  of the real game: the panel buttons of every
  screen were unreachable (the widget1 release dropped the button's index), the
  galaxy map never created its 11 buttons at all, the headless pump typed Enter
  into the menu (which re-pressed New Game - "100 unported calls" was one per
  loop run, not the stand-ins), and the loop counted `sub_016b10` instead of
  calling it (the body already existed; it is the audio options, not a status
  bar).  The re-pin of 2026-11-27 closed two more, both in the driver and both
  traps in `STATUS.md`: the pump's private clock (it pulled the game clock
  backwards through `delay_ticks`, and the interface loop then read no input at
  all while a posted event with a future time sat in the queue) and the
  one-frame click (the hand advanced per pump, so press and release fitted
  between two reads and every edge-latching screen saw nothing).  The
  `--menu-choice`-only run of the gate is unchanged, one New Game now.
* **S4 — the "finish it" pass: done.**  The five things the game showed against
  the DOS build, each with the trap in `STATUS.md` and a test:
  1. **the intro played at ~1 fps** - `q_movie_sync_frame` waits on the PIT, and
     the port passed the *game* clock, which only moves when the interface loop
     pumps; inside the movie player's own loop every frame burned the
     1000-iteration guard.  The movie clock is `game_movie_set_clock(platform->ticks_ms,
     sleep_ms)` now (`game_movie.h`), and `dialog_clip_frame` paces the head at
     60 Hz the same way (`../src/dlgclip.c:176-191`);
  2. **the time widget was never drawn** - the image's only call to
     `widget6_draw_all` is `gui_draw_tooltip`'s (0x23680), which was an empty
     stand-in.  The body is ported (`game_widget.c`, from `wip/guiwip.c`) and
     `test_interface_events` counts its colours in the widget's own rectangle;
     the port that exposed one more bug: a tip copied out of the image is a
     *virtual address* and it was dereferenced before being resolved
     (`gui_tip_string` maps it through `world_at` first now - the crash was an
     access violation on the orbit screen);
  3. **the dialogue's voice never played** - `dialog_voice_enabled` was a
     hard-coded 0 while the image's byte `0x0DA042` is 1; the faithful voice
     branch (`../src/dlgeng.c:255-278`, the speech clips paced by the head) is
     live now (`game_dialog.c`), and `--voice` is no longer needed;
  4. **the dialogue's text band was filled** - `text_region_draw` dispatched on
     the record's `type`; `sub_079A80` reads its **flags** byte (`[record+1]`,
     fill only for 1 and 2, and `push_text_context` stores 4).  `docs/img/dialog.png`
     (44 colours and white text) is the reference, `test_dialog` pins it;
  5. **the music was silent** - option B (`music_stream_*` in `game_audio.c`,
     `AUDIO-SOURCES.md`): the driver's own render, streamed and looped, with the
     master and sequence volumes as one Q10 gain; the turn of the session that
     produced the renders is in `AUDIO-SOURCES.md` and `STATUS.md`.
  Two more bugs fell out of the same pass, and each was worth the day:
  * **the startup never loaded `LEGEND.INI`** - `system_init` tested the
    `sc3_path_join` result with `== 0`, but the join answers with the length, so
    a *good* path read as "no file" and the game always ran on the empty INI:
    **no CONFIG switch of the original was ever applied** (the voice above all,
    the text mode, the three volumes, the asset directories).  The step is
    `startup_load_ini()` now and `test_ini` drives it;
  * **`dialog_set_clips(1)` before `dialog_init`** - `dialog_init` writes
    `dialog_clip_enabled = 0` as a module default, so the faces never animated,
    not even the idle clips.  It is set after the init now, and the clip is a
    real `.Q` (`test_dialog` opens one from the table).
  `--melee --loop`'s frame count moved with those changes (see the caveat in
  §2); the *pinned* numbers are `--autoplay` 2119, the scripted run above and
  the retail save.
* **a soak** - a few thousand frames of `--play` with `--trace`, watching for a
  crash and for a colony/fleet/object count that grows.  `--trace`'s `F` records
  carry mode/day/time/rng/colonies today; the fleet and object counts are to be
  added with the soak.  One `0xC0000374` (heap corruption, at teardown, after
  the state save) was seen **once** in the S4 session and never reproduced in
  6+ scripted runs.  **It came back in the 2026-11-27 sessions, in the self test,
  and the 2026-11-27 evening session closed it**: `sc3_selftest` used to die with
  `0xC0000374` about one run in ten (and 15 runs in 200 of `test_player_cfg`
  alone), and the cause was `load_ini_and_cmdline_overrides` terminating its
  buffer at `ini_text[ini_text_size]` - one byte past the block - so that every
  test that read `LEGEND.INI` could corrupt the next heap header; the crash was
  merely *detected* in the following test.  `STATUS.md`'s "Next" item 1 has the
  account, the instruments (`SC3_ONLY_TEST`, `SC3_HEAP_VALIDATE`,
  `SC3_CRASH_TRACE` + the map file) and the counts after the fix (0 in 300 + 300 +
  100).
* **the stand-ins** (`game_hooks.c`, 5 counted; `gui_draw_tooltip` is ported
  now - it is what draws the clock): the three `set_cursor_*` of the software
  cursor (a docs-only decision - the host draws the pointer), `sub_015fd0` (the
  "wait until the player has read this" of a few artifact verbs) and
  `orbit_planet_mark` (the encounter marker).  `load_player_configs`, the volume
  screen, the screenshot and the help screens are ported now.
  A 300-frame `--play` hits none of them (its "unported call(s)" is 0); they are
  the scope list, not a running number.  Netplay stays out.
* **by eye, in a window** - the one half no headless run can check: the intro at
  its real speed, the clock in the bottom-left corner of every screen, a line
  spoken in a dialogue *with* its head moving, and the music under it (the
  renders are local, see §2).  `--play --data ..\sc3_data --game-dir ..\sc3_game
  --exe ..\sc3_game\SC3.EXE` is the invocation that matches the user's own data
  layout (the CD's pictures and `STAR001.VOC` under `sc3_data`, the install's
  `.EXE`/fonts/`GM.XMI` under `sc3_game`).

The slices' original descriptions follow.  **They are history, not a plan:** the
W-slices and S1/S2 below are done, and so is the S3/S4 tail further down (every
body it names is ported - the ledger says 0).  What a session takes from here is
the list in §4a *above*; this tail is kept because it is where the addresses and
the acceptance lines of each slice were written down first.  Port `../src/system.c` (`system_init`, `crit_handler_*`,
`sound_shutdown`, `game_quit`), `../src/mainpath.c` (`init_game_paths`,
`init_autorun_demo`, `sub_012ff0`, `sub_013000`), `../src/msgshow.c`
(`detect_performance_mode`, `sub_013ba0`) and `../src/gfx.c` (`set_graphics_mode`,
`restore_text_mode`, `fade_in_palette`), then assemble `main` as
`src/game/game_startup.c`: `system_init` → `init_game_paths` →
`detect_performance_mode` → `poll_key` → `ini_get_fallback("TWI")` → splash
picture 0x8B + `fade_in_palette` + the 2 500 ms timer → fade out + 1 000 ms →
`show_message_by_id(0x39B)`, `(0x39C)`, `(0x39D)` with their 1 000 ms waits →
`music_play_with_trigger(0x19, 0)` → `init_game_subsystems` →
`save_game("RESTART.DAT")` → `shutdown_game_subsystems` → `main_menu_loop` →
`restore_text_mode` → `exit_game(0)`.  `--play` then runs it (`--no-intro` for
the tests).  **Acceptance:** the intro actually plays before the menu, the music
is requested, and the port's startup save is byte-identical to the retail
`RESTART.DAT` — today it is 22 555 vs 22 390 bytes: DIAG differs almost wholly,
FLEE is 165 bytes too long, GOLB differs in one byte at +0x8 (STAMP's mismatch is
only the FLEE shift).

**W2 — the widget base: done** (28 bodies; `game_widget.c`, `game_uishade.c`).
The screens' `wset*`/`widget52` getters and setters, the group's own event pass
(`gui_group_handle_event`, which `gui_dispatch_event` now calls instead of the
placeholder), the interface's flat grey shading table with its two rectangle
painters, and the panel title's band are ported by name; `test_widget` pins
them.  What is left of W2 is nothing - `tctxbcl.c`'s `text_box_close` moved to
W4 with its opener (`tctxout.c`).

**W5 — the dialogue slots, first pass: 21 bodies, and the count was wrong.**
Eight bodies of `dlg11` (the first act's opening topics and six flag selectors)
are ported; the other thirteen lines of the batch turned out to be *already in*
under another name or bound by address.  That is the finding: the port binds its
slot handlers in `struct slot_callback` tables **by original address**, and one
ported body can serve several identical originals, so `tools/audit.py` now
matches a `sub_05xxxx` against those tables first.  The dialogue backlog fell
from **97 to 27** bodies and the whole backlog from **98 to 39** (`dlg11` 22,
`dlg16` 3, `dlgclip` 2, W4's three blocked ones and nine unassigned).

**W5 — slot 11's hints are a table, not callbacks: 27 more names closed.**
The 22 `dlg11` rows the previous batch left were the slot's *hint pairs*
(`unsigned short sub_05ad10(void)` returns a node), and the port already models
them as `hint_table[]` with a generated body per original — the generator's
`/* sub_05ad10 */` marker is what says so.  `audit.py` reads those markers now
(`port_marked_addresses`, case-insensitive), and the rule is *not* to register
such a body in a `slot_callback` table: no table of the image holds those
addresses, so binding them produces 22 `UNBOUND` lines and makes the dialogue
walk hit one "unported callback".  Dialogue backlog **27 → 2** (`dlgclip`), the
whole backlog **39 → 13**.  Both traps are in `STATUS.md`, with the
`Copy-Item`-keeps-the-mtime pitfall that made the tree look red twice.

**W3 — the sound's lifecycle: done** (6 bodies).  `sound_bank_close`,
`shutdown_music`, `shutdown_sound` and `shutdown_audio` are in `game_audio.c`
and `audio_shutdown` now runs the original's order (`music_stop`/`sfx_stop` first,
then the two halves, then the AIL reset); `sfx_fade` walks a playing effect's
volume; `draw_circle_tinted` is the volume screen's ring; `rng_seed_from_time`
seeds the generator from the clock.  Two traps went into `STATUS.md`: the port's
`voice_dir` *aliases* the bank's directory (freeing it is a double free), and
the teardown order matters because the AIL surface must not be reset before the
stops.  What is left of W3 is the volume *screen* itself (`ui_volume_control`,
still a stand-in) and `load_player_configs`.

**W4 — the melee's sprite rescaling (1 body, fifth batch).**
`melee_rescale_sprite_set` redraws a whole sprite set and its collision mask at
another scale.

**W4 — the last three bodies, and the backlog is empty (sixth batch).**  The
three the ledger had marked *blocked* were not blocked at all, and each one
taught something:

* `colony_draw_object_counts` — `colony_count_objects` **is** in
  `src/names.csv` (0x0B0988, `signed char[3]`); the "no row" note was written
  from memory.  The body reads it through `colony_view_init_world`, takes the
  three counters from widget2 6..8 (the port's `w2b`) and now replaces the
  `hook_ui_events` stand-in of `colony_view_handle_event`'s refresh case.
* `melee_draw_starfield` — already ported as `game_melee_draw_starfield`;
  the audit's curated table simply did not say so (it does now).
* `system_view_draw_planet_tooltip` — the two records it reads *are* in the
  port under other names: the gases are the four bytes at +0x18 (the port's
  `seed`, read as bytes) and the colony's share is `rate[0]` at +0x38.  The
  strings came out of the image with `Tools/rebuild/le.py`
  (`MOON`/`PLANET`/`COLONY %d%%`/`DIG`/`ANOMALY`/`RESOURCES: %9d`/…), and both
  callers are wired: `system_view_draw_hover` and `orbit_draw_planet_tooltip`,
  which were the last two `hook_ui_events` stand-ins of the screens.

With those, **`py tools/ledger.py --check` reports 549 files and 0 bodies left**:
every function of `../src` (+`wip`) is ported (same name or the curated rename)
or replaced by the host layer on purpose.  The 635 names `UNPORTED.md` still
lists are exactly those two groups — the file answers "same name?", not "is it
ported?".

**W4 — the text boxes and the battle's scaler (5 bodies, fourth batch).**  The
message boxes (`text_box_open`/`text_msgbox`/`text_box_close`: the box measures
its text, saves the screen under it, pushes a context and frames itself), the
line input (`text_input_line`) and `sprite_scale_blit` (the battle's
nearest-neighbour scaler with the original's two error accumulators) are in.
What is left of W4 is the battle's starfield, its sprite rescaling, the planet
tooltip and the colony's object counters.

**W4 — the save's chunks, the orbit hooks and the colony panel (6 bodies, third
batch).**  `save_register_chunk`/`load_register_chunk` (3 lines each - they
*call* the body, which is why the chunk order is the format) and
`sub_017f60`/`sub_017f90` (the save collected in memory, the netplay pair: two
passes, measure then fill) are in `game_saveload.c`; `sub_01e660`/`sub_01e670`
(the two orbit hooks' setters) and the empty `sub_01e680` in `game_orbit.c` - its
per-frame counter is gone; and `colony_draw_efficiency_panel` (`../src/coleff.c`)
draws the colony screen's four rates for real.

**W4 — the galaxy map (12 bodies, second batch).**  The map's icons
(`galaxy_map_load_icons`/`free_icons`, 29 star + 29 big out of the image's table
at `0x0B38A4`), its six filters (`load`/`save`/`apply`/`read_toggles` over
LEGEND.INI's `SECTOR` line - the two were stand-ins that ignored the file), the
fuel mode's route (`galaxy_draw_route_line`, `draw_target_marker`,
`draw_range_label`, `erase`/`restore_route_line`, `star_fuel_color`,
`draw_fuel_icons`) and `system_display_name` (a rename: it is
`galaxy_display_name`) are in.  The label's shaded panel was the last counting
stand-in on that screen and is drawn for real now - `--play`'s unported count
falls from 30 301 to 201.

**W4 — the screens' leftovers, first batch (9 bodies).**  The nine quest records
of `../src/sysmisc.c` (`0x0B4950`, `{short planet; char state}[9]`) with all
three questions the plot asks - two of them were counting stand-ins that always
said "no quest is done" - `race_strength` (`../src/racedlg.c`), `fix_to_str` and
`melee_time_string`, and the marquee's dashed frame (`../src/svdraw6.c`,
`svdraw7.c`) are ported; `test_screen_leftovers` pins them.  What is left of W4
is the galaxy map's icons and route line, the planet tooltip, the colony's
efficiency panel and the text boxes.

**S2 — the retail state file, byte for byte.**  Close those three and make the
comparison a test: `RESTART.DAT` (sha256 `C1842734…`) against
`--state-save --state-save-startup` in `tools/oracle/` + a line in
`sc3_tests.exe`'s story, so a regression is caught by the gate and not by eye.

**S3 — what the chain needs to *run*:** `video.c`, `kbd.c`, `sound.c`,
`sndail.c`, `gwfile.c`'s `load_text_db`/`text_db_close`, the `gfx.c` leftovers,
`wip/inputwip.c`/`wip/setupwip.c` (the joystick, a stand-in today), the volume
screen (`sndvol.c`, `sndfxvol.c`, `wip/uivolwip.c`), `load_player_configs`
(`plcfg*.c`), and the INI path keys (`PICDATA`/`VOCDATA`/`QDATA`/`SAVEDATA`) into
the asset layer.

**S4 — the screens' leftovers:** `gui_draw_dash_h`/`_v`, `gui_set_dash_origin`,
`colony_draw_efficiency_panel`, `galaxy_map_load_icons` (stand-in),
`galaxy_erase_route_line`/`galaxy_restore_route_line`, `galaxy_draw_range_label`,
`melee_draw_starfield`, `melee_starfield_init`/`_free`, `melee_camera_center_on_ships`,
`melee_check_collision`, `melee_sprites_overlap`, `savegame.c`'s
`save_register_chunk`/`load_register_chunk`, `savedlg2.c`, `racedlg.c`, the 12 of
`qmovie.c` and the 98 dialogue slots left (see `UNPORTED.md`).

**S5 — the widget base** (`wset3*`, `wset4*`, `widget*.c`, `upanel*`), so the
panels stop being hand-drawn approximations of the original's boxes and sliders.

**S6 — what stays out, and say so:** netplay/serial/IPX/modem (76 functions, by
design), the isometric 3D view, and the host-layer replacements (`memhnd.c`,
`filesio.c`, `files.c`, `cd.c`, `pcx*`, `pit.c`, `vidpres.c`, `mouse*`, `kbd*`),
which the port does through SDL/libc on purpose — those must be listed as
"replaced", not as "missing", in `UNPORTED.md`'s reading.

Each slice: green gate, `STATUS.md`/`README.md`/`ROADMAP.md` updated, a
`milestones/` snapshot, and — for anything that moves state — the file oracle
compared again.

## 5. Rules that have already cost days

* **One file at a time, and write it down in the ledger.**  `PORTING-LEDGER.md` is
  the file-level register (`py tools/ledger.py --slice W1`), and
  `tools/ledger_notes.tsv` is its hand half: `file<TAB>state<TAB>date<TAB>note`.
  Open the file's row before starting, and put the verdict in the same commit as
  the code.  `py tools/ledger.py --check` fails when a file marked `reviewed`
  still has bodies in the backlog - that is the mechanism that stops the next
  session from walking the same 500 lines again.  A file with `left` 0 and no
  note is measured complete: do not re-read it to "make sure".
* **Measuring the DOS build under DOSBox-X: the liveness signal is a file, not a
  process.**  Four wrong "the game exited / never reached" conclusions came from
  this in one session: (1) an `[autoexec]` ending in `exit` dies when the *game*
  dies, so a live game looks like a dead DOSBox only if you also read the marker
  file — always write `echo done>GAME-EXITED.TXT` after `SC3.EXE` and watch for
  that file, never `Popen.poll()`; (2) a staging directory that lacks the game's
  files makes it exit in ~3 s, and a staging directory that has them makes it
  live — so verify the staged `SC3.EXE` bytes and the file set before concluding
  anything about your patch; (3) a patcher with two env switches can silently
  stage the *unpatched* image (`ORACLE_NO_BLOB` returned before
  `ORACLE_CALL_TO_VA` applied) — print and assert the staged bytes
  (`call 0x12e84 -> …`) before every run; (4) an invalid opcode (`0f 0b`) placed
  on `main`'s first instruction did **not** kill the run, so "the patched
  instruction is not executed" is not a safe inference from liveness alone.
  The in-image harness idea (`tools/oracle/patch_image.py`) is therefore
  **abandoned**: the game writes its own `RESTART.DAT` on every start, which is
  the state channel (`ORACLE.md`).
* **A restored file keeps its old timestamp, and the build then skips it.**
  Undoing an experiment by copying a backup back (`Move-Item x.c.bak x.c`)
  leaves the object file newer than the source, so MSBuild does not recompile:
  the fix "does not work", and a test that just failed suddenly passes.  Touch
  the file or rebuild from clean, and suspect the build before the test.
* **Only verified code is ported.**  `../src` (the byte-exact reconstruction) and
  `../src/wip` (the drafts `Tools/rebuild/equiv.py` calls equivalent) are the only
  places a function's *body* comes from.  Addresses, layouts and numbers come from
  the image: `src/names.csv` and `Tools/rebuild/disasm.py`.  The decompilation
  under `sc3analysis/` — `decomp/sc3_decompiled.c` above all — is **not a source**,
  not even "just to look up an address": it is unverified, uncompilable, and it
  makes a ported body impossible to diff against `../src`.  The full rule, the
  worked example and the red flags are in `SOURCES.md`.  (P6b lost an hour to
  exactly this: the three addresses it "found" in the decompilation are rows of
  `src/names.csv`.)
* **Never delete with a wildcard, and never with an "everything but" filter.**
  `Remove-Item src_portable\st*` ate `STATUS.md`; `Get-ChildItem src_portable -File
  | Where-Object { $_.Name -notlike 'dz*' } | Remove-Item` took every top-level
  file.  Name files explicitly; put temporary output in `build/scratch/`.
* **`sc3_path_join` answers with the length it wrote, or -1 - never test `== 0`.**
  `system_init` did, read a good path as "no LEGEND.INI", and the game ran on the
  empty INI for the life of the port (no CONFIG switch, so no voice, no text
  mode, the default volumes).  Every path helper of the port answers `< 0` for
  "failed" (`sc3_path_join`, `game_path_join`'s callers); write `>= 0`.
* **A crash leaves the exe locked, and the next build dies with LNK1104.**  The
  lock is a `sc3_portable.exe` (or `sc3_tests.exe`) still alive from an
  interrupted run: `Get-Process sc3_portable | Stop-Process -Force` before
  rebuilding, or the log shows the *old* binary's behaviour and the new code
  "does not work".
* **Trace a run with `fprintf(stderr)` behind a `getenv` switch, and remove it
  after.**  stderr is unbuffered, so the lines survive a crash that eats all of
  stdout (both of this session's "the log is empty" crashes were read that way);
  a `memset`/`memcpy` bug is found by printing the *values*, not by re-reading
  the code.  A debug print left behind is a new bug - check `git status`/grep for
  the switch name before the snapshot.
* **The agent sandbox refuses some file operations outright.**  Renaming or
  moving a top-level directory (`sc3_assets` -> `sc3_assets_off`) is denied under
  the workspace policy, and the failure reads like a test failure.  To "hide"
  data, point `--data`/`--game-dir` at a staging directory instead of moving
  anything (that is how the music stream's silent case was proved).
* **`--melee --loop`'s frame count is the machine's, not the port's.**  The
  wrapper paces itself on the platform clock (and on what the data directory
  gives the screens), so the same command printed 2816 earlier, 2302 while a
  render job ran, 9810 on the reference tree and 1455 on a five-file staging.
  Pin `--autoplay` (2119), the scripted run's frame table and the retail save
  instead; the loop's *trace* is the oracle's comparison (`ORACLE.md`).
* **The sources are mixed CRLF and LF**, and a PowerShell `-replace` with the
  wrong line ending matches nothing and says nothing.  Use the file tools, or
  check the result is really there.
* **The docs are UTF-8 with real em dashes and arrows.**  A console that shows
  the CP1251 mis-read of an em dash is a console in the wrong code page, not a
  broken file — do not "fix" it by rewriting the text.  But a PowerShell
  `Get-Content`/`Set-Content` pair **does** mangle a UTF-8 document (it reads the
  bytes as CP1251 and writes them back as UTF-8), so edit these files with the
  file tools, and undo damage with a script rather than by
  retyping.  (Both happened in this project: it ate `portable_docs/README.md`
  once, restored from `milestones/`.)  Two accidents stack, and the second one is
  the one that is hard to read: one turns each em dash into three characters (its
  UTF-8 bytes E2 80 94, each rendered as its own CP1251 letter), a second turns
  each of those into two more, and the paragraph then reads as Cyrillic
  gibberish.  `SESSION-START.md`, `STATUS.md` and `ROADMAP.md` carried the
  double-encoded form until 2026-11-27.
  `build\scratch\fixmojibake2.py` is the repair: it builds the table from the
  characters themselves (one and two accidents, longest pattern first) instead of
  a hand-typed list, so `--check` says `clean` on a repaired document and a real
  em dash in a fresh line is left alone.  Measure the result with Python, never
  with `Select-String`/`Get-Content`: PowerShell reads a BOM-less UTF-8 file as
  CP1251 and shows you the very mojibake you just removed.
* **The agent sandbox blocks pipes, not compilers**: `cmd /c '... | Select-String'`
  deadlocks.  Redirect to a file and read the file.
* **Use the Visual Studio generator, not Ninja**: with a localised Visual Studio
  MSVC's `/showIncludes` does not match Ninja's expectation, and Ninja silently
  stops rebuilding when a header changes.  `build_win32.bat` already does this.
* **One snapshot per finished phase** (`milestones\backup.ps1 -Label p2-sound`).
  The gate in `ROADMAP.md` asks for it, and the deletion incidents are why.

## 6. When a phase is done

1. The gate: `build_win32.bat test` 0 warnings / ctest 2/2, `--selftest` 0
   failures, nothing hangs headless, and `py tools/ledger.py --check` green (the
   ledger and the tree agree).
2. `STATUS.md`: the new numbers, a "verified" row for the subsystem, and any trap
   found the hard way.  `README.md`: the module table and the tree listing.
   `ROADMAP.md`: the phase marked done and the baseline table refreshed.
   `py tools/audit.py --md` + `py tools/ledger.py --md`: the backlog and the
   ledger regenerated, and the verdicts of every file the phase touched written
   into `tools/ledger_notes.tsv`.
3. A `milestones/` snapshot with the phase's name.
4. `../rec/README.md`, `../rec/STATUS.md` and `../rec/PORTING.md` are an **older
   copy** of these documents (they say 1736 checks / 48 stand-ins).  They are what
   saved the day when the originals were deleted, so keep them as the fallback,
   but `milestones/` is the authoritative backup now.
