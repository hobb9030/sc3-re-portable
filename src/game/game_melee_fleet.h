/* The fleet editor of HyperMelee: the fleet slots and the ship-select screen.
 *
 * Ported from:
 *   ../src/mfleet.c            fleet_get_current_side (0x387D0)
 *   ../src/mfleet2.c           fleet_slot_flash, fleet_slots_redraw_all (0x38C70)
 *   ../src/fslotnr.c           fleet_slot_find_nearest (0x3A000)
 *   ../src/wip/mfgrbwip.c      fleet_ship_slot_grab (0x38E80, a draft)
 *   ../src/wip/mfltwip.c       fleet_draw_ship_slot (a draft)
 *   ../src/wip/mshslwip.c      melee_ship_select_screen (0x3BDA0, a draft,
 *                              EQUIVALENT on 100 runs of equiv.py)
 *
 * What this slice has is what the ship-select screen draws and answers with: the
 * 25 slots of a fleet (`melee_slot_pos`), the class record of each slot
 * (`melee_names`), a slot's ship drawn, lit and taken, the nearest slot in a
 * direction, and the screen that asks a player which ship fights next
 * (`melee_ship_select_screen`, the one the loop and `melee_launch_next_ship`
 * call).  The *catalogue* half of the fleet editor - `fleet_catalogue_scroll`
 * (wip/mfscrwip.c), the rows, the hover row, `melee_fleet_list_navigate`
 * (wip/mfnavwip.c) and `melee_fleet_setup_screen` (wip/mfsetwip.c) - belongs to
 * the set-up screen and is the next slice; nothing here calls it.
 *
 * The image's own variables are bound by `melee_fleet_bind` (from
 * `melee_battle_bind`), because the fleet is the game's state, not the port's:
 *
 *   melee_slot_pos      0x0C1904  struct point[25]   the screen position of a slot
 *   melee_class_info    0x0C16A4  struct melee_class[27]  sprite/icon/available/cost
 *   melee_edit_side     0x0C169E  unsigned short     the side being edited
 *   melee_catalogue_hilite 0x0E5FE6  short           the highlighted button
 *   dat_0c198c          0x0C198C  short              the screen's flash timer
 *
 * Port notes (the draft's own account of what it is):
 *
 *  - `melee_edit_side` is a view of the image's short (`*melee_edit_side_ptr()`),
 *    so a ported body reads and writes the game's variable, as `orbit_planet`
 *    does in the orbit view.
 *  - The draft's `struct ev` is the port's `struct ui_event` (`game_input.h`) and
 *    `ev.x`/`ev.y` are `ev.pos.x`/`ev.pos.y`: the same 0x14-byte record, named by
 *    the module that owns it.
 *  - A roster entry (`melee_rosters[side][slot]`) is a 4-byte ship record of the
 *    fleet editor (type, crew, f2, upgraded) - the port's `melee_rosters` is an
 *    array of `unsigned char *`, and `struct melee_roster_ship` views it.  (The
 *    encounters fill the image's own roster array at 0x0E5E50 with *fleet ships*;
 *    that is the interface's path, and unifying the two is part of the encounter
 *    slice of P6, not of this one.)
 */
#ifndef SC3_GAME_MELEE_FLEET_H
#define SC3_GAME_MELEE_FLEET_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_input.h"             /* struct sc3_point                       */
#include "game_melee_battle.h"      /* struct melee_class_info, melee_rosters */

/* The image's fleet tables (../src/mfleet.h). */
#define SC3_FLEET_SLOTS           25
#define SC3_FLEET_CLASS_RECORD    0x16   /* struct melee_class's size        */
#define SC3_FLEET_SLOT_POS_VA     0x000C1904u
#define SC3_FLEET_CLASS_VA        0x000C16A4u
#define SC3_FLEET_EDIT_SIDE_VA    0x000C169Eu
#define SC3_FLEET_HILITE_VA       0x000E5FE6u
#define SC3_FLEET_FLASH_TIMER_VA  0x000C198Cu

/* A slot's position on the screen: ../src/mfleet.h's `struct point`. */
typedef struct sc3_point melee_point;

/* A roster entry of the fleet editor: the 4 bytes of ../src/mfleet.h's
 * `struct mship` (the fleet's own ships live elsewhere; see the note above). */
SC3_PACK_PUSH
struct melee_roster_ship {
    unsigned char type;             /* +0x00: the class of the slot          */
    signed char crew;               /* +0x01: the crew it is launched with   */
    unsigned char f2;               /* +0x02                                 */
    unsigned char upgraded;         /* +0x03: " U" after the crew count      */
};
SC3_PACK_POP

extern const melee_point *melee_slot_pos;                 /* 0x0C1904        */
extern const struct melee_class_info *melee_class_info;   /* 0x0C16A4        */
extern short *melee_catalogue_hilite_ptr(void);           /* 0x0E5FE6        */
extern unsigned short *melee_edit_side_ptr(void);         /* 0x0C169E        */
extern short *melee_flash_timer_ptr(void);                /* 0x0C198C        */
#define melee_edit_side (*melee_edit_side_ptr())

/* Binds the four tables above inside the loaded image.  0 on success. */
int  melee_fleet_bind(const struct sc3_data *exe_image);
int  melee_fleet_is_bound(void);

/* --- ../src/mfleet.c ----------------------------------------------------- */
int  fleet_get_current_side(void);                        /* 0x387D0        */

/* --- ../src/mfleet2.c ---------------------------------------------------- */
void fleet_slot_flash(unsigned short slot);               /* 0x38C70        */
void fleet_slots_redraw_all(void);

/* --- wip/mfltwip.c: a ship of the fleet, drawn into its slot ------------- */
void fleet_draw_ship_slot(char redraw, short flash, unsigned short cls, unsigned short slot);

/* --- wip/mfgrbwip.c: taking the ship of a slot --------------------------- */
/* `slot < 0`: the nearest slot to (x, y) whose picture contains the point (its
 * flash, and with `remove` the ship leaves the fleet); `slot >= 0`: that slot,
 * the mouse moved there and the ship drawn fading.  The result is the slot, or
 * -1.  (The slot >= 0 branch's remove takes the cost of class 10 off the score -
 * the original's own quirk, kept.) */
short fleet_ship_slot_grab(short x, short y, short slot, short remove, short shift);

/* --- ../src/fslotnr.c: the nearest slot in a direction ------------------- */
short fleet_slot_find_nearest(short skip, short x, short y, short dx, short dy);

/* --- wip/mshslwip.c: the ship-select screen ------------------------------ */
/* `*slot < 0`: the player chooses (mouse or cursor keys; Esc/the button gives
 * *slot = -1); 0..24: that slot is taken at once; 30: the computer of the game
 * chooses (its pictures, up to 100 s or a key); > 30: the remote player's
 * choice (no link in the port).  Before the loop, slots whose class counts do
 * not add up to the fleet size are refilled with the slot numbers themselves,
 * as the original does.  The result is *done.
 *
 * A caller that runs it headless must post the events it wants (`ui_post_event`,
 * as the self test does) or install a pump: with *slot < 0 the screen waits for
 * the player, exactly as the original does. */
char melee_ship_select_screen(short *slot, short *done, unsigned short side);

#endif /* SC3_GAME_MELEE_FLEET_H */
