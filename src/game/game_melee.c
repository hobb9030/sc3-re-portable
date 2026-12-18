/* The battle's data model, the arena and the camera: see game_melee.h.
 *
 * Ported from `../src/mobject.c` (the object pool, the list, the vectors and the
 * wrap-around), `../src/mcamera.c` (`melee_camera_center_on_ships`),
 * `../src/sprset.c` (the projection `melee_world_to_screen_x/y`) and
 * `../src/mship4.c` + `../src/mstarfld.c` (the starfield).  The scene itself -
 * the renderer and the HUD - is game_melee_view.c.
 */
#include "game_melee.h"
#include "game_melee_battle.h"

#include "game_draw.h"
#include "game_random.h"
#include "game_sprite.h"
#include "game_trace.h"        /* the oracle's object-list trace */
#include "game_video.h"

#include "sc3/sc3_data.h"
#include "sc3/sc3_fixed.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MELEE_POOL    768           /* ../src/mobject.c: dat_0e9050[768]      */
#define STAR_COUNT    60            /* ../src/mship4.c: 60 stars               */
#define STAR_SPRITE   0x10000u      /* STAR001.PIC record 0, nine frames      */


/* --- the pool (../src/mobject.c) ---------------------------------------- */
static struct melee_obj pool[MELEE_POOL];
static struct melee_obj *free_obj;
static struct melee_obj *first_obj;
static struct melee_obj *last_obj;
static int live_objs;

/* --- the view (../src/sprset.c, mcamera.c) ------------------------------ */
/* The centre and the range are the image's own words `dat_0c1988/0c198a/0c198c`
 * (bound by game_melee_init), not private copies: the HyperMelee screens set
 * the range of their starfield there before drawing it (`../src/wip/mshslwip.c:131`,
 * `../src/wip/mfsetwip.c:103`: 10000 - the port's `*melee_flash_timer_ptr() =
 * 10000` writes the same word), and the image's initial range is 10000.  The
 * port's copy started at 0, which `game_melee_draw_starfield` took as 1250, so
 * the menus' stars were spread eight times wider than the game's (most of them
 * off the screen).  Until bound, and after the shutdown, they live here. */
#define SC3_MELEE_VIEW_VA 0x000C1988u
static short view_store[3] = { 0, 0, 10000 };
static short *view_var = view_store;
#define view_cx    (view_var[0])    /* dat_0c1988 */
#define view_cy    (view_var[1])    /* dat_0c198a */
#define view_range (view_var[2])    /* dat_0c198c */
static int   view_last_x, view_last_y;  /* dat_0c2208/0c220c  */
static char  view_all;              /* dat_0c1979: F8     */
static char  view_smooth;           /* dat_0c197e: F7     */

/* the image's `dat_0c198e` - the inverted play area of Alt-F6 (see
 * game_melee_init: the port switches it off, or the arena is never cleared) */
#define SC3_MELEE_INVERT_ROWS_VA 0x000C198Eu

/* --- the starfield (../src/mship4.c, mstarfld.c) ------------------------ */
static short star_x[STAR_COUNT], star_y[STAR_COUNT];
static struct sprite star_sprite;
static int starfield_ready;


/* --- start-up -----------------------------------------------------------
 * `game_melee_init` binds the battle: the 27 templates, the catalogue and the
 * sprite sets of the image (game_melee_classes.c, game_melee_entity.c), and the
 * object pool, and the tangent table (0x0C2620) `vec_angle_from_xy` searches. */
int game_melee_init(const struct sc3_data *exe_image)
{
    if (exe_image == NULL)
        return -1;
    if (melee_battle_bind(exe_image) != 0)
        return -1;
    /* PORT-ONLY, and it is the trail of every drawn object in the arena.  The
     * image's own `dat_0c198e` - the "inverted play area" of Alt-F6 - is **1** in
     * SC3.EXE's data (0x0C198E), and in the original that flag selects the cheap
     * redraw: `melee_frame_step` *skips* its full clear and the loop repaints only
     * the rows that changed.  The port never implemented that path - its model is
     * one presented frame - so honouring the flag meant nothing cleared the arena
     * and every frame was drawn on top of the last one: the hulls, the planet, the
     * shots and the starfield smeared into long trails of themselves.  The
     * reference renderer answers it the same way (`Tools/game_sim/battle.py`:
     * `scr.clear(0)` at the top of every frame, then the scene from the state), so
     * the port runs the normal path: the flag is off, and Alt-F6 no longer turns it
     * back on (`melee_hotkey_handler`). */
    {
        signed char *invert_rows =
            (signed char *)sc3_data_at(exe_image, SC3_MELEE_INVERT_ROWS_VA);

        if (invert_rows != NULL)
            *invert_rows = 0;
    }
    {
        short *view = (short *)sc3_data_at_n(exe_image, SC3_MELEE_VIEW_VA, 3 * sizeof(short));

        view_var = view != NULL ? view : view_store;
    }
    game_melee_pool_init();
    /* the 3D view's own variables of the image (the view angle, the eye, the zoom
     * and the pitch, the projected list's data) - see game_melee_iso.c */
    (void)game_melee_iso_init_world(exe_image);
    return 0;
}

