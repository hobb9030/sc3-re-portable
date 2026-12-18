/* The weapons module, 0x4A040-0x4AFF0: a mechanical translation of `chmmr.c`, `chmmr2.c`, `chmmr3.c`, `chmmr4.c`, `projimp.c`, `projimp2.c`, `projimp3.c`, `projimp5.c`, `wip/chmmrwip.c`, `wip/projwip.c`, `wip/projwp2.c`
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

char sub_04a040(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_laser l;
    int r;
    unsigned char a;

    a = o->facing;
    l.facing = a;
    r = sub_049660(o, &l.facing);
    if (r > 0)
        l.facing = a + r;
    o->f43 = 0;
    l.x = o->pos.x;
    l.y = o->pos.y;
    l.dx = fixmul(0x2940000, fcos(l.facing));
    l.dy = fixmul(0x2940000, fsin(l.facing));
    l.flags = o->flags & 3 | 0x100;
    l.color = 0x0E;
    l.life = 0x0F;
    *out = weapon_spawn_laser(&l);
    return 1;
}

void sub_04a100(struct melee_obj *o, struct melee_ai *a, int n)
{
    struct melee_ship *s;
    struct melee_ship *q;
    unsigned short k;
    struct melee_aitgt *t;
    int ok;

    s = o->owner;
    s->keys |= 4;
    a->ship.mode = 2;
    sub_048c00(o, a, n);
    if (s->special_wait == 0) {
        t = &a->threat;
        s->keys &= ~0x10;
        if (t->obj && t->dist <= 6) {
            q = t->obj->owner;
            k = q->side & 4;
            if ((int)k && entity_get_sprite_set_idx(t->obj) == q->sprites[1]
                    || (q->side & 8) && entity_get_sprite_set_idx(t->obj) == q->sprites[2])
                ok = 1;
            else
                ok = 0;
            k = t->obj->flags & 4;
            if ((int)k || ok && (t->dist == 1 || (t->obj->flags & 0x4000)) || sub_0480a0(t->obj, o, 3, 0)) {
                if (!(melee_rand(0) & 3))
                    ((struct melee_kbits *)&s->keys)->k = 0x10;
            }
        }
    }
    if (s->energy <= 6)
        s->keys &= ~8;
}

void sub_04a220(struct melee_obj *o)
{
    struct melee_ship *s;
    int x;
    unsigned short k;
    int y;

    s = o->owner;
    if (!(o->flags & 0x40)) {
        if (o->wait2 == 0) {
            vec_zero(&o->vel);
            s->flags &= 0x7F;           /* only when wait2 is 0 (both under one jnz) */
        }
        if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -3)) {
            vec_zero(&o->vel);
            s->flags &= 0x70;
            o->life = 5;
            o->flags |= 0x460;
            entity_set_sprite_set(o, s->sprites[2]);
            play_sfx(s->sfx[2], 1, 0);
            s->special_wait = dat_0c2dd7;
        }
        return;
    }
    if (entity_get_sprite_set_idx(o) != s->sprites[2])
        return;
    s->weapon_wait++;
    s->special_wait++;
    s->regen_wait++;
    o->wait++;
    o->wait2++;
    k = o->life;
    if (k == 1) {
        o->flags &= 0xFBB7;
        o->flags |= 8;
        entity_set_sprite_set(o, s->sprites[0]);
    } else {
        k--;
        if (k < 2) {
            entity_prev_frame(o);
            o->flags |= 0x20;
            return;
        }
        if (k > 2) {
            entity_next_frame(o);
            o->flags |= 0x20;
            return;
        }
        x = o->old.x;
        y = o->old.y;
        do {
            o->old.x = melee_rand(1) % 10000 << 16;
            o->old.y = melee_rand(1) % 10000 << 16;
        } while (sub_050550(o) || sub_050700(o));
        o->pos.x = o->old.x;
        o->old.x = x;
        o->pos.y = o->old.y;
        o->old.y = y;
    }
    o->flags |= 0x20;
}

int sub_04a3d0(char full)
{
    if (full)
        return 12;
    return 6;
}

void sub_04a3e0(struct melee_obj *o)
{
    char n;
    struct melee_ship *s;

    s = o->owner;
    s->mass = 2;
    n = sub_04a3d0(1);
    o->owner->crew = n;
    o->owner->max_crew = n;
}

int sub_04a410(void)
{
    return 1000;
}

void sub_04a430(struct melee_obj *o)
{
    if (o->wait > 0) {
        o->wait--;
        return;
    }
    entity_next_frame(o);
    o->wait = o->wait2;
    o->flags |= 0x20;
}

