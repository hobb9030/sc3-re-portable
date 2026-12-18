/* The system screen - ../src system.c/system2.c (data), sysview.c, sysview2.c,
 * svbox.c, svdraw*.c, svradar*.c, svpick2.c, svradpl.c and the decompiled
 * functions whose ../src files do not carry them (system_view_draw_radar,
 * system_view_draw_planet_labels, system_view_build_planet_list,
 * system_view_pick_planet).
 *
 * The screen the player flies on: the system's planets on the background art of
 * the system type, their names in the left column, the radar that doubles as a
 * flight console (orbit circles, colony dots, fleet markers) and - not ported
 * yet - the fleet window in the bottom right.
 *
 * What comes from where, in the original's terms:
 *
 *   image tables (bound by `system_view_init_world`)
 *     0x0B32B8  unsigned[16]  the background picture per `system & 0xF`
 *     0x0B3138  5 x 0x1E      the command-panel buttons (widget1 templates)
 *     0x0B32FC  short[4]      { 4, -12, 16, -24 }: the radar slot offsets
 *     0x0B3310  int[4]        the radar dot colour by the class of the colony
 *     0x0B3304  char[4]       fleet marker colour, unselected
 *     0x0B3308  char[4]       fleet marker colour, selected
 *     0x0B38B4  29 x 0x14     the hull pictures of the fleet window (+0: id)
 *   the port's own state (the original keeps it in 0xE2xxx, next to the frame
 *   sprites, which are host objects here)
 *     the 32 frames of the turning planet, the visible planet list, the hover
 *     planet, the cursor, the left margin of the labels
 *
 * The planet record is ../src `struct planet` (0x2C bytes); the fields the screen
 * needs are the ones ../src/sv*.c view it as (a "view" struct below): +0x04 the
 * picture id, +0x08 the name, +0x0C the mass, +0x10/+0x14 the temperature range,
 * +0x18 the surface seed, +0x1C/+0x1E/+0x20 the position and half-size on the
 * screen, +0x22/+0x24/+0x26 the position and orbit radius on the radar.  Those
 * offsets are what the data holds - the Helios planets read back as (203,93,34)
 * etc., pixel for pixel where the reference screenshot shows them.
 */
#ifndef SC3_GAME_SYSTEM_H
#define SC3_GAME_SYSTEM_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_widget.h"

#define SC3_SYSTEM_BG_VA        0x000B32B8u   /* 16 backgrounds                 */
#define SC3_SYSTEM_BG_COUNT     16
#define SC3_SYSTEM_BUTTONS_VA   0x000B3138u   /* 5 x 0x1E                       */
#define SC3_SYSTEM_BUTTONS      5
#define SC3_SYSTEM_SLOTS_VA     0x000B32FCu   /* short[4]: radar slot offsets   */
#define SC3_RADAR_DOT_VA        0x000B3310u   /* int[4]: dot by colony class    */
#define SC3_RADAR_FLEET_VA      0x000B3304u   /* char[4]: fleet, unselected     */
#define SC3_RADAR_FLEET_SEL_VA  0x000B3308u   /* char[4]: fleet, selected       */
#define SC3_RADAR_FLEET_MODE_VA 0x000B330Cu   /* char[5]: own fleet, selected,
                                                 * by the window's mode         */
#define SC3_SHIP_ICONS_VA       0x000B38B4u   /* 29 x 0x14: the hull pictures   */
#define SC3_SHIP_GRID_X_VA      0x000B30BEu   /* 30 shorts: cell X (row-major)  */
#define SC3_SHIP_GRID_Y_VA      0x000B30FAu   /* 30 shorts: cell Y              */
#define SC3_SHIP_BOX_VA         0x000B31D0u   /* 29 x (x1,y1,x2,y2)             */
#define SC3_SHIP_ICON_COUNT     29

#define SC3_SYSTEM_RADAR_X      0x76          /* the radar's centre             */
#define SC3_SYSTEM_RADAR_Y      0x169
#define SC3_SYSTEM_PLANET_AREA  0xEF          /* y below which the planets are  */
#define SC3_SYSTEM_RADAR_AREA   0xEC          /* x left of which the radar is   */

/* The screen's own functions. */
int  system_view_init_world(const sc3_data *data);
int  system_view_world_ready(void);

/* The planet record as the system screen reads it (../src/svbox.c and sv*.c
 * name these fields; ../src `struct planet` calls the first of them "x, y, z",
 * which is not what the data holds). */
