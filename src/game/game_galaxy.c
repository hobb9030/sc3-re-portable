/* The galaxy map - see game_galaxy.h. */
#include "game_galaxy.h"

#include "game_draw.h"
#include "game_font.h"        /* load_font, cursor_h, the text calls */
#include "game_uishade.h"     /* sub_015b60 */
#include "game_hooks.h"
#include "game_objects.h"      /* resource_pool_get */
#include "game_colony.h"       /* colony_list, colony_count */
#include "game_orbit.h"        /* colony_actions_available (the map's button 8) */
#include "game_fleet.h"        /* fleet_tally_ships */
#include "game_piccache.h"      /* get_cached_picture */
#include "game_sprite.h"        /* draw_sprite, read_picture_header */
#include "game_video.h"
#include "game_widget.h"
#include "game_world.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* --- the constants of the projection (doubles of the image) -------------- */
static double c180 = 180.0;
static double cpi = 3.14159265358979323846;
static double cmapx = 275.0;

/* 0x0B38A4: the 29 icon records of the map - `+0x00` the star icon, `+0x08`
 * the big one (../src/galload.c) */
#define SC3_GALAXY_ICON_IDS_VA 0x000B38A4u

/* --- the state of the map (0x0B2Fxx / 0x0E1xxx in the image) ------------- */
static int angle;                       /* 0x0B2F3C: 0..359, the rotation      */
static char paused;                     /* 0x0B2F32: 1 = frozen (fuel mode)    */
static short target = -1;               /* 0x0B2F30: the star of the tooltip   */
static short mouse_x, mouse_y;          /* 0x0E1CC0, 0x0E1CBE                  */
static short galaxy_buttons;            /* 0x0E1CBC: what was pressed there    */
static char filter[9];                  /* 0x0E1558: the typed name filter     */
static short filter_len;                /* 0x0E1CBA: its length                */
static int needs_redraw;                /* 0x0B2F2C: the map must be drawn again */
static int hover_tick;                  /* 0x0B30B0: when the tooltip moved    */
static char all_known = 1;              /* 0x0B2F40: only known systems      */
static const sc3_data *galaxy_data;      /* the image the table of 0x0B38A4 is in */

/* the route line of the fuel mode: the endpoints (0x0E1550..0x0E1556) and its
 * length (0x0B2F34), the "drawn" flag (0x0B2F38) and the strip of screen the
 * length label is drawn over (0x0B2F44) */
static short route_x0, route_y0, route_x1, route_y1;
static int   route_len;
static int   route_drawn;
static struct sprite label_save;
static int   label_saved;
static struct widget1 *filter_buttons;  /* 0x0B2F64: the 11 filter buttons   */
static struct galaxy_star stars[SC3_GALAXY_SYSTEM_COUNT];   /* 0x0E1568 */
struct galaxy_info_flags info;           /* 0xE1CC2..: what a label shows */

int galaxy_init_world(const sc3_data *data)
{
    const double *p;

    if (data == NULL)
        return -1;
    galaxy_data = data;
    p = (const double *)sc3_data_at_n(data, SC3_GALAXY_C180_VA, sizeof(double));
    if (p != NULL)
        c180 = *p;
    p = (const double *)sc3_data_at_n(data, SC3_GALAXY_CPI_VA, sizeof(double));
    if (p != NULL)
        cpi = *p;
    p = (const double *)sc3_data_at_n(data, SC3_GALAXY_CMAPX_VA, sizeof(double));
    if (p != NULL)
        cmapx = *p;
    filter_buttons = (struct widget1 *)sc3_data_at_n(data, SC3_GALAXY_BUTTONS_VA,
                                                    SC3_GALAXY_BUTTONS * 0x1E);
    return world_ready() ? 0 : -1;
}

int galaxy_world_ready(void)
{
    return world_ready();
}

int *galaxy_angle_ptr(void)
{
    return &angle;
}

char *galaxy_paused_ptr(void)
{
    return &paused;
}

short *galaxy_target_ptr(void)
{
    return &target;
}

short *galaxy_mouse_x_ptr(void)
{
    return &mouse_x;
}

short *galaxy_mouse_y_ptr(void)
{
    return &mouse_y;
}

char *galaxy_filter_ptr(void)
{
    return filter;
}

const struct galaxy_star *galaxy_star_pos(int i)
{
    if (i < 0 || i >= SC3_GALAXY_SYSTEM_COUNT)
        return NULL;
    return &stars[i];
}

/* --- 0x1F820: galaxy_project_stars ---------------------------------------
 * The disassembly at 0x1F820 in full:
 *
 *   dx = (short)[sys+0x0A];  dz = (short)[sys+0x0E];
 *   fild dx*dx + dz*dz; fsqrt                       -> the radius
 *   fild [sys+0x0A]; fild [sys+0x0E]; atan2          -> the angle of the star
 *   * 180.0 / PI; round                              -> its degrees
 *   (angle_of_the_map + that); * PI / 180.0; fcos; * radius; + 275.0; round
 *                                                    -> the screen X
 *   the same with fsin                               -> the depth
 *   [sys+0x0C] + 0xF0 - depth / 13                   -> the screen Y
 *
 * so the map is tilted: a star's galaxy height (y) moves it up, and its depth
 * (the ring's screen y) moves it down by a thirteenth of that. */
void galaxy_project_stars(void)
{
    int i;

    for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
        struct star_system *s = system_get((short)i);
        double radius, phi, a;
        int deg, sx, sy;

        if (s == NULL) {
            stars[i].x = 0;
            stars[i].y = 0;
            stars[i].depth = 0;
            continue;
        }
        radius = sqrt((double)((int)s->x * s->x + (int)s->z * s->z));
        /* the two arguments are pushed x then z, so the CRT's atan2 sees them
         * in that order */
        phi = atan2((double)s->z, (double)s->x) * c180 / cpi;
        deg = angle + (int)floor(phi + 0.5);
        a = (double)deg * cpi / c180;
        sx = (int)floor(radius * cos(a) + cmapx + 0.5);
        sy = (int)floor(radius * sin(a) + 0.5);
        stars[i].x = (short)sx;
        stars[i].depth = (short)sy;
        stars[i].y = (short)((s->y + 0xF0) - sy / 13);
    }
}