void game_melee_shutdown(void)
{
    struct melee_obj *o;

    while ((o = game_melee_object_first()) != NULL)
        game_melee_object_free(o);
    game_melee_pool_init();
    sprite_sets_free_all();
    view_var = view_store;              /* the image may be closed, see below */
    /* PORT-ONLY: the image the battle was bound to may be closed after this
     * (every self test opens its own); a later caller must see "not bound"
     * (`melee_image == NULL`), not a pointer into freed memory */
    melee_battle_bind(NULL);
}

/* --- the object pool ---------------------------------------------------- */
void game_melee_pool_init(void)
{
    int i;

    for (i = 0; i < MELEE_POOL; i++) {
        pool[i].next = (i + 1 < MELEE_POOL) ? &pool[i + 1] : NULL;
        pool[i].prev = NULL;
    }
    free_obj = pool;
    first_obj = NULL;
    last_obj = NULL;
    live_objs = 0;
}

struct melee_obj *game_melee_object_new(char *name)
{
    struct melee_obj *o;

    if (free_obj == NULL)
        return NULL;
    o = free_obj;
    free_obj = o->next;
    memset(o, 0, sizeof(*o));
    o->wait = 1;
    o->f24 = 0x10;
    o->wait2 = 1;
    o->name = name;
    vec_set_xy(&o->vel, 0, 0);
    entity_set_color(o, 0xF);
    entity_set_class(o, 0);
    o->set = NULL;
    o->frame = 0;
    live_objs++;
    /* the oracle's trace: which object the pool handed out (and from where the
     * caller is, which is the one field a divergence needs) */
    game_trace_line("O+ live=%d name=%s", live_objs, name != NULL ? name : "-");
    return o;
}

void game_melee_object_append(struct melee_obj *o)
{
    o->prev = last_obj;
    o->next = NULL;
    if (first_obj == NULL)
        first_obj = o;
    if (last_obj != NULL)
        last_obj->next = o;
    last_obj = o;
}

void game_melee_object_insert_before(struct melee_obj *o, struct melee_obj *next)
{
    if (next == NULL || first_obj == NULL) {
        game_melee_object_append(o);
        return;
    }
    if (next == first_obj)
        first_obj = o;
    if (next->prev != NULL)
        next->prev->next = o;
    o->prev = next->prev;
    o->next = next;
    next->prev = o;
}

struct melee_obj *game_melee_object_first(void)
{
    return first_obj;
}

struct melee_obj *game_melee_object_last(void)
{
    return last_obj;
}

void game_melee_object_free(struct melee_obj *o)
{
    if (o == NULL)
        return;
    if (o == first_obj)
        first_obj = first_obj->next;
    if (o == last_obj)
        last_obj = last_obj->prev;
    if (o->prev != NULL)
        o->prev->next = o->next;
    if (o->next != NULL)
        o->next->prev = o->prev;
    o->prev = NULL;
    o->next = free_obj;
    free_obj = o;
    if (live_objs > 0)
        live_objs--;
    game_trace_line("O- live=%d name=%s cls=%d", live_objs,
                    o->name != NULL ? o->name : "-", (int)o->cls);
}

void game_melee_object_clear_owner(void *t)
{
    struct melee_obj *e;

    for (e = first_obj; e != NULL; e = e->next)
        if (e->f43 == t)
            e->f43 = NULL;
}

int game_melee_object_count(void)
{
    return live_objs;
}

/* --- vectors and coordinates (../src/mobject.c, vecmath.c) -------------- */
void vec_get(const struct melee_vec *v, int *x, int *y)
{
    *x = v->x;
    *y = v->y;
}

void vec_zero(struct melee_vec *v)
{
    v->angle = 0;
    v->x = 0;
    v->y = 0;
}

