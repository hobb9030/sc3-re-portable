/* The weapons module, 0x521D0-0x52F30: a mechanical translation of `w521d0.c`, `w52560.c`, `w52690.c`, `w52820.c`, `w52880.c`, `w52a90.c`, `w52cb0.c`, `wip/w5256wip.c`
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

void sub_0521d0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *t;
    unsigned char a;

    s = o->owner;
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
    t = melee_object_new(dat_0a9c18);
    a = o->facing + 0x80;
    melee_object_insert_before(t, melee_object_first());
    t->flags = 0x448;
    t->life = 1;
    t->wait2 = 1;
    entity_set_class(t, 1);
    entity_set_color(t, 0x12);
    t->old = o->old;
    t->old.x += fixmul(0x80000, fcos(a));
    t->old.y += fixmul(0x80000, fsin(a));
    t->on_death = sub_052300;
    t->owner = s;
    t->pos = t->old;
    t->life--;
    t->flags |= 0x800;
}

void sub_052300(struct melee_obj *o)
{
    unsigned char c;

    c = entity_get_color(o);
    if (c < 0x1C) {
        o->life = o->wait2;
        entity_set_color(o, c + 2);
        o->flags &= ~0x30;
        o->flags |= 0x20;
    }
}

void sub_052340(struct melee_obj *o)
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
        t->owner->keys &= ~7;
        o->pos = t->pos;
        if (o->life <= 1)
            melee_queue_ship_remove(t->flags, 0x88);
        return;
    }
    o->life = 0;
    o->flags |= 0x10;
}

struct melee_obj *sub_0523e0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_ship *s;
    struct melee_obj *g;

    s = o->owner;
    if (by->flags & 4) {
        g = melee_object_new(dat_0a9c28);
        if (g) {
            g->hp = 0;
            g->life = 200;
            g->flags = o->flags & 3 | 0x440;
            g->update = sub_052340;
            g->f43 = by;
            g->owner = o->owner;
            entity_set_class(g, 0);
            melee_object_insert_before(g, melee_object_first());
        }
        o->life = 0;
        o->flags |= 0x10;
        play_sfx(s->sfx[3], 1, 0);
        melee_queue_ship_push(by->flags, 0x88);
        return 0;
    }
    return projectile_impact(o, by, at);
}

void sub_0524b0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *p;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -4)) {
        play_sfx(s->sfx[2], 1, 0);
        if (p = sub_051ce0(o))
            melee_object_append(p);
        s->special_wait = s->special_reload;
    }
}

signed char sub_052510(char a)
{
    return a ? 0x1E : 0x14;
}

void sub_052520(struct melee_obj *o)
{
    o->owner->f1e = 5;
    o->owner->mass = 6;
    o->owner->max_crew = o->owner->crew = sub_052510(1);
}

int sub_052550(void)
{
    return 1000;
}

void sub_052560(struct melee_obj *o)
{
    if (o->wait > 0) {
        o->wait--;
        return;
    }
    entity_next_frame(o);
    o->wait = o->wait2;
    o->flags |= 0x20;
}

unsigned char sub_052590(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    struct melee_obj *p;
    int i, vx, vy;
    unsigned char a;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x2B;
    m.speed = 0x60;
    m.hp = 1;
    m.mass = 1;
    m.life = 5;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x46;
    m.f47 = 0;
    for (i = 0, a = i << 6; i < 3; i++) {
        m.facing = o->facing + a;
        if (i == 2)
            m.facing += 0x40;
        p = weapon_spawn_missile(&m);
        *out++ = p;
        vec_get(&o->vel, &vx, &vy);
        vec_add(&p->vel, vx, vy);
        p->old.x -= vx;
        p->update = sub_052560;
        p->old.y -= vy;
        a += 0x40;
    }
    return 3;
}

void sub_052690(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;

    s = o->owner;
    if (dat_0c3470 && s->special_wait) {
        melee_object_free(dat_0c3470);
        dat_0c3470 = 0;
    }
    if (s->energy < s->max_energy && (s->special_wait == 0 || (signed char)melee_rand(0) < 0x14))
        s->keys |= 0x10;
    else
        s->keys &= ~0x10;
    sub_048c00(o, a, x);
}

void sub_0526f0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if (!(o->flags & 4)) {
        s->ent->on_death = sub_0526f0;
        return;
    }
    o->mass = 1;
    o->flags = o->flags & 3 | 0x10C;
    o->update = s->pre;
    o->commit = s->special;
    o->on_death = (void (*)(struct melee_obj *))s->weapon;
    s->pre = sub_052a90;
    s->special = sub_052be0;
    s->weapon = sub_052590;
    s->crew = 8;
    s->energy = 12;
    s->f1d = 0x40;
    s->f1e = 0x10;
    s->turn_reload = 0;
    s->thrust_reload = 0;
    s->special_reload = 0;
    s->keys = 0;
    SHIP_STATE(s) = 0;
    s->regen_wait = 0;
    s->weapon_wait = 0;
    s->special_wait = 0;
    o->wait = 0;
    o->wait2 = 0;
    o->life = 1;
    o->facing = (unsigned char)melee_rand(1) / 16 * 16;
    entity_set_class(o, 4);
    entity_set_sprite_set(o, 0x45);
    do {
        o->old.x = coord_wrap_x((melee_rand(1) & 0x3FFF) << 16);
        o->old.y = coord_wrap_y((melee_rand(1) & 0x3FFF) << 16);
    } while (sub_050550(o) || sub_050700(o));
    o->f43 = s->ent;
}

void sub_052820(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;

    o->life = 1;
    s = o->owner;
    o->flags &= ~0x10;
    if (s->crew == 0) {
        e = s->ent;
        if (e->mass + 1 > 100) {
            o->life = 0;
            o->flags |= 0x10;
            return;
        }
        e->mass = 11;
        s->pre = e->update;
        s->special = e->commit;
        s->weapon = (unsigned char (*)(struct melee_obj *, struct melee_obj **))e->on_death;
        o->on_death = sub_0526f0;
    }
}

void sub_052880(struct melee_obj *o)
{
    unsigned char c;

    c = entity_get_color(o);
    if (c != 0x1D) {
        o->life = 1;
        entity_set_color(o, c + 1);
        o->flags &= ~0x30;
        o->flags |= 0x20;
    }
}

void sub_0528c0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *p;
    unsigned char a;

    s = o->owner;
    if (!(s->ent->flags & 0x40)) {
        o->update = 0;
        return;
    }
    p = melee_object_new(dat_0a9c50);
    melee_object_append(p);
    p->flags = 0x448;
    p->life = 1;
    entity_set_class(p, 3);
    entity_set_color(p, 0x13);
    entity_set_sprite_set(p, 0x45);
    p->facing = o->owner->ent->facing;
    p->old = o->old;
    if (!(o->flags & 4)) {
        a = o->mass;
        p->old.x += fixmul(0x500000, fcos(a));
        p->old.y += fixmul(0x500000, fsin(a));
        o->update = 0;
    } else {
        a = o->facing;
        p->old.x -= fixmul(fixmul(0x500000, fcos(a)), (o->life - 1) << 16);
        p->old.y -= fixmul(fixmul(0x500000, fsin(a)), (o->life - 1) << 16);
        p->old.x = coord_wrap_x(p->old.x);
        p->old.y = coord_wrap_y(p->old.y);
    }
    p->mass = a;
    p->update = sub_0528c0;
    p->on_death = sub_052880;
    p->owner = s;
}

void sub_052a90(struct melee_obj *o)
{
    struct melee_ship *s;
    unsigned char save, d;
    short i;

    s = o->owner;
    if (o->flags & 8) {
        if ((unsigned)melee_rand(1) / 0x147 <= 0x32) {
            dat_0c3470 = melee_object_new(dat_0a9c60);
            dat_0c3470->flags = o->flags & 3 | 0x540;
            dat_0c3470->life = 1;
            dat_0c3470->on_death = sub_052820;
            dat_0c3470->owner = s;
            melee_object_insert_before(dat_0c3470, melee_object_first());
        }
        if (!o->f43) {
            s->pre = 0;
        } else {
            play_sfx(0xEAD, 1, 0);
            o->life = 12;
            entity_set_class(o, 0);
            o->flags |= 0x460;
            save = o->facing;
            vec_zero(&o->vel);
            for (i = 0, d = 0x20; i < 4; i++) {
                o->facing = save + d;
                d += 0x40;
                sub_0528c0(o);
            }
            o->facing = save;
        }
    }
    if (s->pre) {
        s->flags &= 0xE0;
        if (o->life == 1) {
            entity_set_class(o, 4);
            entity_set_sprite_set(o, 0x45);
            o->flags &= 0xFB9F;
            o->flags |= 0x20;
            s->pre = 0;
            melee_draw_player_crew_bar((o->flags & 2) >> 1);
        }
    }
}

void sub_052be0(struct melee_obj *o)
{
    struct melee_ship *s;
    short n;

    s = o->owner;
    if (s->special_reload) {
        s->special_reload--;
        return;
    }
    if ((SHIP_STATE(s) & 0x10) && s->energy < s->max_energy) {
        do
            n = dat_0c3456[(unsigned)melee_rand(1) % 13];
        while (n == dat_0c3474);
        dat_0c3474 = n;
        play_sfx(n, 1, 0);
        ship_add_energy(s, 2);
        s->special_reload = 0x10;
    }
}

signed char sub_052c60(char a)
{
    return a ? 0x10 : 8;
}

void sub_052c70(struct melee_obj *o)
{
    o->owner->f21 = 1;
    o->owner->mass = 2;
    o->owner->max_crew = o->owner->crew = sub_052c60(1);
}

int sub_052ca0(void)
{
    return 1000;
}

unsigned char sub_052cb0(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3;
    m.dist = 0x50;
    m.speed = 0x28;
    m.hp = 1;
    m.mass = 2;
    m.life = 0x3C;
    m.update = sub_052d50;
    m.wait2 = 1;
    m.sprite = 0x48;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->name = dat_0a9c88;
    (*out)->wait = 0;
    (*out)->f24 = 4;
    return 1;
}

void sub_052d50(struct melee_obj *o)
{
    unsigned char a;
    short sp;

    a = o->facing;
    if (o->wait > 0) {
        o->wait--;
    } else {
        if (sub_0497f0(o, &a) > 0) {
            o->facing = a;
            o->flags |= 0x20;
        }
        o->wait = 0;
    }
    sp = (0x3C - o->life) * 4 + 0x28;
    sp = sp < 0x28 ? sp : 0x28;
    vec_set_polar(&o->vel, sp << 17, a);
}

void sub_052dd0(struct melee_obj *o, struct melee_ai *a, int x)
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
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        if (v) {
            if (o->life <= 2 && (v > 0 || t->obj) && t->dist <= 2
                    && (v > 0 || (t->obj->flags & 4) || sub_0480a0(t->obj, o, 2, 0))
                    && (melee_rand(0) & 3))
                s->keys |= 0x10;
            t->obj = 0;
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
}

void sub_052f30(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if (o->flags & 8)
        o->hit = sub_053020;
    if (o->life > 2) {
        ship_add_energy(s, 2 - o->life);
        play_sfx(s->sfx[3], 1, 0);
    }
    if (!(SHIP_STATE(s) & 0x10)) {
        s->special_wait = 0;
    } else if (s->special_wait % 6 == 0 && ship_add_energy(s, -2) && s->special_wait == 0) {
        s->special_wait = s->special_reload;
        play_sfx(s->sfx[2], 1, 0);
    }
    if (s->special_wait == 0) {
        entity_set_sprite_set(o, 0x47);
        o->life = 1;
        return;
    }
    entity_set_sprite_set(o, 0x49);
    if (s->weapon_wait == 0)
        s->weapon_wait++;
    o->life = 2;
}