/* --- ../src/galmap.c:148 ------------------------------------------------ */
/* A star's dot colour by its depth: the further away, the darker. */
int galaxy_star_depth_color(short n)
{
    if (n < 0 || n >= (short)SC3_GALAXY_SYSTEM_COUNT)
        return 0;
    if (stars[n].depth < 0)
        return 0xF;
    return (0x109 - stars[n].depth) * 15 / 0x109;
}

/* --- ../src/galmap.c:155 ------------------------------------------------ */
/* The name the map shows: the second name once the system is explored (flag 4)
 * *and* the map's "known systems" button (frame 1, `all_known` = 0x0B2F40) is
 * set, the first one otherwise (`../src/galmap.c:160`) - a new game's map says
 * "Helios", as the DOS game does, until that button is pressed.  Both are
 * pointers inside the image. */
char *galaxy_display_name(short n)
{
    struct star_system *s = system_get(n);
    char *alt;

    if (s == NULL)
        return NULL;
    alt = (char *)world_at((uint32_t)(uintptr_t)s->name);   /* +0x00: the name */
    /* +0x04 is the name used once the system is explored; the ported
     * `struct star_system` keeps it in `pad4`, so read it through the image */
    if (alt == NULL)
        return NULL;
    if (all_known == (char)1 && system_test_flag(n, 4)) {
        char *second = (char *)world_at((uint32_t)*((const unsigned *)(const void *)
                                                   ((const char *)s + 4)));
        if (second != NULL)
            return second;
    }
    return alt;
}

/* --- 0x1F4F0: galaxy_draw_star_marker ---------------------------------- */
/* The 3x3 "+" that marks an explored star. */
void galaxy_draw_star_marker(short x, short y, short color)
{
    set_color(color);
    draw_line((short)(x - 1), y, (short)(x + 1), y);
    draw_line(x, (short)(y - 1), x, (short)(y + 1));
}

/* --- the statistics the labels read (0x3390 bytes at 0x0E1560) -----------
 * `galaxy_stats_build` counts, for every system: the colonies of each of the
 * three sides (by race), the resources they hold (RU) and the artifacts/found
 * dig sites.  The group index is 2 - side, so that index 2 is the player's own -
 * the labels walk the array in that order.
 *
 *   0x0000  unsigned char colonies[3][132][29]   0x2CDC  int resources[3][132]
 *   0x330C  unsigned char artifact[132]          size 0x3390
 */
static struct galaxy_stats *stats_ptr;
static unsigned char *ships_ptr;      /* fleet_tally_ships: 4 x 132 x 29 */

struct galaxy_stats *galaxy_stats(void)
{
    return stats_ptr;
}

/* `fleet_tally_ships` (../src/fleet.c): how many ships of each race and side
 * stand in each system. */
unsigned char *galaxy_ships(void)
{
    return ships_ptr;
}

/* The decompiled `galaxy_stats_build`.  A colony counts when its *race* is not
 * -1 (a deleted colony); its *side* picks the group, and a side outside 0..2
 * counts no colony but still counts its stored object. */
struct galaxy_stats *galaxy_stats_build(void)
{
    struct galaxy_stats *s = (struct galaxy_stats *)malloc(sizeof(*s));
    int i;
    int group;
    int sys;

    if (s == NULL)
        return NULL;
    memset(s, 0, sizeof(*s));
    stats_ptr = s;                       /* the map's variable, 0x0E1560 */
    for (i = 0; i < colony_count; i++) {
        struct colony *c = &colony_list[i];

        if (c->race < 0)
            continue;
        sys = planet_get_system(c->planet);
        if (sys < 0 || sys >= SC3_GALAXY_SYSTEM_COUNT)
            continue;
        if (c->side == 0)
            group = 2;
        else if (c->side < 2)
            group = 1;
        else if (c->side == 2)
            group = 0;
        else
            group = -1;
        if (group >= 0) {
            if (c->race < (signed char)SC3_RACE_COUNT)
                s->colonies[group][sys][(int)c->race]++;
            s->resources[group][sys] += c->ru;
        }
        if (c->stored_object != (signed char)-1)
            s->artifact[sys]++;
    }
    for (i = 0; i < digsite_capacity(); i++) {
        struct digsite *d = digsite_get((short)i);

        if (d == NULL || !digsite_test_flag((short)i, 2) || d->object == (signed char)-1)
            continue;
        sys = planet_get_system(d->planet);
        if (sys >= 0 && sys < SC3_GALAXY_SYSTEM_COUNT)
            s->artifact[sys]++;
    }
    return s;
}

void galaxy_stats_free(void)
{
    if (ships_ptr != NULL) {
        free(ships_ptr);
        ships_ptr = NULL;
    }
    if (stats_ptr != NULL) {
        free(stats_ptr);
        stats_ptr = NULL;
    }
}

/* 0x4000/0x20 in galaxy_map_handle_event: the loop asks the map for fresh
 * statistics every two seconds, and the map frees the old pair and counts
 * again. */
void galaxy_stats_refresh(void)
{
    galaxy_stats_free();
    galaxy_stats_build();
    ships_ptr = fleet_tally_ships();
}

/* The 11 buttons of the map (0x0B2F64) with the four filter checkboxes (widget1
 * 2..5: colonies, colony icons, artifacts, resources) on - what the game writes
 * into its INI file the first time.  `galaxy_map_read_toggles`/`save_toggles`
 * (../src/ini.c) will take this over. */
void galaxy_toggles_default(void)
{
    int i;

    if (filter_buttons == NULL)
        return;
    widget1_add_n(filter_buttons, SC3_GALAXY_BUTTONS);
    for (i = 2; i <= 5; i++)
        widget1_set_frame(i, 1);
}

/* --- ../src/galicon2.c: galaxy_toggles_all_off -------------------------- */
/* 1 while any of the four filter checkboxes (widget1 2..5) is off. */
char galaxy_toggles_all_off(void)
{
    if (!widget1_get_frame(2) || !widget1_get_frame(3) || !widget1_get_frame(4)
            || !widget1_get_frame(5))
        return 1;
    return 0;
}

/* --- the flags of a star's label (0xE1CC2..) ---------------------------- */
/* What the label of star STAR shows: `all` = 1 forces every part (the tooltip of
 * the target), 0 follows the four filter checkboxes.  The presence flags come
 * from the statistics: colonies (by any side), ships, an artifact or a found dig
 * site, and resources. */
