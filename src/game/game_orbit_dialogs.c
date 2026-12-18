/* The orbit view's dialogs - see game_orbit.h.
 *
 * Ported from ../src: orbdlg2.c (the three transfer buttons, 0x1CA50),
 * orbtrans.c (closing a transfer), orbdlg3.c (a click on a crew slot, 0x1CE60),
 * orbdig.c (a new dig site, 0x1D1B0) and orbupg.c (the starbase upgrades,
 * 0x1C740), plus the drafts `wip/orbtrwip.c` (`orbit_open_ru_transfer` 0x1C2A0,
 * `orbit_open_crew_transfer` 0x1C3F0), `wip/orbopwip.c`
 * (`orbit_open_create_colony` 0x1CF40, `orbit_open_crew_transfer_race` 0x1D310,
 * `orbit_open_site_transfer` 0x1DA50, `orbit_object_menu` 0x1CA90) and
 * `wip/orbdlgwp.c` (`orbit_open_ship_crew` 0x1D8C0).
 *
 * Each of them writes real values into a template record of SC3.EXE - the tips,
 * the pictures, the flags, the sliders' min/value/max - and then pushes the
 * group.  The records therefore have to be the image's own memory, so the port
 * binds them writable (`sc3_data_at`, not the const `_n` form) and mutates them
 * exactly where the original does; the tables of the nine dialogs sit one after
 * the other from 0x0B1994 to 0x0B2F08, and the records' offsets are the image's
 * own (group 0x4C, kind 1 and 2 0x1E, kind 3 0x26, kind 5 0x22, with the
 * two-byte holes where a table starts on an even address).
 *
 * The one thing that needs preparing is the group's `title`: it is a *virtual
 * address* of the image (0x0A5FCC "Resource Units Transfer" and friends), which
 * the original can dereference because its image is mapped at those addresses.
 * The port writes the host pointer into the record once, at bind time - see the
 * same trap for the game-speed slider in game_iface.c.
 *
 * Three places read through a pointer the original does not test for NULL
 * (`orbit_open_crew_transfer`/`_race`/`_site_transfer` read `colony->rate[0]`,
 * and the openers read `orbit_slot_ship[][]`): a colony or a slot that is not
 * there is an access violation in the original and a closed dialog here, the way
 * `fleet_get` is guarded elsewhere in the port.
 *
 * What is NOT here: the four "verbs" of an artifact.  `orbit_object_menu` reads
 * them out of the object record (+0x12, four code addresses of the 75-function
 * artifact module at 0x29C60-0x2B4C0) and calls them with 0 for the label and 1
 * to run them.  Until that module is ported the port answers "no verb", so the
 * menu finds nothing to show and closes at once - the geometry, the modal loop
 * and the capture/restore around it are the original's, and
 * `hook_artifact_verbs` counts the asks.
 */
#include "game_orbit.h"

#include "game_artverbs.h"
#include "game_colony.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_objects.h"
#include "game_sprite.h"
#include "game_tctx.h"
#include "game_video.h"
#include "game_widget.h"
#include "game_world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the template records of the image ------------------------------------ */
#define DLG_RU_GROUP_VA     0x000B1994u
#define DLG_RU_W2_VA        0x000B19E0u
#define DLG_RU_W3_VA        0x000B1A3Cu
#define DLG_RU_W5_VA        0x000B1A64u
#define DLG_CREW_GROUP_VA   0x000B1AA8u
#define DLG_CREW_W2_VA      0x000B1AF4u
#define DLG_CREW_W3_VA      0x000B1B6Cu
#define DLG_CREW_W5_VA      0x000B1BB8u
#define DLG_UPG_GROUP_VA    0x000B1C40u
#define DLG_UPG_W1_VA       0x000B1C8Cu      /* the upgrade rows are widget1!   */
#define DLG_UPG_W2_VA       0x000B1DB8u
#define DLG_UPG_W3_VA       0x000B1DD8u
#define DLG_UPG_W5_VA       0x000B1E00u
#define DLG_COL_GROUP_VA    0x000B2350u
#define DLG_COL_W2_VA       0x000B239Cu
#define DLG_COL_W3_VA       0x000B2450u
#define DLG_COL_W5_VA       0x000B249Cu
#define DLG_DIG_GROUP_VA    0x000B2568u
#define DLG_DIG_W2_VA       0x000B25B4u
#define DLG_DIG_W3_VA       0x000B2610u
#define DLG_DIG_W5_VA       0x000B2638u
#define DLG_RACE_GROUP_VA   0x000B26A0u
#define DLG_RACE_W2_VA      0x000B26ECu
#define DLG_RACE_W3_VA      0x000B27FCu
#define DLG_RACE_W5_VA      0x000B2954u
#define DLG_SHIP_GROUP_VA   0x000B2A88u
#define DLG_SHIP_W2_VA      0x000B2AD4u
#define DLG_SHIP_W3_VA      0x000B2B10u
#define DLG_SHIP_W5_VA      0x000B2B38u
#define DLG_SITEC_GROUP_VA  0x000B2B7Cu
#define DLG_SITEC_W2_VA     0x000B2BC8u
#define DLG_SITEC_W3_VA     0x000B2C7Cu
#define DLG_SITEC_W5_VA     0x000B2CC8u
#define DLG_SITED_GROUP_VA  0x000B2D94u
#define DLG_SITED_W2_VA     0x000B2DE0u
#define DLG_SITED_W3_VA     0x000B2E58u
#define DLG_SITED_W5_VA     0x000B2E80u

/* The strings the dialogs write into their records. */
#define DLG_EMPTY_VA          0x000A5FA0u     /* ""                             */
#define DLG_STATUS_VA         0x000A60A8u     /* "Status:"                      */
#define DLG_COST_VA           0x000A60B0u     /* "Cost (RUs):"                  */
#define DLG_AVAIL_VA          0x000A60BCu     /* "Available"                    */
#define DLG_TITLE_COLDIG_VA   0x000A60E4u     /* "Colony and Dig Crew Transfer" */
#define DLG_TITLE_COL_VA      0x000A6104u     /* "Colony Crew Transfer"         */
#define DLG_TITLE_DIG_VA      0x000A611Cu     /* "Dig Crew Transfer"            */
#define DLG_DIGSITE_VA        0x000A6130u     /* "Dig Site"                     */

