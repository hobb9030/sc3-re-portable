/* The weapons module, 0x4D1C0-0x4DD70: a mechanical translation of `w4d750.c`, `w4d7a0.c`, `w4d960.c`, `w4da80.c`, `w4dbd0.c`, `wip/w4cawip.c`, `wip/w4d7wip.c`, `wip/w4dbwip.c`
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

void sub_04d1c0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    struct melee_obj *e;
    signed char a;
    char back, ang;
    unsigned char fr;
    int ok, snd, sp;
    short k, m1, m2, v, n;

    if (o->owner == by->owner && !(by->flags & 4))
        return;
    if ((by->flags & 0x400) || by->life == 1) {
        entity_take_damage(by, 1);
        if (by->hp)
            o->flags |= 0x80;
        play_sfx(0xE76, 1, 0);
    }
    o->mass = 10;
    a = vec_angle_from_xy(coord_delta_wrap_y(o->pos.y - by->pos.y), coord_delta_wrap_x(o->pos.x - by->pos.x));
    back = a + 0x80;
    m2 = by->mass;
    m1 = o->mass;
    k = 120;
    v = m2 * k / (m2 + o->mass);
    sp = v << 16;
    vec_set_xy(&o->vel, fixmul(sp, fcos(a)), fixmul(sp, fsin(a)));
    ok = by->mass + 1 <= 100;
    if (ok && by->cls != (char)2) {
        if (by->flags & 4) {
            by->owner->flags &= 0x3F;
            if (!(by->flags & 0x200)) {
                if (by->wait < 1)
                    by->wait++;
                if (by->wait2 < 3)
                    by->wait2 += 3;
            }
        }
        v = k * m1 / (m2 + m1);
        sp = v << 16;
        vec_set_xy(&by->vel, fixmul(sp, fcos(back)), fixmul(sp, fsin(back)));
        if (!(by->flags & 4))
            by->facing = by->vel.angle;
    }
    o->flags |= 0x80;
    by->flags |= 0x80;
    o->mass = 1;
    if (!(by->flags & 0x400)) {
        play_sfx(0xE76, 1, 0);
        o->hp -= 2;
    } else {
        snd = by->mass / 2; snd += 0xE76;
        if (snd >= 0xE79)
            snd = 0xE79;
        play_sfx(snd, 1, 0);
        if (o->hp <= by->mass)
            o->hp = 0;
        else
            o->hp -= by->mass;
    }
    if (o->hp)
        return;
    o->life = 0;
    o->flags |= 0xD0;
    e = melee_object_new(dat_0a9a30);
    melee_object_append(e);
    e->flags = o->flags & 3 | 0x448;
    entity_set_class(e, 4);
    e->old.x = at.x;
    e->old.y = at.y;
    ang = o->vel.angle;
    n = o->wait2;
    if (n > 0) {
        e->old.x += fixmul(n << 16, fcos(ang));
        e->old.y += fixmul(n << 16, fsin(ang));
    }
    e->facing = ang;
    entity_set_sprite_set(e, o->f47);
    fr = ((unsigned char *)e->set)[5];
    if (fr < 2) {
        e->life = 1;
    } else {
        e->update = entity_play_animation;
        e->life = fr;
        e->wait2 = 0;
        e->wait = 0;
    }
}

void sub_04d560(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *e;
    unsigned d;
    int dx, dy, ax, ay, ox, oy, i, r, tx, ty, ok;
    unsigned char a;

    s = o->owner;
    if (!(SHIP_STATE(s) & 0x10) || s->special_wait != 0)
        return;
    e = melee_get_other_ship(o);
    if (!e)
        return;
    ok = entity_get_class(e) != (char)3 || entity_get_color(e);
    if (!ok || !ship_add_energy(s, -5))
        return;
    dx = e->pos.x;
    dx -= o->pos.x;
    dy = e->pos.y;
    ty = o->pos.y;
    dx = coord_delta_wrap_x(dx);
    dy = coord_delta_wrap_y(dy - ty);
    ax = abs(dx) >> 16;
    ax *= ax;
    ay = abs(dy) >> 16;
    ay *= ay;
    a = vec_angle_from_xy(dy, dx);
    ox = e->old.x;
    d = ax + ay;
    oy = e->old.y;
    i = 0;
    do {
        r = (isqrt32(d) << 16) + (melee_rand(1) << 16) % 0x9C40000;
        tx = o->pos.x + fixmul(r, fcos(a));
        ty = o->pos.y + fixmul(r, fsin(a));
        e->old.x = coord_wrap_x(tx);
        e->old.y = coord_wrap_y(ty);
    } while (++i < 0x100 && (sub_050550(e) || sub_050700(e)));
    e->pos.x = e->old.x;
    e->pos.y = e->old.y;
    e->old.x = ox;
    e->old.y = oy;
    play_sfx(s->sfx[2], 1, 0);
    s->special_wait = 11;
}

signed char sub_04d750(char a)
{
    return a ? 0x18 : 0x14;
}

void sub_04d760(struct melee_obj *o)
{
    signed char c;

    o->owner->mass = 6;
    c = sub_04d750(1);
    o->owner->max_crew = c;
    o->owner->crew = c;
}

int sub_04d790(void)
{
    return 1000;
}

void sub_04d7a0(struct melee_obj *o)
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

void sub_04d860(struct melee_obj *o)
{
    if (o->life >= o->wait2)
        entity_next_frame(o);
    else
        entity_prev_frame(o);
    if (o->f43)
        o->pos = ((struct melee_obj *)o->f43)->pos;
    o->flags |= 0x20;
}

void sub_04d8a0(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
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
    e->update = sub_04d860;
    entity_set_sprite_set(e, 0x3A);
}

void sub_04d960(struct melee_obj *o, struct melee_ai *a, int x)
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

unsigned char sub_04da80(struct melee_obj *o, struct melee_obj **out)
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
    m.update = sub_04d7a0;
    m.wait2 = 0;
    m.sprite = 0x39;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    (*out)->hit = sub_04d8a0;
    (*out)->wait = 3;
    return 1;
}

void sub_04db30(struct melee_obj *o)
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

void sub_04dba0(struct melee_obj *o)
{
    o->owner->weapon_cost = 10;
}

char sub_04dbb0(void)
{
    return 0x14;
}

int sub_04dbc0(void)
{
    return 1000;
}

unsigned char sub_04dbd0(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.flags = o->flags & 3;
    m.dist = 100;
    m.speed = 0x28;
    m.hp = 1;
    m.mass = 2;
    m.life = 0x1E;
    m.update = 0;
    m.wait2 = 1;
    m.sprite = 0x27;
    m.f47 = 0;
    m.facing = o->facing - 8;
    out[0] = weapon_spawn_missile(&m);
    out[0]->wait = 0;
    out[0]->hit = (hitfn)sub_04e660;
    out[0]->commit = sub_04e030;
    m.facing = o->facing + 8;
    out[1] = weapon_spawn_missile(&m);
    out[1]->wait = 1;
    out[1]->hit = (hitfn)sub_04e660;
    out[1]->commit = sub_04e030;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x63;
    m.mass = 4;
    m.facing = o->facing;
    out[2] = weapon_spawn_missile(&m);
    out[2]->wait = 0;
    out[2]->hit = (hitfn)sub_04e6c0;
    entity_set_class(out[2], 1);
    entity_set_color(out[2], 0xFF);
    m.facing = o->facing - 4;
    out[3] = weapon_spawn_missile(&m);
    out[3]->wait = 0;
    out[3]->hit = (hitfn)sub_04e6c0;
    entity_set_class(out[3], 1);
    entity_set_color(out[3], 0xFF);
    m.facing = o->facing + 4;
    out[4] = weapon_spawn_missile(&m);
    out[4]->wait = 0;
    out[4]->hit = (hitfn)sub_04e6c0;
    entity_set_class(out[4], 1);
    entity_set_color(out[4], 0xFF);
    return 5;
}

void sub_04dd70(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s, *q;
    struct melee_aitgt *t;
    struct melee_obj *e;
    unsigned char ang;
    int d;
    int lim, ax, ay;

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
        if (s->crew > 5) {
            if (!(q->side & 0x2000)) {
                if (s->crew > 10) {
                    a->ship.mode = 0;
                    goto done;
                }
            } else {
                a->ship.mode = 2;
                goto done;
            }
        }
        a->ship.mode = 1;
        s->keys |= 0x10;
    }
done:
    sub_048c00(o, a, x);
    if (s->keys & 8) {
        if ((unsigned char)(o->facing - o->vel.angle + 0x20) <= (unsigned char)0x40) {
            ax = abs(o->vel.x) >> 16;
            ay = abs(o->vel.y) >> 16;
            if ((unsigned)(ax * ax + ay * ay) >= 0x12C0)
                s->keys &= ~8;
        }
    }
    if (s->special_wait != 0)
        return;
    s->keys &= ~0x10;
    t = &a->threat;
    if (t->obj && t->mode == (char)2) {
        if ((s->keys & 4) || s->turn_reload == 0
                || (unsigned char)(t->obj->vel.angle + 0xA0 - o->facing) > (unsigned char)0x40)
            s->keys |= 0x10;
    } else {
        e = a->ship.obj;
        if (!e)
            goto check;
        if (a->ship.mode == 0) {
            if (s->energy < 5)
                goto check;
            if ((unsigned)melee_rand(0) / 0x147 > s->crew / 5)
                goto check;
            if (s->turn_reload != 0)
                goto check;
            if ((SHIP_STATE(s) & 0x10) && (SHIP_STATE(s) & 0xC0))
                goto check;
            s->keys |= 0x10;
        } else if (a->ship.mode == (char)2) {
            ang = vec_angle_from_xy(coord_delta_wrap_y(a->ship.obj->pos.y - o->pos.y), coord_delta_wrap_x(e->pos.x - o->pos.x));
            lim = s->crew / 4;
            if ((unsigned)melee_rand(0) / 0x147 > lim)
                goto check;
            d = a->ship.dist;
            if (d <= 24 || d > 16)
                goto check;
            if ((unsigned char)(ang - (unsigned char)(o->facing + 0x80) + 0x40) > (unsigned char)0x80)
                goto check;
            if (d >= 12 && (unsigned char)(ang - (unsigned char)(a->ship.obj->vel.angle + 0x80) + 0x28) > 0x50)
                goto check;
            s->keys |= 0x10;
        }
    }
check:
    if ((s->keys & 0x10) && s->energy >= 0 && s->crew > 1)
        s->keys &= ~4;
}