void galaxy_star_info_flags(short star, char all)
{
    int i, k;
    int any;

    memset(&info, 0, sizeof(info));
    info.all_off = galaxy_toggles_all_off();
    if (stats_ptr == NULL || !system_test_flag(star, 6))
        return;
    if (!all) {
        info.colonies = (char)(widget1_get_frame(2) == 0);
        info.colony_icons = (char)(widget1_get_frame(3) == 0);
        info.artifacts = (char)(widget1_get_frame(4) == 0);
        info.resources = (char)(widget1_get_frame(5) == 0);
    } else {
        info.colonies = 1;
        info.colony_icons = 1;
        info.artifacts = 1;
        info.resources = 1;
        info.all_off = 0;
    }
    any = 0;
    for (i = 0; i < (int)SC3_RACE_COUNT; i++)
        if (stats_ptr->colonies[0][star][i] || stats_ptr->colonies[1][star][i]
                || stats_ptr->colonies[2][star][i]) {
            any = 1;
            break;
        }
    info.has_colonies = (char)any;
    if (stats_ptr->artifact[star])
        info.has_artifact = 1;
    if (ships_ptr != NULL) {
        for (i = 0; i < 4 && !info.has_ships; i++)
            for (k = 0; k < (int)SC3_RACE_COUNT; k++)
                if (ships_ptr[((i * SC3_GALAXY_SYSTEM_COUNT) + star) * SC3_RACE_COUNT + k]) {
                    info.has_ships = 1;
                    break;
                }
    }
    if (stats_ptr->resources[0][star] || stats_ptr->resources[1][star]
            || stats_ptr->resources[2][star])
        info.has_resources = 1;
}

/* --- the labels of the stars (../src/galicons.c, galinfo2.c and the decompiled
 * galaxy_draw_star_info) ---------------------------------------------------
 * A label is the system's name at (x + 8, y + 3) in the colour of its depth,
 * followed by rows of status icons: one per colony (by race, coloured by side),
 * the artifacts, the ships (by side) and the resources.  `galaxy_star_status_rows`
 * decides how tall the panel is. */
static struct sprite colony_icons[SC3_RACE_COUNT];   /* 0x0E18F4 */
static struct sprite ship_icons[SC3_RACE_COUNT];     /* 0x0E158C */
static struct sprite artifact_icon;                  /* 0x0E1C5C */
static struct sprite resource_icon;                  /* 0x0E156C */

/* the height of the icon rows of a star */
int galaxy_star_status_rows(short star)
{
    int rows = 0, ships = 0, colonies = 0, res = 0;
    int i, k;

    if (stats_ptr == NULL)
        return 0;
    if (info.colonies) {
        for (i = 0; i < (int)SC3_RACE_COUNT; i++) {
            if (stats_ptr->colonies[2][star][i] > 0)
                colonies++;
            if (stats_ptr->colonies[0][star][i] > 0)
                colonies++;
            if (stats_ptr->colonies[1][star][i] > 0)
                colonies++;
        }
        rows = colonies;
    }
    if (info.colony_icons && ships_ptr != NULL) {
        for (i = 0; i < (int)SC3_RACE_COUNT; i++)
            for (k = 0; k < 4; k++)
                if (ships_ptr[(k * SC3_GALAXY_SYSTEM_COUNT + star) * SC3_RACE_COUNT + i] > 0)
                    ships++;
        if (ships > rows)
            rows = ships;
    }
    if (info.resources) {
        if (stats_ptr->resources[2][star] > 0)
            res++;
        if (stats_ptr->resources[0][star] > 0)
            res++;
        if (stats_ptr->resources[1][star] > 0)
            res++;
        if (rows < res)
            rows = res;
    }
    return rows * 27;
}

/* one icon with its count and the colour of its side */
/* --- ../src/galmap.c and galload.c: the map's icons ----------------------
 * `galaxy_map_load_icons` (0x1EF80) picks up every picture the map draws: the
 * 29 star icons of the image's own table at 0x0B38A4 (`+0x00` the star icon,
 * `+0x08` the big one), the artifact icon (0xDC001E) and the resource icon
 * (0xC80075, 0x0E156C).  `galaxy_map_free_icons` gives them back.  The two
 * 29-entry arrays and the two singles already exist in this module; what was
 * missing was the loading and the freeing. */
void galaxy_map_load_icons(void)
{
    const uint8_t *ids;
    int i;

    ids = (const uint8_t *)sc3_data_at_n(galaxy_data, SC3_GALAXY_ICON_IDS_VA, 29 * 0x14);
    target = -1;
    paused = 0;
    filter[0] = '\0';
    filter_len = 0;
    if (ids == NULL)
        return;
    for (i = 0; i < 29; i++) {
        unsigned star = 0;
        unsigned big = 0;

        memcpy(&star, ids + (size_t)i * 0x14, 4);
        memcpy(&big, ids + (size_t)i * 0x14 + 8, 4);
        colony_icons[i] = sprite_init();
        load_sprite(&colony_icons[i], big);
        ship_icons[i] = sprite_init();
        load_sprite(&ship_icons[i], star);
    }
    /* The two single icons, with the ids the image's own loader uses
     * (`../src/galload.c:106-109`): `dat_0e156c` - the one
     * `galaxy_draw_fuel_icons` draws (`../src/wip/galicwip.c:52`) - is
     * **0xDC001E**, and `dat_0e1c5c` - the one `galaxy_draw_artifact_icon`
     * draws (`../src/galicons.c:129`) - is **0xC80075**.  The port had those two
     * swapped, so the fuel row of a star's label showed the artifact's picture
     * and the artifact row showed the fuel gauge. */
    artifact_icon = sprite_init();
    load_sprite(&artifact_icon, 0xC80075u);
    resource_icon = sprite_init();
    load_sprite(&resource_icon, 0xDC001Eu);
}

/* the ids the two single icons were loaded with - the test's handle on the
 * swap `../src/galload.c:106-109` settles */
unsigned galaxy_artifact_icon_id(void)
{
    return artifact_icon.used ? artifact_icon.id : 0;
}

unsigned galaxy_fuel_icon_id(void)
{
    return resource_icon.used ? resource_icon.id : 0;
}

