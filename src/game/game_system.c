/* The system screen - see game_system.h. */
#include "game_system.h"

#include "game_colony.h"
#include "game_draw.h"
#include "game_fleet.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"     /* interface_set_mode, SC3_EV_* */
#include "game_input.h"
#include "game_objects.h"
#include "game_orbit.h"     /* colony_actions_available */
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_uishade.h"
#include "game_video.h"
#include "game_world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the flags of a planet record the screen tests (`../src/planet.h`) */
#define SV_MOON     0x80
#define SV_EXPLORED 0x02

static struct system_planet *planet_view(short n)
{
    return (struct system_planet *)planet_get(n);
}

struct system_planet *system_planet_get(short n)
{
    return planet_view(n);
}

/* --- the tables of the image --------------------------------------------- */
static const unsigned *bg_table;        /* 0x0B32B8 */
static struct widget1 *button_templates; /* 0x0B3138 */
static const short *slot_offsets;       /* 0x0B32FC */
static const int *dot_colors;           /* 0x0B3310 */
static const unsigned char *fleet_colors;      /* 0x0B3304 */
static const unsigned char *fleet_colors_sel;  /* 0x0B3308 */
static const unsigned char *fleet_colors_mode; /* 0x0B330C: by sv_window_mode */
static const short *grid_x;             /* 0x0B30BE: the X of the 6x5 cells */
static const short *grid_y;             /* 0x0B30FA: the Y of them            */
static const short *ship_boxes;         /* 0x0B31D0: 29 x (x1,y1,x2,y2)      */
static const unsigned *ship_icon_ids;   /* 0x0B38B4: 29 x 0x14, +0: the picture */

int system_view_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    bg_table = (const unsigned *)sc3_data_at_n(data, SC3_SYSTEM_BG_VA,
                                               SC3_SYSTEM_BG_COUNT * sizeof(unsigned));
    button_templates = (struct widget1 *)sc3_data_at_n(data, SC3_SYSTEM_BUTTONS_VA,
                                                       SC3_SYSTEM_BUTTONS * 0x1E);
    slot_offsets = (const short *)sc3_data_at_n(data, SC3_SYSTEM_SLOTS_VA, 4 * sizeof(short));
    dot_colors = (const int *)sc3_data_at_n(data, SC3_RADAR_DOT_VA, 4 * sizeof(int));
    fleet_colors = (const unsigned char *)sc3_data_at_n(data, SC3_RADAR_FLEET_VA, 4);
    fleet_colors_sel = (const unsigned char *)sc3_data_at_n(data, SC3_RADAR_FLEET_SEL_VA, 4);
    fleet_colors_mode = (const unsigned char *)sc3_data_at_n(data, SC3_RADAR_FLEET_MODE_VA, 5);
    grid_x = (const short *)sc3_data_at_n(data, SC3_SHIP_GRID_X_VA, 30 * sizeof(short));
    grid_y = (const short *)sc3_data_at_n(data, SC3_SHIP_GRID_Y_VA, 30 * sizeof(short));
    ship_boxes = (const short *)sc3_data_at_n(data, SC3_SHIP_BOX_VA,
                                              SC3_SHIP_ICON_COUNT * 4 * sizeof(short));
    ship_icon_ids = (const unsigned *)sc3_data_at_n(data, SC3_SHIP_ICONS_VA,
                                                    SC3_SHIP_ICON_COUNT * 0x14);
    if (bg_table == NULL || button_templates == NULL || slot_offsets == NULL
            || dot_colors == NULL || fleet_colors == NULL || fleet_colors_sel == NULL
            || fleet_colors_mode == NULL
            || grid_x == NULL || grid_y == NULL || ship_boxes == NULL
            || ship_icon_ids == NULL) {
        bg_table = NULL;
        button_templates = NULL;
        slot_offsets = NULL;
        dot_colors = NULL;
        fleet_colors = NULL;
        fleet_colors_sel = NULL;
        fleet_colors_mode = NULL;
        grid_x = NULL;
        grid_y = NULL;
        ship_boxes = NULL;
        ship_icon_ids = NULL;
        return -1;
    }
    return 0;
}

int system_view_world_ready(void)
{
    return bg_table != NULL;
}

/* --- the state of the screen (0xE2xxx in the original) -------------------- */
static struct sprite planet_frames[32];   /* 0xE2000: the turning planet      */
static short planet_frames_for = -1;      /* 0x0B30B4: the planet they show   */
static int planet_frame;                  /* 0x0B30B8                         */
static int planet_frame_time;             /* 0x0B32F8: when the frame changed */

static short sv_first = 0;                /* 0xE2816 */
static short sv_last = 0;                 /* 0xE2810 */
static short sv_hover = -1;               /* 0xE280E */
static short sv_cursor_x, sv_cursor_y;    /* 0xE280C, 0xE280A */
static char sv_block_buttons;             /* 0x0E281F: ignore them until release */
static int sv_margin;                     /* 0xE2444: the left edge of the planets */
static char *sv_system_name;              /* 0xE243C */
static int sv_window_fleet = -1;          /* 0xE23..: the fleet window's fleet */
static unsigned char sv_window_mode;      /* 0 no fleet, 2 own, 4 foreign       */
static int fleet_column_count;            /* 0xE1E..: the columns of the window */
static int column_race[0x3A];             /* 0x0E1F18 */
static int column_count[0x3A];            /* 0x0E1E30 */
static int column_kind[0x3A];             /* 0x0E1D48: 1 = an escort */
static struct ship *fleet_grid[6][5];     /* 0xE1CD0: the 6x5 cells */
static unsigned char fleet_grid_selected[6][5];   /* 0xE2484 */
static unsigned char fleet_grid_marked[6][5];     /* 0xE2466: the marquee's hits */
static struct sprite ship_icons[SC3_SHIP_ICON_COUNT];   /* 0xE24A4 */
static int ship_icons_loaded;

/* the orbits of the system: 0xE23D8 (the planet), 0xE2408 (its last moon) and
 * 0xE23FC (how many) */
static int sv_orbits;                     /* -1 until built */
static short sv_orbit_planet[64];
static short sv_orbit_last[64];

short *system_view_hover_ptr(void)
{
    return &sv_hover;
}

short *system_view_cursor_x_ptr(void)
{
    return &sv_cursor_x;
}

short *system_view_cursor_y_ptr(void)
{
    return &sv_cursor_y;
}

int system_view_visible_count(void)
{
    return sv_orbits;
}

short system_view_visible_planet(int i)
{
    if (i < 0 || i >= sv_orbits)
        return -1;
    return sv_orbit_planet[i];
}

short system_view_first_planet(void)
{
    return sv_first;
}

short system_view_last_planet(void)
{
    return sv_last;
}

int system_view_margin(void)
{
    return sv_margin;
}

/* The fleet of the fleet window (0xE23..).  The window itself is not ported yet,
 * so it stays -1 - and `radar_draw_fleet` then draws every marker unselected,
 * which is what the original does with no fleet picked. */
int *sv_window_fleet_ptr(void)
{
    return &sv_window_fleet;
}

/* --- ../src/fltcols.c: fleet_build_race_columns --------------------------
 * The columns of the window: one per (race, escort) pair, the biggest first. */
