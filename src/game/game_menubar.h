/* The game's start-up menu - the widget bar of the menus, its tooltips and the
 * main menu loop.
 *
 * Ported from ../src: mmenu.c (main_menu_loop, SC3.EXE 0x30A10-0x30ECF), menu.c
 * (ui_main_menu_draw and player_category_from_device, 0x30910-0x30A0F),
 * wip/menuwip.c and the decompilation of ui_main_menu_setup (0x30840),
 * uilabel.c (ui_widget_draw_label, 0x300C0), uiframe.c (ui_widget_draw_frame,
 * 0x30210), uihilit.c (ui_widget_highlight, 0x303C0), uitip.c and uitip2.c
 * (the tooltips, 0x2FD30-0x2FFF0), and ui_widget_draw / ui_widget_set_label /
 * ui_widget_run_button (0x30360, 0x30380, 0x303F0) from the decompilation,
 * which is why this file is the only one here that had to be read out of the
 * disassembly rather than out of ../src.
 *
 * The button bar is the image's own table at 0x0E5894 - 29 (0x1D) bytes a
 * record, x/y/h/w then the three colours, the label pointer and the tooltip
 * pointer.  The port keeps the record shape and a host array, because both
 * pointers are host pointers: the original's are virtual addresses of the
 * strings in the image, and every writer (ui_main_menu_setup,
 * melee_menubar_setup, ui_widget_set_label) rewrites them anyway.
 *
 * The main menu's five entries carry an *empty* label - the texts are painted
 * on the background pictures 1 and 2 that ui_main_menu_draw draws - and the
 * tooltip of each is the name the player reads on hover:
 *
 *   HyperMelee   Start new game   Load a game   Credits   Quit
 *
 * Load is disabled unless a save file exists, and the fifth button and the Esc
 * key both leave the game.
 *
 * Not ported here: the player configuration files (load_player_configs,
 * 0x2EF20) and the screens the five buttons open beyond New Game and Load -
 * hyper_melee_screen, the credits and the story prologue that New Game plays
 * after the load.  They are counted stand-ins in game_hooks.c.
 */
#ifndef SC3_GAME_MENUBAR_H
#define SC3_GAME_MENUBAR_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "game_input.h"
#include "game_sprite.h"

/* The bar: 0x0E5894 in the image, 0x1D bytes a record.  The original's array is
 * bigger than the main menu's five: the fleet editor puts a catalogue of seven
 * rows, two arrows, Save/Load/Reset/Done and two score bars after the last
 * screen's entries (`wip/mfsetwip.c`: index N+2 reaches 26 with HyperMelee's 12
 * before it), so the port's host array holds the room for the widest screen. */
#define SC3_UI_WIDGET_SIZE   0x1D
#define SC3_UI_WIDGET_MAX    32

/* The strings the menu's tooltips point at (the image's, at 0x0A8C58). */
#define SC3_MENU_STR_BLANK   0x000A8C58u    /* "" - the label of every entry */
#define SC3_MENU_STR_MELEE   0x000A8C5Cu    /* "HyperMelee"      */
#define SC3_MENU_STR_NEW     0x000A8C68u    /* "Start new game"  */
#define SC3_MENU_STR_LOAD    0x000A8C78u    /* "Load a game"     */
#define SC3_MENU_STR_CREDITS 0x000A8C84u    /* "Credits"         */
#define SC3_MENU_STR_QUIT    0x000A8C8Cu    /* "Quit"            */
#define SC3_MENU_STR_RESTART 0x000A8C94u    /* "RESTART.DAT"     */
#define SC3_MENU_STR_HOME    0x000B4858u    /* "C:\\SC3\\"        */

/* The picture ids ui_main_menu_draw puts up: the background (1 and 2) and the
 * marker it draws over a disabled button (0x23). */
#define SC3_MENU_BG_1        1u
#define SC3_MENU_BG_2        2u
#define SC3_MENU_DISABLED    0x23u