/* The tangent table of `vec_angle_from_xy`: the image's (0x0C2620, bound by
 * `melee_battle_bind`).  Before the image is bound (the self-tests that need no
 * game data) the same 129 values are computed: they are (int)(tan(i * pi /
 * 128) * 65536 + 0.5), entry 64 0x7FFFFFFF - all 129 checked against SC3.EXE. */
static const int32_t *angle_tan_table(void)
{
    static int32_t computed[129];
    static int ready;
    const int32_t *t = melee_tan_table();
    int i;

    if (t != NULL)
        return t;
    if (!ready) {
        for (i = 0; i < 129; i++)
            computed[i] = i == 64 ? 0x7FFFFFFF
                                  : (int32_t)(tan(i * 3.14159265358979323846 / 128.0) * 65536.0 + 0.5);
        ready = 1;
    }
    return computed;
}

/* `abs` as the original's cdq/xor/sub: no overflow trap for INT_MIN. */
static int angle_abs(int v)
{
    return v < 0 ? (int)(0u - (unsigned)v) : v;
}

/* The angle of a vector as the game's 0..255 byte: 0 = +x, 64 = +y (down),
 * 128 = -x, 192 = -y.  ../src/vecangle.c (0x41760), literally: the tangent y/x
 * in 16.16 is looked up by a binary search in the image's table of tan(i * pi
 * / 128), i = 0..128, and the nearer of the two neighbours taken - a true
 * arctangent in 256 steps.  The port used a straight line instead (ay * 32 /
 * ax per octant), up to 4 steps (5.6 degrees) off between the axes and the
 * diagonals: every aimed angle of the battle was off - the Exquivan Blockers
 * lined up beside the enemy instead of on the line to it (`../src/wip/w4cawip.c`,
 * ~160 world units at 2200), and the homing shots, the AI's aim and the
 * velocities' angles with them.  Two quirks of the original are kept: a
 * vector with y == 0 and x < 0 has the angle **0**, not 0x80 (the tangent 0
 * is looked up in the first quadrant and only a negative y adds 0x80), and an
 * almost vertical one (|x| < 1.0 and |y| > 64 |x|) is 0x40 (0xC0 upward). */
int vec_angle_from_xy(int y, int x)
{
    const int32_t *tan_table = angle_tan_table();
    int t;
    unsigned short a, lo, hi, mid;

    if (x == 0) {
        a = y ? 0x40 : 0;
    } else if (angle_abs(x) < 0x10000 && angle_abs(y) > angle_abs(x) << 6) {
        a = 0x40;
    } else {
        t = fixdiv(y, x);
        if (t >= 0) {
            hi = 0x40;
            lo = 0;
        } else {
            lo = 0x41;
            hi = 0x80;
        }
        while (hi - lo > 1) {
            mid = (unsigned short)((hi + lo) / 2);
            if (t < tan_table[mid])
                hi = mid;
            else if (t > tan_table[mid])
                lo = mid;
            else {
                hi = mid;
                lo = mid;
            }
        }
        if (hi < 0x80 && t - tan_table[lo] > tan_table[hi] - t)
            a = hi;
        else
            a = lo;
    }
    if (y < 0)
        a += 0x80;
    return a;
}
void vec_set_xy(struct melee_vec *v, int x, int y)
{
    if (x != 0 || y != 0) {
        v->angle = (unsigned char)vec_angle_from_xy(y, x);
        v->x = x;
        v->y = y;
    } else {
        vec_zero(v);
    }
}

void vec_add(struct melee_vec *v, int x, int y)
{
    x += v->x;
    y += v->y;
    vec_set_xy(v, x, y);
}

int coord_wrap_x(int x)
{
    if (x < 0)
        return x + MELEE_WORLD;
    if (x >= MELEE_WORLD)
        return x - MELEE_WORLD;
    return x;
}

int coord_wrap_y(int y)
{
    return coord_wrap_x(y);                 /* the body is symmetric */
}

int coord_delta_wrap_x(int d)
{
    if (d < 0) {
        if (-d >= MELEE_WORLD_HALF)
            return d + MELEE_WORLD;
    } else if (d >= MELEE_WORLD_HALF) {
        return d - MELEE_WORLD;
    }
    return d;
}

int coord_delta_wrap_y(int d)
{
    return coord_delta_wrap_x(d);
}

/* The entity's class and colour are ../src/mentity.c's; the port's copies live
 * in game_melee_entity.c with the rest of the battle's object model. */

