/* Battle collisions: whether two objects meet, and what the meeting does.
 *
 *   ../src/wip/mcollwip.c  melee_check_collision   (0x3D140) - swept sprite
 *                          boxes first, then a pixel test in sixths of a frame
 *                          or a ray against a sprite in quarters;
 *   ../src/wip/mpixwip.c   melee_sprites_overlap   (0x3FE10) - the pixels of two
 *                          sprites in their common box;
 *   ../src/mpixhit.c       melee_ray_hit_test      (0x400A0) - a ray walked over
 *                          a sprite with Bresenham's steps;
 *   ../src/mcollide.c      melee_collision_response (0x3D890) - the bounce of
 *                          two objects, shared by mass.
 *
 * The kind of a pair comes from the image's `class_collision_kind` (0x0C1970),
 * or-ed over the two objects' classes: 4 is a pixel test, 6 is a ray against a
 * sprite, anything else never collides (a point, a line, two beams).
 *
 * The pixel scratch is the image's own buffer (0x0E6070), exactly the way the
 * original uses it: it is only ever read after being filled in the same call.
 */
#include "game_melee_battle.h"
#include "game_trace.h"     /* the oracle's trace of a collision's inputs */

#include "sc3/sc3_fixed.h"

#include <stdlib.h>
#include <string.h>

#define VA_COLLISION_KIND 0x000C1970u
#define VA_PIXEL_SCRATCH  0x000E6070u

/* `dat_0e6070`: 8100 pixels are the most one test copies (0x1FA4). */
static unsigned char *pixel_scratch(void)
{
    return melee_image + (VA_PIXEL_SCRATCH - melee_image_base);
}

static int collision_kind_of(int cls)
{
    if (cls < 0 || cls > 31)
        return 0;
    return *(unsigned char *)(melee_image + (VA_COLLISION_KIND - melee_image_base) + cls);
}

/* --- ../src/wip/mpixwip.c ------------------------------------------------ */
int melee_sprites_overlap(int x0, int y0, int x1, int y1, int ax, int ay,
                          struct surface *sa, int bx, int by, struct surface *sb,
                          melee_hitpt *at)
{
    short h;
    short px;
    short py;
    short i;
    short j;
    short k;
    unsigned char *p;
    unsigned char *buf;
    unsigned char *s;
    unsigned char *d;
    unsigned char *q;
    unsigned short w;

    w = (unsigned short)(fixmul(x1 - x0 + 0x10000, 0x5D63) >> 16);
    h = (short)(fixmul(y1 - y0 + 0x10000, 0x5D63) >> 16);
    if ((short)w < 1 || h < 1)
        return 0;
    if ((unsigned)((short)w * h) > 0x1FA4) {
        at->x = (x0 + x1) / 2;
        at->y = (y0 + y1) / 2;
        return 1;
    }
    buf = pixel_scratch();
    px = (short)(fixmul(x0 - ax, 0x5D63) >> 16);
    if (px < 0)
        px = 0;
    py = (short)(fixmul(y0 - ay, 0x5D63) >> 16);
    if (py < 0)
        py = 0;
    s = *sa->pixels + px + py * sa->w;
    d = buf;
    for (i = 0; i < (short)h; i++) {
        memcpy(d, s, (size_t)(short)w);
        s += sa->w;
        d += (short)w;
    }
    px = (short)(fixmul(x0 - bx, 0x5D63) >> 16);
    if (px < 0)
        px = 0;
    py = (short)(fixmul(y0 - by, 0x5D63) >> 16);
    if (py < 0)
        py = 0;
    p = buf;
    q = *sb->pixels + px + py * sb->w;
    for (k = 0; k < (short)h; k++) {
        d = p;
        s = q;
        for (j = 0; j < (short)w; j++) {
            if (*d != 0xFF && *s != 0xFF) {
                at->x = (x0 + x1) / 2;
                at->y = (y0 + y1) / 2;
                return 1;
            }
            d += 1;
            s++;
        }
        q += sb->w;
        p += (short)w;
    }
    return 0;
}

/* --- ../src/mpixhit.c ---------------------------------------------------- */
int melee_ray_hit_test(int x0, int y0, int x1, int y1, int bx, int by,
                       struct surface *sp, melee_hitpt *at)
{
    int dy;
    int dx2;
    int dy2;
    int dx;
    int err;
    int n;
    short px;
    short py;
    short sx;
    short sy;
    unsigned char *p;
    unsigned char *first, *end;     /* the sprite's pixels (PORT-ONLY bound) */

