# Gameplay: the In-Game Tutorial, the Screen Map and the World Models

This section opens the work on **recovering gameplay** (not just the formats). It records the **full text of the built-in tutorial** (the same text as the F1 help), reconciled with the code, the data and the already analyzed subsystems. Markers: **V** — verified, **G** — hypothesis, **U** — not established.

Sources: the object-2 string pool (`SC3_analysis\data\obj2_full.bin`, VA addresses 0x0A1170…0x0A5B94; the dump is `SC3_analysis\decomp\strings.txt`), `SC3_analysis\notes\{world,screens,ui}.md`, `SC3_analysis\notes\names_*.csv`, `Tools\sc3_formats\*`, and the data in `SC3_analysis\data\{systems,planets}.bin`.

---

## The tutorial (full text, V)

The help is invoked with **F1** and is selected to match the current interface (`show_help_screen` **0x17060**: a switch on the id into the tables `0xAF0B8` ("STAR CONTROL 3 HELP", the general page), `0xAF13C`, `0xAF5F8`, `0xAF910`, `0xAFCF0`; the lines are paged by `ui_play_help_pages` **0x16F40** — records of 0xB bytes, types 1/2/4/8, type 8 = "Click the mouse or press any key to continue"; the frame is drawn by `ui_draw_help_frame` **0x16BE0**).

### STAR CONTROL 3 HELP (general, 0x0A115C, 0x0A1170)

- Press **F1** for help; the game displays help that matches the interface currently in use.
- Hold the mouse pointer over an item or button and after a moment its name or other relevant information is displayed.
- On all screens, put the pointer over an item or button and click the left mouse button to activate it or make a choice — grayed out buttons indicate inactive controls.
- Click the right mouse button or press `Escape` to exit a function or cancel a choice.
- Press **F2** to save the game from most screens; press **F3** to load a saved game from most screens.

### MAIN MENU HELP (0x0A1400, 0x0A140F)

The buttons on the command bar at the right allow you to: play **Hyper Melee** (the space combat action game); begin the **Star Control 3 adventure game**; load a previously saved game; or exit Star Control 3.

### HYPER MELEE HELP (0x0A152A, 0x0A153D)

- The buttons on the command bar at the right select and configure player options and fleets, begin Hyper Melee, and return to the main menu.
- Player 1 uses the top 4 buttons to set up his controls and fleet; Player 2 uses the next 4. The 4th button in each set is used to choose fleets. Once every human player has chosen a fleet, the fight button starts a battle.
- In Melee, Player 1's race, crew, ship and hits are displayed on the top left of the screen; Player 2's on the top right.
- Keys: `Esc` Reconfigure; `F4` Lightning Mode on/off; `F5` Isometric / Overhead view; `F6` Isometric View Star Plane on/off; `F7` Overhead View Scrolling: Continuous / Jump; `F8` Zoomed / Complete view.

### QUADRANT MAP (0x0A18DA, 0x0A18E9, 0x0A199E, 0x0A1A19, 0x0A1B97)

- The Quadrant Map gives your bearings, lets you navigate between the star systems in the Kessarri Quadrant, and shows the status of your colonies.
- It shows all of the stars in the Kessarri Quadrant; the map is actually a flat window into a three dimensional space.
- The green reticule shows the current location of your command fleet. Your command fleet consists of your colony ship and any other League ships traveling inside the colony ship's warp bubble. Your colony ship is the only League ship capable of traveling between the stars; the only way to get other ships from one star system to another is to have them join the command fleet.
- The game clock shows how much time has passed since the beginning of the game. Speed up or slow down the rate at which game time passes by clicking on the game clock and then moving the slider; move the slider from left to right to increase the rate. Click anywhere outside the slider to restart the clock.

### NAVIGATION FROM STAR TO STAR (0x0A1CFC, 0x0A1D19, 0x0A1E35, 0x0A2118, 0x0A2288, 0x0A2310)

