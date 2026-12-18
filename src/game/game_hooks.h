/* What the ported code calls and the port does not have yet.
 *
 * Every function here exists in the original and belongs to a subsystem that has
 * not been ported (the UI, the screens, the galaxy map, the sound, the fleet
 * movement of wip/fleetwip.c).  They answer the way a game without those
 * subsystems can and record what was asked, so a self test can tell "not ported"
 * from "not called".
 *
 * Artifacts, resources, research and dig sites are NOT here any more: they are
 * ported in src/game/game_objects.c.
 */
#ifndef SC3_GAME_HOOKS_H
#define SC3_GAME_HOOKS_H

#include "sc3/sc3_types.h"

/* the keyboard, the mouse and the event queue: where the ported screen waits */
#include "game_input.h"

/* Counters of the not-yet-ported subsystems. */
extern int hook_ui_events;              /* ui_post_event calls */
extern int hook_fleet_arrivals;         /* fleet_arrive calls  */
extern int hook_text_pages;             /* "- MORE -" waits    */
extern int hook_dialog_slots;           /* dialog node/list callbacks and dyn handlers */
extern int hook_widget_kinds;            /* widget kinds 1, 3, 4, 5, 6 (not ported)   */
extern int hook_dialog_choices;         /* times an answer list was asked              */
extern int hook_artifact_verbs;         /* asks for an artifact verb (0x29C60..0x2B4C0) */
void hooks_reset(void);

/* The random generator is ported now, in its own module (it was a stand-in:
 * the original's `sub_06171C` is the C runtime's `rand` over a variable of the
 * image, see game_random.h). */
#include "game_random.h"
#include "game_iface.h"     /* the interface modes */

/* The game's millisecond counter (the PIT/AIL timer of the original); the port
 * takes it from the portable clock. */
int  get_ticks(void);

/* --- the subsystems that are not ported yet ------------------------------
 * Their signatures are the original ones, so a ported caller compiles unchanged.
 * The keyboard, the mouse and the UI event queue are NOT here any more: they are
 * ported in game_input.h. */

void galaxy_post_refresh(void);
void play_sfx(short n, int loops, void *eos);
/* The fleet movement and the encounters are real now: `fleet_arrive`/`fleet_meet`
 * are game_fleet.c's, the encounter state and the .Q-free battle are
 * game_encounter.c's, and `orbit_enter_planet` is the orbit view's.  The
 * scenario's two meeting handlers (`sub_011e70`/`sub_011e80`) are story
 * functions and live in game_story.h. */

/* --- the dialogue engine's unported neighbours ---------------------------
 * A dialog table entry is a pair of data fields and *code pointers*: the
 * per-race slots (../src/dlg00.c .. dlg27.c, `race_dialog_table[i].topic/run/
 * voice`), the callback table at 0x0D2F70 / 0x0D7D8C (indexes stored in the
 * node and list records) and the 667 dynamic handlers at 0x0CA9E8 together with
 * the computed texts at 0x0CA9C0.  The port keeps the indexes and answers with
 * these stand-ins, which count what was asked - so a test can tell "the tree
 * reached a callback" from "the tree does not". */
void dialog_node_slot(int index, unsigned short node);
void dialog_list_slot(int index, unsigned short list, unsigned short item);
unsigned short dialog_dyn_node(int index, unsigned short node);   /* the next node */
unsigned char *dialog_dyn_text(unsigned short index);             /* 0xCA9C0[i]    */

/* The sound is ported (P2): `play_sfx`, `sfx_*`, `music_*` and `voice_*` are
 * game_audio.h's now, and every ported caller keeps compiling through this
 * include. */
#include "game_audio.h"

/* The save primitives and the whole file live in game_saveload.h. */

/* The movies (P3): the .Q player, the story's message movies and the dialogue's
 * clips are game_movie.h's now. */
#include "game_movie.h"

/* The game-over screen (P7): the texts and the screen are game_gameover.h's
 * now; the credits are game_credits.h's; LEGEND.INI is game_ini.h's; the help
 * screens are game_uihelp.h's (`show_help_screen` and its four helpers). */
