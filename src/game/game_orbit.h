/* The orbit view - the screen a planet is visited from.
 *
 * Ported from ../src: orbit.c (entering the orbit, the crew highlight),
 * orbview.c (open, close, redraw), orbvbld.c (the widgets), orbcargo.c (the
 * cargo slider), orbscrl.c (the cargo and crew lists), orbdraw.c/orbdraw2.c
 * (the planet surface and its tooltip), orbcrew.c, orbships.c and orbdig2.c
 * (the counters of the slots), and the drafts wip/orbviwip.c for
 * `orbit_view_build_lists` and `orbit_view_refresh_ship_slots` (../src has no
 * reconstruction of those two).
 *
 * The widget templates the screen is built from (`dat_0b0db4`, `dat_0b0e4c`,
 * `dat_0b1644`, `dat_0b16a0`, `dat_0b16c8`) are data of the original's image,
 * and the port's `struct widget*` keep the same layout, so they are passed to
 * `widget*_add_n` straight through `sc3_data_at`.
 */
#ifndef SC3_GAME_ORBIT_H
#define SC3_GAME_ORBIT_H

#include "game_fleet.h"
#include "game_sprite.h"
#include "game_widget.h"

struct sc3_data;

int  orbit_init(const struct sc3_data *data);

#define SC3_ORBIT_WIDGET1_VA   0x000B0DB4u   /* the buttons of the view      */
#define SC3_ORBIT_WIDGET2_VA   0x000B0E4Cu   /* the 0x44 hot rectangles      */
#define SC3_ORBIT_WIDGET2B_VA  0x000B1644u   /* three more (top row)         */
#define SC3_ORBIT_WIDGET3_VA   0x000B16A0u   /* the cargo slider             */
#define SC3_ORBIT_WIDGET4_VA   0x000B16C8u   /* the 0x11 bars                */

/* The state of the view.  In the original these live in the image; the port
 * keeps them here (the dialogue layer already does the same with its flags). */
/* orbit_planet is the image's own variable; the view reaches it through
extern short *orbit_planet_ptr(void);
 */
extern short orbit_selected;
extern short orbit_cargo_scroll, orbit_cargo_max;
extern int orbit_text_ctx;
extern char *orbit_dig_tip, *orbit_colony_tip;
extern int orbit_slot_fleet[2][17];
extern struct ship *orbit_slot_ship[2][17];
extern short orbit_cargo_items[14];
extern short orbit_slot_object[2][17];
extern short orbit_top_items[3];
extern struct sprite orbit_panel_save;
extern short orbit_crew_items[17];
extern short orbit_marker_x, orbit_marker_y;
extern int orbit_blink_slot, orbit_blink_time;

/* --- the screen ----------------------------------------------------------- */
/* ../src/orbicon.c: the two orbit hooks' setters (0x0B0D80/0x0B0D84) and the
 * empty function the interface calls once a frame */
void sub_01e660(int v);
void sub_01e670(int v);
void sub_01e680(void);

int  orbit_view_open(void);             /* builds the widgets and draws once  */
void orbit_view_close(void);
void orbit_view_redraw(void);
void orbit_view_free_panel(void);
int  orbit_view_build_widgets(void);
void orbit_view_build_lists(void);
void orbit_view_refresh_ship_slots(void);
void orbit_view_scroll_cargo(void);
void orbit_view_refresh_crew_items(void);
void orbit_view_apply_cargo_scroll(void);
void orbit_view_set_cargo_offset(short n);

/* The view ../src/orbview.h takes of an object record (the same 0x22 bytes the
 * port calls `struct object`: `where` is `owner`, `value` is `pic`, `flags` is
 * `f8`, `amount` is `count`).  The dialogs read and write `count` and `tip`
 * through it - the two fields the object table keeps at +0x0A and +0x0E. */
SC3_PACK_PUSH
struct orbit_object {
    short owner;                    /* +0x00: -1 = the player's */
    unsigned pic;                   /* +0x02 */
    short kind;                     /* +0x06: 1 cargo, 2 crew */
    short f8;                       /* +0x08 */
    int count;                      /* +0x0A */
    char *tip;                      /* +0x0E */
};

/* The view ../src/orbview.h takes of a dig site: the planet and the two screen
 * coordinates the view moves the icon to. */
struct orbit_dig {
    short planet;                   /* +0x00 */
    short x, y;                     /* +0x02 */
};
SC3_PACK_POP

