/* The orbit view - see game_orbit.h. */
#include "game_orbit.h"

#include "game_artverbs.h"

#include "game_colony.h"
#include "game_clock.h"     /* clock_pause */
#include "game_draw.h"
#include "game_files.h"
#include "game_fleet.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"     /* interface_set_mode, SC3_EV_* */
#include "game_input.h"
#include "game_mem.h"
#include "game_objects.h"
#include "game_piccache.h"
#include "game_plasma.h"
#include "game_queue.h"     /* queue_schedule_event */
#include "game_random.h"
#include "game_system.h"    /* system_view_draw_planet_tooltip */
#include "game_text.h"
#include "game_tctx.h"
#include "game_uishade.h"   /* sub_015040 */
#include "game_video.h"
#include "game_world.h"

#include <stdlib.h>
#include <string.h>

/* --- the state of the view ------------------------------------------------ */
/* The orbit planet is the image's variable (the colony and fleet modules read
 * it through `orbit_planet_ptr`), so the view writes that one, not a copy. */
short orbit_selected = -1;
#define orbit_planet (*orbit_planet_ptr())
short orbit_cargo_scroll;
short orbit_cargo_max;
int orbit_text_ctx = -1;
char *orbit_dig_tip;
char *orbit_colony_tip;
int orbit_slot_fleet[2][17];
struct ship *orbit_slot_ship[2][17];
short orbit_cargo_items[14];
short orbit_slot_object[2][17];
short orbit_top_items[3];
struct sprite orbit_panel_save;
short orbit_crew_items[17];
short orbit_marker_x, orbit_marker_y;

/* The marker as one point.  ../src passes the image's two adjacent shorts as a
 * `struct point` (`*(struct point *)&orbit_marker_x`); the port's two globals
 * need not be adjacent, so the point is built from them. */
static struct sc3_point orbit_marker_point(void)
{
    struct sc3_point p;

    p.x = orbit_marker_x;
    p.y = orbit_marker_y;
    return p;
}
int orbit_blink_slot = -1, orbit_blink_time;

#define OMIN(a, b) ((a) < (b) ? (a) : (b))
#define OMAX(a, b) ((a) > (b) ? (a) : (b))

/* `struct orbit_object` and `struct orbit_dig` (the views the orbit view and its
 * dialogs take of an object and a dig site) are in game_orbit.h, so
 * game_orbit_dialogs.c reads the same records through the same names. */

static const struct sc3_data *orbit_data_ptr;

/* The five labels of the starbase-upgrade dialog, out of the image at 0x0A60A8
 * .. 0x0A60D8 ("Status:", "Cost (RUs):", "Available", "Progress (%):",
 * "Upgraded").  They are pointers into the data object, as the original's
 * `dat_0a60a8` … `dat_0a60d8` are. */
#define SC3_ORBIT_STATUS_VA  0x000A60A8u
#define SC3_ORBIT_COST_VA    0x000A60B0u
#define SC3_ORBIT_AVAIL_VA   0x000A60BCu
#define SC3_ORBIT_PROGRESS_VA 0x000A60C8u
#define SC3_ORBIT_UPGRADED_VA 0x000A60D8u
#define SC3_ORBIT_DIG_TIP_VA    0x000B0D88u   /* char *orbit_dig_tip    */
#define SC3_ORBIT_COLONY_TIP_VA 0x000B0D8Cu   /* char *orbit_colony_tip */

char *orbit_status_tip;                 /* 0x0A60A8 */
char *orbit_cost_tip;                   /* 0x0A60B0 */
char *orbit_avail_tip;                  /* 0x0A60BC */
char *orbit_progress_tip;               /* 0x0A60C8 */
char *orbit_upgraded_tip;               /* 0x0A60D8 */

int orbit_init(const struct sc3_data *data)
{
    orbit_data_ptr = data;
    orbit_status_tip = (char *)sc3_data_at(data, SC3_ORBIT_STATUS_VA);
    orbit_cost_tip = (char *)sc3_data_at(data, SC3_ORBIT_COST_VA);
    orbit_avail_tip = (char *)sc3_data_at(data, SC3_ORBIT_AVAIL_VA);
    orbit_progress_tip = (char *)sc3_data_at(data, SC3_ORBIT_PROGRESS_VA);
    orbit_upgraded_tip = (char *)sc3_data_at(data, SC3_ORBIT_UPGRADED_VA);
    /* 0x0B0D88 / 0x0B0D8C: the tips of the panel's dig and colony widgets are
     * `char *` variables of the image ("Dig" 0x0A5F70, "Colony" 0x0A5F74) that the
     * orbit functions copy into the widget records.  The port declared the two
     * globals but never set them, so both widgets (and the dialogs' colony/dig
     * slots) had no tip.  The variables hold image addresses: read the address,
     * then translate it. */
    {
        const uint32_t *va;

        va = (const uint32_t *)sc3_data_at_n(data, SC3_ORBIT_DIG_TIP_VA, sizeof(uint32_t));
        orbit_dig_tip = va != NULL ? (char *)sc3_data_at(data, *va) : NULL;
        va = (const uint32_t *)sc3_data_at_n(data, SC3_ORBIT_COLONY_TIP_VA, sizeof(uint32_t));
        orbit_colony_tip = va != NULL ? (char *)sc3_data_at(data, *va) : NULL;
    }
    /* the nine dialog templates the events push, and the strings they write */
    if (orbit_dialogs_init_world(data) != 0)
        return -1;
    /* and the artifact verbs the object menu offers */
    if (artverbs_init_world(data) != 0)
        return -1;
    return 0;
}

#define orbit_data() orbit_data_ptr

/* The widget templates of the image, as the original declares them. */
static struct widget1 *orbit_tmpl1(void)
{
    return (struct widget1 *)sc3_data_at_n(orbit_data(), SC3_ORBIT_WIDGET1_VA, 5);
}

static struct widget2 *orbit_tmpl2(void)
{
    return (struct widget2 *)sc3_data_at_n(orbit_data(), SC3_ORBIT_WIDGET2_VA, 0x44);
}

static struct widget2 *orbit_tmpl2b(void)
{
    return (struct widget2 *)sc3_data_at_n(orbit_data(), SC3_ORBIT_WIDGET2B_VA, 3);
}

static struct widget3 *orbit_tmpl3(void)
{
    return (struct widget3 *)sc3_data_at_n(orbit_data(), SC3_ORBIT_WIDGET3_VA, 1);
}

static struct widget4 *orbit_tmpl4(void)
{
    return (struct widget4 *)sc3_data_at_n(orbit_data(), SC3_ORBIT_WIDGET4_VA, 0x11);
}

/* --- the helpers the view needs ------------------------------------------- */

/* 0x1E1B0: which picture of an object a slot shows.  The decompiler named this
 * `orbit_object_count`, but the number is a *picture id*: the object's `value`
 * (its icon), +3 for the player's own fleet (`fleet == 0`), +1 for the fleet
 * that orbits the planet, and the plain value otherwise - the icon sets carry
 * the variants next to each other (STAR200 has 349 records).  That is why a slot
 * with the stand-in (0) used to draw pack 0's record 0 over the whole surface. */
int orbit_object_count(int fleet, signed char o)
{
    int orbiting = fleet_find_orbiting(*orbit_planet_ptr());
    struct object *obj = object_get(o);

    if (obj == NULL)
        return 0;                       /* the original does not test this */
    if (fleet == 0 && o != 0x1E)
        return obj->value + 3;
    if (fleet == orbiting && orbiting != -1)
        return obj->value + 1;
    return obj->value;
}


/* --- orbit.c -------------------------------------------------------------- */

char colony_actions_available(void)
{
    return 1;
}

void orbit_enter_planet(short planet)
{
    orbit_planet = planet;
    planet_set_flag(planet, 6, 1);
    if (colony_find(orbit_planet) != NULL)
        race_set_flag(colony_get_race(orbit_planet), 1, 1);
    colony_collect_ru();
    colony_collect_stored_object();
    colony_collect_research();
    digsite_collect();
    ui_post_event(0x4000, 0x14);
}

void galaxy_post_refresh(void)
{
    ui_post_event(0x4000, 0x15);
}

void orbit_clear_crew_highlight(void)
{
    int n;

    draw_begin();
    for (n = 0x11; n != 0x22; n++)
        widget2_set_flags(n, 4, 0);
    /* ../src/orbit.c:66 indexes the 17 crew items with the *widget* number
     * (0x11..0x21, or -1 for none): it reads past the array - garbage, never -1
     * in practice, so the selected widget gets its highlight back - or the
     * short in front of it.  The port does not read outside the array: a
     * selection always gets its highlight, "none" (-1) never (widget -1 is no
     * widget anyway). */
    if (orbit_selected >= 0
            && (orbit_selected >= 17 || orbit_crew_items[orbit_selected] != -1))
        widget2_set_flags(orbit_selected, 4, 1);
    orbit_blink_slot = -1;
    draw_end();
    /* ../src/orbit.c:70: the clock `sub_0192b0` stopped while the crew slots
     * blinked runs again here; without it the world clock stayed frozen after a
     * marker was placed until the next view change resumed it. */
    clock_resume();
}