/* --- the camera (../src/mcamera.c) -------------------------------------- */
void game_melee_camera_center_on_ships(struct melee_obj *a, struct melee_obj *b,
                                       int *dx, int *dy)
{
    int ax = 0;
    int ay = 0;
    int cx, cy, ddx, ddy;

    if (a != NULL) {
        ax = view_last_x = a->old.x;
        ay = view_last_y = a->old.y;
    }
    if (b != NULL) {
        view_last_x = b->old.x;
        view_last_y = b->old.y;
    }
    if (a == NULL) {
        ax = view_last_x;
        ay = view_last_y;
    }
    cx = (int)(((long long)view_last_x + ax) / 2);
    cy = (int)(((long long)view_last_y + ay) / 2);
    ddx = view_last_x - ax;
    ddy = view_last_y - ay;
    if (ddx < 0)
        ddx = -ddx;
    if (ddy < 0)
        ddy = -ddy;
    if (ddx > MELEE_WORLD_HALF) {
        ddx = coord_delta_wrap_x(ddx);
        if (ddx < 0)
            ddx = -ddx;
        if (ax < view_last_x)
            cx = coord_wrap_x(ddx / 2 + view_last_x);
        else
            cx = coord_wrap_x(ddx / 2 + ax);
    }
    if (ddy > MELEE_WORLD_HALF) {
        ddy = coord_delta_wrap_y(ddy);
        if (ddy < 0)
            ddy = -ddy;
        if (ay < view_last_y)
            cy = coord_wrap_y(ddy / 2 + view_last_y);
        else
            cy = coord_wrap_y(ddy / 2 + ay);
    }
    if (dx != NULL)
        *dx = ddx;
    if (dy != NULL)
        *dy = ddy;
    view_cx = (short)(cx >> 16);
    view_cy = (short)(cy >> 16);
}

/* ../src/sprset.c: the world point to the arena column/row, in 16.16. */
int game_melee_world_to_screen_x(int x)
{
    if (x < view_cx * 0x10000 - MELEE_WORLD_HALF)
        x += MELEE_WORLD;
    else if (x > view_cx * 0x10000 + MELEE_WORLD_HALF)
        x -= MELEE_WORLD;
    return x - view_cx * 0x10000 + view_range / 2 * 0x10000;
}

int game_melee_world_to_screen_y(int y)
{
    if (y < view_cy * 0x10000 - MELEE_WORLD_HALF)
        y += MELEE_WORLD;
    else if (y > view_cy * 0x10000 + MELEE_WORLD_HALF)
        y -= MELEE_WORLD;
    return y - view_cy * 0x10000 + view_range / 2 * 0x10000;
}

int game_melee_view_center_x(void)
{
    return view_cx;
}

int game_melee_view_center_y(void)
{
    return view_cy;
}

int game_melee_view_range(void)
{
    return view_range;
}

/* The 3D view's own range (`dat_0c198c`): `melee_render_iso_scene` derives it from
 * the zoom, and the flat view's `game_melee_world_to_screen_*` read the same
 * variable, which is how the original shares them. */
void game_melee_set_view_range(short range)
{
    view_range = range;
}

void game_melee_set_view_all(int on)
{
    view_all = (char)(on ? 1 : 0);
}

void game_melee_set_smooth_zoom(int on)
{
    view_smooth = (char)(on ? 1 : 0);
}

/* The camera and the zoom: ../src/wip/mrendwip.c's choice of the view range. */
int game_melee_update_camera(struct melee_obj *a, struct melee_obj *b)
{
    int dx = 0;
    int dy = 0;
    int d;
    int zoom;

    if (!view_all)
        game_melee_camera_center_on_ships(a, b, &dx, &dy);
    if (view_all) {
        view_cx = 5000;
        view_cy = 5000;
        view_range = 10000;
        return 12;
    }
    d = (dx > dy ? dx : dy) >> 16;
    if (view_smooth) {
        view_range = (short)(d * 3 / 2);
        if (view_range < 1250)
            view_range = 1250;
        else if (view_range > 5000)
            view_range = 5000;
        zoom = 125000 / view_range;
    } else if (d < 1250) {
        view_range = 1250;
        zoom = 100;
    } else if (d < 2500) {
        view_range = 2500;
        zoom = 50;
    } else {
        view_range = 5000;
        zoom = 25;
    }
    return zoom;
}