static void fleet_build_race_columns(struct fleet *f)
{
    int cnt[0x3A];
    char avail[0x3A];
    int i, best = 0, bi = 0;
    struct ship *s;
    char done;

    for (i = 0; i < 0x3A; i++) {
        cnt[i] = 0;
        avail[i] = 1;
    }
    for (s = f->ships; s != NULL; s = s->next)
        cnt[(s->kind ? 0x1D : 0) + s->type]++;
    fleet_column_count = 0;
    do {
        done = 1;
        best = 0;
        for (i = 0; i < 0x3A; i++) {
            if (cnt[i] && avail[i] && best < cnt[i]) {
                best = cnt[i];
                bi = i;
            }
        }
        if (best) {
            done = 0;
            avail[bi] = 0;
            column_race[fleet_column_count] = bi % 0x1D;
            column_kind[fleet_column_count] = bi >= 0x1D;
            column_count[fleet_column_count] = best;
            fleet_column_count++;
        }
    } while (!done);
}

/* --- ../src/fltslot.c: fleet_grid_find_slot -----------------------------
 * The first row that gives column COL enough empty rows for its ships. */
static int fleet_grid_find_slot(int col)
{
    int used[6];
    int rows;
    int r, j, k, start, end, res;

    rows = (column_count[col] - 1) / 5 + 1;
    for (r = 0; r < 6; r++) {
        used[r] = 0;
        for (j = 0; j < 5; j++) {
            if (fleet_grid[r][j] != NULL) {
                used[r] = 1;
                break;
            }
        }
    }
    for (start = 0, end = rows - 1; start < 6; start++, end++) {
        res = -1;
        if (end <= 6) {
            res = start;
            for (k = start; k <= end; k++) {
                if (used[k] != 0) {
                    res = -1;
                    break;
                }
            }
        }
        if (res != -1)
            break;
    }
    return res;
}

/* --- ../src/svgrid.c: fleet_grid_find_row -------------------------------
 * A row with exactly (mode 1) or at least (mode 2) as many free cells at its
 * end as the column needs. */
static int fleet_grid_find_row(int col, int mode)
{
    int found, need, r, j, the_free;

    found = -1;
    need = column_count[col];
    for (r = 0; r < 6; r++) {
        the_free = 0;
        for (j = 4; j >= 0; j--) {
            if (fleet_grid[r][j] != NULL)
                break;
            the_free++;
        }
        if ((mode == 1 && the_free == need) || (mode == 2 && the_free >= need)) {
            found = r;
            break;
        }
    }
    return found;
}

/* --- ../src/svgrid2.c: fleet_grid_clear -------------------------------- */
static void fleet_grid_clear(char all)
{
    int r, j;

    if (all) {
        sv_window_mode = 0;
        sv_window_fleet = -1;
    }
    for (r = 0; r < 6; r++)
        for (j = 0; j < 5; j++) {
            fleet_grid[r][j] = NULL;
            fleet_grid_marked[r][j] = 0;
            fleet_grid_selected[r][j] = 0;
        }
}

static void fleet_grid_clear_selection(void)
{
    int r, j;

    for (r = 0; r < 6; r++)
        for (j = 0; j < 5; j++)
            fleet_grid_selected[r][j] = 0;
}

/* some ships of the grid are selected and some are not (the split/merge rule) */
static char fleet_grid_partial_selection(void)
{
    int r, j, sel = 0, unsel = 0;

    for (r = 0; r < 6; r++)
        for (j = 0; j < 5; j++) {
            if (fleet_grid[r][j] != NULL) {
                if (fleet_grid_selected[r][j])
                    sel++;
                else
                    unsel++;
            }
        }
    return sel && unsel;
}

/* --- ../src/sysview2.c: system_view_rebuild_fleet_grid ------------------
 * The ships of the window's fleet in the 6x5 cells, one column (race and kind)
 * after another. */
static void system_view_rebuild_fleet_grid(void)
{
    signed char cell_row[64], cell_col[64];
    struct ship *ships;
    struct ship *s;
    struct fleet *f;
    int c, row, j, n, k;

    fleet_grid_clear((char)0);
    f = fleet_get(sv_window_fleet);
    if (f == NULL) {
        sv_window_fleet = -1;
        sv_window_mode = 0;
        return;
    }
    fleet_build_race_columns(f);
    ships = f->ships;
    for (c = 0; c < fleet_column_count; c++) {
        row = fleet_grid_find_slot(c);
        if (row != -1) {
            j = 0;
            for (s = ships; s != NULL; s = s->next) {
                if (s->type == (signed char)column_race[c] && (int)s->kind == column_kind[c]) {
                    fleet_grid[row][j] = s;
                    j++;
                    if (j >= 5) {
                        row++;
                        j = 0;
                    }
                    if (row >= 6)
                        break;          /* the original runs on into the next row */
                }
            }
        } else if ((row = fleet_grid_find_row(c, 1)) != -1
                   || (row = fleet_grid_find_row(c, 2)) != -1) {
            j = 4;
            for (s = ships; s != NULL; s = s->next) {
                if (s->type == (signed char)column_race[c] && (int)s->kind == column_kind[c]) {
                    if (j >= 0)
                        fleet_grid[row][j] = s;
                    j--;
                }
            }
        } else {
            n = 0;
            for (row = 0; row < 6; row++)
                for (j = 0; j < 5; j++) {
                    if (fleet_grid[row][j] == NULL) {
                        cell_col[n] = (signed char)j;
                        cell_row[n] = (signed char)row;
                        n++;
                    }
                }
            k = 0;
            for (s = ships; s != NULL; s = s->next) {
                if (s->type == (signed char)column_race[c] && (int)s->kind == column_kind[c]
                        && k < n) {
                    fleet_grid[(int)cell_row[k]][(int)cell_col[k]] = s;
                    k++;
                }
            }
        }
    }
}

/* --- ../src/sysview.c: the hull pictures of the window ------------------ */
void system_view_load_sprites(void)
{
    int i;

    /* `../src/sysview.c:66-68` initialises the 32 turning frames *first*:
     *
     *     for (i = 0; i < 32; i++) dat_0e2000[i] = sprite_init();
     *
     * and that is the only place that gives them a sprite's magic.  The port left
     * the loop out, and a zeroed `struct sprite` is not a sprite: `load_sprite`
     * refuses it on the magic check, so every frame of `system_view_load_planet_frames`
     * failed silently and the planet under the fleet never turned - the screen drew
     * the *static* picture (`get_cached_picture(pl->pic)`) instead, which is why
     * everything else about the planet looked right.  A frame that is in use is
     * left alone: `system_view_load_planet_frames(-1)` frees them on close. */
    for (i = 0; i < 32; i++)
        if (!planet_frames[i].used)
            planet_frames[i] = sprite_init();
    if (ship_icons_loaded)
        return;
    for (i = 0; i < SC3_SHIP_ICON_COUNT; i++) {
        ship_icons[i] = sprite_init();
        /* The table at 0x0B38B4 is **29 records of 0x14 bytes** and the hull's
         * picture id is the *first* dword of a record (`../src/sysview.c:6-9`,
         * `:76`; `disasm.py 0x20FF0` shows `add ecx, 0x14` and the load from
         * `[edx + dat_0b38b4]`).  The port indexed it as a plain dword array, so
         * records 5k showed ship k's hull, 18 slots drew STAR200 tiles from
         * another pack and six drew nothing - the "wrong ship icons" on the
         * system screen. */
        load_sprite(&ship_icons[i], ship_icon_ids[i * 5]);
    }
    ship_icons_loaded = 1;
}