void orbit_blink_crew_highlight(void)
{
    if (orbit_blink_slot != -1 && get_ticks() - orbit_blink_time > 100) {
        orbit_blink_time = get_ticks();
        if (orbit_crew_items[orbit_blink_slot] != -1)
            widget2_set_flags(orbit_blink_slot + 0x11, 4, 0);
        if (++orbit_blink_slot != -1 && orbit_crew_items[orbit_blink_slot] != -1)
            widget2_set_flags(orbit_blink_slot + 0x11, 4, 0);
        if (orbit_blink_slot >= 0x11 || orbit_crew_items[orbit_blink_slot] == -1)
            orbit_blink_slot = 0;
        if (orbit_crew_items[orbit_blink_slot] != -1)
            widget2_set_flags(orbit_blink_slot + 0x11, 4, 1);
    }
}

/* --- orbcargo.c ----------------------------------------------------------- */

void orbit_view_apply_cargo_scroll(void)
{
    int v;

    v = slider_get_value(0) > 0 ? slider_get_value(0) : 0;
    if (v != orbit_cargo_scroll) {
        orbit_cargo_scroll = (short)v;
        orbit_view_scroll_cargo();
    }
}

void orbit_view_set_cargo_offset(short n)
{
    if (n != orbit_cargo_max) {
        orbit_cargo_max = n;
        slider_set_max(0, n);
        orbit_view_apply_cargo_scroll();
    }
}

/* --- orbscrl.c ------------------------------------------------------------ */

void orbit_view_scroll_cargo(void)
{
    short cap, o, n;
    struct object *obj;
    signed char id;
    int w;

    cap = (short)object_capacity();
    for (o = 0; (unsigned)o < 14; o++)
        orbit_cargo_items[o] = -1;
    n = (short)-orbit_cargo_scroll;
    for (o = 0; o < cap; o++) {
        obj = object_get((signed char)o);
        if (obj != NULL && obj->where == (short)-1 && ((struct orbit_object *)obj)->kind == 1) {
            if (n >= 0 && (unsigned)n < 14)
                orbit_cargo_items[n] = o;
            n++;
        }
    }
    orbit_view_set_cargo_offset((short)(n + orbit_cargo_scroll));
    for (o = 0; (unsigned)o < 14; o++) {
        w = o + 3;
        id = (signed char)orbit_cargo_items[o];
        if (object_get(id) == NULL) {
            widget2_set_flags(w, 2, 1);
            widget2_set_tip(w, NULL);
            widget2_set_picture(w, (unsigned)-1);
        } else {
            obj = object_get(id);
            widget2_set_flags(w, 2, 0);
            widget2_set_tip(w, ((struct orbit_object *)obj)->tip);
            widget2_set_picture(w, ((struct orbit_object *)obj)->pic);
        }
    }
}

void orbit_view_refresh_crew_items(void)
{
    short cap;
    int i;
    unsigned n;
    struct object *obj;
    struct race *r;
    signed char o;

    cap = (short)object_capacity();
    for (n = 0; n < 17; n++)
        orbit_crew_items[n] = -1;
    n = 0;
    for (i = 0; i < cap; i++) {
        obj = object_get((signed char)i);
        if (obj != NULL && obj->where == (short)-1) {
            r = race_get(res_of_object((signed char)i));
            if (((struct orbit_object *)obj)->kind == 2 && r != NULL && r->cls == 0) {
                if ((int)n >= 0 && n < 17)
                    orbit_crew_items[n] = (short)i;
                n++;
            }
        }
    }
    for (n = 0; n < 17; n++) {
        o = (signed char)orbit_crew_items[n];
        obj = object_get(o);
        if (obj == NULL) {
            widget2_set_flags((int)(n + 0x11), 2, 1);
            widget2_set_tip((int)(n + 0x11), NULL);
            widget2_set_picture((int)(n + 0x11), (unsigned)-1);
        } else {
            widget2_set_flags((int)(n + 0x11), 2, 0);
            widget2_set_tip((int)(n + 0x11), ((struct orbit_object *)obj)->tip);
            widget2_set_picture((int)(n + 0x11), ((struct orbit_object *)obj)->pic);
        }
    }
}

/* --- wip/orbviwip.c: the two drafts --------------------------------------- */

void orbit_view_build_lists(void)
{
    short cap;
    struct ship *special;
    unsigned short i;
    short o;
    unsigned short n;
    struct object *obj;
    struct race *r;
    short row;
    int fleet;
    struct fleet *f;
    struct ship *s;

    cap = (short)object_capacity();
    special = fleet_find_ship_type3();
    orbit_top_items[0] = 0x47;
    orbit_top_items[1] = 0x48;
    orbit_top_items[2] = 0x36;
    for (i = 0; i < 14; i++)
        orbit_cargo_items[(short)i] = -1;
    n = (unsigned short)-orbit_cargo_scroll;
    for (o = 0; o < cap; o++) {
        obj = object_get((signed char)o);
        if (obj != NULL && obj->where == (short)-1 && ((struct orbit_object *)obj)->kind == 1) {
            if ((short)n >= 0 && n < 14)
                orbit_cargo_items[(short)n] = o;
            n++;
        }
    }
    for (i = 0; i < 17; i++)
        orbit_crew_items[(short)i] = -1;
    n = 0;
    for (o = 0; o < cap; o++) {
        obj = object_get((signed char)o);
        if (obj != NULL && obj->where == (short)-1) {
            r = race_get(res_of_object((signed char)o));
            if (((struct orbit_object *)obj)->kind == 2 && r != NULL && r->cls == 0) {
                if ((short)n >= 0 && n < 17)
                    orbit_crew_items[(short)n] = o;
                n++;
            }
        }
    }
    for (row = 0; row < 2; row++)
        for (o = 0; o < 17; o++) {
            orbit_slot_object[row][o] = -1;
            orbit_slot_fleet[row][o] = -1;
            orbit_slot_ship[row][o] = NULL;
        }
    orbit_slot_object[0][0] = 0x1E;
    orbit_slot_fleet[0][0] = 0;
    orbit_slot_ship[0][0] = special;
    if (colony_has_facility(orbit_planet)) {
        orbit_slot_object[1][0] = 0x4A;
        orbit_slot_fleet[1][0] = -1;
        orbit_slot_ship[1][0] = NULL;
    }
    n = 1;
    row = 0;
    fleet = 0;
    for (;;) {
        f = fleet_get(fleet);
        if (f != NULL)
            for (s = fleet_ship_next(fleet, NULL); s != NULL; s = fleet_ship_next(fleet, s)) {
                if (s != special && s->crew > 0) {
                    orbit_slot_object[row][(short)n] = object_kind_of_res(s->type);
                    orbit_slot_fleet[row][(short)n] = fleet;
                    orbit_slot_ship[row][(short)n] = s;
                    if (++n == 17) {
                        row++;
                        n = (unsigned short)(colony_has_facility(orbit_planet) != 0);
                    }
                    if (row == 2)
                        return;
                }
            }
        fleet = fleet_find_next_by_planet(orbit_planet, fleet);
        if (fleet == -1)
            return;
    }
}

void orbit_view_refresh_ship_slots(void)
{
    struct ship *special;
    int row, i, fleet;
    unsigned n;
    struct fleet *f;
    struct ship *s;

    special = fleet_find_ship_type3();
    for (row = 0; row < 2; row++)
        for (i = 0; i < 17; i++) {
            orbit_slot_fleet[row][i] = -1;
            orbit_slot_object[row][i] = -1;
            orbit_slot_ship[row][i] = NULL;
        }
    orbit_slot_object[0][0] = 0x1E;
    orbit_slot_ship[0][0] = special;
    orbit_slot_fleet[0][0] = 0;
    if (colony_has_facility(orbit_planet)) {
        orbit_slot_ship[1][0] = NULL;
        orbit_slot_object[1][0] = 0x4A;
        orbit_slot_fleet[1][0] = -1;
    }
    n = 1;
    row = 0;
    fleet = 0;
    for (;;) {
        f = fleet_get(fleet);
        if (f != NULL)
            for (s = fleet_ship_next(fleet, NULL); s != NULL; s = fleet_ship_next(fleet, s)) {
                if (s != special && s->crew > 0) {
                    orbit_slot_object[row][n] = object_kind_of_res(s->type);
                    orbit_slot_fleet[row][n] = fleet;
                    orbit_slot_ship[row][n] = s;
                    if (++n == 17) {
                        row++;
                        n = (unsigned)(colony_has_facility(orbit_planet) != 0);
                    }
                    if (row == 2)
                        return;
                }
            }
        fleet = fleet_find_next_by_planet(orbit_planet, fleet);
        if (fleet == -1)
            return;
    }
}

