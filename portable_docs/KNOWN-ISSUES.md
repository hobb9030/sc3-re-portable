# Known issues, and where the port may have got the original wrong

**This file is a register, not a fix.**  It lists what a player has actually seen
wrong, what the code does at that spot today, and — where it can be told — which
line is likely responsible and how to *settle* it (measure it against the DOS
build, pin it with a check).  Nothing here has been repaired on purpose: the list
is the work for whoever picks the port up next.

Every row carries two tags:

* **severity** — `A` the game breaks (a crash, an action that does the wrong
  thing), `B` visibly/audibly wrong but survivable, `C` unknown, a suspicion.
* **confidence** — `measured` (a number or a diff exists), `code-read` (the
  defect is visible by comparing the port with `../src`, no runtime run yet),
  `reported` (the player's word only).

| # | what the player sees | severity | confidence |
|---|---|---|---|
| A1 | the Kessarri quadrant turns far too fast | B | **fixed 2026-12-05, see A21** (the interface loop was not paced) |
| A2 | the game crashes after a won campaign battle | **A** | **fixed 2026-12-04** (reproduced and verified headless under AddressSanitizer; needs a player's retest) |
| A3 | music is a WAV player, not an emulation | B | **fixed 2026-12-05**: the original's sequencer (translated) plays the game's own MDI driver (run) into an OPL3 emulation in real time; the register stream is **measured equal** to the retail chain's on all 32 tracks (A3.4); the *sound* still needs a player's ear |
| A4 | at an artifact a **colony** is founded instead of a dig site | **A** | **fixed 2026-12-04** (the flag test follows `../src/orbdlg3.c`; needs a player's retest) |
| A5 | the game's own time may run wrong | B | **fixed 2026-12-05**: the clock's "hhh:mm" read 32 bits where the original reads 16 (code-read against `../src/widget64.c`; needs a player's retest) |
| A6 | battle glitches: tile placement, drift/"gravity", collisions | B | reported; **two causes fixed 2026-12-05** (the sprites' hot spot, A22; the ship state word, A20) - needs a player's retest |
| A7 | possible dialogue defects (the player has not played it through) | C | reported |
| A8 | a save written by the port crashes when it is loaded | **A** | **fixed 2026-12-05** (reproduced headless under AddressSanitizer: save, new run, load, crash at the next day; verified fixed the same way) |
| A9 | the spoken lines stutter, as if the voice cannot keep up | B | **fixed 2026-12-05** (code-read: the device was fed only from `poll`, and the talking heads' frames ran a third slower than the original's; needs a player's retest) |
| A10 | an artifact dig site's progress always reads 0% | B | **fixed 2026-12-05** (measured headless: the label read 0% at 40% progress; now 10%..100%; needs a player's retest) |
| A11 | a dug-up artifact does not appear in the cargo row (not always) | B | **fixed 2026-12-05** (measured headless: before, it never appeared; needs a player's retest) |
| A12 | "Research" (sending an artifact to a laboratory) does not refresh the screen | B | **fixed 2026-12-05** (the same cause as A11; measured headless) |
| A13 | some story events repeat in a cycle | B | **one port bug fixed 2026-12-05** (three save fields were private copies, so a load restarted a one-time chain); the other repeats are the original's (code-read, each against `../src`) |
| A14 | an allied fleet cannot be selected, so it cannot be merged | **A** | **fixed 2026-12-05** (reproduced headless on a save; verified fixed the same way) |
| A15 | the races' animations loop for ever in a conversation until skipped | B | **fixed 2026-12-05** (measured: all 490 dialogue clips looped; now all end by themselves) |
| A16 | the tunes overlap each other - a cacophony | B | **fixed 2026-12-05** (measured headless: up to 3 sequences at once; now always 1) |
| A17 | the OPL3 emulation sounds less authentic | B | **partly fixed 2026-12-05**: mostly A16, plus a too steep resampling filter; the rest (22 050 Hz mono output) is a design choice; needs a player's ear |
| A18 | the game crashes when a researched artifact's description is read | **A** | **fixed 2026-12-05** (reproduced headless: SIGSEGV; verified fixed) |
| A19 | ICOM calls about Janus-8, but its window is empty | B | **fixed 2026-12-05** (reproduced with `--dialog --race 11 --index 3348`; verified) |
| A20 | no victory ditty after a won fight | B | **fixed 2026-12-05** (code-read against `../src/mship.h:132`, pinned by `test_melee`) |
| A21 | the Kessarri quadrant still turns far too fast (= A1) | B | **fixed 2026-12-05** (measured under emulation: 414 -> 47 degrees/s; native was ~4960) |
| A22 | a ship's engine trail does not come out of its stern | B | **fixed 2026-12-05** (the hulls were drawn off their hot spot; before/after frames) |
| A23 | a left click does not always skip a movie or a dialogue line | B | **fixed 2026-12-06** (the audio wait polled the window into a throwaway input; quick taps between two frames were lost; pinned by tests; needs a player's retest) |
| A24 | the star labels go black in the quadrant's fuel ("range") view | B | **fixed 2026-12-06** (the grey table was never built; before/after frames, compared with the DOS game under emulation) |
| A25 | the computer's Heralds cloak blinks on and off | B | **fixed 2026-12-06** (the battle read the ships' keys on every other frame only; measured headless: 143 -> 0 uncloaks without firing) |
| A26 | the Chmmr ZapSats (and all animated battle sets) do not animate | B | **fixed 2026-12-06** (the frame wrapped at +4 `frames` instead of +5 `count`; pinned by `test_melee`; before/after frames) |
| A27 | the computer's weapons by difficulty (Standard never uses the special) | B | **the original's design** (Standard's special reload never runs out, `../src/mshipai3.c:132`); the half-rate key read (A25) had let it leak - fixed |
| A28 | no take-off sound when a ship is chosen before a battle | B | **fixed 2026-12-06** (the original's load time let the sound play before `sfx_stop`; the port now waits for it; pinned by a test; needs a player's ear) |
| A29 | a fleet ship is selected after every arrival in a system | **A** | **fixed 2026-12-06** (the held button was taken as a click; reproduced headless; pinned by `test_system`) |
| A30 | the battle's stars move the wrong way at close range | B | **fixed 2026-12-06** (camera x/y swapped in the starfield; plus F7 smooth zoom off at start, F8 sticky, HyperMelee stars; pinned by `test_melee`) |
| A31 | the ship explosion looks unlike the original | B | **fixed 2026-12-06** (= A26) |
| A32 | the Exquivan's shields (Blockers) do not go quite where they should | B | **fixed 2026-12-07** (`vec_angle_from_xy` was a `y*32/x` shortcut, up to 4 steps off; now the original's tangent table; `isqrt32` rounds as the original; measured headless: slot error 162 -> 0 units) |
| A33 | the Kohr-Ah's buzzsaws do not spin; its F.R.I.E.D. clouds look too small | B | **fixed by A26** (the tester's build predates round 4; the clouds grow through their 8 sprites; before/after frames; pinned by `test_melee`) |
| A34 | Owa / VUX / Xchagger: no count of the parasite tokens on the enemy | B | **fixed 2026-12-07** (the top bar's "queue changed" flag was a private copy, and the HUD read player 0's queue for both; the effects themselves were right - Xchagger's swap needed A25; pinned by `test_melee`) |
| A35 | VUX limpets: no count on the enemy | B | **fixed 2026-12-07** (= A34) |
| A36 | Xchagger confusion: no count on the enemy | B | **fixed 2026-12-07** (= A34) |
| A37 | the Kzer-Za's torpedo blast is one still picture | B | **fixed by A26** (the 8-sprite "Urquan Blast"; before/after frames; pinned by `test_melee`) |
| A38 | a ship chosen before a battle does not leave its slot on the screen | B | **fixed 2026-12-07** (the slot's flash was drawn but never presented; pinned by `test_melee_fleet`; needs a player's retest) |
| A39 | the computer's choice of its next ship is not shown, only the take-off is heard | B | **fixed 2026-12-07** (= A38: the computer's ship-select screen and fade were drawn but never presented; before/after frames; pinned by `test_melee_fleet`) |
| A40 | the game plays its sound over a white window - and, once the window repaints, over a black one | **A** | **fixed 2026-12-07** (a destroyed window's `WM_QUIT` was read by the next one as "the player closed it", so nothing was presented; the class also never answered `WM_PAINT`; measured with `SC3_PRESENT_TRACE`, see the section) |
| A41 | changing the window scale needs a restart, or the screen is black | **A** | **fixed 2026-12-07** (= A40: the scale change is exactly the path that rebuilds the window) |

The reports themselves, verbatim (Russian, as they came in):

> - Очень быстрое вращение галактики квадранта "кессари"
> - После боя с врагом в режиме кампании игра вылетает
> - Нужно корректная эмуляция музыки, сейчас она походе распаковывает wav и проигрывает его
> - При попытке добыть артефакт - вместо него строится колония, хотя должна быть раскопка артефакта
> - Возможно некорректный подсчет времяни в игре
> - Гличи и неточности в космической битве (позиционирование тайлов, гравитация, возможно коллизии)
> - Возможно есть гличи в диалогах (но я игру не проходил - поэтому не могу это проверить)

The second round (2026-12-05):

> - Теперь из боя не вылетает, но при попытке загрузится - сейчас сохраненки вылетают.
> - Также кажется таймер времени в игре некорректно считает время (цикл времени идет только вперед)
> - Нужно починить буфферизацию озвучки в игре, сейчас озвучка немного говорит с перерывами/подтормаживает, словно не успевает обработать поток данных
> - Нужно решить проблему с подгрузкой музыки, сейчас она похоже работает с wav, а не полноценная эмуляция
> - Имеются баги с вылетами в игре.
> - в порт возможно можно встроить некий трейсинг/logger процессов (чтобы в логах отображалось на каком моменте произошел вылет из игры и мы могли починить ту или иную функцию)

and on the time, asked what exactly is wrong: "in a day the counter goes up to
650 or so and starts again with the new day; now a day can have 2000 or 3000".

The third round (2026-12-05, after `main` cd14bd6; numbered A10..A22 in this
order):

> - Индикатор раскопки артефакта не обновляется, всегда 0% (для разных планет скорость копания артефакта отличается - в зависимости от индикатора климата для конкретной расы)
> - После выкопки артефакта не всегда происходит обновление панели выкопанных артефактов, артефакт имеется в инвентаре, просто не происходит обновление экрана
> - При отправке артефакта на исследование в лаболаторию - не обновляется экран
> - Некоторые story event в игре - циклично повторяются
> - Не могу выбрать союзный флот, это блокирует мне слияние с этим флотом
> - Во время диалогов с расами - часть их анимаций бесконечно зацикливаются, помогает только принудительный skip этой петли диалога
> - Мелодии сейчас накладываются друг на друга, создается эффект какафонии
> - Аутентичность звучания OPL3 эмуляции стала хуже, исчезла аутентичность
> - Игра крашится при попытки прочитать caption исследованного артефакта
> - Сообщение о тревоге с Янус-8 от Icom не отображается (Icom выходит на связь, но там пусто)
> - Не играет гимн после победы над вражеским кораблем - гимн это звуковой эффект той или иной расы которая одержала победу
> - Остается баг с очень быстрым вращением галактики на экране квадрант кессари
> - Во время битвы трейл из двигателя("выхлопные газы") корабля по координатам возможно не совсем точно выходит.

The sections below say "bug N" for the N-th line of this list (bug 1 = A10 ...
bug 13 = A22).  Both crash files of this round came from the run log (E).

The fourth round (2026-12-06, after `main` 89579b3; numbered A23..A31 in this
order):

> 1) Не всегда работает skip диалогов или заставок при помощи левой кнопки мыши
> 2) На экране "квадрант кессари" при желании переместиться в другую солнечную систему у нас начинается режим "оценка допустимого расстояния" - в этот момент все виджеты заливаются черным цветом, тем самым мы не происходит отображение виджетов
> 3) Во время битвы корабль Harolds не всегда срабатывает уход в "невидимость", он входит, то выходит из режима невидимости, тем самым дает себя обнаружить за счет "мигания", умный компьютер должен уйти в режим невидимости и не мигать (посмотри оригинал дос-кода)
> 4) Корабль Chmmr вращает вокруг себя запстаты, но анимации самих запстатов нет (в оригинале они вращались вокруг корабля, а также имели свою анимацию)
> 5) Не всегда точная политика работы искусственного интелекта компьютера при борьбе с ним в космосе, обычно при "Standart Computer Player"-режиме корабли используют первое оружие, но не используют второе-"особое". При "Awesome computer player"-режиме компьютер использует все оружие что у него есть и первое и второе, "Good computer player" - не знаю, не проверял. В любом случае нужно смотреть с оригинальным кодом игры.
> 6) Нет звука когда выбирается корабль перед боем (играет звук взлета)
> 7) Всякий раз когда подлетаем в новую солнечную систему - выделяется корабль из нашего списка, хотя не должно этого быть, приходится вручную отвязываться от этого бага, чтобы случайно не направить выделенный корабль на желаему планету.
> 8) При полете кораблей, когда идет очень близкое расстояние есть ощущение что направление звезд и движение экрана не в том направлении - нужно проверить
> 9) Есть ощущение что анимация взрыва корабля при его уничтожении во время битвы не совсем точное, и возможно противоречит оригиналу.

"Bug N" in the sections below is the N-th line of this list (bug 1 = A23 ... bug 9 = A31).

The fifth round (2026-12-07): the same tester's battle notes 10-15, still played on 89579b3,
i.e. without A23..A31; numbered A32..A37 - "bug N" is A(N+22):

> Замечания по битве:
> 10) Корабль Эсквиво - защитные щиты не совсем по нужным координатам идут - нужно проверить их корректные координаты
> 11) Корабль Укрваны Кор'а - нет вращения круговых лезвий(анимации). Также нужно проверить корректность размеров спрайтов их вторичного орудия - плазменные облака вокруг себя
> 12) Корабль Ова - при поражении вторичным оружием врага, у врага не происходит отображение сколько токенов паразитов в него попало, я не могу проверить - отрабатывает ли пагубный эффект от этого оружия на враге (он вроде деактивирует управление кораблем - нужно по мануалу проверить)
> 13) Корабль Вуксы - при поражении вторичным оружием врага, у врага не происходит отображение сколько токенов паразитов в него попало, я не могу проверить - отрабатывает ли пагубный эффект от этого оружия на враге (он вроде замедляет движение корабля или поворот - нужно проверить по мануалу)
> 14) Корабль Иксчаггеры - при поражении вторичным оружием врага, у врага не происходит отображение сколько токенов паразитов в него попало, я не могу проверить - отрабатывает ли пагубный эффект от этого оружия на враге (он вроде делает поворот корабля наоборот - нужно проверить по мануалу - левое становится правым и наоборот)
> 15) Корабль УрКваны Кзер-за - при попадании их первичного оружия - торпеды взрыв от торпеды возможно не проигрывается корректную анимацию, показывается статичную картинку одного кадра взрыва

The sixth round (2026-12-07, after `main` 21456aa; numbered A38..A39 in this order):

> Осталось два небольших бага по битве:
> 1) При предбитве когда мы или враг выбирают корабль - нужно проработать корректный sequence: мы наводим клавиатурой желаемый корабль, нажимаем на него для выбора - играет звук взлета(это работает сейчас), но пропущен кейс с исчезновение спрайта этого корабля при выборе (человек понимает что корабль точно улетел)
> 2) Во время сражения когда мы или враг выигрывает сражение, если остается список кораблей на битву, то не показывается панель с выбором кораблей, происходит "автовыбор" следующего корабля с непоказом какой именно корабль будет выбирать себе оппонент (замечено при сражении с компьютером, играет просто звук взлета), тем самым выбор корабля компьютером оказался скрыт для нас, порт сейчас этот sequence пропускает. Нужно свериться с оригинальным кодом игры.

---

## A1. The quadrant turns too fast

**Fixed 2026-12-05 - see A21.**  The analysis below assumed one pass per
presented frame; in fact the loop was never held back (the third-round log: ~5000
passes a second).  Kept for the record.

**Where.**  The galaxy map's 3D rotation is one line:

* `game_galaxy.c:1074` — `galaxy_map_update` (`../src/galdraw.c`, 0x20A00);
* `game_galaxy.c:1086` — `angle = (angle + 1) % 360;`
* called once per **frame event** (`game_galaxy.c:1176-1178`, `SC3_EV_FRAME`,
  `key == 1`), and the interface loop posts exactly one such event per pass
  (`game_iface.c:550-554`).

**The code is not the defect.**  `../src/galdraw.c:67` is the same:
`dat_0b2f3c = (dat_0b2f3c + 1) % 360;`.  What differs is the **pass rate**: the
original's rotation is one degree per *loop pass*, so its speed is whatever the
DOS build's loop rate is, while the port's loop passes as fast as its frame pump
lets it:

* a window run: one pass per `PLAY_FRAME_MS` (`main.c:2220`, 16 ms) → **62.5
  passes/s → a full turn in 5.8 s**;
* the `null` backend: it advances its clock 40 ms per *poll* (`main.c:451`) but
  the loop runs passes as fast as the CPU allows, so a headless run spins at
  CPU speed.

**Not verified:** the DOS build's loop rate.  The original's wait lives in
`ui_get_event`, which `../src/iface.c` **declares only** — its body is not
reconstructed, so the pacing is outside the reconstruction.  Everything else
about the loop *is* reconstructed (`../src/iface.c` has the whole `while
(interface_is_running())`).

**How to settle it.**  1. Measure the port: `--galaxy-map --frames 600 --trace
g.trace` — the `F` records plus the angle (`*galaxy_angle_ptr()`) give degrees
per presented frame; in a window, time one full turn with a stopwatch.  2.
Measure the retail build: the ORACLE harness (`ORACLE.md`) runs `SC3.EXE` in
DOSBox-X and can count the loop's frames; at 25 fps one turn is 14.4 s, at 30 fps
12 s, at 60 fps 6 s.  Whichever it is, the port must match *that*.

**Fix direction** (for the next session — do not do it blind): pace the interface
loop at the original's rate instead of at the present rate, or make the per-pass
quantities time-based (`angle += deg_per_ms * dt`).  Note which other quantities
are advanced **per pass** and would have to move with it: `galaxy_project_stars()`
and the route line (`game_galaxy.c:1074-1090`), the fleet window refresh
(`system_view_refresh`, `game_system.c:1380`) and every screen's frame handler.
And re-pin the scripted playthrough afterwards (`SESSION-START.md` §2: `pump
frames 156` and the state hash are cadence-sensitive).

---

## A2. The campaign crash after a won battle

**Fixed 2026-12-04 — the cause: two roster arrays.**  The encounter fills the
image's roster array at 0x0E5E50 with the fleets' ships (`sub_014d80`,
`game_encounter.c`) and reads it back after the fight (`sub_014ee0`), while the
battle used a private C array `melee_rosters[2][25]` (`game_melee_classes.c`),
which in the campaign stayed empty.  At the end of the first round (the victory
tune) `game_frame_update` writes the survivor's crew back through it
(`game_melee_loop.c`, `melee_rosters[i][melee_device[i]][1] = ...`) - a write
through NULL.  Reproduced headless (a 32-bit Linux build with AddressSanitizer,
`--play --script` with an encounter forced on the system screen): SEGV at that
line, stack `race_dialog_start_body` → `encounter_run_melee` →
`hyper_melee_screen` → `game_main_loop` → `game_frame_update`.  A NULL guard
would only have hidden it: the crew would not be kept and the player's lost ships
would stay in the fleet, because `sub_014ee0` compares against the image's array.
`melee_rosters` is now a pointer to the image's array, bound in
`melee_battle_bind`; `test_melee_dev` pins that it is the encounter's.  With the
fix, a won fight runs through ICOM's comment, the system screen, the orbit, the
colony and a save/load under AddressSanitizer without a report, and so does a
lost one up to the game-over screen.

**Found on the same run: LEGEND.INI lines without CR LF.**  The image's formats
are `"SECTOR=%d %d %d %d %d %d\r\n"` (0x0A61B4) and `"CONFIG=%d %d %d %d %d %d
%d\r\n"` (0x0A113C); the port wrote both without the line end, so the line was
glued to the next one, and the next `ini_delete` of it walked past the text's
NUL (`e++` twice) and `memmove`d past the heap block - a heap overflow on every
second exit from the galaxy map.  Both formats end with `\r\n` again.

The rest of this section is the analysis from before the fix.

**The player's verdict after the 2026-11-28 fix: it still crashes.**  That fix
made the queued ICOM comment actually run (it had been dead code — see
`STATUS.md`, "What is verified", and the trap "*a counter that measures the wrong
thing*"), so the remaining crash is either something the nesting hid, or the
fight's own tail.

**The exact path** (all of it ported code, all of it reachable):

1. a conversation's answer ends the talk with `dialog_end_and_fight`
   (`game_dialog.c:582`, sets `dialog_fight` and returns `DIALOG_END`);
2. `race_dialog_start_body`'s tail (`game_dialog.c:1680-1700` region):
   `if (dialog_fight && encounter_is_active()) encounter_run_melee(0,
   encounter_get_fleet())`;
3. `encounter_run_melee` (`game_encounter.c:299`): `sub_014d80` (the roster and
   the melee data) → `hyper_melee_screen()` (the whole HyperMelee screen and the
   fight) → `sub_014fb0()` (who won) → `sub_014ee0(a, b)` (the rosters go back:
   `ship_remove` for the dead, `fleet_destroy` for an emptied fleet) →
   `sector_view_reset(0)`;
4. on a win: `event_battle_challenge(race)` (`game_story.c:686`) → ICOM's
   comment (`race_dialog_start(11, 0xD05/0xD06/0xD07)`);
5. then `encounter_clear(); restore_loaded_view(); interface_pop();`.

The player hears the victory tune and *then* it dies, so the first suspect is
step 3's tail or step 5, not the comment.

**Where to look, in this order.**

* `sub_014ee0` (`game_encounter.c:259-293`): `ship_remove(f, s)` and
  `fleet_destroy(f)` over `m->before[]`/`m->rosters[]`.  It has two defensive
  lines already (`if (fleet_get(f) == NULL) continue;`), which means this spot
  has bitten before.  A campaign fight's roster is the player's **command fleet**
  (several ships), not the one-ship-each shape the tests use.
* `sector_view_reset(0)` and `restore_loaded_view()` (`game_iface.c:250`), which
  reads `pending`, `system_is_navigable()`, `colony_actions_available()` and
  `colony_is_player_active()` — the last two walk the interface's state.
* the `interface_pop()` balance in that tail: each conversation pops exactly its
  own push (`pushed`/`pushed_before` locals, `game_dialog.c:1497-1501`,
  `:1660-1662`), so a crash here would need one of those to be wrong again.

**The gap in the tests that lets this survive.**  `test_melee_dev`
(`game_selftest.c`, "the encounter path: skip off, so the melee runs the fight")
drives `encounter_run_melee` with **two computer players and one ship per side**
(`fleet_add_ship(a, 4)`, `fleet_add_ship(b, 0x1A)`), and it never goes through a
conversation.  Neither the multi-ship roster nor the conversation → fight → win →
comment chain is covered headlessly.  A test that builds a three-ship player
fleet, marks an encounter, and calls `race_dialog_start` on a conversation whose
answer fights would reproduce the shape.

**The instrument is ready** (2026-11-28): `SC3_CRASH_TRACE=1` on the **game**
exe prints the exception, the instruction, the base and the frames, and each
executable now has its own map — `build\win32\sc3_portable.map` — linked with
`/OPT:NOICF` in Release, so a frame resolves to the function it really is.  Ask
the player for the `SC3_CRASH_TRACE:` lines; that names the defect in one run.

---

## A3. The music: a rendered WAV, not an emulation (fixed 2026-12-05)

**Now.**  The music is the original's chain, run (`AUDIO-SOURCES.md`, "the music:
the original's chain, run in real time"): `music_start` -> AIL's sequence calls
(`game_audio_ail.c`) -> the music engine (`game_music.c`), whose sequencer is a
translation of `SC3.EXE`'s own AIL XMIDI sequencer (`0x81230`-`0x843D3`,
`game_music_seq.c`), whose driver is the `.MDI` file `MDI.INI` names, executed by
the port's real-mode interpreter (`src/core/sc3_x86rm.c`, `game_music_mdi.c`),
whose chip is Nuked-OPL3 (`src/third_party/nuked_opl3`).  It runs as a pull voice
of the mixer: 120 services a second of the mixer's sample clock, the chip at
49 716 Hz, a windowed-sinc filter down to the mixer's rate.  No WAV, no
`sc3_assets`, nothing rendered offline; the WAV path (`music_stream_*`) is gone.

