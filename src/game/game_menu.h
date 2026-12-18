/* The game's own menu (interface mode 6) - ../src/imenu.c
 * (SC3.EXE 0x16040-0x1627F).
 *
 * Mode 6 is not a screen of the world: it is a small panel of five buttons that
 * appears over whatever the player was looking at, and it is the only way out of
 * a game (`interface_stop`).  Esc in any other mode enters it;
 * `interface_redraw`'s 0x100 branch calls `gui_shutdown` before the mode switch,
 * which is why the handler closes the menu by re-entering the mode it came from
 * (`dat_0aef84`) rather than by popping anything.
 *
 * The five buttons are the image's own records at `0x0AEF88` (5 x 0x1E bytes),
 * copied into the widget1 array by `interface_menu_open`.
 *
 * The yes/no box and the save and load dialogs are the save/load module's
 * (game_savedlg.c); the volume control is still a stand-in (game_hooks.h).  With
 * no player to ask, the box answers "yes" (so Quit works) and the two lists
 * cancel, which is also what leaves the Load button greyed out.
 */
#ifndef SC3_GAME_MENU_H
#define SC3_GAME_MENU_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "game_input.h"

#define SC3_MENU_BUTTONS_VA   0x000AEF88u   /* the five buttons of the panel */
#define SC3_MENU_BUTTONS      5

/* 0x0AEF84: the mode the menu returns to (writable, as in the image) */
int  menu_init_world(const sc3_data *data);
int  menu_world_ready(void);

void interface_menu_open(void);
void interface_menu_close(void);
void interface_menu_handler(struct ui_event *e);
char confirm_exit_adventure(void);

/* The record of the menu's panel, for the tests: mode and button flags. */
char interface_menu_return_mode(void);

/* The yes/no box the exit confirmation uses is the save/load dialogs' own
 * (`ui_confirm_yes_no`, savedlg 0x171B0) - game_savedlg.h. */

#endif /* SC3_GAME_MENU_H */