/* The five entries, in the order of the bar. */
#define SC3_MENU_MELEE       0
#define SC3_MENU_NEW_GAME    1
#define SC3_MENU_LOAD_GAME   2
#define SC3_MENU_CREDITS     3
#define SC3_MENU_QUIT        4
#define SC3_MENU_BUTTONS     5

/* The colours a state of an entry is drawn in (ui_main_menu_draw). */
#define SC3_MENU_COLOR_NORMAL 0x1E
#define SC3_MENU_COLOR_SELECT 0x0C
#define SC3_MENU_COLOR_OFF    0x4C
#define SC3_MENU_COLOR_TOOLTIP_BG 0x0E

SC3_PACK_PUSH
struct ui_widget {                  /* 0x1D bytes, the record at 0x0E5894 */
    int x, y;                       /* +0x00 */
    int h, w;                       /* +0x08: h at +0x08, w at +0x0C */
    char enabled;                   /* +0x10 */
    signed char color;              /* +0x11: fill */
    signed char hi, lo;             /* +0x12/+0x13: the frame's colours */
    char f14;
    char *label;                    /* +0x15 */
    char *tooltip;                  /* +0x19 */
};
SC3_PACK_POP

/* The player's input device: 5 bytes at 0x0C2824, 1-3 human, 4 remote,
 * 5-7 computer (../src/mmenu.c, ../src/mloop.c).  `button_state` is the
 * device's button function (../src/keybtn.c, ../src/joybtn.c); the port keeps
 * it as a code pointer in its own array, because a host function pointer does
 * not fit in the image's data.  The melee (`melee_player_inputs`) is the same
 * array - `game_melee_battle.h` aliases the two names. */
SC3_PACK_PUSH
struct player_input {
    void *button_state;             /* +0x00: the device's button function */
    unsigned char kind;             /* +0x04 */
};
SC3_PACK_POP

extern struct ui_widget ui_button_bar[SC3_UI_WIDGET_MAX];
extern int ui_button_count;
extern struct player_input player_input[2];
extern unsigned char player_category[2];
extern unsigned char joy_present[2];    /* 0x0C15EC: the BIOS found a joystick */

/* The tooltip state (0x0E5870/0x0E5E40/0x0E5E42). */
extern struct sprite tooltip_sprite;
extern int tooltip_time;
extern short tooltip_hover;             /* the entry under the mouse, -1 = none */
extern short tooltip_shown;             /* the entry whose tip was last asked for */

int  menubar_init_world(const sc3_data *data);
int  menubar_world_ready(void);

/* --- 0x30360-0x303EF: the widget bar ------------------------------------- */
void ui_widget_draw(short n, short color);
void ui_widget_draw_frame(short n);
void ui_widget_draw_label(short n, short color);
void ui_widget_set_label(short n, char *label, short color);
void ui_widget_highlight(short cur, short prev);
char ui_widget_run_button(short n, char *label, char use_mouse);
/* Where the mouse is, or -1: the hit test the loop and run_button both inline. */
short ui_button_at(int x, int y);

/* --- 0x2FD30-0x2FFF0: the tooltips --------------------------------------- */
void ui_tooltip_reset(void);
void ui_tooltip_draw(void);
void ui_tooltip_erase(void);
void ui_tooltip_set_hover(void);
void ui_tooltip_free(void);

/* --- 0x30840-0x30A0F: the main menu -------------------------------------- */
void ui_main_menu_setup(void);
void ui_main_menu_draw(short sel);
unsigned char player_category_from_device(unsigned short n);

/* --- 0x30A10: the loop ---------------------------------------------------
 * It only returns when the player quits.  Two hooks let a driver (and the self
 * test) run it: a frame budget, and a button to press as if the mouse had. */
void main_menu_loop(void);
void main_menu_set_frame_limit(int frames);
int  main_menu_frames(void);
void main_menu_set_choice(int button);   /* -1 = none, activated on the first pass */
int  main_menu_last_choice(void);        /* the button the loop acted on, -1 = none */

#endif /* SC3_GAME_MENUBAR_H */
