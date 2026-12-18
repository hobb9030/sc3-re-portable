/* The help screens - ../src/uihelp.c, uihelp2.c and uihelp3.c (SC3.EXE
 * 0x16B90-0x1716A, five functions).
 *
 * A help is a list of *pages*, and a page is a 0x16-byte record of the image
 * (`struct help_page`): `flags` (the low 4 bits are the kind - 1 a picture, 2 a
 * framed text with an optional title and an arrow, 4 a pause, 8 a "press a key"
 * prompt; 0x100 puts the title up, 0x200 draws no box, 0x400 centres the text,
 * 0x800 waits for no key, 0xF000 draws an arrow of that direction), `value` (the
 * picture, the width or the pause), `x`/`y` (0 x = centred), the title and the
 * text, and the arrow's end point.  The screen is played over a copy of the
 * screen that was there: `show_help_screen` saves the frame, plays the pages
 * and puts it back.
 *
 * The eight lists are the image's own (0x0AF0B8..0x0AFFB0, 174 pages):
 *
 *   which 1 0x0AF13C 0x37 pages   the quadrant/system/interfaces help (F1)
 *   which 2 0x0AF5F8 0x24         the system interface, page by page
 *   which 3 0x0AF910 0x2D         the orbit interface
 *   which 4 0x0AFCF0 0x1E         the colony interface
 *   which 6 0x0AFF84 2            the game controls (the control menu's help)
 *   which 7 0x0AF0B8 2            "STAR CONTROL 3 HELP"
 *   which 8 0x0AF0E4 2            "MAIN MENU HELP"
 *   which 9 0x0AF110 2            "HYPER MELEE HELP"
 *
 * `which` is the interface mode for the two help keys (`../src/ifkeys.c`'s
 * 0x13B/0x186 pass `interface_mode`; the mode-6 menu passes 7 and 8, the melee
 * set-up screen 9); a mode with no list (0 and 5) plays nothing, exactly as the
 * original's jump table does.
 *
 * The port changes only the data access: the records live in the image, so a
 * `title`/`text` field is an *image address* that `sc3_data_at` converts (in the
 * original the pointer simply works, because the image is at that address).
 * `game_uihelp_*` are the port's own counters - how many pages a screen played -
 * so a self test can prove the port draws the pages the image lists.
 */
#ifndef SC3_GAME_UIHELP_H
#define SC3_GAME_UIHELP_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_HELP_PAGE_SIZE   0x16

/* The eight lists, as ../src/uihelp2.c's `show_help_screen` names them. */
#define SC3_HELP_MAIN_VA     0x000AF13Cu
#define SC3_HELP_SYSTEM_VA   0x000AF5F8u
#define SC3_HELP_ORBIT_VA    0x000AF910u
#define SC3_HELP_COLONY_VA   0x000AFCF0u
#define SC3_HELP_CONTROLS_VA 0x000AFF84u
#define SC3_HELP_TITLE_VA    0x000AF0B8u
#define SC3_HELP_MENU_VA     0x000AF0E4u
#define SC3_HELP_MELEE_VA    0x000AF110u

/* The "%s\n\n" a titled page writes before its title (0x0A5CFC) and the prompt
 * the last page of a list draws (0x0AF064, "Click the mouse or press any key to
 * continue..."). */
#define SC3_HELP_TITLE_FMT_VA 0x000A5CFCu
#define SC3_HELP_PROMPT_VA    0x000AF064u

/* One page - the image's own record (0x16 bytes, packed; ../src uihelp.h). */
SC3_PACK_PUSH
struct help_page {
    unsigned short flags;               /* +0x00: kind (low 4), 0x100 title,
                                         * 0x200 no box, 0x400 centred text,
                                         * 0x800 no pause, 0xF000 arrow */
    int value;                          /* +0x02: picture, width or pause */
    short x, y;                         /* +0x06: 0 x = centred */
    uint32_t title;                     /* +0x0A: the title's image address */
    uint32_t text;                      /* +0x0E: the text's image address */
    short ax, ay;                       /* +0x12: the end of the arrow */
};
SC3_PACK_POP

/* Binds the eight lists and the two strings above.  0 on success. */
int  game_uihelp_init_world(const sc3_data *data);

/* The pages of a list and how many there are (`which` = 1, 2, 3, 4, 6, 7, 8, 9);
 * NULL and 0 for a `which` the original has no list for. */
const struct help_page *game_uihelp_pages(char which, int *count_out);

/* 0x16B90: one picture over the whole screen; -1 is a black screen. */
void sub_016b90(int pic);

/* 0x16BE0: draw one page - the box, the title, the text and the arrow. */
void ui_draw_help_frame(struct help_page *p);

/* 0x16EE0: wait for a key or a click, or `t` ticks (0 = no limit). */
void ui_wait_key_or_timeout(int t);

/* 0x16F40: play the pages in order; Esc stops them. */
void ui_play_help_pages(struct help_page *pages, int n);

/* 0x17060: the screen - save the frame, play `which`'s pages, put it back. */
void show_help_screen(char which);

/* The port's own: 1 while `show_help_screen` has its pages up.  A driver with no
 * player answers their waits from this (`src/main.c`'s `play_pump_frame`); the
 * pages themselves know nothing about it. */
int game_uihelp_is_active(void);

/* The port's own: what the last `show_help_screen` did, so a self test can
 * compare it with the pages the image lists. */
extern int game_uihelp_pages_played;         /* pages ui_play_help_pages played */
extern int game_uihelp_pictures;             /* sub_016b90 calls (kind 1)      */
extern int game_uihelp_waits;                /* ui_wait_key_or_timeout calls  */

#endif /* SC3_GAME_UIHELP_H */