/* --- the starfield (../src/mship4.c, ../src/mstarfld.c) ----------------- */
int game_melee_starfield_init(void)
{
    int i;

    star_sprite = sprite_init();
    if (!load_sprite_sequence(&star_sprite, STAR_SPRITE, 9, 1))
        return -1;
    /* the game seeds its own generator with 2 and takes 60 stars (0..9999) */
    sub_061740(2);
    for (i = 0; i < STAR_COUNT; i++) {
        star_x[i] = (short)(sub_06171c() % 10000);
        star_y[i] = (short)(sub_06171c() % 10000);
    }
    starfield_ready = 1;
    return 0;
}

void game_melee_starfield_free(void)
{
    if (starfield_ready) {
        sprite_free(&star_sprite);
        starfield_ready = 0;
    }
}

int game_melee_star_count(void)
{
    return STAR_COUNT;
}

void game_melee_star(int i, short *x, short *y)
{
    if (i < 0 || i >= STAR_COUNT)
        return;
    if (x != NULL)
        *x = star_x[i];
    if (y != NULL)
        *y = star_y[i];
}

/* ../src/mstarfld.c: 60 stars in three parallax layers (114, 228 and 456 world
 * units per 640 pixels), each a frame of the nine-frame star sprite.
 *
 * The star's column is taken from the camera's *column* and its row from the
 * camera's row: `../src/mstarfld.c:44-45,52,58` reads `dat_0c1984.x` (the word at
 * 0x0C1988, `mov di, [dat_0c1984+4]` at 0x479ED) for `star_x - cx` and `.y`
 * (0x0C198A, 0x4799B) for `star_y - cy`, and `../src/mcamera.c:63-64` writes the
 * view's x centre to 0x0C1988 and its y centre to 0x0C198A.  The port had the
 * two swapped (`cx = view_cy`, `cy = view_cx`), so the stars moved at right
 * angles to the camera - flying right scrolled them up instead of left - which a
 * player sees most at close range, where the camera follows the ships and the
 * near layer moves as fast as they do (456 / 1250 px per unit, both views). */
void game_melee_draw_starfield(short zoom)
{
    short layer;
    const struct surface *f;
    short lx, ly, rx, ry;
    short cx = view_cx;
    short cy = view_cy;
    int i;
    int scale;

    if (!starfield_ready)
        return;
    if (zoom > 70)
        layer = 0;
    else if (zoom > 40)
        layer = 1;
    else
        layer = 2;
    for (scale = 0; scale < 3; scale++) {
        f = &star_sprite.frames[layer + scale * 3];
        lx = (short)(f->x - 0x140);
        ly = (short)(f->y - 0xF0);
        rx = (short)(lx + f->w - 1);
        ry = (short)(ly + f->h - 1);
        for (i = scale * 20; i < scale * 20 + 20; i++) {
            short x = (short)(star_x[i] - cx + 5000);
            short y = (short)(star_y[i] - cy + 5000);

            if (x < (short)-5000)
                x = (short)(x + 10000);
            if (x > (short)5000)
                x = (short)(x - 10000);
            x = (short)(x * (114 << scale) / (view_range > 0 ? view_range : 1250) + 0x140);
            if (y < (short)-5000)
                y = (short)(y + 10000);
            if (y > (short)5000)
                y = (short)(y - 10000);
            y = (short)(y * (114 << scale) / (view_range > 0 ? view_range : 1250) + 0xFE);
            blit_clipped(4, (struct surface *)f, 0, 0, (short)(x + lx), (short)(y + ly),
                         (short)(x + rx), (short)(y + ry));
        }
    }
}


/* --- PORT-ONLY: the frame budget of the melee's interactive screens ------ */
/* See game_melee.h.  One counter for the whole wrapper: the screens never nest
 * (the fight is asked for by a screen that leaves first), and a driver's
 * `--frames` is the only thing that sets it. */
static int melee_ui_limit;
static int melee_ui_frame_count;
static const char *melee_ui_left_by_name;

void melee_ui_reset(void)
{
    melee_ui_frame_count = 0;
    melee_ui_left_by_name = "quit";
}

void melee_ui_set_frame_limit(int frames)
{
    melee_ui_limit = frames;
    melee_ui_reset();
}

int melee_ui_frame_spent(void)
{
    melee_ui_frame_count++;
    if (melee_ui_limit > 0 && melee_ui_frame_count > melee_ui_limit) {
        melee_ui_left_by_name = "budget";
        return 1;
    }
    return 0;
}

int melee_ui_frames(void)
{
    return melee_ui_frame_count;
}

const char *melee_ui_left_by(void)
{
    return melee_ui_left_by_name != NULL ? melee_ui_left_by_name : "-";
}