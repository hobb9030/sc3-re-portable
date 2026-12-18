/* The weapons module, 0x541C0-0x54FE0: a mechanical translation of `w541c0.c`, `w545c0.c`, `w54ab0.c`, `w54c80.c`, `w54cd0.c`, `w54d80.c`, `wip/w53e0wip.c`, `wip/w5479wip.c`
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

void sub_0541c0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_obj *g;
    unsigned char c, l, d, r, a;

    if (by->mass > 100) {
        g = melee_object_new(dat_0a9d20);
        *g = *o;
        entity_set_sprite_set(g, 0x52);
        g->flags &= 0xF7DF;
        g->flags |= 0x20;
        g->pos = g->old;
        c = g->vel.angle;
        d = 0x100 - c;
        g->hit = sub_054310;
        r = c; r += 0x40;
        l = c - 0x40;
        if (d == 0)
            a = !(g->wait & 1) ? r : l;
        else
            a = d <= (unsigned char)0x80 ? l : r;
        g->facing = a;
        vec_set_polar(&g->vel, 0x400000, a);
        melee_object_append(g);
        vec_set_polar(&o->vel, 0x400000, a);
        o->flags |= 0x90;
    } else if (o->owner != by->owner) {
        o->wait2 = 0;
        projectile_impact(o, by, at);
        o->flags |= 0x90;
    } else if (by->flags & 4) {
        play_sfx(0xEC6, 1, 0);
        ship_add_crew(by->owner, 1);
        o->flags |= 0x90;
    }
    if (o->flags & 0x10) {
        o->hp = 0;
        o->flags &= ~0x50;
        o->life = 0;
        o->flags |= 0x40;
        o->owner->special_reload--;
    }
}

void sub_054310(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if (by->mass > 100) {
        play_sfx(0xE76, 1, 0);
        o->flags |= 0x90;
    } else if (o->owner != by->owner) {
        o->wait2 = 0;
        projectile_impact(o, by, at);
        o->flags |= 0x90;
    } else if (by->flags & 4) {
        play_sfx(0xEC6, 1, 0);
        ship_add_crew(by->owner, 1);
        o->flags |= 0x90;
    }
    if (o->flags & 0x10) {
        o->hp = 0;
        o->flags &= ~0x50;
        o->life = 0;
        o->flags |= 0x40;
        o->owner->special_reload--;
    }
}

void sub_0543c0(struct melee_obj *o)
{
    struct melee_ship *s;
    int c, vx;
    unsigned char a, a2;
    int sn, d3;
    struct melee_obj *d;
    int d1, d2;
    unsigned char a1;
    int vy;
    short n;

    s = o->owner;
    a = o->facing + 0x80;
    c = fixmul(0x880000, fcos(a));
    sn = fixmul(0x880000, fsin(a));
    n = (s->crew > 2 ? 1 : 0) + 1;
    a1 = a + 0x20;
    d1 = c - sn;
    a2 = a - 0x20;
    d2 = sn - c;
    d3 = sn + c;
    while (--n != (short)-1) {
        d = melee_object_new(dat_0a9d30);
        ship_add_crew(s, -1);
        melee_object_append(d);
        d->hp = 1;
        d->mass = 0;
        d->wait2 = 7;
        d->flags = o->flags & 3 | 0x4508;
        d->life = 400;
        entity_set_class(d, 4);
        entity_set_sprite_set(d, 0x52);
        d->update = sub_053f60;
        d->commit = 0;
        d->hit = sub_0541c0;
        d->on_death = 0;
        d->old = o->pos;
        d->f47 = 7;
        if (n == 1) {
            a = a1;
            d->wait = 1;
            d->old.x += d1;
            d->old.y += d3;
        } else {
            a = a2;
            d->wait = 2;
            d->old.x += d3;
            d->old.y += d2;
        }
        vx = fixmul(0x400000, fcos(a));
        vy = fixmul(0x400000, fsin(a));
        vec_set_xy(&d->vel, vx, vy);
        d->owner = s;
        d->old.x -= vx;
        d->old.y -= vy;
    }
}

void sub_0545c0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t, *u;
    struct melee_obj *e;

    s = o->owner;
    t = &a->threat;
    a->ship.mode = 0;
    if (t->obj && t->mode == (char)2) {
        if (!(t->obj->flags & 0x4000) || t->dist <= 8) {
            if (!(t->obj->flags & 0x400) || t->obj->mass >= 4 && t->dist == 2 && a->ship.dist > 16)
                t->mode = 0;
        }
    }
    sub_048c00(o, a, x);
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        u = &a->ship;
        e = u->obj;
        if (e) {
            q = e->owner;
            if (s->crew > s->max_crew / 4 && !(q->side & 0x10)) {
                if (s->special_reload < 6 || (unsigned short)q->f47 <= 0x19 && !(SHIP_STATE(q) & 0x40)
                        || u->dist <= 12 && (s->keys & 3) && (signed char)(s->max_energy / 2) <= s->energy)
                    s->keys |= 0x10;
            }
        }
    }
    s->special_reload = 0;
}

void sub_0546f0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->crew > 1 && s->special_wait == 0 && ship_add_energy(s, -8)) {
        play_sfx(0xEC4, 1, 0);
        sub_0543c0(o);
        s->special_wait = 9;
    }
}

void sub_054750(struct melee_obj *o)
{
    o->owner->weapon_reload = 4;
    o->owner->weapon_cost = 4;
}

char sub_054770(void)
{
    return 0x2A;
}

int sub_054780(void)
{
    return 1000;
}

unsigned char sub_054790(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    int i, ox, oy, x1, y1, x2, y2;
    unsigned char a;

    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0;
    m.speed = 0x78;
    m.hp = 1;
    m.mass = 1;
    m.life = 10;
    m.wait2 = 1;
    m.sprite = 0x54;
    m.f47 = 0;
    m.update = 0;
    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            ox = 0x140000;
            oy = -0x800000;
            break;
        case 1:
            ox = 0x400000;
            oy = -0x5C0000;
            break;
        case 2:
            ox = 0x540000;
            oy = -0x480000;
            break;
        }
        a = m.facing + 0x40;
        x1 = fixmul(ox, fcos(a));
        y1 = fixmul(oy, fsin(a));
        x2 = fixmul(ox, fsin(a));
        y2 = fixmul(oy, fcos(a));
        m.x = o->pos.x + (x1 - y1);
        m.y = o->pos.y + (x2 + y2);
        *out++ = weapon_spawn_missile(&m);
        m.x = o->pos.x + (-x1 - y1);
        m.y = o->pos.y + (y2 - x2);
        *out++ = weapon_spawn_missile(&m);
    }
    return 6;
}

void sub_054960(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_aitgt *t;
    short v;

    s = o->owner;
    t = &a->threat;
    if (s->energy == 0) {
        v = 0;
    } else {
        v = -1;
        if (t->obj && t->mode == (char)2) {
            v = 0;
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
                v = 1;
            }
        }
    }
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        if (v) {
            if ((v > 0 || t->obj) && t->dist <= 2
                    && (v > 0 || (t->obj->flags & 4) || sub_0480a0(t->obj, o, 2, 0))
                    && (melee_rand(0) & 3)) {
                s->keys |= 0x10;
                s->keys &= ~8;
            }
            t->obj = 0;
        }
    }
    if (s->energy && a->ship.obj && !(a->ship.obj->owner->side & 0x20))
        a->ship.mode = 0;
    sub_048c00(o, a, x);
}

void sub_054ab0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if (o->life > 1 && (by->flags & 0x400) && by->mass)
        o->life += by->mass;
    ship_on_hit(o, by, at);
}

void sub_054b00(struct melee_obj *o)
{
    struct melee_ship *s;
    unsigned char c;

    if (o->flags & 8)
        o->hit = sub_054ab0;
    s = o->owner;
    if (o->life > 2) {
        ship_add_energy(s, o->life - 2);
        play_sfx(0xEC8, 1, 0);
    }
    if (!(SHIP_STATE(s) & 0x10)) {
        s->special_wait = 0;
    } else if (s->special_wait % 6 == 0) {
        if (!ship_add_energy(s, -1)) {
            s->side &= 0xF7EF;
        } else if (s->special_wait == 0) {
            s->special_wait = s->special_reload;
            play_sfx(0xEC8, 1, 0);
        }
    }
    if (s->special_wait == 0) {
        entity_set_color(o, 0x78);
        o->life = 1;
        entity_set_class(o, 4);
        return;
    }
    if (s->weapon_wait == 0)
        s->weapon_wait++;
    c = entity_get_color(o);
    if (c >= 0x78) {
        c += 2;
        if (c > 0x7E)
            c = 0x2A;
    } else if (c < 0x2E) {
        if (++c == 0x2B)
            c = 0x2C;
    } else {
        c = 0x78;
    }
    entity_set_color(o, c);
    o->life = 2;
    entity_set_class(o, 3);
}

void sub_054c40(struct melee_obj *o)
{
    o->owner->energy = 0xF;
    o->owner->max_energy = 0x1E;
}

char sub_054c60(void)
{
    return 0x14;
}

int sub_054c70(void)
{
    return 1000;
}

void sub_054c80(struct melee_obj *o)
{
    unsigned char a, b;
    short r;

    a = o->vel.angle;
    b = o->vel.angle;
    r = sub_049660(o, &a);
    if (r > 0) {
        a = b + r;
        vec_set_polar(&o->vel, 0x190000, a);
    }
    entity_next_frame(o);
    o->flags |= 0x20;
}

void sub_054cd0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_ship *s;
    unsigned d;

    if (by->flags & 4) {
        melee_queue_ship_push(by->flags, 0x89);
        play_sfx(0xECB, 1, 0);
        s = by->owner;
        if (++s->turn_reload == 0)
            s->turn_reload--;
        if (++s->thrust_reload == 0)
            s->thrust_reload--;
        if (s->f1e <= 4) {
            s->f1d = s->f1e * 2;
        } else {
            d = s->f1d / s->f1e;
            s->f1e--;
            s->f1d = s->f1e * d;
        }
        s->f47 = 0;
    }
    o->hp = 0;
    o->life = 0;
    o->flags |= 0x90;
}

void sub_054d80(struct melee_obj *o)
{
    struct melee_missile m;
    struct melee_obj *p;

    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x8100;
    m.dist = 0x15;
    m.speed = 0x32;
    m.hp = 1;
    m.mass = 0;
    m.life = 0x50;
    m.update = sub_054c80;
    m.wait2 = 0;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.sprite = 0x56;
    m.f47 = 0;
    p = weapon_spawn_missile(&m);
    p->hit = sub_054cd0;
    p->owner = o->owner;
    melee_object_append(p);
}

int sub_054e20(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_laser l;

    l.facing = o->facing;
    l.x = o->pos.x;
    l.y = o->pos.y;
    l.dx = fixmul(0x4200000, fcos(l.facing));
    l.dy = fixmul(0x4200000, fsin(l.facing));
    l.flags = o->flags & 3 | 0x100;
    l.color = 0xA;
    l.life = 0x27;
    *out = weapon_spawn_laser(&l);
    return 1;
}

void sub_054ed0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_aitgt *t;

    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if ((t->obj->flags & 0x400) && !(t->obj->flags & 0x4000))
            t->mode = 1;
        else
            t->mode = 0;
    }
    a->ship.mode = 0;
    sub_048c00(o, a, x);
    s = o->owner;
    if (s->special_wait == 0 && a->ship.obj && a->ship.dist <= 12 && (s->keys & 3)
            && (signed char)(s->max_energy / 2) <= s->energy)
        s->keys |= 0x10;
    else
        s->keys &= ~0x10;
}

void sub_054f80(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -2)) {
        play_sfx(0xECA, 1, 0);
        sub_054d80(o);
        s->special_wait = s->special_reload;
    }
}

void sub_054fe0(struct melee_obj *o)
{
    struct melee_obj *t;
    unsigned char a;
    int i;

    if (!(o->flags & 8))
        return;
    a = o->facing;
    if (sub_049660(o, &a) >= 0) {
        t = o->f43;
        i = 0;
        do {
            o->old.x = coord_wrap_x(t->old.x - 0x3200000 + (melee_rand(0) % 1600 << 16));
            o->old.y = coord_wrap_y(t->old.y - 0x3200000 + (melee_rand(0) % 1600 << 16));
            o->pos = o->old;
            o->facing = ((unsigned short)vec_angle_from_xy(coord_delta_wrap_y(t->old.y - o->old.y),
                                                           coord_delta_wrap_x(t->old.x - o->old.x)) + 8) / 16 * 16;
        } while (++i < 0x100 && (sub_050550(o) || sub_050700(o)));
        o->f43 = 0;
        o->pos = o->old;
    }
    o->owner->pre = 0;
}

