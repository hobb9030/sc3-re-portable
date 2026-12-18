/* The fleet editor of HyperMelee: the catalogue, the fleet files and the screen.
 *
 * Ported from:
 *   ../src/fcatrows.c        fleet_catalogue_draw_rows (0x393A0-0x3950F, matched)
 *   ../src/fcathov.c         fleet_catalogue_draw_hover_row (0x389C0-0x38B3F, matched)
 *   ../src/mfleet2.c         fleet_draw_scores (0x38C70, matched - with the flash
 *                            and the redraw of game_melee_fleet.c)
 *   ../src/mfleet3.c         fleet_roster_add_ship (0x392F0, matched)
 *   ../src/mfleet4.c         melee_fleet_screen_redraw (0x3A180, matched)
 *   ../src/mfltio.c          fleet_load_file / fleet_save_file (0x387E0, matched)
 *   ../src/mfltdlg.c         melee_fleets_load_both, fleet_dir_has_files, the two
 *                            fleet dialogs and the fleet name chunk (matched)
 *   ../src/wip/mfscrwip.c    fleet_catalogue_scroll (EQUIVALENT on 100 runs)
 *   ../src/wip/mfltwip.c     fleet_catalogue_update_row_labels (EQUIVALENT)
 *   ../src/wip/mfnavwip.c    melee_fleet_list_navigate (EQUIVALENT)
 *   ../src/wip/mfsetwip.c    melee_fleet_setup_screen (the screen: it waits for
 *                            events, so equiv.py cannot run it)
 *
 * The screen, in the draft's words: "Buttons from B = ui_button_count: the 7
 * catalogue rows (B..B+6), the arrows up and down (B+7, B+8), Save, Load, Reset,
 * Done (B+9..B+12 = N; Load enabled when the fleet directory has files), the two
 * score bars (N+1, N+2, not counted).  A click on a catalogue row adds that ship
 * class when the score allows; a click in the fleet (or Enter on a slot) removes
 * the ship there; holding the mouse over an arrow for 150 ms (or the highlight
 * for 225 ms) scrolls the catalogue (melee_fleet_list_navigate).  Keys: the
 * cursor keys move the highlight over the rows and buttons or, from the side,
 * over the fleet slots (as in melee_ship_select_screen); D or Esc Done, R Reset,
 * L the button N-3 (Save) and S the button N-2 (Load) - the letters are swapped
 * against the tooltips, as in the original.  When the counts of the ship classes
 * do not add up the slots are refilled with slot numbers, as in
 * melee_ship_select_screen.  Done marks the sides of human players with ships as
 * ready (dat_0c1690)."  ui_button_count is left 5 below N when the screen closes.
 *
 * The image's variables (all read in place through MELEE_AT, as the battle does):
 *   melee_catalogue_top   0x0C16A0  unsigned short[2]  the first row of each side
 *   melee_catalogue_offset 0x0E5FE0 short              the pixel offset of a scroll
 *   melee_catalogue_buttons 0x0E5FE2 unsigned short   6 on the fleet screen
 *   melee_catalogue_step  0x0E5FE4  short             the scroll step
 *   melee_catalogue_hilite 0x0E5FE6 short             the highlighted button
 *   melee_catalogue_brake_dist 0x0C18F6 unsigned short[]  the braking distances
 *   melee_class_count     0x0C169C  short             the classes the catalogue has
 *   dat_0c1698            0x0C1698  unsigned short[2] the score limit of each side
 *   fleet_dir_name        0x0C1968  char *            "FLEET" (0x0A9130)
 *   fleet_name            0x0C196C  char *            the name being saved
 */
#ifndef SC3_GAME_MELEE_FLEETSET_H
#define SC3_GAME_MELEE_FLEETSET_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_melee_fleet.h"       /* the slots, the ship of a slot, ... */

/* The image's tables and variables (see above). */
#define SC3_CATALOGUE_TOP_VA      0x000C16A0u
#define SC3_CATALOGUE_OFFSET_VA   0x000E5FE0u
#define SC3_CATALOGUE_BUTTONS_VA  0x000E5FE2u
#define SC3_CATALOGUE_STEP_VA     0x000E5FE4u
#define SC3_CATALOGUE_BRAKE_VA    0x000C18F6u
#define SC3_FLEET_CLASS_COUNT_VA  0x000C169Cu
#define SC3_FLEET_SCORE_LIMIT_VA  0x000C1698u
#define SC3_FLEET_DIR_NAME_VA     0x000C1968u