void system_view_free_ship_sprites(void)
{
    int i;

    for (i = 0; i < SC3_SHIP_ICON_COUNT; i++)
        sprite_free(&ship_icons[i]);
    ship_icons_loaded = 0;
}

/* --- ../src/svpick2.c: system_view_draw_fleet_window -------------------
 * The ships of the window's fleet in their cells, with the crew of the player's
 * ships and a frame around the selected ones. */
void system_view_draw_fleet_window(void)
{
    struct fleet *f;
    struct ship *s;
    char buf[8];
    signed char t;
    int r, j, x, y;

    draw_begin();
    set_color(0x3F);
    fill_rect(2, 0xF0, 0xEF, 0x255, 0x1DF);
    draw_sprite(get_cached_picture(0x1900001, 1));
    f = fleet_get(sv_window_fleet);
    if (f != NULL) {
        load_font(2);
        set_color(0xE);
        for (r = 0; r < 6; r++)
            for (j = 0; j < 5; j++) {
                s = fleet_grid[r][j];
                if (s == NULL)
                    continue;
                t = s->type;
                if (t < 0 || t >= SC3_SHIP_ICON_COUNT)
                    continue;
                x = grid_x[r * 5 + j];
                y = grid_y[r * 5 + j];
                if (t == (signed char)0x15)
                    draw_sprite_at(&ship_icons[t], (short)x, (short)(y + 20));
                else
                    draw_sprite_at(&ship_icons[t], (short)x, (short)y);
                if (!f->side) {
                    /* "%d%s" with " U" when the hull is upgraded (`+3`); the
                     * strings are the image's (0x0A6224, an empty string) */
                    sprintf(buf, "%d%s", (int)s->crew, s->kind ? " U" : "");
                    sub_015b10(ship_boxes[t * 4 + 2] + x - 2 - text_width((unsigned char *)buf),
                               ship_boxes[t * 4 + 3] + y - 5, 0xE, (unsigned char *)buf);
                }
                if (fleet_grid_selected[r][j])
                    fill_rect(4, ship_boxes[t * 4 + 0] + x - 1, ship_boxes[t * 4 + 1] + y - 1,
                              ship_boxes[t * 4 + 2] + x + 1, ship_boxes[t * 4 + 3] + y + 1);
            }
    }
    /* the marquee's dashed frame: the drag logic of `system_view_marquee` is
     * the caller, and the three drawers below are ported (../src/svdraw6.c,
     * svdraw7.c) */
    draw_end();
}

/* --- for the test ------------------------------------------------------- */
int system_view_column_count(void)
{
    return fleet_column_count;
}

int system_view_grid_ships(void)
{
    int r, j, n = 0;

    for (r = 0; r < 6; r++)
        for (j = 0; j < 5; j++)
            if (fleet_grid[r][j] != NULL)
                n++;
    return n;
}

int system_view_window_mode(void)
{
    return sv_window_mode;
}

/* --- ../src/svbox.c: planet_screen_box ----------------------------------- */
/* the square around a planet: its half-size plus one, the hit test and the
 * corner marks of the orbit/hover marker */
static void planet_screen_box(struct system_planet *p, short *x1, short *y1, short *x2, short *y2)
{
    int r = p->r + 1;

    *x1 = (short)(p->x - r);
    *y1 = (short)(p->y - r);
    *x2 = (short)(p->x + r);
    *y2 = (short)(p->y + r);
}

/* --- ../src/sysview2.c: system_view_load_planet_frames ------------------- */
/* the 32 frames of the turning planet P (-1 = none) */
void system_view_load_planet_frames(short p)
{
    unsigned i;
    struct system_planet *pl;

    if (p == planet_frames_for)
        return;
    if (planet_frames_for != -1)
        for (i = 0; i < 32; i++)
            sprite_free(&planet_frames[i]);
    if (p != -1) {
        pl = planet_view(p);
        for (i = 0; i < 32 && pl != NULL; i++)
            load_sprite(&planet_frames[i], pl->pic + i);
    }
    planet_frames_for = p;
    planet_frame = 0;
}

/* PORT-ONLY: the two halves of the turning planet, for the test - which picture
 * each loaded frame holds, and which one is being drawn. */
unsigned system_view_planet_frame_id(int i)
{
    if (i < 0 || i >= 32 || !planet_frames[i].used)
        return 0;
    return planet_frames[i].id;
}

int system_view_planet_frame_index(void)
{
    return planet_frame;
}

/* --- ../src/svdraw2.c: planet_draw_orbit_marker -------------------------- */
void planet_draw_orbit_marker(short n, short color)
{
    struct system_planet *p;
    short x1, y1, x2, y2;
    int q;

    p = planet_view(n);
    if (p == NULL)
        return;
    planet_screen_box(p, &x1, &y1, &x2, &y2);
    q = (y2 - y1 + 1) / 4;
    set_color(color);
    draw_line(x1, (short)(y1 + q), x1, y1);
    line_to((short)(x1 + q), y1);
    draw_line(x2, (short)(y1 + q), x2, y1);
    line_to((short)(x2 - q), y1);
    draw_line(x2, (short)(y2 - q), x2, y2);
    line_to((short)(x2 - q), y2);
    draw_line(x1, (short)(y2 - q), x1, y2);
    line_to((short)(q + x1), y2);
}

/* --- ../src/svdraw2.c: system_view_draw_planet_tooltip (0x1A240) --------
 * The description of planet `planet` at (x, y) - "MOON"/"PLANET" and the name,
 * the colony's share, "DIG" (a dig site found) or "ANOMALY" (one not found
 * yet), then resources, the temperature range and the four gases in two
 * columns.  A negative x means "left of the planet", and a box that would leave
 * the text column is pulled back to 0x1A1.
 *
 * Two places read a record the port keeps under another name:
 *  - the gas values are the four bytes at +0x18, which the port's
 *    `struct system_planet` calls `seed` (the original's `struct sv_planet`
 *    names them `oxygen`, `nitrogen`, `ammonia`, `methane`); the offsets are
 *    read as bytes, so the bytes are the same;
 *  - the colony's share is at +0x38, which is `rate[0]` of the port's
 *    `struct colony` (the original names that byte `percent`).
 * The four flags are bits of the same word: 0x10 colony, 0x20 dig site,
 * 0x80 moon. */