- To navigate from one star to another, click on the map to enter Navigation Mode and move the cursor to select the destination. The destination range and fuel cost are shown. Click on a star to warp there (assuming that you are in range). Right click to exit Navigation Mode.
- The color assigned to a star shows whether it is within range: **Green** — enough fuel to go there **and return** to the current location; **Red** — a **one-way** trip only (you can go there but not come back, which is bad news if there is no fuel there — you could be stranded); **Purple** — out of range given the amount of fuel carried.
- Because the map is three dimensional, some stars inside the green circle are coded red or purple and some stars inside the red circle are coded purple. The color of the line that connects to your destination confirms how much fuel the trip will take.
- Worked example: the command fleet is at **Helios**. **Salacia** is lit up in green, so you could travel there and return on the fuel on board your colony ship; clicking the destination again engages the warp engines and all ships of the command fleet travel with the colony ship (encased in its warp bubble). **Eltanin** could be reached one way only. **Adapa** is out of range given the fuel state.

### HOW TO USE THE SECTOR MAP MENU CONTROLS (0x0A234D — the right panel buttons)

- **Rotate** button — rotates the star map in three-space; it is a toggle: click once to start the rotation and again to stop it.
- **Names** toggle — switches between the **names of the stars** and a label indicating the star's significance in the story. Unexplored stars are shown as a dot, explored stars as a `+`.
- **Text filter** — type the first few letters of a star's name; the letters appear in this window as a filter and only matching star names are displayed. Backspace erases.
- **Status information** (colonies, Precursor artifacts, ships, fuel) about all known star systems is displayed by these buttons. They are toggles; all the status buttons must be off to view the names of all the stars.
- **Colony button** — toggles colony info in known, populated systems: a small picture of each race owning colonies, a number under it (colony count), and a colored dot = alignment (green League, blue neutral, red enemy). The Earthling System contains one Human colony.
- **Artifact button** — toggles known Precursor artifact sites (a picture of an artifact next to each system where artifacts were found). The Earthling System contains no known artifacts.
- **Ship button** — toggles the number and type of ships in each known system (picture + quantity). The Earthling System contains one colony ship, three Human Cruisers, and an enemy ship.
- **Fuel button** — toggles the amount of fuel available at each colony where fuel can be refined; useful for planning travel. The Earthling System contains 1839 Fuel units at a friendly colony.

### OTHER INTERFACES / SYSTEM INTERFACE (0x0A2CC7, 0x0A2CD9, 0x0A2D8F…0x0A3B1B)

- Clicking this button opens the **System Interface**, which gives information about planets, moons, colonies and fleets inside a star system.
- The **Planetary System Interface** provides information about the planets, moons, colonies and fleets in the star system currently occupied by your Command Fleet. You can move the Command Fleet between planets and moons, create and dispatch smaller fleets, and add new ships to the Command Fleet.
- The top part shows a graphical representation of the system: the star on the far left, planets and moons from closest to farthest.
- You can "scan" planets by moving the cursor over them: resources available (higher = better), atmosphere and temperature. Different League races like different planets (icy gas giants / Earth-type / hot and heavy). Click a planet to send the Command Fleet into orbit; when it arrives the planet rotates to show the fleet is in orbit.
- The two smaller windows at the bottom are the fleet management windows: **System Radar** (left — fleets relative to planets; concentric circles = orbits) and **Fleet Window** (right — ships in the active fleet).
- Fleets: the "C" fleet is your Command Fleet; the number below/right of "C" is the ship count. Other League fleets = green plus signs, neutral = blue, enemy = red, the active fleet is yellow. Right click in the System Radar to de-activate a fleet; when none is active, click any green fleet to activate it. Click a planet or fleet in the radar to move the active fleet there.
- Clicking a fleet in the left window shows its ships in the right window.
- **Split** a fleet: select a fleet, select ships (yellow rectangles), then click a planet — a new fleet is created and proceeds to that destination. **Merge**: the reverse — select a fleet, select the ships, then click the fleet to be expanded.

### ORBIT INTERFACE (0x0A3B74, 0x0A3CC0…0x0A503F)