/* widget1/2/3/5 counts, per the declarations of ../src. */
#define DLG_RU_W2_N     3
#define DLG_RU_W3_N     1
#define DLG_RU_W5_N     2
#define DLG_CREW_W2_N   4
#define DLG_CREW_W3_N   2
#define DLG_CREW_W5_N   4
#define DLG_UPG_W1_N    10
#define DLG_UPG_W2_N    1
#define DLG_UPG_W3_N    1
#define DLG_UPG_W5_N    0x28
#define DLG_COL_W2_N    6
#define DLG_COL_W3_N    2
#define DLG_COL_W5_N    6
#define DLG_DIG_W2_N    3
#define DLG_DIG_W3_N    1
#define DLG_DIG_W5_N    3
#define DLG_RACE_W2_N   9
#define DLG_RACE_W3_N   9
#define DLG_RACE_W5_N   9
#define DLG_SHIP_W2_N   2
#define DLG_SHIP_W3_N   1
#define DLG_SHIP_W5_N   2
#define DLG_SITEC_W2_N  6
#define DLG_SITEC_W3_N  2
#define DLG_SITEC_W5_N  6
#define DLG_SITED_W2_N  4
#define DLG_SITED_W3_N  1
#define DLG_SITED_W5_N  4

/* the nine writable group descriptors and the 27 widget tables */
static struct gui_group *g_ru, *g_crew, *g_upg, *g_col, *g_dig, *g_race, *g_ship, *g_sitec,
    *g_sited;
static struct widget1 *upg_w1;          /* the upgrade rows are buttons */
static struct widget2 *ru_w2, *crew_w2, *upg_w2, *col_w2, *dig_w2, *race_w2, *ship_w2,
    *sitec_w2, *sited_w2;
static struct widget3 *ru_w3, *crew_w3, *upg_w3, *col_w3, *dig_w3, *race_w3, *ship_w3,
    *sitec_w3, *sited_w3;
static struct widget5 *ru_w5, *crew_w5, *upg_w5, *col_w5, *dig_w5, *race_w5, *ship_w5,
    *sitec_w5, *sited_w5;
static char *dlg_empty, *dlg_status, *dlg_cost, *dlg_avail;
static char *dlg_title_coldig, *dlg_title_col, *dlg_title_dig, *dlg_digsite;
static int dialogs_ready;

/* 0x0B4A..: the object whose verb menu is open, -1 when none is.  The artifact
 * verbs of ../src/artverb*.c read it too, so it belongs to this module. */
signed char menu_object = (signed char)-1;

/* The descriptors hold virtual addresses; put the host pointer in place once. */
static void dlg_relocate_title(struct gui_group *g)
{
    if (g != NULL && g->title != NULL)
        g->title = (char *)world_at((uint32_t)(uintptr_t)g->title);
}

int orbit_dialogs_init_world(const sc3_data *data)
{
    dialogs_ready = 0;
    menu_object = (signed char)-1;
    if (data == NULL)
        return -1;
    g_ru = (struct gui_group *)sc3_data_at_n(data, DLG_RU_GROUP_VA, sizeof(struct gui_group));
    ru_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_RU_W2_VA, DLG_RU_W2_N * 0x1E);
    ru_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_RU_W3_VA, DLG_RU_W3_N * sizeof(struct widget3));
    ru_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_RU_W5_VA, DLG_RU_W5_N * sizeof(struct widget5));
    g_crew = (struct gui_group *)sc3_data_at_n(data, DLG_CREW_GROUP_VA, sizeof(struct gui_group));
    crew_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_CREW_W2_VA, DLG_CREW_W2_N * 0x1E);
    crew_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_CREW_W3_VA,
                                              DLG_CREW_W3_N * sizeof(struct widget3));
    crew_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_CREW_W5_VA,
                                              DLG_CREW_W5_N * sizeof(struct widget5));
    g_upg = (struct gui_group *)sc3_data_at_n(data, DLG_UPG_GROUP_VA, sizeof(struct gui_group));
    upg_w1 = (struct widget1 *)sc3_data_at_n(data, DLG_UPG_W1_VA, DLG_UPG_W1_N * 0x1E);
    upg_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_UPG_W2_VA, DLG_UPG_W2_N * 0x1E);
    upg_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_UPG_W3_VA,
                                             DLG_UPG_W3_N * sizeof(struct widget3));
    upg_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_UPG_W5_VA,
                                             DLG_UPG_W5_N * sizeof(struct widget5));
    g_col = (struct gui_group *)sc3_data_at_n(data, DLG_COL_GROUP_VA, sizeof(struct gui_group));
    col_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_COL_W2_VA, DLG_COL_W2_N * 0x1E);
    col_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_COL_W3_VA,
                                             DLG_COL_W3_N * sizeof(struct widget3));
    col_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_COL_W5_VA,
                                             DLG_COL_W5_N * sizeof(struct widget5));
    g_dig = (struct gui_group *)sc3_data_at_n(data, DLG_DIG_GROUP_VA, sizeof(struct gui_group));
    dig_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_DIG_W2_VA, DLG_DIG_W2_N * 0x1E);
    dig_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_DIG_W3_VA,
                                             DLG_DIG_W3_N * sizeof(struct widget3));
    dig_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_DIG_W5_VA,
                                             DLG_DIG_W5_N * sizeof(struct widget5));
    g_race = (struct gui_group *)sc3_data_at_n(data, DLG_RACE_GROUP_VA, sizeof(struct gui_group));
    race_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_RACE_W2_VA, DLG_RACE_W2_N * 0x1E);
    race_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_RACE_W3_VA,
                                              DLG_RACE_W3_N * sizeof(struct widget3));
    race_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_RACE_W5_VA,
                                              DLG_RACE_W5_N * sizeof(struct widget5));
    g_ship = (struct gui_group *)sc3_data_at_n(data, DLG_SHIP_GROUP_VA, sizeof(struct gui_group));
    ship_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_SHIP_W2_VA, DLG_SHIP_W2_N * 0x1E);
    ship_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_SHIP_W3_VA,
                                              DLG_SHIP_W3_N * sizeof(struct widget3));
    ship_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_SHIP_W5_VA,
                                              DLG_SHIP_W5_N * sizeof(struct widget5));
    g_sitec = (struct gui_group *)sc3_data_at_n(data, DLG_SITEC_GROUP_VA, sizeof(struct gui_group));
    sitec_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_SITEC_W2_VA, DLG_SITEC_W2_N * 0x1E);
    sitec_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_SITEC_W3_VA,
                                               DLG_SITEC_W3_N * sizeof(struct widget3));
    sitec_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_SITEC_W5_VA,
                                               DLG_SITEC_W5_N * sizeof(struct widget5));
    g_sited = (struct gui_group *)sc3_data_at_n(data, DLG_SITED_GROUP_VA, sizeof(struct gui_group));
    sited_w2 = (struct widget2 *)sc3_data_at_n(data, DLG_SITED_W2_VA, DLG_SITED_W2_N * 0x1E);
    sited_w3 = (struct widget3 *)sc3_data_at_n(data, DLG_SITED_W3_VA,
                                               DLG_SITED_W3_N * sizeof(struct widget3));
    sited_w5 = (struct widget5 *)sc3_data_at_n(data, DLG_SITED_W5_VA,
                                               DLG_SITED_W5_N * sizeof(struct widget5));

    dlg_empty = (char *)sc3_data_at(data, DLG_EMPTY_VA);
    dlg_status = (char *)sc3_data_at(data, DLG_STATUS_VA);
    dlg_cost = (char *)sc3_data_at(data, DLG_COST_VA);
    dlg_avail = (char *)sc3_data_at(data, DLG_AVAIL_VA);
    dlg_title_coldig = (char *)sc3_data_at(data, DLG_TITLE_COLDIG_VA);
    dlg_title_col = (char *)sc3_data_at(data, DLG_TITLE_COL_VA);
    dlg_title_dig = (char *)sc3_data_at(data, DLG_TITLE_DIG_VA);
    dlg_digsite = (char *)sc3_data_at(data, DLG_DIGSITE_VA);

    if (g_ru == NULL || ru_w2 == NULL || ru_w3 == NULL || ru_w5 == NULL
            || g_crew == NULL || crew_w2 == NULL || crew_w3 == NULL || crew_w5 == NULL
            || g_upg == NULL || upg_w1 == NULL || upg_w2 == NULL || upg_w3 == NULL
            || upg_w5 == NULL
            || g_col == NULL || col_w2 == NULL || col_w3 == NULL || col_w5 == NULL
            || g_dig == NULL || dig_w2 == NULL || dig_w3 == NULL || dig_w5 == NULL
            || g_race == NULL || race_w2 == NULL || race_w3 == NULL || race_w5 == NULL
            || g_ship == NULL || ship_w2 == NULL || ship_w3 == NULL || ship_w5 == NULL
            || g_sitec == NULL || sitec_w2 == NULL || sitec_w3 == NULL || sitec_w5 == NULL
            || g_sited == NULL || sited_w2 == NULL || sited_w3 == NULL || sited_w5 == NULL
            || dlg_empty == NULL || dlg_status == NULL || dlg_cost == NULL || dlg_avail == NULL
            || dlg_title_coldig == NULL || dlg_title_col == NULL || dlg_title_dig == NULL
            || dlg_digsite == NULL)
        return -1;
    dlg_relocate_title(g_ru);
    dlg_relocate_title(g_crew);
    dlg_relocate_title(g_upg);
    dlg_relocate_title(g_col);
    dlg_relocate_title(g_dig);
    dlg_relocate_title(g_race);
    dlg_relocate_title(g_ship);
    dlg_relocate_title(g_sitec);
    dlg_relocate_title(g_sited);
    dialogs_ready = 1;
    return 0;
}