What this brings back that the WAV could not: the game's fades and the volume
screen act on the notes (AIL's CC7 scaling and its ramp), a track starts from its
beginning at every `music_start`, the end of a sequence of finite loop count, the
sequence status the game asks, CC 119 triggers.  `music_start` no longer needs the
`0x7F` reset patch: every `AIL_init_sequence` starts the sequence at the default
volume, as AIL does.

### A3.3 Provenance (as it was, kept for the record)

Until 2026-12-05 the music was `sc3_assets/music/opl/driver/seq_NN_driver.wav`,
rendered offline by `Tools/opl3/driver_render.py` - a harness written by an
earlier session around the retail driver in unicorn - and this section
warned that its output was "our guess about our own harness" and asked for a
register-log comparison before anything else.  That comparison was built first,
and it found the harness wrong in four places (A3.4).  Nothing of `Tools/opl3/`
is used by the port now; it stays a cross-check.

### A3.4 How the new music is verified, and what is still open

**The register-log diff.**  `tools/music_ref.py` runs the *retail code* in
unicorn - `SC3.EXE`'s own AIL functions (the MDI install 0x82B60,
`AIL_init/start/stop_sequence`, the 120 Hz service 0x82280, the volume calls),
loaded from the user's executable with its fixups, joined at `AIL_call_driver`
(0x71003) to the retail `.MDI` - and writes every driver call, the MIDI messages
of each 0x502 call and every OUT to the OPL ports.  `sc3_portable --music-regs N
FILE` writes the same from the port.  Equal line for line (2026-12-05):

* all **32 tracks** of GM.XMI with SBLASTER.MDI (what MDI.INI names), **260 s
  each** - every track past its loop point, 31 200 services, 4 160 to 241 684
  OPL writes a track;
* track 22 with **OPL3.MDI, ADLIB.MDI, SBPRO2.MDI, SBPRO1.MDI**, 120 s;
* a fade (`AIL_set_sequence_volume(seq, 0, 2000)`), master-volume changes and a
  fade to 50, a stop after volume 0;
* synthetic sequences (`music_ref.py synth`) for what GM.XMI never uses: AIL's
  controllers 107-119, FOR/NEXT, the channel lock, sysex, an RBRN branch, the
  33rd simultaneous note (queue overflow), loop count 2.

The self test `test_music` pins the first 240 services of track 22 (FNV-1a of
the log = the retail run's) and checks that the chip makes sound of them.

**What the old harness had wrong** (each one a difference from the retail code,
not a matter of taste): CX of message 0x502 is the number of *messages* (the
driver's loop at 0x395A, AIL's 0x811E0) - the harness passed the byte count, so
the driver parsed stale buffer bytes as extra messages (the "cacophony" its
notes blame on bundling was this); AIL *does* send a whole service in one call;
the initial controllers start with `B0 72 00` and set the bend range (CC6) to
**2** (preference 0x10), not 12; the harness called `0x306` - the driver's
shut-down - after loading the timbres, and never applied the writes of the
initial controllers to the chip; it ended notes with `9n xx 00` in event order,
where AIL sends `8n xx 00` from its note queue before the service's events.

**Still open** (none of them is the driver traversal):

1. **The sound.**  Nuked-OPL3, the register-write spacing (2 chip samples, as
   `OPL3_WriteRegBuffered` does), the filter and the mono mix are ours; no
   recording of the DOS build has been compared.  The level is Nuked's, halved by
   the mixer's centre pan like every voice (track 22 peaks near ±1 300 at the
   mixer's output, track 29 near ±4 900).  A player's ear is the next check;
   a DOSBox-X capture against `--audio --music N --wav` the one after.
2. **Drivers.**  ADLIBG.MDI and ESFM.MDI fail their hardware detection against
   the port's OPL status port, PAS/PASPLUS.MDI ask INT 2Fh (MVSOUND.SYS), the MIDI
   drivers have no OPL: with any of them the game runs without music (stderr says
   why).  SBPRO1.MDI's two OPL2 chips share the OPL3's two banks.
3. **Timing.**  The service is exactly 120 Hz of mixer samples (the PIT's was
   120.0016 Hz); `AIL_delay(3)` (after a stop, during the install) is not waited.
4. **Triggers** (CC 119) reach the callback on the game's thread, from
   `music_poll` (every sequence call runs it), not in the timer interrupt.  SC3
   registers none and GM.XMI has none.
5. **Data the original would choke on:** CC 115 without an indirect array (the
   original reads low memory, the port 0), a status byte the sequencer cannot
   step over (the original hangs, the port ends the sequence).

---

## A4. At an artifact, a colony is founded instead of a dig site

**Fixed 2026-12-04:** `orbit_action_click` tests `!digsite_test_flag(d, 2) &&
!digsite_test_flag(d, 1)` in the original's order (`../src/orbdlg3.c`, which
matches the image byte for byte).  The analysis below is from before the fix.

This one is settled: **a flag test is inverted**, and the port disagrees with
itself about it.

**The decision** — `orbit_action_click` (`game_orbit_dialogs.c:486-510`,
`../src/orbdlg3.c` 0x1CE60), run when a crew/race slot is clicked with a marker
on the surface:

```c
/* ../src/orbdlg3.c:29-32 - the ORIGINAL */
colony = 1;
if (ds != 0 && abs(ds->x - orbit_marker_x) < 0x20 && abs(ds->y - orbit_marker_y) < 0x20
        && !digsite_test_flag(d, 2) && !digsite_test_flag(d, 1))
    colony = 0;                     /* -> a dig site */

/* game_orbit_dialogs.c:497-501 - the PORT */
colony = 1;
if (ds != NULL && digsite_test_flag(d, 2) && !digsite_test_flag(d, 1)
        && |ds->x - orbit_marker_x| < 0x20 && |ds->y - orbit_marker_y| < 0x20)
    colony = 0;                     /* -> a dig site */
```

`digsite_test_flag(d, 2)` is the record's **`begun`** bit (`../src/digsite.h:8`:
`collected : 1`, `begun : 1`, `done : 1` at +0x0B, and `digsite_begin`
(`game_objects.c`) sets exactly that one; `../src/digsave.c:31-33` clears
`begun`/`done` and sets `collected`).  So the original opens the dig dialog for a
site that has **not begun**, and the port only for one that **has** — every
*fresh* anomaly falls through to "found a colony".  That is the player's report,
exactly.

**The port contradicts itself, which is the proof it is a slip and not a
reading of the original:**

* `orbit_draw_colony_dig` (`game_orbit.c:768-792`) paints the **anomaly** sprite
  (`0xC8015A`) when `!(ds->flags.w & 2)` and the found-dig widget when
  `flags.w & 2` — i.e. it already knows a fresh anomaly has `begun` clear;
* the marker-drop rule (`game_orbit.c:1029-1046`, inside the port's *own*
  `orbit_view_handle_event`) does not test bit 2 at all: `!digsite_test_flag(d, 1)`
  plus a 0x10 box is enough to drop a dig marker;
* the comment above the port's condition even mislabels the bit: "next to a dig
  site that was already found but not opened".

**Second consequence of the same inversion:** for a site that *has* begun, the
click opens the "create dig" dialog again, which decrements the landing pod
(`object_get(0x36)->count--`, `game_orbit.c:1223-1225`) and adds to
`ds->amount` — a started dig can be started again.

