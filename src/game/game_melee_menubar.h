/* The battle's (HyperMelee's) menu bar.
 *
 * Ported from:
 *   ../src/menubar.c          player_category_icon, melee_no_button_label,
 *                             melee_player_labels_setup (0x30ED0-0x3104F, matched)
 *   ../src/wip/menubarwip.c   melee_menubar_setup (0x31050-0x311EF; the draft
 *                             `equiv.py` calls EQUIVALENT on 100 runs, 79 % of
 *                             the original's instructions)
 *   ../src/mchoice.c          melee_player_choice_loop (0x311F0-0x3169F, matched)
 *   ../src/meleemnu.c         melee_player_submenu_draw (0x316A0-0x316FF, matched)
 *   ../src/mmenubar.c         melee_menubar_redraw (0x31700-0x31B0F, matched)
 *
 * The bar is the right column of the HyperMelee screen: twelve buttons at
 * x 0x259, 0x24 x 0x24 (`../src/names.csv`: `menubar_rows`, the y of each button
 * in `_TEXT` at 0x2FD00 because wcc386 puts an initialised local array there):
 *
 *     0  Player 1's device            6  Player 2's standard computer item
 *     1  Player 1's keyboard          7  ... good ...
 *     2  Player 1's joystick          8  ... awesome ...
 *     3  Player 1's mouse             9  Player 2's fleet
 *     4  Player 1's fleet            10  Fight
 *     5  Player 2's device           11  Quit (in the menu) / Restart (in a battle)
 *
 * which of the tooltips a button carries depends on the player's category (0
 * human, 1 computer, 2 remote) - `melee_player_labels_setup` - and on the
 * battle's state; `melee_menubar_setup` fills the twelve records, disables the
 * ones the moment does not allow (Fight without two fleets, a fleet that is not
 * ready, a mouse player whose partner is at a mouse too, a link's devices) and
 * `melee_menubar_redraw` draws the whole screen: the starfield, picture 3, the
 * twelve buttons in their state's colour, the disabled ones with their own
 * pictures (0x25/0x27/0x29), the two submenus' items, the two scores ("%4d")
 * and the Fight/Restart/Setup picture over button 11.
 *
 * The original's own order is kept, quirk and all: `melee_menubar_setup` writes
 * "Player1 Selection"/"Player2 Selection" into buttons 0 and 5 and then calls
 * `melee_player_labels_setup`, which writes the **category's** label over both;
 * what a player reads on hover is "Human Player" / "Computer Player" / "Remote
 * Player", not the selection's name.  (`equiv.py` verified that order on 100
 * runs of the draft.)
 *
 * The port's own pieces: the image's variables are reached through MELEE_AT
 * (the battle binds the image), the two row tables are read out of the image's
 * `_TEXT`, and the three device functions the bar installs in
 * `player_input[n].button_state` are `game_input.h`'s.
 *
 * The bar has no caller yet: `hyper_melee_screen` (`../src/wip/hmscrwip.c`,
 * the next P6 slice) calls it, and so does the battle's own screen in the
 * original; the self test drives it until then.
 */
#ifndef SC3_GAME_MELEE_MENUBAR_H
#define SC3_GAME_MELEE_MENUBAR_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_menubar.h"           /* ui_button_bar, player_input, ... */

/* The image's tables of the bar: `../src/names.csv` calls them "not code" -
 * wcc386 put the original's initialised local arrays in `_TEXT`, so they are
 * read out of the code object (`sc3_data_code_at`, read only). */
#define SC3_MENUBAR_BUTTONS     12
#define SC3_MENUBAR_ROWS_VA     0x0002FD00u   /* unsigned short[12]: the y of
                                               * each button (in _TEXT) */
#define SC3_CHOICE_ROWS_VA      0x0002FD18u   /* unsigned short[2][3]: the y of
                                               * the three submenu items */
#define SC3_MENUBAR_HIDDEN_VA   0x000C15F0u   /* melee_menu_hidden */
#define SC3_MENUBAR_ENABLED_VA  0x000C15EEu   /* dat_0c15ee: a fleet is ready */
#define SC3_MENUBAR_P2_KIND_VA  0x000C15F7u   /* dat_0c15f7: player 2's device
                                               * in the story game */
#define SC3_MENUBAR_CHOICE_VA   0x000C15F4u   /* dat_0c15f4/6/8: char[2] each */
#define SC3_MENUBAR_SIDE_VA     0x000C1690u   /* dat_0c1690/92: the sides */