void galaxy_map_free_icons(void)
{
    int i;

    for (i = 0; i < 29; i++) {
        sprite_free(&colony_icons[i]);
        sprite_free(&ship_icons[i]);
    }
    sprite_free(&artifact_icon);
    sprite_free(&resource_icon);
}

/* --- ../src/galfuel.c, galmap2.c, galmap3.c, galmawip.c: the fuel mode's route
 * A line from the current system to the star under the mouse (or to the target),
 * drawn in XOR mode (0x80) so redrawing it takes it away again, with its length
 * in a label over a saved strip of the map. */

/* the colour of a star by the fuel left for the route to it: enough twice over
 * (0xA), enough (0xC), not enough (0x5F).  `n == -1` measures the line that ends
 * at the mouse, which is why the endpoints are read here - the length goes into
 * `route_len` for the label. */
int galaxy_star_fuel_color(short n)
{
    int fuel, need, dx, dy;

    fuel = resource_pool_get();
    if (n == -1) {
        dx = route_x1 - route_x0;
        dy = route_y1 - route_y0;
        route_len = (int)sqrt((double)(dx * dx + dy * dy));
    } else {
        route_len = system_distance(*current_system_ptr(), n);
    }
    need = route_len * 40;
    if (fuel > need * 2)
        return 0xA;
    if (fuel > need)
        return 0xC;
    return 0x5F;
}

/* the target's "+" mark, in the colour its fuel gives it */
void galaxy_draw_target_marker(void)
{
    const struct galaxy_star *s = galaxy_star_pos(target);
    short x, y;

    if (s == NULL)
        return;
    x = s->x;
    y = s->y;
    galaxy_draw_star_marker(x, y, paused ? (short)galaxy_star_fuel_color(target) : 0xF);
}

/* the line from the current system to the target star, or to the mouse */
void galaxy_draw_route_line(void)
{
    const struct galaxy_star *from = galaxy_star_pos(*current_system_ptr());
    int x0, y0, x1, y1, c;

    if (from == NULL)
        return;
    x1 = mouse_x;
    if (x1 >= 0x256)
        return;
    x0 = from->x;
    y0 = from->y;
    if (target == -1) {
        y1 = mouse_y;
    } else {
        const struct galaxy_star *to = galaxy_star_pos(target);

        if (to == NULL)
            return;
        x1 = to->x;
        y1 = to->y;
    }
    route_x0 = (short)x0;
    route_y0 = (short)y0;
    route_x1 = (short)x1;
    route_y1 = (short)y1;
    set_draw_mode(0x80);
    c = galaxy_star_fuel_color(target);
    set_color((short)c);
    draw_line((short)x0, (short)y0, (short)x1, (short)y1);
    set_draw_mode(0);
    route_drawn = 1;
    galaxy_draw_range_label(x1 + 5, y1 - 6, c);
    if (target != -1)
        galaxy_draw_target_marker();
}

/* "%03d PARSECS" at the end of the line, over a strip of the map */
void galaxy_draw_range_label(int x, int y, int color)
{
    char buf[0x50];
    int w;

    snprintf(buf, sizeof(buf), "%03d PARSECS", route_len);
    load_font(2);
    set_text_colors((short)color, -1);
    set_text_pos(x, y);
    w = text_width((unsigned char *)buf);
    /* the strip wants a fresh sprite (the original's own record carries its
     * magic already); the erase frees it and the next draw captures again */
    if (!label_saved) {
        label_save = sprite_init();
        label_saved = 1;
    }
    capture_rect(&label_save, x, y, x + w, y + cursor_h);
    draw_text((unsigned char *)buf);
}

/* the line and its label go away: the strip comes back over the label and the
 * XOR line is drawn once more */
void galaxy_erase_route_line(void)
{
    if (label_saved) {
        sprite_free(&label_save);
        label_saved = 0;
    }
    set_draw_mode(0x100);
    route_drawn = 0;                     /* `../src/galmap3.c:87` */
}

void galaxy_restore_route_line(void)
{
    if (!route_drawn)
        return;
    if (label_saved)
        draw_sprite(&label_save);
    set_draw_mode(0x7F);
    draw_line(route_x0, route_y0, route_x1, route_y1);
    galaxy_erase_route_line();
    route_drawn = 0;
}

/* --- ../src/galmawip.c: the fuel icons of a star -------------------------
 * Three 0x18x0xE pictures - the group's colours, 2/1/4 - one per resource row
 * the system holds; 0x1B apart, and the sequence stops at the panel's edge.
 * The original reads `dat_0e1560->resources[2..0][star]`, i.e. the statistics
 * this module builds (groups 2, 1 and 0 in that order). */
void galaxy_draw_fuel_icons(short star, int x, int y)
{
    int i;
    int n;
    short color;

    if (stats_ptr == NULL)
        return;
    for (i = 0; i <= 2 && x <= 0x23A; i++) {
        switch (i) {
        case 0:
            color = 2;
            n = stats_ptr->resources[2][star];
            break;
        case 1:
            color = 1;
            n = stats_ptr->resources[1][star];
            break;
        default:
            color = 4;
            n = stats_ptr->resources[0][star];
            break;
        }
        if (n > 0) {
            galaxy_draw_status_icon(x, y, &resource_icon, color, n);
            x += 0x1B;
        }
    }
}

void galaxy_draw_status_icon(int x, int y, struct sprite *icon, short color, int count)
{
    set_color(0);
    fill_rect(2, x, y, x + 0x18, y + 0xE);
    draw_sprite_at(icon, (short)(x + 1), (short)(y + 1));
    set_color(color);
    fill_rect(2, x + 0x14, y + 1, x + 0x17, y + 4);
    sub_015b60(count, x + 0x19, y + 9);
}

/* the colonies: group 2 (the player's) in colour 2, group 1 in 1, group 0 in 4 */
void galaxy_draw_colony_icons(short star, int x, int y)
{
    int k, i, n;
    short color;

    if (stats_ptr == NULL)
        return;
    for (k = 0; k <= 2; k++) {
        i = 0;
        if (x > 0x23A)
            return;
        for (;;) {
            if (k == 0) {
                n = stats_ptr->colonies[2][star][i];
                color = 2;
            } else if (k == 1) {
                n = stats_ptr->colonies[1][star][i];
                color = 1;
            } else {
                n = stats_ptr->colonies[0][star][i];
                color = 4;
            }
            if (n > 0) {
                galaxy_draw_status_icon(x, y, &colony_icons[i], color, n);
                x += 0x1B;
            }
            if (++i >= (int)SC3_RACE_COUNT)
                break;
            if (x > 0x23A)
                return;
        }
    }
}