void system_view_draw_planet_tooltip(int x, int y, short planet)
{
    char buf[0x50];
    struct system_planet *pl;
    const unsigned char *gas;
    int lh;
    int x2, y2, y3;
    int tx;
    int yy;
    int x3;
    short d;
    char *s;

    if (planet < 0)
        return;
    pl = planet_view(planet);
    if (pl == NULL)
        return;
    gas = (const unsigned char *)&pl->seed;
    if (x < 0)
        x = (int)pl->x - pl->r;
    tx = x;
    if (x + 0xB4 > 0x255)
        tx = 0x1A1;
    load_font(2);
    lh = cursor_h + 2;
    yy = y;
    x2 = tx;
    snprintf(buf, sizeof buf, "%s %s", (pl->flags & 0x80) ? "MOON" : "PLANET",
             planet_format_name(planet));
    draw_text_shadowed(0xA, x2, yy, (unsigned char *)buf);
    yy += lh;
    x2 = tx;
    y2 = yy;
    if (pl->flags & 0x10) {                     /* a colony is there */
        struct colony *c = colony_find(planet);

        if (c != NULL) {
            snprintf(buf, sizeof buf, "COLONY %d%%", (int)c->rate[0]);
            draw_text_shadowed(0xE, tx, yy, (unsigned char *)buf);
        }
        x2 = tx + 0x5C;
        yy += lh;
    }
    y3 = y2 + lh;
    if (pl->flags & 0x20) {                     /* a dig site that was found */
        s = (char *)"DIG";
    } else {
        d = (short)digsite_find_by_planet(planet);
        if (d < 0 || digsite_test_flag(d, 1))
            goto skip;
        s = (char *)"ANOMALY";                  /* one that was not */
    }
    draw_text_shadowed(0xE, x2, y2, (unsigned char *)s);
    yy = y3;
skip:
    snprintf(buf, sizeof buf, "RESOURCES:   %9d", pl->mass);
    draw_text_shadowed(0xA, tx, yy, (unsigned char *)buf);
    yy += lh;
    snprintf(buf, sizeof buf, "TEMPERATURE: %3d - %3d", pl->temp_min, pl->temp_max);
    draw_text_shadowed(0xA, tx, yy, (unsigned char *)buf);
    yy += lh;
    snprintf(buf, sizeof buf, "OXYGEN:            %3d", (int)gas[0]);
    draw_text_shadowed(0xA, tx, yy, (unsigned char *)buf);
    x3 = tx + 0x5C;
    snprintf(buf, sizeof buf, "NITROGEN:          %3d", (int)gas[1]);
    draw_text_shadowed(0xA, x3, yy, (unsigned char *)buf);
    yy += lh;
    snprintf(buf, sizeof buf, "AMMONIA:           %3d", (int)gas[2]);
    draw_text_shadowed(0xA, tx, yy, (unsigned char *)buf);
    snprintf(buf, sizeof buf, "METHANE:           %3d", (int)gas[3]);
    draw_text_shadowed(0xA, x3, yy, (unsigned char *)buf);
}

/* --- ../src/svdraw3.c --------------------------------------------------- */

/* the planets' area, left of the label column */
void system_view_clear_planet_area(void)
{
    set_color(0);
    fill_rect(2, sv_margin, 0, 0x255, SC3_SYSTEM_PLANET_AREA);
}

/* the planet the fleet is standing at turns: the frame changes every 60 ticks */
void planet_draw_orbit_anim(void)
{
    draw_sprite(&planet_frames[planet_frame]);
    if (get_ticks() - planet_frame_time > 60) {
        planet_frame_time = get_ticks();
        planet_frame = (planet_frame + 1) % 32;
    }
    planet_draw_orbit_marker(*orbit_planet_ptr(), 2);
}

void system_view_draw_planets(void)
{
    short p;
    struct system_planet *pl;

    system_view_load_planet_frames(*orbit_planet_ptr());
    for (p = sv_first; p <= sv_last; p++) {
        pl = planet_view(p);
        if (pl == NULL)
            continue;
        push_draw_origin(pl->x - pl->r, pl->y - pl->r);
        if (p == *orbit_planet_ptr())
            planet_draw_orbit_anim();
        else
            draw_sprite(get_cached_picture(pl->pic, 1));
        pop_draw_origin();
    }
}

/* the fleets at each planet on the radar: a column per side, 8 pixels apart */
void system_view_layout_fleets(void)
{
    short xs[4], idx[4], ys[4];
    short p;
    int k, f, n, side;
    struct system_planet *pl;
    struct fleet *fl;

    for (p = sv_first; p <= sv_last; p++) {
        pl = planet_view(p);
        if (pl == NULL)
            continue;
        for (k = 0; k < 4; k++) {
            idx[k] = -1;
            xs[k] = (short)(pl->rx + slot_offsets[k]);
            ys[k] = (short)(pl->ry + 4);
        }
        f = -1;
        n = 0;
        while ((f = fleet_find_next_by_planet(p, f)) > -1) {
            fl = fleet_get(f);
            if (fl == NULL)
                continue;
            side = fl->side;
            if (side < 0)
                continue;
            if (side > 3)
                side = 3;
            if (idx[side] == -1)
                idx[side] = (short)n++;
            k = idx[side];
            if (k < 0 || k > 3)
                continue;
            fl->x = xs[k] << 16;
            fl->y = ys[k] << 16;
            ys[k] = (short)(ys[k] + 8);
        }
    }
}

/* --- ../src/svradar.c: radar_draw_fleet --------------------------------- */
/* the marker of a fleet: a 5x5 plus, a leader line, the "C"/"U" tag and the
 * number of ships, all in the colour of its side */
void radar_draw_fleet(int n, int x, int y, signed char side, int count)
{
    int color;

    if (side < 0 || side > 3)
        side = 0;
    if (n != sv_window_fleet)
        color = fleet_colors[side];
    else if (side)
        color = fleet_colors_sel[side];
    else    /* ../src/svradar.c:81: `dat_0b330c[sv_window_mode]` - 0x0E for an own
             * fleet the window commands (mode 2), not the side table's 0x0A */
        color = fleet_colors_mode[sv_window_mode <= 4 ? sv_window_mode : 0];
    if (x < 0 || x > 0xEC || y < 0xEF || y > 0x1DF)
        return;
    set_color((short)color);
    draw_line((short)(x - 2), (short)y, (short)(x + 2), (short)y);
    draw_line((short)x, (short)(y - 2), (short)x, (short)(y + 2));
    draw_line((short)(x + 2), (short)(y + 2), (short)(x + 4), (short)(y + 4));
    line_to((short)(x + 7), (short)(y + 4));
    if (n == 0)
        sub_015b10(x + 4, y - 2, color, (unsigned char *)"C");
    else if (fleet_test_flag(n, 0x20))
        sub_015b10(x + 4, y - 2, color, (unsigned char *)"U");
    sub_015b10(x + 5, y, color, (unsigned char *)" ");
    sub_015b40(count);
}

/* --- ../src/svdraw4.c: radar_draw_fleets -------------------------------- */
/* every fleet of the current system, laid out at its planet */
void radar_draw_fleets(void)
{
    int i;
    struct fleet *f;
    short x, y;

    system_view_layout_fleets();
    load_font(2);
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && f->system == *current_system_ptr()) {
            x = (short)((f->x >> 16) + SC3_SYSTEM_RADAR_X);
            y = (short)((f->y >> 16) + SC3_SYSTEM_RADAR_Y);
            radar_draw_fleet(i, x, y, f->side, (int)f->count);
            race_set_flag((signed char)fleet_get_ship_race(i), 1, 1);
        }
    }
}

/* --- the decompiled system_view_draw_radar (0x22E40) -------------------- */
/* the radar window: one circle per orbit, one dot per planet, coloured by the
 * class of the colony (or the race of the dig site), then the fleets */
