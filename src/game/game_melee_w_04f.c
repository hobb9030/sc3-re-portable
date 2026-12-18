/* The weapons module, 0x4F050-0x4FF90: a mechanical translation of `w4ee90.c`, `w4f500.c`, `w4f5e0.c`, `w4f830.c`, `w4f9a0.c`, `w4fe10.c`, `w4ff90.c`, `wip/w4eewip.c`, `wip/w4f5wip.c`, `wip/w4fdwip.c`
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

void sub_04f050(struct melee_obj *o)
{
    entity_next_frame(o);
    o->flags |= 0x20;
}

void sub_04f060(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    projectile_impact(o, by, at);
    if (o->flags & 0x10) {
        o->flags &= ~0x70;
        o->flags |= 0x60;
        o->life = 5;
        entity_set_class(o, 4);
        entity_set_sprite_set(o, 0x30);
        o->update = sub_04f050;
    }
}

void sub_04f0c0(struct melee_obj *o)
{
    if (!(SHIP_STATE(o->owner) & 8)) {
        o->update = sub_04efd0;
        o->life >>= 1;
    }
    sub_04ee90(o);
}

void sub_04f0f0(struct melee_obj *o)
{
    struct melee_obj *g;

    o->commit = 0;
    g = melee_object_new(dat_0a9b0c);
    *g = *o;
    g->old = g->pos;
    g->flags = g->flags & 0xF7D7 | 0x1000;
    melee_object_insert_before(g, o->owner->ent ? o->owner->ent->next : 0);
    o->life = 0;
}

unsigned char sub_04f160(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    struct melee_obj *e;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x50;
    m.speed = o->owner->f1c ? 0x40 : 0x40;
    m.hp = 10;
    m.mass = 4;
    m.life = 0x40;
    m.update = sub_04f0c0;
    m.wait2 = 9;
    m.sprite = 0x2F;
    m.f47 = 0;
    e = weapon_spawn_missile(&m);
    *out = e;
    if (e) {
        e->commit = sub_04f0f0;
        e->hit = sub_04f060;
        e->wait = 0;
        e->wait2 = 0;
    }
    return 1;
}

void sub_04f210(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_aitgt *t;
    struct melee_obj *p, *next;

    t = &a->threat;
    if (t->obj && t->mode == (char)2 && (t->obj->flags & 0x4000) && t->dist <= 8)
        t->mode = 0;
    sub_048c00(o, a, x);
    s = o->owner;
    s->keys &= ~0x10;
    if (s->special_wait == 0 && s->energy >= 0x15 && t->obj && t->dist <= 8)
        s->keys |= 0x10;
    t = &a->ship;
    if (!t->obj)
        return;
    for (p = (SHIP_STATE(s) & 8) ? o->next : 0; p; p = next) {
        next = p ? p->next : 0;
        if (p->life > 0x30 && (p->flags & 3) == (o->flags & 3)) {
            if (sub_0480a0(p, t->obj, p->life, 0x140) == 0)
                s->keys &= ~8;
            else if (s->weapon_wait == 0)
                s->keys |= 8;
            break;
        }
    }
    if (p)
        return;
    if (SHIP_STATE(s) & 8)
        s->keys &= ~8;
    else if (s->weapon_wait == 0 && ship_ai_weapon_would_hit(o, t->obj, 0x140))
        s->keys |= 8;
    if (s->special_wait == 0 && !(s->keys & 8) && t->dist <= 8 && (s->keys & 3) && s->energy >= 0x15)
        s->keys |= 0x10;
}

void sub_04f3a0(struct melee_obj *o)
{
    if (o->wait) {
        o->wait--;
        return;
    }
    entity_next_frame(o);
    o->wait = 2;
    o->flags |= 0x20;
}

void sub_04f3d0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if (by->flags & 4)
        o->mass = 3;
    else
        o->mass = 0x32;
    projectile_impact(o, by, at);
}

void sub_04f410(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *p;
    int vx, vy;
    short i;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x14;
    m.speed = 0x10;
    m.hp = 0x64;
    m.mass = 3;
    m.wait2 = 2;
    m.life = 0x17;
    m.sprite = 0x31;
    m.f47 = 0;
    m.update = sub_04f3a0;
    vec_get(&o->vel, &vx, &vy);
    m.facing = 0;
    for (i = 0; i < 16; i++) {
        p = weapon_spawn_missile(&m);
        p->f43 = 0;
        p->wait = 1;
        p->hit = sub_04f3d0;
        p->owner = s;
        vec_add(&p->vel, vx, vy);
        melee_object_append(p);
        m.facing += 0x10;
    }
}

void sub_04f500(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -21)) {
        sub_04f410(o);
        play_sfx(0xE96, 1, 0);
        s->special_wait = 9;
    }
    if (SHIP_STATE(s) & 8)
        s->flags2 |= 8;
    else
        s->flags2 &= ~8;
}

void sub_04f570(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    s->special_reload = 0;
    if (s->weapon_wait == 0 && (SHIP_STATE(s) & 8) && (SHIP_STATE(s) & 0x800))
        s->weapon_wait++;
}

void sub_04f5b0(struct melee_obj *o)
{
    o->owner->f1d = 0x24;
}

char sub_04f5c0(void)
{
    return 0x2A;
}

int sub_04f5d0(void)
{
    return 1000;
}

unsigned char sub_04f5e0(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    unsigned char a;
    unsigned short i;
    int ox, oy;

    a = o->facing;
    m.facing = a;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0;
    m.speed = 0x50;
    m.hp = 1;
    m.mass = (o->owner->f1c ? 1 : 0) + 2;
    m.life = 0xC;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x35;
    m.f47 = 0;
    for (i = 0; i < 4; i++) {
        ox = dat_0c3264[i].x;
        oy = dat_0c3264[i].y;
        m.x = o->pos.x + fixmul(ox, fcos(a)) - fixmul(oy, fsin(a));
        m.y = o->pos.y + fixmul(ox, fsin(a)) + fixmul(oy, fcos(a));
        out[i] = weapon_spawn_missile(&m);
    }
    return 4;
}

void sub_04f760(struct melee_obj *o)
{
    struct melee_missile m;
    struct melee_obj *p;
    int vx, vy;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x6E;
    m.speed = 0x32;
    m.hp = 4;
    m.mass = 0;
    m.life = 0x40;
    m.update = sub_04faf0;
    m.wait2 = 0;
    m.sprite = 0x33;
    m.f47 = 0;
    p = weapon_spawn_missile(&m);
    if (p) {
        vec_get(&o->vel, &vx, &vy);
        vec_add(&p->vel, vx, vy);
        p->owner = o->owner;
        p->commit = sub_04fcb0;
        melee_object_append(p);
    }
}

void sub_04f830(struct melee_obj *o, struct melee_obj *e)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *p;
    int dy, dx;
    unsigned short i;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 10;
    m.speed = 0x3C;
    m.hp = 1;
    m.mass = 1;
    m.life = 6;
    m.sprite = 0x34;
    m.f47 = 0;
    m.update = 0;
    m.wait2 = 1;
    if (!e && (!o->owner || !o->owner->ent)) {
        m.facing = melee_rand(0);
    } else {
        if (e) {
            dx = e->pos.x - o->pos.x;
            dy = e->pos.y - o->pos.y;
        } else {
            dx = o->pos.x - o->owner->ent->pos.x;
            dy = o->pos.y - o->owner->ent->pos.y;
        }
        dx = coord_delta_wrap_x(dx);
        dy = coord_delta_wrap_x(dy);
        m.facing = vec_angle_from_xy(dy, dx) - 0x20;
    }
    vec_get(&o->vel, &dx, &dy);
    o->life = 0;
    o->flags |= 0x10;
    for (i = 0; i < 8; i++) {
        m.facing += 8;
        p = weapon_spawn_missile(&m);
        if (p) {
            p->owner = s;
            vec_add(&p->vel, dx, dy);
            melee_object_append(p);
        }
    }
    play_sfx(s->sfx[3], 1, 0);
}

void sub_04f9a0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_aitgt *t;
    struct melee_obj *e;
    unsigned char ang;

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
    if (a->ship.obj && !(a->ship.obj->owner->side & 0x20)) {
        if (s->crew > 10)
            a->ship.mode = 2;
        else
            a->ship.mode = 1;
    }
    sub_048c00(o, a, x);
    s->keys &= ~0x10;
    if (s->special_wait == 0 && (e = a->ship.obj) && a->ship.dist < 0x32) {
        ang = vec_angle_from_xy(coord_delta_wrap_y(o->pos.y - a->ship.obj->pos.y), coord_delta_wrap_x(o->pos.x - e->pos.x));
        if ((a->ship.dist < 15 || ang - a->ship.obj->vel.angle + 0x20 < 0x40) && ang - o->facing + 0x20 < 0x40)
            s->keys |= 0x10;
    }
}

void sub_04fae0(struct melee_obj *o)
{
    o->owner->special_reload = 0;
}

void sub_04faf0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;
    int x, y, ok;
    unsigned lim, ax, ay;

    s = o->owner;
    if (s->crew && ++s->special_reload > 8) {
        sub_04f830(o, 0);
        return;
    }
    o->life++;
    vec_get(&o->vel, &x, &y);
    if (x || y) {
        x = x * 3 / 4;
        y = y * 3 / 4;
        if (abs(x) < 0x10000 && abs(y) < 0x10000)
            y = x = 0;
        vec_set_xy(&o->vel, x, y);
        lim = 0x10810;
    } else {
        lim = 0x42040;
    }
    e = melee_get_other_ship(s->ent);
    if (!e)
        return;
    ok = entity_get_class(e) != (char)3 || entity_get_color(e);
    if (!ok)
        return;
    x = e->pos.x - o->pos.x;
    y = e->pos.y - o->pos.y;
    x = coord_delta_wrap_x(x);
    y = coord_delta_wrap_y(y);
    ax = abs(x) >> 16;
    ay = abs(y) >> 16;
    if (ay * ay + ax * ax <= lim)
        sub_04f830(o, e);
}

void sub_04fc60(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -5)) {
        sub_04f760(o);
        s->special_wait = 4;
        play_sfx(s->sfx[2], 1, 0);
    }
}

void sub_04fcb0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *g;

    s = o->owner;
    o->commit = 0;
    g = melee_object_new(dat_0a9b3c);
    *g = *o;
    g->old = g->pos;
    g->flags = g->flags & 0xF7D7 | 0x1000;
    melee_object_insert_before(g, s->ent ? s->ent->next : 0);
    o->life = 0;
}

void sub_04fd20(struct melee_obj *o)
{
    o->owner->f1e = 2;
    o->owner->turn_rate = 8;
}

char sub_04fd40(void)
{
    return 0x14;
}

int sub_04fd50(void)
{
    return 1000;
}

unsigned char sub_04fd60(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = melee_rand(0) % 4 + o->facing - 2;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x3C;
    m.speed = 0x3C;
    m.hp = 1;
    m.mass = (o->owner->f1c ? 1 : 0) + 1;
    m.life = 0xF;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x37;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    return 1;
}

void sub_04fe10(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t;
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
    }
    if (s->special_wait == 0 && v) {
        if (o->life <= 2 && (v > 0 || t->obj) && t->dist <= 2
                && (v > 0 || (t->obj->flags & 4) || sub_0480a0(t->obj, o, 2, 0))
                && (melee_rand(0) & 3))
            s->keys |= 0x10;
        else
            s->keys &= ~0x10;
        t->obj = 0;
    }
    if (a->ship.obj && (q = a->ship.obj->owner) && !(q->side & 0x20)) {
        if (!(q->side & 0x2000))
            a->ship.mode = 0;
        else
            a->ship.mode = 2;
    }
    sub_048c00(o, a, x);
    if ((s->keys & 0x10) || s->energy < 3)
        s->keys &= ~8;
}

void sub_04ff90(struct melee_obj *o)
{
    struct melee_ship *s;
    unsigned char c;

    s = o->owner;
    if (o->flags & 8)
        return;
    if (o->life > 1) {
        if (--o->life == 1) {
            entity_set_class(o, 4);
            o->life = 1;
            o->flags &= ~0x60;
            o->flags |= 0x20;
        } else {
            c = entity_get_color(o);
            if (s->special_reload == 0) {
                if (++c > 0x1D) {
                    c = 0x1C;
                    s->special_reload = 1;
                }
            } else if (--c < 0x18) {
                c = 0x19;
                s->special_reload = 0;
            }
            entity_set_color(o, c);
        }
    }
    if ((s->keys & 8) && s->energy >= 1) {
        entity_set_class(o, 4);
        o->life = 1;
        o->flags &= ~0x60;
        o->flags |= 0x20;
        return;
    }
    if (s->special_wait == 0 && (s->keys & 0x10) && o->life <= 2 && ship_add_energy(s, -2)) {
        if (o->life == 1) {
            o->flags |= 0x60;
            entity_set_color(o, 0x18);
            entity_set_class(o, 3);
            play_sfx(s->sfx[2], 1, 0);
        }
        o->life = 6;
        s->special_wait = 2;
    }
}