void galaxy_draw_artifact_icon(short star, int x, int y)
{
    if (x > 0x23A || stats_ptr == NULL)
        return;
    galaxy_draw_status_icon(x, y, &artifact_icon, 2, (int)stats_ptr->artifact[star]);
}

/* the fleets: group 2 in colour 2, 1 in 1, 0 in 4, 3 in 5 */
void galaxy_draw_ship_icons(short star, int x, int y)
{
    int k, i, n, grp;
    short color;

    if (ships_ptr == NULL)
        return;
    for (k = 0; k <= 3; k++) {
        i = 0;
        if (x > 0x23A)
            return;
        for (;;) {
            grp = (k == 0) ? 2 : (k == 1) ? 1 : (k == 2) ? 0 : 3;
            n = ships_ptr[(grp * SC3_GALAXY_SYSTEM_COUNT + star) * SC3_RACE_COUNT + i];
            color = (short)((k == 0) ? 2 : (k == 1) ? 1 : (k == 2) ? 4 : 5);
            if (n > 0) {
                galaxy_draw_status_icon(x, y, &ship_icons[i], color, n);
                x += 0x1B;
            }
            if (++i >= (int)SC3_RACE_COUNT)
                break;
            if (x > 0x23A)
                return;
        }
    }
}

/* 0x20500: the stars nearest first (or by the distance of the fuel view), each
 * showing what the filters allow. */
void galaxy_draw_star_labels(unsigned char mode)
{
    short dist[SC3_GALAXY_SYSTEM_COUNT];
    short i, maxd, lo, hi;
    int z;
    unsigned short f;

    if (!paused) {
        for (z = 0x109; z > -0x109; z--)
            for (i = 0; i < (short)SC3_GALAXY_SYSTEM_COUNT; i++) {
                if (stars[i].depth != z)
                    continue;
                if (!str_prefix_match(galaxy_display_name(i), filter))
                    continue;
                f = system_get(i)->flags;
                if ((!all_known || (f & 6)) && !(f & 1))
                    galaxy_draw_star_info(i, (char)0, (char)0);
            }
        return;
    }
    maxd = 0;
    lo = 0;
    hi = 0;
    for (i = 0; i < (short)SC3_GALAXY_SYSTEM_COUNT; i++) {
        dist[i] = (short)system_distance(*current_system_ptr(), i);
        if (maxd < dist[i])
            maxd = dist[i];
    }
    if (mode == 2) {
        lo = (short)(resource_pool_get() / 40 + 1);
        hi = maxd;
        if (lo > maxd)
            return;
    } else if (mode == 1) {
        hi = (short)(resource_pool_get() / 40);
        lo = 0;
        if (maxd < hi)
            hi = maxd;
    }
    for (z = hi; z >= lo; z--)
        for (i = 0; i < (short)SC3_GALAXY_SYSTEM_COUNT; i++) {
            if (dist[i] != z)
                continue;
            if (!str_prefix_match(galaxy_display_name(i), filter))
                continue;
            f = system_get(i)->flags;
            if ((!all_known || (f & 6)) && !(f & 1))
                galaxy_draw_star_info(i, (char)0, (char)0);
        }
}

/* 0x201B0: the name and the status of one star.  `all` forces every part (the
 * target's tooltip); the panel of `sub_015170` and the tinted rectangle of
 * `sub_015450` belong to the shading subsystem, which is not ported, so they are
 * counted - the name and the icons are drawn. */
/* The bottom edge the last label's panel used.  The label of a star with four
 * icon rows must stop at `y + 0x11 + 4 * 0x12`, not at a number derived from a
 * *width*: a panel whose bottom runs past 0x1DF is what the player saw, and this
 * is the number a test can read. */
static int galaxy_star_info_last_bottom;

int galaxy_star_info_box_bottom(void)
{
    return galaxy_star_info_last_bottom;
}