void system_view_draw_radar(void)
{
    int i;
    short p;
    struct system_planet *pl;
    struct colony *c;
    struct digsite *ds;
    int cls;
    int d;

    set_color(0x3F);
    fill_rect(2, 0, 0xEF, 0xEC, 0x1DF);
    for (i = 0; i < sv_orbits; i++) {
        pl = planet_view(sv_orbit_planet[i]);
        if (pl != NULL)
            draw_circle(1, SC3_SYSTEM_RADAR_X, SC3_SYSTEM_RADAR_Y, pl->orbit, 1, 1);
    }
    for (i = 0; i < sv_orbits; i++) {
        cls = 3;                            /* no colony: grey */
        for (p = sv_orbit_planet[i]; p <= sv_orbit_last[i]; p++) {
            c = colony_find(p);
            if (c != NULL) {
                cls = c->side;
                break;
            }
            d = digsite_find_by_planet(p);
            ds = digsite_get((short)d);
            if (ds != NULL && digsite_test_flag((short)d, 2)) {
                cls = ds->f13;
                break;
            }
        }
        if (cls < 0 || cls > 3)
            cls = 3;
        pl = planet_view(sv_orbit_planet[i]);
        if (pl != NULL)
            draw_circle(2, pl->rx + SC3_SYSTEM_RADAR_X, pl->ry + SC3_SYSTEM_RADAR_Y, 3,
                        dot_colors[cls], dot_colors[cls] & 0xFF);
    }
    radar_draw_fleets();
}

/* --- the decompiled system_view_draw_planet_labels (0x22450) ------------- */
/* the names in the left column, with a callout line from each explored planet;
 * a moon does not get a label of its own but does move the column left */
void system_view_draw_planet_labels(void)
{
    short p;
    struct system_planet *pl;
    int label_x = 0;
    int moons = 0;
    int x, y;
    char buf[80];
    struct colony *c;

    load_font(2);
    for (p = sv_first; p <= sv_last; p++) {
        pl = planet_view(p);
        if (pl == NULL)
            continue;
        if (!(pl->flags & SV_MOON)) {
            label_x = (pl->x - pl->r) - 4;
            moons = 0;
        } else {
            moons++;
            if ((pl->x - pl->r) - 4 < label_x)
                label_x = (pl->x - pl->r) - 4;
        }
        x = pl->x;
        y = pl->y;
        if (!(pl->flags & SV_EXPLORED))
            continue;
        c = colony_find(p);
        if (pl->name == NULL && c == NULL)
            continue;
        set_color(0xF);
        move_to((short)(x - pl->r - 2), (short)y);
        line_to((short)(label_x + moons * -2), (short)y);
        line_to((short)(label_x + moons * -2), (short)(0x2A - moons * cursor_h));
        line_to((short)(label_x + 8), (short)(0x2A - moons * cursor_h));
        if (pl->name == NULL)
            sprintf(buf, "%s Colony", race_name(c->race) != NULL
                                       ? race_name(c->race) : "?");
        else
            sprintf(buf, "%s", planet_format_name(p));
        sub_015b10(label_x + 10, 0x28 - moons * cursor_h, 0xF, (unsigned char *)buf);
    }
    load_font(1);
    sub_015b10(0x252 - text_width((unsigned char *)sv_system_name), 3, 0xF,
               (unsigned char *)sv_system_name);
}

/* --- ../src/svdraw5.c: system_view_draw_hover --------------------------- */
/* the corner marks of the planet under the mouse, and (when the screens module
 * is ported) its description */
void system_view_draw_hover(void)
{
    if (sv_hover >= 0) {
        planet_draw_orbit_marker(sv_hover, 0xA);
        if (!planet_test_flag(sv_hover, 0x301))
            system_view_draw_planet_tooltip(-1, 0xB6, sv_hover);
    }
}

/* --- the decompiled system_view_build_planet_list (0x210B0) ------------- */
/* the orbits of the system: a planet and the moons after it share one circle */
void system_view_build_planet_list(void)
{
    short p;
    struct system_planet *pl;

    sv_orbits = -1;
    for (p = sv_first; p <= sv_last; p++) {
        pl = planet_view(p);
        if (pl == NULL)
            continue;
        if (!(pl->flags & SV_MOON)) {
            sv_orbits++;
            if (sv_orbits >= (int)(sizeof(sv_orbit_planet) / sizeof(sv_orbit_planet[0])))
                break;
            sv_orbit_planet[sv_orbits] = p;
            sv_orbit_last[sv_orbits] = p;
        } else if (sv_orbits >= 0) {
            sv_orbit_last[sv_orbits] = p;
        }
        get_cached_picture(pl->pic, 1);      /* the original warms the cache here */
    }
    sv_orbits++;
}

/* --- ../src/svdraw.c: system_view_draw_background ---------------------- */
void system_view_draw_background(void)
{
    if (system_test_flag(*current_system_ptr(), 0x80))
        return;
    if (system_test_flag(*current_system_ptr(), 0x20))
        draw_sprite(get_cached_picture(0x190002D, 1));
    else
        draw_sprite(get_cached_picture(bg_table[(int)*current_system_ptr() & 0xF], 1));
}

/* --- ../src/sysview2.c: open, close ------------------------------------ */
void system_view_open(void)
{
    struct system_planet *pl;

    if (button_templates != NULL)
        widget1_add_n(button_templates, SC3_SYSTEM_BUTTONS);
    widget1_set_flags(0, 2, (char)!system_is_navigable());
    sv_system_name = (char *)system_name(*current_system_ptr());
    sv_first = (short)system_get_first_planet(*current_system_ptr());
    sv_last = (short)(system_get_planet_count(*current_system_ptr()) + sv_first - 1);
    pl = planet_view(sv_first);
    /* `../src/sysview2.c:86-87` is `r = pl->r1 - pl->r2; dat_0e2444 = r - 2` on the
     * system's **first** planet, and in that file's struct `r1` is `+0x1C` and
     * `r2` is `+0x20` - this module's `x` and `r`.  So the margin is the left
     * edge of the first planet's box: the planet area is cleared from there to
     * the right edge, and everything left of it (the system's sun, drawn by the
     * background picture) has to survive.  The port computed `pl->r - pl->rx`
     * instead - a radius minus a *radar* coordinate, which for Helios's first
     * planet is 14 - 11 - 2 = **1** where the original's is 79 - 14 - 2 = **63** -
     * so the clear filled over the sun and the player saw a black rectangle
     * where the sun should be. */
    sv_margin = (pl != NULL ? pl->x - pl->r : 0) - 2;
    /* `../src/sysview2.c:101` (`dat_0e281f = 1`): the screen ignores the mouse
     * buttons until they have been seen up once (`system_view_mouse_state`,
     * `../src/svpick.c:50-54`).  The screen is entered *by a click* - the
     * galaxy map's second click on a star flies the fleet there, a panel button
     * of another screen - and that button is still down on the first frames.
     * Without the latch the port took it as a fresh left click at that
     * position: on the fleet window it started a drag and its release toggled
     * a cell (`sv_grid_row/col`, the first ship when nothing was under it), so
     * a ship of the command fleet came up selected after an arrival and the
     * next planet click sent that ship there alone, the rest of the fleet split
     * off and staying behind (round 4, bug 7); on the planet view it sent the
     * command fleet to the planet under the pointer, on the empty radar it
     * de-activated the fleet. */
    sv_block_buttons = 1;
    sv_hover = -1;
    sv_window_mode = 2;                      /* an own fleet is active */
    sv_window_fleet = 0;                     /* the command fleet        */
    system_view_load_sprites();
    system_view_rebuild_fleet_grid();
    system_view_build_planet_list();
    read_picture_header(0x1910000);          /* the screen's palette */
    system_view_redraw();
}