    dx = (short)(fixmul(abs(x1 - x0), 0x5D63) >> 16);
    dy = (short)(fixmul(abs(y1 - y0), 0x5D63) >> 16);
    if (dx < 1 && dy < 1)
        return 0;
    px = (short)(fixmul(x0 - bx, 0x5D63) >> 16);
    if (px < 0)
        px = 0;
    py = (short)(fixmul(y0 - by, 0x5D63) >> 16);
    if (py < 0)
        py = 0;
    /* PORTING.md item 5, and the oracle's first real find: the image clamps the
     * ray's start only *below* (`< 0 -> 0`) and then reads `*sp->pixels + px +
     * py * sp->w` even when that lands past the sprite's last row or column.
     * Under DOS the bytes behind a sprite are whatever its memory block holds
     * and never change, so the original's answer is stable; on a host they are
     * the next heap allocation, which made a battle replay differently in about
     * one run out of seven (`--melee --loop`: 2278 frames usually, 2438
     * sometimes - same seed, same RNG state, byte-identical objects).  Clamping
     * the start to the sprite's own extent is the documented bounds check. */
    if (px >= (short)sp->w)
        px = (short)(sp->w - 1);
    if (py >= (short)sp->h)
        py = (short)(sp->h - 1);
    p = *sp->pixels + px + py * sp->w;
    first = *sp->pixels;
    end = first + (size_t)sp->w * sp->h;
    sx = (short)(x1 - x0 >= 0 ? 1 : -1);
    sy = (short)(y1 - y0 >= 0 ? 1 : -1);
    dx2 = dx * 2;
    dy2 = dy * 2;
    if (dx >= dy) {
        err = dy2 - dx;
        for (n = 0; n <= dx; n++) {
            /* PORT-ONLY: the walk itself is not clamped in the image either and
             * reads on past the sprite's last row; past it is transparent here */
            if (p < first || p >= end)
                return 0;
            if (*p != 0xFF) {
                at->x = x0;
                at->y = y0;
                return 1;
            }
            while (err >= 0) {
                y0 += fixmul(sy << 16, 0x2BDC1);
                p += sy * sp->w;
                err -= dx2;
            }
            x0 += fixmul(sx << 16, 0x2BDC1);
            p += sx;
            err += dy2;
        }
    } else {
        err = dx2 - dy;
        for (n = 0; n <= dy; n++) {
            if (p < first || p >= end)      /* PORT-ONLY, as above */
                return 0;
            if (*p != 0xFF) {
                at->x = x0;
                at->y = y0;
                return 1;
            }
            while (err >= 0) {
                x0 += fixmul(sx << 16, 0x2BDC1);
                p += sx;
                err -= dy2;
            }
            y0 += fixmul(sy << 16, 0x2BDC1);
            p += sy * sp->w;
            err += dx2;
        }
    }
    return 0;
}

/* --- ../src/wip/mcollwip.c ----------------------------------------------- */
#define MIN2(a, b) ((a) < (b) ? (a) : (b))
#define MAX2(a, b) ((a) > (b) ? (a) : (b))

/* A 16.16 coordinate and its whole part (the original's `union fix`). */
union melee_fix {
    int v;
    struct {
        unsigned short f;
        short i;
    } p;
};