int orbit_dialogs_ready(void)
{
    return dialogs_ready;
}

/* The group record of dialog `id`, for the tests. */
const struct gui_group *orbit_dialog_group(int id)
{
    switch (id) {
    case 1: return g_ru;
    case 3: return g_crew;
    case 5: return g_race;
    case 6: return g_ship;
    case 7: return g_upg;
    case 8: return g_col;
    case 9: return g_dig;
    case 10: return g_sitec;
    case 11: return g_sited;
    }
    return NULL;
}

/* --- the helpers the dialogs share -------------------------------------- */
static int dlg_min(int a, int b)
{
    return a < b ? a : b;
}

static int dlg_max(int a, int b)
{
    return a > b ? a : b;
}

/* the tip of an object record (+0x0E) and the counter it keeps (+0x0A) */
static char *obj_tip(const struct object *o)
{
    return o != NULL ? ((const struct orbit_object *)o)->tip : NULL;
}

static int *obj_count_ptr(struct object *o)
{
    return o != NULL ? &((struct orbit_object *)o)->count : NULL;
}

/* the group push and the rows, in the order every one of them does it */
static void dlg_show(struct gui_group *g, struct sc3_point p, int w2n, struct widget2 *w2,
                     int w3n, struct widget3 *w3, int w5n, struct widget5 *w5)
{
    gui_group_push_record(g, p);
    if (w2n > 0)
        widget2_add_n(w2, w2n);
    if (w3n > 0)
        widget3_add_n(w3, w3n);
    if (w5n > 0)
        widget5_add_n(w5, w5n);
    gui_draw_all();
}

/* --- ../src/wip/orbtrwip.c: orbit_open_ru_transfer (0x1C2A0) -------------
 * The colony's material and the ship's resource units on one slider.  The colony
 * must be the player's; otherwise the clicked widget only loses its highlight. */
void orbit_open_ru_transfer(struct sc3_point p)
{
    struct colony *c;
    struct object *o;
    int max, count;

    c = colony_find(*orbit_planet_ptr());
    o = object_get(0x1E);
    if (c == NULL || c->side != 0 || o == NULL) {
        widget2_set_flags(0, 4, 0);
        return;
    }
    ru_w2[0].tip = obj_tip(o);
    ru_w2[0].pic = o->value;
    o = object_get(0x47);
    if (o == NULL) {
        widget2_set_flags(0, 4, 0);
        return;
    }
    count = *obj_count_ptr(o);
    ru_w2[1].tip = obj_tip(o);
    ru_w2[1].pic = o->value;
    ru_w5[0].text = (char *)obj_count_ptr(o);
    ru_w2[2].tip = orbit_colony_tip;
    max = c->material;
    ru_w2[2].pic = race_colony_icon(c->race);
    ru_w5[1].text = (char *)&c->material;
    ru_w3[0].value = max;
    ru_w3[0].min = 0;
    max += count;
    ru_w3[0].max = dlg_min(colony_apply_rate7(*orbit_planet_ptr()), max);
    dlg_show(g_ru, p, DLG_RU_W2_N, ru_w2, DLG_RU_W3_N, ru_w3, DLG_RU_W5_N, ru_w5);
    orbit_dialog = 1;
}