void system_view_close(void)
{
    system_view_load_planet_frames(-1);
    sv_hover = -1;
    gui_shutdown();
}

/* --- the decompiled system_view_pick_planet (0x21C40) ------------------ */
/* the planet of the view under the cursor: |dx|, |dy| <= its half-size */
void system_view_pick_planet(void)
{
    short p;
    int dx, dy;
    struct system_planet *pl;

    for (p = sv_first; p <= sv_last; p++) {
        pl = planet_view(p);
        if (pl == NULL)
            continue;
        dx = sv_cursor_x - pl->x;
        dy = sv_cursor_y - pl->y;
        if (dx < 0)
            dx = -dx;
        if (dy < 0)
            dy = -dy;
        if (dx <= pl->r && dy <= pl->r) {
            sv_hover = p;
            return;
        }
    }
}

/* --- ../src/svradpl.c: system_view_pick_radar_planet ------------------- */
/* the planet of the radar under the cursor (a 7x7 square around its dot) */
int system_view_pick_radar_planet(void)
{
    int mx;
    int my;
    int i;
    int dx, dy;
    struct system_planet *pl;

    mx = sv_cursor_x - SC3_SYSTEM_RADAR_X;
    my = sv_cursor_y - SC3_SYSTEM_RADAR_Y;
    for (i = 0; i < sv_orbits; i++) {
        pl = planet_view(sv_orbit_planet[i]);
        if (pl == NULL)
            continue;
        dx = mx - pl->rx;
        dy = my - pl->ry;
        if (dx < 0)
            dx = -dx;
        if (dy < 0)
            dy = -dy;
        if (dx <= 3 && dy <= 3) {
            sv_hover = sv_orbit_planet[i];
            return i;
        }
    }
    return -1;
}

/* ==========================================================================
 * The interaction of the screen: ../src/svpick.c (the mouse state and the
 * marquee), svpick2.c (the click, the sounds and the window refresh),
 * svradar2.c (the events) and svgrid2.c (the grid's selection helpers).
 *
 * The state below is the image's block at 0x0E23C0-0x0E2820, one variable per
 * address so the logic can be read against ../src line for line.
 * ========================================================================== */
static short sv_mouse_prev;             /* 0x0B31CE: the buttons last frame   */
/* sv_block_buttons (0x0E281F) is above, with the screen's state: the screen's
 * opening sets it */
static char sv_click_left;              /* 0x0E281C */
static char sv_click_right;             /* 0x0E2819 */
static char sv_release_left;            /* 0x0E2818 */
static char sv_release_right;           /* 0x0E281B */
static char sv_drag_mode;               /* 0x0E281A: a drag rectangle is live  */
static char sv_prev_marquee;            /* 0x0E281D: the marquee state of the
                                         *           last system_view_refresh  */
static char sv_drag_allowed;            /* the drag may start on this cell    */
static char sv_marquee_active;
static short sv_drag_x, sv_drag_y;      /* where the drag started             */
static int sv_radar_fleet = -1;
static int sv_radar_planet = -1;
static int sv_marquee_x1, sv_marquee_y1;    /* 0x0E23C0/C4: its far corner   */
static int sv_marquee_x0, sv_marquee_y0;    /* 0x0E23C8/CC: its near corner  */
static int sv_grid_col, sv_grid_row;        /* 0x0E23D0/D4: the cell of a drag */
static short sv_last_hover = -1;            /* 0x0E2812 */
static short sv_last_orbit_planet = -1;     /* 0x0E2814 */
static int sv_last_fleet = -1;              /* 0x0E2438 */
static int sv_sfx_on;                       /* the radar's warning tone      */

/* 0x219E0: read the mouse and turn the button edges into four flags.  The
 * `sv_block_buttons` latch swallows a click whose release the screen has not
 * seen yet (a dialogue closed under the mouse). */
void system_view_mouse_state(void)
{
    short b;

    sv_click_left = 0;
    sv_release_left = 0;
    sv_click_right = 0;
    sv_release_right = 0;
    b = (short)mouse_get_state(&sv_cursor_x, &sv_cursor_y);
    if (sv_block_buttons) {
        if (!b)
            sv_block_buttons = 0;
        b = 0;
    }
    if (b != sv_mouse_prev) {
        if (b == (short)1)
            sv_click_left = 1;
        else if (b == (short)2)
            sv_click_right = 1;
        if (sv_mouse_prev == (short)1)
            sv_release_left = 1;
        else if (sv_mouse_prev == (short)2)
            sv_release_right = 1;
    }
    sv_mouse_prev = b;
}

/* 0x21A80: the cells inside the rectangle dragged from (sv_drag_x, sv_drag_y)
 * to the mouse are marked, and its frame is the box around them. */
void system_view_marquee(void)
{
    int r, j, x, y, x1, x2, y1, y2;
    char first;

    first = 1;
    if (!(sv_drag_allowed && sv_drag_mode))
        return;
    if (sv_cursor_x < sv_drag_x) {
        x1 = sv_cursor_x;
        x2 = sv_drag_x;
    } else {
        x1 = sv_drag_x;
        x2 = sv_cursor_x;
    }
    if (sv_cursor_y < sv_drag_y) {
        y1 = sv_cursor_y;
        y2 = sv_drag_y;
    } else {
        y1 = sv_drag_y;
        y2 = sv_cursor_y;
    }
    sv_marquee_y1 = 0;
    sv_marquee_x1 = 0;
    for (r = 0; r < 6; r++) {
        for (j = 0; j < 5; j++) {
            x = grid_x[r * 5 + j];
            y = grid_y[r * 5 + j];
            if (x + 30 >= x1 && x + 30 <= x2 && y + 20 >= y1 && y + 20 <= y2) {
                fleet_grid_marked[r][j] = 1;
                if (first) {
                    sv_marquee_x0 = x;
                    sv_marquee_y0 = y;
                }
                if (x + 0x3B > sv_marquee_x1)
                    sv_marquee_x1 = x + 0x3B;
                if (y + 0x27 > sv_marquee_y1)
                    sv_marquee_y1 = y + 0x27;
                first = 0;
            } else {
                fleet_grid_marked[r][j] = 0;
            }
            if (abs(x + 30 - sv_drag_x) <= 30 && abs(y + 20 - sv_drag_y) <= 20) {
                sv_grid_row = r;
                sv_grid_col = j;
            }
        }
    }
    if ((abs(sv_cursor_x - sv_drag_x) >= 6 || abs(sv_cursor_y - sv_drag_y) >= 6)
            && sv_marquee_x1)
        sv_marquee_active = 1;
}