void galaxy_draw_star_info(short star, char all, char selected)
{
    const char *name;
    int x, y;
    int shown;
    char show;
    int rows;
    int colour;
    int fc = 0;
    int right = 0;
    int bottom = 0;

    if (star == target && !selected)
        return;
    galaxy_star_info_flags(star, all);
    shown = info.resources * info.has_resources + info.has_colonies * info.colonies
            + info.artifacts * info.has_ships + info.colony_icons * info.has_artifact;
    /* `../src/wip/galinwip.c:84`: the label has its panel when it shows icons
     * *or is the selected star* (the target under the mouse) - a star with
     * nothing to show still gets a one-line panel behind its white name */
    show = (char)(shown > 0 || selected);
    if (!show && info.all_off)
        return;
    load_font(1);
    name = galaxy_display_name(star);
    if (name == NULL)
        return;
    x = stars[star].x;
    y = stars[star].y;
    galaxy_star_info_last_bottom = 0;
    if (show) {
        int shade;

        rows = galaxy_star_status_rows(star);
        /* ../src/wip/galinwip.c:91-101, in this function's coordinates: there
         * x was star.x + 5, so the panel's left edge is x + 5, the widest of the
         * name's box and the rows' width wins, and the bottom is one row of
         * icons (0x12) per row plus the margin */
        right = (x + 5) + 8 + text_width((unsigned char *)name);
        if (rows + (x + 5) + 4 > right)
            right = rows + (x + 5) + 4;
        /* `../src/wip/galinwip.c:96`: `bottom = n * 18 + y + 0x11`, where `n` is
         * the number of icon *rows* - the very sum `shown` above is (the four
         * products of a toggle and its "there is something there" flag).  The
         * port multiplied `galaxy_star_status_rows` instead, and that function
         * answers a **width** in pixels (`rows * 27`, its caller adds it to the
         * left edge), so the panel's bottom ran off the screen: the fill clamps
         * itself, the two edge lines do not. */
        bottom = shown * 0x12 + y + 0x11;
        galaxy_star_info_last_bottom = bottom;
        shade = (selected || paused) ? 7 : galaxy_star_depth_color(star) / 2;
        /* sub_015170: the panel behind the label, then its two edges */
        sub_015170(x + 5, right, y, bottom, 4, shade);
        set_color((short)(shade + 0x12));
        draw_line((short)(x + 5), (short)y, (short)(x + 5), (short)bottom);
        draw_line((short)(x + 5), (short)y, (short)(right - 1), (short)y);
    }
    /* `../src/wip/galinwip.c:106-107`: the fuel colour of the star is read
     * whenever the map is in the fuel view - the text uses it and so does the
     * panel's tint below, which is drawn even when the name is not */
    if (paused)
        fc = galaxy_star_fuel_color(star);
    if (y + 3 < 0x1DF - cursor_h) {
        if (!paused || show)
            colour = (!selected && !paused) ? galaxy_star_depth_color(star) + 0x10 : 0xF;
        else
            colour = fc;
        set_text_colors(colour, -1);
        set_text_pos(x + 8, y + 3);
        draw_text((unsigned char *)name);
    }
    load_font(2);
    set_text_colors(0xF, -1);
    /* The four icon rows of the original (`../src/wip/galinwip.c:116-130`): each
     * one is its own test of a filter checkbox and its own "there is something
     * here" flag, and each takes one row of 0x12 when it draws.  The port had the
     * last three *nested inside* the colonies one, so a system with ships, an
     * artifact or fuel but no colony of its own showed nothing at all. */
    rows = y + 0x11;
    if (info.colonies && info.has_colonies) {
        galaxy_draw_colony_icons(star, x + 8, rows);
        rows += 0x12;
    }
    if (info.colony_icons && stats_ptr != NULL && stats_ptr->artifact[star] > 0) {
        galaxy_draw_artifact_icon(star, x + 8, rows);
        rows += 0x12;
    }
    if (info.artifacts && info.has_ships) {
        galaxy_draw_ship_icons(star, x + 8, rows);
        rows += 0x12;
    }
    if (info.resources && info.has_resources)
        galaxy_draw_fuel_icons(star, x + 8, rows);
    /* `../src/wip/galinwip.c:131-132`: in the fuel view the panel under the
     * label takes the colour of the target's fuel state (an ADD through
     * 0x60/0x50/0x40).  This call was missing in the port, which is why the
     * label of the fuel view kept the plain panel. */
    if (shown && paused && !selected)
        sub_015450(x + 5, right, y, bottom, fc == 0xA ? 0x60 : fc == 0xC ? 0x50 : 0x40);
}

/* --- ../src/strprefix.c: does S start with PREFIX, ignoring the case? ----- */
int str_prefix_match(const char *s, const char *prefix)
{
    int i;

    if (prefix == NULL || prefix[0] == '\0')
        return 1;
    if (s == NULL)
        return 0;
    for (i = 0; prefix[i] != '\0'; i++) {
        char a = s[i];
        char b = prefix[i];

        if (a >= 'A' && a <= 'Z')
            a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = (char)(b - 'A' + 'a');
        if (a != b)
            return 0;
    }
    return 1;
}

/* --- the screen --------------------------------------------------------- */

/* 0x1F940: the map opens with the stars of the galaxy projected and the
 * command panel of the screen drawn.  ../src/galmap4.c:87-107 is the body: the
 * 11 buttons of the map are *created here* (`widget1_add_n(&dat_0b2f64, 0xB)`)
 * and two of them are disabled by the game's own state (the Orbit button 8
 * without colony actions, the Colony button 9 when the player has no active
 * colony) - without that the panel is a picture and every click on it falls
 * through to the map's background. */
void galaxy_map_open(void)
{
    paused = 0;
    angle = 0;
    target = -1;
    filter[0] = '\0';
    filter_len = 0;
    needs_redraw = 0;
    hover_tick = 0;
    galaxy_stats_build();               /* 0x3390 bytes at 0x0E1560 */
    galaxy_map_load_toggles();          /* LEGEND.INI's SECTOR line */
    ships_ptr = fleet_tally_ships();     /* 4 x 132 x 29 at 0x0E1564 */
    draw_sprite(get_cached_picture(0xDC0001u, 1));   /* the map's background  */
    widget1_add_n(filter_buttons, SC3_GALAXY_BUTTONS);
    galaxy_map_apply_toggles();
    widget1_set_flags(8, 2, (char)!colony_actions_available());
    widget1_set_flags(9, 2, (char)!colony_is_player_active());
    gui_draw_all();
    read_picture_header(0xDC0000u);                  /* the screen's palette  */
    /* `../src/galmap4.c:103-104`: the two grey tables of this palette.  The
     * flat one (0x0E0580) is what `sub_015450` tints a star's label panel
     * through in the fuel view (`../src/wip/galinwip.c:131-132`); nothing else
     * builds it, so without this call it stayed all zeros and every label
     * panel of the fuel view became one flat dark colour (0x40/0x50/0x60) - the
     * player's "all the widgets are filled with black" (round 4, bug 2).
     * `sub_015040(0xFF, 0xFF)` drops the cached band table, so the next
     * `sub_015170` rebuilds it from this palette and not the last screen's. */
    sub_015360();
    sub_015040(0xFF, 0xFF);
    galaxy_project_stars();
    galaxy_map_redraw();
}

void galaxy_map_close(void)
{
    galaxy_stats_free();                 /* the map's own statistics */
    /* `../src/galmap4.c:114-115`: a route line left on the map (the second
     * click of the fuel view flies the fleet and leaves the screen with it
     * drawn) is forgotten, or the next redraw would put its saved strip and
     * pixels back over the next screen's map and panel */
    galaxy_erase_route_line();
    set_cursor_arrow();
    galaxy_map_read_toggles();
    galaxy_map_save_toggles();
    gui_shutdown();
    target = -1;
}

/* 0x206D0: the two branches of the star loop.  With the map running every star
 * is a dot coloured by its depth; with `paused` set (the fuel view) the colour
 * comes from the distance to the current system instead.  Both draw the "+" of
 * an explored star (`flags & 2`) and skip the hidden ones (`flags & 1`). */
