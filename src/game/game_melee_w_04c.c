/* The weapons module, 0x4C050-0x4CC90: a mechanical translation of `w4c050.c`, `w4c5f0.c`, `w4c7b0.c`, `w4cad0.c`, `w4cc80.c`, `wip/w4bdwip.c`, `wip/w4cawip.c`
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

void sub_04c050(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t;
    int dx, dy, adx, ady;
    unsigned char ang;

    s = o->owner;
    adx = -1;
    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if (!(t->obj->flags & 0x400)) {
            t->mode = 0;
        } else if (t->obj->mass || (t->obj->flags & 0x4000)) {
            t->dist >>= 1;
            if (t->dist == 0)
                t->dist = 1;
            if (t->obj->mass)
                t->obj = 0;
            else
                t->mode = 0;
        }
    }
    if (a->ship.obj && (q = a->ship.obj->owner)) {
        if (!(q->side & 0x20)) {
            if (!(q->side & 0x2000))
                a->ship.mode = 0;
            else
                a->ship.mode = 2;
        } else {
            a->ship.mode = 1;
        }
    }
    sub_048c00(o, a, x);
    s->keys &= ~0x10;
    t = &a->ship;
    q = t->obj ? t->obj->owner : 0;
    if (s->special_wait == 0 && t->obj && t->dist < 50 || q && (q->side & 0x2000)) {
        dx = coord_delta_wrap_x(o->pos.x - t->obj->pos.x);
        adx = abs(dx) >> 16;
        dy = coord_delta_wrap_y(o->pos.y - t->obj->pos.y);
        ady = abs(dy) >> 16;
        ang = vec_angle_from_xy(dy, dx);
        if ((t->dist < 15 || ang - t->obj->vel.angle + 0x20 < 0x40) && ang - o->facing + 0x20 < 0x40)
            s->keys |= 0x10;
    }
    if (s->weapon_wait == 0 && t->obj) {
        if (adx == -1) {
            adx = abs(coord_delta_wrap_x(o->pos.x - t->obj->pos.x)) >> 16;
            ady = abs(coord_delta_wrap_y(o->pos.y - t->obj->pos.y)) >> 16;
        }
        if (adx <= 100 && ady <= 100 && adx * adx + ady * ady <= 10000 && !(q->side & 0x2000)) {
            s->keys |= 8;
            if (s->regen_wait < 8)
                s->keys &= ~0x10;
        }
    }
}

void sub_04c290(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    s->special_reload = 0;
    if (s->weapon_wait == 1 && entity_get_sprite_set_idx(o) == (char)0x1E) {
        o->hit = ship_on_hit;
        entity_set_sprite_set(o, 0x1D);
        play_sfx(s->sfx[0], 1, 0);
    }
    if (s->weapon_wait == 0 && (s->keys & 8) && s->energy >= 5)
        play_sfx(s->sfx[0], 1, 0);
}

void sub_04c310(struct melee_obj *o)
{
    struct melee_obj *t, *ship;
    struct melee_ship *s;

    t = o->f43;
    s = o->owner;
    if (t) {
        switch (o->life) {
        case 5:
        case 7:
        case 9:
        case 11:
        case 13:
        case 15:
            entity_take_damage(t, 1);
            break;
        case 20:
            if (s)
                play_sfx(s->sfx[1], 1, 0);
            break;
        }
        if (s && (ship = s->ent) && s->crew > 0) {
            ship->pos.x = coord_wrap_x(t->pos.x + o->vel.x);
            ship->pos.y = coord_wrap_y(t->pos.y + o->vel.y);
            ship->facing = t->facing + o->facing;
            s->keys &= ~7;
            if (o->life == 1) {
                ship->hit = ship_on_hit;
                entity_set_sprite_set(ship, 0x1D);
            }
        }
    } else {
        o->life = 0;
        o->flags |= 0x10;
        if (s && (ship = s->ent)) {
            ship->hit = ship_on_hit;
            entity_set_sprite_set(ship, 0x1D);
        }
    }
}

void sub_04c420(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e, *found;
    int x, y, ok;
    unsigned ax, ay;

    s = o->owner;
    if (s->crew && ++s->special_reload > 6) {
        found = 0;
        for (e = o->prev; e; e = e ? e->prev : 0) {
            if (!(e->flags & 4) && (o->flags & 3) == (e->flags & 3))
                found = e;
        }
        if (found) {
            found->life = 0;
            found->flags |= 0x10;
        }
        return;
    }
    o->life++;
    if (o->wait == 0) {
        entity_next_frame(o);
        o->wait = 1;
    } else {
        o->wait--;
    }
    vec_get(&o->vel, &x, &y);
    if (x || y) {
        x -= x >> 3;
        y -= y >> 3;
        if (abs(x) < 0x10000 && abs(y) < 0x10000)
            y = x = 0;
        vec_set_xy(&o->vel, x, y);
    }
    e = melee_get_other_ship(s->ent);
    if (!e)
        return;
    ok = entity_get_class(e) != (char)3 || entity_get_color(e);
    if (ok) {
        x = coord_delta_wrap_x(e->pos.x - o->pos.x);
        y = coord_delta_wrap_y(e->pos.y - o->pos.y);
        ax = abs(x) >> 16;
        ay = abs(y) >> 16;
        if (ax <= 1000 && ay <= 1000 && ax * ax + ay * ay <= 1000000)
            sub_04be30(o, e);
    }
}

void sub_04c5f0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    unsigned char a;
    int dx, dy;
    struct melee_obj *g;

    if (by->flags & 4) {
        dx = coord_delta_wrap_x(at.x - o->old.x);
        a = vec_angle_from_xy(coord_delta_wrap_y(at.y - o->old.y), dx);
        if (a - o->facing + 0x20 < 0x40) {
            dx = coord_delta_wrap_x(o->old.x - by->old.x);
            dy = coord_delta_wrap_x(o->old.y - by->old.y);
            o->facing = a;
            g = melee_object_new(dat_0a99f4);
            g->update = sub_04c310;
            g->flags = o->flags & 3 | 0x2440;
            g->facing = a - by->facing;
            g->life = 0x14;
            g->vel.x = dx - (dx >> 2);
            g->vel.y = dy - (dy >> 2);
            g->owner = o->owner;
            g->f43 = by;
            entity_set_class(g, 0);
            melee_object_insert_before(g, o);
            o->hit = ship_on_hit;
            o->flags |= 0x80;
            return;
        }
        ship_on_hit(o, by, at);
    } else {
        ship_on_hit(o, by, at);
    }
}

void sub_04c720(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -3)) {
        sub_04bd60(o);
        s->special_wait = 10;
        play_sfx(s->sfx[2], 1, 0);
    }
}

void sub_04c770(struct melee_obj *o)
{
    o->owner->f1e = 6;
    o->owner->turn_rate = 0xC;
}

char sub_04c790(void)
{
    return 0x14;
}

int sub_04c7a0(void)
{
    return 1000;
}

unsigned char sub_04c7b0(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    struct melee_obj t;
    unsigned char a;
    int r;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x2A;
    m.speed = 0x50;
    m.hp = 1;
    m.mass = 1;
    m.life = o->owner->f1c ? 15 : 10;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x23;
    m.f47 = 0;
    t = *o;
    t.life = 10;
    a = t.facing;
    t.vel.x = fixmul(0xA00000, fcos(a));
    t.vel.y = fixmul(0xA00000, fsin(a));
    r = sub_0497f0(&t, &a);
    if (r > 0)
        m.facing += r;
    *out = weapon_spawn_missile(&m);
    return 1;
}

void sub_04c8e0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t;

    s = o->owner;
    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if (!(t->obj->flags & 0x400)) {
            t->mode = 0;
        } else if (t->obj->mass || (t->obj->flags & 0x4000)) {
            t->dist >>= 1;
            if (t->dist == 0)
                t->dist = 1;
            if (t->obj->mass)
                t->obj = 0;
            else
                t->mode = 0;
        }
    }
    if (a->ship.obj && (q = a->ship.obj->owner)) {
        if (!(q->side & 0x20)) {
            if (!(q->side & 0x2000))
                a->ship.mode = 0;
            else
                a->ship.mode = 2;
        }
    }
    sub_048c00(o, a, x);
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        if (s->crew < s->max_crew && s->energy >= 2 && (!a->ship.obj || a->ship.dist > 24) && !(s->keys & 8))
            s->keys |= 0x10;
        else
            s->keys &= ~0x10;
    }
}

void sub_04c9f0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->crew < s->max_crew || s->special_wait > 0) {
        s->flags &= ~8;
        s->keys &= ~8;
    }
}

void sub_04ca30(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && s->crew < s->max_crew && ship_add_energy(s, -2)) {
        play_sfx(s->sfx[2], 1, 0);
        ship_add_crew(s, 1);
        s->special_wait = s->special_reload;
    }
}

void sub_04ca90(struct melee_obj *o)
{
    o->owner->regen_reload = 5;
    o->owner->max_energy = o->owner->energy = 0x14;
}

char sub_04cab0(void)
{
    return 0x28;
}

int sub_04cac0(void)
{
    return 1000;
}

unsigned char sub_04cad0(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_ship *s;
    struct melee_missile m;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x50;
    m.speed = 0x23;
    m.hp = 2;
    m.mass = 1;
    m.life = 0x40;
    m.update = sub_04cc90;
    m.wait2 = 1;
    m.sprite = 0x25;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->owner = s;
    (*out)->hit = sub_04d1c0;
    (*out)->wait2 = 0;
    s->sfx[0] = (melee_rand(0) & 1 ? 1 : 0) + 0xE8A;
    return 1;
}

void sub_04cb90(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_aitgt *t;

    s = o->owner;
    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if (!(t->obj->flags & 0x400)) {
            t->mode = 0;
        } else if (t->obj->mass || (t->obj->flags & 0x4000)) {
            t->dist >>= 1;
            if (t->dist == 0)
                t->dist = 1;
            if (t->obj->mass)
                t->obj = 0;
            else
                t->mode = 0;
        }
    }
    a->ship.mode = 2;
    sub_048c00(o, a, x);
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        if (a->ship.obj && a->ship.dist < 0x16)
            s->keys |= 0x10;
    }
    if (s->weapon_wait == 0) {
        s->keys &= ~8;
        if (!(s->keys & 0x10) && s->special_reload < 0x10)
            s->keys |= 8;
    }
}

void sub_04cc80(struct melee_obj *o)
{
    o->owner->special_reload = 0;
}

void sub_04cc90(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e, *found, *planet, *tgt;
    int ay, ok, dy, off, ax, dx;
    unsigned r, d, d2, best;
    unsigned short side, a, f;
    unsigned char nang, tang, ang2, b;
    short rel;

    o->life++;
    s = o->owner;
    if (!s || !s->crew)
        return;
    if (++s->special_reload > 16) {
        found = 0;
        for (e = o->prev; e; e = e ? e->prev : 0) {
            if (!(e->flags & 4) && s == e->owner)
                found = e;
        }
        if (found) {
            found->life = 0;
            found->flags |= 0x10;
        }
        return;
    }
    if (o->wait2 > 0) {
        o->wait2--;
        return;
    }
    planet = 0;
    nang = 0;
    tgt = 0;
    best = -1;
    tang = 0;
    side = o->flags & 3;
    for (e = melee_object_first(); e; e = e ? e->next : 0) {
        f = e->flags & 3;
        if (e->mass > 100) {
            dx = coord_delta_wrap_x(e->pos.x - o->pos.x);
            dy = coord_delta_wrap_y(e->pos.y - o->pos.y);
            vec_angle_from_xy(dy, dx);
            ax = abs(dx) >> 16;
            ay = abs(dy) >> 16;
            if ((unsigned)(ax * ax + ay * ay) < 90000) {
                planet = e;
                nang = vec_angle_from_xy(dy, dx);
            }
            continue;
        }
        if (f == 0 || f == side)
            continue;
        if (e->mass == 0 && !(e->flags & 0x4000))
            continue;
        if ((e->flags & 4) && (e->flags & 0x400))
            continue;
        ok = entity_get_class(e) != (char)3 || entity_get_color(e);
        if (!ok)
            continue;
        dx = coord_delta_wrap_x(e->pos.x - s->ent->pos.x);
        dy = coord_delta_wrap_y(e->pos.y - s->ent->pos.y);
        a = vec_angle_from_xy(dy, dx);
        ax = abs(dx) >> 16;
        ay = abs(dy) >> 16;
        d = ax * ax + ay * ay;
        if (d <= 0x3200 || d >= best)
            continue;
        if (!(e->flags & 0xC004)) {
            ax = abs(e->vel.x) >> 16;
            ay = abs(e->vel.y) >> 16;
            if ((unsigned)(ax * ax + ay * ay) >= 0x396C)
                continue;
        }
        tgt = e;
        best = d;
        tang = a;
    }
    if (tgt) {
        ang2 = tang;
        r = isqrt32(best);
        if (r > 0x1130)
            r >>= 1;
        else if (r > 0x898)
            r = 0x898;
        off = ((s->special_reload & 1) * 2 - 1) * (s->special_reload / 2 * 60) << 16;
        r <<= 16;
        dx = s->ent->pos.x - o->pos.x;
        dx = coord_delta_wrap_x(dx + fixmul(r, fcos(ang2)) - fixmul(off, fsin(ang2)));
        dy = coord_delta_wrap_y(s->ent->pos.y - o->pos.y + fixmul(r, fsin(ang2)) + fixmul(off, fcos(ang2)));
    } else {
        ang2 = (s->special_reload * 32 - 32) / 2 + s->ent->facing;
        dx = coord_delta_wrap_x(fixmul(0x1C20000, fcos(ang2)) + (s->ent->pos.x - o->pos.x));
        dy = coord_delta_wrap_y(fixmul(0x1C20000, fsin(ang2)) + (s->ent->pos.y - o->pos.y));
    }
    b = vec_angle_from_xy(dy, dx);
    rel = (b - nang + 0x140) % 0x100;
    if (planet && rel > 0 && rel < (short)0x80) {
        if (nang - b < 0x80)
            o->facing = nang - 0x40;
        else
            o->facing = nang + 0x40;
        vec_set_polar(&o->vel, 0x460000, o->facing);
        return;
    }
    ax = abs(dx) >> 16;
    ay = abs(dy) >> 16;
    if (isqrt32(ax * ax + ay * ay) > 70) {
        o->facing = b;
        vec_set_polar(&o->vel, 0x460000, b);
        return;
    }
    o->facing = ang2;
    o->pos.x += dx;
    o->pos.y += dy;
    vec_zero(&o->vel);
}