/* --- ../src/wip/orbtrwip.c: orbit_open_crew_transfer (0x1C3F0) ----------
 * The colony's crew and the dig site's on two sliders - one row per site that
 * has crew to give.  The original reads `colony->rate[0]` before it tests the
 * colony for NULL; the port tests first (see the file's header). */
void orbit_open_crew_transfer(struct sc3_point p)
{
    const int w = 2;
    struct colony *c;
    short d;
    struct digsite *ds;
    int col, dig, n, max, count;
    struct object *o;
    signed char k;

    c = colony_find(*orbit_planet_ptr());
    d = (short)digsite_find_by_planet(*orbit_planet_ptr());
    ds = digsite_get(d);
    col = (c != NULL && c->side == 0);
    dig = (ds != NULL && digsite_test_flag(d, 2) && !digsite_test_flag(d, 1));
    if (c == NULL || c->rate[0] == 0) {
        c = NULL;
        col = 0;
    }
    if (!col && !dig) {
        widget2_set_flags(w, 4, 0);
        return;
    }
    g_crew->y2 = (col + dig - 1) * 0x2A + 0x78;
    n = 0;
    if (col) {
        k = c->race;
        o = object_get(object_of_kind(k));
        if (o == NULL) {
            widget2_set_flags(w, 4, 0);
            return;
        }
        crew_w2[n].tip = obj_tip(o);
        crew_w2[n].pic = o->value;
        crew_w2[n].flags &= (unsigned short)0xFFFEu;
        crew_w5[n].text = (char *)obj_count_ptr(o);
        crew_w5[n].flags &= (unsigned short)0xFFFEu;
        max = *obj_count_ptr(o);
        crew_w2[n + 2].tip = orbit_colony_tip;
        crew_w2[n + 2].pic = race_colony_icon(c->race);
        crew_w2[n + 2].flags &= (unsigned short)0xFFFEu;
        crew_w5[n + 2].text = (char *)&c->pop;
        crew_w5[n + 2].flags &= (unsigned short)0xFFFEu;
        crew_w3[n].value = c->pop;
        max += c->pop;
        crew_w3[n].min = 0;
        if (colony_apply_rate0(*orbit_planet_ptr()) < max)
            max = colony_apply_rate0(*orbit_planet_ptr());
        crew_w3[n].max = max;
        crew_w3[n++].flags &= (unsigned short)0xFFFEu;
    }
    if (dig) {
        k = ds->kind;
        o = object_get(object_of_kind(k));
        if (o == NULL) {
            widget2_set_flags(w, 4, 0);
            return;
        }
        crew_w2[n].tip = obj_tip(o);
        crew_w2[n].pic = o->value;
        crew_w2[n].flags &= (unsigned short)0xFFFEu;
        crew_w5[n].text = (char *)obj_count_ptr(o);
        crew_w5[n].flags &= (unsigned short)0xFFFEu;
        count = *obj_count_ptr(o);
        crew_w2[n + 2].tip = orbit_dig_tip;
        crew_w2[n + 2].pic = race_digsite_icon(ds->kind);
        crew_w2[n + 2].flags &= (unsigned short)0xFFFEu;
        crew_w5[n + 2].text = (char *)&ds->amount;
        crew_w5[n + 2].flags &= (unsigned short)0xFFFEu;
        crew_w3[n].min = 0;
        crew_w3[n].value = ds->amount;
        max = ds->amount + count;
        if (digsite_rate_max() < max)
            max = digsite_rate_max();
        crew_w3[n].max = max;
        crew_w3[n++].flags &= (unsigned short)0xFFFEu;
    }
    if (col && dig)
        g_crew->title = dlg_title_coldig;
    else if (col)
        g_crew->title = dlg_title_col;
    else
        g_crew->title = dlg_title_dig;
    for (; n < 2; n++) {
        crew_w2[n].flags |= 1;
        crew_w5[n].flags |= 1;
        crew_w3[n].flags |= 1;
        crew_w5[n + 2].flags |= 1;
        crew_w2[n + 2].flags |= 1;
    }
    dlg_show(g_crew, p, DLG_CREW_W2_N, crew_w2, DLG_CREW_W3_N, crew_w3, DLG_CREW_W5_N, crew_w5);
    orbit_dialog = 3;
    orbit_selected = (short)w;
}

/* --- ../src/orbtrans.c: closing a transfer dialog ----------------------- */
void orbit_close_transfer(void)
{
    widget2_set_flags(1, 4, 0);
}

/* --- ../src/orbdlg2.c: the three transfer buttons ----------------------- */
void orbit_transfer_click(struct ui_event *e)
{
    if (e == NULL)
        return;
    switch (e->f8) {
    case 0:
        orbit_open_ru_transfer(e->pos);
        break;
    case 1:
        orbit_close_transfer();
        break;
    case 2:
        orbit_open_crew_transfer(e->pos);
        break;
    default:
        break;
    }
}

/* --- ../src/orbdlg3.c: a click on a crew slot (0x1CE60) -----------------
 * With a marker on the surface the click founds a colony, or - next to a dig
 * site that has not begun (flag 2) and is not collected (flag 1) - opens the dig
 * dialog for that site; without a marker it is the crew transfer of that race. */
void orbit_action_click(struct ui_event *e)
{
    short d;
    struct digsite *ds;
    int colony;

    if (e == NULL)
        return;
    if (orbit_marker_x != 0 || orbit_marker_y != 0) {
        d = (short)digsite_find_by_planet(*orbit_planet_ptr());
        ds = digsite_get(d);
        colony = 1;
        if (ds != NULL
                && abs((int)((struct orbit_dig *)ds)->x - (int)orbit_marker_x) < 0x20
                && abs((int)((struct orbit_dig *)ds)->y - (int)orbit_marker_y) < 0x20
                && !digsite_test_flag(d, 2) && !digsite_test_flag(d, 1))
            colony = 0;
        play_sfx(0xF18, 1, NULL);
        if (colony)
            orbit_open_create_colony(e);
        else
            orbit_open_create_dig(e);
    } else {
        orbit_open_crew_transfer_race(e);
    }
}