void galaxy_map_redraw(void)
{
    int i;
    int color;
    int pool;
    int dist;

    /* `../src/wip/galdrwip.c:70`: the route line of the fuel view and its
     * label go first - the line's saved pixels are the picture *before* this
     * redraw, and putting them back after the fill below would paint the old
     * map over the new one */
    galaxy_restore_route_line();
    set_clip_rect(SC3_GALAXY_MAP_X1, SC3_GALAXY_MAP_Y1, SC3_GALAXY_MAP_X2, SC3_GALAXY_MAP_Y2);
    all_known = (char)widget1_get_frame(1);   /* 0x0B2F40, not the paused flag */
    set_color(SC3_GALAXY_BG_COLOR);
    fill_rect_engine(SC3_GALAXY_MAP_X1, SC3_GALAXY_MAP_Y1, SC3_GALAXY_MAP_X2, SC3_GALAXY_MAP_Y2, 2);
    if (!paused) {
        for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
            struct star_system *s = system_get((short)i);

            if (s == NULL || (s->flags & 1))
                continue;
            color = (short)galaxy_star_depth_color((short)i) + SC3_GALAXY_DEPTH_COLORS;
            put_pixel(stars[i].x, stars[i].y, (short)color);
            if (s->flags & 2)
                galaxy_draw_star_marker(stars[i].x, stars[i].y, (short)color);
        }
    } else {
        pool = resource_pool_get();
        /* `../src/wip/galdrwip.c:89`: the labels of the stars out of reach
         * first, so the range circles tint whatever of them lies inside */
        galaxy_draw_star_labels((unsigned char)2);
        /* the two tinted range circles of the fuel view
         * (`../src/wip/galdrwip.c:90-91`): the radius is the pool over 40 and
         * over 80, drawn before the stars so their dots sit on top.  The centre
         * is the current system's position on the *screen* - `stars[]`, the
         * projected table - not the record's galaxy coordinates. */
        {
            int cur = *current_system_ptr();

            if (cur >= 0 && cur < SC3_GALAXY_SYSTEM_COUNT) {
                draw_circle_tinted(2, stars[cur].x, stars[cur].y, pool / 40, 0x30, 0xC);
                draw_circle_tinted(2, stars[cur].x, stars[cur].y, pool / 80, 0x10, 0xA);
            }
        }
        for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
            struct star_system *s = system_get((short)i);

            if (s == NULL || (s->flags & 1))
                continue;
            dist = system_distance(*current_system_ptr(), (short)i);
            if (dist * 0x50 < pool)
                color = 10;
            else if (dist * 0x28 < pool)
                color = 0xC;
            else
                color = 0x5F;
            put_pixel(stars[i].x, stars[i].y, (short)color);
            if (s->flags & 2)
                galaxy_draw_star_marker(stars[i].x, stars[i].y, (short)color);
        }
    }
    galaxy_draw_star_labels((unsigned char)(paused ? 1 : 0));
    if (target != -1) {
        /* the star under the mouse gets its full label and the target marker -
         * `../src/wip/galdrwip.c:110-111`, both ported */
        galaxy_draw_star_info(target, 1, 1);
        galaxy_draw_target_marker();
    }
    /* `../src/wip/galdrwip.c:113-116`: the fuel view's route line and its
     * label are drawn again over the new picture (and saved from it) */
    if (paused) {
        galaxy_erase_route_line();
        galaxy_draw_route_line();
    }
    set_clip_rect(0, 0, 0x27F, 0x1DF);
}

/* --- the hit test ------------------------------------------------------- */
/* The star whose dot is nearest to (x, y), within RADIUS pixels - the triangle
 * of a click that `galaxy_map_handle_event` resolves in the original. */
int galaxy_star_at(int x, int y, int radius)
{
    int i;
    int best = -1;
    int bestd = radius * radius + 1;

    for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
        struct star_system *s = system_get((short)i);
        int dx, dy, d;

        if (s == NULL || (s->flags & 1))
            continue;
        dx = stars[i].x - x;
        dy = stars[i].y - y;
        d = dx * dx + dy * dy;
        if (d < bestd) {
            bestd = d;
            best = i;
        }
    }
    return best;
}

/* how many stars the map draws: every one without flag 1 */
int galaxy_visible_count(void)
{
    int i, n = 0;

    for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
        struct star_system *s = system_get((short)i);

        if (s != NULL && !(s->flags & 1))
            n++;
    }
    return n;
}

/* --- 0x20A00: every frame the route line and the rotation ------------------
 * The redraw itself is *requested* (0x0B2F2C) by whoever changes what the map
 * shows and performed here, once per frame. */
void galaxy_map_update(void)
{
    if (paused) {
        galaxy_restore_route_line();
        if (mouse_x < 0x256) {
            hide_mouse_cursor();
            galaxy_draw_route_line();
        } else {
            set_cursor_arrow();
        }
    }
    if (!paused && !widget1_get_frame(0)) {
        angle = (angle + 1) % 360;
        galaxy_project_stars();
        needs_redraw = 1;
    }
    if (needs_redraw) {
        galaxy_map_redraw();
        needs_redraw = 0;
    }
}

char galaxy_map_needs_redraw(void)
{
    return (char)(needs_redraw != 0);
}

void galaxy_map_request_redraw(void)
{
    needs_redraw = 1;
}

/* --- 0x20A90: a letter typed on the map extends the name filter ----------
 * The filter starts with a capital ("Helios"), every further letter is lower
 * case, and a key that no system name any more starts with is dropped again. */
void galaxy_map_filter_key(int key)
{
    short i;
    char found;

    if (key == 8) {
        if (filter_len > 0)
            filter_len--;
        filter[filter_len] = '\0';
        needs_redraw = 1;
        return;
    }
    if (key < 0x100 && key >= 'A' && key <= 'Z')
        key = key - 'A' + 'a';
    if (key < 'a' || key > 'z')
        return;
    if ((unsigned)filter_len >= 8)
        return;
    if (filter_len == 0)
        key = key - 'a' + 'A';
    filter[filter_len++] = (char)key;
    filter[filter_len] = '\0';
    found = 0;
    for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
        if (str_prefix_match(galaxy_display_name(i), filter)) {
            found = 1;
            break;
        }
    }
    if (found) {
        needs_redraw = 1;
        return;
    }
    filter_len--;
    filter[filter_len] = found;
}

/* The filter as a string, for the tests. */
const char *galaxy_filter_text(void)
{
    return filter;
}