- The Orbit Interface is used to colonize a new planet, check your fuel status, transfer crew between ships or colonies, talk with ICOM, or interact with the artifacts and objects your ship is carrying. The button captions of the screen transitions are `Orbit Interface`, `Colony Interface`, `Control` — 0x0A3B74/0x0A3C41/0x0A3C7A.
- It is where you establish colonies and interact with your crew, the crews of the ships in your Command Fleet, the colonists on board the colony ship and on planet-side colonies, and any objects or artifacts your colony ship carries. More specifically you can: check resource units, fuel and colony landing pods on board; check the number of colonists and crew for each League race; transfer crew and colonists between the colony ship, other ships and surface colonies; interact with ICOM and carried artifacts/objects; check planet suitability for colonization by the various League races; establish a colony; establish a dig site to unearth and research Precursor artifacts; upgrade ships at a starbase using Precursor technology.
- **Top row of icons** = what the colony ship carries. First entry = resource units (RU) on board — you can seed new colonies with them; click to transfer RU between ship and colony. RU is acquired from colonies that generate excess.
- **Fuel gauge** — fuel for the warp engines; its amount dictates how far you can travel on the Sector Map. Fuel comes from friendly colonies that built refineries and is transferred automatically when you enter orbit around a planet with a friendly colony.
- **Colony landing pods** — one pod is used per new colony or dig site; friendly colonies with the right facilities produce them and transfer them on orbit entry.
- **ICOM** — the ship-wide Interconferencing and Monitoring system. For advice press `F5`, or from the Orbit Interface click the ICOM unit and pick "TALK TO".
- **Objects/artifacts** — appear in these slots when transferred aboard; click to interact.
- **Colonists row** — how many colonists you carry for each League race; click the icons to transfer colonists and crew between Command Fleet ships, the colony ship and colonies. The five small colored bars under each race picture assess planet suitability.
- **Friendly ships** — two rows for ships in the Command Fleet or in orbit around the current planet; a tiny ship icon in the corner means "in the Command Fleet"; numbers = crew on board; click to transfer crew. A colony with a starbase shows it below the colony ship; ships can be upgraded there if you found and researched the upgrade artifact and have 1000 RU (click the starbase, then the ship).
- **Thermal plasma map** — a map of the planet you orbit; colors = temperatures.
- Moving the cursor over the plasma map changes the color of the bars under the League race icons: **red** = not suitable for that race, **yellow** = barely suitable (colony possible but slow), **green** = match between the selected point and the race's needs.
- Establish a colony: click the plasma map, then the icon of the colonizing race; a colony icon appears; then transfer colonists and RU. Note: one and only one colony per planet.
- Some planets have **sensor anomalies** (red marker) that can mean buried Precursor artifacts — excavate/research them by transferring colonists to establish a dig site.
- Once a colony is set up, use the Colony Interface to establish priorities for construction and processing.

### COLONY INTERFACE (0x0A50FA…0x0A5AD0)

- This is where you manage colony development: priorities for fuel refining, colony construction, starship construction and (if appropriate) research into Precursor artifacts.
- The buildings are colony facilities; a colony starts with mines, a refinery and a factory and grows over time. Sliders near the facilities control how many colonists work there — that is, relative priorities: if all sliders are at maximum, colonists are divided equally; to give a facility priority set its slider high and others low.
- **Mine** — generates raw ore for fuel and RU. The counter at the right = stored ore (growing = producing more than used).
- **Fuel refinery** — ore → fuel for the Command Fleet between stars; more people = more fuel.
- **Ore refinery** — ore → resource units, used to build facilities and starships. The counter at the right = stored RU.
- **Factory** — uses RU to produce new colony facilities; the computer builds in the order of the highest slider; when the colony is fully built up, the factory's people drop to zero. The progress indicator = current facility and percentage.
- **Starbase** — uses RU to build new starships; progress indicator likewise.
- **Colony pod factory** — uses RU to build landing pods.
- **Research facility** — uses RU to research Precursor artifacts; progress indicator + artifact icon.

### GAME CONTROLS (0x0A5B81, 0x0A5B94)

In this interface the passage of time is suspended. Using the buttons on the command bar you can: save the current game state; load a previously saved game; adjust music, sound and voice volumes and the dialog text option; resume the current game; or quit to the main menu (to exit the game or play Hyper Melee).

The command bar captions of the adventure screen (0x0A5DF8…0x0A5E1C): **Quadrant / System / Orbit / Colony / Control**.

---

## Cross-check of the tutorial against the game data (V)

The example in the tutorial is the **starting state of a game**, and it matches the tables:

