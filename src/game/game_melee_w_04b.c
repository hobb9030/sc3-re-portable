/* The weapons module, 0x4B000-0x4BE30: a mechanical translation of `w4b420.c`, `w4b900.c`, `w4bc00.c`, `w4bd20.c`, `wip/w4b0wip.c`, `wip/w4b9wip.c`, `wip/w4bdwip.c`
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

unsigned char sub_04b000(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    int oy;
    unsigned short i;
    int y2, x2, ox, y1;
    unsigned char a;
    int x1, vy, vx;

    vec_get(&o->vel, &vx, &vy);
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0;
    m.speed = 0x50;
    m.hp = 4;
    m.mass = 5;
    m.life = o->owner->f1c ? 12 : 8;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x15;
    m.f47 = 0;
    ox = fixmul(0, 0x2BDC1);
    oy = fixmul(-70 << 16, 0x2BDC1);
    m.facing = o->facing;
    a = o->facing + 0x40;
    x1 = fixmul(ox, fcos(a));
    y1 = fixmul(oy, fsin(a));
    x2 = fixmul(ox, fsin(a));
    y2 = fixmul(oy, fcos(a));
    m.x = o->pos.x + (x1 - y1);
    m.y = o->pos.y + (y2 + x2);
    out[0] = weapon_spawn_missile(&m);
    ox = fixmul(38 << 16, 0x2BDC1);
    oy = fixmul(-25 << 16, 0x2BDC1);
    m.facing = o->facing + 0x40;
    a = m.facing;
    x1 = fixmul(ox, fcos(a));
    y1 = fixmul(oy, fsin(a));
    x2 = fixmul(ox, fsin(a));
    y2 = fixmul(oy, fcos(a));
    m.x = o->pos.x + (x1 - y1);
    m.y = o->pos.y + (x2 + y2);
    out[1] = weapon_spawn_missile(&m);
    m.facing = o->facing - 0x40;
    m.x = o->pos.x + (-x1 - y1);
    m.y = o->pos.y + (y2 - x2);
    out[2] = weapon_spawn_missile(&m);
    ox = fixmul(38 << 16, 0x2BDC1);
    oy = fixmul(-3 << 16, 0x2BDC1);
    m.facing = o->facing + 0x40;
    a = m.facing;
    x1 = fixmul(ox, fcos(a));
    y1 = fixmul(oy, fsin(a));
    x2 = fixmul(ox, fsin(a));
    y2 = fixmul(oy, fcos(a));
    m.x = o->pos.x + (x1 - y1);
    m.y = o->pos.y + (x2 + y2);
    out[3] = weapon_spawn_missile(&m);
    m.facing = o->facing - 0x40;
    m.x = o->pos.x + (-x1 - y1);
    m.y = o->pos.y + (y2 - x2);
    out[4] = weapon_spawn_missile(&m);
    for (i = 0; i < 5; i++) {
        vec_add(&out[i]->vel, vx, vy);
        out[i]->old.x -= vx;
        out[i]->old.y -= vy;
    }
    return 5;
}

void sub_04b420(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *e;
    int vx, vy;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3;
    m.dist = 0x4E;
    m.speed = 0x1E;
    m.hp = 2;
    m.mass = 0;
    m.life = 0x40;
    m.wait2 = 0;
    m.update = sub_04b720;
    m.sprite = 0x16;
    m.f47 = 0;
    e = weapon_spawn_missile(&m);
    e->owner = s;
    vec_get(&o->vel, &vx, &vy);
    vec_add(&e->vel, vx, vy);
    e->old.x -= vx;
    e->old.y -= vy;
    melee_object_append(e);
}

void sub_04b4f0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t;
    struct melee_obj *e;
    short v;

    s = o->owner;
    t = &a->threat;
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
    } else if (t->obj && (t->obj->flags & 0x4000)) {
        e = t->obj;
        if ((s->keys & 0x10) && sub_0480a0(e, o, 2, 0))
            s->keys &= ~0x10;
        else if (sub_0480a0(t->obj, o, t->obj->life / 2, 0))
            s->keys |= 0x10;
        t->dist >>= 1;
        if (t->dist == 0)
            t->dist = 1;
        v = 0;
    }
    if (s->keys & 0x10) {
        if (v) {
            if (o->life <= 2 && (v > 0 || t->obj) && t->dist <= 2
                    && (v > 0 || (t->obj->flags & 4) || sub_0480a0(t->obj, o, 2, 0))
                    && (unsigned)melee_rand(0) / 0x147 <= 0x32)
                s->keys &= ~0x10;
            t->obj = 0;
        }
    } else if (s->special_wait == 0) {
        s->keys |= 0x10;
    }
    t = &a->ship;
    if (t->obj && (q = t->obj->owner) && !(q->side & 0x20)) {
        if (!(q->side & 0x2000))
            t->mode = 0;
        else
            t->mode = 2;
    }
    sub_048c00(o, a, x);
}

void sub_04b710(void)
{
}

void sub_04b720(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *ship;
    unsigned char d;
    int vx, vy;

    s = o->owner;
    ship = s->ent;
    if (!(SHIP_STATE(s) & 0x10)) {
        d = o->facing - ship->vel.angle;
        vec_get(&ship->vel, &vx, &vy);
        ship->facing = o->facing;
        ship->vel.angle = o->facing;
        ship->pos = o->pos;
        ship->vel.x = fixmul(vx, fcos(d)) - fixmul(vy, fsin(d));
        ship->vel.y = fixmul(vx, fsin(d)) + fixmul(vy, fcos(d));
        o->life = 0;
        o->flags |= 0x10;
        play_sfx(s->sfx[3], 1, 0);
        return;
    }
    if (++o->wait > 0x32) {
        o->wait = 0;
        play_sfx(0xE81, 1, 0);
    }
    o->life++;
    s->special_wait++;
}

void sub_04b870(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -4)) {
        play_sfx(s->sfx[2], 1, 0);
        sub_04b420(o);
        s->special_wait = s->special_reload;
    }
}

void sub_04b8c0(struct melee_obj *o)
{
    o->owner->weapon_cost = 3;
    o->owner->weapon_reload = 5;
}

char sub_04b8e0(void)
{
    return 0x28;
}

int sub_04b8f0(void)
{
    return 1000;
}

unsigned char sub_04b900(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_ship *s;
    struct melee_missile m;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x5A;
    m.speed = 0x50;
    m.hp = 1;
    m.mass = o->owner->f1c ? 2 : 2;
    m.life = 0xF;
    if (o->flags & 4)
        m.update = sub_04bc00;
    else
        m.update = 0;
    m.wait2 = 1;
    m.sprite = s->sprites[1];
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->wait = 0;
    (*out)->f24 = 0;
    return 1;
}

void sub_04b9c0(struct melee_obj *o)
{
    struct melee_missile m;
    struct melee_obj *ship;
    int dy;
    unsigned short i;
    int ay;
    struct melee_obj *prev;
    short d;
    struct melee_ship *s;
    int ax, dx;
    unsigned char fired;
    int y;
    struct melee_obj *e;
    int vx, vy;
    struct melee_obj *p;
    int x, sx, ok, sy;

    s = o->owner;
    fired = 0;
    ship = s->ent;
    for (e = melee_object_last(); e; e = prev) {
        prev = e ? e->prev : 0;
        if (e->owner == s || (e->flags & 0x50))
            continue;
        ok = entity_get_class(e) != (char)3 || entity_get_color(e);
        if (!ok)
            continue;
        sx = ship->pos.x;
        sy = ship->pos.y;
        x = e->pos.x;
        y = e->pos.y;
        vec_get(&e->vel, &vx, &vy);
        for (i = 1; i <= 8; i++) {
            dx = coord_delta_wrap_x(x - sx);
            dy = coord_delta_wrap_y(y - sy);
            ax = abs(dx) >> 16;
            ay = abs(dy) >> 16;
            if ((unsigned)(ax * ax + ay * ay) <= i * i * 0x6400)
                break;
            x = coord_wrap_x(x + vx);
            y = coord_wrap_y(y + vy);
        }
        if (i > 8)
            continue;
        if (!fired) {
            if (!ship_add_energy(s, -2))
                return;
            play_sfx(s->sfx[2], 1, 0);
            s->special_wait = s->special_reload;
            fired = 1;
        }
        m.x = ship->pos.x;
        m.y = ship->pos.y;
        m.facing = vec_angle_from_xy(dy, dx);
        m.flags = ship->flags & 3 | 0x100;
        m.speed = 0x50;
        m.hp = 1;
        m.mass = 1;
        m.life = 8;
        m.update = 0;
        m.wait2 = 1;
        m.sprite = 0x1C;
        m.f47 = 0;
        for (d = 0; d < 0x28; d += 0x14) {
            m.dist = d;
            p = weapon_spawn_missile(&m);
            p->owner = s;
            melee_object_append(p);
        }
    }
}

void sub_04bc00(struct melee_obj *o)
{
    unsigned char a;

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
    vec_set_polar(&o->vel, 0xA00000, a);
}

void sub_04bc60(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;

    s = o->owner;
    if (s->special_wait == 0 && (a->threat.obj && a->threat.dist <= 2 || a->ship.obj && a->ship.dist <= 4))
        s->keys |= 0x10;
    else
        s->keys &= ~0x10;
    a->threat.obj = 0;
    sub_048c00(o, a, x);
}

void sub_04bcb0(void)
{
}

void sub_04bcc0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0)
        sub_04b9c0(o);
}

void sub_04bcf0(struct melee_obj *o)
{
    o->owner->regen_reload = 3;
}

char sub_04bd00(void)
{
    return 0x28;
}

int sub_04bd10(void)
{
    return 1000;
}

unsigned char sub_04bd20(struct melee_obj *o, struct melee_obj **out)
{
    if (entity_get_sprite_set_idx(o) == (char)0x1D) {
        o->hit = sub_04c5f0;
        entity_set_sprite_set(o, 0x1E);
    } else {
        o->hit = ship_on_hit;
        entity_set_sprite_set(o, 0x1D);
    }
    *out = 0;
    return 0;
}

void sub_04bd60(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *e;
    int vx, vy;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x64;
    m.speed = 0x3C;
    m.hp = 4;
    m.mass = 1;
    m.life = 0x40;
    m.wait2 = 0;
    m.update = sub_04c420;
    m.sprite = 0x1F;
    m.f47 = 0;
    e = weapon_spawn_missile(&m);
    if (e) {
        e->owner = s;
        vec_get(&o->vel, &vx, &vy);
        vec_add(&e->vel, vx, vy);
        melee_object_append(e);
    }
}

void sub_04be30(struct melee_obj *o, struct melee_obj *e)
{
    struct melee_ship *s;
    struct melee_missile m;
    int dx, dy;
    unsigned ax, ay;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0;
    m.sprite = 0x20;
    m.f47 = 0;
    m.speed = 0x50;
    m.wait2 = 1;
    m.hp = 1;
    m.mass = 2;
    m.update = 0;
    m.life = 10;
    if (!e && (!s || !s->ent)) {
        m.facing = melee_rand(0);
    } else {
        if (e) {
            int oy, ox, ex, vy, ey, vx;
            unsigned short i;

            ox = o->pos.x;
            oy = o->pos.y;
            ex = e->pos.x;
            ey = e->pos.y;
            vec_get(&e->vel, &vx, &vy);
            for (i = 1; i <= 10; i++) {
                ex = coord_wrap_x(ex + vx);
                ey = coord_wrap_y(ey + vy);
                melee_draw_world_line(ox, oy, ex, ey, 14);
                dx = coord_delta_wrap_x(ex - ox);
                dy = coord_delta_wrap_y(ey - oy);
                ax = abs(dx) >> 16;
                ay = abs(dy) >> 16;
                if (ax * ax + ay * ay <= i * i * 0x6400)
                    break;
            }
        } else {
            dx = coord_delta_wrap_x(o->pos.x - s->ent->pos.x);
            dy = coord_delta_wrap_y(o->pos.y - s->ent->pos.y);
        }
        m.facing = vec_angle_from_xy(dy, dx);
    }
    o->life = 0;
    o->flags |= 0x10;
    e = weapon_spawn_missile(&m);
    if (e) {
        e->owner = s;
        melee_object_append(e);
    }
    play_sfx(s->sfx[3], 1, 0);
}