/* --- ../src/wip/orbopwip.c: orbit_open_create_colony (0x1CF40) ----------
 * The colony is founded at once - that is what makes its crew and material rows
 * real - and one crew walks over, so the dialog opens with the new colony's
 * first unit already on it. */
void orbit_open_create_colony(struct ui_event *e)
{
    signed char k, ob;
    struct object *o;
    struct colony *c;
    int ru, max, mat, slot, count, value;

    if (e == NULL)
        return;
    slot = e->f8 - 0x11;
    k = (signed char)orbit_crew_items[slot];
    k = res_of_object(k);
    o = object_get(0x1E);
    if (o == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    col_w2[0].tip = obj_tip(o);
    col_w2[0].pic = o->value;
    ob = object_of_kind(k);
    o = object_get(ob);
    if (o == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    count = *obj_count_ptr(o);
    if (count == 0) {
        widget2_set_flags(e->f8, 4, 0);
        gui_draw_all();
        orbit_selected = (short)e->f8;
        return;
    }
    col_w2[1].tip = obj_tip(o);
    col_w2[1].pic = o->value;
    col_w5[1].text = (char *)obj_count_ptr(o);
    col_w2[4].tip = obj_tip(o);
    col_w2[4].pic = o->value;
    o = object_get(0x47);
    if (o == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    ru = *obj_count_ptr(o);
    col_w2[2].tip = obj_tip(o);
    col_w2[2].pic = o->value;
    col_w5[2].text = (char *)obj_count_ptr(o);
    col_w2[5].tip = obj_tip(o);
    col_w2[5].pic = o->value;
    c = colony_create(*orbit_planet_ptr(), k, 0);
    if (c == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        gui_draw_all();
        orbit_selected = (short)e->f8;
        return;
    }
    orbit_clear_crew_highlight();
    c->side = 0;
    c->a = (short)dlg_min(dlg_max(orbit_marker_x, 0x11), 0x244);
    c->b = (short)dlg_min(dlg_max(orbit_marker_y, 0x101), 0x1CF);
    col_w2[3].tip = orbit_colony_tip;
    col_w2[3].pic = race_colony_icon(c->race);
    col_w5[4].text = (char *)&c->pop;
    col_w5[5].text = (char *)&c->material;
    o = object_get(ob);
    if (o != NULL)
        --*(obj_count_ptr(o));
    value = ++c->pop;
    count = o != NULL ? *obj_count_ptr(o) : 0;
    mat = c->material;
    col_w3[0].value = value;
    max = value + count;
    col_w3[0].min = 1;
    col_w3[0].max = dlg_min(colony_apply_rate0(*orbit_planet_ptr()), max);
    col_w3[1].value = mat;
    max = mat + ru;
    col_w3[1].max = dlg_min(colony_apply_rate7(*orbit_planet_ptr()), max);
    dlg_show(g_col, e->pos, DLG_COL_W2_N, col_w2, DLG_COL_W3_N, col_w3, DLG_COL_W5_N, col_w5);
    orbit_dialog = 8;
    orbit_selected = (short)e->f8;
}

/* --- ../src/orbdig.c: orbit_open_create_dig (0x1D1B0) ------------------- */
void orbit_open_create_dig(struct ui_event *e)
{
    signed char id, k, ob;
    struct digsite *ds;
    struct object *o;
    int value, count, i;

    if (e == NULL)
        return;
    i = e->f8 - 0x11;
    id = (signed char)orbit_crew_items[i];
    k = res_of_object(id);
    ds = digsite_get((short)digsite_find_by_planet(*orbit_planet_ptr()));
    o = object_get(0x1E);
    if (ds == NULL || o == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    dig_w2[0].tip = obj_tip(o);
    dig_w2[0].pic = o->value;
    ob = object_of_kind(k);
    o = object_get(ob);
    if (o == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    count = *obj_count_ptr(o);
    if (count == 0) {
        widget2_set_flags(e->f8, 4, 0);
    } else {
        orbit_clear_crew_highlight();
        dig_w2[1].tip = obj_tip(o);
        dig_w2[1].pic = o->value;
        dig_w5[0].text = (char *)obj_count_ptr(o);
        dig_w2[2].tip = orbit_dig_tip;
        dig_w2[2].pic = race_digsite_icon(k);
        dig_w5[2].text = (char *)&ds->amount;
        o = object_get(ob);
        if (o != NULL)
            --*(obj_count_ptr(o));
        value = ++ds->amount;
        count = o != NULL ? *obj_count_ptr(o) : 0;
        dig_w3[0].min = 1;
        dig_w3[0].value = value;
        value += count;
        if (digsite_rate_max() < value)
            value = digsite_rate_max();
        dig_w3[0].max = value;
        dlg_show(g_dig, e->pos, DLG_DIG_W2_N, dig_w2, DLG_DIG_W3_N, dig_w3, DLG_DIG_W5_N, dig_w5);
        orbit_dialog = 9;
    }
    gui_draw_all();
    orbit_selected = (short)e->f8;
}

/* --- ../src/orbupg.c: orbit_open_starbase_upgrades (0x1C740) ------------
 * Every ship in the slots that the starbase can still upgrade gets a row: its
 * icon, the labels ("Status:", "Cost (RUs):", "Available", or "Progress (%):"
 * with "Upgraded" once bought) and the cost - disabled when the RUs do not cover
 * it.  Past ten rows a scroll bar appears and the group grows by 0x28 a row. */
void orbit_open_starbase_upgrades(struct ui_event *e)
{
    struct object *o;
    unsigned n;
    int i, r, k;
    struct ship *s;

    if (e == NULL)
        return;
    o = object_get(0x4A);
    if (o == NULL) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    upg_w2[0].tip = obj_tip(o);
    n = 0;
    upg_w2[0].pic = o->value;
    for (r = 0; r < 2; r++) {
        for (k = 0; k < 17; k++) {
            s = orbit_slot_ship[r][k];
            if (s == NULL || s->kind != 0 || !res_object_available(s->type))
                continue;
            if (n < 10) {
                o = object_get(object_kind_of_res(s->type));
                if (o != NULL) {
                    orbit_upgrade_costs[n] = (short)res_handler(s->type);
                    upg_w1[n].tip = obj_tip(o);
                    upg_w1[n].pic = o->value;
                    upg_w1[n].flags &= (unsigned short)0xFFFEu;
                    if (orbit_upgrade_costs[n] < ru_get())
                        upg_w1[n].flags &= (unsigned short)0xFFFDu;
                    else
                        upg_w1[n].flags |= 2;
                    upg_w5[n * 4].text = dlg_status;
                    upg_w5[n * 4].flags &= (unsigned short)0xFFFEu;
                    upg_w5[n * 4 + 1].text = dlg_cost;
                    upg_w5[n * 4 + 1].flags &= (unsigned short)0xFFFEu;
                    upg_w5[n * 4 + 2].text = dlg_avail;
                    upg_w5[n * 4 + 2].flags &= (unsigned short)0xFFFEu;
                    upg_w5[n * 4 + 3].text = (char *)&orbit_upgrade_costs[n];
                    upg_w5[n * 4 + 3].flags &= (unsigned short)0xFFFEu;
                }
            }
            n++;
        }
    }
    if (n == 0) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    g_upg->y2 = (short)((n - 1) * 0x28 + 0x82);
    if (n <= 10) {
        upg_w3[0].flags |= 1;
        for (i = (int)n; i < 10; i++) {
            upg_w1[i].flags |= 1;
            upg_w5[i * 4].flags |= 1;
            upg_w5[i * 4 + 1].flags |= 1;
            upg_w5[i * 4 + 2].flags |= 1;
            upg_w5[i * 4 + 3].flags |= 1;
        }
    } else {
        upg_w3[0].flags &= (unsigned short)0xFFFEu;
        upg_w3[0].step = 10;
        upg_w3[0].max = (int)n;
        upg_w3[0].min = 0;
        upg_w3[0].value = 0;
    }
    e->pos.x = (short)(e->pos.x + 0x69);
    gui_group_push_record(g_upg, e->pos);
    widget1_add_n(upg_w1, DLG_UPG_W1_N);
    widget2_add_n(upg_w2, DLG_UPG_W2_N);
    widget3_add_n(upg_w3, DLG_UPG_W3_N);
    widget5_add_n(upg_w5, DLG_UPG_W5_N);
    gui_draw_all();
    orbit_dialog = 7;
    orbit_selected = (short)e->f8;
}

/* --- ../src/wip/orbdlgwp.c: orbit_open_ship_crew (0x1D8C0) -------------
 * A ship slot's crew: the race's pool and that ship on one slider.  The slot
 * that holds the starbase object (0x4A) opens the upgrades instead. */
void orbit_open_ship_crew(struct ui_event *e)
{
    int r, k, fleet, count, crew, max, v;
    signed char ob;
    struct ship *s;
    struct object *o;

    if (e == NULL)
        return;
    k = e->f8 - 0x22;
    r = k / 17;
    k = k % 17;
    ob = (signed char)orbit_slot_object[r][k];
    fleet = orbit_slot_fleet[r][k];
    if (ob == (signed char)0x4A) {
        orbit_open_starbase_upgrades(e);
        return;
    }
    if (ob == (signed char)-1)
        return;
    s = orbit_slot_ship[r][k];
    if (s == NULL)
        return;
    o = object_get(object_of_kind(s->type));
    if (o == NULL)
        return;
    count = *obj_count_ptr(o);
    ship_w2[0].tip = obj_tip(o);
    ship_w5[0].text = (char *)obj_count_ptr(o);
    ship_w2[0].pic = o->value;
    o = object_get(ob);
    if (o == NULL)
        return;
    crew = s->crew;
    max = res_dispatch(s->type, s->kind);
    ship_w2[1].tip = obj_tip(o);
    ship_w2[1].pic = (unsigned)orbit_object_count(fleet, ob);
    ship_w5[1].text = (char *)&s->crew;
    ship_w3[0].value = crew;
    v = count + crew;
    ship_w3[0].min = 1;
    if (v > max)
        v = max;
    ship_w3[0].max = v;
    dlg_show(g_ship, e->pos, DLG_SHIP_W2_N, ship_w2, DLG_SHIP_W3_N, ship_w3, DLG_SHIP_W5_N,
             ship_w5);
    orbit_dialog = 6;
    orbit_selected = (short)e->f8;
}

/* --- ../src/wip/orbopwip.c: orbit_open_crew_transfer_race (0x1D310) ----
 * The crew of ONE race, shared between its colony, its dig site and every ship
 * in the slots that carries it: up to eight rows plus a scroll bar. */
void orbit_open_crew_transfer_race(struct ui_event *e)
{
    int w;
    struct colony *c;
    short d;
    struct digsite *ds;
    signed char race, ob;
    unsigned col, dig, ships, t;
    int n, r, k, count, crew, max;
    struct object *o;
    struct ship *s;

    if (e == NULL)
        return;
    w = e->f8 - 0x11;
    c = colony_find(*orbit_planet_ptr());
    d = (short)digsite_find_by_planet(*orbit_planet_ptr());
    ds = digsite_get(d);
    ob = (signed char)orbit_crew_items[w];
    race = res_of_object(ob);
    col = (c != NULL && race == c->race && c->side == 0);
    dig = (ds != NULL && race == ds->kind && ds->f13 == 0 && digsite_test_flag(d, 2)
           && !digsite_test_flag(d, 1));
    ships = 0;
    /* the original reads `colony->rate[0]` here without testing for NULL */
    if (c == NULL || c->rate[0] == 0)
        return;
    for (r = 0; r < 2; r++) {
        for (k = 0; k < 17; k++) {
            ob = (signed char)orbit_slot_object[r][k];
            if (res_of_object(ob) == race)
                ships++;
        }
    }
    if (!col && !dig && ships == 0) {
        widget2_set_flags(e->f8, 4, 0);
        return;
    }
    t = col + dig + ships;
    if (t >= 8)
        t = 8;
    g_race->y2 = (short)(t * 0x2A + 0x46);
    o = object_get(object_of_kind(race));
    if (o == NULL)
        return;
    count = *obj_count_ptr(o);
    race_w2[0].tip = obj_tip(o);
    race_w2[0].pic = o->value;
    race_w5[0].text = (char *)obj_count_ptr(o);
    race_w5[0].flags &= (unsigned short)0xFFFEu;
    for (n = 0; n < 9; n++)
        race_w5[n].flags = 0x48;        /* overwrites the line above, as in the original */
    n = 1;
    if (col) {
        race_w2[1].pic = race_colony_icon(c->race);
        race_w2[1].tip = orbit_colony_tip;
        race_w2[1].flags &= (unsigned short)0xFFFEu;
        race_w5[1].text = (char *)&c->pop;
        race_w5[1].flags &= (unsigned short)0xFFFEu;
        crew = c->pop;
        race_w3[1].min = 1;
        race_w3[1].value = crew;
        max = crew + count;
        if (colony_apply_rate0(*orbit_planet_ptr()) < max)
            max = colony_apply_rate0(*orbit_planet_ptr());
        race_w3[n].max = max;
        race_w3[n++].flags &= (unsigned short)0xFFFEu;
    }
    if (dig) {
        race_w2[n].pic = race_digsite_icon(ds->kind);
        race_w2[n].tip = dlg_digsite;
        race_w2[n].flags &= (unsigned short)0xFFFEu;
        race_w5[n].text = (char *)&ds->amount;
        race_w5[n].flags &= (unsigned short)0xFFFEu;
        crew = ds->amount;
        race_w3[n].min = 1;
        race_w3[n].value = crew;
        max = count + crew;
        if (digsite_rate_max() < max)
            max = digsite_rate_max();
        race_w3[n].max = max;
        race_w3[n++].flags &= (unsigned short)0xFFFEu;
    }
    for (r = 0; r < 2 && n < 9; r++) {
        for (k = 0; k < 17 && n < 9; k++) {
            ob = (signed char)orbit_slot_object[r][k];
            if (res_of_object(ob) != race)
                continue;
            o = object_get(ob);
            s = orbit_slot_ship[r][k];
            if (o == NULL || s == NULL)
                continue;
            race_w2[n].pic = (unsigned)orbit_object_count(orbit_slot_fleet[r][k], ob);
            race_w2[n].tip = obj_tip(o);
            race_w2[n].flags &= (unsigned short)0xFFFEu;
            race_w5[n].text = (char *)&s->crew;
            race_w5[n].flags &= (unsigned short)0xFFFEu;
            race_w5[n].flags = 0x50;    /* overwrites the line above, as in the original */
            crew = s->crew;
            max = res_dispatch(s->type, s->kind);
            race_w3[n].min = 1;
            race_w3[n].value = crew;
            if (max >= count + crew)
                max = count + crew;
            race_w3[n].flags &= (unsigned short)0xFFFEu;
            race_w3[n++].max = max;
        }
    }
    if (col + dig + ships <= 8) {
        race_w3[0].flags |= 1;
        for (; n < 9; n++) {
            race_w2[n].flags |= 1;
            race_w3[n].flags |= 1;
            race_w5[n].flags |= 1;
        }
    } else {
        race_w3[0].flags &= (unsigned short)0xFFFEu;
        race_w3[0].max = (int)(col + dig + ships);
        race_w3[0].step = 8;
        race_w3[0].min = 0;
        race_w3[0].value = 0;
    }
    dlg_show(g_race, e->pos, DLG_RACE_W2_N, race_w2, DLG_RACE_W3_N, race_w3, DLG_RACE_W5_N,
             race_w5);
    orbit_dialog = 5;
    orbit_selected = (short)e->f8;
}

/* --- ../src/wip/orbopwip.c: orbit_open_site_transfer (0x1DA50) --------
 * The dialog of the two icons on the surface: the colony's crew and material
 * (widget 0x44), or the dig site's crew (0x45). */
void orbit_open_site_transfer(struct ui_event *e)
{
    struct colony *c;
    struct digsite *ds;
    struct object *o;
    int count, ru, max, mat, k;

    if (e == NULL)
        return;
    if (e->f8 - 0x44 == 0) {
        c = colony_find(*orbit_planet_ptr());
        if (c == NULL || c->rate[0] == 0)
            return;
        o = object_get(0x1E);
        if (o == NULL)
            return;
        sitec_w2[0].tip = obj_tip(o);
        sitec_w2[0].pic = o->value;
        k = c->race;
        k = object_of_kind((signed char)k);
        o = object_get((signed char)k);
        if (o == NULL)
            return;
        count = *obj_count_ptr(o);
        sitec_w2[1].tip = obj_tip(o);
        sitec_w2[1].pic = o->value;
        sitec_w5[1].text = (char *)obj_count_ptr(o);
        sitec_w2[4].tip = obj_tip(o);
        sitec_w2[4].pic = o->value;
        o = object_get(0x47);
        if (o == NULL)
            return;
        ru = *obj_count_ptr(o);
        sitec_w2[2].tip = obj_tip(o);
        sitec_w2[2].pic = o->value;
        sitec_w5[2].text = (char *)obj_count_ptr(o);
        sitec_w2[5].tip = obj_tip(o);
        sitec_w2[5].pic = o->value;
        sitec_w2[3].tip = orbit_colony_tip;
        sitec_w2[3].pic = race_colony_icon(c->race);
        sitec_w5[4].text = (char *)&c->pop;
        sitec_w5[5].text = (char *)&c->material;
        mat = c->material;
        sitec_w3[0].value = c->pop;
        max = sitec_w3[0].value;
        sitec_w3[0].min = 1;
        max += count;
        sitec_w3[0].max = dlg_min(colony_apply_rate0(*orbit_planet_ptr()), max);
        sitec_w3[1].value = mat;
        sitec_w3[1].min = 0;
        max = mat + ru;
        sitec_w3[1].max = dlg_min(colony_apply_rate7(*orbit_planet_ptr()), max);
        dlg_show(g_sitec, e->pos, DLG_SITEC_W2_N, sitec_w2, DLG_SITEC_W3_N, sitec_w3,
                 DLG_SITEC_W5_N, sitec_w5);
        orbit_dialog = 10;
    } else {
        ds = digsite_get((short)digsite_find_by_planet(*orbit_planet_ptr()));
        if (ds == NULL)
            return;
        o = object_get(0x1E);
        if (o == NULL)
            return;
        sited_w2[0].tip = obj_tip(o);
        sited_w2[0].pic = o->value;
        k = ds->kind;
        k = object_of_kind((signed char)k);
        o = object_get((signed char)k);
        if (o == NULL)
            return;
        count = *obj_count_ptr(o);
        sited_w2[1].tip = obj_tip(o);
        sited_w2[1].pic = o->value;
        sited_w5[1].text = (char *)obj_count_ptr(o);
        sited_w2[3].tip = obj_tip(o);
        sited_w2[3].pic = o->value;
        sited_w2[2].tip = orbit_dig_tip;
        sited_w2[2].pic = race_digsite_icon(ds->kind);
        sited_w5[3].text = (char *)&ds->amount;
        sited_w3[0].value = ds->amount;
        sited_w3[0].min = 1;
        max = sited_w3[0].value + count;
        sited_w3[0].max = dlg_min(digsite_rate_max(), max);
        dlg_show(g_sited, e->pos, DLG_SITED_W2_N, sited_w2, DLG_SITED_W3_N, sited_w3,
                 DLG_SITED_W5_N, sited_w5);
        orbit_dialog = 11;
    }
    gui_draw_all();
    orbit_selected = (short)e->f8;
}

/* --- ../src/wip/orbopwip.c: orbit_object_menu (0x1CA90) -----------------
 * The pop-up menu of a cargo object: its four verbs, a "!" in front of a verb
 * that is disabled, each label read by calling the verb with 0 and the verb run
 * by calling it with 1.  The menu is modal - it runs its own event loop over
 * `ui_get_event` - and the screen under it is captured once and put back when it
 * closes.
 *
 * The four verbs are *code addresses* in the object record (+0x12 .. +0x21), and
 * `art_verb_run` (game_artverbs.c) maps each one to the ported function of the
 * artifact module; an address the module does not have returns NULL, which the
 * menu shows as "no such entry". */
static int obj_verb_va(const struct object *o, int i)
{
    return (int)((unsigned)o->pade[4 + i * 4]
                 | ((unsigned)o->pade[5 + i * 4] << 8)
                 | ((unsigned)o->pade[6 + i * 4] << 16)
                 | ((unsigned)o->pade[7 + i * 4] << 24));
}

static char *orbit_object_verb(signed char ob, int i, int run)
{
    const struct object *o = object_get(ob);
    int va;

    if (o == NULL || i < 0 || i > 3)
        return NULL;
    va = obj_verb_va(o, i);
    if (va == 0)
        return NULL;
    return art_verb_run((uint32_t)va, (unsigned char)(run ? 1 : 0));
}

/* What `orbit_object_menu` would show on entry `i` of object `ob`'s menu (the
 * label, or NULL for no entry).  The menu itself is modal - it runs its own
 * event loop and waits for a click - so this is the door a test uses. */
char *orbit_object_menu_label(signed char ob, int i)
{
    return orbit_object_verb(ob, i, 0);
}

void orbit_object_menu(struct ui_event *e)
{
    struct sprite spr;
    struct ui_event ev;
    char *label[4];
    char enabled[4];
    int x, y, tx, last, n, width, sel, i, x2, y2, ty, color;
    short h, sx;
    signed char ob;
    char redraw, running;
    char *s;

    if (e == NULL)
        return;
    ob = (signed char)orbit_cargo_items[e->f8 - 3];
    width = 0;
    menu_object = ob;
    n = 0;
    load_font(1);
    for (i = 0; i < 4; i++) {
        enabled[i] = 1;
        label[i] = dlg_empty;
        s = orbit_object_verb(ob, i, 0);
        if (s != NULL) {
            if (*s == '!') {
                label[i] = s + 1;
                enabled[i] = 0;
            } else {
                label[i] = s;
                enabled[i] = 1;
            }
            width = dlg_max(width, text_width((unsigned char *)label[i]) + 1);
            n++;
        }
    }
    draw_end();
    if (n != 0) {
        running = 1;
        redraw = 1;
        sel = 0;
        x = e->pos.x - cursor_h / 2;
        y = e->pos.y - cursor_h / 2;
        x2 = x + width + cursor_h;
        y2 = n * cursor_h + y + cursor_h;
        if (x2 > 0x27F) {
            x -= x2 - 0x27F;
            x2 = 0x27F;
        }
        if (x < 0) {
            x2 -= x;
            x = 0;
        }
        if (y2 > 0x1DF) {
            y -= y2 - 0x1DF;
            y2 = 0x1DF;
        }
        if (y < 0) {
            y2 -= y;
            y = 0;
        }
        set_draw_origin(0, 0);
        spr = sprite_init();
        capture_rect(&spr, x, y, x2, y2);
        last = n - 1;
        do {
            if (redraw) {
                draw_begin();
                for (i = 0; i < n; i++) {
                    if (*label[i] == '\0')
                        continue;
                    if (i == sel)
                        color = enabled[sel] ? 0xE : 7;
                    else
                        color = enabled[i] ? 0xF : 7;
                    tx = x + cursor_h / 2;
                    ty = cursor_h * i + y + cursor_h / 2;
                    set_text_pos((short)(tx + 1), (short)(ty + 1));
                    set_text_colors(0, -1);
                    draw_text((unsigned char *)label[i]);
                    set_text_pos((short)tx, (short)ty);
                    set_text_colors(color, -1);
                    draw_text((unsigned char *)label[i]);
                }
                draw_end();
                redraw = 0;
            }
            ui_get_event(0xE, &ev);
            switch (ev.type) {
            case UI_EVENT_MOVED:
                h = (short)(cursor_h / 2);
                ty = y + h;
                sx = (short)(x + h);
                if (sx > ev.pos.x || sx + width < ev.pos.x) {
                    i = -1;
                } else {
                    i = (ev.pos.y - ty) / cursor_h;
                    if (i < 0 || i > last)
                        i = -1;
                }
                if (i != sel) {
                    sel = i;
                    redraw = 1;
                }
                break;
            case UI_EVENT_BUTTON_DOWN:
                mouse_wait_release();
                draw_sprite(&spr);
                sprite_free(&spr);
                if (ev.key == 1 && sel != -1 && enabled[sel]) {
                    text_context_select(orbit_text_ctx);
                    text_context_activate(orbit_text_ctx);
                    orbit_object_verb(ob, sel, 1);
                }
                running = 0;
                break;
            default:
                break;
            }
        } while (running);
    }
    widget2_set_flags(e->f8, 4, 0);
    menu_object = (signed char)-1;
    if (get_draw_depth() == 0)
        draw_begin();
}
