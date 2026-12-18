/* The galaxy map - the data layer of ../src gal*.c and the functions of
 * `SC3_analysis/decomp` (`galaxy_project_stars` 0x1F820, `galaxy_draw_star_marker`
 * 0x1F4F0).
 *
 * The map is a pseudo-3D view of the 132 stars of `system_table` (0x0B3AE8):
 * each star has a position (x, y, z) of three shorts (+0x0A, +0x0C, +0x0E), and
 * `galaxy_project_stars` turns it into a screen point that rotates with the map:
 *
 *     r   = sqrt(x*x + z*z)                      the distance from the axis
 *     phi = round(atan2(x, z) * 180 / PI)         the angle on that circle
 *     a   = map_angle (0x0B2F3C) + phi
 *     sx  = round(r * cos(a * PI / 180) + 275)    275 is the map's centre X
 *     sy  = round(r * sin(a * PI / 180))
 *     y   = (star.y + 0xF0) - sy / 13             the screen Y, tilted by depth
 *     depth = sy                                  0x0E1568[i].z
 *
 * The three constants (180.0, PI, 275.0) are doubles in the image at 0x0A61DD,
 * 0x0A61E5 and 0x0A61ED, so they are read from there instead of being typed in.
 *
 * Ported so far: the projection, the depth colour, the display name, the star
 * marker and the two branches of `galaxy_map_redraw`'s star loop.  What is left
 * of the screen (see STATUS.md): the star *labels* (`galaxy_draw_star_info`, which
 * needs the status/statistics module), the fuel range ring and its label, the
 * route line, the filter line and the toggles (they live in an INI file).
 */
#ifndef SC3_GAME_GALAXY_H
#define SC3_GAME_GALAXY_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "game_world.h"     /* SC3_RACE_COUNT, system_test_flag */
#include "game_sprite.h"

#define SC3_GALAXY_SYSTEM_COUNT  132          /* the systems of the galaxy     */
#define SC3_GALAXY_C180_VA       0x000A61DDu  /* double 180.0                  */
#define SC3_GALAXY_CPI_VA        0x000A61E5u  /* double PI                     */
#define SC3_GALAXY_CMAPX_VA      0x000A61EDu  /* double 275.0: the centre X     */

#define SC3_GALAXY_MAP_X1        0
#define SC3_GALAXY_MAP_Y1        0
#define SC3_GALAXY_MAP_X2        0x255
#define SC3_GALAXY_MAP_Y2        0x1DF
#define SC3_GALAXY_BG_COLOR      0x53         /* the map's background index    */
#define SC3_GALAXY_DEPTH_COLORS  0x10         /* a star's dot is depth + 0x10  */

/* 0x0E1568: three shorts per star - the screen point and its depth. */
struct galaxy_star {
    short x, y, depth;
};

int  galaxy_init_world(const sc3_data *data);
int  galaxy_world_ready(void);

/* 0x1F820: project all 132 stars with the current angle (0x0B2F3C). */
void galaxy_project_stars(void);
const struct galaxy_star *galaxy_star_pos(int i);

/* ../src/galmap.c:148 and :155 */
int   galaxy_star_depth_color(short n);
char *galaxy_display_name(short n);

/* 0x1F4F0: the 3x3 "+" of an explored star. */
void galaxy_draw_star_marker(short x, short y, short color);

/* --- the state of the map (0x0B2Fxx in the image) ------------------------ */
int  *galaxy_angle_ptr(void);            /* 0x0B2F3C: 0..359, the rotation     */
char *galaxy_paused_ptr(void);           /* 0x0B2F32: 1 = frozen / fuel mode   */
short *galaxy_target_ptr(void);          /* 0x0B2F30: the star of the tooltip  */
short *galaxy_mouse_x_ptr(void);         /* 0x0E1CC0: the cursor on the map    */
short *galaxy_mouse_y_ptr(void);         /* 0x0E1CBE                           */
char *galaxy_filter_ptr(void);           /* 0x0E1558: the typed name filter    */

/* --- the screen --------------------------------------------------------- */
void galaxy_map_open(void);
void galaxy_map_close(void);
void galaxy_map_redraw(void);
void galaxy_map_update(void);

/* --- the events of the map (0x20BC0) and the typed name filter (0x20A90) --
 * `galaxy_map_handle_event` is the screen's half of interface mode 1; it is
 * what turns the compass, picks the star under the mouse, flies to the one the
 * second click names, and switches the interface mode from the panel.  The
 * redraw is *requested* (0x0B2F2C) and `galaxy_map_update` performs it, once per
 * frame, as the original does. */
struct ui_event;
void galaxy_map_handle_event(struct ui_event *e);
void galaxy_map_filter_key(int key);
const char *galaxy_filter_text(void);
char galaxy_map_needs_redraw(void);
void galaxy_map_request_redraw(void);

/* LEGEND.INI's six checkbox states (the INI module is not ported: the map's
 * filters start on and saving does nothing). */
