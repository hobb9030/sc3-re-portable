/* HyperMelee's screen: `../src/wip/hmscrwip.c`'s `hyper_melee_screen` (0x36E40-
 * 0x387CF), the "Restart Game?" dialog of `wip/mrestwip.c` (0x330B0-0x335AF,
 * 185 -> 2 differing lines in its rewrite round) and the one screen helper of
 * `../src/radio.c` (`melee_clear_screen`, 0x31D40's module).
 *
 * The screen is the menu's first entry: the twelve buttons of the menu bar
 * (`game_melee_menubar.c`) plus the fleet editor (`game_melee_fleetset.c`) and
 * the battle itself (`game_main_loop`).  Its own words: "Buttons: 0 and 5 the
 * kind of player 1 and 2 (human, computer, remote: each press moves to the
 * next), 1-3 and 6-8 their three items (human: keyboard, joystick, mouse;
 * computer: standard, good, awesome; remote: modem, network, cable), 4 and 9 the
 * fleet of each side, 10 fight, 11 quit (or restart during a battle).  Every
 * choice is written to LEGEND.INI as a line PLAYERn=...  Pressing the item
 * already chosen opens the setup of the device (melee_device_setup_dialogs).
 * Only one player may have the mouse.  Fight is enabled when each human side
 * has ships.  Keys: Enter, Esc, 1 and 2 the fleets, F fight, Q quit (no battle
 * running), R restart (a battle running), F1/F12 help, up and down, Print
 * Screen."
 *
 * Port notes:
 *  - the image's variables are reached through MELEE_AT (the battle binds the
 *    image): `melee_menu_hidden` 0x0C15F0, `dat_0c15ee`/`dat_0c15ef`
 *    0x0C15EE/F, `dat_0c15f2` 0x0C15F2, `dat_0e5e3e` 0x0E5E3E, the link's state
 *    (`melee_set_link`) and the legacy player settings (`modem_mode` 0x0C2D60,
 *    `serial_port` 0x0C2D58, `serial_baud` 0x0C2D5C, `modem_number` 0x0C2D64);
 *  - `ini_set`/`ini_delete` (LEGEND.INI's writer, `../src/ini.c`) are the
 *    port's stand-ins: the file system of the writer does not exist here, so a
 *    choice is made in the port's memory only (game_hooks.c);
 *  - `melee_device_setup_dialogs` (`wip/mdevswip.c`, the device screens) is a
 *    documented stub until the input-devices slice: the choice itself works,
 *    the per-device dialog it would open does not yet;
 *  - the drafts' `struct ev` is `struct ui_event`, and `melee_no_button_label(p)`
 *    is the matched `melee_no_button_label()` (its argument is ignored);
 *  - `player_input[p].buttons` is the one `player_input` array of the port
 *    (game_menubar.h) and the three device functions come from game_input.h.
 */
#ifndef SC3_GAME_MELEE_HM_H
#define SC3_GAME_MELEE_HM_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_HM_MENU_HIDDEN_VA   0x000C15F0u   /* melee_menu_hidden           */
#define SC3_HM_READY_SAVED_VA   0x000C15EFu   /* dat_0c15ef: the saved ready */
#define SC3_HM_MODEM_PICK_VA    0x000C15F2u   /* dat_0c15f2: the link choice */
#define SC3_HM_MODEM_COPY_VA    0x000E5E3Eu   /* dat_0e5e3e: the copy the
                                               * screens after it read         */
#define SC3_HM_MODEM_MODE_VA    0x000C2D60u   /* int: 1 = dial               */
#define SC3_HM_SERIAL_PORT_VA   0x000C2D58u   /* int                         */
#define SC3_HM_SERIAL_BAUD_VA   0x000C2D5Cu   /* int                         */
#define SC3_HM_MODEM_NUMBER_VA  0x000C2D64u   /* char[]                      */