/* --- orbvbld.c ------------------------------------------------------------ */

int orbit_view_build_widgets(void)
{
    struct colony *c;
    short d;
    struct digsite *ds;
    struct widget2 *w;
    signed char o;
    struct object *obj = NULL;
    unsigned pic;
    unsigned n;
    int r, k, j;
    int y;

    c = colony_find(orbit_planet);
    d = (short)digsite_find_by_planet(orbit_planet);
    ds = digsite_get(d);
    widget1_add_n(orbit_tmpl1(), 5);
    widget2_add_n(orbit_tmpl2(), 0x44);
    widget2_add_n(orbit_tmpl2b(), 3);
    widget3_add_n(orbit_tmpl3(), 1);
    widget4_add_n(orbit_tmpl4(), 0x11);
    widget1_set_flags(0, 2, (char)!system_is_navigable());
    widget1_set_flags(3, 2, (char)!colony_is_player_active());
    slider_set_max(0, orbit_cargo_max);
    for (n = 0; n < 0x44; n++) {
        o = (signed char)-1;
        pic = 0;
        if ((int)n < 3) {
            j = (int)n;
            o = (signed char)orbit_top_items[j];
            obj = object_get(o);
            pic = obj != NULL ? ((struct orbit_object *)obj)->pic : 0;
        } else if ((int)n < 0x11) {
            j = (int)n - 3;
            o = (signed char)orbit_cargo_items[j];
            obj = object_get(o);
            pic = obj != NULL ? ((struct orbit_object *)obj)->pic : 0;
        } else if ((int)n < 0x22) {
            j = (int)n - 0x11;
            o = (signed char)orbit_crew_items[j];
            obj = object_get(o);
            pic = obj != NULL ? ((struct orbit_object *)obj)->pic : 0;
        } else if ((int)n < 0x46) {
            k = (int)n - 0x22;
            r = k / 17;
            k = k % 17;
            o = (signed char)orbit_slot_object[r][k];
            obj = object_get(o);
            pic = orbit_object_count(orbit_slot_fleet[r][k], o);
        }
        if (o == (signed char)-1) {
            widget2_set_flags((int)n, 2, 1);
            widget2_set_tip((int)n, NULL);
            widget2_set_picture((int)n, (unsigned)-1);
        } else {
            widget2_set_flags((int)n, 2, 0);
            widget2_set_tip((int)n, obj != NULL ? ((struct orbit_object *)obj)->tip : NULL);
            widget2_set_picture((int)n, pic);
        }
    }
    n = 0x44;
    if (c != NULL) {
        w = widget2_ptr((int)n);
        widget2_set_picture((int)n, race_colony_icon(c->race));
        if (w != NULL) {
            w->x1 = OMIN(OMAX(c->a - 0x11, 0), 0x232);
            w->y1 = OMIN(OMAX(c->b - 0x11, 0xF0), 0x1BD);
            w->x2 = w->x1 + 0x23;
            w->y2 = w->y1 + 0x23;
        }
        widget2_set_flags((int)n, 1, 0);
        widget2_set_flags((int)n, 2, (char)(c->side != 0));
        widget2_set_tip((int)n, orbit_colony_tip);
    } else {
        widget2_set_flags((int)n, 1, 1);
    }
    n++;
    if (ds != NULL && !(ds->flags.w & 1)) {
        struct orbit_dig *dg = (struct orbit_dig *)ds;

        dg->x = (short)OMIN(OMAX(dg->x, 0x11), 0x244);
        dg->y = (short)OMIN(OMAX(dg->y, 0x101), 0x1CF);
        if (digsite_test_flag(d, 2)) {
            w = widget2_ptr((int)n);
            widget2_set_flags((int)n, 1, 0);
            widget2_set_flags((int)n, 2, 0);
            widget2_set_tip((int)n, orbit_dig_tip);
            if (w != NULL) {
                struct orbit_dig *dg2 = (struct orbit_dig *)ds;

                w->x1 = dg2->x - 0x11;
                y = dg2->y;
                w->y1 = y - 0x11;
                w->x2 = w->x1 + 0x23;
                w->y2 = y + 0x12;
            }
        }
    }
    widget2_set_flags(0x46, 1, (char)(orbit_planet == -1));
    orbit_text_ctx = push_text_context(3, 0xB4, 0x255, 0xE7);
    set_text_context(orbit_text_ctx, 1, 0xF, 0);
    return text_context_select(orbit_text_ctx);
}

/* --- orbview.c ------------------------------------------------------------ */

void orbit_view_redraw(void)
{
    /* headless: nothing is drawn, so the picture packs are never opened */
    if (!gui_draw_enabled_get())
        return;
    draw_begin();
    draw_sprite(get_cached_picture(0x2580002u, 1));
    draw_sprite_at(&orbit_panel_save, 0, 0xF0);
    orbit_draw_resource_counters();
    orbit_draw_crew_counters();
    orbit_draw_ship_counters();
    gui_draw_all();
    orbit_draw_colony_dig();
    draw_end();
}


void orbit_view_close(void)
{
    /* ../src/orbview.c:20 - the surface map of the planet goes first */
    plasma_map_free();
    orbit_view_free_panel();
    gui_shutdown();
    if (orbit_text_ctx != -1) {
        pop_text_context(orbit_text_ctx);
        orbit_text_ctx = -1;
    }
}

void orbit_view_free_panel(void)
{
    sprite_free(&orbit_panel_save);
}

int orbit_view_open(void)
{
    orbit_selected = -1;
    orbit_cargo_scroll = 0;
    set_color(0);
    /* ../src/orbview.c:38 - the panel at the bottom of the screen, x 0..0x255,
     * y 0xF0..0x1E0, filled with the draw colour */
    fill_rect(2, 0, 0xF0, 0x255, 0x1E0);
    orbit_view_build_lists();
    orbit_view_build_widgets();
    orbit_view_scroll_cargo();
    /* ../src/orbview.c:43-44 - the surface's buffer and the palette it is shaded
     * with, then the surface itself (:45).  `plasma_map_free` is in
     * `orbit_view_close`, as in :20. */
    plasma_map_alloc();
    plasma_map_build_palette();
    if (gui_draw_enabled_get())
        orbit_draw_planet_surface();
    if (!gui_draw_enabled_get())
        return 0;
    orbit_panel_save = sprite_init();
    capture_rect(&orbit_panel_save, 0, 0xF0, 0x255, 0x1E0);
    orbit_view_redraw();
    orbit_draw_planet_tooltip();
    return 0;


}

/* --- orbdraw.c and orbdraw2.c --------------------------------------------- */

/* ../src/orbdraw.c:6 - 0x1DED0.  A visited planet (or no planet at all) shows the
 * picture 0x2580003; an unvisited one gets a *generated* surface: the plasma
 * height map, seeded with `current_system * 0xE1 + orbit_planet`, drawn into the
 * clipped rectangle 0..0x254 x 0xF0..0x1DF and then overlaid with the 13 x 25
 * latitude/longitude grid. */
void orbit_draw_planet_surface(void)
{
    int i;
    short v;

    if (orbit_planet == -1 || planet_is_visited(orbit_planet)) {
        draw_sprite(get_cached_picture(0x2580003u, 1));
        return;
    }
    set_clip_rect_wh(0, 0xF0, 0x255, 0xF0);
    sub_061740(*current_system_ptr() * 0xE1 + orbit_planet);
    draw_begin();
    plasma_map_init();
    set_color(0);
    for (i = 0; i < 13; i++) {
        v = (short)(i * 0xF0 / 13 + 0xF0);
        draw_line(0, v, 0x254, v);
    }
    for (i = 0; i < 25; i++) {
        v = (short)(i * 0x255 / 25);
        draw_line(v, 0, v, 0x1DF);
    }
    draw_end();
    reset_clip_rect();
}

void orbit_draw_panel_bg(void)
{
    draw_sprite(&orbit_panel_save);
}

void orbit_draw_planet_tooltip(void)
{
    if (orbit_planet >= 0 && !planet_is_visited(orbit_planet)) {
        draw_begin();
        text_context_activate(orbit_text_ctx);
        system_view_draw_planet_tooltip(9, 0xB8, (short)orbit_planet);
        draw_end();
    }
}

/* --- the counters --------------------------------------------------------- */

/* ../src 0x1E1E0: the amounts of the three "top" objects (the table at
 * 0x0E1508, which `orbit_view_build_lists` fills with 0x47 / 0x48 / 0x36) as a
 * number in the lower right corner of each icon.  An object whose `value` is 0
 * gets no number. */
void orbit_draw_resource_counters(void)
{
    unsigned short i;
    struct widget2 *w;
    struct object *o;

    for (i = 0; i < 3; i++) {
        w = widget2_ptr((int)(short)i);
        if (w == NULL)
            continue;                   /* the original does not bound this */
        o = object_get((signed char)orbit_top_items[i]);
        if (o != NULL && o->value != 0) {
            char text[12];
            int y;

            load_font(2);
            y = w->y2 - 1;
            set_color(0);
            fill_rect(2, w->x1 + 1, w->y2 - cursor_h, w->x2 - 1, y);
            set_text_colors(0xF, -1);
            sprintf(text, "%d", (int)o->amount);
            set_text_pos(w->x2 - text_width((unsigned char *)text), w->y2 - cursor_h);
            draw_text((unsigned char *)text);
        }
    }
}

