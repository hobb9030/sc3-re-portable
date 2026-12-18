/* The weapons module, 0x500E0-0x50E30: a mechanical translation of `w4ff90.c`, `w4fff0.c`, `w50120.c`, `w502e0.c`, `w50400.c`, `w50700.c`, `w50a30.c`, `w50a70.c`, `w50c60.c`, `wip/w5012wip.c`, `wip/w5055wip.c`, `wip/w50a3wip.c`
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

void sub_0500e0(void)
{
}

void sub_0500f0(struct melee_obj *o)
{
    o->owner->f1e = 5;
}

char sub_050100(void)
{
    return 0x14;
}

int sub_050110(void)
{
    return 1000;
}

void sub_050120(struct melee_obj *o)
{
    short n;
    unsigned char a;

    if (o->mass > o->hp)
        o->life = o->hp * 13;
    else
        o->hp = (o->life * 10 + 129) / 130;
    o->mass = o->hp;
    n = 10 - (o->life + 12) / 13;
    if (n != (signed char)o->frame) {
        o->frame = n;
        o->flags |= 0x20;
    }
    if (o->wait > 0) {
        o->wait--;
    } else {
        a = o->vel.angle;
        if (sub_049660(o, &a) > 0)
            vec_set_polar(&o->vel, 0x400000, a);
        o->wait = 1;
    }
}

void sub_0501e0(struct melee_obj *o)
{
    if (o->life >= o->wait2)
        entity_next_frame(o);
    else
        entity_prev_frame(o);
    if (o->f43)
        o->pos = ((struct melee_obj *)o->f43)->pos;
    o->flags |= 0x20;
}

void sub_050220(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_obj *e;
    int m;
    short n;

    m = o->mass;
    if (by->owner == o->owner && !(by->flags & 4))
        return;
    e = projectile_impact(o, by, at);
    if (!e)
        return;
    e->owner = o->owner;
    if (!(by->flags & 4))
        e->f43 = 0;
    else
        e->f43 = by;
    n = ((short)m * 8 + 9) / 10;
    e->old = by->old;
    if (n == 0)
        n = 1;
    e->wait2 = n;
    e->life = n * 2 - 1;
    e->update = sub_0501e0;
    entity_set_sprite_set(e, 0x3A);
}

void sub_0502e0(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_aitgt *t;
    struct melee_ship *s;
    unsigned char back, ang;
    int dx, dy;

    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if ((t->obj->flags & 0x400) && !(t->obj->flags & 0x4000))
            t->mode = 1;
        else
            t->mode = 0;
    }
    sub_048c00(o, a, x);
    s = o->owner;
    if (a->threat.mode == 0)
        s->keys &= ~4;
    t = &a->ship;
    if (s->weapon_wait == 0 && t->obj && (t->dist <= 16 || s->crew == s->max_crew)) {
        back = o->vel.angle + 0x80;
        dx = t->obj->old.x - o->old.x;
        dy = t->obj->old.y - o->old.y;
        ang = vec_angle_from_xy(dy, dx);
        if ((unsigned char)(ang - o->facing + 0x40) <= (unsigned char)0x80
                && (!(SHIP_STATE(s) & 0x140) || (unsigned char)(ang - back + 0x20) <= (unsigned char)0x40))
            s->keys |= 8;
    }
    if (s->special_wait == 0) {
        s->keys &= ~0x10;
        s->f49 = 0xC80;
        if (s->crew < s->max_crew) {
            s->f49 = 0x1040;
            if (s->energy >= 0x28 && !(s->keys & 8))
                s->keys |= 0x10;
        }
    }
}

unsigned char sub_050400(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x8000;
    m.dist = fixmul(0x200000, 0x2BDC1) >> 16;
    m.speed = 0x20;
    m.hp = 10;
    m.mass = 10;
    m.life = 0x82;
    m.update = sub_050120;
    m.wait2 = 0;
    m.sprite = 0x39;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->hit = sub_050220;
    (*out)->wait = 3;
    return 1;
}

void sub_0504b0(struct melee_obj *o)
{
    struct melee_ship *s;
    int n;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && s->crew < s->max_crew && ship_add_energy(s, -40)) {
        play_sfx(0xE9D, 1, 0);
        n = s->max_crew - s->crew;
        if (n >= 4)
            n = 4;
        ship_add_crew(s, n);
        s->special_wait = s->special_reload;
    }
}

void sub_050520(struct melee_obj *o)
{
    o->owner->weapon_cost = 10;
}

char sub_050530(void)
{
    return 0x14;
}

int sub_050540(void)
{
    return 1000;
}

char sub_050550(struct melee_obj *o)
{
    struct melee_obj *e;
    unsigned char big, eb, a;
    int dx, dy;

    big = !(o->flags & 0x50) && o->mass + 1 > 100 ? (unsigned char)1 : (unsigned char)0;
    for (e = melee_object_first(); e; e = e ? e->next : 0) {
        if (e == o || (e->flags & 0x50))
            continue;
        eb = e->mass + 1 > 100;
        if (eb == big)
            continue;
        if (!(o->flags & 0x800)) {
            dx = o->old.x - e->old.x;
            dy = o->old.y - e->old.y;
        } else {
            dx = o->pos.x - e->pos.x;
            dy = o->pos.y - e->pos.y;
        }
        dx = coord_delta_wrap_x(dx) / 4;
        dy = coord_delta_wrap_y(dy) / 4;
        if ((dx >> 16) * (dx >> 16) + (dy >> 16) * (dy >> 16) > dat_0c1216 * dat_0c1216)
            continue;
        if (eb)
            return 1;
        a = vec_angle_from_xy(dy, dx);
        vec_add(&e->vel, fixmul(dat_0c1214 << 16, fcos(a)), fixmul(dat_0c1214 << 16, fsin(a)));
        if (e->flags & 4) {
            e->owner->flags &= 0x7F;
            e->owner->flags2 |= 1;
        }
    }
    return 0;
}

char sub_050700(struct melee_obj *o)
{
    struct melee_obj *e;
    melee_hitpt at;

    for (e = melee_object_first(); e; e = e ? e->next : 0) {
        if (e == o)
            continue;
        if ((e->flags & 0x50) && !(e->flags & 4))
            continue;
        if (melee_check_collision(o, e, 1, &at))
            return 1;
    }
    return 0;
}

struct melee_obj *sub_050770(void)
{
    struct melee_obj *p;

    p = melee_object_new(dat_0a9b7c);
    p->hp = 200;
    p->flags = 8;
    p->life = 2;
    entity_set_class(p, 4);
    entity_set_sprite_set(p, 2);
    p->hit = ship_on_hit;
    p->commit = (void (*)(struct melee_obj *))sub_050550;
    vec_zero(&p->vel);
    do {
        p->old.x = 0x36B00000;
        p->old.y = 0x36B00000;
        p->pos = p->old;
    } while (sub_050550(p) || sub_050700(p));
    p->mass = p->hp;
    melee_object_append(p);
    return p;
}

struct melee_obj *sub_050800(struct melee_obj *o)
{
    struct melee_obj *r;

    r = melee_object_new(dat_0a9b84);
    melee_object_append(r);
    r->flags = 0x448;
    r->life = 5;
    r->wait = 0;
    entity_set_class(r, 4);
    entity_set_sprite_set(r, 5);
    r->old = o->old;
    r->update = entity_play_animation;
    r->on_death = (void (*)(struct melee_obj *))sub_0508a0;
    return r;
}

void sub_050860(struct melee_obj *o)
{
    if (o->wait > 0) {
        o->wait--;
        return;
    }
    if (o->wait2 & 0x80)
        entity_prev_frame(o);
    else
        entity_next_frame(o);
    o->flags |= 0x20;
    o->wait = o->wait2 & 0x7F;
}

struct melee_obj *sub_0508a0(void)
{
    struct melee_obj *a, *p1, *p2;
    int by, bx, ay, ax;

    a = melee_object_new(dat_0a9b94);
    a->hp = 1;
    a->mass = 3;
    a->flags = 8;
    a->life = 1;
    entity_set_class(a, 4);
    bx = 0;
    by = 0;
    entity_set_sprite_set(a, ((melee_rand(1) & 1) ? 0 : 1) + 3);
    melee_get_player_ships(&p1, &p2);
    if (p1) {
        bx = p1->old.x;
        by = p1->old.y;
        ax = bx;
        ay = by;
    }
    if (p2) {
        bx = p2->old.x;
        by = p2->old.y;
    }
    if (!p1) {
        ax = bx;
        ay = by;
    }
    if (melee_rand(1) & 1) {
        a->old.y = coord_wrap_y((ax + bx) / 2 + 0x13880000);
        a->old.y = (melee_rand(1) % 10000) << 16;
    } else {
        a->old.x = (melee_rand(1) % 10000) << 16;
        a->old.y = coord_wrap_y((by + ay) / 2 + 0x13880000);
    }
    vec_set_polar(&a->vel, ((melee_rand(1) & 7) * 4 + 0x10) << 16, sub_06171c());
    a->wait = a->wait2 = sub_06171c() & 3;
    a->wait2 |= melee_rand(1) & 0x80;
    a->update = sub_050860;
    a->on_death = (void (*)(struct melee_obj *))sub_050800;
    a->hit = ship_on_hit;
    melee_object_append(a);
    return a;
}

void sub_050a30(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    if ((o->flags & 3) != (by->flags & 3))
        projectile_impact(o, by, at);
}

int sub_050a70(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;
    struct melee_ship *s;
    struct melee_obj *e;
    struct melee_obj *p;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.sprite = 0x3C;
    m.f47 = 0x3E;
    p = o->next;
    e = p;
    if (p->wait == 0 && (SHIP_STATE(s) & 0x10) && (SHIP_STATE(s) & 3)) {
        if (SHIP_STATE(s) & 2)
            p->wait2 += 0x10;
        else
            p->wait2 -= 0x10;
        e->wait = 4;
    }
    m.facing = o->facing + e->wait2;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x26;
    m.speed = 0x78;
    m.hp = 2;
    m.mass = 3;
    m.life = 0xC;
    m.update = 0;
    m.wait2 = 1;
    *out = weapon_spawn_missile(&m);
    (*out)->hit = sub_050a30;
    return 1;
}

char sub_050b70(struct melee_obj *o, char flag)
{
    struct melee_obj *e, *prev;
    char used[12];
    signed char n, cnt;

    n = o->owner->f1c ? 12 : 8;
    while (--n != (signed char)-1)
        used[n] = 0;
    cnt = 0;
    for (e = melee_object_last(); e; e = prev) {
        prev = e ? e->prev : 0;
        if (entity_get_sprite_set_idx(e) == (char)0x3D && (e->flags & 3) == (o->flags & 3) && e->life
                && !(e->flags & 0x410)) {
            if (e->flags & 0x40)
                used[e->wait] = 1;
            if (++cnt == (o->owner->f1c ? 12 : 8))
                prev = 0;
        }
    }
    if (flag) {
        cnt = 0;
        while (used[cnt])
            cnt++;
    }
    return cnt;
}

void sub_050c60(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_obj *e;
    struct melee_ship *s, *q;
    struct melee_aitgt *t;
    unsigned char ang, r;
    int dx, dy;

    e = o ? o->next : 0;
    e->wait++;
    sub_048c00(o, a, x);
    e->wait--;
    s = o->owner;
    t = &a->ship;
    if (!a->ship.obj) {
        s->keys &= ~0x10;
        return;
    }
    if (s->special_wait == 1)
        return;
    if (o->wait == 0 && a->ship.mode == (char)2 && a->ship.dist < 0x18 && (SHIP_STATE(s) & 0xC0) && !(s->keys & 4)) {
        dx = a->ship.obj->pos.x - o->pos.x;
        dy = a->ship.obj->pos.y - o->pos.y;
        if ((unsigned char)(o->vel.angle - vec_angle_from_xy(dy, dx) + 0x30) >= 0x60)
            s->keys &= ~3;
    }
    s->keys &= ~0x10;
    if (o->wait == 0 && !(s->keys & 0xB) && e->wait == 0) {
        ang = o->facing + e->wait2;
        r = sub_049660(e, &ang);
        if (r > 0) {
            s->keys |= 0x10;
            if (r == (unsigned char)0x80)
                r += (melee_rand(0) & 1) * 2 - 1;
            if (r < (unsigned char)0x80)
                s->keys |= 2;
            else
                s->keys |= 1;
        }
    }
    q = t->obj->owner;
    if (s->special_wait == 0 && !(s->keys & 8) && (signed char)(s->max_crew / 4) < s->crew && !(q->side & 0x10)) {
        if ((unsigned short)q->f47 < 0x19 || t->dist <= 12 || sub_050b70(o, 0) < 2)
            s->keys |= 0x18;
    }
}

void sub_050df0(struct melee_obj *o)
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

void sub_050e30(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;
    unsigned char r;

    s = o->owner;
    if (s->crew == 0 && s->ent->life == 1 && (s->ent->flags & 0x440) == 0x440) {
        o->life = 0;
        o->flags |= 0x10;
    }
    if (o->wait2)
        o->wait2--;
    for (e = melee_object_first(); e; e = e ? e->next : 0) {
        if ((e->flags & 4) && (char)((e->flags & 3) != (o->flags & 3))) {
            if (o->wait2 == 12)
                o->wait2--;
            o->pos = e->pos;
            if (e->owner->crew == 0 || o->life == 0) {
                melee_queue_ship_remove(e->flags, 0x87);
                e = 0;
            } else if (o->wait2 == 0) {
                o->wait2 = 12;
                r = melee_rand(0);
                if (r < 0x10) {
                    o->flags |= 0x10;
                    o->life = 0;
                    play_sfx(0xEA7, 1, 0);
                    melee_queue_ship_remove(e->flags, 0x87);
                } else if (r < 0x90) {
                    if (!ship_add_crew(e->owner, -1))
                        e->life = 0;
                    o->wait2++;
                    play_sfx(0xEA6, 1, 0);
                }
            }
            break;
        }
    }
    if (!e && o->life) {
        o->flags &= ~0x4060;
        o->flags |= 0x4020;
        entity_set_class(o, 4);
        o->wait2 = 0;
        o->wait = 0;
        o->facing = melee_rand(0);
        o->update = sub_051000;
    }
}