#include "game_gameover.h"
#include "game_credits.h"
#include "game_ini.h"
#include "game_uihelp.h"

/* The mouse cursor and the status bar of the original (mousedrw.c, uiwidget.c).
 * The game's software cursor is not drawn - the window's own cursor is - so
 * these are no-ops.  The mouse itself IS ported (game_input.h). */
void set_cursor_shape3(void);
void set_cursor_arrow(void);
void hide_mouse_cursor(void);
/* ../src/vidpres.c: "present the page, with the cursor over it".  The port
 * presents a whole frame from the backend, so this is the no-op the movies'
 * and the credits' ported bodies call where the original redraws the cursor. */
void present_screen_cursor(void);

/* The tooltip a screen's widgets raise is ported now (game_widget.h:
 * `gui_draw_tooltip`, 0x23680) - it is the same body that draws the clock. */

/* --- the game's menus and save/load (../src/uivol*) -----------------------
 * The help screens are ported (`game_uihelp.h`), and the volume control too:
 * `game_volume.h` has `ui_volume_control` (`../src/wip/uivolwip.c`, 0x16400)
 * and `ui_draw_slider` (`../src/wip/upanwip.c`, 0x16330) - F5 and the mode-6
 * menu's Volume entry open the panel.  The save and load *dialogs* live in
 * `game_savedlg.h` (`save_game_dialog`, `load_game_dialog`,
 * `any_save_file_exists`). */

/* --- the main menu's entries (../src/mmenu.c) ----------------------------
 * New Game and Load work, and the melee set-up screen (0x36E40) is ported now
 * (`hyper_melee_screen` lives in game_melee_hm.h) as the credits is
 * (game_credits.h).  The player configuration files (0x2EF20) are ported too -
 * `load_player_configs` is `game_player_cfg.h`'s (`../src/wip/plcfgwip.c`), the
 * body that reads LEGEND.INI's PLAYER1=/PLAYER2= lines and fills the melee's
 * device, key, joystick, serial and modem state; the third thing New Game does -
 * the story prologue - is ported in game_story.c. */

/* --- the artifact verbs' neighbours (../src/artverb*.c) ------------------
 * A verb prints its text into the current text context, and a few of them do
 * something the port has no subsystem for: wait for the player to read it
 * (`sub_015fd0`).  The encounter set-up and the game-over screen are ported
 * now (`encounter_start_dialog` is game_encounter.h's, `game_over_screen` is
 * game_gameover.h's), as are the story functions the verbs schedule
 * (game_story.h). */
int  sub_015fd0(int ticks);                      /* 0x15FD0: wait for an event  */

/* LEGEND.INI is ported now: the parser, the reader and the writer live in
 * game_ini.h (`../src/ini.c`); the melee screens' PLAYERn= lines go through it. */

/* The screenshot of `../src/pcxshot.c` is ported now: `save_screenshot_pcx` and
 * the PCX writer live in game_pcx.h (the two image strings, the RLE and the
 * 768-byte palette).  The header keeps it in the include path of the screens. */
#include "game_pcx.h"

/* The millisecond timer of ../src/timer.c, on the port's clock. */
void set_timer(int ms);
int  timer_expired(void);
/* 0x619B0: wait for `ms` ticks of the same clock (a busy wait in the original,
 * with a 1 500 000 spin guard for a machine whose timer does not move). */
void delay_ticks(int ms);

/* The story (`../src/story.c` .. `story8.c`, 0x10320-0x12D3F) is ported: its
 * callbacks, its fleet handlers and the six hooks they install are in
 * game_story.c / game_story.h.  What it still leans on from here is the screens
 * it talks to: `show_message_by_id`, `set_viewport` and
 * `sub_013cb0`/`sub_013cf0`; the game-over screen and the credits are ported
 * (game_gameover.h, game_credits.h). */

/* The game-over screen (../src/gameover.c) is game_gameover.h's now; what is
 * left of that file here are the story's slot helpers.  The encounters
 * themselves are ported - game_encounter.h. */
char quests_all_done(void);
char quest_any_planet_marked(void);
void orbit_planet_mark(void);

#endif /* SC3_GAME_HOOKS_H */