**How to settle it.**  `--orbit --system 61 …` on a planet with a DIGS record
(the retail `RESTART.DAT`'s DIGS chunk is 336 bytes = 28 records × 12), print
`ds->x`, `ds->y`, `ds->flags.w`; drop a marker on that point and click a race
icon: today it founds a colony (dialog 8), the original opens dialog 9.  A check
belongs in `test_orbit`, which already binds the whole screen.

---

## A5. The game's time: the clock showed the wrong "hours" (fixed)

**Fixed 2026-12-05.**  The player's words: "in a day the counter goes up to 650
or so and starts again with the new day; now a day can have 2000 or 3000".

**The cause: one declaration.**  The clock widget's text is `clock_format`
(`../src/widget64.c:99`, matched byte for byte): `"Day %d, %03d:%02d"` with
`d = world_day + 1`, `h = world_time / 100`, `m = world_time % 100` - and that
file declares the two globals as **`extern unsigned short world_day,
world_time;`** (`../src/widget64.c:32`), while every other file has them as
`int`.  The original therefore reads only the *low 16 bits* of `world_time`;
since `world_day = world_time >> 16` (`../src/clock.c`), the low half is the
time of the current day, so "hhh:mm" runs 000:00 .. 655:35 and starts again
every day.  The port read the whole int: one day in, the "hours" were 655, two
days in 1310, and so on.  `clock_format` (`game_widget.c`) reads the low 16 bits
now.

**What the earlier analysis got wrong.**  It said `get_ticks` was "not
reconstructed".  It is: `../src/system.c:162` (`timer_tick`: `timer_ticks +=
10`, registered at 100 Hz by `timer_init`, `AIL_set_timer_frequency(h, 100)`)
and `:185` (`get_ticks` returns `timer_ticks`).  So `get_ticks` counts
**milliseconds** in steps of 10 - the port's millisecond clock is the right unit,
and the rate of a game day (`65536 * 256 / 400` ms = 41.9 s at the default speed
400) is the original's.

**Also fixed on the way:** `orbit_clear_crew_highlight` lacked the
`clock_resume()` of `../src/orbit.c:70`, so after a marker was dropped on a
planet (`sub_0192b0` pauses the clock while the crew slots blink) the world clock
stayed stopped until the next view change.

---

## A6. Battle glitches: tile placement, drift/"gravity", collisions

**What the port does, and where.**  The isometric view is a port of
`../src/wip/misowip.c` (`melee_iso_project` 0x405B0), `../src/misocam.c`
(`melee_camera_iso_update` 0x40FA0), `../src/wip/misowp2.c`
(`melee_render_iso_scene` 0x40810) and `../src/miso.c` — all in
`src/game/game_melee_iso.c`; the flat view is `game_melee_view.c`; the frame
update and the wrap-around are `game_melee_loop.c`/`game_melee_battle.c`; the
collisions are `game_melee_collide.c` (`mpixhit`/`mcollide`).

**Three deliberate deviations** — any visible oddity can come from one of them:

1. **`dat_0c198e` is forced to 0** where the image ships **1**
   (`game_melee_init`): the original selects a cheaper "repaint the changed rows"
   path that the port never implemented, so honouring the flag meant nothing was
   cleared and every object left a trail (`STATUS.md`, the trail row).
2. **`reset_clip_rect()` at the end of both renderers** (`game_melee_view.c`,
   `game_melee_iso.c`): the port's blit honours the clip and the original's does
   not, so the battle's screen-space HUD was cut away without it.
3. **`dat_0c197c` = 1 is honoured** (a battle starts isometric), `sets2` sprites
   are used for the iso view, and the camera's reset writes zoom 3000, pitch
   `0x0E`, eye `0x2800` — the numbers `Tools/game_sim/battle.py` states.

**About "gravity" (corrected 2026-12-05, see A20):** the planets *do* pull
ships in the port; what was wrong was the ship state word (`SHIP_STATE`), read
one byte early, which lost the thrust state and the planet-pull bit every frame.
The paragraph as first written: the port has none.  A ship keeps its velocity (the
original's own model), and `melee_camera_iso_update` moves the *camera*, not the
ships.  If the arena seems to pull, the suspects are the camera's zoom
(`0x0E9044`, 700..3000), the pitch (`0x0E9046`), and the projection's rounding —
not physics.

**What is *not* verified:** nothing compares a battle *screen* with the DOS
build.  `Tools/game_sim/battle.py` cross-checks the *state* (`ISO_DEFAULT =
True`), `test_melee` pins that the iso frame differs from the flat one, has more
than 100 lit pixels and clears the arena — but no check says "this tile lands on
the pixel the original draws it on".  That is the gap a report about "tile
positioning" lands in.

**Instruments:** `SC3_MELEE_TRACE=<file>` (positions, velocities, angles, the
object count every N frames), `SC3_TEST_DUMP=<file>` (the frame the game's own
loop drew, as a PPM), `--melee --autoplay 3000 --fleet 2 --seed 1234` (a
deterministic fight: 2119 frames before the A20 fix, 2762 after it, 2058 after the A32
angle fix), F5/F6 for the two views.

**How to settle it:** dump the same battle frame in both builds (the ORACLE
harness patches the retail build to write frames) and diff the tile positions;
start with `melee_iso_project`'s rounding and the camera, then the wrap-around.

---

## A7. Dialogues: soft spots, and how to audit them without a player

The engine is `game_dialog.c` (the walk, the line, the picture and palette, the
clips) and `game_dialog_slots.c` (183 KB: the 27 races' slots, topics, handlers
and the callback tables).  What `test_dialog` pins: the image's counters (3501
nodes / 1430 lists / 667 handlers), one whole conversation from node 0, the
palette rules, and that the prologue's walk needs no unported callback.

**The soft spots, in the order I would distrust them:**

1. **Two routing stand-ins.**  `dialog_node_slot` and `dialog_list_slot`
   (`game_hooks.c:60-108`) count what they are asked (`hook_dialog_slots`) instead
   of running a handler.  A conversation that reaches an unbound callback prints
   `UNPORTED node callback` and ends.  `test_dialog` asserts the count is 0 **for
   the paths it walks** — which is not the same as "for every conversation in the
   game".
2. **`dialog_choice_rows[16]`** (`game_dialog.c`): a choice list with more than
   16 visible rows would overrun the port's row buffer; the original's limit is
   not recorded here.  Worth a scan over the image's 1430 lists for the longest.
3. **The clip/palette rules** were fixed twice (the ICOM palette, the frame's
   palette inside a clip) — the same class of mistake can hide in the other
   `dialog_picture`/portrait branches.
4. **The deferred ICOM comment** (A2) is the only place where a conversation is
   started from another conversation's exit; it is new code (2026-11-28) with
   four checks behind it.

**An audit that needs no player** (this is the cheapest thing on the whole
page): walk **every** race's topic — `race_dialog_start(i, DIALOG_END)` for
`i = 0..26` with `test_choose_first_unasked` installed — and count
`hook_dialog_slots`, `hook_dialog_choices` and the walk lengths.  Any non-zero
slot count is a conversation the port cannot finish; any run that hits the
`DIALOG_WALK_STEPS` cap is a graph the chooser cannot leave.  `SC3_ONLY_TEST=story`
today walks the prologue only.

**When the screen, not the graph, is the suspect:** the four diagnostics of
`SESSION-START.md` §2 — `SC3_DLINE_DIR` (one frame per line *as the player reads
it*), `SC3_PAL_TRACE` (the twelve UI entries and the low range per reply),
`SC3_IFACE_TRACE` (every interface event with mode, depth, dialog) and
`SC3_PIC_TRACE` (every picture header and palette restore).

---

## A8. A save of the port crashed when it was loaded (fixed)

**Fixed 2026-12-05.**  Reproduced headless (32-bit Linux, AddressSanitizer):
`--play --script` saves `000.SAV` (F2 in the colony screen); a *new* run with
`--play --menu-choice 2` loads it, and the first new day of the loop dies with a
call through NULL (pc 0), in `queue_run_due_events` (`game_iface.c`, the loop's
`queue_run_due_events()`).

**The cause.**  Two chunks of a save hold *code*: the story's event queue (QUEU:
32 x {callback, day}) and the fleets (FLEE: `on_arrive`, `on_meet`).  The
original writes a callback as its distance from the start of the code,
`fn - sub_010010` (`../src/queue2.c`, `../src/fleetsav.c`), and adds it back on
load (`../src/fltload.c`).  The port's callbacks are host functions, so it wrote
**0** for all of them and read **NULL** back: the queue then called NULL on the
next day, and every fleet of the story lost its meeting handler (the scenario's
encounters would not have fired either).  A load in the *same* run got the same
NULLs; it went unnoticed because the scripted run quits right after its load.

**The fix.**  `game_savefn.c` maps the port's story callbacks to their addresses
in `SC3.EXE` and back (the table `game_savefn_table.h` is generated from the
port's own calls by `tools/generators/gensavefn.py`: every function passed to
`queue_schedule_event`/`queue_cancel_event`/`queue_is_scheduled`, to
`fleet_set_handlers`, and the values of `orbit_drag_callback`).  The port writes
exactly what the original writes, so its saves and the DOS build's are the same
format again: `test_saveload` now checks that `RESTART.DAT` loaded and saved
again is the same file byte for byte, and that two scheduled events survive a
save and a load.  An offset the table does not know is reported in the log and
its event is dropped instead of called.

**Saves written by the port before the fix** load now, but their story queue is
gone (it was written as zeros): the log says how many events were dropped, the
game goes on, and the scripted story events of that game will not fire.  A new
game, or a save of the DOS version, is complete.

---

## A9. The spoken lines stuttered (fixed, needs a player's retest)

**Fixed 2026-12-05, by reading the code; nothing here can hear it.**  Three
things came together:

1. **The device was fed from `poll` only.**  Both window backends refilled the
   sound card's queue (Win32: three 46 ms `waveOut` buffers; SDL3: two bursts)
   when the game's thread came round to pump its window - and the game waits
   without pumping in many places (a clip frame's sleep, a file read, a picture
   decoded).  Any such wait over ~140 ms emptied the queue: a gap.  The render
   runs on its own thread now (Win32: a thread woken by `waveOut`'s event, four
   buffers; SDL3: the audio stream's callback); the mixer has a lock
   (`sc3_mixer_lock`), its voice handles carry a generation, and the
   end-of-sample callbacks still reach the game on its own thread (from `poll`,
   `sc3_mixer_dispatch`).  Windows' timer resolution is set to 1 ms while the
   window backend runs (`timeBeginPeriod(1)`): `Sleep(1)` used to sleep 15.6 ms.
2. **The talking head's frames ran a third slower than the original's.**  A
   spoken line is refilled once per frame of the head's clip
   (`../src/dlgeng.c`, `game_dialog.c`).  The original's two waits per frame are
   *deadlines* - `q_movie_sync_frame` waits until one frame after the previous
   one (`../src/qmovie.c:599`), `q_movie_wait_ticks` until one period after the
   previous wait (`:640`) - so the frame's own work is inside the period.  The
   port slept `1000 / 60 - 5` ms and then a whole `1000 / fps` *after* the work,
   so a 15 fps clip ran at ~11 fps and the refills came that much later.  Both
   waits are deadlines now (`game_movie_sync`, `game_movie_wait`).
3. **A double buffer has no slack.**  A line's buffers are 4410 bytes - 200 ms
   of an 8-bit record, 100 ms of a 16-bit one - and the original refills one per
   clip frame.  A DOS loop met that every time; a modern OS sometimes does not.
   A dialogue line now queues four buffers (`ail_set_stream_depth`, PORT-ONLY)
   and a refill fills every free one; the movies keep AIL's two, because their
   picture is paced by the feed and a deeper queue would put it ahead of the
   voice.

---

## A10. The dig site's progress always reads 0%

**Fixed 2026-12-05.**  The player's words: "the artifact dig-site progress
indicator does not update, it is always 0% (on different planets the digging
speed differs - it depends on the race's climate indicator)".

**The cause: a stand-in in the label.**  The dig itself always advanced:
`digsite_advance` (`game_objects.c`, from `../src/wip/digwip.c`, equivalent in
unicorn) adds `amount * dt * rate / 100` once a game second (the rate is the
crew race's `race_planet_suitability` at the dig point, set by the orbit's dialog
9 OK, `game_orbit.c` case 9 = `../src/wip/orbevwip.c:434-456`) and posts the
refresh 0x4000/0x10, which the orbit view answers with `orbit_draw_colony_dig`.
But that function printed a constant: `sprintf(buf, "%d%%", 0)` with the comment
"the progress fields of a dig site are not mapped by the port's struct digsite"
(`game_orbit.c:801-804` in `main`) - they are (`progress` +0x0D, `needed` +0x07;
KNOWN-ISSUES B item 4 had already flagged it).  The original
(`../src/orbdig2.c:26`, byte for byte) prints `ds->done * 100 / ds->total`, i.e.
`progress * 100 / needed`.

**Fix:** `orbit_draw_colony_dig` prints `progress * 100 / needed` (0 for a
`needed` of 0, where the original would take a divide error).

**Verified** headless with a harness (`build/port386/pb3/art/harness/hook_a.c`
included into a copy of `main.c`, `runa.sh`): `--play --menu-choice 1 --script`
reaches the orbit, the hook moves it to planet 463 (dig site 21, object 116),
founds a player colony with a lab and starts the dig as dialog 9's OK does (Human
crew 10, rate 71 from the suitability, needed 70).  The label goes 10%, 20% ...
100% (one step a game second, 7 points each); the frame dump at 40% shows "40%"
under the dig icon, `main` shows "0%" at the same moment.  **Player's retest:**
start a dig, watch the percentage rise while in orbit (faster with more crew and
a better-suited race).

---

## A11. The dug-up artifact does not appear in the cargo row

**Fixed 2026-12-05.**  "After an artifact is dug up, the panel of dug-up
artifacts is not always refreshed - the artifact is in the inventory, the screen
is just not updated."

**Cause 1 (the cargo row): the wrong function for refresh 0x4000/4.**  When the
dig completes, `digsite_collect` (`../src/digsave.c`) calls `object_consume`,
which sets the object's owner to the player and posts 0x4000/4 (`../src/objects.c:598`).
The original's orbit handler answers 4 with `orbit_view_scroll_cargo`
(0x198F4: `call 0x1BB70`; `../src/wip/orbevwip.c:291`), which rebuilds the 14
cargo slots from the object table.  The port called
`orbit_view_apply_cargo_scroll` (`game_orbit.c:1092` in `main`), which rebuilds
only when the scroll bar's value changed - so the row kept its old objects until
something else (reopening the orbit, scrolling) rebuilt it: "not always".

**Cause 2 (the dig icon): `orbit_view_refresh_colony_markers` was the port's own
body.**  `digsite_advance` also posts 0x4000/0x11 when the dig completes; the
original (`../src/wip/orbviwip.c:198`, equivalent in unicorn, 95% coverage;
0x1C010) hides the dig widget once the site is collected (`begun && !collected`)
and puts the colony and dig rectangles on the planet's own coordinates.  The
port's version (`game_orbit.c:968-990` in `main`) tested only `begun`, so the dig
widget stayed up (hover tip, clickable) after the artifact was taken, and after a
change of planet (0x14/0x15) both rectangles kept the previous planet's
positions.

**Fix:** case 4 calls `orbit_view_scroll_cargo`; `orbit_view_refresh_colony_markers`
is the original's body (it no longer sets the dig picture, which the original
does not do there either).

**Verified** by the same harness: after the dig `main` logs "artifact 116 is NOT
in the cargo row; object where=-1" and the dig widget "shown"; the fix logs
"artifact 116 IS IN the cargo row (slot 1)", the dig widget "hidden", and the
frame dump shows the artifact in the second cargo slot.  **Player's retest:** dig
an artifact while watching the orbit; it should appear in the top row at once.

---

## A12. "Research" does not update the screen

**Fixed 2026-12-05** (same cause as bug 2, cause 1).  "When an artifact is sent
to the laboratory for research, the screen is not refreshed."

The verb "Research" (`artifact_research_at_colony`, `../src/artverb2.c:458`) calls
`object_assign_to_planet` -> `object_mark_used`, which posts 0x4000/4
(`../src/objects.c:609`); the port's handler did not rebuild the cargo row (see
bug 2), so the artifact stayed in the row although it was in the colony.  The
same refresh is posted by every verb that uses up or returns an object
(`object_consume`/`object_mark_used`), and by `colony_collect_stored_object`
when the research is done and the artifact comes back.

**Verified** by the harness: after "Research" the row no longer holds object 116,
the object's `where` is the planet (463) and the colony stores it; the frame dump
shows the empty slot and the verb's text.  **Player's retest:** Research an
artifact at a colony with a lab; it should leave the row at once (and come back
when the research is done and the planet is orbited).


### A12.1 Also fixed in passing: the orbit's ship slots showed the level-0 crew maximum

`orbit_draw_ship_counters` printed "crew/max" with `res_dispatch(type, 0)`
(the comment said the level byte was not mapped); the original
(`../src/orbships.c:26`, byte for byte) passes the ship's level (+0x03, `kind` in
the port's `struct ship`, which the orbit dialogs already use).  A ship built with
a researched artifact (level 1) has the larger maximum, e.g. 12 instead of 6.
Code-read only; **player's retest:** the "n/max" of an upgraded ship in orbit.


### A12.2 A known deviation left as is (the orbit)

`orbit_cargo_max` (0x0B0D92) starts at -1 in the image and at 0 in the port.  The
first `orbit_view_build_widgets` then gives the original's cargo slider max/min/
value -1 (the value is clamped to 0 where it is used); following the image here
breaks two `test_orbit` checks that pin the port's 0, and nothing a player sees
depends on it, so it was not changed.

---

## A13. "Some story events repeat cyclically" (fixed in part; the rest is the original's design)

**Report.** "Some story events in the game repeat cyclically."  The run log
(`sc3_portable.log`, a session that loads `013.SAV` on day 133 and plays to day 179)
names every story event by its address in SC3.EXE.

**What repeats, event by event, against `../src`.**

| event | in the log | the original | verdict |
|---|---|---|---|
| 0x11030 | every day | `../src/story2.c:184-206`: returns 0 ("again tomorrow") until the five races of 0x0AE58A are met; silent | original |
| 0x10470 | days 140, 160 | `../src/story.c:140-151`: always returns 0x14; it only re-creates the race-4 ship at planet 0x1F1 when it is gone; silent | original |
| 0x105A0 + ICOM node 0xD14 | days 140, 150, 160, 170 | `../src/story.c:186-209`: the Mycon raid returns 0xA (every ten days); its arrive handler `sub_010660` (`:211-228`) composes "Sir, we've received [another ]distress call from the Mycon on <planet>." and starts ICOM's node 0xD14. It stops only after the **third** interception by the player's fleet (`sub_010720`, `:230-245`, `++dat_0b4934 == 3` at `:236`) or when the second half of the plot begins (`../src/story3.c:158`, `queue_cancel_event(sub_0105a0)` in 0x11480) | original - but the port showed it **empty** (A19), which made a legitimate alarm look like a broken loop |
| 0x10A40 / 0x10A80 / 0x10AC0 / 0x10B00 (race 10: nodes 0x47F, 0x481, 0x484, 0x487) | days 139, 149, 169, 179 | `../src/story.c:331-382`: a one-time chain (+10/+20/+10/+10 days, then 0x48B, 0x48F and 0x12320 at +100) started by the **first** dig site the player opens (`../src/story.c:268-275`: `switch (digsites_started)`, case 0 = 0x10A40, case 1 = the empty 0x10A30) | **port bug**: the chain ran a second time |
| 0x12320 | day 168 | `../src/story7.c:89-98`, scheduled only by the end of that chain (`../src/story.c:381`, +100 days) | proof that the chain had already run once in the earlier session (it ended on day 68) |
| 0x10A30 | day 174 | the second dig site's empty event | consistent with the counter having restarted at 0 |

**Cause.** `digsites_started` (0x0B4868) is one of the 159 GOLB fields a save keeps
(`../src/clock.c:72-84` over the table at 0x28AFC).  The port's GOLB chunk walks
that table over the *image* (`game_saveload.c` `save_chunk_golb`), but the port
kept the counter as a private C global (`game_orbit.c:864` `unsigned
digsites_started;`), so a save wrote the image's untouched 0 and a load did not
restore it.  After loading 013.SAV the first dig site (day 134) counted as the
first of the game again, the orbit hook installed 0x10A40, and the race-10 chain
replayed from node 0x47F (day 139 = 134 + 5): the confirmed dig site does
`digsites_started++` and queues the callback the hook installed
(`../src/wip/orbevwip.c:434-437`, `game_orbit.c` the same).  Two more GOLB fields had the same
shape: `race_met` (0x0B496C, short[29], `game_world.c` `race_met_table[]`) and
`join_cost` (0x0B48C4, int, `game_colony.c` - and it started at 0 where the image
and RESTART.DAT hold 10000).  Lost `race_met` brings back the dialogue choices
guarded by `!race_is_met(N)` and resets ICOM's "13 - race_met_count()" line;
lost `join_cost` made ICOM's "This colony owes %d resource units" say 0.

**Fix.** The three are the image's variables now: `digsites_started` is
`*digsites_started_ptr()` over 0x0B4868 (`game_orbit.h`/`game_orbit.c`),
`race_met_table` points at 0x0B496C (`game_world.c`, bound in `world_init`),
`join_cost` at 0x0B48C4 (`game_colony.c`, bound in `colony_init_world`).  The
other 156 GOLB fields were checked: every one the port uses is read and written
through the image (`story_byte/short/int`, `byte_at`/`int_at` in the dialogue
slots, `art_byte`, the dialogue module's and the world's pointers); 0x0B4889 and
0x0B4924 are used by neither `../src` nor the port.  The QUEU chunk was checked too:
`load_chunk_queu` is `../src/queue2.c` plus the drop of unresolvable callbacks; it
does not duplicate events (one 0x11030 per day after the load), an event that
returned 0 keeps `day = world_day` exactly as `../src/queue.c:88`, and every
callback the port schedules or installs is in `game_savefn_table.h`.

**Verified.** Self-test `test_saveload` (new block): RESTART.DAT brings 0 dig
sites, cost 10000, no race met; after `digsites_started = 2`, `cost_add(5000)`
and two `race_set_met`, a save, RESTART.DAT again (all back to the start) and the
save loaded, the three values come back (2, 15000, races 20 and 23).  The old code
would fail this block (by reading: a load did not touch the C copies; not run).  Built (linux/386, Debug and
ASan/UBSan); `test_saveload,test_story,test_story_events` under ASan: 301 checks,
0 failures, no sanitizer report.  The full suite was run in three segments
(`SC3_FROM_TEST`), because here it dies in sequence in `test_iface` and after
`test_story` - in the unfixed build identically; every segment prints the same
failures for both builds (only the known environment ones).

**For the player.** Saves written by earlier port builds carry the image's stale
values for these three fields (0 dig sites, the starting `race_met`, cost 10000),
so loading such a save after the fix still forgets them: the race-10 chain will
replay once more after the next dig site, and the races met before that save count
as unmet.  A new game (or a save written by this build) keeps them.  The Mycon
raid's alarm every ten days is the original's behaviour; it stops after the
player's fleet intercepts the raiders three times (or when the second half of the
plot starts).  Retest: start a game, open a dig site, save, quit, load, open
another dig site - the race-10 messages ("Paydirt! Captain, we've found a large cache of Precursor
records about genetic engineering...", node 0x47F, five days after the first dig
site) must not start again.

---

## A14. An allied fleet could not be selected, so it could not be merged (fixed, needs a player's retest)

**Report** (bug 5 of the 2026-12-05 round): "I cannot select an allied fleet; this blocks me
from merging with that fleet."

**How the original selects and merges.** Everything happens on the system screen's radar
(`../src/svpick2.c:83`, `system_view_click`). A left click on a fleet marker is
`system_view_pick_radar_fleet` (0x21CB0, `../src/wip/svpicwip.c:68`, checked in unicorn:
`src/wip/equiv.csv`). With an own fleet in the fleet window (mode 2, the command fleet when
the screen opens) the window's fleet - or the selected part of it - *follows* the clicked
fleet (`fleet_hold`, `../src/svpick2.c:151-160`); when it reaches it, `fleet_meet` merges two
fleets of the same side, up to 25 ships (`../src/fltmeet.c:52-63`). With the window empty
(a right click in the radar) the clicked fleet becomes the window's fleet: mode 2 for side 0
(it can then be sent to a planet, split, or sent to another fleet), mode 4 for any other side
(view only) (`../src/svpick2.c:142-149`).

**Cause.** The radar positions of the fleets are relative to the radar's centre: the layout
writes `rx + slot`, `ry + 4` of the planet (`../src/svdraw3.c:105-125`), so every fleet left of
the centre or above it has a negative x or y. The original takes them with a signed shift
(`(short)(f->x >> 16)`, 0x21CED `sar edx, 0x10` / `movsx edx, dx`), the same one
`radar_draw_fleets` draws the marker with (`../src/svdraw4.c:69`). The port's
`system_view_pick_radar_fleet` (`game_system.c`) shifted them **unsigned**
(`(int)((unsigned)f->x >> 16)`), so a negative coordinate became 65xxx and the marker could
never be hit. The click then fell through to the radar's empty space
(`fleet_grid_clear(1)`): instead of the allied fleet being selected (or the command fleet
flying to it and merging), the command fleet was de-activated. Fleets right of and below the
centre worked, which is why it looked like "some fleets cannot be selected". The self-test of
this click (`game_selftest.c`, "a click on a radar fleet keeps that fleet") computed the marker
the same unsigned way and used a fleet at positive coordinates, so it could not see it.

**Fix.** `game_system.c` `system_view_pick_radar_fleet`: `x = (short)(f->x >> 16)`,
`y = (short)(f->y >> 16)` as the original. Two related fixes on the same path:
- `radar_draw_fleet`: the colour of the *selected own* fleet is `dat_0b330c[sv_window_mode]`
  (`../src/svradar.c:81`; the image's table at 0x0B330C is `02 0A 0E 0E 0A`, so 0x0E for a
  commanded fleet); the port used the side table's 0x0A. New `SC3_RADAR_FLEET_MODE_VA`.
- `game_fleet.c` `fleet_duplicate` and `fleet_split_race`: `fleet_create` grows a full array
  by 32 with `realloc`, after which the original's `src` / `f` (`../src/fleetdup.c:34`,
  `../src/ship.c:97`) point into the freed block (DOS left it intact). The port now takes the
  fleet again after the call. This is the split of the fleet window
  (`fleet_split_by_selection` -> `fleet_duplicate`) and a race joining a side
  (`race_set_class` -> `fleet_split_race`) when every slot is in use (the tester's game has 128).

**Verified.** Headless harness (`build/port386/pb3/fleet/h/main_f.c`, a copy of `main.c` with
a scripted hand on the system screen): `STAR013.SAV` loaded, the command fleet (20 ships) put
next to the side-0 fleet 2 (race 17, 5 ships) in system 85, whose radar position is (-80, 26).
Before the fix a left click on fleet 2 de-activated the command fleet (window fleet -1, mode 0)
and nothing merged; after it the same click sent fleet 0 to it and the fleets merged at once
(25 ships, fleet 2 gone), and the other way (right click, left click on fleet 2: window fleet 2,
mode 2; then a click on fleet 0) merged too. Fleets at positive radar positions (new game,
system 61; STAR013 systems 69 and 33) merged before and after. The same two runs under
ASan/UBSan report nothing on this path (the three reports they print are older: the load
list's `draw_text_shadowed` of an old save's header name, `game_savedlg.c:522`, and the
documented 13th entry of `game_colony.c:570`). New self-tests: a fleet left of / above the
radar centre is picked by a click on its marker (`test_system`); `fleet_duplicate` of a full
array copies the fleet from the moved array (`test_fleet`). Every self-test run alone
(`SC3_ONLY_TEST`) gives the same failures as `main` (+7 checks, 0 new failures).

**Player's retest.** On the system screen, click an allied (side 0) fleet that sits left of or
above the radar's centre: with the command fleet active it flies to it and the two merge (up to
25 ships); after a right click in the radar the same click shows that fleet in the window.
Fleets of other sides (e.g. the not-yet-League races, side 1) are shown but cannot be merged -
the original merges only fleets of the same side (`../src/fltmeet.c:52`) and opens the race's
conversation instead.

---

## A15. The races' animations loop endlessly in a conversation (fixed)

**Report** (Win32 build of `main` cd14bd6): "During conversations with races part of their
animations loop endlessly; only a forced skip of that dialogue loop helps."

**Cause - the end of a `.Q` clip.**  The original's `q_movie_render_frame` rewinds every movie
at its end chunk (op 0xFFFF): a streamed file to the header's loop offset (`../src/qmovie.c:
512-517`), a file read in 32 KB blocks (`:192`) to 0x8000 (`:361-368`) - and sets `q_frame_no`
to **0** and returns.  That 0 is how the callers learn the clip is over: `dialog_clip_frame`
returns `q_frame_no > 0` (`../src/dlgclip.c:192`), so `dialog_clip_play` (`:127-146`) plays a
clip exactly once.  The port modelled the loop as a port-only flag instead: `dialog_clip_play`
set `mv.loop = 1` (`game_movie.c:754` of cd14bd6), and `game_movie_render_frame`
(`game_movie.c:315-321, 375-380`) then jumped to the loop offset and *went on decoding* - the
frame count never reached 0, so `dialog_clip_play` returned only on `poll_event()`, i.e. a key
or a click.  Every dialogue clip is a streamed `.Q` whose loop offset is 0x320 (all 490
distinct clips of the table and of the slots), so every clip played through `dialog_clip_play`
repeated for ever:

- the pose change of a head (`dialog_say_line`, `game_dialog.c:1265-1280` =
  `../src/dlgeng.c:226-235`; the table has 50 such transition clips) - the "part of the
  animation" that loops,
- the idle clip of a line said without voice (`game_dialog.c:1410-1430` =
  `../src/dlgeng.c:280-305`),
- the slots' scripted clips (`game_dialog_slots.c`: 0x262, 0x20D/0x206/0x207,
  0x1D0/0x1CE/0x1D2/0x1CF, 0xA6/0xA7, 0xE4/0xCF = `../src/dlg04.c:123`, `dlg24.c:78-82`,
  `dlg22.c:81-92`, `dlg08.c:83-85`, `dlg10.c:125-127`).

Two more effects of the same model:

- A clip opened by `dialog_clip_open` (no flag) stopped at its end and stayed there.  The
  spoken line's loop (`game_dialog.c:1386-1398` = `../src/dlgeng.c:263-271`) and the answer
  list's idle head (`game_dialog.c:910-926` = `../src/wip/dlglist.c:120-133`) pick a clip at
  random again when one ends, and `dialog_clip_open` does not reopen the clip that is open -
  so when the pick repeated it, the head froze on its last frame for the rest of the line; the
  original plays it again from the loop point.
- `dialog_clip_play`/`_open`/`_reopen` had lost the original's `dialog_nested` guards
  (`../src/dlgclip.c:131, 149, 159`).  In a nested conversation (the ICOM,
  `dialog_run_nested`) `dialog_clip_frame` answers 1 without a frame, so a `dialog_clip_play`
  there spun until a key.

The voice path changed in e90200c (render thread, deferred EOS, voice generations, four-deep
queue) is **not** the cause: the line's loop ends on `AIL_sample_status(h) & 4`, which is
`sc3_mixer_playing(s->voice)` (`game_audio_ail.c`, `ail_sample_status_body`) and clears the
moment the mixer voice stops (`voice_advance` in `sc3_mixer.c`: no filled buffer -> inactive)
- independent of the deferred end-of-sample, of the generation check and of `poll`; the Win32
render thread (`sc3_platform_win32.c`, `win_audio_thread`) drains the queue on its own.

**Second, smaller cause - no sound device.**  With no device (the null backend; a Win32 run
whose `waveOutOpen` fails) `voice_available` is still 1 and lines are "spoken" through the
mixer pump, which played a fixed 20 ms per refill (`audio_pump_once`).  The line's loop refills
once per clip frame (~100 ms), so a line lasted 5.5 times its length: race 10 node 0 (22.5 s of
audio) kept the head talking for 123 s of the clock.

**Fix.**
- `game_movie.c`: `movie_end_of_stream` does what the original's end chunk does - rewind (to
  0x8000 for a blocked file: header +0x12 = 0x8000 and +0x16 non-zero; else to the loop offset
  +0x0C), frame count 0, return 0.  The `mv.loop` flag is gone.  (The port sees the end chunk
  one call after the last frame, so that call returns 0 without a frame; the last frame was
  shown by the call before - same frames and same waits as the original.)  The message and
  start-up movies are unaffected: their callers stop on that 0 and close the movie.
- `game_movie.c`: the three `dialog_nested` guards of `../src/dlgclip.c`.
- `game_audio.c`: without a device `audio_pump_once` pumps what the game clock moved since the
  last pump (at least 20 ms, as before, so a loop that does not move the clock still ends; at
  most 250 ms).  `AUDIO-SOURCES.md` deviation 4 says so.

**Verified.**
- New check in `test_dialog` (`game_selftest.c`, "a clip plays once and ends by itself"), with
  a pump that never presses a key: on cd14bd6 it fails 6 checks - `dialog_clip_play` on the
  Humans' idle clip ran 1000 frames and ended only on the test's simulated click, the same clip
  kept open played 8 frames and then 0 (frame count stuck at 9), the nested
  `dialog_clip_play` spun until the click; with the fix all pass (8 frames, 8 again from the
  loop point, frame count 0 at the end, nested returns at once).
- `build/port386/pb3/dlg/tools/cliploop.c` (links the build's `libsc3_core.a`): every distinct
  clip of `dialog_clip_table` plus the scripted ones (490; one file missing) through
  `dialog_clip_play` with a pump that never presses a key - cd14bd6: **490 of 490 still
  playing after 600 frames**, each ended only by the tool's click (274 idle/transition, 207
  speech, 9 scripted); fixed: **490 of 490 end by themselves**.  Under ASan/UBSan: no report
  (run in two parts - i386 ASan under qemu runs out of address space after ~950 clip loads).
- `tools/voiceline.c` (null backend, no device, race 10 nodes 0-2, pump that never presses):
  the lines end; 22.5 / 28.1 / 11.2 s of audio take 22.6 / 28.0 / 11.2 s of the clock (were
  123 / 154 / 61 s), the head runs 226 / 280 / 112 clip frames through the clip's loop point.
- Self-tests (`SC3_ROOT` = a private copy of the game dir): the same failures as cd14bd6 in
  every segment (asset path, file and sound-bank checks: the environment), except the new check,
  which fails on cd14bd6 and passes here.  The suite segfaults in this environment at the same
  places with and without the fix (after `colony view`; run from `test_colony_view`, after
  `story`) - pre-existing, also seen by the other agents.  `test_sprites,test_text_database,
  test_dialog,test_movie` under ASan/UBSan: clean.  Not verified here: the Win32 build itself.

**The player should retest** (Win32): conversations where a head changes its pose (gets angry,
turns) - the transition must play once and the conversation go on without a click; a spoken
line - the head keeps moving to the end of the line and stops when the voice stops; the answer
list - the idle animation repeats every ~2.5 s; text-only lines (voice off) - the idle clip plays
once, then the line waits for its timer.  Also note: `portable_docs/STATUS.md:1282-1290` says the
`.Q` header's +0x0C "is not a loop point" - it is, for a streamed file (all dialogue clips); the
start-up movies are blocked files, whose loop point is 0x8000 (`../src/qmovie.c:192, 361-368`),
and their chain ended because the original's callers stop on the frame count 0.

---

## A16. "The melodies overlap each other - a cacophony" (fixed 2026-12-05, needs a player's retest)

**Report** (tester, Windows Release build of `main` cd14bd6): the melodies now
play over each other, a cacophony.

**Cause.**  Not the sequencer and not the driver: an end-of-sample callback
that hit the music's slot.  `sample_eos_callback` (`game_audio.c`, the original
`../src/sndvol.c:63`) looks for the slot whose `handle` equals the sample handle
that ended, *of any kind* - in the original that is safe, because AIL's handles
are pointers: an HSAMPLE points into the DIG driver's sample array, an
HSEQUENCE into the MDI driver's sequence array (`AIL_allocate_sequence_handle`
0x83480 returns `seq_array + i * 0x718`), so a sample's handle can only be its
own slot's.  The port's handles are small numbers from two separate pools
(samples 1..16, sequences 1..8, `game_audio_ail.c`).  The menu music is the
first slot the game ever fills (`../src/gamemain.c:67`, track 0x19 = 25, sequence
1); the first sound effect that ends with sample handle 1 - in a headless New
Game 0.1 s after the music started - matched the music's slot first: the slot
lost its handle and went to state 4 ("stopped") while sequence 1 played on in
the engine.  From then on `music_start`'s `music_stop(-2)` (`../src/musstart.c`)
found no playing slot to stop, so every new track (conversation, battle, menu)
was started on sequence 2 *on top of* the orphaned menu theme, and further
collisions orphaned more (3 sequences at once in a 30 s monkey run).  Two or
three XMIDI sequences on one OPL2 share its 16 MIDI channels and 9 voices:
besides the two melodies, each sequence's program changes, volumes and bends
retune the other's notes and they steal each other's voices - which is also the
"less authentic" sound of A17.  A side effect: the effect's own slot kept state
3 with a handle already released, so a later `play_sfx` of that effect or an
`sfx_stop(-1/-2)` stopped whatever sound had been given that handle since.

**Fix.**  `sample_eos_callback` matches only slots of kind 2 (samples), which
restores the original's uniqueness of handles (`game_audio.c`).

**How verified (no player).**
* Headless New Game with random input (`--play --menu-choice 1 --monkey 7
  --frames 30000`), the run log now names every track start/stop with the
  number of sequences playing: `main` - "track 25 starts (sequence 1, 1
  playing)", then "track 25 starts (sequence 2, 2 playing)" with no stop between,
  2..3 sequences from then on; fixed - 25 starts, every one "sequence 1, 1
  playing", each after a stop of the previous track.
* The real mixer pull path with the OPL3 running and the register log
  (`build/port386/pb3/music/h/mtest.c`: menu track, one effect, track 5, track
  30): `main` keeps 2 sequences playing and 5-6 OPL channels keyed after the
  first effect ended; fixed - 1 sequence, 2-3 channels (one track), and every
  `music_stop` leaves no channel keyed (all notes off through the driver).
* Same harness, without effects: fade (`music_set_sequence_volume(-2, 0, 2000)`
  as `sub_013cb0`), stop + start (conversation), the same track asked again
  (`melee_play_menu_music` keeps it), another track (battle), `music_enable`
  0/1 - always one sequence, clean note-offs.  Save/load call no music function
  (`../src/gwfile.c` only declares one); screens go through
  `melee_play_menu_music` as in `../src/iface.c:252`.
* Self test (`test_audio`): a track in a slot before an effect's, the effect
  ends, the music's slot still holds its sequence and the effect's slot is
  closed, and the next track leaves exactly one sequence playing.  The effect
  part needs the sound bank in the game directory (like the other bank checks,
  it is skipped where STAR001.VOC is not found); with the bank linked in it
  fails without the fix (all three checks: the slot lost its handle, the
  effect's slot stayed "playing", 2 sequences) and passes with it.  Full suite
  (linux/386, RelWithDebInfo): without the bank 3083 checks, the same 34
  environment failures as `main`; with it 3155 checks, 5 failures (8 without
  the fix).

**For the player:** play as before - menu, galaxy, a conversation, a battle,
back - and listen for two tunes at once.  `sc3_portable.log` now has a line
per track ("music: track N starts (sequence H, K playing)" / "... stops");
K must always be 1 and H always 1.  The first line also names the music driver
MDI.INI chose.

---

## A17. "The OPL3 emulation sounds less authentic than before" (partly fixed 2026-12-05, needs a player's retest)

**Report:** the sound of the OPL emulation got worse, "the authenticity is
gone" - against the offline WAV renders the port played until 2026-12-05 (A3.3).

**Causes found.**
1. **A16.**  Until the first effect ended there was one track; after it, two
   or three sequences on one OPL2 retuning and stealing each other's channels
   and voices - wrong instruments and missing notes, not a matter of the
   emulator.  Fixed with A16.
2. **The downsampling filter was steeper than it needs to be.**  The chip runs
   at 49 716 Hz and is filtered down to the mixer's 22 050 Hz; the 64-tap filter
   cut at 0.43 of the output rate was -2.6 dB at 9 kHz and -12 dB at 10 kHz.
   Measured on 30 s of tracks 22 and 29 (energy per band relative to 0-2 kHz):
   the chip's own output has -41/-37 dB at 9-10 kHz and -40/-37 dB at 10-11 kHz,
   the port had -47/-43 and -58/-56.  Now 256 taps at 0.47: flat to 10 kHz
   (-0.15 dB), -3 dB at 10.3 kHz, -75 dB from 11 025 Hz (no aliasing); the same
   bands come out at -41/-37 and -45/-43 dB (`game_music.c`).

**Checked and found right** (with the shipped MDI.INI):
* the driver: `SBLASTER.MDI` (Sound Blaster, OPL2, the Fat Man GM timbres of
  `SAMPLE.AD`) - the same driver the old WAVs were rendered with; it sets
  waveform-select (reg 01 = 20h) and BD = C0h at its init, as on DOS;
* the chip clock 49 716 Hz; one chip sample at a time, every 120 Hz service and
  every register write at its own chip sample (no per-buffer batching; writes
  spaced 2 samples, ~40 us, as a real write with the driver's delays ~26 us);
* the tempo: the 120 Hz service of the mixer's sample clock (the PIT gave
  120.0016 Hz); SBLASTER.MDI asks for no timer of its own (no 0x302 calls);
* level and DC: no clipping (track 29 peaks at 10 000 of 32 767 before the
  mixer's centre-pan halving), DC -50 (-56 dBFS), inaudible.

**What differs from the old WAVs, and why the new is the right one:** the old
harness (A3.4) used a bend range of 12 instead of AIL's 2, parsed stale bytes
as extra MIDI messages, never sent the initial controllers and shut the driver
down after loading the timbres; the new register stream equals the retail
code's (A3.4).  Its sound was also brighter for a wrong reason: a 2-tap box to
24 858 Hz and nearest-neighbour resampling to 22 050 Hz folded the chip's
band above 11 kHz back into 6-11 kHz as aliasing (+2..+9 dB there against the
chip's own output).

**Still open (a matter of design, not fixed here):**
* the device runs at 22 050 Hz mono, so the chip's band above 11 kHz - in these
  tracks -31..-36 dB relative to 0-2 kHz, as strong as 6-8 kHz - cannot be
  carried; a DOS card (analog FM out) or DOSBox (OPL at 48/49.7 kHz) plays it.
  Carrying it needs the device at 44.1/48 kHz *and* a proper interpolator for the
  22 050 Hz samples in `sc3_mixer.c` (its nearest neighbour would add images
  to every effect and spoken line); not attempted in this round;
* stereo: with OPL3.MDI or SBPRO2.MDI named in MDI.INI the chip's left/right
  pan is mixed to mono (the mixer and the device are mono);
* OPL2 vs OPL3: Nuked emulates the YMF262 (OPL3), as on a Sound Blaster Pro 2 /
  16; an original Sound Blaster's OPL2 (YM3812 + YM3014 floating-point DAC)
  has its own low-level grit that no OPL3 emulation reproduces;
* the music level relative to the effects is the chip's against the DAC's, as
  on the card's mixer at equal settings; the volume screen changes it.

**For the player:** after the A16 fix, compare again; if it is still "not the
same", say against what (the old port build, DOSBox, a real card, which card) -
and send `sc3_portable.log`: its first lines name the driver MDI.INI chose.

---

## A18. Crash reading a researched artifact's description

**Fixed 2026-12-05.**  The crash report: `artifact_examine_effects`
(`game_artverbs.c:1293`) -> `snprintf` -> `strnlen` reading 0x000A7070.

**Cause:** the effect table at 0x0B5A18 (`../src/artverb.h:37`, `struct effect`:
object, race, `value`) keeps in `value` the *image address* of the text ("much
larger crew compartment" at 0x0A7070 for the effect of object 115, race 19).  The
original passes it as `%s` (`../src/artverb2.c:451`) because its image is mapped
at that address; the port passed the raw address.  All 20 entries are such
addresses (0x0A6FA0 .. 0x0A70F8).

**Fix:** the value goes through `art_str` (the module's own VA -> host string
binding); a missing race name or text prints as "".

**Audit of the same class** (a field of an image table that holds an image address,
used as a pointer): `game_artverbs.c` - only this one (the texts are bound
through `art_str`, the race names through `race_name`, the verb addresses are
looked up in `art_verbs[]`); `game_orbit.c` / `game_orbit_dialogs.c` - the
object's tip (+0x0E) and the slider labels and template tips are image addresses
but only reach `gui_tip_string`, which translates them; the dialogs' titles are
relocated at bind time; the 76 label records of the nine dialog templates have no
text pointer (checked in the image); `game_colony*.c` - the facility labels go
through `world_at`, the other tables hold no pointers.  **The opposite case was
found:** `orbit_dig_tip` / `orbit_colony_tip` are `char *` variables *of the
image* (0x0B0D88 -> "Dig", 0x0B0D8C -> "Colony") that the port declared as private
C globals and never set, so the panel's dig and colony widgets and the dialogs'
colony/dig slots had no tooltip; `orbit_init` now reads both addresses from the
image and translates them.

**Verified:** the harness runs "Examine" on the researched object 116 (race 22 met):
`main` dies with SIGSEGV there, the fix composes "This Precursor arfifact enables
the production of Spathi ships with a higher maximum thrust." (the typo is the
original's).  Under ASan/UBSan the whole harness run is clean.  **Player's retest:**
read the description of a researched artifact.

---

## A19. ICOM comes on the line about Janus-8, but the window is empty (fixed)

**Report.** "The alarm message from Janus-8 by ICOM is not displayed (ICOM comes on
the line, but it is empty)."  Log: every `story event 0x0105A0` is followed by
`conversation: race 11, node 0xD14`.

**Cause.** Node 0xD14's text is dynamic text `sub_05a810`, which returns the
buffer `dat_0e5750` "as it stands" (`../src/dlg11.c:79-82`).  The line in it is
composed by the raid's arrive handler: `sprintf(dat_0e5750, "Sir, we've received
%sdistress call from the Mycon on %s.", ...)` (`../src/story.c:222`), which the
port does into the image's buffer at 0x0E5750 (`game_story.c` `sub_010660`).  The
port's slot 11 kept its own `static char slot11_buffer[1024]` instead
(`game_dialog_slots.c:5238`), which nobody but slot 11 writes - so `sub_05a810`
handed the dialogue an empty string, and ICOM spoke an empty line every ten days.
(ICOM's lines are always drawn as text - `race_dialog_start` sets
`dialog_text_only = 1` for race 11, `../src/dlgeng.c:114-127` - and voice record
3348 is empty, so nothing else could show the line.)
`--dialog --race 11 --index 3348` on the unfixed build prints node 3348 with an
empty text.

**Fix.** Slot 11's buffer is the image's 0x0E5750 (0xC0 bytes, `slot11_buffer` is
now `slot11_text_buffer()` over it), as in the original, where the slot's own
formatters (`sub_05a7b0`, `sub_05a870`, `sub_05a8a0`), the artifact verb
(`../src/artverb2.c:451`) and the story share one buffer.  The two `sprintf`s are
bounded by 0xC0; the longest line the slot builds (all ten races unmet) is 147
bytes.

**Verified.** Self-test `test_story`: after `sub_010660` composes the distress
line, `dialog_node_text(0xD14)` returns exactly that line (new check; passes, also
under ASan).

**For the player.** Wait for (or provoke) a Mycon raid: ICOM must say "Sir, we've
received [another ]distress call from the Mycon on Janus-8." (or the planet hit).

---

## A20. No victory ditty after a won fight (round 3, bug 11)

**Report.** "The anthem does not play after a victory over an enemy ship - the
anthem is the sound effect of whichever race won."

**Cause - the ship-state word was one byte early.**  The original reads a ship's
16-bit state as one word at +0x17, over `flags` and `flags2`
(`../src/mship.h:132`: `#define SHIP_STATE(s) (*(unsigned short *)&(s)->flags)`).
The port defined it over `keys` (+0x16) and `flags` (+0x17)
(`game_melee_battle.h`, `SHIP_STATE`), so every bit of the high byte was read
from the wrong field.  The ditty is one of them: `ship_start_explosion` marks
the surviving ship with `other->owner->flags2 |= 2` (`../src/mship4.c:115`),
and the loser's first `ship_death_sequence` plays the marked ship's `death_sfx`
- its race's victory ditty, e.g. 0xED8 for class 1, 2.88 s - and keeps the
round going for it, `life = ditty_ms * 25 / 1000 + 12` (`../src/mship4.c:77-84`).
The port's test `SHIP_STATE(p->owner) & 0x200` read `flags & 2` (always 0: the
low five bits of `flags` are cleared every frame), so the ditty never played
and the round ended 13 frames after the explosion.

**The same macro broke more than the ditty** (all fixed by the same line,
worth a retest under A6): the thrust state 0xC0 that `ship_apply_thrust`
returns was stored into `keys` and lost with every frame's new keys (the
original keeps it in `flags`, and the planet and the collisions clear it there:
`game_melee_w_050.c:223`, `game_melee_collide.c:473`); the planet's pull 0x100
(`sub_050550` sets `flags2 |= 1`, `../src/wip/w5055wip.c:55`) - which lets a
ship pulled by a planet exceed its top speed (`ship_apply_thrust`, `n2 <=
0x1FA4`) - was never seen; the keys of the frame (`flags & 0x1F`, copied at
the start of `ship_update_movement`, `../src/mship2.c:166`) were read live from
`keys`; and `sub_04f500`'s flag 0x800 (`flags2 |= 8`) was never seen.  A
seeded `--melee --autoplay 3000 --fleet 2 --seed 1234` fight now runs 2762
frames instead of 2119 (portable_docs quotes 2119; that number changes).