void galaxy_map_load_toggles(void);
int  galaxy_toggle_value(int i);   /* the six filters, for the tests */
void galaxy_map_apply_toggles(void);
void galaxy_map_read_toggles(void);
/* ../src/galmap.c, galload.c: the map's 29 + 29 icons and its two singles */
void galaxy_map_load_icons(void);
void galaxy_map_free_icons(void);
/* ../src/galfuel.c, galmap2.c, galmap3.c, galmawip.c: the fuel mode's route */
int  galaxy_star_fuel_color(short n);
void galaxy_draw_route_line(void);
void galaxy_draw_target_marker(void);
void galaxy_draw_range_label(int x, int y, int color);
void galaxy_erase_route_line(void);
void galaxy_restore_route_line(void);
/* ../src/galicwip.c: the three resource icons of a star */
void galaxy_draw_fuel_icons(short star, int x, int y);
void galaxy_map_save_toggles(void);

/* the statistics the two-second refresh rebuilds (0x4000/0x20) */
void galaxy_stats_refresh(void);

/* The star under a screen point (the driver's and the test's hit test; the
 * original picks it in `galaxy_map_handle_event`).  -1 when none is close. */
int  galaxy_star_at(int x, int y, int radius);
int  galaxy_visible_count(void);        /* the stars the map draws (not hidden) */


/* --- the statistics and the label flags ---------------------------------
 * `galaxy_stats_build` (0x3390 bytes at 0x0E1560) counts the colonies, their
 * resources and the artifacts per system; `galaxy_star_info_flags` decides what
 * a star's label shows.  Both are what `galaxy_draw_star_info` reads. */
/* 0x0E1560: the statistics of the galaxy - 0x3390 bytes, index 2 is the
 * player's own side (the group of a colony is `2 - side`). */
struct galaxy_stats {
    unsigned char colonies[3][SC3_GALAXY_SYSTEM_COUNT][SC3_RACE_COUNT];  /* +0x0000 */
    int resources[3][SC3_GALAXY_SYSTEM_COUNT];                           /* +0x2CDC */
    unsigned char artifact[SC3_GALAXY_SYSTEM_COUNT];                     /* +0x330C */
};

struct galaxy_stats *galaxy_stats_build(void);
void galaxy_stats_free(void);
struct galaxy_stats *galaxy_stats(void);
unsigned char *galaxy_ships(void);   /* ships[4][132][29], as ../src/fleet.c */

/* 0xE1CC2..: what the label of a star shows. */
struct galaxy_info_flags {
    unsigned char colonies;      /* 0xE1CC2: the "colonies" filter is on      */
    unsigned char has_colonies;  /* 0xE1CC7: the system has any colony        */
    unsigned char colony_icons;  /* 0xE1CC4: the "colony icons" filter is on  */
    unsigned char artifacts;     /* 0xE1CC5: the "artifacts" filter is on     */
    unsigned char has_artifact;  /* 0xE1CC6: an artifact or a found dig site  */
    unsigned char resources;     /* 0xE1CC9: the "resources" filter is on     */
    unsigned char has_resources; /* 0xE1CC8: any colony of the system holds RU */
    unsigned char has_ships;     /* 0xE1CC3: any fleet stands in the system   */
    unsigned char all_off;       /* 0xE1CCA: every filter is off              */
};
extern struct galaxy_info_flags info;
char galaxy_toggles_all_off(void);
void galaxy_toggles_default(void);   /* the 11 buttons, every filter on */
void galaxy_star_info_flags(short star, char all);


#define SC3_GALAXY_BUTTONS_VA    0x000B2F64u  /* 11 widget1 buttons of the map */
#define SC3_GALAXY_BUTTONS       11

/* --- the labels of the stars (../src/galicons.c, galinfo2.c) -------------- */
int  galaxy_star_status_rows(short star);   /* a *width* in pixels: rows * 27 */
void galaxy_draw_status_icon(int x, int y, struct sprite *icon, short color, int count);
void galaxy_draw_colony_icons(short star, int x, int y);
void galaxy_draw_artifact_icon(short star, int x, int y);
void galaxy_draw_ship_icons(short star, int x, int y);
void galaxy_draw_star_labels(unsigned char mode);
void galaxy_draw_star_info(short star, char all, char selected);
/* the bottom edge the last label's panel used (0 = no panel) - the test's handle
 * on `../src/wip/galinwip.c:96`'s `bottom = n * 18 + y + 0x11` */
int  galaxy_star_info_box_bottom(void);
/* the picture ids of the label's two single icons: the fuel gauge (0xDC001E,
 * what `../src/galload.c:107` calls `dat_0e156c`) and the artifact (0xC80075) */
unsigned galaxy_fuel_icon_id(void);
unsigned galaxy_artifact_icon_id(void);
int  str_prefix_match(const char *s, const char *prefix);

#endif /* SC3_GAME_GALAXY_H */
