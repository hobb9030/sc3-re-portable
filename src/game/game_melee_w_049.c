/* The weapons module, 0x49660-0x49FD0: a mechanical translation of `projimp.c`, `wip/projwip.c`
 * of ../src (whose bodies are the reconstruction's).  See
 * game_melee_w_globals.h for the globals and game_melee_w_api.h for the
 * prototypes; the port renamed the types and left the arithmetic alone.
 */
#include "game_melee_w_api.h"
#include "game_melee_w_globals.h"

/* The bodies below are translations of the reconstruction's own C, which
 * the original's compiler accepted as written: a whole number stored into a
 * byte, a signed value compared with an unsigned one, one pointer type where
 * another is expected.  The port keeps the arithmetic of the original and
 * leaves the types alone, so the warnings MSVC raises about exactly those
 * idioms are silenced here - in these files and nowhere else. */
#if defined(_MSC_VER)
#pragma warning(disable: 4018 4047 4100 4101 4113 4133 4244 4245 4701 4706)
#endif

int sub_049660(struct melee_obj *o, unsigned char *ang)
{
    int best;
    struct melee_obj *p;
    int dy;
    int ok;
    unsigned short a;
    int dx;
    struct melee_obj *n;
    short best_ang;
    int d;

    best_ang = -1;
    best = 0;
    p = o->f43;
    if (p) {
        n = 0;
        goto examine;
    }
    for (p = melee_object_first(); p; p = n) {
        n = p ? p->next : 0;
        if (!(p->flags & 4))
            continue;
        if ((p->flags & 3) == (o->flags & 3))
            continue;
        ok = entity_get_class(p) != (char)3 || entity_get_color(p);
        if (!ok)
            continue;
    examine:
        if (!p->life)
            continue;
        if (p->owner->crew <= 0)
            continue;
        if (o->flags & 0x800) {
            dx = p->pos.x - o->pos.x;
            dy = p->pos.y - o->pos.y;
        } else {
            dx = p->old.x - o->old.x;
            dy = p->old.y - o->old.y;
        }
        dx = coord_delta_wrap_x(dx);
        dy = coord_delta_wrap_y(dy);
        a = (unsigned char)(vec_angle_from_xy(dy, dx) - *ang);
        d = abs(dx) + abs(dy);
        if (best == 0 || d < best) {
            best = d;
            o->f43 = p;
            best_ang = a;
        }
    }
    if (best_ang > 0) {
        if (best_ang == (short)0x80)
            *ang += (melee_rand(0) & 1) ? o->f24 : -o->f24;
        else if (best_ang < (short)0x80)
            *ang += o->f24;
        else
            *ang -= o->f24;
    }
    return best_ang;
}

int sub_0497f0(struct melee_obj *o, unsigned char *ang)
{
    int best;
    struct melee_obj *n;
    int ok;
    unsigned v2;
    int q;
    int vx;
    int oy;
    int dy;
    int d;
    int r;
    int i;
    struct melee_obj *p;
    int py;
    short best_ang;
    int dx;
    int px;
    int vy;
    int t;
    int ox;
    unsigned short a;

    if (o->flags & 0x800) {
        ox = o->pos.x;
        oy = o->pos.y;
    } else {
        ox = o->old.x;
        oy = o->old.y;
    }
    if (o->vel.x < 0x800000)
        v2 = fixsq(o->vel.x) >> 16;
    else
        v2 = (o->vel.x >> 16) * (o->vel.x >> 16);
    if (o->vel.y < 0x800000)
        v2 += fixsq(o->vel.y) >> 16;
    else
        v2 += (o->vel.y >> 16) * (o->vel.y >> 16);
    best = 0;
    best_ang = -1;
    p = o->f43;
    if (p) {
        n = 0;
        goto examine;
    }
    for (p = melee_object_first(); p; p = n) {
        n = p ? p->next : 0;
        if (!(p->flags & 4)) {
            if (!(o->flags & 4))
                continue;
            if (!(p->flags & 0xC000))
                continue;
        }
        if ((p->flags & 3) == (o->flags & 3))
            continue;
        ok = entity_get_class(p) != (char)3 || entity_get_color(p);
        if (!ok)
            continue;
    examine:
        if (!p->life)
            continue;
        if (p->owner->crew <= 0)
            continue;
        if (p->flags & 0x800) {
            px = p->pos.x;
            py = p->pos.y;
        } else {
            px = p->old.x;
            py = p->old.y;
        }
        vec_get(&p->vel, &vx, &vy);
        for (i = 1; (t = (unsigned short)i) <= 0x40; i++) {
            px = coord_wrap_x(px + vx);
            py = coord_wrap_y(py + vy);
            melee_draw_world_line(ox, oy, px, py, 0xE);
            dx = coord_delta_wrap_x(px - ox);
            dy = coord_delta_wrap_y(py - oy);
            q = abs(dx) >> 16;
            r = abs(dy) >> 16;
            if ((unsigned)(q * q + r * r) <= t * t * v2)
                break;
        }
        a = (unsigned char)(vec_angle_from_xy(dy, dx) - *ang);
        d = abs(dx) + abs(dy);
        if (best == 0 || d < best) {
            best = d;
            o->f43 = p;
            best_ang = a;
        }
    }
    if (best_ang > 0) {
        if (best_ang == (short)0x80)
            *ang = *ang + ((melee_rand(0) & 1) ? o->f24 : -o->f24);
        else if (best_ang < (short)0x80)
            *ang += o->f24;
        else
            *ang -= o->f24;
    }
    return best_ang;
}

void sub_049f30(struct melee_obj *o)
{
    struct melee_obj *t;
    unsigned char a;
    int d;

    entity_set_color(o, entity_get_color(o) ^ 8);
    o->flags |= 0x20;
    t = o->f43;
    if (!t) {
        if (o->owner && o->owner->crew) {
            o->f43 = o->owner->ent;
        } else {
            a = 0;
            sub_049660(o, &a);
        }
    }
    if (t) {
        d = coord_delta_wrap_x(t->old.x - o->old.x);
        if (d > 0)
            o->pos.x += 0x40000;
        else if (d < 0)
            o->pos.x -= 0x40000;
        d = coord_delta_wrap_y(t->old.y - o->old.y);
        if (d > 0)
            o->pos.y += 0x40000;
        else if (d < 0)
            o->pos.y -= 0x40000;
    }
}

void sub_049fd0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_ship *s;

    s = by->owner;
    if ((by->flags & 4) && by->life >= 1 && o->hp > 0 && !(s->side & 0x40)) {
        play_sfx(0xEC2, 1, 0);
        ship_add_crew(s, 1);
    }
    o->hp = 0;
    o->life = 0;
    o->flags |= 0xD0;
}