**Fix.** `SHIP_STATE` is the word over `flags`/`flags2`, with a static assert
that the two bytes are adjacent (`game_melee_battle.h`).  `test_melee` pins
the layout (0x200 is `flags2` bit 1, the low byte is `flags`) and the chain:
`ship_start_explosion` marks the other ship, `ship_death_sequence` asks for
its `death_sfx` and waits `ditty frames + 12`.

**Verified.** Code-read against `../src/mship.h`, `mship2.c`, `mship4.c`;
the new self-test checks.  **Retest:** win a fight (campaign and HyperMelee):
the winner's race ditty plays after the enemy ship explodes, and the next ship
comes in after it.  Also watch the flight near a planet (the slingshot).

---

## A21 (= A1). The Kessari quadrant turns far too fast (round 3, bug 12)

**Report.** "The bug with the very fast rotation of the galaxy on the Kessari
quadrant screen is still there."

**Cause - the interface loop had no pace.**  The map turns one degree per pass
of the interface loop (`galaxy_map_update`, `../src/galdraw.c:68` =
`game_galaxy.c:1086`).  The original's loop (`../src/iface.c:321-361`) has no
wait of its own and nothing under it waits: `ui_get_event`
(`../src/uievent.c:135`) polls, `draw_end` presents (`present_screen_cursor`,
no vertical-retrace wait anywhere in SC3.EXE - there is no `in` from 0x3DA).
Its pace was the cost of a pass on a DOS PC, mostly `draw_end` copying the
redrawn 640x480 screen into video memory: one pass, one picture.  The port's
pass costs microseconds and its pump (`main.c`, `play_pump_frame`) only
*presents* every 16 ms - it does not hold the loop - so the tester's Windows
build ran 11 825 038 passes in 2384 s (his log): ~4960 passes and degrees a
second, 14 turns a second.  KNOWN-ISSUES A1 assumed "one pass per
PLAY_FRAME_MS"; that was never true.