/* --- entering the orbit (orbit.c) ----------------------------------------- */
char colony_actions_available(void);
void orbit_enter_planet(short planet);
void galaxy_post_refresh(void);
void orbit_clear_crew_highlight(void);
void orbit_blink_crew_highlight(void);

/* --- the interaction (orbit.c, orbsuit.c, orbdraw2.c, wip/orbevwip.c) -----
 * The five refresh hooks / dialogs the events need.  `sub_0192b0` is the
 * "marker dropped" sound and blink; `sub_019420` installs the callback a
 * confirmed dialogue runs once; `orbit_update_suitability` drives the seventeen
 * bars under the surface and `orbit_redraw_overlay` puts the surface back when
 * the marker goes away. */
void sub_0192b0(void);
void sub_019420(int (*f)(void), int arg);
void orbit_drag_clear(void);
void orbit_update_suitability(struct sc3_point p);
void orbit_redraw_overlay(void);
void orbit_view_refresh_colony_markers(void);

/* 0x194D0: the events of interface mode 3 (see the .c for what is a stand-in). */
struct ui_event;
void orbit_view_handle_event(struct ui_event *e);

/* 0x0B0D9C: which of the orbit dialogs is open (0 = none). */
extern int orbit_dialog;
/* 0x0B4868: how many dig sites the player has started (the story reads it) -
 * the image's variable, so a save keeps it (GOLB). */
unsigned *digsites_started_ptr(void);
#define digsites_started (*digsites_started_ptr())
/* 0x0B0D80 / 0x0B0D84: the hooks orbicon.c's sub_01e660/670 install. */
extern char (*orbit_hook_a)(void), (*orbit_hook_b)(void);
/* the strings of the starbase-upgrade dialog (0x0A60A8 .. 0x0A60D8) */
extern char *orbit_status_tip, *orbit_cost_tip, *orbit_avail_tip;
extern char *orbit_progress_tip, *orbit_upgraded_tip;
/* 0x0E14AC: what each of the ten upgrade rows costs */
extern short orbit_upgrade_costs[10];
/* the object whose verb menu is open (0x0B4A..), -1 when none is; the artifact
 * verbs read it too */
extern signed char menu_object;

/* 0x1E1B0: the picture a ship slot shows (a *picture id*, not a count). */
int orbit_object_count(int fleet, signed char o);

/* --- the orbit view's dialogs (game_orbit_dialogs.c) ---------------------
 * The functions that push a dialog's group and build its widgets: the three
 * transfer buttons, a click on a crew slot, the colony and dig-site transfers,
 * the starbase upgrades and a ship's crew. */
int  orbit_dialogs_init_world(const sc3_data *data);
int  orbit_dialogs_ready(void);
void orbit_transfer_click(struct ui_event *e);
void orbit_close_transfer(void);
void orbit_open_ru_transfer(struct sc3_point p);
void orbit_open_crew_transfer(struct sc3_point p);
void orbit_action_click(struct ui_event *e);
void orbit_open_create_colony(struct ui_event *e);
void orbit_open_create_dig(struct ui_event *e);
void orbit_open_crew_transfer_race(struct ui_event *e);
void orbit_open_site_transfer(struct ui_event *e);
void orbit_open_starbase_upgrades(struct ui_event *e);
void orbit_open_ship_crew(struct ui_event *e);
void orbit_object_menu(struct ui_event *e);
/* What that menu would show on entry `i` of object `ob`'s verbs (NULL = no
 * entry).  The menu itself waits for a click, so this is what a test reads. */
char *orbit_object_menu_label(signed char ob, int i);

/* The dialog templates the events wrote into, for the tests: the group record of
 * dialog `id` (1, 3, 5, 6, 7, 8, 9, 10, 11) or NULL. */
struct gui_group;
const struct gui_group *orbit_dialog_group(int id);

/* --- drawing -------------------------------------------------------------- */
void orbit_draw_planet_surface(void);
void orbit_draw_panel_bg(void);
void orbit_draw_planet_tooltip(void);
void orbit_draw_resource_counters(void);
void orbit_draw_crew_counters(void);
void orbit_draw_ship_counters(void);
void orbit_draw_colony_dig(void);

/* --- the palette of the surface (../src/plaspal.c) ------------------------
 * Moved to its own module with the rest of the plasma map: see game_plasma.h. */

/* --- icons ---------------------------------------------------------------- */
unsigned race_colony_icon(signed char race);
unsigned race_digsite_icon(signed char race);

#endif