void orbit_draw_crew_counters(void)
{
    char text[20];
    char buf[12];
    int y2, x1, x2, y;
    short i;
    signed char id;
    struct widget2 *w;
    struct object *o;

    for (i = 0; (unsigned)i < 17; i++) {
        w = widget2_ptr(i + 0x11);
        if (w == NULL)
            continue;
        x1 = w->x1;
        x2 = w->x2;
        y2 = w->y2 - 1;
        x1++;
        x2--;
        id = (signed char)orbit_crew_items[i];
        o = object_get(id);
        if (o != NULL && ((struct orbit_object *)o)->pic != 0) {
            load_font(2);
            y = y2 - cursor_h;
            set_color(0);
            fill_rect(2, x1, y, x2, y2);
            set_text_colors(0xF, -1);
            sprintf(buf, "%d", ((struct orbit_object *)o)->count);
            strcpy(text, buf);
            set_text_pos(x2 - text_width((unsigned char *)text), y2 - cursor_h + 1);
            draw_text((unsigned char *)text);
        }
    }
}

void orbit_draw_ship_counters(void)
{
    char max[12];
    char crew[12];
    char text[20];
    short row, i, m;
    signed char id;
    struct widget2 *w;
    int x1, x2, y2, y;
    struct ship *s;

    for (row = 0; row < 2; row++)
        for (i = 0; i < 17; i++) {
            w = widget2_ptr(i + 0x22 + row * 17);
            if (w == NULL)
                continue;
            x2 = w->x2 - 1;
            x1 = w->x1 + 1;
            y2 = w->y2 - 1;
            id = (signed char)orbit_slot_object[row][i];
            if (object_get(id) != NULL && (s = orbit_slot_ship[row][i]) != NULL) {
                /* ../src/orbships.c:26: the maximum crew of the ship's class at
                 * the ship's level (+0x03, `kind` in the port's struct ship) - a
                 * ship built with a researched artifact has the larger crew.  The
                 * port passed level 0 here (the dialogs already pass `kind`). */
                m = (short)res_dispatch((unsigned char)s->type, s->kind);
                load_font(2);
                y = y2 - cursor_h;
                set_color(0);
                fill_rect(2, x1, y, x2, y2);
                set_text_colors(0xF, -1);
                sprintf(crew, "%d", (int)s->crew);
                strcpy(text, crew);
                sprintf(max, "%d", (int)m);
                strcat(text, "/");
                strcat(text, max);
                set_text_pos(x2 - text_width((unsigned char *)text), y2 - cursor_h + 1);
                draw_text((unsigned char *)text);
            }
        }
}

void orbit_draw_colony_dig(void)
{
    char buf[12];
    struct colony *c;
    struct digsite *ds;
    struct widget2 *w;
    int y, x2, yy;

    c = colony_find(orbit_planet);
    ds = digsite_get((short)digsite_find_by_planet(orbit_planet));
    draw_begin();
    if (c != NULL)
        widget2_draw_one(0x44);
    if (ds != NULL && !(ds->flags.w & 1)) {
        if (ds->flags.w & 2) {
            widget2_draw_one(0x45);
            w = widget2_ptr(0x45);
            if (w != NULL) {
                x2 = w->x2;
                y = w->y2;
                load_font(2);
                set_text_colors(0xF, -1);
                y--;
                /* ../src/orbdig2.c:26: the percentage dug, `done * 100 / total`
                 * in orbdraw.h's names - `progress` (+0x0D) and `needed` (+0x07)
                 * in the port's struct digsite, which `digsite_advance` moves on
                 * once a second and announces with the refresh 0x4000/0x10.  This
                 * printed a constant 0% before.  A zero `needed` would be a
                 * divide error in the original; the port prints 0 instead. */
                sprintf(buf, "%d%%", ds->needed != 0 ? ds->progress * 100 / ds->needed : 0);
                yy = y - cursor_h;
                x2--;
                x2 -= text_width((unsigned char *)buf);
                set_text_pos(x2, yy + 1);
                draw_text((unsigned char *)buf);
            }
        } else {
            draw_sprite_at(get_cached_picture(0xC8015Au, 1),
                           (short)(((struct orbit_dig *)ds)->x - 0x11),
                           (short)(((struct orbit_dig *)ds)->y - 0x11));
        }
    }
    if (orbit_marker_x != 0 || orbit_marker_y != 0)
        draw_sprite_at(get_cached_picture(0xC8015Bu, 1), (short)(orbit_marker_x - 0x11),
                       (short)(orbit_marker_y - 0x11));
    draw_end();
}

unsigned race_colony_icon(signed char race)
{
    switch (race_get_kind(race)) {
    case 1:
        return 0xC80153u;
    case 2:
        return 0xC80154u;
    case 3:
        return 0xC80155u;
    default:
        return 0xC80152u;
    }
}

unsigned race_digsite_icon(signed char race)
{
    switch (race_get_kind(race)) {
    case 1:
        return 0xC80157u;
    case 2:
        return 0xC80158u;
    case 3:
        return 0xC80159u;
    default:
        return 0xC80156u;
    }
}

/* ==========================================================================
 * The interaction of the orbit view: ../src/orbit.c's sub_0192b0 and
 * sub_019420, orbsuit.c (the suitability bars under the mouse), orbdraw2.c
 * (the overlay) and the draft wip/orbevwip.c for `orbit_view_handle_event`
 * itself (7780 bytes, 85 callees - ../src has no reconstruction of it).
 * ========================================================================== */

/* --- the state the events read (0x0B0D80 .. 0x0E14AC) ------------------- */
#define ORBIT_DIALOG_GROUP  0            /* the widget3/2 group the dialogs use */
int orbit_dialog;                        /* 0x0B0D9C: which dialog is open     */
short orbit_upgrade_costs[10];           /* 0x0E14AC: what each upgrade costs  */
/* the story's "how many dig sites have been started" counter (0x0B4868): the
 * story modules of ../src read it through this name.  It is the image's int, a
 * GOLB field a save keeps (../src/clock.c:72-84): the port used to keep a private
 * counter that a save did not write and a load did not restore, so after loading
 * a game the next dig site counted as the first again and the story's orbit hook
 * (../src/story.c:268-275) restarted the race-10 chain of 0x10A40 (nodes 0x47F,
 * 0x481, 0x484, 0x487, 0x48B, 0x48F) - "story events repeat". */
#define SC3_DIGSITES_STARTED_VA 0x000B4868u
static unsigned digsites_started_unbound;        /* before orbit_init only */

unsigned *digsites_started_ptr(void)
{
    unsigned *p = NULL;

    if (orbit_data_ptr != NULL)
        p = (unsigned *)sc3_data_at_n(orbit_data_ptr, SC3_DIGSITES_STARTED_VA, sizeof(unsigned));
    return p != NULL ? p : &digsites_started_unbound;
}
static int (*orbit_drag_callback)(void);         /* 0x0B0DAC */
static int orbit_drag_arg = -1;                  /* 0x0B0DB0 */
/* 0x0B0D80 / 0x0B0D84: the two hooks orbicon.c installs (sub_01e660/670). They
 * answer "may the player found a colony / open a dig site here"; only the story
 * module sets them, and with no story ported they stay NULL, which the original
 * treats as "yes". */
char (*orbit_hook_a)(void);
char (*orbit_hook_b)(void);
static struct sc3_point orbit_suit_point = { 0, 0 };   /* the point the bars show */

/* 0x19430: forget the drag callback (it runs once). */
void orbit_drag_clear(void)
{
    orbit_drag_callback = NULL;
    orbit_drag_arg = -1;
}

/* 0x19420: install the callback a dialogue runs when it is confirmed. */
void sub_019420(int (*f)(void), int arg)
{
    orbit_drag_callback = f;
    orbit_drag_arg = arg;
}

/* 0x192B0: a marker was dropped - the crew slots start blinking and the clock
 * stops while the player decides. */
void sub_0192b0(void)
{
    orbit_blink_slot = 0;
    clock_pause();
    play_sfx(0xF18, 1, NULL);
}

/* ../src/orbsuit.c: the seventeen bars under the planet surface show how well
 * each race of the crew list fits the point under the mouse.  Three colour
 * bands, and the bars are cleared when the mouse leaves the surface. */
