/* The colony screen - ../src colview.c, colview2.c (SC3.EXE 0x182F0-0x191FF) and
 * the two decompiled drawers (`colony_draw_efficiency_panel`,
 * `colony_draw_object_counts`).
 *
 * The screen of a colony's economy: twelve facility icons in a column, seven
 * sliders (food, industry, research, ... per `colony_slider_actions`), six bars
 * (population, raw, material and the three building progresses), the efficiency
 * panel and the counters of the colony record.
 *
 * The tables of the image (bound by `colony_view_init_world`):
 *   0x0B09BC  5 x 0x1E   the command-panel buttons (widget1)
 *   0x0B0A54  6 x 0x1E   the widget2 of the view
 *   0x0B0B08  3 x 0x1E   the three more (the ship, the store, the build)
 *   0x0B0B64  6 x 0x2A   the bars (widget4)
 *   0x0B0C60  7 x 0x26   the sliders (widget3)
 *   0x0B03C0  byte[7]    which action each slider drives
 *   0x0B03C8  u32[4]     the "nothing is being built" picture by race kind
 *   0x0B03D8  u32[4]     the "nothing is stored" picture by race kind
 *   0x0B0184  int[12]    the slider index of each facility
 *   0x0B0258  the facility table the view works on (12 records, a copy of one of)
 *   0x0B03E8, 0x0B0550, 0x0B06B8, 0x0B0820   the four per-race-kind sets
 *
 * Ported so far: the widget construction, the facility icons, the slider state
 * and the closure.  `colony_view_redraw` draws the two background pictures and
 * the twelve facility sprites; the parts that need the shading subsystem
 * (`sub_015170`, `sub_015210`, `sub_015040`) and the counters
 * (`colony_draw_efficiency_panel`, `colony_draw_object_counts`,
 * `colony_draw_counters`, `colony_update_facility_numbers`) are counted.
 */
#ifndef SC3_GAME_COLONY_VIEW_H
#define SC3_GAME_COLONY_VIEW_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_widget.h"

#define SC3_CV_BUTTONS_VA      0x000B09BCu   /* 5 x 0x1E  */
#define SC3_CV_W2A_VA          0x000B0A54u   /* 6 x 0x1E  */
#define SC3_CV_W2B_VA          0x000B0B08u   /* 3 x 0x1E  */
#define SC3_CV_BARS_VA         0x000B0B64u   /* 6 x 0x2A  */
#define SC3_CV_SLIDERS_VA      0x000B0C60u   /* 7 x 0x26  */
#define SC3_CV_SLIDER_ACTIONS_VA 0x000B03C0u /* byte[7]   */
#define SC3_CV_BUILD_NONE_VA   0x000B03C8u   /* u32[4]    */
#define SC3_CV_STORE_NONE_VA   0x000B03D8u   /* u32[4]    */
#define SC3_CV_FAC_SLIDERS_VA  0x000B0184u   /* int[12]   */
#define SC3_CV_FACILITIES_VA   0x000B0258u   /* the working table, 12 records */
#define SC3_CV_KIND0_VA        0x000B03E8u   /* the four sets, 12 records each */
#define SC3_CV_KIND1_VA        0x000B0550u
#define SC3_CV_KIND2_VA        0x000B06B8u
#define SC3_CV_KIND3_VA        0x000B0820u
#define SC3_CV_COUNT_OBJECTS_VA 0x000B0988u  /* signed char[3]: the counters' objects */

#define SC3_CV_FACILITY_COUNT  12
#define SC3_CV_SLIDER_COUNT    7
#define SC3_CV_BAR_COUNT       6

/* ../src/colview.h's `struct facility` (0x1E bytes).
 *
 * PACKED, and the packing is not cosmetic: the twelve records are read straight
 * out of the image's table at 0x0B03E8 with a stride of 0x1E, and MSVC rounds a
 * struct of 4-byte members up to 32 bytes.  The whole view then reads every
 * record two bytes late - `facilities[1].pic` came out `0x000102BC` instead of
 * `0x02BC0002`, and the icons of facilities 5 and 8 ended up as *picture id 1*,
 * a full-screen 640x480 image that the redraw blits at the icon origin: the
 * colony's surface and its buildings disappeared under it (79 % of the frame
 * black), while every slider still drew.  `test_colony_view` pins `sizeof` and
 * the twelve picture ids against the image. */
SC3_PACK_PUSH
struct cv_facility {
    unsigned pic;       /* +0x00: the icon of level 0 (+1 animated, +2*level-1) */
    unsigned pic2;      /* +0x04: the picture while it is being built          */
    char pad8[0x16];
};
SC3_PACK_POP

int  colony_view_init_world(const sc3_data *data);
int  colony_view_world_ready(void);

void colony_view_open(void);
void colony_view_close(void);
void colony_view_redraw(void);
void colony_toggle_redraw(void);
void colony_load_facility_icons(void);
void colony_select_facility(unsigned i);
void colony_update_facility_icon(int i, unsigned char anim);
void colony_update_facility_slider(int i);
void colony_update_sliders(void);
void colony_draw_counters(void);
/* ../src/wip/colvwip.c: the three object amounts over the facility icons */
void colony_draw_object_counts(void);
void colony_update_facility_numbers(char capture);

/* the state the driver and the tests read */
struct colony;
void  colony_view_set_colony(struct colony *c);
struct colony *colony_view_get_colony(void);
int   colony_view_slider_action(int i);          /* colony_slider_actions[i] */
int   colony_view_slider_value(int i);
int   colony_view_facility_loaded(int i);       /* the sprite of facility i is loaded */
int   colony_view_background(int planet);        /* the picture of the planet's surface */
unsigned colony_view_facility_pic2(int i);       /* the "being built" picture of facility i */
unsigned colony_view_facility_pic(int i);        /* the icon of level 0 of facility i */
unsigned colony_view_facility_icon_pic(int i);   /* the picture id the icon sprite holds */
void colony_view_facility_size(int i, int *w, int *h);   /* the icon sprite's size */
unsigned colony_view_build_none_pic(void);       /* the "nothing is being built" picture */

/* --- the interface's mode-4 half (colony_view_handle_event, 0x18310) ------
 * The colony screen's events: 0x10 redraws everything, 0x20 refreshes the six
 * bars, 0x40 is a facility picked (the widget2 index arrives in `key`), 0x400
 * toggles between the full redraw and the cheap one, the panel's five buttons
 * switch the interface mode, the seven sliders write their action's priority
 * back into the colony, and 0x4000 with 1..3 redraws the object counts. */
struct ui_event;
void colony_view_handle_event(struct ui_event *e);

#endif /* SC3_GAME_COLONY_VIEW_H */