- `star_system_table` **0xB3AE8** (132 records × 0x1A): `Helios` is record **#61**, coordinates (−195, −56, −75), flags 6; the other names are in alphabetical order (`Acubens` 0, `Adapa` 1, …).
- Distances from Helios (as computed by `system_distance` 0x289B0, Euclidean in 3D):

| system | record | distance | color in the tutorial |
|---|---:|---:|---|
| Salacia | 105 | **98.6** | green (there and back) |
| Eltanin | 45 | **261.3** | red (one way only) |
| Adapa | 1 | **442.0** | purple (out of range) |

- **Fuel formula**: `galaxy_star_fuel_color` 0x1F530 computes the price as `system_distance × 0x28 (40)`; codes 10 = there and back, 0xC = one way only, 0x5F = unreachable (`SC3_analysis\notes\screens.md`). For the starting fuel stock this gives: Salacia 98.6·40 ≈ 3944 (round trip), Eltanin 261.3·40 ≈ 10452 (one way), Adapa 442·40 ≈ 17680 (out of range) — that is, the starting stock is ≈ 10 000…17 000 (U: the exact value is to be taken from the `RESTART.DAT` save).
- **Clock**: `clock_format` 0x27E20 prints `"Day %d, %03d:%02d"` from `world_day + 1` and `world_time` (`time/100` hours : `time%100` minutes) — exactly like the "day 2, 557:45" reported by a user. The format string in the EXE: 0x0A6308.

## Screen map (V, `SC3_analysis\notes\screens.md`)

One cycle is `game_interface_loop` 0x14940 (`ui_get_event` → `gui_dispatch_event` 0x234B0 → `interface_redraw` 0x147A0 → `production_advance`/`digsite_advance`). The mode is held in `DAT_000aee99`:

| mode | screen | handler | drawing |
|---|---|---|---|
| 1 | **Quadrant Map** (sector map) | `galaxy_map_handle_event` 0x20BC0 | `galaxy_map_redraw` 0x206D0, labels `galaxy_draw_star_labels` 0x20500, status `galaxy_draw_star_info` 0x201B0 |
| 2 | **System** | `system_view_handle_event` 0x232F0 | `system_view_redraw` 0x230B0 (planets 0x22AD0, radar 0x22E40, fleet window 0x221E0) |
| 3 | **Orbit** (orbit/planet) | `orbit_view_handle_event` 0x194D0 | `orbit_view_open` 0x1B3E0 + "plasma" 0x1E900/0x1DED0 |
| 4 | **Colony** | `colony_view_handle_event` 0x18310 | `colony_view_open` 0x18FE0 / `colony_view_redraw` 0x18950 |
| 6 | **Menu / Control** | menu 0x16130 | — |

Sector map state: `0xB4850` current system, `0xB2F30` star under the cursor, `0xB2F32` navigation mode, `0xB2F3C` the **rotation angle** (the "vortex" animation), `0xE1558` name filter. Projection `galaxy_project_stars` 0x1F820 → `0xE1568` (sx, sy, depth), color by depth `galaxy_star_depth_color` 0x1F460, color by fuel `galaxy_star_fuel_color` 0x1F530. There are 11 buttons starting at `0xB2F64`, six of them toggles; the state is the frame number (`widget1_get_frame` 0x242C0) and is stored in the INI under `[SECTOR] 1..6` (0x1F210/0x1F2F0) — these are exactly the "rotation", "names/significance", the filter and the four status toggles (colonies/artifacts/ships/fuel) from the tutorial.

The clock window is the widget area 0x27E80 → `clock_format`.

## The world model (V, `SC3_analysis\notes\world.md`)