unsigned short melee_check_collision(struct melee_obj *a, struct melee_obj *b,
                                     unsigned short steps, melee_hitpt *at)
{
    int x1;
    struct surface *sa;
    int x0;
    struct surface *sb;
    struct srect r_[2];
    int y1;
    int ay0;
    int slope;
    int y0;
    int ax1;
    int bx0;
    int by0;
    struct melee_obj *t;
    int ay1;
    int by1;
    int ax0;
    int l;
    long tp;
    int ab;
    int r;
    int rx0;
    int at_;
    int ar;
    int bt;
    int al;
    int rx1;
    int ry0;
    int ry1;
    signed char kind;
    int u0;
    int v0;
    int u1;
    int v1;
    int bx1;
    unsigned short i;
    unsigned short j;
    union melee_fix ay;
    union melee_fix ax;
    union melee_fix bx;
    union melee_fix by;

    if (coord_delta_wrap_x(b->old.x - a->old.x) > 0x2710000)
        return 0;
    if (coord_delta_wrap_y(b->old.y - a->old.y) > 0x2710000)
        return 0;
    kind = (signed char)(collision_kind_of(a->cls) | collision_kind_of(b->cls));
    switch (kind) {
    case 2:
        return 0;
    case 4:
        break;
    case 6:
        if (a->cls == (char)2) {
            t = a;
            a = b;
            b = t;
        }
        break;
    default:
        return 0;
    }
    ay.v = a->old.y;
    ax.v = a->old.x;
    bx.v = b->old.x;
    by.v = b->old.y;
    if (bx.v - ax.v > 0x13880000)
        ax.p.i += 10000;
    else if (ax.v - bx.v > 0x13880000)
        bx.p.i += 10000;
    if (by.v - ay.v > 0x13880000)
        ay.p.i += 10000;
    else if (ay.v - by.v > 0x13880000)
        by.p.i += 10000;

    r = ax.v;
    l = ax.v;
    tp = ay.v;
    sa = entity_get_sprite_rect(a, &r_[1]);
    l += r_[1].x0 << 16;
    tp += r_[1].y0 << 16;
    r += r_[1].x1 << 16;
    bt = ay.v + (r_[1].y1 << 16);
    al = MIN2(l, l + a->vel.x);
    at_ = MIN2(tp, tp + a->vel.y);
    ar = MAX2(r, r + a->vel.x);
    ab = MAX2(bt, bt + a->vel.y);
    r = l = bx.v;
    bt = by.v;
    sb = entity_get_sprite_rect(b, &r_[0]);
    l += r_[0].x0 << 16;
    bt += r_[0].y1 << 16;
    r += r_[0].x1 << 16;
    tp = by.v + (r_[0].y0 << 16);
    l = MIN2(l, l + b->vel.x);
    tp = MIN2(tp, tp + b->vel.y);
    r = MAX2(r, r + b->vel.x);
    bt = MAX2(bt, bt + b->vel.y);
    if (r < al || l > ar || bt < at_ || tp > ab)
        return 0;
    if (game_trace_enabled()) {
        unsigned ph = 2166136261u;
        unsigned n = 0;
        unsigned k;

        if (sa != NULL && sa->pixels != NULL)
            for (k = 0; k < (unsigned)(sa->w * sa->h) && k < 65536u; k++)
                ph = (ph ^ (*sa->pixels)[k]) * 16777619u;
        (void)n;
        game_trace_line("C kind=%d acls=%d bcls=%d sa=%d sb=%d steps=%d"
                        " aold=%d,%d bold=%d,%d aframe=%d aset=%d aface=%d"
                        " sw=%d sh=%d ph=%08x",
                        (int)kind, (int)a->cls, (int)b->cls, sa != NULL, sb != NULL,
                        (int)steps, a->old.x, a->old.y, b->old.x, b->old.y,
                        (int)a->frame, a->set != NULL, (int)a->facing,
                        sa != NULL ? (int)sa->w : -1, sa != NULL ? (int)sa->h : -1, ph);
    }
    if (!sa || (b->cls != 2 && !sb))
        return 1;

    if (kind == 4) {
        for (i = 1; i <= steps * 6; i++) {
            ax1 = ax.v + (r_[1].x1 << 16);
            ax0 = ax.v + (r_[1].x0 << 16);
            bx0 = bx.v + (r_[0].x0 << 16);
            bx1 = bx.v + (r_[0].x1 << 16);
            if (ax0 <= bx1 && bx0 <= ax1) {
                ay1 = ay.v + (r_[1].y1 << 16);
                ay0 = ay.v + (r_[1].y0 << 16);
                by0 = by.v + (r_[0].y0 << 16);
                by1 = by.v + (r_[0].y1 << 16);
                if (ay0 <= by1 && by0 <= ay1) {
                    x0 = ax0 > bx0 ? ax0 : bx0;
                    y0 = ay0 > by0 ? ay0 : by0;
                    x1 = ax1 < bx1 ? ax1 : bx1;
                    y1 = ay1 < by1 ? ay1 : by1;
                    if (melee_sprites_overlap(x0, y0, x1, y1, ax0, ay0, sa, bx0, by0, sb, at))
                        return (unsigned short)((i + 5) / 6);
                }
            }
            ax.v += a->vel.x / 6;
            ay.v += a->vel.y / 6;
            bx.v += b->vel.x / 6;
            by.v += b->vel.y / 6;
        }
        return 0;
    }

    for (j = 1; j <= steps * 4; j++) {
        rx0 = ax.v + (r_[1].x0 << 16);
        rx1 = ax.v + (r_[1].x1 << 16);
        ry0 = (r_[1].y0 << 16) + ay.v;
        ry1 = ay.v + (r_[1].y1 << 16);
        u0 = bx.v;
        u1 = u0 + b->vel.x;
        v0 = by.v;
        v1 = v0 + b->vel.y;
        if (u1 == u0) {
            if (u0 < rx0 || u0 > rx1)
                goto next;
            if (v0 < ry0) {
                if (v1 < ry0)
                    goto next;
                v0 = ry0;
            } else if (v1 < ry0) {
                v1 = ry0;
            }
            if (v0 > ry1) {
                if (v1 > ry1)
                    goto next;
                v0 = ry1;
            } else if (v1 > ry1) {
                v1 = ry1;
            }
        } else {
            if (u0 < rx0 && u1 < rx0)
                goto next;
            if (u0 > rx1 && u1 > rx1)
                goto next;
            slope = fixdiv(v1 - v0, u1 - u0);
            if (u0 < rx0) {
                v0 += fixmul(slope, rx0 - u0);
                u0 = rx0;
            }
            if (u1 < rx0) {
                v1 += fixmul(slope, rx0 - u1);
                u1 = rx0;
            }
            if (u0 > rx1) {
                v0 -= fixmul(slope, u0 - rx1);
                u0 = rx1;
            }
            if (u1 > rx1) {
                v1 -= fixmul(slope, u1 - rx1);
                u1 = rx1;
            }
            if (v0 < ry0) {
                if (v1 < ry0)
                    goto next;
                u0 += fixdiv(ry0 - v0, slope);
                v0 = ry0;
            } else if (v1 < ry0) {
                u1 += fixdiv(ry0 - v1, slope);
                v1 = ry0;
            }
            if (v0 > ry1) {
                if (v1 > ry1)
                    goto next;
                u0 -= fixdiv(v0 - ry1, slope);
                v0 = ry1;
            } else if (v1 > ry1) {
                u1 -= fixdiv(v1 - ry1, slope);
                v1 = ry1;
            }
        }
        if (melee_ray_hit_test(u0, v0, u1, v1, rx0, ry0, sa, at)) {
            if (a->cls != 1) {
                b->pos.x = at->x;
                b->pos.y = at->y;
                b->vel.x = at->x - bx.v;
                b->vel.y = at->y - by.v;
            }
            return (unsigned short)((j + 3) / 4);
        }
next:
        ax.v += a->vel.x / 4;
        ay.v += a->vel.y / 4;
    }
    return 0;
}

