/* The battle's 3D (isometric) view, and the grid of its star plane.
 *
 *   ../src/wip/misowip.c  melee_iso_project (0x405B0) - the projection; the draft
 *                         differs from the image in the register allocation only
 *                         (its header has the account), and its arithmetic is what
 *                         is ported here
 *   ../src/misocam.c      melee_camera_iso_update (0x40FA0, `equiv.py`-matched):
 *                         the camera follows the two ships, the zoom is their
 *                         distance (700..3000), and the scene is drawn from it
 *   ../src/wip/misowp2.c  melee_render_iso_scene (0x40810): the clear, the stars at
 *                         25/50/100 %, the projection of every object into
 *                         `melee_iso_list`, the back-to-front sort, and the class
 *                         by class drawing (the iso pictures are the *second* set
 *                         of a sprite set, `sets2`)
 *   ../src/miso.c         melee_grid_init (0x40480) / melee_view_reset (0x404E0) /
 *                         melee_grid_clear / melee_grid_clear_checked: the 256
 *                         "GRID" points of the star plane (F6) and the camera's
 *                         defaults
 *
 * The data is the image's own: `melee_view_angle` (0x0C2210), the eye's offset and
 * distance (0x0E9038/0x0E903C/0x0E9040), the zoom (0x0E9044), the pitch
 * (0x0E9046), the point the camera looks at (0x0C2214/0x0C2218), the star plane's
 * switch (0x0C1980) and the projected list (0x0E8030, 512 records of 8 bytes).
 *
 * `dat_0c197c` - "the 3D view is on" - is **1** in SC3.EXE's data, so a battle
 * *starts* in the isometric view and F5 switches to the flat one; `--melee`
 * drivers and the tests can set it either way.  The reference renderer of this
 * project states the same fact (`Tools/game_sim/battle.py`: `ISO_DEFAULT = True`,
 * with the constants 0x2800 / 0x0E / -0x40 / 310 / (0x13F,0xFC) / 122 / 700 that
 * `melee_view_reset` writes here).
 */
#include "game_melee.h"
#include "game_melee_battle.h"

#include "game_draw.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_video.h"

#include "sc3/sc3_fixed.h"      /* fixmul, fcos, fsin */

#include <stdlib.h>
#include <string.h>             /* strcmp: the star plane's objects by name */

/* --- the image's own variables of the 3D view ---------------------------- */
#define VA_VIEW_ANGLE      0x000C2210u   /* melee_view_angle: 0xC0 in a battle  */
#define VA_VIEW_NEW        0x000C197Au   /* dat_0c197a: F5 clears it entering   */
#define VA_GRID_ON         0x000C1980u   /* dat_0c1980: the star plane is on    */
#define VA_GRID_STRING     0x000A9704u   /* "GRID"                              */
#define VA_EYE_X           0x000E9038u   /* dat_0e9038                          */
#define VA_EYE_Y           0x000E903Cu   /* dat_0e903c                          */
#define VA_EYE_DIST        0x000E9040u   /* dat_0e9040: 0x2800 (10240)          */
#define VA_ISO_ZOOM        0x000E9044u   /* dat_0e9044: 700..3000               */
#define VA_ISO_PITCH       0x000E9046u   /* dat_0e9046: 0x0E                    */
#define VA_LOOK_X          0x000C2214u   /* dat_0c2214                          */
#define VA_LOOK_Y          0x000C2218u   /* dat_0c2218                          */
#define VA_ISO_LIST        0x000E8030u   /* melee_iso_list: 512 records of 8    */
#define MELEE_ISO_MAX      512

/* the shortest difference on the wrapping arena (`../src/mship.h`'s WRAP) */
#define WRAP(d) \
    do { \
        if ((d) < -MELEE_WORLD_HALF) (d) += MELEE_WORLD; \
        else if ((d) >= MELEE_WORLD_HALF) (d) -= MELEE_WORLD; \
    } while (0)

/* A projected object: `struct isoobj` of ../src/wip/misowp2.c. */
struct melee_iso_obj {
    struct melee_obj *o;
    short x, y;
};

static struct melee_iso_obj iso_list[MELEE_ISO_MAX];
static struct melee_iso_obj iso_swap;

/* The image's variables, bound by game_melee_iso_init_world. */
static const sc3_data *iso_image;
static unsigned char *view_angle;       /* 0x0C2210 */
static unsigned char *view_new;         /* 0x0C197A */
static short *grid_on;                  /* 0x0C1980 */
static int *eye_x;                      /* 0x0E9038 */
static int *eye_y;                      /* 0x0E903C */
static int *eye_dist;                   /* 0x0E9040 */
static short *iso_zoom;                 /* 0x0E9044 */
static unsigned char *iso_pitch;        /* 0x0E9046 */
static int *look_x;                     /* 0x0C2214 */
static int *look_y;                     /* 0x0C2218 */
static char *grid_name;                 /* 0x0A9704: "GRID" */