- **SYST** 0xB3AE8, 132×0x1A: name (`char*`), flags +8, x/y/z +0xA/+0xC/+0xE, planet count +0x10, +0x12 (into the save), first planet id +0x14, map coordinates +0x16/+0x18.
- **PLAN** 0xB5A90, 1028×0x2C: system +0, flags +2, picture-id +4 (32 rotation frames), mass +0xC, temperatures +0x10/+0x14, surface seed +0x18, properties +0x18..+0x1B, coordinates +0x22/+0x24. The table has been dumped: `SC3_analysis\data\planets.bin`.
- **COLO** (colonies, dynamic array `DAT_000c10a4`): planet, flags, side, race, stock, RU, 12 priority weights, 4 rate bytes, research.
- **RACE** 0xB3640 (29×0x15): flags, class/side, planet preferences.
- **FLEE** (fleets, `DAT_000c0eb8`): system, planet, flags (0x80 busy, 0x40 in transit, 0x20 in orbit), destination, x/y, vx/vy, arrival time, side, up to 0x2B ships.
- **DIGS** 0xB3360 (dig sites), **OBJS** 0xB49C0 (artifacts carried), **QUEU** 0xDF930 (event queue {callback, day}); time: `world_day` `DAT_000e5820`, `world_time` `DAT_000e5824`, speed `DAT_000e5818`.
- The world driver 0x14940: once per second `production_advance` 0x2E180 + `digsite_advance` 0x28110, twice per second `fleet_update_all` 0x2C3F0, every frame `clock_advance` + `queue_run_due_events`.
- Economy: `colony_apportion_points` 0x2E030 → `colony_production_tick` 0x2E210 → `colony_run_action` 0x2E2F0 (types: 2/0xB ship, 3 RU, 5 population, 6 research, 8 processing, 9 artifact); collection `colony_collect_ru` 0x2DCE0.
- Fleets: `fleet_create` 0x2BC30, `fleet_set_destination` 0x2BF40, `fleet_arrive` 0x2C930, `fleet_meet` 0x2C6A0, `battle_autoresolve` 0x2CC00, `encounter_start_dialog` 0x2CBD0.
- Planet names: `planet_format_name` 0x2B750 ("Acubens 3b").

---

> The layout of the screen elements (buttons, panels, windows, sprites) is covered in `docs/subsystems/screens.md`.

## What already exists for the reconstruction

- **Data**: 132 systems with coordinates and names, 1028 planets with pictures/mass/temperature/properties, 29 races with preferences, 47 starting fleets (0xC0ECC), 26 starting colonies (0xC10DC), the race × race strength matrix (0xC0B68) — everything is dumped or read in place.
- **Code**: all screens are named and bound to addresses, the screen state is known, and the formulas (distance, fuel price `dist·40`, clock, planet suitability) have been extracted.
- **Texts**: the full tutorial (above).
- **Seeds**: the dialog and intro simulators already show how to build screens on real data (Tk + PIL, 640×480, palettes from `.PIC`).

## Reconstruction plan (stages, each with acceptance criteria)

1. **G1. World model and clock.** Load SYST/PLAN/RACE plus the starting fleets/colonies from the EXE, implement `world_day`/`world_time`/speed, `clock_format` (check: the string "Day 1, 000:00", and with acceleration "day N, H:MM") and the event queue.
2. **G2. Quadrant Map (static + rotation).** 132 stars by 3D projection (angle 0xB2F3C), the green reticule = the current system (Helios), buttons: rotation (toggle), names/significance, filter by leading letters, 4 status toggles; the clock in the bottom right/left corner. Acceptance: the starting view as in the game (Helios, a visible scatter of stars), smooth rotation.
3. **G3. Navigation Mode (right click / click on the map).** Star colors by fuel (green/red/purple from `galaxy_star_fuel_color`), the range circle/line, the travel price; a click on the target → warp: fleet in transit, arrival time, an event on arrival.
4. **G4. System Interface.** Planets by distance, cursor scanning (resources/atmosphere/temperature), click → orbit; the radar with orbits and fleets, the fleet window, split/merge.
5. **G5. Orbit/Colony minimum.** Plasma map (diamond-square 0x1E900), race suitability, founding a colony (1 per planet), the colony screen with facilities and sliders, production.
6. **G6. Save games** (the `SAV` chunks are already described) — so that we can start from test states instead of from scratch.

## Open questions

1. **Starting fuel**: the exact value from `RESTART.DAT` (dump the save) — together with the formula `dist·40` this gives verifiable bounds (Salacia ok, Eltanin one way).
2. **Fleet speeds and travel time**: `fleet_get_speed` 0x2BF30 / arrival time (+0x1A) — the formulas still have to be extracted (U).
3. **Map rotation**: 0xB2F3C is the angle; the step/direction and the "vortex" of points (projection 0x1F820) have to be reproduced exactly (U: where exactly the increment happens).
4. **What the status block of each star shows** (flags 0xE1CC0..0xE1CCA from `galaxy_star_info_flags` 0x20010) — clear from the tutorial, but the bits have not been verified.
5. **The order of the starting movies** is already fixed, but the link "movies → first Quadrant Map screen" in the code (`FUN_00010320` → `game_interface_loop`) still requires verification.