/* 0x21CB0: the fleet marker of the radar under the cursor.  The first marker is
 * 3 pixels wider than the rest (the original's `iVar6` is 0x10 once, then 0x0C),
 * which is what makes the player's own fleet easier to hit. */
int system_view_pick_radar_fleet(void)
{
    int i, x, y, span;

    span = 0x10;
    for (i = 0; i < fleet_count(); i++) {
        struct fleet *f = fleet_get(i);

        if (f != NULL && *current_system_ptr() == f->system) {
            /* `../src/wip/svpicwip.c:77`: `(short)(f->x >> 16)` - a *signed*
             * shift (0x21CED `sar edx, 0x10`, `movsx edx, dx`), the same one
             * `radar_draw_fleets` draws the marker with (`../src/svdraw4.c:69`).
             * The radar's positions are relative to its centre, so every fleet
             * left of it or above it has a negative x or y; the port's unsigned
             * shift turned those into 65xxx and the marker could never be hit -
             * the player's "I cannot select an allied fleet, so I cannot merge
             * with it" (the click fell through to the radar's empty space and
             * de-activated the command fleet instead). */
            x = (short)(f->x >> 16);
            y = (short)(f->y >> 16);
            if (x + 0x73 <= sv_cursor_x && sv_cursor_x <= span + x + 0x76
                    && y + 0x167 <= sv_cursor_y && sv_cursor_y <= y + 0x16E
                    && !fleet_test_flag(i, 0x20))
                return i;
        }
        span = 0x0C;
    }
    return -1;
}

/* 0x21850: split the fleet's window selection into a new fleet.  With the
 * command fleet a selected scout (type 3) keeps the fleet where it is and the
 * *rest* becomes the new one; otherwise the selected ships move out. */
int fleet_split_by_selection(int n)
{
    char keep_scout = 0;
    int dup, r, j;

    if (n == 0) {
        for (r = 0; r < 6; r++)
            for (j = 0; j < 5; j++)
                if (fleet_grid[r][j] != NULL && fleet_grid_selected[r][j]
                        && fleet_grid[r][j]->type == (signed char)3)
                    keep_scout = 1;
    }
    dup = fleet_duplicate(n);
    for (r = 0; r < 6; r++) {
        for (j = 0; j < 5; j++) {
            if (fleet_grid[r][j] == NULL)
                continue;
            if (keep_scout) {
                if (!fleet_grid_selected[r][j])
                    fleet_move_ship(n, dup, fleet_grid[r][j]);
            } else if (fleet_grid_selected[r][j]) {
                fleet_move_ship(n, dup, fleet_grid[r][j]);
            }
        }
    }
    system_view_refresh_fleet_window(n);
    return keep_scout ? n : dup;
}

/* 0x12xx of ../src/sysview2.c: the window is redrawn only when it shows the
 * fleet that changed and the screen is up. */
void system_view_refresh_fleet_window(int fleet)
{
    if (interface_is_mode(2) && sv_window_mode > 0 && fleet == sv_window_fleet) {
        system_view_rebuild_fleet_grid();
        system_view_draw_fleet_window();
    }
}

/* --- ../src/svpick2.c: the two sounds of the screen --------------------- */
void system_view_sfx_start(void)
{
    play_sfx(0xF13, 0, NULL);
}

void system_view_sfx_stop(void)
{
    sfx_stop(0xF13);
}

/* the warning tone follows the "a fleet is under way" flag of the command fleet */
void system_view_sfx_update(void)
{
    if (fleet_test_flag(0, 0x40)) {
        if (!sv_sfx_on) {
            system_view_sfx_start();
            sv_sfx_on = 1;
        }
    } else if (sv_sfx_on) {
        system_view_sfx_stop();
        sv_sfx_on = 0;
    }
}

/* --- ../src/svpick2.c: system_view_click -------------------------------- */
/* a click in the system view: a planet of the view, a fleet or planet of the
 * radar, the cells of the fleet window (a click toggles one, a drag selects a
 * rectangle, the right button clears); a fleet picked on the radar becomes the
 * fleet of the window, or the fleet of the window (or its selected part) follows
 * it; a planet picked sends the fleet there or into its orbit */
void system_view_click(void)
{
    char radar;
    int r, j, f;
    short p;
    struct fleet *fl;

    system_view_mouse_state();
    radar = 0;
    sv_drag_mode = 0;
    sv_radar_fleet = -1;
    sv_radar_planet = -1;
    sv_marquee_active = 0;
    sv_hover = -1;
    if (sv_cursor_y < (short)0xEF)
        system_view_pick_planet();
    else if (sv_cursor_x <= (short)0xEC) {
        sv_radar_fleet = system_view_pick_radar_fleet();
        radar = 1;
        if (sv_radar_fleet == -1)
            sv_radar_planet = system_view_pick_radar_planet();
    } else if (sv_cursor_x >= (short)0xF0 && sv_cursor_x < (short)0x255) {
        sv_drag_mode = 1;
        system_view_marquee();
    }
    /* `../src/svpick2.c:144` is `if (dat_0e2819)` - and 0x0E2819 is the **right**
     * click (`../src/svpick.c:59`, `b == 2`); the left *release* is 0x0E2818, used
     * two blocks down (the drag).  The port asked `sv_release_left` here, so every
     * left click that picked a fleet out of the radar was undone by its own mouse
     * release: the fleet window's fleet went back to -1 and the mode to 0, and the
     * next click fell through to the command fleet.  That is the player's report -
     * "I can click a friendly fleet, but then the controls detach and I cannot move
     * it from planet to planet".  A right click in the radar is what de-activates a
     * fleet, exactly as the game's own help text says. */
    if (sv_click_right) {
        if (sv_cursor_y >= (short)0xEF && sv_cursor_x >= (short)0xF0
                && sv_cursor_x <= (short)0x255) {
            if (sv_window_mode > (unsigned char)1)
                fleet_grid_clear_selection();
        } else {
            fleet_grid_clear(1);
        }
    }
    if (sv_release_left && sv_drag_allowed && sv_drag_mode) {
        if (sv_marquee_active) {
            for (r = 0; r < 6; r++)
                for (j = 0; j < 5; j++)
                    if (fleet_grid_marked[r][j])
                        fleet_grid_selected[r][j] = 1;
        } else {
            fleet_grid_selected[sv_grid_row][sv_grid_col] =
                !fleet_grid_selected[sv_grid_row][sv_grid_col];
        }
        sv_drag_allowed = 0;
    }
    if (!sv_click_left)
        return;
    if (sv_drag_mode && sv_window_fleet != -1) {
        fl = fleet_get(sv_window_fleet);
        sv_drag_allowed = (char)(fl != NULL ? !fl->side : 0);
        sv_drag_x = sv_cursor_x;
        sv_drag_y = sv_cursor_y;
    }
    for (r = 0; r < 6; r++)
        for (j = 0; j < 5; j++)
            fleet_grid_marked[r][j] = 0;
    if (sv_radar_fleet == -1 && sv_radar_planet == -1 && radar) {
        fleet_grid_clear(1);
        return;
    }
    if (sv_radar_fleet != -1) {
        switch (sv_window_mode) {
        default:
            sv_window_fleet = sv_radar_fleet;
            fl = fleet_get(sv_window_fleet);
            sv_window_mode = (unsigned char)((fl != NULL && !fl->side) ? 2 : 4);
            system_view_refresh_fleet_window(sv_window_fleet);
            return;
        case 2:
        case 3:
            if (sv_radar_fleet == sv_window_fleet)
                return;
            if (fleet_grid_partial_selection())
                f = fleet_split_by_selection(sv_window_fleet);
            else
                f = sv_window_fleet;
            if (!f) {
                system_view_sfx_start();
                *orbit_planet_ptr() = -1;
            }
            fleet_hold(f, sv_radar_fleet);
            return;
        }
    }
    if (sv_radar_planet == -1 && sv_hover == -1)
        return;
    if (sv_radar_planet != -1) {
        p = sv_orbit_planet[sv_radar_planet];
        f = sv_window_fleet > 0 ? sv_window_fleet : 0;
    } else {
        p = sv_hover;
        f = 0;
    }
    fl = fleet_get(f);
    if (fl != NULL && fl->side)
        return;
    if (fleet_grid_partial_selection())
        f = fleet_split_by_selection(f);
    fl = fleet_get(f);
    if (fl != NULL && planet_test_flag(p, 0x100) && p == fl->planet && fleet_test_flag(f, 0x80)) {
        fleet_set_planet(f, p);
        if (!f) {
            interface_push();
            *current_system_ptr() = fl->system;
            *orbit_planet_ptr() = fl->planet;
            system_set_flag(*current_system_ptr(), 2, 1);
            interface_pop();
        }
        return;
    }
    if (!f) {
        system_view_sfx_start();
        *orbit_planet_ptr() = -1;
    }
    fleet_set_destination(f, p);
}

