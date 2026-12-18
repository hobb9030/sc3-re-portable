/* The weapons module, 0x55100-0x55D70: a mechanical translation of `w54d80.c`, `w55130.c`, `w556c0.c`, `w55780.c`, `wip/w5513wip.c`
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

void sub_055100(struct melee_obj *o)
{
    o->owner->turn_reload = 1;
}

char sub_055110(void)
{
    return 0x14;
}

int sub_055120(void)
{
    return 1000;
}

unsigned char sub_055130(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0;
    m.speed = 0;
    m.hp = 0x64;
    m.mass = 4;
    m.life = 4;
    m.update = sub_0553c0;
    m.wait2 = 0;
    m.sprite = 0x58;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->hit = sub_055490;
    return 1;
}

void sub_0551c0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *p;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x2000;
    m.dist = 0x64;
    m.speed = 0;
    m.hp = 0x64;
    m.mass = 6;
    m.life = 0xC8;
    m.update = sub_0553f0;
    m.wait2 = 0;
    m.sprite = 0x59;
    m.f47 = 0;
    p = weapon_spawn_missile(&m);
    p->hit = sub_0554c0;
    p->commit = sub_055710;
    p->wait = 0;
    p->owner = s;
    melee_object_insert_before(p, melee_object_first());
}

void sub_055270(struct melee_obj *o, struct melee_ai *a, int x)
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
    if (a->ship.obj && !(a->ship.obj->owner->side & 0x20))
        a->ship.mode = 0;
    sub_048c00(o, a, x);
    s->keys &= ~0x10;
    if (s->special_wait == 0 && (e = a->ship.obj) && a->ship.dist < 0x32) {
        ang = vec_angle_from_xy(coord_delta_wrap_y(o->pos.y - a->ship.obj->pos.y), coord_delta_wrap_x(o->pos.x - e->pos.x));
        if ((a->ship.dist < 15 || ang - a->ship.obj->vel.angle + 0x20 < 0x40) && ang - o->facing + 0x20 < 0x40)
            s->keys |= 0x10;
    }
}

void sub_0553a0(struct melee_obj *o)
{
    if (o->flags & 8)
        o->hit = sub_055470;
}

void sub_0553c0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if (s && s->ent) {
        o->pos = s->ent->pos;
        o->facing = o->owner->ent->facing;
    }
}

void sub_0553f0(struct melee_obj *o)
{
    if (o->f43)
        ((struct melee_obj *)o->f43)->vel = o->vel;
    if (o->wait) {
        o->wait--;
        return;
    }
    if (o->life < 0x14) {
        entity_next_frame(o);
        o->wait = 0;
        o->flags |= 0x20;
        return;
    }
    if ((signed char)++o->frame > 0x17)
        o->frame = 0x14;
    o->wait = 0;
    o->flags |= 0x20;
}

void sub_055470(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    ship_on_hit(o, by, at);
}

void sub_055490(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_obj *p;

    if (p = projectile_impact(o, by, at)) {
        melee_object_free(p);
        o->flags &= ~0x10;
    }
}

void sub_0554c0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    unsigned char r;
    int f, vx, vy, k, x, snd;

    if (o->owner == by->owner || !(by->mass <= 100 ? 1 : 0))
        return;
    if (o->wait2 && by == o->f43) {
        o->wait2++;
        return;
    }
    if (by == o->f43)
        return;
    o->wait2 = 2;
    r = melee_rand(0);
    by->vel.angle += r;
    vy = by->vel.y;
    vx = by->vel.x;
    if (abs(vx) > 0x1F40000 || abs(vy) > 0x1F40000)
        k = (short)(melee_rand(0) & 0x7FF);
    else
        k = (short)(melee_rand(0) & 0xFFF);
    k -= 0x800;
    if (k < 0)
        f = div64(0, 1, (-k << 16) >> 10);
    else
        f = (k << 16) >> 10;
    if (by->flags & 0x400)
        by->facing += r;
    x = fixmul(vx, fcos(r)) - fixmul(vy, fsin(r));
    by->vel.x = fixmul(x, f);
    x = fixmul(vx, fsin(r)) + fixmul(vy, fcos(r));
    by->vel.y = fixmul(x, f);
    if ((by->flags & 0x400) || by->life == 1) {
        entity_take_damage(by, o->mass);
        if (by->hp)
            o->flags |= 0x80;
        snd = o->mass / 2 + 0xE76;
        if (snd >= 0xE79)
            snd = 0xE79;
        play_sfx(snd, 1, 0);
    }
    o->f43 = by;
    o->vel = by->vel;
}

void sub_0556c0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -5)) {
        play_sfx(s->sfx[2], 1, 0);
        sub_0551c0(o);
        s->special_wait = 7;
    }
}

void sub_055710(struct melee_obj *o)
{
    if (o->wait2 && --o->wait2 == 0) {
        o->f43 = 0;
        vec_zero(&o->vel);
    }
}

void sub_055740(struct melee_obj *o)
{
    o->owner->turn_rate = 8;
    o->owner->energy = o->owner->max_energy = 0x18;
}

char sub_055760(void)
{
    return 10;
}

int sub_055770(void)
{
    return 1000;
}

unsigned char sub_055780(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    int dx, dy;

    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x20;
    m.speed = 0x50;
    m.hp = 1;
    m.mass = (o->owner->f1c ? 1 : 0) + 1;
    m.life = 10;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x5B;
    m.f47 = 0;
    dx = -fixmul(0x400000, fsin(m.facing));
    dy = fixmul(0x400000, fcos(m.facing));
    m.x = o->pos.x + dx;
    m.y = o->pos.y + dy;
    out[0] = weapon_spawn_missile(&m);
    m.x = o->pos.x - dx;
    m.y = o->pos.y - dy;
    out[1] = weapon_spawn_missile(&m);
    return 2;
}

struct melee_obj *sub_055890(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *p;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x64;
    m.speed = 0x78;
    m.hp = 1;
    m.mass = 0;
    m.life = 10;
    m.update = 0;
    m.wait2 = 0;
    m.sprite = 0x5C;
    m.f47 = 0;
    p = weapon_spawn_missile(&m);
    p->hit = (hitfn)sub_055c10;
    p->owner = s;
    return p;
}

void sub_055930(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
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
    if (t->obj && (q = t->obj->owner) && !(q->side & 0x20)) {
        if (!(q->side & 0x2000))
            t->mode = 0;
        else
            t->mode = 2;
    }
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
    p = sub_055890(&c);
    if (!p)
        return;
    if (p->flags & 8)
        p->pos = p->old;
    r = dat_0c37a8[player_input[(o->flags & 2) >> 1].kind];
    dat_0c21f0 = 4;
    dat_0c21f4 = 0xF;
    if (sub_0480a0(p, t->obj, p->life, r))
        s->keys |= 0x10;
    dat_0c21f4 = dat_0c21f0 = -1;
    melee_object_free(p);
}

void sub_055b50(void)
{
}

void sub_055b60(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *t;

    s = o->owner;
    t = o->f43;
    if (s->crew == 0 && s->ent->life == 1 && (s->ent->flags & 0x440) == 0x440) {
        o->life = 0;
        o->flags |= 0x10;
    }
    if (t && t->owner) {
        if (s->special_reload == 0) {
            if (t->owner->keys & 3)
                t->owner->keys ^= 3;
            s->special_reload++;
        }
        o->pos = t->pos;
        if (o->life <= 1)
            melee_queue_ship_remove(t->flags, 0x8A);
        return;
    }
    o->life = 0;
    o->flags |= 0x10;
}

struct melee_obj *sub_055c10(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_ship *s;
    struct melee_obj *g;

    s = o->owner;
    if (by->flags & 4) {
        g = melee_object_new(dat_0a9d9c);
        if (g) {
            g->hp = 0;
            g->life = 200;
            g->flags = o->flags & 3 | 0x440;
            g->update = sub_055b60;
            g->f43 = by;
            g->owner = o->owner;
            entity_set_class(g, 0);
            melee_object_insert_before(g, melee_object_first());
        }
        o->life = 0;
        o->flags |= 0x10;
        play_sfx(s->sfx[3], 1, 0);
        melee_queue_ship_push(by->flags, 0x8A);
        return 0;
    }
    return projectile_impact(o, by, at);
}

void sub_055ce0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *p;

    s = o->owner;
    s->special_reload = 0;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -3)) {
        play_sfx(s->sfx[2], 1, 0);
        if (p = sub_055890(o))
            melee_object_append(p);
        s->special_wait = 4;
    }
}

void sub_055d40(struct melee_obj *o)
{
    o->owner->f1d = 0x1E;
    o->owner->f1e = 3;
}

char sub_055d60(void)
{
    return 0x14;
}

int sub_055d70(void)
{
    return 1000;
}