## Flight to a planet: colors, markers, dialog, orbit (V)

The rules were taken from the code (`fleet_set_destination` 0x2BF40, `fleet_update_all` 0x2C3F0, `fleet_arrive` 0x2C930, `orbit_enter_planet` 0x19220, `race_dialog_start` 0x56460) and cross-checked against the reference frame `Pics\Screens\StarSystem_Helios.png`; the layout details are in `docs/subsystems/system-screen.md`.

**Who lives where** (the planet dot color in the radar): race class 0 → bright green (own/allied colony), 1 → turquoise (neutral), 2 → red (enemy), no colony → gray. The race class is stored in `RACE+2` and, when relations change, is propagated to fleets/colonies/planets (`race_set_class` 0x28440); in the radar and the fleet window it is used as an index into the color table.

**Fleets** are not drawn as a picture but as a "plus" with a leader line: a 5×5 plus, the tail `(x+2,y+2)→(x+4,y+4)→(x+7,y+4)`, a label `C` (command fleet) or `U`, and the race number. The color depends on the class and on whether the fleet is selected: unselected fleets are drawn in dark shades (dark green / dark turquoise / dark red / dark violet), the selected player fleet is **yellow**. The icon is "attached" to the point of its own planet (slots `+4, −12, +16, −24` on X and `+4+8k` on Y).

**How to get to a planet**: clicking a planet while the player fleet is selected sets a destination (the "in transit" flag); the fleet flies at a speed of 0x3C00000 (the others 0x2800000 in the same units) and calls `fleet_arrive` on arrival.

**What happens on arrival:**

1. the fleet clears the "in transit" flag and receives the "in orbit" flag;
2. if the arriving fleet is the player's → `orbit_enter_planet`: the planet becomes the target of the **Orbit** screen (the planet surface becomes available), flag 6 is set (`0x0006` — explored/contact; "visited" is tracked separately as bit `0x100` in `planet_is_visited`), RU/objects/research/artifacts are collected, and the screen receives a redraw event;
3. **if the planet has a colony** — a conversation with the colony's race is started (`first_contact_colony` → `race_dialog_start(race, «default topic», 1)`) and the planet receives the "contact established" flag; **if there is no colony, no dialog screen opens**;
4. the conversation may not happen even if the colony exists: `race_dialog_start` looks the race up in the dialog table (28 records × 0x11) and takes the slot's "default topic"; if the race is not in the table or the topic returned "no topic" (`0xffff`), the screen does not appear. That is why there is no conversation with the conquered K'tang (allies): their script offers no topic in that state;
5. if there are foreign fleets in the system, "meeting" pairs are marked, and on arrival a skirmish may start: an auto-resolved battle (`battle_autoresolve`) or an interactive battle as the fleets close in (`fleet_meet`).

### Fleet control rules (V, `docs/subsystems/system-screen.md`)

- **only your own fleets (green, class 0) can be moved**; a foreign fleet can be selected with a click — its composition opens in the fleet window, but no move order is given;
- the active fleet is highlighted yellow; the **right button** in the radar de-activates it (releasing the left button does not drop the focus); when nothing is active, clicking a green fleet makes it active;
- **clicking a planet** — the active fleet flies to it (if it is already there, orbit is re-entered);
- **clicking a fleet** — the active fleet flies to meet that fleet;
- **split**: select ships in the fleet window (yellow rectangles) → click a planet: a new fleet is created from the selected ships and flies there;
- **merge**: select ships → click the fleet to join: the new fleet flies to it and on meeting the ships transfer into the target fleet **one at a time, up to 25**; the emptied fleet disappears;
- if the classes of the meeting fleets differ, a dialog or a battle occurs instead of a merge;
- on the radar the ship count always stands next to the fleet icon, and the fleet window shows which ships they are (grouped by race/upgrade).
