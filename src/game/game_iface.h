/* The game's interface shell - ../src/iface.c and ../src/ifkeys.c
 * (SC3.EXE 0x14530-0x14CCF).
 *
 * The game is not a set of screens a driver opens: one loop owns an *interface
 * mode* and calls the screen of that mode.  The modes are
 *
 *   0 none                    1 the galaxy map     2 the system screen
 *   3 the orbit view          4 the colony screen  6 the fullscreen menu
 *
 * `interface_set_mode` does not switch directly: it posts event 0x100 (the
 * current mode leaving) and remembers the new one (`dat_0aee9a`); the loop then
 * runs `interface_redraw` for it.  `interface_push`/`interface_pop` stack a view
 * on top of the current one (the orbit view over the system screen, the
 * dialogues over everything) by counting `interface_depth` and freezing the
 * clock.
 *
 * Ported here:
 *
 *   interface_reset / _set_mode / _is_mode / _set_pending_mode /
 *   _get_pending_mode / _is_running / _stop, restore_loaded_view,
 *   interface_push / _pop, the fullscreen counter,
 *   `interface_redraw` (0x147A0: the per-mode dispatcher, and the 0x80/0x100
 *   handling that every entering and leaving screen goes through),
 *   `interface_key_handler` (0x14B00: the keys and the widget events every mode
 *   sees before its own handler - screenshot, help, save, load, volume, the ICOM
 *   call, Esc for the menu, and the game-speed slider),
 *   `game_interface_loop` (0x14940: the loop over `ui_get_event`),
 *   init_game_subsystems / shutdown_game_subsystems.
 *
 * What is still a counted stand-in: the sound the loop starts, the save/load and
 * the help screens the keys open (see game_hooks.h), the galaxy map's INI
 * toggles and `gui_draw_tooltip`.
 */
#ifndef SC3_GAME_IFACE_H
#define SC3_GAME_IFACE_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "game_input.h"     /* struct ui_event */

/* The event types the interface itself posts, ../src/uievent.c. */
#define SC3_EV_ENTER_VIEW  0x80     /* a screen is entered (`interface_redraw`)  */
#define SC3_EV_LEAVE_VIEW  0x100    /* ... and left                              */
#define SC3_EV_FRAME       0x400    /* one frame passed                          */
#define SC3_EV_WIDGET      0x2000   /* a widget posted: key = kind, f8 = index   */
#define SC3_EV_REFRESH     0x4000   /* a screen asks itself to refresh           */

/* the mode of the interface */
int  interface_mode_get(void);
char interface_is_mode(char m);
void interface_set_mode(char m);
void interface_set_pending_mode(char m);
void interface_set_mode_direct(char m);   /* the image's plain `interface_mode` */
char interface_get_pending_mode(void);
char interface_next_mode_get(void);   /* dat_0aee9a: the mode being entered */
void interface_reset(void);
char interface_is_running(void);
void interface_stop(void);
int  interface_depth_get(void);

/* 0x14940's building blocks */
void interface_push(void);
void interface_pop(void);
void restore_loaded_view(void);
void interface_enter_fullscreen(char full);
void interface_leave_fullscreen(void);

/* 0x14B00: the keys and widget events every mode sees first.  Returns 1 when
 * the event was consumed (the mode's own handler must not see it). */
char interface_key_handler(struct ui_event *e);

/* 0x147A0: hand one event to the screen of the current mode, and run the
 * 0x80/0x100 bookkeeping every entering and leaving screen needs. */
void interface_redraw(struct ui_event *e);

/* 0x14940: the whole game - the loop the port's `--play` runs.  Returns when a
 * screen stops the interface (`interface_stop`, i.e. the menu's Quit). */
void game_interface_loop(void);

/* The start-up of a game: ../src/iface.c:269 and :289. */
void init_game_subsystems(void);
void shutdown_game_subsystems(void);

/* The two templates the interface itself owns, bound inside the image:
 * the clock widget every mode shows (0x0AEE9C) and the game-speed slider
 * (the group 0x0AEEB4 and the slider 0x0AEF00).  0 on success. */
int  interface_init_world(const sc3_data *data);
int  interface_world_ready(void);

/* The game-speed slider's state, for the tests: 1 while it is open. */
char interface_speed_slider_open(void);

/* How many frames `game_interface_loop` has run and why it stopped, for a
 * driver that must not loop forever without a window. */
int  interface_loop_frames(void);
/* the colony count the session started with (the menu frees it at the end) */
int  interface_loop_colonies(void);
/* the fleet array's size at the same moment */
int  interface_loop_fleets(void);
void interface_loop_set_frame_limit(int frames);
/* PORT-ONLY: called at the end of every pass of the loop - a window run waits
 * there for its next presented frame.  The original's loop has no wait (its pace
 * was the machine's), so without one every per-pass quantity - the galaxy map's
 * turn, one degree a pass - runs at CPU speed.  NULL (the default) = no pacing,
 * as the headless runs and the tests have it. */
void interface_loop_set_pace(void (*fn)(void));
/* the mode the loop was in at its last frame boundary (the shutdown branch
 * zeroes `mode`, so the driver cannot read it afterwards) */
char interface_loop_last_mode(void);
/* how many times each mode was entered - the self test uses it to see the loop
 * switch screens on its own */
int  interface_loop_mode_entries(int m);
/* the loop frame a mode was first entered on (0 = never) - what the scripted
 * playthrough's acceptance measures: every screen reached at a fixed frame */
int  interface_loop_mode_first_frame(int m);
/* PORT-ONLY, for the oracle: when set, the loop saves the game to `path` at its
 * end, the moment the menu is about to free the scenario (`--state-save-loop`).
 * The state is the same format the DOS build writes. */
void interface_loop_set_end_save(const char *path);

#endif /* SC3_GAME_IFACE_H */