**Fix.** PORT-ONLY `interface_loop_set_pace(fn)` (`game_iface.c`): the loop
calls the embedder's hook at the end of every pass; a window run installs
`play_pace_pass` (`main.c`), which waits until the pump's next frame is due, so
every pass presents exactly one frame - the original's shape - at the present
rate (PLAY_FRAME_MS = 16 ms): ~60 degrees a second, a turn in ~6 s.  A pass
that already took a frame (a conversation, a load) does not wait.  Headless
runs install nothing (their clock is the null backend's and the scripted
playthrough's cadence is pinned), so they are unchanged.

**Measured** (a copy of `main.c` with a real-clock null backend,
`build/port386/pb3/battle/harness/main_r.c`, New Game -> galaxy map, 42 s each,
under qemu i386 emulation): without the pace 414 passes and 414 degrees a
second (a turn in 0.87 s; natively the tester's ~4960/s); with it 47.5 passes
and 47.4 degrees a second (a turn in 7.6 s; the emulated pass itself costs
4-10 ms, natively ~60/s, a turn in ~6 s).  `test_interface_events` pins that
every pass ends with the pace and the map turns one degree a pass.

**What is not settled:** the original's absolute speed is the DOS machine's
(a 486 with a VLB card ~20 passes/s, a Pentium ~40-70); 62.5 passes/s matches a
fast period PC and DOSBox at high cycles.  **Retest:** the quadrant should turn
about once in 6 s; other screens' per-pass animation (system screen, colony
view) are paced the same way now and should look unchanged or calmer; the CPU
load of the game in the galaxy map drops.

---

## A22. The engine trail does not come out of the ship's stern (round 3, bug 13)

**Report.** "During a battle the engine trail ('exhaust') of a ship possibly
does not come out at quite the right coordinates."

**The trail itself matches the original exactly**: `ship_ion_trail`
(`game_melee_ship.c`) = `../src/mship2.c:47-79` (a class-1 pixel at the ship's
`old` position moved `entity_sprite_bottom_offset` units along `facing + 0x80`,
colour 0x12 fading to 0x1E), `entity_sprite_bottom_offset` = `../src/mentity4.c`
(`(f->y - 0xF0 + f->h) * 0x2BDC1 >> 16`), and both renderers draw class 1 on the
projected point (`../src/wip/mrendwip.c`, `../src/wip/misowp2.c`).

**Cause - the hull was drawn in the wrong place.**  `melee_blit_sprite_scaled`
(0x410A0, not reconstructed; `Tools/rebuild/disasm.py 410A0`) places a frame by
its hot spot: a frame's `x`/`y` are where the picture sits on a 640x480 screen
whose centre (0x140, 0xF0) is the object's point, so the top left is `x +
(f->x - 0x140) * scale >> 8`, `y + (f->y - 0xF0) * scale >> 8` (0x410DC-0x41149;
`scale = num * 256 / den`).  The game's ship pictures are cut around that point
(STAR004.PIC record 0: x 279, y 192, 80x92).  The port's blit put the frame's
top left on the point, so every hull, shot and explosion of both battle views
was drawn about half its size down and to the right of where it is (that
picture: 41x48 pixels off at zoom 100, 10x12 at zoom 25; the pictures' own
centres also differ from the hot spot by up to ~15 pixels per facing),
while the trail pixels and the lasers (classes 1 and 2) are drawn on the true
point and the collisions use the hot-spot rectangle (`entity_get_sprite_rect`,
`f->x - 0x140`): the exhaust came out beside the hull instead of its stern, and
hits looked off the drawn hulls.  The same blit draws the
fleet screen's ship tiles (`fleet_draw_ship_slot`), which were likewise shifted
half a tile down-right of their slots - a candidate for A6's "tile placement".

**Fix.** `melee_blit_sprite_scaled` (`game_melee_view.c`) follows the original:
the hot-spot placement, the extent `(w - 1) * scale >> 8`, frames one pixel wide
or high not drawn, the 8.8 source step with its count-down fraction, the
first-visible-pixel skip after clipping; transparent 0xFF and the flash colour
as before.  The port clips both edges (the original clips the right/bottom edge
only when the left/top one was not, and writes past the clip otherwise).

**Verified.** Disassembly read; a whole drawn battle (`--melee --loop --fleet 2
--seed 1234`, 2733 frames, the 3D view) and a flat-view one under
AddressSanitizer without a report; headless dumps: a battle frame
(`--melee --scenario 0 --steps 80 --dump`) and the 25 fleet tiles drawn at
their slots (`harness/main_f.c`, `fl_b0.png` vs `fl_b.png`: before, each slot's
point is the tile's top-left corner; after, it is under the tile's centre).
**Retest:** in a battle (both F5/F6 views, several zooms) the trail should
stream from the stern of a thrusting ship; shots should leave from the hull;
the fleet/launch screens' ship tiles should sit inside their slot boxes.

---

## A23. Skipping a movie or a dialogue line with the left mouse button does not always work (round 4, bug 1)

**Report.** "Skipping dialogues or cutscenes with the left mouse button does not
always work."

**How the original skips.**  Every skip is `poll_event` (`../src/pcxshot.c:43-65`):
a key is handed back, a left button *held at that moment* (int 33h AX=3, a level -
`mouse_get_state`, `../src/mousedrw.c:135-177`) becomes an ungot space, a right one
an Esc.  The movies test it once per frame (`../src/msgshow.c:97`), a spoken line
once per frame of the talking head (`../src/dlgeng.c:256-271`), `voice_play`
before a line starts (`../src/sndvoice.c:22`), `voice_play_blocking` once per
refill (`../src/sndvol.c:35`), the idle clips once per clip frame
(`../src/dlgclip.c:136-141`).  The port's `poll_event` (`game_input.c:733-763`) is
the same; the click is lost before it gets there.

**Cause 1 - the audio wait polled the window into a throwaway input.**
`audio_pump_once` (`game_audio.c:914-922` on `main`), the port's wait of
`voice_stream_refill`, `voice_stream_feed` and `voice_play_blocking`'s tail, called
the backend's `poll(&dummy)` with a local `sc3_input`.  The win32 backend dispatches
*every* queued window message in `poll` (`sc3_platform_win32.c:247-270`, `win_poll`), so a
WM_LBUTTONDOWN / WM_KEYDOWN that came in while the game was in such a wait went into
`dummy` and was gone.  Those waits are most of the time of exactly the screens the
player skips: a spoken line calls `voice_stream_refill` - and with a full queue the
wait - right after each clip frame, i.e. after the frame's sleep in which the click
most likely arrived (`game_dialog.c:1374-1398`); a voiced movie (`game_movie.c:374`
-> `voice_stream_feed`) waits there for a free buffer for nearly the whole frame.
A lost *release* was worse: the button then stayed down in the game's input until
the next click (every `poll_event` skipped by itself, `mouse_wait_release` and the
interface waited for another click).  Keys typed in those waits were lost the same
way.

**Cause 2 - a click shorter than one frame left no trace.**  The backends keep the
buttons as a level (`in->mouse_buttons`), and `input_frame` copies it once per pump.
A press and its release that both arrive between two pumps (a quick click, a
touchpad tap, a pump 70-100 ms apart in a clip loop) set and cleared the bit inside
one `PeekMessage` loop, and the game never saw the button down.

**Also (win32):** the window did not capture the mouse while a button was held, so a
button let go outside the window stayed down (the same "stuck" state as above).

**Fix.**
- `game_audio.c` `audio_pump_once`: with a device it calls `sc3_mixer_dispatch()`
  (the only sound duty of the backend's `poll` since the render moved to the audio
  thread, AUDIO-SOURCES deviation 7) and sleeps 2 ms; it no longer polls the window.
  The messages stay queued for the game's own pump (`poll_event`'s).
- `sc3_input.mouse_pressed` (`include/sc3/sc3_input.h`): the backends (win32, SDL3)
  set the bit of every button that goes down; `input_frame` reports
  `mouse_buttons | mouse_pressed` for that frame and clears it, so a click released
  before the frame is down for exactly one frame and up on the next (PORT-ONLY:
  int 33h showed the button down as long as it was held; the port only learns of a
  click from messages).
- win32: `SetCapture` on a button press, `ReleaseCapture` when all are up,
  `WM_CAPTURECHANGED` (another window took the mouse) clears the buttons.
- `portable_docs/AUDIO-SOURCES.md` deviation 4 says the wait must not poll.

**Verified.** Code-read against `../src/pcxshot.c`, `msgshow.c`, `dlgeng.c`,
`dlgclip.c`, `sndvol.c`, `sndvoice.c`, `mousedrw.c`.  New self-tests:
`test_input` (+8: a press and release in one batch is down for one frame, then up;
`poll_event` turns such a tap into the space and does not skip twice);
`test_audio_input_wait` (new, 7 checks: a backend with a device that never frees a
buffer - every backend poll during `voice_play_blocking` is the game's pump, and a
click the window queued for the third poll skips the line).  On the code of `main`
the same checks fail (the tap is not seen; the line's polls come from the audio
wait and the click is lost), with the fix they pass.  Full self-test run (each test
alone, Debug linux/386): 3631 checks, the same 30 environment failures as `main`
(3610 checks, 30).  ASan/UBSan: `test_input`, `test_audio_input_wait`,
`test_melee_launch_round`, `test_dialog`, `test_movie`, `test_melee_hm` and a
4000-frame headless `--play --monkey 11` run are clean.  The mingw Win32 build (win32 +
SDL3 backends) compiles without new warnings.  The Windows build itself could not be
run here.

**Retest (Windows):** skip the start-up movies, the story's message movies and
the spoken dialogue lines with a single quick left click (also a touchpad tap) - each
click should skip once; a click while a line is being spoken must not be ignored.
Also: press the left button in the window, drag outside, release - the game must not
keep skipping afterwards.

---

---

## A24. The labels go black in the fuel view of the Kessari quadrant (fixed)

**Report.** "On the Kessari Quadrant screen, when we want to fly to another star system, the
'allowed distance estimation' mode starts - at that moment all the widgets are filled with
black, so the widgets are not shown."

**What the "widgets" are.** The first left click on the map freezes it and opens the fuel view
(`paused`, 0x0B2F32; `../src/wip/galevwip.c:164-169`): the range circles, the stars coloured by
the fuel a flight costs, the route line to the pointer with its "NNN PARSECS" label. Every
star label with icons (name, colonies, ships, artifact, RU - the boxed panels) is drawn as in
the running map and then *tinted* by the fuel state: `sub_015450(x, right, y, bottom, 0x60 /
0x50 / 0x40)` (`../src/wip/galinwip.c:131-132`), which maps every pixel of the panel through the
flat grey table 0x0E0580 and adds the tint (`../src/uishade2.c:51-73`). In the DOS game the
Helios panel turns green with its icons and name still readable
(`build/port386/pb4/galaxy/orig/dos_fuel.png`, taken with `emu/dbx`); in the port it was a solid
dark box (`ev_base/gh_01_fuel.png`, `gh_02_target.png`).

**Cause.** Only `galaxy_map_open` builds that table: `sub_015360(); sub_015040(0xFF, 0xFF);` right
after the screen's palette is read (`../src/galmap4.c:103-104`). The port's `galaxy_map_open`
(`game_galaxy.c:939`) left both calls out, so `shade_flat[]` (`game_uishade.c:186`) stayed all
zeros and every pixel of every tinted panel became 0 + 0x40/0x50/0x60 - one flat, nearly black
colour; the icons and names under it disappeared. `sub_015040(0xFF, 0xFF)` invalidates the
cached band table of `sub_015170` (the panel fill), which otherwise kept the previous screen's
palette.

**Fix** (`game_galaxy.c`):
- `galaxy_map_open`: `sub_015360(); sub_015040(0xFF, 0xFF);` after `read_picture_header(0xDC0000)`,
  as `../src/galmap4.c:103-104`.
- On the same path, three places where the port's fuel view differed from `../src/wip/galdrwip.c`
  and left stale pixels (`ev_base/gh_02_target.png`: a piece of the previous route line stays
  inside the circles after the redraw): `galaxy_map_redraw` now starts with
  `galaxy_restore_route_line()` (`galdrwip.c:70`) and, in the fuel view, ends with
  `galaxy_erase_route_line(); galaxy_draw_route_line();` (`galdrwip.c:113-116`), and draws the
  out-of-reach labels (`galaxy_draw_star_labels(2)`) *before* the range circles
  (`galdrwip.c:89-91`); `galaxy_erase_route_line` clears the "drawn" flag (`../src/galmap3.c:87`)
  and `galaxy_map_close` erases the route (`../src/galmap4.c:114-115`) - the second click flies
  the fleet with the line still drawn, and the next redraw would have put its saved strip back
  over the next map/panel.
- `galaxy_draw_star_info`: the label of the *selected* star (the target under the pointer) gets
  its panel and a white name even when it has no icons - `show = n > 0 || selected`
  (`../src/wip/galinwip.c:84`); the port tested the icon count alone, so the target of the fuel
  view had no panel and a red/green name. The fuel colour is read whenever the view is up
  (`galinwip.c:106-107`), not only when the name fits on the screen.
- Found on the way: `galaxy_display_name` returns the "explored" second name only while the
  map's known-systems button (frame 1, `all_known` = 0x0B2F40) is set (`../src/galmap.c:160`).
  The DOS game's new-game map says "Helios" (`orig/dos_map.png`); the port said "Earthling System".

**Verified.** Headless harness (`build/port386/pb4/galaxy/h/main_g.c`, a copy of `main.c` with a
scripted hand; `h/gbuild.sh`, `h/grun.sh`, env `GH=1 GH_QUAD=1 GH_FUEL=4000 GH_ADD=4`): New Game ->
galaxy map -> a click on the map -> hover a reachable star -> click it. Before
(`ev_base/gh_01_fuel.png`, `gh_02_target.png`): the Helios panel is a solid dark box. After
(`ev_fix/gh_02_target.png`): a green panel with the name and all icons readable, the target
"Silenus" in a grey one-line panel with a white name, the route line and its label clean - the
same picture as the DOS game's fuel view (`orig/dos_fuel.png`). The same run under ASan/UBSan
reports nothing in the port (one report is the harness's own write into the fuel pool). The
scripted playthrough (`--play --menu-choice 1 --script`) runs the same frames and its
`--state-save-loop` file is byte-identical before and after. New self-test
(`test_interface_events`): a map opened after an all-black table tints a pixel by its own
palette's grey (fails without the fix: 0x70 instead of 0x7C).

**Player's retest.** On the quadrant map left-click the map: the labels with icons (Helios
first) must turn green/yellow/red with their icons and names visible, nothing black; hover a
star - it gets a grey box with a white name; move the pointer around and right-click (back to
the turning map) a few times: no leftover lines or label strips. The map's labels now read
"Helios" etc. until the known-systems button is pressed, as in DOS.

**Not fixed (other deviations of `galaxy_map_redraw`, for the record).** The port draws neither
the current system's green ring (sprite 0xDC0003, `../src/galload.c:110-111`,
`galdrwip.c:118`) nor the compass and its needle (0xDC0002, `galload.c:112-113`,
`galdrwip.c:119-120`) nor the typed name filter's box (`galdrwip.c:121-124`); both sprites are not even loaded. And
`galaxy_map_open` resets the turn angle to 0 (the original keeps 0x0B2F3C between visits; only
`galaxy_map_load_icons` zeroes it at the start).

---

---

## A25. The Herald's cloak blinks on and off

**Fixed 2026-12-06.**  The player's words: "During a battle the Heralds' ship does not
always go invisible: it goes in and out of cloak and gives itself away by blinking.  A
smart computer should cloak and not blink (look at the original DOS code)."

**The Herald's code** (class 9, template 0x0C30F4, `"Herald"`): the cloak is the
class's *pre* routine `sub_04e8f0` (`../src/wip/w4e7wip.c:17-54`, equivalent in
unicorn; port `game_melee_w_04e.c:317`), its AI `sub_04e7f0` (`../src/w4e760.c:28-62`,
byte for byte; port `game_melee_w_04e.c:279`).  Visible, the special key (0x10) with
`special_wait == 0` costs 5 energy and starts the cloak: class 3, colour 0x20, then
0x21..0x24 one a frame and colour 0 = hidden; `special_wait = special_reload` (7).
Hidden, the ship uncloaks (colour 0x24 down to 0x20, then class 4) when **fire** is held
with 10 energy, **or** when `special_wait == 0` and the special key is held.  The AI
therefore lets go of the key: once `special_wait` is 0 it clears 0x10 and presses it
again only while visible or still fading (`class != 3 || colour != 0`), and never while
it fires.  So the original Herald cloaks, stays hidden, and shows itself only for the
frames in which it fires.

**Cause - the port read the computer's keys on every other frame only.**  The
original's battle loop (`game_frame_update`, `../src/wip/meleewip.c:120-127`; checked in
the binary, 0x2EC62-0x2ECE5) reads the keys of both ships with
`if ((!link_active || link_kind == 3) && !melee_lockstep_off || melee_frame++ % 2)`:
with no modem/cable link and Lightning Mode (F4) off - the normal game - the first half
is true, the poll runs **every frame** and `melee_frame` is not even counted (it is read
nowhere else in SC3.EXE).  The port (`game_melee_loop.c:684-685` in `main`) counted the
frame unconditionally and polled only when the new count was odd - every other frame,
always.  The AI's keys stay held between polls (`s->keys` is the AI's own byte), so:
the Herald cloaks on frame F, `special_wait` (7) reaches 0 after the update of frame
F+6 - a frame without a poll, because 7 is odd - and the update of F+7 still sees the
cloak key held, takes it as "uncloak", and the ship comes back, recloaks as soon as it
is visible, and so on: hidden 2 frames out of every 12, a steady blink.  (The same
parity was off by one in a link game / Lightning Mode too: the original polls on the
frame it does not draw, the port polled on the frame it drew.)

**Fix.** `game_melee_loop.c:684-699`: the original's condition, with the increment
inside it (`... || MELEE_FRAME()++ % 2`).

**Verified** (headless, no player):
- the real loop (`--melee --loop --fleet 2 --seed 1234 --trace`): `main` ran 2348 AI
  calls in 2732 frames (0.86 per frame for two ships), the fix 10 563 in 5491 frames
  (1.92 - both ships every frame; `mframe=` now stays 0, as `melee_frame` does in the
  original);
- a harness (`build/port386/pb4/ai/hm/main_ai.c` + `aih.inc`, a copy of `main.c`) that
  runs two named classes with the frame of `game_frame_update` minus the drawing, with
  either poll rule, and counts the Herald's cloak states (`hm/herald.sh`: Good and
  Awesome Herald against Chmmr, Human, Ur-Quan Kohr-Ah, Pkunk and Ur-Quan Kzer-Za,
  10 fights each way;
  `hm/herald.txt`):

  | poll rule | frames alive | hidden | cloaks | uncloaks with fire held | uncloaks without |
  |---|---|---|---|---|---|
  | the port's (`main`) | 8510 | 51% | 193 | 30 | **143** |
  | the original's (= the fix) | 8856 | 63% | 78 | 65 | **0** |

- the Herald's per-frame log (`hm/h_port.log`, `hm/h_orig.log`): with the old rule,
  `sw=0 keys=11` after frame 21 and "DECLOAK(no fire)" on frame 22, cloak again on 27;
  with the original's rule the key is released on the frame `special_wait` hits 0 and
  the ship stays hidden until it fires (5 uncloaks, all with fire held).

**Player's retest:** HyperMelee, a Herald flown by the Good or Awesome computer: it
should cloak and stay dark, and appear only for the moments it fires its missiles
(then cloak again).  Under the Standard computer it does not cloak at all (bug 5, A27).  The
human player's ship now reads its keys every frame as well (before: 12.5 times a second
at 25 frames) - steering should feel more responsive; worth a glance at both sides'
handling.

---

## A26. Battle animations frozen on their first picture: the Chmmr ZapSats (round 4, bug 4) and the ship explosion (round 4, bug 9)

**Reports.** Bug 4: "The Chmmr ship rotates its ZapSats around itself, but the
ZapSats themselves have no animation (in the original they orbited the ship and
also had their own animation)."  Bug 9: "It feels like the ship explosion
animation when a ship is destroyed in battle is not quite accurate and may
contradict the original."

**The ship code is the original's.**  The ZapSats are spawned by `sub_04ae40`
(`game_melee_w_04a.c:439-471` = `../src/chmmr3.c:60-92`: three objects on sprite
set 0x13 "Chmmr Zapsat", a random start picture `rand % set[5]`) and moved by
`sub_04aaa0` (`game_melee_w_04a.c:313-342` = `../src/chmmr4.c:21-49`), which
calls `entity_next_frame` every frame.  A destroyed ship is `ship_start_explosion`
-> `ship_spawn_explosion` (`game_melee_ship.c:516-570, 633-652` =
`../src/wip/mshipwip.c:60-114`, `../src/mship4.c:108-127`): 1-3 pieces a frame for
26 frames on a random one of the sets 9..13 "Explosion 1..5"
(`explosion_sprites` 0x0C2DA8 = 09 0A 0B 0C 0D), each with `life` 9 and
`entity_play_animation` (`game_melee_entity.c` = `../src/mship3.c`), which steps
`entity_next_frame` every second frame (`wait2` 1 from `melee_object_new`,
`../src/mobject.c:42-44`).  Spawn counts, spread, drift, sound (0xE7A) and timing
all match.

**Cause - the frame step wrapped at the wrong byte of the sprite set.**  A set
(0x17 bytes at 0x0C1994) holds `count` sprites (+0x05) of `frames` pictures each
(+0x04; 0x40 = one picture per facing).  An object's `frame` selects the
*sprite* (`sets1[frame]`, both renderers and `entity_get_sprite_rect`), so the
original wraps it at `count`: `entity_next_frame` 0x3EAB0 `mov bl,[edx+5]`,
`entity_prev_frame` 0x3EAD0 `mov dl,[edx+5]` (`../src/mentity2.c:17-27`, field
`count` at +0x05).  The port wrapped at `s->frames` (+0x04)
(`game_melee_entity.c:279, 290` before the fix).  Every animated set is 1 picture
x N sprites - Zapsat 1x8, Explosion 1..4 1x10, Explosion 5 1x20, Asteroid1/2
1x32, Chmmr Laser Ions 1x9, Human Missile Explosion 1x8, Mycon Plasma 1x10,
Kohrah Buzzsaw/Gasring, Vux Limpet, Vyro-Ingo Wake 1x43, ... - so `frame` went
back to 0 on every step: each ZapSat kept showing one picture (after its random
first one), and every explosion piece showed only picture 0 of its explosion (a
few small sparks over the hull instead of growing fireballs).  The same applies
to every other weapon/impact animation and to the asteroids' spin (and their
per-picture collision outlines).  The other way round, a 0x40 facing set
(64 pictures x 1 sprite) stepped by `entity_next_frame` ran `frame` up to 63 and
indexed `sets1[]` past its single sprite.

**Fix.** `entity_next_frame` / `entity_prev_frame` (`game_melee_entity.c:273-297`)
wrap at `s->count`, as `../src/mentity2.c` does.  `test_melee` pins it: the
Zapsat set is 8 sprites of 1 picture and steps 0..7 and back to 0 (and
backwards to 7), Explosion 5 reaches sprite 19, a 0x40 facing set stays on
sprite 0.

**Verified.** Disassembly of 0x3EAB0/0x3EAD0 read; the 93 sets' bytes +4/+5
dumped from SC3.EXE.  A harness (`build/port386/pb4/fx/harness/fx_h.c`: the
`--melee --scenario 1` battle, Chmmr vs class 2, seed 1234, printing every
ZapSat/explosion object's set and `frame` per battle frame; ship 1 killed at frame
40 with `entity_take_damage(…, 127)`): before, the ZapSats' `frame` is 0 from
their first update on and every explosion piece stays at 0 for its whole life;
after, the ZapSats cycle 0..7 every frame and the pieces step 0,1,2,3 every
second frame until `life` runs out.  Dumped frames (flat view, crops in
`build/port386/pb4/fx/shots/zap_a.png` / `zap_b.png` and `exp_a.png` /
`exp_b.png`): the ZapSats now change their picture every frame, the explosion
now grows into fireballs.  A seeded `--melee --autoplay 3000 --fleet 2 --seed
1234` fight is unchanged (2762 frames, winner 1).  ASan/UBSan without a report:
the harness battle (160 frames, the Chmmr's explosion included) and a whole
drawn `--melee --loop --fleet 2 --seed 1234` (1563 frames, the 3D view).
Self-tests (ASan build): 3132 checks, 34 failures - the same 34 environment
failures as `main` (3125 checks there; 7 new checks, all pass).  Not compared
in the DOS emulator: the disassembly is unambiguous and the tester saw the
original animate.

**Retest:** HyperMelee with a Chmmr: the three ZapSats circle the ship *and*
spin/animate on their own; destroy any ship (both F5/F6 views): the explosion
should be the original's growing fireballs over ~1 s, the hull vanishing
midway; while at it, other animated weapons (Chmmr laser ion sparks, Human
missile explosion, Mycon plasma, Kohrah buzzsaw, Vux limpet, Vyro-Ingo wake)
and the asteroids' rotation should now animate too.

---

## A27. The computer's weapons by difficulty

**The original's policy, and the port's one deviation (the same as A25).**  The
player's words: "In Standard Computer Player mode the ships use the first weapon but not
the second ('special'); in Awesome mode the computer uses everything; Good not checked.
Compare with the original."

**What the three levels are.**  `melee_devices` (0x0C132C, `../src/wip/plcfgwip.c`):
STANDARD = kind 5, GOOD = 6, AWESOME = 7 (`player_input[side].kind`, 0x0C2824; the
HyperMelee buttons set the same kinds, `../src/wip/hmscrwip.c:337, 380, 425`, port
`game_melee_hm.c:512, 557, 604`; in the campaign the alien's kind is player 2's skill
choice 0x0C15F7, `../src/mmenubar.c:106`).  The three levels differ in five places, all in
the AI, and the port has all five line for line (`game_melee_ai.c`, `game_melee_w_051.c`,
`game_melee_w_055.c`):
1. **Standard never uses the special.**  `ship_ai_scan_targets` adds 1 to
   `special_wait` on every AI call of a kind-5 ship (`../src/mshipai3.c:132-133`, port
   `game_melee_ai.c:488-489`); `ship_update_weapons` takes 1 off a frame
   (`../src/mship2.c:221-222`).  With the original's poll every frame the reload is
   frozen: the class AI always sees `special_wait >= 1`, and 22 of the 27 class AIs
   press the special only at `special_wait == 0` (the Herald's `sub_04e7f0`, the
   Chmmr's `sub_04a6d0`, ...).  This is the original's handicap, not a port bug: the
   tester's Standard observation is what DOS does.  (Five AIs also press the key on
   other grounds - Clairconctlar `sub_04b4f0` against a crew-pod-like threat,
   Daktaklakpak `sub_04c050` against a 0x2000 ship, Harika/Yorn `sub_04dd70`, Orz's
   turret key in `sub_050c60`, Pkunk `sub_052690` at random; a special routine that
   itself waits for `special_wait == 0` then fires at most once, as its reload never
   runs out.)
2. **Aim**: `sub_048c00` fires when a trial shot would hit within a radius of 0xA0
   (Standard), 0x50 (Good) or exactly (Awesome, radius 0 -> `f48 = -1`)
   (`../src/mshipai3.c:64-73`, port `game_melee_ai.c:420-429`); the Owa and the
   Xchagger read the same radii from their own tables (0x0C33EC / 0x0C37A8 indexed by
   kind: 0xA0, 0x50, 0; `../src/w51c30.c:138`, `../src/w55780.c:135`).  Standard fires
   the most readily, so it wastes the most shots.
3. **Dodging**: only Awesome predicts the enemy's plain shots (no 0x8000 flag) and
   dodges them (`../src/mshipai3.c:254-259`, port `game_melee_ai.c:630-635`); Standard
   and Good ignore them.
4. Good: everything of Awesome except the exact aim and that dodge - it does use its
   special.

**Cause of the "not always accurate policy": the port's AI decided on half of the
frames** (A25's cause).  Every level turned, thrust, aimed and dodged at half rate and
held its keys through the frames between, and the Standard handicap leaked: with a
poll every other frame `special_wait` fell by 1 every 2 frames, so a special that had
been used recharged, and the class's `pre` routine saw `special_wait == 0` on every
other frame.  Measured with the harness (`hm/matrix.sh`, `hm/matrix.txt`, `hm/summ.py`:
classes 1-25 at kinds 5/6/7 against a Good Human, specials counted as a reload started,
i.e. `special_wait` jumping by 2 or more): with the original's poll rule **no class
used a special at Standard**; with the port's rule the Harika/Yorn did, 6 times in one
fight.  At Good and Awesome the classes that get the chance use theirs under both rules
(e.g. Daktaklakpak 16, Doog 15, Herald 6-7, Owa 3/9, Vyro-Ingo 4-7, Spathi 1/6 with
the original's rule), but the counts and the fights' lengths differ (Owa: 0 with the
port's rule, Doog 37 instead of 15) - the port's AI was a different, slower opponent at
every level.

**Fix:** as A25 (`game_melee_loop.c:684-699`).

**Verified:** code-read of all four kind tests and the 27 class AIs against `../src`;
the harness numbers above.  **Player's retest:** Standard - primary weapon only (as on
DOS); Good and Awesome use both; Awesome aims more sparingly and dodges shots, so its
fights last longer.  Compare against DOSBox if in doubt.

---

## A28. No take-off sound when a ship is chosen before a battle (round 4, bug 6)

**Report.** "There is no sound when a ship is selected before the battle (the
original plays a take-off sound)."

**The original.**  The sound is the launch's, not the ship-select screen's
(`../src/wip/mshslwip.c` plays nothing).  `melee_launch_next_ship`
(`../src/wip/mlaunwip.c:136-148`, behaviour verified in unicorn, `equiv.csv`) does
`play_sfx(0xF1E, 1, 0)` once the choice is made, sets the ship up,
`melee_spawn_ship(ship, player)` and then `sfx_stop(-1)` - and the image's
`sfx_stop` (0x66700, disassembly) stops *every* playing effect for -1 and -2.  So
what the player heard of 0xF1E (956 ms, 42 178 bytes) was the time
`melee_spawn_ship` took between the two: the load of the ship's five battle sprite
sets (`sprite_sets_preload_list`, `../src/mship4.c:140`; each set two arrays of
`count` sprite sequences read from the CD, `../src/sprset2.c:19-66`) and of its four
sounds (`sfx_prepare_list`, `../src/mship4.c:141`) - on a 1996 machine long enough
for the take-off.  Both places use it: the start of a round (`melee_start_round`,
`../src/mlaunch.c:74-78`) and the next ship after a loss (`ship_death_sequence`,
`../src/mship4.c:96`), in the campaign and in HyperMelee alike.  (The same 0xF1E is
the fleet editor's "a ship joins the fleet", `../src/mfleet3.c:7`, which the tester
does hear.)

**Cause - the port's load takes milliseconds.**  `melee_launch_next_ship`
(`game_melee_ship.c:797-819`) is the original line for line, but its
`melee_spawn_ship` loads from memory in a few milliseconds, and the audio thread
renders 46 ms buffers: `sfx_stop(-1)` released the sample before the mixer had
rendered any of it, so every launch was silent.

**Fix (PORT-ONLY pacing).**  Between `melee_spawn_ship` and `sfx_stop(-1)` the launch
waits until the take-off has played: `sfx_wait(0xF1E)` (new in `game_audio.c`: the
blocking audio wait `audio_pump_once` while the effect plays, at most 1500 turns;
with a device it sleeps while the backend's thread plays it, without one it plays
it on the mixer).  The port gives the launch the length of its sound instead of the
length of a CD load; the original stood still the same way (nothing drawn, no input
read).  Each launch is therefore up to ~1 s longer than before (as on the original's
hardware).  `sfx_stop(-1)` stays, so nothing else changes.

**Verified.**  `test_melee_launch_round` now runs the round with the sound on
(the virtual mixer as the device): the mixer renders >= 2 x 20 000 frames during the
two launches and 0xF1E is over when the round begins (on `main` it renders nothing:
the check fails).  Full self-test run as above.  Not verified by ear here (no sound
in the emulator, no Windows).

**Retest (Windows):** HyperMelee - choose a ship for each player: the take-off sound
plays (about 1 s), then the next screen / the battle.  Campaign battle - the same at
the start and when the next ship comes in after one was destroyed.  Check that the
pause before the battle does not feel too long.

---

## A29. A ship of the fleet is selected after every arrival in a system (fixed)

**Report.** "Every time we arrive in a new star system a ship of our list is selected, though it
should not be; we have to deselect it by hand so as not to send the selected ship to the
planet we want by accident."

**Cause.** One gets to a system *by a click*: the galaxy map's second click on a star flies the
command fleet there and switches to the system screen at once (`../src/wip/galevwip.c:170-189`),
with the mouse button still down for the first frames of the new screen. The system screen
reads the buttons itself every frame (`system_view_mouse_state`, edges into four flags), so the
original's `system_view_open` sets the latch 0x0E281F (`../src/sysview2.c:101`, `dat_0e281f =
1`), and `system_view_mouse_state` treats the buttons as up until it has seen them up once
(`../src/svpick.c:50-54`). The port has the latch (`game_system.c`, `sv_block_buttons`) but never
set it: the held button was a fresh left click at the star's old position. On the fleet window
(the map's lower right quarter) it started a drag; its release toggled the cell under the drag
start (`sv_grid_row/col`, 0/0 = the first ship when nothing is under it) - the selected ship of
the report; a planet click then split the fleet and sent that ship alone. On the planet view
the same click sent the command fleet to the planet under the pointer, and on the radar's empty
space it de-activated the fleet. The same happened when the screen was entered from a panel
button of another screen.

**Fix.** `game_system.c` `system_view_open`: `sv_block_buttons = 1;` (the declaration moved up
with the screen's state).

**Verified.** The same harness: New Game, 5 ships in the command fleet, flight to star 111
(Silenus), whose map position (252, 274) is on the fleet window. Before
(`ev_base/gh_03_arrived.png`): the first ship is framed as selected on arrival; the next click on
planet 850 split the fleet - fleet 0 flew there with 1 ship, a new fleet kept the other 4 (live
fleets 98 -> 99). After (`ev_fix/gh_03_arrived.png`): nothing is selected and the whole fleet (5
ships) flies to planet 850, no split. New self-test (`test_system`): a button held over planet
461 on the first frames after `system_view_open` sends no fleet (fails without the fix). The
other click tests of the screen (they start with a released frame) are unchanged.

**Player's retest.** Fly to systems whose star lies in different parts of the map (lower right,
upper half, lower left): on arrival no ship of the fleet window is selected, the command fleet
stays in the window and does not start moving to a planet by itself; then a click on a planet
sends the whole fleet. Selecting ships by hand (click, drag, right click to clear) works as
before.

---

## A30. The battle's stars move in the wrong direction at close range (round 4, bug 8)

**Report.** "When ships fly very close to each other (the battle camera zoomed in),
it feels like the direction of the stars and the movement of the screen are wrong -
needs checking."

**Cause - the starfield read the camera's x and y the wrong way round.**  The star
layer of both battle views is `game_melee_draw_starfield` (`game_melee.c`, ported
from `../src/mstarfld.c`, which is byte-identical to SC3.EXE 0x47970).  The original
takes a star's column from its x less the camera's **x** and its row from its y less
the camera's **y**: `../src/mstarfld.c:44-45,52,58` read `dat_0c1984.x` (the word at
0x0C1988, `mov di, word ptr [dat_0c1984+0x4]` at 0x479ED) for `star_x[i] - cx` and
`dat_0c1984.y` (0x0C198A, `mov ax, [dat_0c1984+0x6]` at 0x4799B) for `star_y[i] - cy`,
and `../src/mcamera.c:63-64` writes the view's x centre to 0x0C1988 and its y centre
to 0x0C198A.  The port had `short cx = view_cy; short cy = view_cx;`
(`game_melee.c:495-496` before the fix, commented "the camera's row, as ../src has
it" - it does not).  So the stars moved at right angles to the camera: when the
ships flew right the stars scrolled up instead of left, when they flew down the
stars scrolled left instead of up.  It shows most at close range because there the
camera (the midpoint of the two ships) moves with them and the near layer scrolls
at 456 / 1250 px per unit - as fast as the ships themselves; far apart the camera
moves less and the range is up to 4 x larger.  Both views have it: the 3D view
draws the same starfield (`../src/wip/misowp2.c`, `game_melee_iso.c:237`).

**Fix.** `cx = view_cx; cy = view_cy` (`game_melee.c`, `game_melee_draw_starfield`).
The rest of the starfield and camera was compared line by line and is the
original's: the three layers (114/228/456 per range, frames `l`, `l+3`, `l+6` by
zoom > 70 / > 40), the wrap of `star - camera + 5000` into -5000..5000 in 16-bit
arithmetic, the offsets 0x140/0xFE; the camera centre over the arena's wrap
(`melee_camera_center_on_ships` = `../src/mcamera.c`), `melee_world_to_screen_x/y`
(`../src/sprset.c:18-34`), the flat view's ranges, the 3D camera
(`../src/misocam.c`) and projection (`../src/wip/misowip.c`), and the order of a
frame (camera -> range -> stars -> objects, `../src/wip/mrendwip.c:80-111`,
`../src/mframe.c`).  The 3D view being the default (`dat_0c197c` = 1) and F5
switching to the flat one is the original's too.

### Found in the same code, also fixed

1. **F8 ("the whole arena") was sticky and froze the camera.**  The original writes
   the centre (5000, 5000) and range 10000 at 12 % every frame while `dat_0c1979` is
   set and follows the ships again when it is cleared (`../src/wip/mrendwip.c:80-86`).
   The port's `melee_render_2d_scene` (`game_melee_view.c:179-181`) only set its own
   `view_all = 1` and `zoom = 12` and never cleared `view_all`: the first F8 froze the
   view at the last centre and range with the hulls drawn at 12 %, and from the
   second F8 on every flat frame was the whole arena, F8 or not.  Now `view_all`
   mirrors the image's byte each frame and the F8 frame takes the camera from
   `game_melee_update_camera` (5000, 5000, 10000).
2. **The flat view's smooth zoom (F7) was switched off at every battle start.**
   `game_main_loop` (`game_melee_loop.c:749`) wrote `MW_AT(VA_VIEW_SMOOTH) = 0`;
   `../src/mloop.c:76-90` never writes `dat_0c197e` (it is 1 in SC3.EXE's data; its
   only writer is F7, `../src/mhotkey.c:122`, the net code only reads it - a scan of
   the code object for 0x0C197E finds the render, the hot key and
   `net_melee_frame_sync`).  So the port's flat view jumped between 100/50/25 %
   where the game zooms smoothly (1.5 x the distance, 1250..5000, at 125000 / range).
   The line is removed.  (This does not cause the wrong *direction*; it changes how
   the flat view zooms when the ships part or close in.)
3. **The HyperMelee screens' starfield used a private range.**  The camera's centre
   and range were private copies in `game_melee.c`; the original keeps them in the
   image (`dat_0c1988/8a/8c`), whose initial range is 10000, and the ship-select and
   fleet screens set it to 10000 before drawing their stars
   (`../src/wip/mshslwip.c:131`, `../src/wip/mfsetwip.c:103`; the port does write that
   word - as `*melee_flash_timer_ptr() = 10000` - but the starfield never read it).
   The private range started at 0, taken as 1250, so the HyperMelee screens showed
   a handful of stars instead of the game's cluster.  The three words are now the
   image's (bound in `game_melee_init`, a private fallback until then and after the
   shutdown).

**Verified.**
- Code: the original's starfield and camera are byte-identical C with checked
  fixup targets (`mstarfld.c`, `mcamera.c`, `sprset.c`); the operands above are from
  `Tools/rebuild/disasm.py melee_draw_starfield`.
- Self-test (new, `test_melee`): two ships 200 units apart (100 %, range 1250) moved
  100 units right; the shift that best maps the old star picture onto the new one is
  (-9, 0) px (the far layer; layers move 9/18/36 px left, none up or down).  The same
  check on the unfixed port (base + the new test) gives **(0, -9)** - the stars went
  up - and fails, as do the new F8 checks (an F8 frame is 5000/5000/10000, the next
  one without F8 follows the ships) and the binding check.
- HyperMelee screen: the fixed port's frame (headless `--play --menu-choice 0`,
  harness dump) is **pixel-identical** to the original's screenshot in the DOS game
  (emulator, `dbx same` over 0..595 x 0..479: 0.0000 differing pixels); the unfixed
  port's frame differs (a near-empty field).
- Builds Debug and ASan/UBSan; ASan self-tests 3132 checks, the same 34 environment
  failures as before (identical list), no sanitizer reports; headless battles under
  ASan (`--melee --autoplay 800`, `--melee --loop` 2733 frames of the game's own
  wrapper, 3D view) clean.

**Retest (player).**  In a battle, fly the ships close together in one direction:
the stars must drift the opposite way (fly right - stars go left; down - stars go
up), the near (bigger) stars as fast as the ships, the far ones slower; in both the
3D view (default) and the flat one (F5).  In the flat view: the zoom now changes
smoothly with the distance (F7 toggles the stepped 100/50/25 % zoom, as in the
game); F8 shows the whole arena and F8 again returns to the ships.  The HyperMelee
screens show a cluster of stars in the middle (as in the DOS game).

---

## A31. The ship explosion does not look like the original's (round 4, bug 9)

**Fixed 2026-12-06 - the same cause as A26** (every animated battle set froze on its first
picture, so the explosion pieces stayed small static sparks instead of growing fireballs).
See A26 for the cause, the fix and what to retest.

---

## A32. The Exquivan's "shields" (Blockers) do not go quite where they should (round 5, bug 10)

**Report.** "Exquivan ship - its protective shields don't go quite at the right
coordinates; check their correct coordinates."

**Not a round-4 issue.**  The tester's build (89579b3) lacks round 4, but none of
round 4's fixes touches this: the Blockers use sprite set 0x25 "Exquivan Blocker",
a 0x40 facing set of one sprite (`frame` stays 0, so A26 does not apply); the hot
spot placement (A22) was already in that build; A25 only changes when keys are read.

**The ship code is the original's.**  The primary weapon `sub_04cad0`
(`game_melee_w_04c.c:355-378` = `../src/w4cad0.c:21-43`) launches a missile on
set 0x25 whose per-frame handler is `sub_04cc90` (`game_melee_w_04c.c:421-537` =
`../src/wip/w4cawip.c:36-152`, equivalent in unicorn; re-read here against the
disassembly 0x4CC90-0x4D1B7: the offsets, signs, radius and branches agree).
The ship's own pre-handler `sub_04cc80` (`../src/w4cc80.c:21-24`) zeroes the
counter `special_reload` (+0x27) every frame, so each Blocker gets its index
k = 1..16 in list order (a 17th removes the oldest).  Each frame a Blocker picks
the nearest enemy object farther than 113 units (the ship, or a slow shot) and
takes its slot: the direction `tang = vec_angle_from_xy(dy, dx)` from the
Exquivan to it, the distance `r = isqrt32(d)` (above 4400 halved, above 2200 cut
to 2200), slot = ship + r (cos, sin)(tang) + off (-sin, cos)(tang) with
off = 0, -60, +60, -120, +120, ... by k: a wall across the line to the threat,
centred on the threat when it is within 2200 (the Blockers ram it).  Without a
target the slots are a circle of radius 450 at facing + 16 (k - 1).  A Blocker
farther than 70 from its slot flies at 70 toward it (heading
`vec_angle_from_xy` again), closer it jumps into it (`../src/wip/w4cawip.c:140-151`).

**Cause - the port's arctangent was a straight line.**  `vec_angle_from_xy`
(`game_melee.c:252-270` before the fix) returned `ay * 32 / ax` per octant.  The
original (`../src/vecangle.c`, 0x41760, byte-identical) divides y/x in 16.16 and
binary-searches the image's `tan_table` (0x0C2620, 129 entries tan(i pi / 128)),
taking the nearer neighbour: a true arctangent in 256 steps.  The line is exact
only on the axes and the diagonals and up to 4 steps (5.6 degrees) off between
them - (x 1, y 1/2) gave 16 instead of 19.  So the Blockers' wall was turned
away from the line to the target and slid sideways by r sin(error): ~160 world
units at r = 2200; with the battle's zoom following the distance (range 1.5 x
distance) that is a steady 20-30 pixels beside the enemy ship, at any distance.
The same function gives every aimed angle of the battle (homing shots, the AI's
aim and dodges, the Chmmr tractor, `vec_set_xy`'s velocity angle after a bounce),
so those were slightly off too.  Two quirks of the original are now kept: a
vector with y == 0 and x < 0 has the angle 0 (the tangent 0 is searched in the
first quadrant and only a negative y adds 0x80) - the port's self-test claimed
128 - and an almost vertical vector (|x| < 1.0, |y| > 64 |x|) is 0x40/0xC0.

**Also in this code - `isqrt32` was the floor root.**  The port's `isqrt32`
called a bit-by-bit floor square root; the original 0x419B0
(`../src/wip/vecwip.c:52-74`, equivalent in unicorn) halves a start guess and
runs at most 8 Newton steps that round up: isqrt32(0) = 1, (2) = 2, (8) = 3, one
more than the floor for ~3 in 4 inputs.  It decides the Blockers' wall distance
and their "in the slot" test (`> 70`), and outside them the collision bounce
speed (`../src/mcollide.c`), the AI's distances and the 3D camera's zoom.

**Fix.** `game_melee.c`: `vec_angle_from_xy` is `../src/vecangle.c` literally,
over the image's `tan_table` (before the image is bound - the self-tests that
need no data - over the same 129 values computed as (int)(tan(i pi / 128) * 65536
+ 0.5), entry 64 0x7FFFFFFF, which equal SC3.EXE's table entry for entry).
`game_melee_entity.c`: `melee_battle_bind` binds `tan_table` (0x0C2620,
`melee_tan_table()`, declared in `game_melee_battle.h`); `isqrt32` is the
original's (`../src/wip/vecwip.c`).  `game_selftest.c`: the (-1,0) check now
expects the original's 0; new checks of an arctangent value (19), (-1,1) = 96,
(-1,-1/2) = 147, a near-vertical vector, and `isqrt32` (0, 2, 8, 4900, 4970, 10^6).

**Verified.** Disassembly of 0x4CC90, 0x41760 and 0x419B0 read; `tan_table`
dumped and compared with the formula (all 129 equal).  A harness
(`build/port386/pb5/shield/harness/sh_h.c` + `hb.sh`, analysis `an.py`): Exquivan
(class 7) against an Utwig (21) whose weapon and special are removed
(`SH_PASSIVE=1`, so the only target is the enemy ship), seed 1234, 1500 frames,
printing per frame the port's and the original's angle from the Exquivan to the
enemy and each Blocker's offset along/across the original's direction.  Before:
the two angles differ in 1487 of 1500 frames (by -4..+4 steps, mostly 3); the
Blockers sitting in their wall slots are a median 162 world units (max 281)
across the original's line instead of at their offsets 0, +-60, +-120, ...
After: the angles agree in every frame and all 2177 slotted wall Blockers sit at
exactly their offsets (median and 90 % deviation 0.0).  Frames:
`build/port386/pb5/shield/shots/b0_flat_0575.png` (before), `b1_flat_1104.png`,
`b1_iso_1104.png` (after, flat and 3D).  ASan/UBSan without a report from the
port: the same harness battle (1413 frames, 3D frames drawn) and Exquivan
against a fighting Human (class 9, seed 77, 1500 frames, flat frames drawn).
Self-tests (ASan build): 3171 checks, 34 failures - the same 34 environment
failures as the base (3161 checks there; 10 new checks, all pass).  The seeded `--melee --autoplay
3000 --fleet 2 --seed 1234` fight now lasts 2058 frames instead of 2762 (winner
1 as before): every aimed angle changed, so the fight takes another course - the
2762 quoted in A6/A26 is no longer the reference.  Not compared in the DOS emulator:
`../src/vecangle.c` is a byte-identical recompilation and `tan_table` is the
image's.

**Retest:** HyperMelee with an Exquivan, both F5/F6 views: fire the Blockers at
an enemy - they should line up across the line from the Exquivan to the enemy
and, at close range, fly into the middle of the enemy ship instead of passing
20-30 pixels beside it; with no enemy (between ships) they form a ring around
the Exquivan as before.  Because every battle angle now comes from the
original's arctangent, homing shots and the computer's aim may look a little
different (closer to the DOS game) in all battles.

---

## A33. The Ur-Quan Kohr-Ah's buzzsaws do not spin, and the sizes of its F.R.I.E.D. clouds (round 5, bug 11)

**Report.** "Корабль Укрваны Кор'а - нет вращения круговых лезвий(анимации). Также нужно
проверить корректность размеров спрайтов их вторичного орудия - плазменные облака вокруг
себя" - the Kohr-Ah's circular blades do not spin (no animation); also check that the
sprites of its secondary weapon, the plasma clouds around the ship, have the right size.

**Already fixed by round 4 (A26); the tester played 89579b3, which predates it.**  All three
Kohr-Ah weapon objects are animated by stepping `frame` with `entity_next_frame`, and in
89579b3 that step wrapped at byte +4 of the sprite set (`frames`, 1 for all of them) instead
of +5 (`count`), so `frame` never left 0:

* **the buzzsaw** (the primary: `sub_04f160`, `game_melee_w_04f.c:60` = `../src/w4ee90.c:132`)
  is set 0x2F "Kohrah Buzzsaw", 3 sprites of 30x30/32x32/30x30 - three angles of the blade.
  It spins in its update `sub_04ee90` (`game_melee_w_04e.c:517` = `../src/w4ee90.c:22-40`):
  `entity_next_frame` every frame (`wait` 0), in all three of its states - flying while fire
  is held (`sub_04f0c0`), braking (`sub_04efd0`, velocity halved each frame) and homing
  (`sub_04eef0`, 8 units/frame, re-aimed every 5 frames).  There is no other spin (no
  `frame += k`, no rotation by facing: the set has one picture per sprite).  In 89579b3 it
  always showed sprite 0 - a blade that never turned.
* **the F.R.I.E.D. ring** (the special: `sub_04f500` -> `sub_04f410`,
  `game_melee_w_04f.c:181, 146` = `../src/w4f500.c:22`, `../src/wip/w4eewip.c:25-58`) is 16
  objects of set 0x31 "Kohrah Gasring", 8 sprites that *grow*: 16x14, 18x17, 20x20, 22x22,
  26x24, 28x26, 36x34, 40x38.  They start 0x14 from the ship's centre (55 world units; facings
  0, 0x10 .. 0xF0), fly out at 0x10 (32 units a frame) plus the ship's velocity, live 0x17
  frames, and `sub_04f3a0` (`game_melee_w_04f.c:126` = `../src/w4ee90.c:198-207`) shows the
  next sprite every third frame from `wait` 1 - sprites 0..7 over the cloud's 22 updates.  In
  89579b3 every cloud stayed sprite 0, the smallest (16x14), for its whole flight: that is the
  "size" the tester noticed.
* **the splinter** of a detonating buzzsaw (`sub_04f060` -> set 0x30 "Kohrah Buzzsaw
  Splinter", 6 sprites from the whole blade 30x30 to its scattered pieces 88x90, life 5,
  `sub_04f050` a sprite a frame; `game_melee_w_04f.c:19-36` = `../src/w4ee90.c:91-108`) stayed
  the whole blade for 6 frames.

**Checked line by line, nothing else differs.**  The port's 15 Kohr-Ah routines
(`sub_04ee90`, `sub_04eef0`, `sub_04efd0`, `sub_04f050`, `sub_04f060`, `sub_04f0c0`,
`sub_04f0f0`, `sub_04f160`, `sub_04f210`, `sub_04f3a0`, `sub_04f3d0`, `sub_04f410`, `sub_04f500`,
`sub_04f570`, `sub_04f5b0`) are textually the same as `../src/w4ee90.c`, `../src/w4f500.c` and
`../src/wip/w4eewip.c` (`equiv.csv`: equivalent) once the types are renamed; so are what they
call - `weapon_spawn_missile`, `projectile_impact`, `sub_049660` (the homing target),
`melee_entity_update`/`sub_044bb0` (a new object skips its first update; the buzzsaw's commit
`sub_04f0f0` re-inserts it as the "KOHRAH BUZZSAW GHOST" copy right after the ship),
`ship_update_movement`/`ship_update_weapons` (where `pre`, `weapon` and `special` run),
`entity_set_sprite_set`, `entity_set_class`, `melee_object_new`/`_insert_before`,
`entity_get_sprite_rect` (the collision box is the current sprite's).  The sizes on screen
come only from the pictures and the view: none of these sets is rescaled - the original
rescales sets 2..5 only (`../src/sprset.c:15`, `../src/wip/meleewip.c:81-86`), and so does the
port (`game_melee_ship.c:886`, `game_melee_loop.c:631`); the flat view draws `sets1[frame]` at
the zoom 100/50/25 % (34 % for a picture under 100/zoom pixels) and the 3D view `sets2[frame]`
at its depth scale 10..400 %, both as `../src/wip/mrendwip.c:128-142` and
`../src/wip/misowp2.c:154-168` (`game_melee_view.c:217-230`, `game_melee_iso.c:288-310`).  The
3D view uses the same `frame`, so it animates (and grows) the same way.

**Change.** None to the game code (A26 is the fix).  `test_melee` (`game_selftest.c`, after
the A26 checks) now pins the reported behaviour: `sub_04ee90` turns the buzzsaw through its 3
sprites every frame, `sub_04f3a0` takes a cloud from sprite 0 to sprite 7 over its 22 updates.

**Verified.** A harness (`build/port386/pb5/kohrah/harness/fx_k.c`, built against a build of
89579b3 and against round 4; Kohr-Ah vs Kzer-Za, seed 1234, the AI's own weapons blocked,
a buzzsaw and a ring launched by the script, both views) printing every weapon object's set,
`frame`, `life` and `wait` each frame (`runs/k3_b0.txt`, `runs/k4_b0.txt` before;
`runs/k3_b.txt`, `runs/k4_b.txt` after; 3D `runs/ki_*`):
before, the buzzsaw's `frame` is 0 on every frame, the 16 clouds' `frame` 0 for all 23
frames, the splinter's 0 for its 6; after, the saw goes 1 2 0 1 2 0..., the clouds 0 0 1 1 1 2
2 2 ... 7 7 7, the splinter 0..5.  The ring's radius in the dump is 55 units at launch and
grows by 32 a frame, as the code says.  Crops (before row above, after below):
`shots/buzzsaw.png`, `shots/gasring_cloud.png`, `shots/gasring_ring.png`,
`shots/buzzsaw_splinter.png` (flat view), `shots/iso_kohrah.png`, `shots/iso_ring.png` (3D
view).  ASan/UBSan: the same harness runs without a report (160 scripted frames flat; 190 and 223
frames of AI fights in the 3D and flat views with rings, saws, splinters and 5 torpedo blasts).
Self-tests (ASan build): 3170 checks, 34 failures - the same 34 environment failures, message
for message, as another round-5 copy's ASan run (3161 checks); the 9 new checks pass.  Not compared in the DOS
emulator: the original's routines are byte-identical recompilations (`sub_04f410` an
`equiv.py`-checked draft) and the port is the same text.

**Retest:** HyperMelee with a Kohr-Ah, both F5 and F6 views: its buzzsaws should spin while
they fly, brake and home; F.R.I.E.D. (the special) should throw a ring of 16 clouds that each
swell from small to about 2.5 times wider as they fly out over ~1 s; a buzzsaw that hits
should burst into flying pieces.

---

## A34. The parasite tokens of the Owa, VUX and Xchagger show no count on the enemy (round 5, bugs 12-14)

**Reports.** Bug 12 (Owa): "when its secondary weapon hits the enemy, the enemy
does not show how many parasite tokens hit it, so I can't check whether the
harmful effect works (I think it disables the ship's controls)."  Bug 13 (VUX):
the same, "probably slows the ship's movement or turning".  Bug 14 (Xchagger):
the same, "probably reverses the ship's turning - left becomes right".

**What the original does to the victim** (the weapon code is byte-identical C;
the port's is its line-for-line translation, `game_melee_w_052.c`,
`game_melee_w_054.c`, `game_melee_w_055.c`):

- **Owa** (class 16), special `sub_0524b0` (`../src/w521d0.c:138-150`): 4 energy,
  reload 4 frames; `sub_051ce0` fires a short-lived projectile backwards
  (life 10).  Its hit handler `sub_0523e0` (`../src/w521d0.c:111-136`), on a ship:
  the hit sound `sfx[3]`, an invisible object **"Owa Paralysis"** (class 0, no
  sprite set) with `life` 200 that sits on the victim, and the top-bar icon 0x88
  (`melee_queue_ship_push`).  Every frame the token (`sub_052340`,
  `../src/w521d0.c:89-109`) clears the victim's keys 1|2|4 - **no turning and no
  thrust**; fire and special still work; the ship coasts on.  At `life` <= 1 the
  icon is removed; the token also dies when the Owa ship is dying or the victim
  is gone.  200 frames = 8 s at 25 fps per token; tokens overlap, the paralysis
  lasts until the last one runs out, one icon each.  The computer Owa
  (`sub_051d80`, `../src/w51c30.c:123-127`) does not fire while a token with
  `life` >= 5 is already on its target, so against it you normally see one icon,
  renewed as it runs out.
- **VUX** (class 23), special `sub_054f80` (`../src/w54d80.c:81-91`): 2 energy,
  reload 7; a homing limpet (`sub_054d80`, speed 0x32, life 80).  On a ship
  (`sub_054cd0`, `../src/w54cd0.c:20-45`): the icon 0x89, sound 0xECB, and the
  victim's ship record changes **for the rest of that ship's life**: `turn_reload`
  +1 (frames between turn steps), `thrust_reload` +1 (frames between thrust
  impulses), both capped at 255; the acceleration/top speed pair `f1e`/`f1d`
  (`ship_apply_thrust`: acc = f1e*2, max = f1d*2, `../src/wip/mthrust.c:43-44`):
  if `f1e` <= 4 the top speed becomes `f1e*2` (the Human: 24 -> 6, i.e. top speed
  48 -> 12), else `f1e`-1 and `f1d` scaled with it; `f47` (the AI's rating) = 0.
  Nothing ever removes a limpet; the icons are cleared when that side launches
  its next ship (`melee_queue_ship_clear`, `../src/wip/mlaunwip.c:140`).  So:
  **slower turning, slower and weaker thrust, lower top speed**, cumulative.
- **Xchagger** (class 25), special `sub_055ce0` (`../src/w55780.c:201-214`):
  3 energy, reload 4; a backward projectile (`sub_055890`, life 10).  On a ship
  (`sub_055c10`, `../src/w55780.c:174-199`): sound `sfx[3]`, an invisible
  **"Xchagger Confusion"** token, `life` 200, icon 0x8A.  Every frame the token
  (`sub_055b60`, `../src/w55780.c:148-172`) XORs the victim's keys with 3 when a
  turn key is held - **left and right swapped**, thrust and weapons untouched.
  The guard `special_reload` (reset to 0 by the Xchagger's special every frame,
  `../src/w55780.c:207`, set to 1 by the first token) makes several tokens swap
  once per frame, not cancel out.  The icon goes with the token after 200 frames.
  The computer Xchagger keeps one token on its target like the Owa
  (`../src/w55780.c:120-124`).

**What the original shows.** No sprite on the hull and no colour change: the
tokens are class-0 objects without a sprite set, and both renderers skip class 0
(`../src/wip/misowp2.c:109`, `../src/wip/mrendwip.c:112`).  The count is shown as
**icons in the top bar**: `melee_queue_ship_push/remove/clear`
(`../src/mentity2.c:29-59`) keep up to 16 picture ids per side (index
`(side & 2) >> 1`: 0 = player 0, 1 = player 1) and set `dat_0c2204`;
`melee_frame_step` redraws the bar when that byte is set (`../src/mframe.c:43-49`)
and `melee_draw_hud_ships` draws one picture per entry, 7 pixels apart, right
of player 0's crew/energy box or left of player 1's (`../src/wip/mhudwip.c:79-82`),
then clears it.  Pictures: 0x88 an Owa pod, 0x89 a green VUX dot, 0x8A a small
Xchagger figure (0x87 is the Orz marine, `../src/w51490.c:68`).

**Causes (port).**
1. The "queue changed" flag was a private copy: `melee_queue_ship_push/remove/
   clear` set `char melee_queue_dirty` (`game_melee_entity.c:305` before the fix),
   which nothing read, while `melee_frame_step` tests the image's `dat_0c2204`
   (`game_melee_loop.c:348`) and `melee_draw_hud_ships` clears it
   (`game_melee_view.c:384`).  So the bar was repainted only by a full
   `melee_redraw_scene` (a ship's launch, the end of a pause, some hot keys),
   and a token that hit never showed - in both the tester's build (89579b3) and
   round 4's.
2. The HUD asked for the wrong queue: `melee_queue_ship_count/_item(side)` took
   side flags (`(side & 2) >> 1`), but `melee_draw_hud_ships` passes the player
   index 0/1 (`game_melee_view.c:374, 378`), so both boxes read queue 0: player
   1's icons were never drawn, and player 0's would have appeared at both boxes.
3. (Xchagger only, already fixed by round 4's A25.)  The tester's build read the
   ship keys on every other frame only (`game_melee_loop.c:684-686` of 89579b3);
   the keys stay in the ship record between reads, so the token swapped the
   fresh keys on one frame and swapped them back on the next: the confused ship
   wobbled one step right, one step left, instead of turning the wrong way.  The
   Owa (keys cleared: idempotent) and the VUX (record fields) were not affected.

The effects themselves (fields, offsets, durations) were already the original's
and are unchanged.

**Fix.** `game_melee_entity.c:299-374`: push/remove/clear set the image's
`dat_0c2204` (`queue_changed()`, VA 0x0C2204), the private flag is gone; the two
readers take the player index (`queue_count[player & 1]`), matching
`dat_0c21fc[i]` / `dat_0e5ff0[i][j]` of `../src/wip/mhudwip.c`; prototypes in
`game_melee_battle.h:337-338`.

**Verified** (headless, no player).  Harness `build/port386/pb5/parasite/harness/px_h.c`
(+ `hb.sh`): a two-class battle run in `game_frame_update`'s order - collisions,
world, the real `melee_frame_step(1)` (bar redrawn only on `dat_0c2204`), then
the key read (every frame, or every other frame as in 89579b3); forced hits call
the attacker's own projectile's hit handler on the victim at frames 20, 40, 60;
the victim (Human) holds left+thrust.  Logs and crops in
`build/port386/pb5/parasite/out/`:
- display: before (round-4 build and 89579b3) `dat_0c2204` stays 0 and the bar
  has no icons after 3 hits of each kind (`owa_bar.png` rows 1-3, `o89_bar.png`);
  after, the flag goes 1 -> 0 on each hit/expiry and the bar shows 1, 2, 3 icons,
  back to 2, 1, 0 as the Owa/Xchagger tokens expire (frames 219/239/259); the
  limpets stay (`owa_bar.png` rows 4-8, `vx_bar.png`); with player 0 as the
  victim the icons sit right of player 0's box only (`rev_bar.png`);
- Owa: during the tokens the keys the movement sees are always 00 and the
  facing does not change (240 frames for 3 tokens), both key cadences; after the
  last token the ship turns again (`owa1.txt`, `owa1p.txt`);
- VUX: per limpet `turn_reload` 0->1->2->3, `thrust_reload` 2->3->4->5, `f1d`
  24 -> 6 at the first one, speed held under 12 (`vux1.txt`);
- Xchagger, victim holding LEFT: every-frame reads (round 4 = the original's
  rule) - 199 steps to the right, 0 to the left over the 200 token frames, then
  left again; every-other-frame reads (89579b3) - 100 right, 99 left, net +8:
  a wobble (`xch0.txt`, `xch0p.txt`);
- AI-vs-AI fights (Awesome vs Awesome): natural hits push icons (`ai_*.txt`).
- self-tests: same result as the unfixed build; ASan/UBSan: see the report.
The original was not run in the emulator for this; the evidence is its code
(`mentity2.c`, `mframe.c`, the weapon files byte-identical; the HUD draft
equivalent in unicorn).

**Player's retest.** HyperMelee, Owa / VUX / Xchagger against any ship (as the
player and against the computer): each hit of the secondary weapon adds a small
icon beside the victim's crew/energy box in the top bar (right of the left box,
left of the right box).  Owa: while an icon is there the victim cannot turn or
thrust (it drifts; it can still fire); the icon goes after ~8 s.  Xchagger:
while an icon is there the victim's left/right are swapped; ~8 s.  VUX: the
icons stay until that ship dies; each one makes it turn and accelerate more
slowly and the first one cuts its top speed.

---

## A35. The VUX: the parasite tokens show no count on the enemy (round 5, bug 13)

**Fixed 2026-12-07 - one section for the three ships, see A34** (the icons of the top bar
were never redrawn after a hit, and player 1's were never drawn at all).

---

## A36. The Xchagger: the parasite tokens show no count on the enemy (round 5, bug 14)

**Fixed 2026-12-07 - one section for the three ships, see A34** (the icons of the top bar
were never redrawn after a hit, and player 1's were never drawn at all).

---

## A37. The Ur-Quan Kzer-Za's torpedo blast is one still picture (round 5, bug 15)

**Report.** "Корабль УрКваны Кзер-за - при попадании их первичного оружия - торпеды взрыв от
торпеды возможно не проигрывается корректную анимацию, показывается статичную картинку одного
кадра взрыва" - when the Kzer-Za's primary weapon (the fusion torpedo) hits, its explosion
perhaps does not play its animation; a static picture of one frame of the explosion is shown.

**Already fixed by round 4 (A26); the tester played 89579b3.**  The torpedo (`sub_053e00`,
`game_melee_w_053.c:466` = `../src/w53e00.c:19-38`) is a missile of set 0x50 "Urquan Cannon"
(one picture per facing, no update) with `f47` = 0x51.  When it hits, `projectile_impact`
(`game_melee_w_000.c:19-65` = `../src/projimp4.c:22-68`) puts a WEAPON BLAST 8 units
(`wait2`) ahead of the hit point along its course with set `f47` = 0x51 "Urquan Blast" - 8
sprites, 48x50 growing and breaking up to 81x82 - `life` = the set's 8 sprites,
`entity_play_animation` (`game_melee_entity.c:409` = `../src/mship3.c:44-53`) with `wait2` 0:
a new sprite every frame, 0..7.  With the frame step wrapping at +4 (A26) the blast showed
sprite 0 for its 8 frames - exactly the one still picture of the report.  The port's
`sub_053e00`, `projectile_impact`, `weapon_spawn_missile` and `entity_play_animation` are the
original's text; the blast is drawn like any sprite (flat `sets1[frame]`, 3D `sets2[frame]`).

**Change.** None to the game code.  `test_melee` pins it: a torpedo's `projectile_impact`
gives a WEAPON BLAST on set 0x51 with `life` 8 and `entity_play_animation`, which shows
sprites 1..7 on the next 7 frames.

**Verified.** The harness above (Kzer-Za vs Kohr-Ah, a torpedo fired 900 units at the still
Kohr-Ah, `runs/z2_b0.txt` / `runs/z2_b.txt`, 3D: `runs/zi_*`): before, the blast's `frame` is
0 for all 8 frames; after, 0 1 2 3 4 5 6 7.  Crops: `shots/kzerza_blast.png` (flat),
`shots/iso_kzerza.png` (3D) - before, the same six-pointed burst for 8 frames; after, it
swells, splits into six fireballs and fades.

**Retest:** HyperMelee with a Kzer-Za (F5 and F6): a torpedo that hits should burst into an
explosion that expands, breaks into six fireballs and fades over 8 frames, not a still star.

---

## A38. A ship chosen before a battle does not leave its slot on the screen (round 6, bug 1)

**Report.** Before a battle the player moves the cursor to a ship with the keyboard and
takes it: the take-off sound plays (A28), but the ship's picture does not disappear from
its slot - nothing shows that the ship has really gone.

**The original.**  Taking a ship on the ship-select screen (`../src/wip/mshslwip.c:375-380`:
Enter or a click) is `fleet_ship_slot_grab(mx, my, -1, 0, 0)` (`../src/wip/mfgrbwip.c`), and
its `slot < 0` branch calls `fleet_slot_flash` (`../src/mfleet2.c:5-22`, byte for byte): the
ship is painted in the flashing colours 0x0F, 0x11 ... 0x1D, 5 ticks each, and finally in
colour **0** - its silhouette is black, the slot looks empty.  The original draws into
video memory, so every step is on the screen as it is drawn, and the empty slot stays up
while `melee_launch_next_ship` plays the take-off and loads the ship (A28).

**Cause - drawn, never presented.**  The port's `fleet_slot_flash` and
`fleet_ship_slot_grab` are the original's text, but the port draws into the screen surface
and the window shows it only when something pumps a frame (`ui_get_event`,
`mouse_wait_release`, the battle's own per-frame present).  `draw_end` does not present
(`game_sprite.c`), and `delay_ticks` only sleeps (`game_hooks.c`).  After a pick by the
keyboard nothing pumps between the flash and the battle: the window kept the last frame of
the screen - the ship still in its slot - through the take-off sound
(`sfx_wait`, `game_melee_ship.c:832`) and then went straight to the battle.

**Fix (PORT-ONLY presents).**  `game_video_present_now()` (new, `game_video.c:53`): the
present hook the driver already installs for palette fades (`play_present_now`, `main.c`),
for screens that draw and then wait without pumping.  `fleet_slot_flash`
(`game_melee_fleet.c:154`) presents after each of its 9 steps.  The last presented frame is
the black silhouette, and it stays on the screen through the take-off sound, as in the
original.  Headless runs and tests install no hook, so they are unchanged.

**Verified.**  `test_melee_fleet` (124 -> 130 checks): with a counting hook, a player's pick
presents 9 steps from colour 0x0F to the black silhouette, and nothing is presented without
a hook.  Self-tests of the melee screens under ASan: no failures, no reports.

**Retest:** HyperMelee or a campaign battle - pick a ship with the keyboard (and with a
click): the ship flashes briefly and leaves a black gap in its slot, which stays while the
take-off sound plays; then the battle.

---

## A39. The computer's choice of its next ship is not shown (round 6, bug 2)

**Report.** When a ship is destroyed and the side still has ships, the ship-select panel
is not shown: the next ship is chosen "automatically", and the player does not see which
ship the opponent (the computer) takes - only the take-off sound plays.

**The original.**  For a computer player `melee_launch_next_ship`
(`../src/wip/mlaunwip.c:119-127`) picks a random filled slot and still calls
`melee_ship_select_screen(&sel, &flag, player)` with it.  With `*slot` 0..24 the screen
(`../src/wip/mshslwip.c:384-388`) draws the whole fleet (starfield, slots, the opponent's
ship) and calls `fleet_ship_slot_grab(mx, my, slot, 0, 0)`.  Its `slot >= 0` branch (image
0x39197-0x391D4, disassembly) moves the mouse onto the slot and fades the ship out: colours
0x12 down to 0, `delay_ticks(10)` each, 19 steps.  Then the take-off sound plays during the
ship's load with that screen still up.  This happens for every computer launch: at the
start of a round (after the human's own pick) and after each loss (`ship_death_sequence`,
`../src/mship4.c:96`).

**Cause.**  The same as A38: the port runs this screen line for line, but nothing in it
pumps a frame - no event is awaited for a computer - so the screen and the fade were drawn
into the surface and never shown.  The window went from the battle to the battle, with
the take-off sound in between.  (The launch logic itself was right; `dat_0c1207`, which
makes even a human's choice random, is set only by a debug INI key, `../src/mloop.c:82`.)

**Fix.**  `fleet_ship_slot_grab`'s fade presents each step (`game_melee_fleet.c:300`).  The
first present shows the whole screen with the chosen ship in colour 0x12, the last one its
empty slot, which stays up through the take-off sound (~1 s).

**Verified.**  A headless harness with the window's present hook (computer against
computer, random fleets, ship 1 destroyed at frame 100): before the fix the hook was never
called; after, 2 x 19 presents at the start (both computers' choices) and 19 after the
explosion, showing the computer's fleet with the chosen ship fading out of its slot.
`test_melee_fleet`: the computer's fade presents its 19 steps, the first frame has the
ship in colour 0x12, the last one its black silhouette.

**Retest:** HyperMelee against the computer (and a campaign battle): when the computer
launches a ship - at the start and after one of its ships is destroyed - its fleet appears
for a moment, the chosen ship fades out of its slot, the take-off sound plays, then the
battle.

---

## B. Places where the port may deviate from `../src`, or where the logic is ours

Not bugs by themselves — the places where a bug of the kind A4 is most likely to
hide.  Each is a *file:line* a session can audit.

1. **`orbit_view_handle_event` (`game_orbit.c:981`)** is port-written from
   `../src/wip/orbevwip.c`, and `../src` has **no reconstruction** of the original
   (the port's header says so: "7780 bytes, 85 callees").  Everything in it — the
   marker rules, the 0x10/0x20 boxes, the panel hit order, the marker's clamp to
   `0x10..0x245 × 0x100..0x1D0` — is ours.  A4's *click* half is in the next
   function (`orbit_action_click`), which *is* from `../src`, and that is how the
   inversion could be seen at all.
2. **The five counted stand-ins** in `game_hooks.c`: `set_cursor_shape3`,
   `set_cursor_arrow`, `hide_mouse_cursor` (a docs-only decision), `sub_015fd0`,
   `orbit_planet_mark` — plus `dialog_node_slot`/`dialog_list_slot` and the
   melee's `melee_message_banner`/`present_screen_cursor`
   (`game_melee_ship.c`).
3. **The generated weapons module** — `src/game/game_melee_w_*.c`, 286 functions
   from `tools/generators/genweapons.py` (formerly `build/scratch/genweapons.py`).
   A deviation in the script (the rename table, the global→macro mapping) changes
   286 functions silently.  Regenerate and diff before trusting it.  The files
   also silence a batch of warnings wholesale (`#pragma warning(disable: …)`), so
   a real type slip there is invisible to the compiler.
4. **The two views of one record.**  `../src/digsite.h` calls +0x02..0x05 padding
   and +0x0B `collected/begun/done`; `../src/orbdraw.h` calls +0x02..0x05 `x, y`
   and +0x0D `done` where `digsite.h` says `progress`.  The port carries both
   (`game_orbit.h`'s `struct orbit_dig`, `game_objects.h`'s `struct digsite`).
   Every read of that record must be checked against **both** headers — and the
   dig percentage label is still a stand-in (`game_orbit.c:778-780` prints a hard
   `0%` with the note "not mapped by the port's struct digsite", although
   `progress` at +0x0D *is* mapped).
5. **Data the port switches off, or supplies itself.**  `dat_0c198e` → 0 (A6);
   `LEGEND.INI`'s `PALETTE`/`NOMASK`/`SELECT` defaults hardcoded in
   `game_main_loop` (the port has no `LEGEND.INI` reader for them); the melee's
   frame pacing `dat_0c1206` set by the driver.
6. **The two "invented from a struct field" mistakes that were found** —
   `race_get_kind` (0x286E0: a jump table read as a struct field) and
   `dialog_picture == 0x3200000` (a condition read as an intent).  Both are in
   `STATUS.md`'s traps.  The same *class* of reader exists elsewhere and has not
   been audited that way: the orbit widget templates, the help screens' eight page
   lists, the artifact verb table, the 27 melee class records.
7. **The Python prototypes are cross-checks, never sources** (`SOURCES.md`).
   A number that came from `Tools/game_sim/*` and is not also visible in the image
   through `tools/dump_va.py` is a weak pin.  `PORTING-BACKLOG.md`'s **184
   "replaced by the host layer"** rows are the places where the original's code is
   not in the port at all — the list to read when something "feels" invented.
8. **The port's own header comments.**  Twice now a comment has encoded a
   misreading and been believed for a session ("a dig site that was already found
   but not opened", A4).  Treat every "PORT-ONLY" comment as a claim to check
   against `../src`, not as documentation.
9. **The OPL3 driver path (A3.3) was the one place where such an artefact was
   the *product*** - until 2026-12-05.  The port no longer plays anything
   `Tools/opl3/` made: the sequencer is translated from `SC3.EXE`, the driver
   is the user's own file run by the port, and both are checked against the
   retail code run in unicorn (`tools/music_ref.py`, A3.4), not against the old
   Python.

---

## C. The audits that need no player, in the order I would run them

1. **Walk every conversation** (A7): cheap, mechanical, and it is the only way to
   know how much of the 27-race dialogue the port can finish.
2. **Fix and pin the dig-site inversion** (A4): the smallest, most certain job on
   the page — one condition, one dialog id, a test in `test_orbit`.
3. **Regenerate the weapons module and diff** (B3): one command, 286 functions
   checked.
4. **Time** (A5): measure the DOS build's day-per-minute, compare, pin.
5. **The loop rate** (A1): measure the DOS build's loop rate, then pace the port;
   re-pin the scripted run afterwards.
6. **A battle frame against the DOS build** (A6): the ORACLE frame channel is the
   only way to settle "the tiles are in the wrong place".
7. **The campaign crash** (A2): needs the player's stack — ask for
   `SC3_CRASH_TRACE` output before spending a session guessing.

---

## D. Found by AddressSanitizer (2026-12-04), fixed

A 32-bit Linux build (gcc 12, `--platform linux/386`) with AddressSanitizer and
UBSan ran the self tests, every documented screen (`--play --script`, the load,
the credits, the galaxy map, the system screen, the orbit and its dialogs, the
helps, `--colonies`/`--fleets`/`--world`), `--melee --loop` and
`--melee --autoplay`, and a campaign fight (A2).  Besides A2 and the LEGEND.INI
lines it found:

* **A crash in every kind of battle after a ship's death** (`sprite_sets_gc` →
  `sprite_free`): an empty picture in a sprite sequence keeps the previous
  frame's surface (`load_sprite` allocates nothing for it), so a sequence holds
  one pixel block several times in a row; `sprite_free` released it once per
  *pair* only.  The DOS heap shrugged a second free of a handle off (`*handle`
  was already 0); the port's `mem_free` frees the handle itself, so the second
  free read freed memory.  Every block is released once now, at its last frame.
* **The ray of `melee_ray_hit_test` read past its sprite** (the start was
  clamped, the walk was not): past the sprite counts as transparent now.
* **The load dialog without saved games**: the mouse made the selection -1 and
  the next frame drew `list[-1].name` (a pointer read from before the array),
  and Enter answered the list's terminator.  An empty list keeps the selection at
  -1 now (Enter and a click cancel).
* **The orbit marker** was passed as `*(struct sc3_point *)&orbit_marker_x`,
  which assumes the two globals are adjacent; the point is built from both now.
* **`draw_circle_tinted`**: `*p++ = (unsigned char)(*p + add)` is unsequenced.
* **Headless battles hung** in the 25 fps wait (`while (get_ticks() <
  NEXT_FRAME());`): the null backend's clock moves only on a poll or a sleep.
  The wait goes through `delay_ticks` now, which sleeps when the clock stands.
* **The self tests used images earlier tests had closed** (13 use-after-free:
  the random generator, the plasma map, `melee_image`): `random_unbind()` after
  every test, `game_melee_shutdown` unbinds the melee, and the tests that need
  the generator or the plasma map bind them.
* **gcc**: `S_ISREG` instead of `S_IFREG` (hidden in strict C11), one
  definition of `text_bg`, `libm` linked on Unix, `<stdlib.h>` for `abs` in the
  weapon modules; `ftell`'s -1 is no longer taken for a position; the
  `--dialog --dump` driver no longer keeps a pointer to a block-local path.

Not settled: `--play --menu-choice 0 --hypermelee-fight --hypermelee-fleets`
stops after "the start-up save is skipped" on Linux with the null backend, on
`main` as well - not investigated, possibly a host difference.

---

## E. The run log and the crash report (2026-12-05)

Every run now writes **`sc3_portable.log`** into the game directory (`--log
FILE` names another file, `--log -` turns it off): the screens entered, the
conversations (race and node), the battles and their results, saves and loads,
the movies and every story event (by its address in `SC3.EXE`).  Each line is
flushed at once, so the file survives a crash.

A crash (an access violation, a heap corruption, a division by zero, `abort`)
writes **`sc3_crash.txt`** next to the log, appends the same report to the log,
and in a window shows a message box naming the file.  The report has the
exception and its address; the stack with function names and source lines when
the PDB is next to the exe (the MSVC Release build writes one now: `/Zi` +
`/DEBUG /OPT:REF`), module + offset always; and **the last 64 steps of the
game** - the breadcrumbs (`game_crumb`): every event the interface dispatched
(a run of mouse moves is one line), interface push/pop, files and assets
opened, clips, voice lines, battles, conversations.  On Windows a minidump
(`sc3_crash.dmp`) is written as well.  `--crash-test` crashes on purpose to
check the reporter; `SC3_CRASH_TRACE=0` turns the handlers off.  For a bug
report, send `sc3_crash.txt` and `sc3_portable.log`.

## A40. "The sound plays, but the window is white - then black" (fixed 2026-12-07)

**What the player saw.**  With both folders correct, Play started the game - the
splash's music played - over a white window.  After the window learnt to repaint
itself the same run showed black instead.  Changing the window scale made it
happen every time, and only restarting the program helped.

**Cause (measured, not guessed).**  Two defects with one visible consequence.
`WM_DESTROY` called `PostQuitMessage`, and the port never runs a `GetMessage`
loop - `win_poll` peeks and checks `win.quit` - so the only thing that call did
was leave a `WM_QUIT` in the thread's queue, where the *next* window's first
`poll` read it as "the player closed this one": `poll` then answered 0 for ever
and the game presented nothing at all.  And the window class had no
`WM_PAINT`/`WM_ERASEBKGND` handler and no background brush, so a window that had
never been blitted showed whatever the video memory held - white on this machine.
The scale change is the case that *rebuilds* the window, which is why it hit both
and why a restart "fixed" it (a fresh process has no `WM_QUIT`).

**Fix.**  `WM_DESTROY` sets `win.quit` and nothing else; `win_init` drains the
message queue before it opens a window, and blits one frame of palette entry 0 so
a window is never uninitialised; `WM_PAINT`/`WM_ERASEBKGND`/`WM_SIZE` answer from
the DIB (`win_blit_now`, shared with `present`); the start-up chain presents every
~16 ms while it waits (`startup_wait`) - the 5.5 s of splash and start-up messages
in which the game draws nothing; and one window per process is the rule now: the
backend reuses it when the geometry matches, the launcher leaves it open and
`main` or the game's own shutdown closes it.

**How it is settled.**  `SC3_PRESENT_TRACE=<file>` reads the client area back
after every hundredth present and compares it with the back buffer through the
palette, so the claim "the window shows what the game drew" is a number:
`verify N: window 1280x960 match 19200/19200 white 256` for the launcher -> Play
sequence with the scale changed to 2x, and `match 4800/4800 white 0` for a
`--play` run.  The run log carries `play: N frame(s) presented` (209 for a run
through the splash, the messages and the menu) and, if a start fails, the reason -
a window run's console goes away with the process, which is why the first report
of this defect was "it just exits".

**A41** is the same defect reached through the launcher's scale row; nothing of
its own.

## A42. "A new game does not start" in the folder the Unpack just made (fixed 2026-12-08)

**What the player saw.**  Unpack from the retail CD, press `Play`: the game starts, but
the **New Game** entry does nothing - the button presses, its animation plays, and the
menu is back.

**Reproduced.**  Work tree `feature/sc3-menu` at `1eab5ae` (20 commits from `0d44392`).
A *pristine* folder is `_work3/unpack_demo`: 48 files = the volume's 46 + `sc3_portable.exe`
+ `sc3_port.cfg`, **no `*.SAV` and no `RESTART.DAT`**.  Every run below is
`--backend null` with a hard timeout (`_work3/freshrun.ps1`), `--data` = the CD data
folder, `--game-dir`/`--exe` = that folder.

| run | what it printed |
| --- | --- |
| `--play --menu-choice 1` | `the start-up save is skipped` … and then nothing (hangs) |
| `--play --script --menu-choice 1` | `choice was 1`, **`0 colonies`, `the loop ran 0 frame(s)`, `last screen mode 0`** |
| the same, with a `RESTART.DAT` in the folder | **`26 colonies`, `the loop ran 61 frame(s)`, `last screen mode 4`**, screens `galaxy 1, system 2, orbit 1, colony 3` |
| pristine folder + `--allow-startup-save` | **`26 colonies`, mode 4**, and it *writes* `RESTART.DAT` (22 390 B) + `000.SAV` |

Rows 2, 3 and 4 differ in **nothing but that one file**.  So there are three separate
things here, and only the first of them is what the earlier session was chasing.

### A42.1 The cause of the player's report: `RESTART.DAT` is never written on a first run

**New Game is `load_game("RESTART.DAT")`** (`src/game/game_menubar.c:601`).  The DOS
`main` writes that file at the end of its start-up chain, on **every** start - which is
why the retail install never *is* in the "first time" state for long.  The port writes it
only when the driver asks:

```c
/* src/game/game_startup.c:657-664 */
if (opt->startup_save)
    save_game("RESTART.DAT");            /* --allow-startup-save */
else
    printf("play: the start-up save is skipped ...");
```

and `--allow-startup-save` is a **PORT-ONLY** switch that nothing else sets: the
launcher's `Play` path (`src/main.c:4820`) does not.  A volume-fresh folder has no
`RESTART.DAT` - it is not one of the 46 members, the DOS build generates it - so on a
fresh install `load_game` fails, `shutdown_game_subsystems` runs and the menu redraws in
silence.  That *is* "the button presses and nothing happens".

The omission was deliberate and must stay deliberate in the other direction: a `--play`
run must not overwrite the retail `RESTART.DAT`, because that byte-identical file is the
oracle's reference (`ORACLE.md`).  **Decision (the human, 2026-12-08): write the file only
when it is absent.**  A folder that already has one - every folder in this repository,
`gate_game` included - is then untouched and the gate does not move.

### A42.2 The first-run help screen is an unbounded wait for a hand that does not exist

`main_menu_loop` shows the original's "first time" help when the directory has no save
(`src/game/game_menubar.c:506-507`, the original's own `any_save_file_exists` /
`0x17C80`).  That is **authentic** and it fires on a retail first run too - but its second
page (kind 8) ends in `ui_wait_key_or_timeout(0)`, i.e. `while (!poll_event());`
(`src/game/game_uihelp.c:217-230, 264`), and `poll_event` only ever answers from a pump
that delivers a key or a held mouse button.  A headless `--play` run *has* a pump
(`play_pump_frame`) and nobody to press anything, so the loop never ends: that is the
reproduction above, and it also disables the documented `--play --menu-choice 1` recipe
on any folder without a `*.SAV`.

*This is very probably the "not settled" item of section D as well* - "`--play
--menu-choice 0 --hypermelee-fight --hypermelee-fleets` stops after *the start-up save is
skipped* on Linux with the null backend, on `main` as well - not investigated, possibly a
host difference": the HyperMelee entry is reached through the same menu, so the same wait
stops it, and the host has nothing to do with it.

It is **not** a mouse-reception defect: a key or a click does satisfy the wait - the
scripted pump (which presses Space) passes the same screen, and page 1 does not wait at
all (`flags & 0x800`).  A window player just has to click once, and the prompt says so.
**Decision (the human, 2026-12-08): leave the screen authentic and give the *driver* the
hand** - `play_pump_frame` presses a key while the help is up, the same way the load
dialog and the melee screens already get one.

### A42.3 The screen itself is fine - the dump that looked empty is correct

The handoff's third item suspected `--help-screen 7`: `2 colours, 97.3 % black,
0 picture(s), 2 wait(s)`.  It is right, and identical on both trees - sha256
`261BBACA…F098DE` for the fresh folder and for `sc3_game`.  Measured:

* one box **441 x 194 at (100, 80)** (the page's `value` is `0x1B8` = 440, `y` = `0x50`);
* two colours, `#000000` (97.269 %) and `#EBEBEB` (2.731 %, 8 391 px) - **two is the whole
  set**, because a help page draws the box, the title and the text all in palette entry
  `0xE` over black;
* `0 picture(s)` is also right: mode 7 is two **text** pages - `flags 0x0902` at
  `0x0AF0B8` (title `0x0A115C` = `STAR CONTROL 3 HELP`, text `0x0A1170` = `If you need
  help with any of the game controls, just press F1 on your keyboard…`) and `flags 0x0008`
  at `0x0AF0CE` (the "press a key" prompt, `0x0AF064`).

So nothing to fix there; the record's `0x800` bit is why page 1 plays without a pause and
why all `2` waits belong to page 2.

### A42.4 The Unpack leaves `data_dir` empty

`sc3_launcher_unpack` records the folder it unpacked into as the **game** directory and
the volume's path in `volume`, but writes `data_dir=` **empty** (`_work3/unpack_demo/
sc3_port.cfg`).  `Play` is gated on `chk.exe_ok && chk.data_ok`
(`src/port/sc3_launcher.c:317-332`), so on a copy whose CD data folder is not the
`sc3_data\` that `sc3_cfg_probe` looks for next to the exe, `Play` is greyed out and a
press only fills the one-line note - a second way to see "nothing happens".  In this
repository the probe recovers it (`launcher: action=play game=… data=…\sc3_data`), which
is why the gate never showed it.  **Decision (the human, 2026-12-08): after a successful
unpack, write the folder the volume was read from into `data_dir`.**

### Fix (2026-12-08)

Three changes, none of them in the game's own behaviour:

1. **`src/game/game_startup.c`** - `game_startup_restart_save_needed(startup_save, dir)`
   (`game_startup.h`) answers "asked **or** absent": the chain writes `RESTART.DAT`
   when the driver asks *or* when the folder has none, and never over an existing file.
   `sc3_path_resolve_ci` is the test (`> 0` on a hit, -1 on a miss - the convention every
   other caller of it uses; `!= 0` reads a *present* file as absent, which the first
   attempt did and the new test caught).
2. **`src/main.c`** (`play_pump_frame`) - a headless run presses Space while the new
   `game_uihelp_is_active()` says a help is up, framed *before* the budget and stop
   checks: those return without framing anything, and a help's wait asks for a key, not
   for the driver's opinion about the run.  The screen is untouched - a player still
   clicks it away, as on a retail first run.
3. **`src/core/sc3_cfg.c`** - `sc3_cfg_data_dir_from_volume()`: after a successful unpack
   the launcher makes the disc's own folder the `data_dir`, when the current one holds no
   `STAR000.PIC` and the disc's does.

**Evidence.**  A pristine 48-file folder - no `*.SAV`, no `RESTART.DAT` - now runs the
documented recipe as it is written: `--play --menu-choice 1 --frames 5` finishes with
`the start-up save is written - this folder had none, and New Game loads it`,
`the main menu ran 5 frame(s)`, `26 colonies`, `last screen mode 1`, and its log shows
`load: RESTART.DAT` then `the game's interface loop starts: 26 colonies`.  **The file it
writes is the retail one byte for byte** - `C1842734A0388748…4089FDD`, 22 390 bytes - so a
first run reproduces the oracle's reference rather than something near it.  A folder that
already has the file is untouched: same sha256 before and after a `--play` run, and the
run still reports the save as skipped.  The scripted playthrough's screen frames are
unchanged (`galaxy 1@1, system 2@5, orbit 1@55, colony 3@59`, and still 26 colonies,
mode 4), and help 7's frame is bit-identical to the one before the change (`261BBACA…`).
Gate: **3416 checks / 0 failures, ctest 3/3, 0 warnings** from a forced recompile of the
44 units that include the touched headers, and **the oracle byte-identical**.  Pinned by
`test_startup` (the four answers of "asked or absent"), `test_uihelp` (the pump that ends
a page's wait sees the help as active, and not afterwards) and `test_pvl_unpack` (the
disc's folder becomes `data_dir`, a working one is left alone).

**Workaround for a build older than this fix.**  Copy any `*.SAV` from a working install
into the new folder (that alone skips the help and gets `New Game` to the menu), or copy a
`RESTART.DAT` across, or run the game once from the source tree with
`--allow-startup-save`.  On the dark help screen any key or a click continues.

## A43. A folder the Unpack just made: no voice-over, and the talking heads never moved (fixed 2026-12-08)

**What the player saw.**  With the game finally starting from an unpacked folder: the intro
movies played (a movie carries its own audio and forces it on for its own duration), but in a
conversation the race's portrait stood still and nothing was said.

**Cause - one line, and a stand-in from P3.**  `voice_on` is what `dialog_say_line` reads
before it speaks a line (`voice_enabled()`, `game_dialog.c:1291` and `:1363`), and the
*spoken* branch is also what runs the head's speech clips frame by frame
(`../src/dlgeng.c:255-278`; A15 fixed the clip player, A9 the stutter).  With the voice off
the line is drawn as text and the portrait is simply re-drawn - the idle clip comes 2.5 s
later - which is exactly "no animation and no voice".

The port's start-up set the switch as `voice_available && audio_voice_requested`
(`game_audio.c:1240`).  The original's rule is quoted three lines above it in the same
comment: `music_on = mdi_driver_installed, sound_on = dig_driver_installed, voice_on =
voice_available`.  `audio_voice_requested` is the **port's own** switch
(`audio_enable_voice`: the `--audio --voice N` driver, and `--audio` muted) and starts at 0.
The extra term was deliberate once - `game_audio.h` said "the voice is off by default so that
the dialogue keeps its text (the original draws none when a voice plays; the port has no clips
yet - P3)" - and it stayed invisible because **every** LEGEND.INI this tree ever ran with
carried `CONFIG=1 1 ...`, and `load_audio_options` turns the voice on from CONFIG's third
field whatever the start-up did.

A folder made by Unpack has the volume's LEGEND.INI, which has **no CONFIG line at all** (49
bytes: the four data paths), so the switches stay exactly as the drivers left them: music on
(mdi_driver_installed), sound on when a device is open, and the voice **off** - the AND's
doing, and only its doing.  Measured: a headless run of the previous build (no device) left
`CONFIG=1 0 0 1 127 127 127` in its own LEGEND.INI, and a player's run, which has a device,
would have left `1 1 0`; the voice is the field that is 0 either way - and that is why the
report names the voice and the faces but not the effects.  This is the second defect that only
the new first-run state could show (after A42).

**Fix.**  `voice_on = voice_available` - the original's rule again.  `audio_enable_voice`
stays the port's own switch, and `game_audio.h`'s note now says that instead of repeating the
P3 stand-in.  `test_audio` pins it: `voice_enabled()` is 1 as soon as the bank is open (the
assertion used to demand 0), then 0 and 1 again through the port's own switch.

**What a player should see.**  The line's text is still drawn - `dialog_text_only` starts at 1
and CONFIG's fourth field is 1, the "text with voice" default - the line is spoken, and the
head animates with the speech clips until the voice stops.  The game's own volume screen (the
Control button in the interface) edits the same three switches and the text mode.

**If a copy stays silent.**  Look at `LEGEND.INI` **next to the exe** - the port's own copy,
which it seeds from the game folder's and writes back - a session played before this fix may
have left `CONFIG=... 0 ...` there.  Toggling the voice in the game's volume screen writes the
right values back; deleting the `CONFIG=` line restores the default.

**Gate.**  **3417 checks / 0 failures, ctest 3/3, 0 warnings, the save oracle byte-identical**;
the scripted playthrough's screen frames are unchanged (`galaxy 1@1, system 2@5, orbit 1@55,
colony 3@59`), because the gate's own INI home always had `CONFIG=1 1 1 1`.  Not verified
here: the sound itself - this machine's harness has no device, and the mouth needs a player's
eyes; A9's retest list applies.