/* The image's strings, at the addresses the bar's code reads. */
#define SC3_MB_STR_BLANK        0x000A8C58u   /* ""                          */
#define SC3_MB_STR_QUIT         0x000A8C8Cu   /* "Quit"                      */
#define SC3_MB_STR_HUMAN        0x000A8CA0u   /* "Human Player"              */
#define SC3_MB_STR_KEYBOARD     0x000A8CB0u   /* "Keyboard Control"          */
#define SC3_MB_STR_JOYSTICK     0x000A8CC4u   /* "Joystick Control"          */
#define SC3_MB_STR_MOUSE        0x000A8CD8u   /* "Mouse Control"             */
#define SC3_MB_STR_COMPUTER     0x000A8CE8u   /* "Computer Player"           */
#define SC3_MB_STR_STANDARD     0x000A8CF8u   /* "Standard Computer Play"    */
#define SC3_MB_STR_GOOD         0x000A8D10u   /* "Good Computer Play"        */
#define SC3_MB_STR_AWESOME      0x000A8D24u   /* "Awesome Computer Play"     */
#define SC3_MB_STR_REMOTE       0x000A8D3Cu   /* "Remote Player"             */
#define SC3_MB_STR_MODEM        0x000A8D4Cu   /* "Modem Play"                */
#define SC3_MB_STR_NETWORK      0x000A8D58u   /* "Network Play"              */
#define SC3_MB_STR_SERIAL       0x000A8D68u   /* "Serial Play"               */
#define SC3_MB_STR_P1_SELECT    0x000A8D74u   /* "Player1 Selection"         */
#define SC3_MB_STR_P2_SELECT    0x000A8D88u   /* "Player2 Selection"         */
#define SC3_MB_STR_FIGHT        0x000A8D9Cu   /* "Fight"                     */
#define SC3_MB_STR_RESTART      0x000A8DA4u   /* "Restart"                   */
#define SC3_MB_STR_SETUP_P1     0x000A8DACu   /* "Setup Player1 Fleet"       */
#define SC3_MB_STR_SETUP_P2     0x000A8DC0u   /* "Setup Player2 Fleet"       */
#define SC3_MB_STR_SCORE        0x000A8DD4u   /* "%4d"                       */

/* The image's variables, as the port reaches them. */
extern unsigned char *melee_menu_hidden_ptr(void);        /* 0x0C15F0        */
extern unsigned char *melee_fleet_ready_ptr(void);        /* 0x0C15EE        */
extern unsigned char *melee_p2_kind_ptr(void);            /* 0x0C15F7        */
/* dat_0c15f4 / dat_0c15f6 / dat_0c15f8: the device, the computer's skill and
 * the link a player's submenu has chosen (0 = none). */
extern unsigned char *melee_device_choice_ptr(unsigned short p);
extern unsigned char *melee_skill_choice_ptr(unsigned short p);
extern unsigned char *melee_link_choice_ptr(unsigned short p);
extern unsigned short *melee_side_value_ptr(unsigned short p);   /* 0x0C1690 */

/* Binds the two row tables (0x2FD00/0x2FD18, in `_TEXT`).  0 on success. */
int  melee_menubar_bind(const struct sc3_data *exe_image);
int  melee_menubar_is_bound(void);

/* --- ../src/menubar.c ---------------------------------------------------- */
/* The picture of a player's category: 0xB human, 0xC computer, 0xD remote. */
int  player_category_icon(unsigned short p);
/* No label for a button of the bar: the pictures carry the text.  The
 * original's callers pass an argument it ignores (`../src/wip/hmscrwip.c` calls
 * it without a prototype); the matched body takes none. */
char *melee_no_button_label(void);
/* The tooltips of the two players' four buttons, by their categories. */
void melee_player_labels_setup(void);

/* --- ../src/wip/menubarwip.c --------------------------------------------- */
/* The twelve buttons of the bar: the image's rows, the labels and tooltips of
 * the moment, the enabled ones. */
void melee_menubar_setup(void);

/* --- ../src/mchoice.c ---------------------------------------------------- */
/* The three items of a player's submenu (device, computer skill, link): draws
 * their pictures when `draw`, and answers 1 when `sel` is the item the player's
 * choice points at. */
char melee_player_choice_loop(unsigned short p, unsigned short sel, char draw);

/* --- ../src/meleemnu.c --------------------------------------------------- */
/* One player's submenu: the category's icon, the labels, then the items. */
char melee_player_submenu_draw(unsigned short p, unsigned short sel, unsigned char flag);

/* --- ../src/mmenubar.c --------------------------------------------------- */
/* The whole screen of the bar, `sel` the entry under the highlight. */
void melee_menubar_redraw(short sel);

#endif /* SC3_GAME_MELEE_MENUBAR_H */