void sub_04a460(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *t, *e;
    int dx, dy, r, ax, ay;
    unsigned n, m;
    unsigned char a;

    s = o->owner;
    s->special_wait = o->wait;
    t = s->ent;
    if (!t)
        return;
    dx = coord_delta_wrap_x(o->old.x - t->old.x);
    dy = coord_delta_wrap_y(o->old.y - t->old.y);
    ax = abs(dx) >> 16;
    ay = abs(dy) >> 16;
    n = ax * ax + ay * ay;
    if ((unsigned)melee_rand(0) / 0x147 <= 0x58 && n >= 0x3100) {
        e = melee_object_new(dat_0a9928);
        e->flags = o->flags & 3 | 0x548;
        e->wait = 0;
        e->wait2 = 0;
        e->life = 9;
        e->mass = 3;
        a = vec_angle_from_xy(dy, dx);
        m = isqrt32(n) - 0x6F;
        r = (unsigned)melee_rand(0) % m + 0x70;
        e->old.x = t->old.x + fixmul(r << 16, fcos(a));
        e->old.y = t->old.y + fixmul(r << 16, fsin(a));
        e->update = sub_04a430;
        e->owner = s;
        entity_set_class(e, 4);
        entity_set_sprite_set(e, 0x12);
        melee_object_append(e);
    }
}

int sub_04a5e0(struct melee_obj *o, struct melee_obj **out)
{
    unsigned char colors[5] = { 0x18, 0x17, 0x16, 0x15, 0x14 };
    struct melee_ship *s;
    struct melee_laser l;

    s = o->owner;
    l.facing = o->facing;
    l.x = o->pos.x;
    l.y = o->pos.y;
    l.dx = fixmul(0x3840000, fcos(l.facing));
    l.dy = fixmul(0x3840000, fsin(l.facing));
    l.flags = o->flags & 3 | 0x100;
    l.life = 0x1E;
    l.color = colors[s->special_wait];
    *out = weapon_spawn_laser(&l);
    (*out)->mass = 2;
    (*out)->on_death = sub_04a460;
    (*out)->wait = (s->special_wait + 1) % 5;
    return 1;
}

void sub_04a6d0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;

    sub_048c00(o, a, x);
    s = o->owner;
    s->keys &= ~0x10;
    if (s->special_wait == 0 && a->ship.obj && !(s->keys & 8) && a->ship.dist > 12
            && (unsigned char)(o->vel.angle - (unsigned char)(a->ship.obj->vel.angle + 0x80) + 0x40) > (unsigned char)0x80)
        s->keys |= 0x10;
}

void sub_04a720(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *p;
    int dx, i;
    unsigned char a;
    unsigned short b;
    int k;
    struct melee_obj *e;
    unsigned char start;
    struct melee_ship *owner;
    int dy;
    struct melee_obj *t;

    s = o->owner;
    if (SHIP_STATE(s) & 8) {
        p = melee_object_last();
        if (p != o && (p->flags & 3) == (o->flags & 3) && (p->flags & 8) && entity_get_class(p) == (char)2
                && !(s->special_wait & 1)) {
            e = melee_object_new(dat_0a9940);
            e->flags = o->flags & 3 | 0x548;
            e->life = 1;
            e->old = o->pos;
            entity_set_sprite_set(e, 0x11);
            e->facing = o->facing;
            e->owner = s;
            entity_set_class(e, 4);
            melee_object_append(e);
        }
    }
    if ((SHIP_STATE(s) & 0x10) && ship_add_energy(s, -1)) {
        play_sfx(0xE7E, 1, 0);
        start = 0;
        if (sub_049660(o, &start) >= 0) {
            t = o->f43;
            if (t->mass + 1 <= 100) {
                a = o->facing;
                dx = fixmul(0x1740000, fcos(a)) + o->pos.x - t->pos.x;
                dy = fixmul(0x1740000, fsin(a)) + o->pos.y - t->pos.y;
                dx = coord_delta_wrap_x(dx);
                dy = coord_delta_wrap_y(dy);
                a = b = (unsigned char)vec_angle_from_xy(dy, dx);
                k = 0x18 / t->mass << 16;
                vec_add(&t->vel, fixmul(k, fcos(b)), fixmul(k, fsin(b)));
                vec_get(&t->vel, &dx, &dy);
                owner = t->owner;
                for (i = 0; i < 5; i++) {
                    e = melee_object_new(dat_0a9954);
                    e->flags = t->flags & 3 | 0x1540;
                    e->life = 0;
                    e->old = t->pos;
                    e->old.x += fixmul(tractor_offsets[i] << 16, fcos(a));
                    e->old.y += fixmul(tractor_offsets[i] << 16, fsin(a));
                    e->pos = e->old;
                    e->owner = owner;
                    vec_set_xy(&e->vel, dx, dy);
                    entity_set_class(e, 3);
                    entity_set_color(e, i + 0x20);
                    e->set = t->set;
                    e->facing = t->facing;
                    melee_object_insert_before(e, melee_object_first());
                }
            }
        }
    }
    s->special_wait = 0;
}