void orbit_update_suitability(struct sc3_point p)
{
    short i;
    signed char r;
    int v;
    signed char id;

    if (orbit_planet != -1 && p.x >= 0 && p.x < 0x255 && p.y >= 0xF0 && p.y < 0x1E0) {
        if (orbit_suit_point.x != p.x || orbit_suit_point.y != p.y) {
            draw_begin();
            for (i = 0; i < 17; i++) {
                id = (signed char)orbit_crew_items[i];
                r = res_of_object(id);
                if (r != (signed char)-1) {
                    v = race_planet_suitability(r, orbit_planet, plasma_map_sample(p));
                    if (v <= 0x21) {
                        bar_set_color_full(i, 0xB4);
                        bar_set_color_empty(i, 0xB5);
                    } else if (v <= 0x43) {
                        bar_set_color_full(i, 0xB2);
                        bar_set_color_empty(i, 0xB3);
                    } else {
                        bar_set_color_full(i, 0xB0);
                        bar_set_color_empty(i, 0xB1);
                    }
                    bar_set_value(i, v > 1 ? v : 1);
                } else {
                    bar_set_value(i, 0);
                }
            }
            draw_end();
        }
    } else {
        gui_set_draw_enabled(0);
        if (orbit_suit_point.x != p.x || orbit_suit_point.y != p.y) {
            for (i = 0; i < 17; i++) {
                bar_set_value(i, 0);
                bar_set_color_full(i, 0);
                bar_set_color_empty(i, 0);
            }
        }
        gui_set_draw_enabled(1);
        widget4_draw_all();
    }
    orbit_suit_point = p;
}

/* ../src/orbdraw2.c: the marker went away, so the surface, the panel and the
 * colony/dig icons are drawn again and the bars follow the stored point. */
void orbit_redraw_overlay(void)
{
    struct sc3_point p;

    p = orbit_suit_point;
    if (orbit_marker_x != 0 || orbit_marker_y != 0) {
        orbit_marker_x = 0;
        orbit_marker_y = 0;
        draw_begin();
        orbit_update_suitability(p);
        orbit_draw_panel_bg();
        orbit_draw_colony_dig();
        draw_end();
    }
}

/* ../src/wip/orbviwip.c (0x1C010, equivalent in unicorn, src/wip/equiv.csv): the
 * colony and dig widgets of the panel after the colony list or the dig site
 * changed (the refresh codes 0x4000/0x11, 0x14, 0x15).  Like
 * orbit_view_build_widgets it puts both rectangles on the planet's own colony and
 * dig coordinates, and the dig widget shows only while the dig runs: begun
 * (flag 2) and not yet collected (flag 1).  The port's earlier body kept the dig
 * widget up after the artifact was dug out (`digsite_collect` sets flag 1 and
 * `digsite_advance` posts 0x11 for exactly this), did not move the rectangles to
 * a new planet, and set a dig picture the original does not set here. */
void orbit_view_refresh_colony_markers(void)
{
    struct colony *c;
    short d;
    struct digsite *ds;
    struct widget2 *w;
    int none;
    short y;
    int n;

    c = colony_find(orbit_planet);
    d = (short)digsite_find_by_planet(orbit_planet);
    ds = digsite_get(d);
    n = 0x44;
    if (c != NULL) {
        w = widget2_ptr_checked(n);
        if (w != NULL) {
            w->x1 = OMIN(OMAX(c->a - 0x11, 0), 0x232);
            w->y1 = OMIN(OMAX(c->b - 0x11, 0xF0), 0x1BD);
            w->x2 = w->x1 + 0x23;
            w->y2 = w->y1 + 0x23;
        }
        widget2_set_flags(n, 1, 0);
        widget2_set_flags(n, 2, (char)(c->side != 0));
        widget2_set_tip(n, orbit_colony_tip);
        none = 0;
        widget2_set_picture(n, race_colony_icon(c->race));
    } else {
        widget2_set_flags(n, 1, 1);
        none = 1;
    }
    widget1_set_flags(3, 2, (char)none);
    n++;
    if (ds != NULL) {
        struct orbit_dig *dg = (struct orbit_dig *)ds;

        dg->x = (short)OMIN(OMAX(dg->x, 0x11), 0x244);
        dg->y = (short)OMIN(OMAX(dg->y, 0x101), 0x1CF);
        if (digsite_test_flag(d, 2) && !digsite_test_flag(d, 1)) {
            w = widget2_ptr_checked(n);
            widget2_set_flags(n, 1, 0);
            widget2_set_flags(n, 2, 0);
            widget2_set_tip(n, orbit_dig_tip);
            if (w != NULL) {
                w->x1 = dg->x - 0x11;
                y = dg->y;
                w->y1 = y - 0x11;
                w->x2 = w->x1 + 0x23;
                w->y2 = y + 0x12;
            }
            return;
        }
    }
    widget2_set_flags(n, 1, 1);
}

/* --- 0x194D0: the events of interface mode 3 ----------------------------
 * The mouse over the surface shows the suitability of the point under it, a
 * click on the surface drops a marker (for a colony, or for a dig site next to
 * one that was already found), 0x4000 refreshes the counters and lists the other
 * orbit functions ask for, and the widget events are the dialogs' OK/cancel, the
 * panel's buttons, the transfer buttons, the object slots and the sliders.
 *
 * The five functions that *open* a dialog (orbit_transfer_click,
 * orbit_object_menu, orbit_action_click, orbit_open_ship_crew and
 * orbit_open_site_transfer, ~27 KB together) are counted stand-ins for now: they
 * push the group and build their widgets, and are the next piece of this
 * screen.  Everything around them - which dialog is open, what its OK and Cancel
 * do, and every slider's arithmetic - is ported, so adding them changes nothing
 * else. */