/* The image's strings of the fleet screens (../src/mfleet.h names them). */
#define SC3_FLEET_STR_EMPTY       0x000A9090u   /* ""                      */
#define SC3_FLEET_STR_DONE        0x000A909Cu   /* "Done"                  */
#define SC3_FLEET_STR_RESET       0x000A90A4u   /* "Reset fleet"           */
#define SC3_FLEET_STR_LOAD        0x000A90B0u   /* "Load a fleet"          */
#define SC3_FLEET_STR_SAVE        0x000A90C0u   /* "Save a fleet"          */
#define SC3_FLEET_STR_OPP_SCORE   0x000A90D0u   /* "Opponent's score"      */
#define SC3_FLEET_STR_YOUR_SCORE  0x000A90E4u   /* "Your score"            */
#define SC3_FLEET_STR_SCORE       0x000A9088u   /* "%4d"                   */
#define SC3_FLEET_STR_SAVE_DLG    0x000A9138u   /* "Save Fleet"            */
#define SC3_FLEET_STR_LOAD_DLG    0x000A9144u   /* "Load Fleet"            */

/* The image's variables. */
extern unsigned short *melee_catalogue_top_ptr(void);        /* 0x0C16A0      */
extern short *melee_catalogue_offset_ptr(void);              /* 0x0E5FE0      */
extern unsigned short *melee_catalogue_buttons_ptr(void);    /* 0x0E5FE2      */
extern short *melee_catalogue_step_ptr(void);                /* 0x0E5FE4      */
extern const unsigned short *melee_catalogue_brake_dist_ptr(void); /* 0x0C18F6 */
extern short *melee_class_count_ptr(void);                   /* 0x0C169C      */
extern unsigned short *melee_score_limit_ptr(void);          /* 0x0C1698      */
/* The image's `fleet_dir_name`: a pointer to its "FLEET" (0x0A9130). */
extern char *fleet_dir_name_str(void);

/* PORT-ONLY: the module's copy of the image's `fleet_name` (a heap pointer of
 * the original; the port keeps the pointer itself here, the dialogs allocate
 * and free it as ../src/mfltdlg.c does).  NULL when no fleet is being named. */
extern char **fleet_name_cell(void);

/* --- the catalogue (../src/fcatrows.c, fcathov.c, wip/mfscrwip.c, mfltwip.c) */
void fleet_catalogue_draw_rows(unsigned short top);        /* 0x393A0        */
/* The classes the catalogue offers, counted into the image's melee_class_count
 * (0x0C169C) the way `../src/mmenu.c`'s main_menu_loop counts them - the fleet
 * editor shows exactly those rows. */
void melee_count_available_classes(void);
void fleet_catalogue_draw_hover_row(short n);              /* 0x389C0        */
/* `n` pixels of the catalogue in the box (x1, y1) - (x2, y2): the rows that
 * scroll in are drawn.  0x39510 */
void fleet_catalogue_scroll(short n, unsigned short x1, unsigned short y1,
                            short x2, short y2);
/* The tooltips of the seven rows, from the top class and the available ones. */
void fleet_catalogue_update_row_labels(void);

/* --- wip/mfnavwip.c: the catalogue scrolling while an arrow is held ------- */
/* `dir` 1 = up, 2 = down; the answer is the key that stopped it, 0 when no
 * key did.  0x39A50 */
unsigned melee_fleet_list_navigate(unsigned short dir);

/* --- ../src/mfleet3.c, mfleet2.c, mfleet4.c ------------------------------- */
void fleet_roster_add_ship(unsigned short cls);            /* 0x392F0        */
void fleet_draw_scores(void);                              /* 0x38Dxx        */
void melee_fleet_screen_redraw(void);                      /* 0x3A180        */

/* --- ../src/mfltio.c: a fleet file --------------------------------------- */
/* A fleet file is the 0x20-byte name, then 27 unsigned shorts (the per-class
 * counts); the score is their costs. */
void fleet_load_file(int side, char *name);                /* 0x387E0        */
void fleet_save_file(int side, char *name);

/* --- ../src/mfltdlg.c: the fleet files of both sides and their dialogs --- */
void load_chunk_fleet_name(int fh);                        /* the 0x20 bytes */
void save_chunk_fleet_name(int fh);
void melee_fleets_load_both(void);
char fleet_dir_has_files(void);
void save_fleet_dialog(void);
char load_fleet_dialog(void);

/* --- wip/mfsetwip.c: the screen ------------------------------------------ */
void melee_fleet_setup_screen(unsigned short side);        /* 0x3A280        */

#endif /* SC3_GAME_MELEE_FLEETSET_H */