int game_melee_iso_init_world(const sc3_data *image)
{
    iso_image = image;
    if (image == NULL)
        return -1;
    view_angle = (unsigned char *)sc3_data_at_n(image, VA_VIEW_ANGLE, 1);
    view_new = (unsigned char *)sc3_data_at_n(image, VA_VIEW_NEW, 1);
    grid_on = (short *)sc3_data_at_n(image, VA_GRID_ON, sizeof(short));
    eye_x = (int *)sc3_data_at_n(image, VA_EYE_X, sizeof(int));
    eye_y = (int *)sc3_data_at_n(image, VA_EYE_Y, sizeof(int));
    eye_dist = (int *)sc3_data_at_n(image, VA_EYE_DIST, sizeof(int));
    iso_zoom = (short *)sc3_data_at_n(image, VA_ISO_ZOOM, sizeof(short));
    iso_pitch = (unsigned char *)sc3_data_at_n(image, VA_ISO_PITCH, 1);
    look_x = (int *)sc3_data_at_n(image, VA_LOOK_X, sizeof(int));
    look_y = (int *)sc3_data_at_n(image, VA_LOOK_Y, sizeof(int));
    grid_name = (char *)sc3_data_at_n(image, VA_GRID_STRING, 4);
    if (view_angle == NULL || view_new == NULL || grid_on == NULL || eye_x == NULL
            || eye_y == NULL || eye_dist == NULL || iso_zoom == NULL
            || iso_pitch == NULL || look_x == NULL || look_y == NULL
            || grid_name == NULL)
        return -1;
    return 0;
}

int game_melee_iso_ready(void)
{
    return iso_image != NULL;
}

/* --- ../src/wip/misowip.c: melee_iso_project (0x405B0) -------------------
 * A world point (16.16, wrapping) through the camera: turn by the view angle
 * (0xC0 - angle), pitch it, project it with the eye's distance as the focal
 * divisor, and scale by 310 / zoom.  `sx`/`sy` are offsets from the scene's
 * centre (0x13F, 0xFC), which the caller adds. */
void melee_iso_project(int cx, int cy, unsigned char angle, int x, int y, int z,
                       short *sx, short *sy)
{
    int dx, dy, rx, ry, h, d, q;
    unsigned char a;

    dx = x - cx;
    dy = y - cy;
    WRAP(dx);
    WRAP(dy);
    a = (unsigned char)(0xC0 - angle);
    rx = fixmul(dx, fcos(a)) - fixmul(dy, fsin(a));
    ry = fixmul(dx, fsin(a)) + fixmul(dy, fcos(a));
    h = fixmul(ry, fsin(*iso_pitch)) - fixmul(z, fcos(*iso_pitch));
    d = fixmul(z, fsin(*iso_pitch)) + fixmul(ry, fcos(*iso_pitch));
    d = (d + 0x8000) >> 16;
    rx = ((rx + 0x8000) >> 16) * *eye_dist;
    h = (h + 0x8000) >> 16;
    q = *eye_dist - d;
    if (q == 0)
        q = 1;                      /* PORT-ONLY: the image divides by it blindly */
    h = (*eye_dist * h - d * *eye_y) / q;
    rx = (rx - *eye_x * d) / q;
    *sx = (short)((rx * 310 + *iso_zoom / 2) / *iso_zoom);
    *sy = (short)((h * 310 + *iso_zoom / 2) / *iso_zoom);
}

/* --- ../src/miso.c: the star plane and the camera's defaults ------------- */
void melee_grid_init(void)
{
    struct melee_obj *o;
    short i;

    for (i = 0; i < 256; i++) {
        o = game_melee_object_new(grid_name);
        if (o == NULL)
            return;
        game_melee_object_append(o);
        o->old.x = i / 16 * 0x2710000;
        o->old.y = i % 16 * 0x2710000;
        o->flags = 0x2048;
        o->life = 1;
        entity_set_class(o, 1);
        entity_set_color(o, 7);
    }
}

void melee_view_reset(void)
{
    if (*grid_on)
        melee_grid_init();
    *iso_zoom = 3000;
    *iso_pitch = 0x0E;
    *eye_x = 0;
    *eye_y = 0;
    *eye_dist = 0x2800;
}

void melee_grid_clear(void)
{
    struct melee_obj *e, *next;

    for (e = game_melee_object_first(); e != NULL; e = next) {
        next = e->next;
        if (e->name != NULL && strcmp(e->name, grid_name) == 0)
            game_melee_object_free(e);
    }
}