/* --- 0x20BC0: the events of the galaxy map (interface mode 1) ------------
 * The star under the mouse becomes the tooltip's subject after a 100 ms delay,
 * a click on the compass turns the map, a click on the map shows the route and
 * a second one flies there if the fuel lasts, and the panel's buttons switch the
 * interface mode (the four filter checkboxes only ask for a redraw). */
void galaxy_map_handle_event(struct ui_event *e)
{
    struct sc3_point p;
    int i, best, bestd, cost;
    short t;

    galaxy_buttons = (short)mouse_get_state(&mouse_x, &mouse_y);
    if (e == NULL)
        return;
    switch (e->type) {
    case SC3_EV_ENTER_VIEW:
        galaxy_map_open();
        return;
    case SC3_EV_LEAVE_VIEW:
        galaxy_map_close();
        return;
    case UI_EVENT_KEY:
        galaxy_map_filter_key(e->key);
        return;
    case SC3_EV_FRAME:
        if (e->key == 1)
            galaxy_map_update();
        return;
    case UI_EVENT_MOVED:
    case UI_EVENT_BUTTON_UP:
        /* the star under the cursor: the topmost of those whose 11x11 box the
         * point is in, which is what the original's `y < bestd` scan does */
        best = -1;
        bestd = 0x424;
        for (i = 0; i < SC3_GALAXY_SYSTEM_COUNT; i++) {
            const struct galaxy_star *s = galaxy_star_pos(i);

            if (s == NULL || system_test_flag((short)i, 1))
                continue;
            p = e->pos;
            if (!sub_015ae0(p, s->x - 5, s->y - 5, s->x + 5, s->y + 5))
                continue;
            if (e->pos.y < bestd) {
                bestd = e->pos.y;
                best = i;
            }
        }
        if (best != -1 && target == -1) {
            if (get_ticks() - hover_tick > 100) {
                target = (short)best;
                needs_redraw = 1;
            }
        } else if (best != target) {
            target = (short)best;
            needs_redraw = 1;
        }
        if (best == -1)
            hover_tick = get_ticks();
        return;
    case UI_EVENT_BUTTON_DOWN:
        switch (e->key) {
        case 2:                          /* the right button: the route line goes */
            if (paused) {
                paused = 0;
                set_cursor_arrow();
                needs_redraw = 1;
            }
            return;
        case 1:                          /* the left button */
            p = e->pos;
            if (sub_015ae0(p, 0x25A, 0x28, 0x27C, 0x2D)) {
                /* the compass: the angle follows the click along its 34 pixels */
                *galaxy_angle_ptr() = (mouse_x - 0x25A) * 360 / 34;
                galaxy_project_stars();
                needs_redraw = 1;
                return;
            }
            if (e->pos.x >= 0x256)
                return;
            if (!paused) {
                paused = 1;
                hide_mouse_cursor();
                needs_redraw = 1;
                return;
            }
            if (target < 0)
                return;
            paused = 0;
            set_cursor_arrow();
            t = target;
            cost = system_distance(*current_system_ptr(), t) * 0x28;
            if (cost >= resource_pool_get())
                return;
            if (fleet_enter_system(0, t)) {
                if (t != *current_system_ptr())
                    play_sfx(0xF11, 1, NULL);
                resource_pool_spend(cost);
                *current_system_ptr() = t;
                *orbit_planet_ptr() = -1;
                system_set_flag(t, 2, 1);
                interface_set_mode(2);
            }
            target = -1;
            return;
        default:
            return;
        }
    case SC3_EV_REFRESH:
        if (e->key == 0x20) {
            /* the statistics two of the buttons read are rebuilt every two
             * seconds by the loop */
            galaxy_stats_refresh();
            needs_redraw = 1;
        }
        return;
    case SC3_EV_WIDGET:
        if (e->key != 3)
            return;
        switch (e->f8) {
        case 0:                          /* the clock: nothing here */
        case 6:
            return;
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:                          /* a filter checkbox */
            needs_redraw = 1;
            return;
        case 7:
            interface_set_mode(2);
            return;
        case 8:
            interface_set_mode(3);
            return;
        case 9:
            interface_set_mode(4);
            return;
        case 10:
            interface_set_mode(6);
            return;
        default:
            return;
        }
    default:
        return;
    }
}

/* --- the INI toggles (../src/galmap.c:107) -------------------------------
 * The original keeps the six checkbox states in LEGEND.INI through
 * `ini_get_fallback`/`ini_set`; the INI module is not ported yet, so the six
 * start on - which is what `galaxy_map_load_icons` leaves them at - and saving
 * does nothing.  The self test pins the "all on" state. */
/* --- ../src/galmap.c: the six filters of the map ---------------------------
 * `dat_0b2f14`..`dat_0b2f28` are the toggles and LEGEND.INI's `SECTOR=` line is
 * their home: the line stores the *inverse* (`0` = the filter is on), which is
 * why every read is `field == 0`.  The widget frames are the visible copy - a
 * checked box (frame 0) means on - so `apply` writes them out and `read` takes
 * them back, exactly as the original's two pairs. */
static int toggle[6];

void galaxy_map_load_toggles(void)
{
    int i;

    for (i = 0; i < 6; i++)
        toggle[i] = ini_get_fallback((char *)"SECTOR", i + 1, NULL, 0) == 0;
}

void galaxy_map_save_toggles(void)
{
    char buf[0x50];

    snprintf(buf, sizeof(buf), "SECTOR=%d %d %d %d %d %d\r\n",   /* 0x0A61B4 */
             toggle[0] == 0, toggle[1] == 0, toggle[2] == 0,
             toggle[3] == 0, toggle[4] == 0, toggle[5] == 0);
    ini_delete((char *)"SECTOR");
    ini_set(1, buf);
}

void galaxy_map_apply_toggles(void)
{
    int i;

    for (i = 0; i < 6; i++)
        widget1_set_frame(i, (short)toggle[i]);
}

void galaxy_map_read_toggles(void)
{
    int i;

    for (i = 0; i < 6; i++)
        toggle[i] = widget1_get_frame(i);
}

/* the port's own "no INI at all": every filter on (what a fresh copy shows) */
void galaxy_toggles_all_on(void)
{
    int i;

    for (i = 0; i < 6; i++)
        toggle[i] = 0;
}

int galaxy_toggle_value(int i)
{
    return (i >= 0 && i < 6) ? toggle[i] : -1;
}