void sub_04aaa0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *t;
    int dx, dy;
    unsigned ax, ay;
    unsigned char a;

    o->life++;
    entity_next_frame(o);
    o->flags |= 0x20;
    o->wait += 4;
    s = o->owner;
    t = s->ent;
    if (!t)
        return;
    s->side |= 0x10;
    dx = fixmul(0x1000000, fcos(o->wait)) + t->pos.x - o->old.x;
    dy = fixmul(0x1000000, fsin(o->wait)) + t->pos.y - o->old.y;
    dx = coord_delta_wrap_x(dx);
    dy = coord_delta_wrap_y(dy);
    ax = abs(dx) >> 16;
    ay = abs(dy) >> 16;
    if (ax * ax + ay * ay <= 0x6400)
        vec_set_xy(&o->vel, dx, dy);
    else {
        a = vec_angle_from_xy(dy, dx);
        vec_set_xy(&o->vel, fixmul(0xA00000, fcos(a)), fixmul(0xA00000, fsin(a)));
    }
}

void sub_04abe0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *z, *ship, *p, *n, *best;
    struct melee_laser l;
    unsigned pf, sf, f;
    unsigned short m;
    unsigned char hp;
    int dx, dy, ax, ay, d, bestd;
    s = o->owner;
    bestd = 0x181;
    best = 0;
    hp = 0xFF;
    z = o->f43;
    ship = s->ent;
    for (p = o->prev; p; p = n) {
        n = p ? p->prev : 0;
        if (((p->flags | ship->flags) & 3) != 3)
            continue;
        m = p->flags & 0x50;
        if (m)
            continue;
        f = ship->flags & p->flags;
        if (f & 0x80)
            continue;
        if ((f & 0x100) && ship->owner == p->owner)
            continue;
        if (ship->mass == 0 && p->mass == 0)
            continue;
        dx = p->pos.x - z->pos.x;
        dy = p->pos.y - z->pos.y;
        ax = abs(dx) >> 16;
        ay = abs(dy) >> 16;
        d = ax * ax + ay * ay;
        if (d > 0x24000)
            continue;
        if (p->hp < hp || p->hp == hp && d < bestd) {
            bestd = d;
            best = p;
            hp = p->hp;
        }
    }
    if (best) {
        l.x = z->pos.x;
        l.y = z->pos.y;
        l.facing = 0;
        l.dx = best->pos.x - z->pos.x;
        l.dy = best->pos.y - z->pos.y;
        l.color = 0x4D;
        l.life = 0;
        l.flags = z->flags & 3 | 0x100;
        p = weapon_spawn_laser(&l);
        p->f43 = 0;
        p->owner = s;
        melee_object_append(p);
        z->wait2 = 2;
    }
}

void sub_04ad80(struct melee_obj *o)
{
    struct melee_obj *e;

    if (o->wait2 != 0 || o->life == 0) {
        o->wait2--;
        return;
    }
    e = melee_object_new(dat_0a9968);
    melee_object_append(e);
    e->flags = o->flags & 3 | 0x448;
    e->on_death = sub_04abe0;
    e->f43 = o;
    e->owner = o->owner;
}

void sub_04add0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
}

void sub_04ade0(struct melee_obj *o)
{
    o->owner->side &= ~0x10;
    o->owner->side &= ~0x2000;
    o->life = 4;
    o->wait = 1;
    o->wait2 = 0;
    o->flags &= ~0x470;
    o->flags |= 0x460;
    entity_set_class(o, 0);
    o->update = sub_04a430;
    o->on_death = 0;
    o->commit = 0;
    o->hit = 0;
}

void sub_04ae40(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;
    unsigned char a;
    int i, n;

    s = o->owner;
    o = s->ent;
    if (!o)
        return;
    for (i = 0; i < 3; i++) {
        e = melee_object_new(dat_0a9984);
        e->flags = o->flags & 3 | 0x508;
        a = (i * 0x100 + 1) / 3;
        e->life = 2;
        e->hp = 10;
        e->mass = 10;
        e->wait = a;
        e->old.x = o->pos.x + fixmul(0x1000000, fcos(a));
        e->old.y = o->pos.y + fixmul(0x1000000, fsin(a));
        e->update = sub_04aaa0;
        e->commit = sub_04ad80;
        e->on_death = sub_04ade0;
        e->owner = s;
        e->hit = sub_04add0;
        entity_set_class(e, 4);
        entity_set_sprite_set(e, 0x13);
        n = ((unsigned char *)e->set)[5];
        e->frame = melee_rand(0) % n;
        melee_object_append(e);
    }
}

void sub_04af70(struct melee_obj *o)
{
    struct melee_obj *e;

    e = melee_object_new(dat_0a9994);
    e->flags = o->flags & 3 | 0x548;
    e->life = 0x10;
    e->on_death = sub_04ae40;
    e->owner = o->owner;
    entity_set_class(e, 0);
    melee_object_append(e);
    o->owner->pre = 0;
}

void sub_04afd0(struct melee_obj *o)
{
    o->owner->turn_rate = 8;
}

char sub_04afe0(void)
{
    return 0x2A;
}

int sub_04aff0(void)
{
    return 1000;
}

