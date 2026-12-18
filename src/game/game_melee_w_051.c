/* The weapons module, 0x51000-0x51F80: a mechanical translation of `w51490.c`, `w51be0.c`, `w51c30.c`, `wip/w50a3wip.c`, `wip/w50c6wip.c`, `wip/w51c3wip.c`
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

void sub_051000(struct melee_obj *o)
{
    struct melee_obj *e, *next, *best, *t, *g;
    struct melee_ship *s;
    struct melee_vec v;
    unsigned char ang, face, b;
    int dx, dy, ax, ay;
    unsigned short r;
    short d;
    int n;
    unsigned char c1e;
    unsigned short st;
    unsigned char c1d;

    if (o->owner->crew == 0 && o->owner->ent->life == 1 && (o->owner->ent->flags & 0x440) == 0x440) {
        o->life = 0;
        o->wait = 1;
        o->flags |= 0x50;
    }
    if (o->wait & 0xF) {
        o->wait--;
        return;
    }
    o->wait2 &= ~4;
    best = 0;
    for (e = melee_object_first(); e; e = next) {
        next = e ? e->next : 0;
        if (e->mass > 100) {
            dx = e->old.x - o->old.x;
            dx = coord_delta_wrap_x(dx);
            dy = e->old.y - o->old.y;
            dy = coord_delta_wrap_y(dy);
            ax = (abs(dx) + 0x8000) >> 16;
            ax *= ax;
            ay = (abs(dy) + 0x8000) >> 16;
            ay *= ay;
            ax += ay;
            if ((unsigned)ax <= 160000) {
                ang = vec_angle_from_xy(dy, dx);
                d = (unsigned char)(ang - o->vel.angle + 0x20);
                if (d <= (short)0x40) {
                    best = e;
                    next = 0;
                }
                o->wait2 |= 4;
            }
        } else if ((e->flags & 4) && e->owner->crew) {
            if ((3 & e->flags) != (o->flags & 3)) {
                if (o->flags & 0x100)
                    best = e;
            } else if (!best) {
                best = e;
            }
        }
    }
    face = o->facing;
    if (!best) {
        d = -1;
    } else {
        melee_draw_world_line(best->old.x, best->old.y, o->old.x, o->old.y, 0xF);
        dx = best->old.x - o->old.x;
        dx = coord_delta_wrap_x(dx);
        dy = best->old.y - o->old.y;
        dy = coord_delta_wrap_y(dy);
        ax = (abs(dx) + 0x8000) >> 16;
        ay = (abs(dy) + 0x8000) >> 16;
        t = best;
        if (best->mass > 100) {
            d = (unsigned char)(ang - face + 0x20);
            if (d > (short)0x40)
                d = 0;
            else if (d < (short)0x20)
                face += 0x10;
            else
                face -= 0x10;
        } else {
            if ((best->flags & 3) == (o->flags & 3) && (o->flags & 0x100)) {
                entity_next_frame(o);
                o->flags &= 0xFEDF;
                o->flags |= 0x20;
            }
            n = (short)(isqrt32(ax * ax + ay * ay) >> 6);
            if (!n)
                n = 1;
            v = t->vel;
            vec_get_scaled(&v, &dx, &dy, n);
            dx = coord_delta_wrap_x(t->old.x + dx - o->old.x);
            dy = coord_delta_wrap_y(t->old.y + dy - o->old.y);
            d = (unsigned char)(vec_angle_from_xy(dy, dx) - face);
            if (d > 0) {
                if ((short)0x80 > d)
                    face += 0x10;
                else
                    face -= 0x10;
            }
        }
    }
    o->facing = face;
    if (d < 0x10 || d > 0xF0 || (o->wait2 & 1) && !(o->wait2 & 4)) {
        s = o->owner;
        c1e = s->f1e;
        st = SHIP_STATE(s);
        c1d = s->f1d;
        SHIP_STATE(s) = o->wait2 << 6;
        s->f1e = 8;
        s->f1d = 0x20;
        r = ship_apply_thrust(o);
        s->f1e = c1e;
        SHIP_STATE(s) = st;
        s->f1d = c1d;
        if ((o->wait2 & 4) || d != 0 || !(r & 0xC0)) {
            g = melee_object_new(dat_0a9bb4);
            melee_object_insert_before(g, melee_object_first());
            g->flags = 0x448;
            g->life = 1;
            g->wait2 = 1;
            entity_set_class(g, 1);
            b = face + 0x80;
            entity_set_color(g, 0x12);
            g->old = o->old;
            g->old.x += fixmul(0x80000, fcos(b));
            g->old.y += fixmul(0x80000, fsin(b));
            g->on_death = sub_050df0;
            g->owner = s;
            g->pos = g->old;
            g->life--;
            g->flags |= 0x800;
        }
        o->wait2 = r >> 6;
    }
}

void sub_051490(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if (o->life == 0 || (o->flags & 0xC0) || (by->flags & 0x400))
        return;
    if ((o->flags & 3) != (by->flags & 3)) {
        o->wait = 5;
        o->wait2 &= ~3;
        o->flags |= 0x80;
    }
    if (by->mass > 100) {
        o->hp = 0;
        o->life = 0;
        o->flags |= 0x440;
        return;
    }
    if (!(by->flags & 4))
        return;
    if (!(by->flags & 0x400) && by->life != 1)
        return;
    by->flags &= ~0x80;
    if (!(o->flags & 0x80)) {
        ship_add_crew(by->owner, 1);
        o->hp = 0;
        o->life = 0;
        o->flags |= 0x450;
    } else if ((o->flags & 0x100) && by->owner->crew) {
        if (!ship_add_crew(by->owner, -1)) {
            by->life = 0;
        } else {
            o->wait = sub_050b70(o, 1);
            o->wait2 = 12;
            o->flags |= 0x40;
            o->flags &= ~0x4000;
            entity_set_class(o, 0);
            o->update = sub_050e30;
        }
        play_sfx(0xEA3, 1, 0);
        melee_queue_ship_push(by->flags, 0x87);
    }
    o->flags &= ~0x80;
}

void sub_051630(struct melee_obj *o)
{
    if (o->wait > 0) {
        o->wait--;
        return;
    }
    entity_next_frame(o);
    o->wait = o->wait2;
    o->flags |= 0x20;
}

void sub_051660(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;
    struct melee_obj *t;
    struct melee_obj *g, *l;
    unsigned char a;
    int lim;

    if (o->life)
        return;
    entity_set_class(o, 0);
    s = o->owner;
    if (!s->ent)
        return;
    e = s->ent;
    t = melee_object_new(dat_0a9bc4);
    t->flags = o->flags & 3 | 0x1D60;
    t->life = 1;
    t->set = o->set;
    t->old = e->pos;
    t->wait = o->wait;
    t->wait2 = o->wait2;
    if (t->wait) {
        t->wait--;
    } else if ((SHIP_STATE(s) & 0x10) && (SHIP_STATE(s) & 3)) {
        if (SHIP_STATE(s) & 2)
            t->wait2 += 0x10;
        else
            t->wait2 -= 0x10;
        t->wait = 3;
        play_sfx(0xE9E, 1, 0);
    }
    a = e->facing + t->wait2;
    s->side &= ~0x780;
    s->side |= 0x80 << (unsigned char)(t->wait2 + 0x20) / 0x40;
    t->facing = a;
    if ((SHIP_STATE(s) & 8) && (l = melee_object_last()) != o && (l->flags & 3) == (o->flags & 3)
            && (l->flags & 8) && entity_get_class(l) == (char)4) {
        g = melee_object_new(dat_0a9bd0);
        t->old.x -= fixmul(0x80000, fcos(a));
        t->old.y -= fixmul(0x80000, fsin(a));
        g->flags = o->flags & 3 | 0x548;
        g->life = 4;
        g->old.x = t->old.x + fixmul(0x980000, fcos(a));
        g->old.y = t->old.y + fixmul(0x980000, fsin(a));
        entity_set_sprite_set(g, 0x40);
        g->update = sub_051630;
        g->owner = s;
        entity_set_class(g, 4);
        melee_object_append(g);
    }
    t->pos = t->old;
    entity_set_class(t, entity_get_class(e));
    entity_set_color(t, entity_get_color(e));
    t->commit = o->commit;
    t->owner = s;
    melee_object_insert_before(t, o->next);
    if (s->special_wait == 0 && (SHIP_STATE(s) & 0x10) && (SHIP_STATE(s) & 8) && s->crew > 1) {
        lim = o->owner->f1c ? 12 : 8;
        if (sub_050b70(o, 0) < lim && sub_049660(e, &a) >= 0) {
            g = melee_object_new(dat_0a9be4);
            g->flags = o->flags & 3 | 0x4108;
            g->life = 1;
            g->hp = 3;
            g->mass = 1;
            a = e->facing;
            g->old.x = e->old.x - fixmul(0x980000, fcos(a));
            g->old.y = e->old.y - fixmul(0x980000, fsin(a));
            entity_set_sprite_set(g, 0x3D);
            g->wait = 0;
            g->facing = a + 0x80;
            g->update = sub_051000;
            g->hit = sub_051490;
            g->owner = s;
            entity_set_class(g, 4);
            melee_object_append(g);
            ship_add_crew(s, -1);
            play_sfx(0xEA0, 1, 0);
            s->special_wait = s->special_reload;
        }
    }
}

void sub_051b10(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;

    s = o->owner;
    if (!(o->flags & 8)) {
        if ((SHIP_STATE(s) & 0x10) && (SHIP_STATE(s) & 3) && o->wait == 0)
            o->wait++;
        if ((SHIP_STATE(s) & 0x10) && (SHIP_STATE(s) & 8) && s->weapon_wait == 0)
            s->weapon_wait++;
    } else {
        e = melee_object_new(dat_0a9bc4);
        e->flags = o->flags & 3 | 0x540;
        e->life = 1;
        entity_set_sprite_set(e, 0x3F);
        e->wait2 = 0;
        e->commit = sub_051660;
        e->facing = o->facing;
        e->owner = s;
        melee_object_insert_before(e, o->next);
    }
}

signed char sub_051be0(char a)
{
    return a ? 0x18 : 0x10;
}

void sub_051bf0(struct melee_obj *o)
{
    o->owner->mass = 5;
    o->owner->max_crew = o->owner->crew = sub_051be0(1);
}

int sub_051c20(void)
{
    return 1000;
}

unsigned char sub_051c30(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x8100;
    m.dist = 0xA0;
    m.speed = 0x28;
    m.hp = 2;
    m.mass = 4;
    m.life = 0x3C;
    m.update = sub_051f80;
    m.wait2 = 1;
    m.sprite = 0x42;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->name = dat_0a9c00;
    (*out)->wait = 2;
    (*out)->f24 = 4;
    return 1;
}

struct melee_obj *sub_051ce0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *p;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x50;
    m.speed = 0x78;
    m.hp = 1;
    m.mass = 0;
    m.life = 10;
    m.update = 0;
    m.wait2 = 0;
    m.sprite = 0x44;
    m.f47 = 0;
    p = weapon_spawn_missile(&m);
    p->hit = (hitfn)sub_0523e0;
    p->owner = s;
    return p;
}

void sub_051d80(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_aitgt *t;
    struct melee_obj *e, *p;
    struct melee_obj c;
    short r;

    s = o->owner;
    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if (t->obj->flags & 0x400) {
            if (t->obj->mass || (t->obj->flags & 0x4000)) {
                t->dist >>= 1;
                if (t->dist == 0)
                    t->dist = 1;
                if (t->obj->mass)
                    t->obj = 0;
                else
                    t->mode = 0;
            }
        } else {
            t->mode = 0;
        }
    }
    t = &a->ship;
    if (t->obj)
        t->mode = 2;
    sub_048c00(o, a, x);
    if (s->special_wait != 0)
        return;
    s->keys &= ~0x10;
    if (!t->obj)
        return;
    for (e = melee_object_first(); e; e = e ? e->next : 0) {
        if (e->f43 == t->obj && (e->flags & 0x40) && (e->flags & 3) == (o->flags & 3) && e->life >= 5)
            break;
    }
    if (e)
        return;
    c = *o;
    c.pos.x = c.old.x + c.vel.x;
    c.pos.y = c.old.y + c.vel.y;
    c.old = c.pos;
    p = sub_051ce0(&c);
    if (!p)
        return;
    if (p->flags & 8)
        p->pos = p->old;
    r = dat_0c33ec[player_input[(o->flags & 2) >> 1].kind];
    dat_0c21f0 = 4;
    dat_0c21f4 = 0xF;
    if (sub_0480a0(p, t->obj, p->life, r))
        s->keys |= 0x10;
    dat_0c21f4 = dat_0c21f0 = -1;
    melee_object_free(p);
}

void sub_051f70(void)
{
}

void sub_051f80(struct melee_obj *o)
{
    struct melee_obj *t, *f;
    unsigned char a, ang;
    unsigned short i;
    int dx, dy, r;
    unsigned d, q, ax, ay, q2;

    a = o->facing;
    if (o->wait > 0) {
        o->wait--;
    } else {
        if (sub_049660(o, &a) > 0) {
            o->facing = a;
            o->flags |= 0x20;
        }
        o->wait = 2;
    }
    vec_set_polar(&o->vel, 0x500000, a);
    if (o->f43) {
        dx = coord_delta_wrap_x(((struct melee_obj *)o->f43)->pos.x - o->pos.x);
        dy = coord_delta_wrap_y(((struct melee_obj *)o->f43)->pos.y - o->pos.y);
        ax = abs(dx) >> 16;
        ay = abs(dy) >> 16;
        d = ax * ax + ay * ay;
        a = 0x100 - vec_angle_from_xy(dy, dx);
        r = fixmul(((struct melee_obj *)o->f43)->vel.x, fcos(a)) - fixmul(((struct melee_obj *)o->f43)->vel.y, fsin(a));
        q = abs(r) >> 16;
        q *= 15;
        q2 = q * q;
        if (r < 0)
            d -= q2;
        else
            d += q2;
        if (d < 0x2BF200)
            o->life = 1;
    }
    if (o->life == 1) {
        i = 0;
        ang = i << 3;
        for (; i < 8; i++) {
            f = melee_object_new(dat_0a9c0c);
            f->hp = 1;
            f->mass = 1;
            f->life = 0xF;
            f->flags = o->flags & 3 | 0x8508;
            f->wait = 4;
            f->update = sub_0521d0;
            f->hit = (hitfn)projectile_impact;
            f->wait2 = 1;
            f->f47 = 7;
            f->facing = ang + o->facing - 0x20;
            f->owner = o->owner;
            f->f43 = o->f43;
            vec_set_polar(&f->vel, f->facing, 0);
            f->old.x = o->pos.x + f->vel.x;
            f->old.y = o->pos.y + f->vel.y;
            entity_set_sprite_set(f, 0x43);
            entity_set_class(f, 4);
            melee_object_append(f);
            ang += 8;
        }
        o->flags |= 0x10;
        o->life = 0;
        play_sfx(0xEA9, 1, 0);
    }
}