/* --- ../src/mcollide.c --------------------------------------------------- */
void melee_collision_response(struct melee_obj *a, struct melee_obj *b)
{
    short v;
    int avx, avy, bvx, bvy;
    int dx, dy;
    short mb, ma;
    unsigned short speed;
    unsigned char ang, back;

    ang = (unsigned char)vec_angle_from_xy(coord_delta_wrap_y(a->pos.y - b->pos.y),
                                           coord_delta_wrap_x(a->pos.x - b->pos.x));
    back = (unsigned char)(ang + 0x80);
    vec_get(&a->vel, &avx, &avy);
    vec_get(&b->vel, &bvx, &bvy);
    dx = abs(avx - bvx);
    dy = abs(avy - bvy);
    speed = (unsigned short)isqrt32((unsigned)(((dx + 0x8000) >> 16) * ((dx + 0x8000) >> 16)
                                 + ((dy + 0x8000) >> 16) * ((dy + 0x8000) >> 16)));
    if ((short)speed < 2)
        speed = 2;
    ma = (short)a->mass;
    mb = (short)b->mass;
    if (a->mass + 1 <= 100) {
        if (a->flags & 4) {
            a->owner->flags &= 0x3F;
            if (!(a->flags & 0x200)) {
                if (a->wait < 1)
                    a->wait++;
                if (a->wait2 < 3)
                    a->wait2 = (unsigned char)(a->wait2 + 3);
            }
        }
        v = (short)((short)speed * mb / (ma + mb));
        vec_set_xy(&a->vel, fixmul(v << 16, fcos(ang)), fixmul(v << 16, fsin(ang)));
    }
    if (b->mass + 1 <= 100) {
        if (b->flags & 4) {
            b->owner->flags &= 0x3F;
            if (!(b->flags & 0x200)) {
                if (b->wait < 1)
                    b->wait++;
                if (b->wait2 < 3)
                    b->wait2 = (unsigned char)(b->wait2 + 3);
            }
        }
        v = (short)((short)speed * ma / (mb + ma));
        vec_set_xy(&b->vel, fixmul(v << 16, fcos(back)), fixmul(v << 16, fsin(back)));
    }
}

/* 0x3D8A0, the speed of one object, the way melee_collision_response starts. */
short melee_object_speed(struct melee_obj *o)
{
    int x, y;
    unsigned short speed;

    vec_get(&o->vel, &x, &y);
    x = (x + 0x8000) >> 16;
    y = (y + 0x8000) >> 16;
    speed = (unsigned short)isqrt32((unsigned)(x * x + y * y));
    return (short)(speed >> 6);
}