SC3_PACK_PUSH
struct system_planet {
    short system;                   /* +0x00 */
    unsigned short flags;           /* +0x02: 0x02 explored, 0x80 moon, 0x100 visited */
    unsigned pic;                   /* +0x04: the picture id of the planet        */
    char *name;                     /* +0x08: a virtual address, or NULL          */
    int mass;                       /* +0x0C */
    int temp_min, temp_max;         /* +0x10, +0x14 */
    int seed;                       /* +0x18 */
    short x, y, r;                  /* +0x1C: the position and half-size on screen */
    short rx, ry;                   /* +0x22: the position on the radar            */
    short orbit;                    /* +0x26: the radar radius of its orbit        */
    char pad28[4];
};
SC3_PACK_POP

struct system_planet *system_planet_get(short n);

/* ../src/svdraw6.c and svdraw7.c: the marquee's dashed frame (a 3-pixel dash,
 * a 1-segment gap, continuing from the last call's pattern) */
void gui_set_dash_origin(int x, int y);
void gui_draw_dash_h(int len);
void gui_draw_dash_v(int len);
int  gui_dash_origin_x(void);
int  gui_dash_origin_y(void);

void system_view_open(void);
void system_view_close(void);
void system_view_redraw(void);
void system_view_refresh(void);

/* --- drawing (../src svdraw*.c, svradar*.c) ------------------------------- */
void system_view_load_planet_frames(short p);
void system_view_build_planet_list(void);
void system_view_clear_planet_area(void);
void system_view_draw_background(void);
void system_view_draw_planets(void);
void system_view_draw_planet_labels(void);
void system_view_draw_hover(void);
void system_view_draw_radar(void);
void system_view_layout_fleets(void);
void system_view_load_sprites(void);
void system_view_free_ship_sprites(void);
void system_view_draw_fleet_window(void);
void radar_draw_fleet(int n, int x, int y, signed char side, int count);
void radar_draw_fleets(void);
void planet_draw_orbit_anim(void);
void planet_draw_orbit_marker(short n, short color);
/* ../src/svdraw2.c: the planet's description box (name, colony, dig site,
 * resources, temperature, the four gases) */
void system_view_draw_planet_tooltip(int x, int y, short planet);

/* --- picking (../src svpick2.c, svradpl.c) -------------------------------- */
void system_view_pick_planet(void);
int  system_view_pick_radar_planet(void);
void system_view_mouse_state(void);
void system_view_marquee(void);
int  system_view_pick_radar_fleet(void);
int  fleet_split_by_selection(int n);
void system_view_click(void);

/* --- the interface's mode-2 half (../src/svradar2.c) ----------------------
 * `system_view_handle_event` is what `interface_redraw` calls for mode 2: a
 * frame event is a click plus a refresh, 0x10 redraws everything and the panel's
 * buttons switch the mode. */
struct ui_event;
void system_view_handle_event(struct ui_event *e);
void system_view_sfx_start(void);
void system_view_sfx_stop(void);
void system_view_sfx_update(void);
void system_view_refresh_fleet_window(int fleet);

/* --- the state the driver and the tests read ----------------------------- */
short *system_view_hover_ptr(void);       /* 0xE280E: the planet under the mouse */
short *system_view_cursor_x_ptr(void);    /* 0xE280C                              */
short *system_view_cursor_y_ptr(void);    /* 0xE280A                              */
int  system_view_visible_count(void);     /* 0xE23FC: the orbits of the system    */
short system_view_visible_planet(int i);  /* 0xE23D8[i]: the planet of orbit i    */
short system_view_first_planet(void);     /* 0xE2816                              */
short system_view_last_planet(void);      /* 0xE2810                              */
int  system_view_margin(void);             /* 0xE2444                              */
/* The turning planet (`planet_draw_orbit_anim` 0x22A60): the 32 frames are the
 * planet's own picture records (`pl->pic + i`) and the index advances one per
 * 60 ms of the game clock.  These two are the test's handles on each half. */
int  system_view_planet_frame_index(void);  /* 0x0B30B8, 0..31                    */
unsigned system_view_planet_frame_id(int i);/* the picture id behind frame i      */
int *sv_window_fleet_ptr(void);           /* the fleet window's fleet, -1 = none   */
int  system_view_column_count(void);      /* the columns of the fleet window       */
int  system_view_grid_ships(void);        /* the ships laid out in its 6x5 cells   */
int  system_view_window_mode(void);       /* 0 none, 2 own fleet, 4 foreign        */

#endif /* SC3_GAME_SYSTEM_H */