/* The image's strings the screen writes and draws. */
#define SC3_HM_STR_SCORE        0x000A8DD4u   /* "%4d"                       */
#define SC3_HM_STR_MOUSE        0x000A8EE8u   /* "PLAYER%d=MOUSE %c %c\r\n"  */
#define SC3_HM_STR_MODEM_A      0x000A8F0Cu   /* "PLAYER%d=MODEM %d %5d A\r\n" */
#define SC3_HM_STR_MODEM_D      0x000A8F28u   /* "PLAYER%d=MODEM %d %5d D%s\r\n" */
#define SC3_HM_STR_CABLE        0x000A8F44u   /* "PLAYER%d=CABLE %d %5d\r\n" */
#define SC3_HM_STR_KEYBOARD1    0x000A8F5Cu   /* "PLAYER%d=KEYBOARD%d %s %s %s %s %s\r\n" */
#define SC3_HM_STR_AWESOME      0x000A8F84u   /* "PLAYER%d=AWESOME"          */
#define SC3_HM_STR_GOOD         0x000A8F98u   /* "PLAYER%d=GOOD"             */
#define SC3_HM_STR_STANDARD     0x000A8FA8u   /* "PLAYER%d=STANDARD\r\n"     */
#define SC3_HM_STR_JOYSTICK1    0x000A8FBCu   /* "PLAYER%d=JOYSTICK%d %3d %3d %3d %3d\r\n" */
#define SC3_HM_STR_STANDARD2    0x000A8FE4u   /* "PLAYER%d=STANDARD"         */
#define SC3_HM_STR_GOOD2        0x000A8FF8u   /* "PLAYER%d=GOOD\r\n"         */
#define SC3_HM_STR_NETWORK      0x000A9008u   /* "PLAYER%d=NETWORK\r\n"      */
#define SC3_HM_STR_AWESOME2     0x000A901Cu   /* "PLAYER%d=AWESOME\r\n"      */
#define SC3_HM_STR_KEYBOARD2    0x000A9030u   /* "PLAYER%d=KEYBOARD%d %s %s %s %s %s\r\n" */
#define SC3_HM_STR_JOYSTICK2    0x000A9058u   /* "PLAYER%d=JOYSTICK%d %3d %3d %3d %3d\r\n" */

/* The image's variables. */
extern unsigned char *melee_ready_saved_ptr(void);      /* 0x0C15EF          */
extern unsigned char *melee_modem_pick_ptr(void);       /* 0x0C15F2          */
extern unsigned char *melee_modem_copy_ptr(void);       /* 0x0E5E3E          */
extern int *melee_modem_mode_ptr(void);                 /* 0x0C2D60          */
extern int *melee_serial_port_ptr(void);                /* 0x0C2D58          */
extern int *melee_serial_baud_ptr(void);                /* 0x0C2D5C          */
extern char *melee_modem_number_str(void);              /* 0x0C2D64          */

/* The name of a scan code: `key_names` (0x0C13EC) is an array of pointers into
 * the image, so the port resolves the string behind one. */
extern char *key_name(int scan);

/* --- ../src/radio.c ------------------------------------------------------ */
void melee_clear_screen(void);

/* --- wip/mrestwip.c: "Restart Game?" ------------------------------------- */
/* 1 = OK, 0 = Cancel.  The box is erased to the starfield afterwards. */
char melee_restart_confirm_dialog(void);

/* --- wip/mdevswip.c: the device setup (the next slice) --------------------
 * A documented stub: the screen's choice works, the per-device dialog (keys,
 * joystick calibration, mouse axes, the link's settings) is not ported yet. */
void melee_device_setup_dialogs(unsigned short p);

/* --- wip/hmscrwip.c: the screen ------------------------------------------ */
void hyper_melee_screen(void);

/* The port's own: the screen's loop has no exit a headless driver can press
 * (its only ways out are the Quit entry and Esc), so a driver may give it a
 * frame budget.  0 = no budget, which is what the game has.  The second and
 * third report how the last run left: "quit" (Esc / Quit / a battle that
 * ended), "budget" (the port's own exit), or "-". */
void hyper_melee_set_frame_limit(int frames);
int  hyper_melee_frames(void);
const char *hyper_melee_left_by(void);
/* What the screen had when it left: 0 the bar's buttons, 1 Fight live, 2/3 the
 * two fleets' ship counts, 4/5 their scores, 6 whether the fleet directory held
 * a FLEET*.SAV.  Taken inside the screen (the caller's `ui_button_count` is the
 * main menu's again by then). */
int  hyper_melee_record(int i);

#endif /* SC3_GAME_MELEE_HM_H */