/* --- ../src/svradar2.c: system_view_redraw and system_view_refresh ------ */
void system_view_redraw(void)
{
    clear_screen(0);
    draw_sprite(get_cached_picture(0x1900000, 1));       /* the right panel */
    widget1_set_flags(2, 2, (char)!colony_actions_available());
    widget1_set_flags(3, 2, (char)!colony_is_player_active());
    gui_draw_all();
    system_view_draw_background();
    system_view_draw_planets();
    system_view_draw_planet_labels();
    system_view_draw_hover();
    system_view_draw_radar();
    system_view_draw_fleet_window();
    draw_window_separator(0, 0x256, 0xED, 0xEC, 0x1DF);
    sv_last_orbit_planet = *orbit_planet_ptr();
    sv_prev_marquee = sv_marquee_active;
    sv_last_hover = -1;
    sv_last_fleet = sv_window_fleet;
}

/* every frame: only what changed is drawn again.  The planet of the orbit the
 * fleet stands at turns, the labels and planets come back when the hover or the
 * orbit target moved, and the window only when its fleet or its selection did. */
void system_view_refresh(void)
{
    struct system_planet *pl;

    if (*orbit_planet_ptr() != sv_last_orbit_planet) {
        widget1_set_flags(2, 2, (char)!colony_actions_available());
        widget1_set_flags(3, 2, (char)!colony_is_player_active());
        gui_draw_all();
    }
    if (*orbit_planet_ptr() != sv_last_orbit_planet || sv_hover != -1 || sv_hover != sv_last_hover) {
        system_view_clear_planet_area();
        system_view_draw_planet_labels();
        system_view_draw_planets();
    } else if (*orbit_planet_ptr() != -1) {
        pl = planet_view(*orbit_planet_ptr());
        if (pl != NULL) {
            push_draw_origin(pl->x - pl->r, pl->y - pl->r);
            planet_draw_orbit_anim();
            pop_draw_origin();
        }
    }
    system_view_draw_hover();
    system_view_draw_radar();
    /* `../src/svradar2.c:115` redraws the window on the left click, the left
     * release *and* the right click - the third one is what empties the window, so
     * without it a de-activated fleet stays on the screen. */
    if (sv_marquee_active || sv_marquee_active != sv_prev_marquee || sv_click_left
            || sv_release_left || sv_click_right || sv_last_fleet != sv_window_fleet)
        system_view_draw_fleet_window();
    draw_window_separator(0, 0x256, 0xED, 0xEC, 0x1DF);
    sv_last_orbit_planet = *orbit_planet_ptr();
    sv_last_hover = sv_hover;
    sv_prev_marquee = sv_marquee_active;
    sv_last_fleet = sv_window_fleet;
}

/* --- ../src/svradar2.c: system_view_handle_event (0x232F0) -------------- */
/* Interface mode 2.  A frame event *is* the click: the original calls
 * `system_view_click` and `system_view_refresh` on every 0x400, and the click
 * itself decides from the mouse edges whether anything happened. */
void system_view_handle_event(struct ui_event *e)
{
    int m;

    if (e == NULL)
        return;
    switch (e->type) {
    case SC3_EV_ENTER_VIEW:
        system_view_open();
        return;
    case SC3_EV_LEAVE_VIEW:
        system_view_close();
        return;
    case SC3_EV_FRAME:
        system_view_click();
        system_view_refresh();
        return;
    case 0x10:
        system_view_redraw();
        return;
    case SC3_EV_WIDGET:
        if (e->key == 3) {
            switch (e->f8) {
            case 0:
                interface_set_mode(1);
                return;
            case 2:
                m = 3;
                break;
            case 3:
                m = 4;
                break;
            case 4:
                m = 6;
                break;
            default:
                return;
            }
            interface_set_mode((char)m);
        }
        return;
    default:
        return;
    }
}

/* --- ../src/svdraw6.c, svdraw7.c: the marquee's dashed frame --------------
 * A dash line is a run of 3-pixel segments with a one-segment gap: `_h` walks
 * along x from the origin and `_v` along y, each segment flips the "draw this
 * one" flag, so two calls continue the same rhythm - that is why the origin's
 * `on` flag is state and not a parameter.  `gui_set_dash_origin` puts the pen
 * at a corner and starts the pattern with a dash. */
static int dash_x, dash_y;
static char dash_on;

void gui_set_dash_origin(int x, int y)
{
    dash_x = x;
    dash_y = y;
    dash_on = 1;
}

void gui_draw_dash_h(int len)
{
    int a, b, e;

    if (len >= 0) {
        a = dash_x;
        e = dash_x + len;
    } else {
        a = dash_x + len;
        e = dash_x;
    }
    while (a < e) {
        b = a + 3;
        if (b > e)
            b = e;
        if (dash_on) {
            move_to((short)a, (short)dash_y);
            line_to((short)b, (short)dash_y);
        }
        a = b;
        dash_on = !dash_on;
    }
    dash_x += len;
}

void gui_draw_dash_v(int len)
{
    int a, b, e;

    if (len >= 0) {
        a = dash_y;
        e = dash_y + len;
    } else {
        a = dash_y + len;
        e = dash_y;
    }
    while (a < e) {
        b = a + 3;
        if (b > e)
            b = e;
        if (dash_on) {
            move_to((short)dash_x, (short)a);
            line_to((short)dash_x, (short)b);
        }
        a = b;
        dash_on = !dash_on;
    }
    dash_y += len;
}

/* the pen's position and pattern, for the test */
int gui_dash_origin_x(void)
{
    return dash_x;
}

int gui_dash_origin_y(void)
{
    return dash_y;
}