void orbit_view_handle_event(struct ui_event *e)
{
    short x;
    short d;
    int i, j;
    int n, k, rel, base, cnt, total, mx, v, sv, scroll, fleet, crew, pop;
    signed char ob, race, so;
    struct orbit_object *o;
    struct colony *c;
    struct digsite *ds;
    struct ship *s, *t;
    struct widget2 *w;
    char *p;

    orbit_blink_crew_highlight();
    if (e == NULL)
        return;
    switch (e->type) {
    case UI_EVENT_MOVED:
        /* the mouse moved: the suitability of the marker or of the point under
         * the mouse */
        if (orbit_marker_x != 0 || orbit_marker_y != 0)
            orbit_update_suitability(orbit_marker_point());
        else
            orbit_update_suitability(e->pos);
        return;

    case UI_EVENT_BUTTON_DOWN:
        /* a click on the planet surface */
        if (e->key == 2) {
            orbit_clear_crew_highlight();
            if (orbit_selected != -1) {
                widget2_set_flags(orbit_selected, 4, 0);
                orbit_selected = -1;
            }
            orbit_redraw_overlay();
            return;
        }
        if (orbit_planet == -1 || planet_is_visited(orbit_planet) || e->key == 0)
            break;
        if (orbit_marker_x != 0 || orbit_marker_y != 0) {
            orbit_clear_crew_highlight();
            orbit_redraw_overlay();
            return;
        }
        x = e->pos.x;
        if (x < 0 || x >= 0x255 || e->pos.y < 0xF0 || e->pos.y >= 0x1E0)
            break;
        o = (struct orbit_object *)object_get(0x36);
        d = (short)digsite_find_by_planet(orbit_planet);
        ds = digsite_get(d);
        orbit_redraw_overlay();
        if (o == NULL || o->count == 0)
            break;
        if (ds != NULL && !digsite_test_flag(d, 1)
                && abs(((struct orbit_dig *)ds)->x - e->pos.x) < 0x10
                && abs(((struct orbit_dig *)ds)->y - e->pos.y) < 0x10) {
            /* next to an unexplored dig site: a marker for a dig */
            if (orbit_hook_b != NULL && !orbit_hook_b())
                break;
            orbit_marker_x = (short)OMIN(OMAX(0x10, e->pos.x), 0x245);
            orbit_marker_y = (short)OMIN(OMAX(0x100, e->pos.y), 0x1D0);
            orbit_draw_colony_dig();
            sub_0192b0();
            return;
        }
        /* elsewhere, without a colony: a marker for a colony */
        if (colony_find(orbit_planet) != NULL)
            break;
        if (orbit_hook_a != NULL && !orbit_hook_a())
            break;
        orbit_marker_x = (short)OMIN(OMAX(0x10, e->pos.x), 0x245);
        orbit_marker_y = (short)OMIN(OMAX(0x100, e->pos.y), 0x1D0);
        orbit_draw_colony_dig();
        sub_0192b0();
        return;

    case SC3_EV_REFRESH:
        /* refresh events posted by the orbit functions (only with no dialog up) */
        if (orbit_dialog != 0)
            break;
        switch (e->key) {
        case 1:
        case 2:
        case 3:
            orbit_draw_resource_counters();
            return;
        case 4:
            /* an object changed hands (`object_consume`/`object_mark_used`, the
             * artifact dug up, sent to a colony's lab, used): the cargo row is
             * rebuilt from the object table.  The original calls
             * orbit_view_scroll_cargo here (0x198F4: `call 0x1BB70`); the port
             * called orbit_view_apply_cargo_scroll, which rebuilds only when the
             * scroll bar moved, so the row kept showing the old objects. */
            orbit_view_scroll_cargo();
            return;
        case 7:
            break;
        case 0x11:
            orbit_view_refresh_colony_markers();
            orbit_draw_panel_bg();
            /* fall through */
        case 0x10:
            orbit_draw_colony_dig();
            return;
        case 8:
        case 9:
        case 0x12:
            orbit_view_refresh_ship_slots();
            orbit_draw_ship_counters();
            return;
        case 0x13:
            orbit_view_refresh_crew_items();
            orbit_view_refresh_ship_slots();
            orbit_draw_crew_counters();
            orbit_draw_ship_counters();
            return;
        case 0x14:
        case 0x15:
            /* a new planet: the surface drawn again */
            sprite_free(&orbit_panel_save);
            set_color(0);
            fill_rect(2, 0, 0xF0, 0x255, 0x1E0);
            plasma_map_build_palette();
            orbit_draw_planet_surface();
            capture_rect(&orbit_panel_save, 0, 0xF0, 0x255, 0x1E0);
            sub_015040(0xFF, 0xFF);
            commit_palette();
            orbit_view_refresh_ship_slots();
            orbit_view_refresh_colony_markers();
            colony_find(orbit_planet);          /* unused, as in the original */
            if (colony_can_host_object(orbit_planet))
                colony_collect_stored_object();
            orbit_view_redraw();
            widget2_set_flags(0x46, 1, (char)(orbit_planet == -1));
            orbit_draw_planet_tooltip();
            return;
        default:
            break;
        }
        break;

    case 0x10:
        orbit_view_redraw();
        return;

    case 0x20:
        return;

    case SC3_EV_WIDGET:
        switch (e->key) {
        case 1:
        case 2:
            /* OK (1) or cancel (2) of the open dialog */
            switch (orbit_dialog) {
            case 1:
                gui_group_pop();
                widget2_set_flags(0, 4, 0);
                orbit_draw_resource_counters();
                orbit_dialog = 0;
                return;
            case 3:
                gui_group_pop();
                widget2_set_flags(2, 4, 0);
                orbit_draw_crew_counters();
                orbit_dialog = 0;
                return;
            case 5:
            case 6:
                /* a ship's crew or the race's: both close the same way */
                gui_group_pop();
                widget2_set_flags(orbit_selected, 4, 0);
                orbit_draw_crew_counters();
                orbit_draw_ship_counters();
                orbit_selected = -1;
                orbit_dialog = 0;
                return;
            case 7:
                /* the starbase upgrades: the bought ones are done */
                gui_group_pop();
                widget2_set_flags(orbit_selected, 4, 0);
                orbit_draw_ship_counters();
                for (i = 0; i < 2; i++) {
                    for (j = 0; j < 17; j++) {
                        s = orbit_slot_ship[i][j];
                        if (s != NULL && s->kind == 0
                                && res_object_available(s->type) && s->b2 == 100)
                            s->kind = 1;
                    }
                }
                orbit_selected = -1;
                orbit_dialog = 0;
                ui_post_event(SC3_EV_REFRESH, 0x12);
                return;
            case 8:
                /* a new colony */
                c = colony_find(orbit_planet);
                gui_group_pop();
                widget2_set_flags(orbit_selected, 4, 0);
                orbit_selected = -1;
                if (e->key == 1) {
                    play_sfx(0xF19, 1, NULL);
                    o = (struct orbit_object *)object_get(0x36);
                    if (o != NULL)
                        o->count--;
                    orbit_draw_resource_counters();
                    orbit_draw_crew_counters();
                    orbit_dialog = 0;
                    w = widget2_ptr_checked(0x44);
                    if (w != NULL) {
                        w->x1 = OMIN(OMAX(orbit_marker_x - 0x11, 0), 0x232);
                        w->y1 = OMIN(OMAX(orbit_marker_y - 0x11, 0xF0), 0x1BD);
                        w->x2 = w->x1 + 0x23;
                        w->y2 = w->y1 + 0x23;
                        w->tip = orbit_colony_tip;
                    }
                    if (c != NULL)
                        widget2_set_picture(0x44, race_colony_icon(c->race));
                    widget2_set_flags(0x44, 1, 0);
                    widget1_set_flags(3, 2, 0);
                } else if (c != NULL) {
                    /* cancelled: the crew and the material go back */
                    o = (struct orbit_object *)object_get((signed char)orbit_top_items[1]);
                    if (o != NULL)
                        o->count += c->pop;
                    o = (struct orbit_object *)object_get(0x47);
                    if (o != NULL)
                        o->count += c->material;
                    colony_clear(orbit_planet);
                }
                orbit_redraw_overlay();
                orbit_draw_planet_tooltip();
                return;
            case 9:
                /* a new dig site */
                d = (short)digsite_find_by_planet(orbit_planet);
                ds = digsite_get(d);
                k = orbit_selected - 0x11;
                ob = (signed char)orbit_crew_items[k];
                race = res_of_object(ob);
                gui_group_pop();
                widget2_set_flags(orbit_selected, 4, 0);
                orbit_selected = -1;
                if (e->key == 1) {
                    digsites_started++;
                    if (orbit_drag_callback != NULL)
                        queue_schedule_event(orbit_drag_callback, orbit_drag_arg);
                    play_sfx(0xF19, 1, NULL);
                    o = (struct orbit_object *)object_get(0x36);
                    if (o != NULL)
                        o->count--;
                    orbit_draw_resource_counters();
                    orbit_draw_crew_counters();
                    orbit_dialog = 0;
                    if (ds != NULL) {
                        ds->kind = race;
                        ds->rate = (unsigned char)race_planet_suitability(
                            race, orbit_planet,
                            plasma_map_sample(orbit_marker_point()));
                        digsite_begin(d);
                    }
                    w = widget2_ptr_checked(0x45);
                    if (w != NULL) {
                        w->x1 = OMIN(OMAX(orbit_marker_x - 0x11, 0), 0x232);
                        w->y1 = OMIN(OMAX(orbit_marker_y - 0x11, 0xF0), 0x1BD);
                        w->x2 = w->x1 + 0x23;
                        w->y2 = w->y1 + 0x23;
                        w->tip = orbit_dig_tip;
                    }
                    widget2_set_flags(0x45, 1, 0);
                    if (ds != NULL)
                        widget2_set_picture(0x45, race_digsite_icon(ds->kind));
                } else if (ds != NULL) {
                    o = (struct orbit_object *)object_get((signed char)orbit_top_items[1]);
                    if (o != NULL)
                        o->count += ds->amount;
                    ds->amount = 0;
                }
                orbit_redraw_overlay();
                orbit_drag_clear();
                orbit_draw_planet_tooltip();
                return;
            case 10:
            case 11:
                gui_group_pop();
                widget2_set_flags(orbit_selected, 4, 0);
                orbit_draw_resource_counters();
                orbit_draw_crew_counters();
                orbit_selected = -1;
                orbit_dialog = 0;
                orbit_update_suitability(e->pos);
                widget4_draw_all();
                return;
            default:
                break;
            }
            break;

        case 3:
            /* the panel's buttons */
            orbit_redraw_overlay();
            switch (e->f8) {
            case 0:
                interface_set_mode(1);
                return;
            case 1:
                interface_set_mode(2);
                return;
            case 2:
                break;
            case 3:
                interface_set_mode(4);
                return;
            case 4:
                interface_set_mode(6);
                return;
            default:
                /* a starbase upgrade bought or sold */
                n = e->f8 - gui_group_array_base(ORBIT_DIALOG_GROUP, 1);
                scroll = widget3_test_flags_group(ORBIT_DIALOG_GROUP, 0, 1)
                             ? 0 : slider_get_value_group(ORBIT_DIALOG_GROUP, 0);
                k = -scroll;
                for (i = 0; i < 2; i++) {
                    for (j = 0; j < 17; j++) {
                        s = orbit_slot_ship[i][j];
                        if (s != NULL && s->kind == 0
                                && res_object_available((unsigned char)s->type)) {
                            if (k == n) {
                                if (s->b2 == 100) {
                                    s->b2 = 0;
                                    ru_spend(-res_handler((unsigned char)s->type));
                                    orbit_draw_resource_counters();
                                    if (n >= 0 && n < 10)
                                        orbit_upgrade_costs[n] =
                                            (short)res_handler((unsigned char)s->type);
                                    widget1_set_frame_group(ORBIT_DIALOG_GROUP, n, 0);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4, orbit_status_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 1, orbit_cost_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 2, orbit_avail_tip);
                                    p = (char *)&orbit_upgrade_costs[k];
                                } else {
                                    s->b2 = 100;
                                    ru_spend(res_handler((unsigned char)s->type));
                                    orbit_draw_resource_counters();
                                    widget1_set_frame_group(ORBIT_DIALOG_GROUP, n, 1);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4, orbit_status_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 1, orbit_progress_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 2, orbit_upgraded_tip);
                                    p = (char *)&s->b2;
                                }
                                label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 3, p);
                            }
                            k++;
                        }
                    }
                }
                /* the upgrades not bought: disabled when the RU are not enough */
                k = -scroll;
                for (i = 0; i < 2; i++) {
                    for (j = 0; j < 17; j++) {
                        s = orbit_slot_ship[i][j];
                        if (s != NULL && s->kind == 0
                                && res_object_available((unsigned char)s->type)) {
                            if (s->b2 == 0)
                                widget1_set_flags_group(ORBIT_DIALOG_GROUP, k, 2,
                                                        (char)(res_handler((unsigned char)s->type)
                                                               > ru_get()));
                            k++;
                        }
                    }
                }
                widget5_draw_all();
                return;
            }
            break;

        case 4:
            /* the buttons of the view (widget2) */
            if (orbit_blink_slot != -1) {
                if (e->f8 >= 0x11 && e->f8 < 0x22) {
                    orbit_action_click(e);
                    return;
                }
                widget2_set_flags(e->f8, 4, 0);
                return;
            }
            if (e->f8 >= 0 && e->f8 < 3) {
                orbit_redraw_overlay();
                orbit_transfer_click(e);
                return;
            }
            if (e->f8 >= 3 && e->f8 < 0x11) {
                orbit_redraw_overlay();
                orbit_object_menu(e);
                return;
            }
            if (e->f8 >= 0x11 && e->f8 < 0x22) {
                orbit_action_click(e);
                return;
            }
            if (e->f8 >= 0x22 && e->f8 < 0x44) {
                orbit_redraw_overlay();
                orbit_open_ship_crew(e);
                return;
            }
            if (e->f8 >= 0x44 && e->f8 < 0x46) {
                orbit_open_site_transfer(e);
                return;
            }
            break;

        case 5:
            /* a slider moved */
            switch (orbit_dialog) {
            case 0:
                orbit_view_apply_cargo_scroll();
                return;
            case 1:
                /* material between the colony and the ship */
                o = (struct orbit_object *)object_get(0x47);
                c = colony_find(orbit_planet);
                if (o == NULL || c == NULL)
                    return;
                v = c->material - slider_get_value(e->f8);
                c->material -= v;
                o->count += v;
                widget5_draw_all();
                return;
            case 3:
                /* crew between the colony or the dig site and the ship */
                rel = e->f8 - gui_group_array_base(ORBIT_DIALOG_GROUP, 3);
                k = 0;
                d = (short)digsite_find_by_planet(orbit_planet);
                race = (signed char)-1;
                ds = digsite_get(d);
                ob = (signed char)-1;
                c = colony_find(orbit_planet);
                if (c != NULL && c->side == 0) {
                    if (k == rel) {
                        v = c->pop - slider_get_value(e->f8);
                        race = c->race;
                        ob = object_of_kind(race);
                        o = (struct orbit_object *)object_get(ob);
                        c->pop = (short)(c->pop - v);
                        if (o != NULL)
                            o->count += v;
                    }
                    k++;
                }
                if (ds != NULL && digsite_test_flag(d, 2) && !digsite_test_flag(d, 1) && k == rel) {
                    v = ds->amount - slider_get_value(e->f8);
                    race = ds->kind;
                    ob = object_of_kind(race);
                    o = (struct orbit_object *)object_get(ob);
                    ds->amount = (short)(ds->amount - v);
                    if (o != NULL)
                        o->count += v;
                }
                o = (struct orbit_object *)object_get(ob);
                total = o != NULL ? o->count : 0;
                k = 0;
                if (c != NULL) {
                    if (c->race == race && c->side == 0) {
                        pop = c->pop;
                        slider_set_value_group(ORBIT_DIALOG_GROUP, k, pop);
                        mx = pop + total;
                        if (colony_apply_rate0(orbit_planet) < mx)
                            mx = colony_apply_rate0(orbit_planet);
                        slider_set_max_group(ORBIT_DIALOG_GROUP, k, mx);
                    }
                    k++;
                }
                if (ds != NULL && digsite_test_flag(d, 2) && !digsite_test_flag(d, 1)
                        && race == ds->kind) {
                    crew = ds->amount;
                    slider_set_value_group(ORBIT_DIALOG_GROUP, k, crew);
                    mx = total + crew;
                    if (digsite_rate_max() < mx)
                        mx = digsite_rate_max();
                    slider_set_max_group(ORBIT_DIALOG_GROUP, k, mx);
                }
                widget5_draw_all();
                return;
            case 5:
                /* crew of one race between the colony, the dig site and the
                 * ships; slider 0 scrolls the rows */
                k = orbit_selected - 0x11;
                ob = (signed char)orbit_crew_items[k];
                race = res_of_object(ob);
                o = (struct orbit_object *)object_get(ob);
                total = o != NULL ? o->count : 0;
                base = gui_group_array_base(ORBIT_DIALOG_GROUP, 3);
                cnt = gui_group_array_count(ORBIT_DIALOG_GROUP, 3);
                rel = e->f8 - base;
                c = colony_find(orbit_planet);
                d = (short)digsite_find_by_planet(orbit_planet);
                ds = digsite_get(d);
                if (rel == 0) {
                    /* the rows are filled again after a scroll */
                    n = 1 - slider_get_value_group(ORBIT_DIALOG_GROUP, rel);
                    if (c != NULL && race == c->race && c->side == 0) {
                        if (n >= 1 && n < cnt) {
                            pop = c->pop;
                            mx = colony_apply_rate0(orbit_planet);
                            widget2_set_picture_group(ORBIT_DIALOG_GROUP, n,
                                                      race_colony_icon(c->race));
                            widget2_set_tip_group(ORBIT_DIALOG_GROUP, n, orbit_colony_tip);
                            label_set_text_group(ORBIT_DIALOG_GROUP, n, (char *)&c->pop);
                            slider_set_value_group(ORBIT_DIALOG_GROUP, n, pop);
                            if (mx >= total + pop)
                                mx = total + pop;
                            slider_set_max_group(ORBIT_DIALOG_GROUP, n, mx);
                        }
                        n++;
                    }
                    if (ds != NULL && ds->kind == race && digsite_test_flag(d, 2)
                            && !digsite_test_flag(d, 1)) {
                        if (n >= 1 && n < cnt) {
                            crew = ds->amount;
                            mx = digsite_rate_max();
                            widget2_set_picture_group(ORBIT_DIALOG_GROUP, n,
                                                      race_digsite_icon(ds->kind));
                            widget2_set_tip_group(ORBIT_DIALOG_GROUP, n, orbit_dig_tip);
                            label_set_text_group(ORBIT_DIALOG_GROUP, n, (char *)&ds->amount);
                            slider_set_value_group(ORBIT_DIALOG_GROUP, n, crew);
                            v = total + crew;
                            if (mx < v)
                                v = mx;
                            slider_set_max_group(ORBIT_DIALOG_GROUP, n, v);
                        }
                        n++;
                    }
                    for (i = 0; i < 2; i++) {
                        for (j = 0; j < 17; j++) {
                            so = (signed char)orbit_slot_object[i][j];
                            if (res_of_object(so) == race) {
                                if (n >= 1 && n < cnt) {
                                    s = orbit_slot_ship[i][j];
                                    crew = s != NULL ? s->crew : 0;
                                    fleet = orbit_slot_fleet[i][j];
                                    t = fleet_find_ship_type3();
                                    if (s == t)
                                        mx = res_dispatch(3, t->kind);
                                    else
                                        mx = res_dispatch((unsigned char)race,
                                                          s != NULL ? s->kind : 0);
                                    o = (struct orbit_object *)object_get(so);
                                    widget2_set_picture_group(
                                        ORBIT_DIALOG_GROUP, n,
                                        (unsigned)orbit_object_count(fleet, so));
                                    widget2_set_tip_group(ORBIT_DIALOG_GROUP, n,
                                                          o != NULL ? o->tip : NULL);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n,
                                                         s != NULL ? (char *)&s->crew : NULL);
                                    slider_set_value_group(ORBIT_DIALOG_GROUP, n, crew);
                                    v = crew + total;
                                    if (v > mx)
                                        v = mx;
                                    slider_set_max_group(ORBIT_DIALOG_GROUP, n, v);
                                }
                                n++;
                            }
                        }
                    }
                    /* no widget5_draw_all() here, as in the original */
                    return;
                }
                /* a crew slider: the crew moved, then all the maximums */
                sv = slider_get_value_group(ORBIT_DIALOG_GROUP, 0);
                n = 1 - sv;
                if (c != NULL && race == c->race && c->side == 0) {
                    if (n == rel) {
                        v = c->pop - slider_get_value(e->f8);
                        o = (struct orbit_object *)object_get(ob);
                        c->pop = (short)(c->pop - v);
                        if (o != NULL)
                            o->count += v;
                    }
                    n++;
                }
                if (ds != NULL && race == ds->kind && digsite_test_flag(d, 2)
                        && !digsite_test_flag(d, 1)) {
                    if (n == rel) {
                        v = ds->amount - slider_get_value(e->f8);
                        o = (struct orbit_object *)object_get(ob);
                        ds->amount = (short)(ds->amount - v);
                        if (o != NULL)
                            o->count += v;
                    }
                    n++;
                }
                for (i = 0; i < 2 && n <= rel; i++) {
                    for (j = 0; j < 17 && n <= rel; j++) {
                        so = (signed char)orbit_slot_object[i][j];
                        if (res_of_object(so) == race) {
                            if (n == rel) {
                                s = orbit_slot_ship[i][j];
                                crew = s != NULL ? s->crew : 0;
                                v = crew - slider_get_value(e->f8);
                                o = (struct orbit_object *)object_get(ob);
                                if (s != NULL)
                                    s->crew = (signed char)(s->crew - v);
                                if (o != NULL)
                                    o->count += v;
                            }
                            n++;
                        }
                    }
                }
                o = (struct orbit_object *)object_get(ob);
                total = o != NULL ? o->count : 0;
                n = 1 - sv;
                if (c != NULL && c->race == race && c->side == 0) {
                    if (n >= 1 && n < cnt) {
                        pop = c->pop;
                        slider_set_value_group(ORBIT_DIALOG_GROUP, n, pop);
                        mx = pop + total;
                        if (colony_apply_rate0(orbit_planet) < mx)
                            mx = colony_apply_rate0(orbit_planet);
                        slider_set_max_group(ORBIT_DIALOG_GROUP, n, mx);
                    }
                    n++;
                }
                if (ds != NULL && race == ds->kind && digsite_test_flag(d, 2)
                        && !digsite_test_flag(d, 1)) {
                    if (n >= 1 && n < cnt) {
                        crew = ds->amount;
                        slider_set_value_group(ORBIT_DIALOG_GROUP, n, crew);
                        mx = crew + total;
                        if (digsite_rate_max() < mx)
                            mx = digsite_rate_max();
                        slider_set_max_group(ORBIT_DIALOG_GROUP, n, mx);
                    }
                    n++;
                }
                /* the outer loop compares with base + cnt, the inner one with
                 * cnt: as in the original */
                for (i = 0; i < 2 && n < base + cnt; i++) {
                    for (j = 0; j < 17 && n < cnt; j++) {
                        so = (signed char)orbit_slot_object[i][j];
                        if (res_of_object(so) == race) {
                            if (n >= 1 && n < cnt) {
                                s = orbit_slot_ship[i][j];
                                crew = s != NULL ? s->crew : 0;
                                t = fleet_find_ship_type3();
                                if (s == t)
                                    mx = res_dispatch(3, t->kind);
                                else
                                    mx = res_dispatch((unsigned char)race,
                                                      s != NULL ? s->kind : 0);
                                slider_set_value_group(ORBIT_DIALOG_GROUP, n, crew);
                                v = total + crew;
                                if (mx < v)
                                    v = mx;
                                slider_set_max_group(ORBIT_DIALOG_GROUP, n, v);
                            }
                            n++;
                        }
                    }
                }
                widget5_draw_all();
                return;
            case 6:
                /* crew between a ship and its race */
                k = orbit_selected - 0x22;
                s = orbit_slot_ship[k / 17][k % 17];
                if (s == NULL)
                    return;
                ob = object_of_kind((signed char)s->type);
                v = s->crew - slider_get_value(e->f8);
                o = (struct orbit_object *)object_get(ob);
                s->crew = (signed char)(s->crew - v);
                if (o != NULL)
                    o->count += v;
                widget5_draw_all();
                return;
            case 7:
                /* the starbase upgrades scrolled */
                rel = e->f8 - gui_group_array_base(ORBIT_DIALOG_GROUP, 3);
                cnt = gui_group_array_count(ORBIT_DIALOG_GROUP, 1);
                n = -slider_get_value_group(ORBIT_DIALOG_GROUP, rel);
                for (i = 0; i < 2 && n < cnt; i++) {
                    for (j = 0; j < 17 && n < cnt; j++) {
                        s = orbit_slot_ship[i][j];
                        if (s != NULL && s->kind == 0
                                && res_object_available((unsigned char)s->type)) {
                            if (n >= 0 && n < cnt) {
                                o = (struct orbit_object *)object_get(
                                    object_kind_of_res((signed char)s->type));
                                widget1_set_tip_group(ORBIT_DIALOG_GROUP, n,
                                                      o != NULL ? o->tip : NULL);
                                widget1_set_picture_group(ORBIT_DIALOG_GROUP, n,
                                                          o != NULL ? o->pic : 0);
                                if (s->b2 < 100) {
                                    if (n < 10)
                                        orbit_upgrade_costs[n] =
                                            (short)res_handler((unsigned char)s->type);
                                    object_get(0x47);       /* unused, as in the original */
                                    widget1_set_frame_group(ORBIT_DIALOG_GROUP, n, 0);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4, orbit_status_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 1,
                                                         orbit_cost_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 2,
                                                         orbit_avail_tip);
                                    p = (char *)&orbit_upgrade_costs[n];
                                } else {
                                    widget1_set_frame_group(ORBIT_DIALOG_GROUP, n, 1);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4, orbit_status_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 1,
                                                         orbit_progress_tip);
                                    label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 2,
                                                         orbit_upgraded_tip);
                                    p = (char *)&s->b2;
                                }
                                label_set_text_group(ORBIT_DIALOG_GROUP, n * 4 + 3, p);
                            }
                            n++;
                        }
                    }
                }
                widget1_draw_all();
                widget5_draw_all();
                return;
            case 8:
                /* a new colony: crew or material */
                n = e->f8;
                c = colony_find(orbit_planet);
                if (c == NULL)
                    return;
                if (n == gui_group_array_base(ORBIT_DIALOG_GROUP, 3)) {
                    k = orbit_selected - 0x11;
                    o = (struct orbit_object *)object_get((signed char)orbit_crew_items[k]);
                    v = c->pop - slider_get_value(n);
                    c->pop = (short)(c->pop - v);
                    if (o != NULL)
                        o->count += v;
                } else {
                    o = (struct orbit_object *)object_get(0x47);
                    v = c->material - slider_get_value(n);
                    c->material -= v;
                    if (o != NULL)
                        o->count += v;
                }
                widget5_draw_all();
                return;
            case 9:
                /* a new dig site: crew */
                n = e->f8;
                k = orbit_selected - 0x11;
                ob = (signed char)orbit_crew_items[k];
                o = (struct orbit_object *)object_get(ob);
                ds = digsite_get((short)digsite_find_by_planet(orbit_planet));
                if (ds == NULL)
                    return;
                v = ds->amount - slider_get_value(n);
                ds->amount = (short)(ds->amount - v);
                if (o != NULL)
                    o->count += v;
                widget5_draw_all();
                return;
            case 10:
                /* an existing colony: crew or material */
                n = e->f8;
                base = gui_group_array_base(ORBIT_DIALOG_GROUP, 3);
                c = colony_find(orbit_planet);
                if (c == NULL)
                    return;
                if (n == base) {
                    o = (struct orbit_object *)object_get(object_of_kind(c->race));
                    v = c->pop - slider_get_value(n);
                    c->pop = (short)(c->pop - v);
                    if (o != NULL)
                        o->count += v;
                } else if (n == base + 1) {
                    o = (struct orbit_object *)object_get(0x47);
                    v = c->material - slider_get_value(n);
                    c->material -= v;
                    if (o != NULL)
                        o->count += v;
                }
                widget5_draw_all();
                return;
            case 11:
                /* an existing dig site: crew */
                n = e->f8;
                ds = digsite_get((short)digsite_find_by_planet(orbit_planet));
                if (ds == NULL)
                    return;
                o = (struct orbit_object *)object_get(object_of_kind(ds->kind));
                v = ds->amount - slider_get_value(n);
                ds->amount = (short)(ds->amount - v);
                if (o != NULL)
                    o->count += v;
                widget5_draw_all();
                return;
            default:
                break;
            }
            break;
        default:
            break;
        }
        return;

    case SC3_EV_ENTER_VIEW:
        orbit_view_open();
        return;
    case SC3_EV_LEAVE_VIEW:
        orbit_view_close();
        return;
    default:
        return;
    }
}

/* --- ../src/orbicon.c: the two hooks the story installs -------------------
 * `sub_01e660`/`sub_01e670` are the setters of 0x0B0D80 and 0x0B0D84 (the
 * "may this object be marked" pair the orbit view asks before it marks a
 * planet), and `sub_01e680` is an empty function the interface calls once a
 * frame (a hook slot this build leaves unfilled). */
void sub_01e660(int v)
{
    orbit_hook_a = (char (*)(void))(intptr_t)v;
}

void sub_01e670(int v)
{
    orbit_hook_b = (char (*)(void))(intptr_t)v;
}

void sub_01e680(void)
{
}