void melee_grid_clear_checked(void)
{
    if (*grid_on)
        melee_grid_clear();
}

/* --- ../src/wip/misowp2.c: melee_render_iso_scene (0x40810) -------------- */
void melee_render_iso_scene(struct melee_obj *a, struct melee_obj *b, short cx,
                            short cy, short top, short bottom)
{
    int sorted;
    const struct surface *f;
    int camx;
    int n;
    int count;
    int i;
    int camy;
    short zoom;
    short sx;
    struct melee_obj *o;
    short sy;
    const struct sprite *sp;
    short ex;
    short ey;
    short z;
    const struct melee_sprset *s;

    set_clip_rect(1, (short)(top + 1), 0x27E, (short)(bottom - 1));
    set_color(0);
    fill_rect_engine(1, (short)(top + 1), 0x27E, (short)(bottom - 1), 2);
    *view_angle = 0xC0;
    game_melee_camera_center_on_ships(a, b, NULL, NULL);
    camx = game_melee_view_center_x() << 16;
    camy = game_melee_view_center_y() << 16;
    /* the range dat_0c198c: the stars are drawn at 25, 50 or 100 % by it, and the
     * scene's own range is the complement of 5000 */
    z = (short)(0x2399AC / *iso_zoom);
    if (z < 1250)
        zoom = 25;
    else if (z < 2500)
        zoom = 50;
    else
        zoom = 100;
    game_melee_set_view_range((short)(5000 - z));
    game_melee_draw_starfield(zoom);
    n = 0;
    for (o = game_melee_object_first(); o != NULL; o = o ? o->next : NULL) {
        if (!o->cls)
            continue;
        if (n >= MELEE_ISO_MAX)
            break;
        melee_iso_project(camx, camy, *view_angle, o->old.x, o->old.y, 0, &sx, &sy);
        iso_list[n].o = o;
        iso_list[n].x = sx;
        iso_list[n].y = sy;
        n++;
    }
    count = n;
    /* back to front: a bubble sort by the projected row, with the star plane's
     * points (class 1, colour 7) bubbled to the front so they are drawn first */
    do {
        sorted = 1;
        for (i = 0; i < count - 1; i++) {
            if (iso_list[i].o->cls == 1 && iso_list[i].o->color == 7)
                continue;
            if (iso_list[i + 1].o->cls != 1 || iso_list[i + 1].o->color != 7)
                if (iso_list[i].y < iso_list[i + 1].y + 2)
                    continue;
            iso_swap = iso_list[i];
            iso_list[i] = iso_list[i + 1];
            iso_list[i + 1] = iso_swap;
            sorted = 0;
        }
    } while (!sorted);
    for (i = 0; i < count; i++) {
        sx = iso_list[i].x;
        sy = iso_list[i].y;
        z = (short)((sy / 4 + 0x7A) * 700 / *iso_zoom);
        o = iso_list[i].o;
        if (z < 10)
            z = 10;
        else if (z > 400)
            z = 400;
        sx = (short)(sx + cx);
        sy = (short)(sy + cy);
        switch (o->cls) {
        case 1:
            put_pixel(sx, sy, o->color);
            if (z > 80)
                put_pixel((short)(sx + 1), sy, o->color);
            if (z > 100) {
                put_pixel(sx, (short)(sy + 1), o->color);
                put_pixel((short)(sx + 1), (short)(sy + 1), o->color);
            }
            break;
        case 3:
        case 4:
            if (sx >= 0 && sx <= 0x27F && sy >= top && sy <= bottom) {
                s = (const struct melee_sprset *)o->set;
                if (s == NULL || s->sets2 == NULL)
                    goto box;
                sp = &s->sets2[(signed char)o->frame];
                if (sp->used == 0 || sp->frames == NULL)
                    goto box;
                if (s->frames == 0x40)
                    f = &sp->frames[(unsigned char)(o->facing - *view_angle + 2) / 4];
                else
                    f = sp->frames;
                if (f == NULL || f->pixels == NULL)
                    goto box;
                if (f->w * z <= 100 || f->h * z <= 100)
                    melee_blit_sprite_scaled((short)(o->cls == 3 ? o->color : -1), f,
                                             sx, sy, 0x22, 100);
                else
                    melee_blit_sprite_scaled((short)(o->cls == 3 ? o->color : -1), f,
                                             sx, sy, z, 100);
                break;
            }
            if (!(o->flags & 4))
                break;
            /* a ship out of the play area: its edge marker, a red diamond */
            if (sx < 0) {
                sy = (short)((cy - sy) * -sx / (cx - sx) + sy);
                sx = 0;
            } else if (sx > 0x27F) {
                sy = (short)((cy - sy) * (sx - 0x27F) / (sx - cx) + sy);
                sx = 0x27F;
            }
            if (sy < top) {
                sx = (short)((cx - sx) * (top - sy) / (cy - sy) + sx);
                sy = top;
            } else if (sy > bottom) {
                sx = (short)((cx - sx) * (sy - bottom) / (sy - cy) + sx);
                sy = bottom;
            }
            put_pixel(sx, (short)(sy - 5), 12);
            set_color(12);
            draw_line((short)(sx - 1), (short)(sy - 4), (short)(sx + 1), (short)(sy - 4));
            draw_line((short)(sx - 2), (short)(sy - 3), (short)(sx + 2), (short)(sy - 3));
            draw_line((short)(sx - 3), (short)(sy - 2), (short)(sx + 3), (short)(sy - 2));
            draw_line((short)(sx - 4), (short)(sy - 1), (short)(sx + 4), (short)(sy - 1));
            draw_line((short)(sx - 5), sy, (short)(sx + 5), sy);
            draw_line((short)(sx - 4), (short)(sy + 1), (short)(sx + 4), (short)(sy + 1));
            draw_line((short)(sx - 3), (short)(sy + 2), (short)(sx + 3), (short)(sy + 2));
            draw_line((short)(sx - 2), (short)(sy + 3), (short)(sx + 2), (short)(sy + 3));
            draw_line((short)(sx - 1), (short)(sy + 4), (short)(sx + 1), (short)(sy + 4));
            put_pixel(sx, (short)(sy + 5), 12);
            break;
        case 2:
            set_color(o->color);
            melee_iso_project(camx, camy, *view_angle, o->old.x - o->vel.x,
                              o->old.y - o->vel.y, 0, &ex, &ey);
            ex = (short)(ex + cx);
            ey = (short)(ey + cy);
            draw_line(sx, sy, ex, ey);
            if (z > 75) {
                draw_line((short)(sx + 1), sy, (short)(ex + 1), ey);
                draw_line(sx, (short)(sy + 1), ex, (short)(ey + 1));
                draw_line((short)(sx + 1), (short)(sy + 1), (short)(ex + 1), (short)(ey + 1));
            }
            break;
        default:
        box:
            set_color((short)(o->color ? o->color : 0xF));
            fill_rect_engine((short)(sx - 10), (short)(sy - 10), (short)(sx + 10),
                             (short)(sy + 10), 2);
            break;
        }
    }
    /* PORT-ONLY, and it was the "black square over the top panel": the HUD of a
     * battle is *screen space* (rows 0..0x17, above the arena), and the port's blit
     * is clip-aware (`blit_clipped`) while the original's is not.  The flat
     * renderer ends with `reset_clip_rect()` for exactly that reason
     * (`melee_render_2d_scene`, game_melee_view.c:204); this one did not, so the
     * arena's clip stayed set and the HUD - drawn next, in `melee_redraw_scene` and
     * on every `dat_0c2204` refresh - was cut away whole, leaving the panel's black
     * background. */
    reset_clip_rect();
}

