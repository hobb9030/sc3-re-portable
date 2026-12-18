/* The weapons module, 0x4E030-0x4EFD0: a mechanical translation of `w4e1f0.c`, `w4e610.c`, `w4e760.c`, `w4ea20.c`, `w4ea70.c`, `w4ee90.c`, `wip/w4dbwip.c`, `wip/w4e7wip.c`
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

void sub_04e030(struct melee_obj *o)
{
    struct melee_obj *p, *b;
    unsigned short a;
    int dx;

    if (o->wait != 1)
        return;
    p = o->prev;
    if (!p)
        return;
    b = melee_object_new(dat_0a9a70);
    if (!b)
        return;
    b->hp = 1;
    b->mass = 4;
    b->flags = o->flags & 3 | 0x408;
    b->life = 1;
    b->hit = (hitfn)sub_04e610;
    b->owner = o->owner;
    b->facing = 0;
    a = (unsigned char)(o->facing - 0x40);
    b->old.x = coord_wrap_x(fixmul(0x280000, fcos(a)) + o->pos.x);
    b->old.y = coord_wrap_y(fixmul(0x280000, fsin(a)) + o->pos.y);
    entity_set_class(b, 2);
    entity_set_color(b, o->wait2 + 0x14);
    if (p->wait2 == 0) {
        if (++o->wait2 > 9) {
            o->wait2 = 8;
            p->wait2 = 1;
        }
    } else if (o->wait2-- == 0) {
        o->wait2 = 1;
        p->wait2 = 0;
    }
    a = (unsigned char)(p->facing + 0x40);
    dx = coord_delta_wrap_x(coord_wrap_x(fixmul(0x280000, fcos(a)) + p->old.x) - b->old.x);
    vec_set_xy(&b->vel, dx, coord_delta_wrap_y(coord_wrap_y(fixmul(0x280000, fsin(a)) + p->old.y) - b->old.y));
    melee_object_insert_before(b, o->next);
}

void sub_04e1f0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;
    unsigned char f1e, f1d;
    unsigned short r;

    s = o->owner;
    if (!(SHIP_STATE(s) & 0x10) || s->special_wait != 0)
        return;
    if (s->energy < 0) {
        ship_add_energy(s, 0);
        return;
    }
    if (s->crew <= 1)
        return;
    ship_add_energy(s, 0);
    ship_add_crew(s, -1);
    s->flags &= 0x3F;
    if (o->wait2 == 0)
        o->wait2++;
    f1e = s->f1e;
    s->f1e = 0xC;
    f1d = s->f1d;
    s->f1d = 0x48;
    r = ship_apply_thrust(o);
    SHIP_STATE(s) &= ~0x1C0;
    SHIP_STATE(s) |= r;
    s->f1e = f1e;
    s->f1d = f1d;
    for (e = melee_object_first(); e; e = e ? e->next : 0) {
        if (entity_get_sprite_set_idx(e) == (char)0x28 && (e->flags & 3) == (o->flags & 3))
            break;
    }
    if (!e) {
        e = melee_object_new(dat_0a9a80);
        e->flags = o->flags & 3 | 0x540;
        e->pos = o->pos;
        e->owner = s;
        e->facing = o->facing;
        e->update = sub_04e350;
        entity_set_class(e, 4);
        entity_set_sprite_set(e, 0x28);
        melee_object_append(e);
    }
    e->life = 0x14;
    play_sfx(s->sfx[2], 1, 0);
    s->special_wait = 7;
}

void sub_04e350(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *sh;

    s = o->owner;
    if (s && (sh = s->ent)) {
        if (o->facing != sh->facing) {
            o->facing = sh->facing;
            o->flags |= 0x20;
        }
        o->pos = sh->pos;
    }
}

void sub_04e390(struct melee_obj *o, struct melee_obj *by)
{
    struct melee_obj *p[5], *q, *e;
    struct melee_vec *vel;
    unsigned short i, j;
    int ex, ey, bx, bxy, vx, vy, dx, dy, lim;
    unsigned d, ax, ay;

    if (entity_get_class(o) == (char)2) {
        q = o;
        p[1] = o ? o->prev : 0;
        p[0] = p[1] ? p[1]->prev : 0;
    } else {
        if (o->wait) {
            p[0] = o->prev;
            p[1] = o;
        } else {
            p[0] = o;
            p[1] = o->next;
        }
        q = p[1] ? p[1]->next : 0;
    }
    p[2] = q ? q->next : 0;
    p[3] = p[2] ? p[2]->next : 0;
    p[4] = p[3] ? p[3]->next : 0;
    vel = &by->vel;
    for (i = 0; i < 5; i++) {
        if (i < 2) {
            if (by) {
                e = p[i];
                if (e->flags & 0x800) {
                    ex = e->pos.x;
                    ey = e->pos.y;
                } else {
                    ex = e->old.x;
                    ey = e->old.y;
                }
                lim = 0x3840;
                if (by->flags & 0x800) {
                    bx = by->pos.x;
                    bxy = by->pos.y;
                } else {
                    bxy = by->old.y;
                    bx = by->old.x;
                }
                vec_get(vel, &vx, &vy);
                for (j = 1; j <= 0x40; j++) {
                    bx = coord_wrap_x(bx + vx);
                    bxy = coord_wrap_y(bxy + vy);
                    dx = coord_delta_wrap_x(bx - ex);
                    dy = coord_delta_wrap_y(bxy - ey);
                    ax = abs(dx) >> 16;
                    ax *= ax;
                    ay = abs(dy) >> 16;
                    ay *= ay;
                    if (ax + ay <= j * lim * j)
                        break;
                }
                p[i]->facing = vec_angle_from_xy(dy, dx);
                vec_set_polar(&p[i]->vel, 0x780000, p[i]->facing);
                p[i]->flags |= 0x20;
            }
            p[i]->commit = 0;
            p[i]->hit = (hitfn)projectile_impact;
            play_sfx(0xE8E, 1, 0);
        } else if (p[i]) {
            entity_set_class(p[i], 0);
            p[i]->commit = 0;
            p[i]->hit = 0;
            p[i]->flags |= 0x40;
            p[i]->hp = 0;
            p[i]->life = 0;
        }
    }
}

struct melee_obj *sub_04e610(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if (!by || entity_get_class(by) != (char)1 || (o->flags & 2) >> 1 != (by->flags & 2) >> 1)
        sub_04e390(o, by);
    return 0;
}

struct melee_obj *sub_04e660(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if (!by || entity_get_class(by) != (char)1 || (o->flags & 2) >> 1 != (by->flags & 2) >> 1) {
        sub_04e390(o, by);
        return projectile_impact(o, by, at);
    }
    return 0;
}

struct melee_obj *sub_04e6c0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    o->flags |= 0x80;
    return 0;
}

void sub_04e6d0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if (s->crew < s->max_crew) {
        if (s->special_reload == 0) {
            ship_add_crew(s, 1);
            play_sfx(s->sfx[3], 1, 0);
            s->special_reload = 0x4A;
        } else {
            s->special_reload--;
        }
    } else {
        s->special_reload = 0x4A;
    }
}

void sub_04e720(struct melee_obj *o)
{
    o->owner->f1e = 4;
    o->owner->turn_rate = 0xC;
    o->owner->weapon_reload = 7;
}

char sub_04e740(void)
{
    return 0x14;
}

int sub_04e750(void)
{
    return 1000;
}

unsigned char sub_04e760(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x50;
    m.speed = 0x78;
    m.hp = 0xC;
    m.mass = 4;
    m.life = 0xF;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x2A;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    return 1;
}

void sub_04e7f0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t;
    int ok;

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
    if (a->ship.obj && (q = a->ship.obj->owner) && !(q->side & 0x20)) {
        if (!(q->side & 0x2000))
            a->ship.mode = 0;
        else
            a->ship.mode = 2;
    }
    sub_048c00(o, a, x);
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        if (!(s->keys & 8)) {
            ok = entity_get_class(o) != (char)3 || entity_get_color(o);
            if (ok)
                s->keys |= 0x10;
        }
    }
}

void sub_04e8f0(struct melee_obj *o)
{
    struct melee_ship *s;
    unsigned short st;
    unsigned char c;

    s = o->owner;
    st = SHIP_STATE(s);
    if (entity_get_class(o) == (char)3) {
        c = entity_get_color(o);
        if ((st & 8) && s->energy >= 10
                || s->special_wait == 0 && ((SHIP_STATE(s) & 0x10) || c != 0)) {
            if (c == 0) {
                c = 0x24;
            } else if (--c < 0x21) {
                entity_set_class(o, 4);
                c = 0;
            }
            entity_set_color(o, c);
            st &= ~0x10;
            s->special_wait = 0;
            play_sfx(s->sfx[2], 1, 0);
        } else if (c != 0) {
            if (++c > 0x24) {
                melee_object_clear_owner(o);
                c = 0;
            }
            entity_set_color(o, c);
        }
    }
    if ((st & 0x10) && s->special_wait == 0 && ship_add_energy(s, -5)) {
        entity_set_color(o, 0x20);
        entity_set_class(o, 3);
        s->special_wait = s->special_reload;
        play_sfx(s->sfx[2], 1, 0);
    }
}

void sub_04ea20(void)
{
}

void sub_04ea30(struct melee_obj *o)
{
    o->owner->f1e = 6;
    o->owner->turn_reload = 0;
}

char sub_04ea50(void)
{
    return 0x2A;
}

int sub_04ea60(void)
{
    return 1000;
}

void sub_04ea70(struct melee_obj *o)
{
    unsigned char a;
    short sp;

    a = o->facing;
    if (o->wait > 0) {
        o->wait--;
    } else {
        if (sub_049660(o, &a) > 0) {
            o->facing = a;
            o->flags |= 0x20;
        }
        o->wait = 0;
    }
    sp = (0x3C - o->life) * 4 + 0x28;
    sp = sp < 0x50 ? sp : 0x50;
    vec_set_polar(&o->vel, sp << 17, a);
}

void sub_04eaf0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *ship, *e, *prev, *p;
    struct melee_laser l;
    int dx, dy, ok;
    unsigned ax, ay;
    unsigned char fired;

    s = o->owner;
    if (o->flags & 4) {
        e = melee_object_new(dat_0a9ac4);
        e->flags = o->flags & 3 | 0x448;
        e->on_death = sub_04eaf0;
        e->owner = s;
        melee_object_append(e);
        return;
    }
    fired = 0;
    ship = s->ent;
    for (e = melee_object_last(); e; e = prev) {
        prev = e ? e->prev : 0;
        if (e->owner == s || (e->flags & 0x50))
            continue;
        ok = entity_get_class(e) != (char)3 || entity_get_color(e);
        if (!ok)
            continue;
        dx = coord_delta_wrap_x(e->pos.x - ship->pos.x);
        dy = coord_delta_wrap_y(e->pos.y - ship->pos.y);
        ax = abs(dx) >> 16;
        ax *= ax;
        ay = abs(dy) >> 16;
        ay *= ay;
        if (ax + ay > (short)(fixmul(0xFA0000, 0x2BDC1) >> 16) * (short)(fixmul(0xFA0000, 0x2BDC1) >> 16))
            continue;
        if (!fired) {
            if (!ship_add_energy(s, -2))
                return;
            play_sfx(0xE94, 1, 0);
            fired = 1;
            s->special_wait = s->special_reload;
        }
        l.x = ship->pos.x;
        l.y = ship->pos.y;
        l.dx = dx;
        l.dy = dy;
        l.facing = 0;
        l.flags = ship->flags & 3 | 0x100;
        l.life = 0;
        l.color = 0xF;
        p = weapon_spawn_laser(&l);
        p->f43 = 0;
        p->owner = s;
        melee_object_append(p);
    }
}

unsigned char sub_04ecd0(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x8000;
    m.dist = fixmul(0x300000, 0x2BDC1) >> 16;
    m.speed = 0x28;
    m.hp = 1;
    m.mass = 4;
    m.life = 0x3C;
    m.update = sub_04ea70;
    m.wait2 = fixmul(0x40000, 0x2BDC1) >> 16;
    m.sprite = 0x2C;
    m.f47 = 0x2D;
    *out = weapon_spawn_missile(&m);
    (*out)->name = dat_0a9ad8;
    (*out)->wait = 0;
    (*out)->f24 = 4;
    return 1;
}

void sub_04eda0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;

    s = o->owner;
    if (s->special_wait == 0 && (a->threat.obj && a->threat.dist <= 2 || a->ship.obj && a->ship.dist <= 4))
        s->keys |= 0x10;
    else
        s->keys &= ~0x10;
    a->threat.obj = 0;
    sub_048c00(o, a, x);
    if (s->weapon_wait == 0 && a->ship.obj && (!(s->keys & 3) || a->ship.dist <= 12))
        s->keys |= 8;
}

void sub_04ee10(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0)
        sub_04eaf0(o);
}

void sub_04ee40(struct melee_obj *o)
{
    o->owner->f1d = 0x1C;
    o->owner->regen_reload = 5;
    o->owner->energy = o->owner->max_energy = 0x18;
}

char sub_04ee70(void)
{
    return 0x12;
}

int sub_04ee80(void)
{
    return 1000;
}

void sub_04ee90(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if (s->crew && ++s->special_reload > 8) {
        o->life = 1;
        o->flags |= 0x10;
        return;
    }
    o->life++;
    if (o->wait) {
        o->wait--;
        return;
    }
    entity_next_frame(o);
    o->flags |= 0x20;
    o->wait = 0;
}

void sub_04eef0(struct melee_obj *o)
{
    struct melee_obj *t;
    unsigned char a;
    int dx, dy;
    unsigned ax, ay;

    if (o->wait2 != 0) {
        o->wait2--;
    } else {
        if (!o->f43 && sub_049660(o, &a) < 0) {
            vec_zero(&o->vel);
            sub_04ee90(o);
            return;
        }
        t = o->f43;
        dx = t->old.x - o->old.x;
        dy = t->old.y - o->old.y;
        dx = coord_delta_wrap_x(dx);
        dy = coord_delta_wrap_y(dy);
        a = vec_angle_from_xy(dy, dx);
        ax = abs(dx) >> 16;
        ax *= ax;
        ay = abs(dy) >> 16;
        ay *= ay;
        if (ax + ay >= 0x100000) {
            vec_zero(&o->vel);
            sub_04ee90(o);
            return;
        }
        o->wait2 = 4;
        vec_set_polar(&o->vel, 0x80000, a);
    }
    sub_04ee90(o);
}

void sub_04efd0(struct melee_obj *o)
{
    int vx, vy;

    vec_get(&o->vel, &vx, &vy);
    vx /= 2;
    vy /= 2;
    vec_set_xy(&o->vel, vx, vy);
    if (abs(vx) < 0x10000 && abs(vy) < 0x10000)
        o->update = sub_04eef0;
    sub_04ee90(o);
}