/* --- ../src/misocam.c: melee_camera_iso_update (0x40FA0) -----------------
 * The camera's centre is the two ships' midpoint (the previous one when a ship is
 * gone), and the zoom is their distance, clamped to 700..3000; then the scene is
 * drawn.  The draft is `equiv.py`-matched, so this is its body. */
void melee_camera_iso_update(struct melee_obj *a, struct melee_obj *b)
{
    int x;
    int y;
    int dx;
    int dy;

    x = *look_x;
    y = *look_y;
    if (a != NULL) {
        x = *look_x = a->old.x;
        y = *look_y = a->old.y;
    }
    if (b != NULL) {
        *look_x = b->old.x;
        *look_y = b->old.y;
    }
    if (a == NULL) {
        x = *look_x;
        y = *look_y;
    }
    dx = *look_x - x;
    dy = *look_y - y;
    WRAP(dx);
    WRAP(dy);
    x = abs(dx) >> 16;
    y = abs(dy) >> 16;
    *iso_zoom = (short)isqrt32((unsigned)(x * x + y * y));
    if (*iso_zoom > 3000)
        *iso_zoom = 3000;
    else if (*iso_zoom < 700)
        *iso_zoom = 700;
    melee_render_iso_scene(a, b, 0x13F, 0xFC, 0x18, 0x1DF);
}

/* --- the two switches the hot keys need -------------------------------- */
/* F5's "we are leaving the flat view" byte (`dat_0c197a`): the original clears it
 * when it turns the 3D view on. */
void melee_view_entering_iso(void)
{
    if (view_new != NULL)
        *view_new = 0;
}
