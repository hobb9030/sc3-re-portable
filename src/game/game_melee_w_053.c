/* The weapons module, 0x53010-0x53F60: a mechanical translation of `w52cb0.c`, `w531f0.c`, `w53240.c`, `w53530.c`, `w53650.c`, `w53850.c`, `w53990.c`, `w53d00.c`, `w53e00.c`, `w53e90.c`, `wip/w52cbwip.c`, `wip/w5324wip.c`, `wip/w5365wip.c`, `wip/w5399wip.c`, `wip/w53e0wip.c`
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

void sub_053010(void)
{
}

void sub_053020(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    unsigned char a;
    int vx, vy, nx, ny;

    if (o->life > 1 && (by->flags & 0x400) && by->mass && o->owner) {
        if (o->owner->energy >= by->mass) {
            a = vec_angle_from_xy(at.y - o->pos.y, at.x - o->pos.x) - by->vel.angle;
            if (a > (unsigned char)0x40 && a < 0xC0) {
                o->life += by->mass;
                by->facing += 0x80;
                by->vel.angle += 0x80;
                vx = by->vel.x;
                vy = by->vel.y;
                nx = fixmul(vx, fcos(0x80)) - fixmul(vy, fsin(0x80));
                by->vel.x = nx;
                ny = fixmul(nx, fsin(0x80)) + fixmul(vy, fcos(0x80));
                by->f43 = 0;
                by->pos.y += ny;
                by->vel.y = ny;
                by->flags &= ~0x100;
                by->pos.x += nx;
                by->flags ^= 3;
            }
            by->flags |= 0x80;
            return;
        }
        o->life = 1;
        entity_set_sprite_set(o, 0x47);
        by->mass -= o->owner->energy;
        o->owner->energy = 0;
        ship_on_hit(o, by, at);
        return;
    }
    ship_on_hit(o, by, at);
}

signed char sub_0531f0(char a)
{
    return a ? 8 : 4;
}

void sub_053200(struct melee_obj *o)
{
    o->owner->f1e = 6;
    o->owner->mass = 2;
    o->owner->max_crew = o->owner->crew = sub_0531f0(1);
}

int sub_053230(void)
{
    return 1000;
}

unsigned char sub_053240(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_ship *s;
    struct melee_missile m;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x5A;
    m.speed = 0x64;
    m.hp = 1;
    m.mass = 4;
    m.life = 0xF;
    if (o->flags & 4)
        m.update = sub_053530;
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

void sub_0532f0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *ship, *e, *prev, *p;
    struct melee_missile m;
    unsigned char fired;
    unsigned short i;
    short d;
    int x, y, vx, vy, dx, dy, ax, ay, sx, sy, ok;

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
        for (i = 1; i <= 5; i++) {
            dx = coord_delta_wrap_x(x - sx);
            dy = coord_delta_wrap_y(y - sy);
            ax = abs(dx) >> 16;
            ay = abs(dy) >> 16;
            if ((unsigned)(ax * ax + ay * ay) <= i * i * 0x6400)
                break;
            x = coord_wrap_x(x + vx);
            y = coord_wrap_y(y + vy);
        }
        if (i > 5)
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

void sub_053530(struct melee_obj *o)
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
    vec_set_polar(&o->vel, 0xC80000, a);
}

void sub_053590(struct melee_obj *o, struct melee_ai *a, int x)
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

void sub_0535e0(void)
{
}

void sub_0535f0(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0)
        sub_0532f0(o);
}

void sub_053620(struct melee_obj *o)
{
    o->owner->regen_reload = 3;
}

char sub_053630(void)
{
    return 0x28;
}

int sub_053640(void)
{
    return 1000;
}

void sub_053650(struct melee_obj *o)
{
    unsigned char a;

    if (o->wait > 0) {
        o->wait--;
        return;
    }
    a = o->facing;
    if (sub_049660(o, &a) > 0) {
        o->facing = a;
        o->flags |= 0x20;
        vec_set_polar(&o->vel, 0x400000, a);
    }
    o->wait = 1;
}

void sub_0536b0(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_missile m;
    struct melee_obj *p;

    s = o->owner;
    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing + 0x80;
    m.flags = o->flags & 3 | 0x8000;
    m.dist = fixmul(0x180000, 0x2BDC1) >> 16;
    m.speed = 0x20;
    m.hp = 1;
    m.mass = (o->owner->f1c ? 1 : 0) + 2;
    m.life = 0x1E;
    m.update = sub_053650;
    m.wait2 = fixmul(0x40000, 0x2BDC1) >> 16;
    m.sprite = 0x4C;
    m.f47 = 0;
    p = weapon_spawn_missile(&m);
    p->wait = 1;
    p->owner = s;
    melee_object_append(p);
}

void sub_053780(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    unsigned char back, ang;

    sub_048c00(o, a, x);
    s = o->owner;
    s->keys &= ~0x10;
    if (s->special_wait == 0 && a->ship.obj && a->ship.dist <= 0x18) {
        back = o->vel.angle + 0x80;
        ang = vec_angle_from_xy(a->ship.obj->old.y - o->old.y, a->ship.obj->old.x - o->old.x);
        if (ang - (o->facing + 0x80) + 0x40 <= 0x80
                && (a->ship.dist <= 8 || (unsigned char)(ang + 0x80 - a->ship.obj->vel.angle + 0x40) <= (unsigned char)0x80)
                && (!(SHIP_STATE(s) & 0x140) || (unsigned char)(ang - back + 0x40) <= (unsigned char)0x80))
            s->keys |= 0x10;
    }
}

unsigned char sub_053850(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = fixmul(0x140000, 0x2BDC1) >> 16;
    m.speed = 0x78;
    m.hp = 1;
    m.mass = 1;
    m.life = 10;
    m.update = 0;
    m.wait2 = fixmul(0x10000, 0x2BDC1) >> 16;
    m.sprite = 6;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    return 1;
}

void sub_053900(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -3)) {
        play_sfx(0xEBF, 1, 0);
        sub_0536b0(o);
        s->special_wait = dat_0c3557;
    }
}

void sub_053960(struct melee_obj *o)
{
    o->owner->f1d = 0x3C;
}

char sub_053970(void)
{
    return 0x1E;
}

int sub_053980(void)
{
    return 1000;
}

unsigned char sub_053990(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x38;
    m.speed = 0x78;
    m.hp = 1;
    m.mass = 2;
    m.life = 10;
    m.update = 0;
    m.wait2 = 3;
    m.sprite = 0x4E;
    m.f47 = 0;
    *out = weapon_spawn_missile(&m);
    return 1;
}

void sub_053a20(struct melee_obj *e, struct melee_obj *o, signed char n)
{
    struct melee_obj *c;
    struct srect r;
    signed char a;
    int cx, cy, rx, ry;

    if (e->owner->side & 0x40)
        return;
    a = e->vel.angle + 0x80;
    cx = fixmul(0xFA0000, fcos(a));
    cy = fixmul(0xFA0000, fsin(a));
    while (--n != (signed char)-1) {
        c = melee_object_new(dat_0a9cd8);
        ship_add_crew(e->owner, -1);
        melee_object_append(c);
        c->hp = 1;
        c->flags = 0x4408;
        c->life = 300;
        entity_set_class(c, 1);
        entity_set_color(c, 2);
        c->update = sub_049f30;
        c->hit = sub_049fd0;
        c->owner = e->owner;
        c->f43 = o->owner->ent;
        entity_get_sprite_rect(e, &r);
        rx = melee_rand(0) % (r.x1 - r.x0);
        ry = melee_rand(0) % (r.y1 - r.y0);
        c->old.x = e->old.x + cx + (rx << 16);
        c->old.y = e->old.y + cy + (ry << 16);
    }
}

void sub_053b90(struct melee_obj *o)
{
    struct melee_obj *e, *next;
    int dx, dy, n;

    if (o->flags & 4) {
        e = melee_object_new(dat_0a9ce8);
        e->pos = o->pos;
        e->life = 0;
        e->on_death = sub_053b90;
        e->flags = o->flags & 3 | 0x448;
        e->f43 = 0;
        e->owner = o->owner;
        melee_object_append(e);
        return;
    }
    for (e = melee_object_first(); e; e = next) {
        next = e ? e->next : 0;
        if ((e->flags & 4) && ((e->flags & 3) != (o->flags & 3)) && e->owner->crew > 1) {
            dx = abs(coord_delta_wrap_x(e->pos.x - o->pos.x)) / 4;
            dy = abs(coord_delta_wrap_x(e->pos.y - o->pos.y)) / 4;
            if ((unsigned)((dx >> 16) * (dx >> 16) + (dy >> 16) * (dy >> 16)) <= 90000) {
                n = (300 - isqrt32((dx >> 16) * (dx >> 16) + (dy >> 16) * (dy >> 16))) * 8 / 300 + 1;
                if (n >= e->owner->crew)
                    n = e->owner->crew - 1;
                sub_053a20(e, o, n);
            }
        }
    }
}

void sub_053d00(struct melee_obj *o, struct melee_ai *a, int x)
{
    struct melee_ship *s;
    struct melee_obj *e;

    sub_048c00(o, a, x);
    if (!a->ship.obj)
        return;
    s = o->owner;
    if (!(a->ship.obj->owner->side & 0x40) && s->special_wait == 0 && a->ship.obj->owner->crew > 1 && a->ship.dist <= 14)
        s->keys |= 0x10;
    else
        s->keys &= ~0x10;
}

void sub_053d50(struct melee_obj *o)
{
    struct melee_ship *s;

    s = o->owner;
    if ((SHIP_STATE(s) & 0x10) && s->special_wait == 0 && ship_add_energy(s, -5)) {
        play_sfx(0xEC1, 1, 0);
        sub_053b90(o);
        s->special_wait = s->special_reload;
    }
}

void sub_053db0(struct melee_obj *o)
{
    o->owner->regen_reload = 4;
    o->owner->special_reload = 0xE;
    o->owner->energy = o->owner->max_energy = 0x18;
}

char sub_053de0(void)
{
    return 0x2A;
}

int sub_053df0(void)
{
    return 1000;
}

unsigned char sub_053e00(struct melee_obj *o, struct melee_obj **out)
{
    struct melee_missile m;

    m.x = o->pos.x;
    m.y = o->pos.y;
    m.facing = o->facing;
    m.flags = o->flags & 3 | 0x100;
    m.dist = 0x64;
    m.speed = 0x50;
    m.hp = 10;
    m.mass = 6;
    m.life = 0x14;
    m.update = 0;
    m.wait2 = 8;
    m.sprite = 0x50;
    m.f47 = 0x51;
    *out = weapon_spawn_missile(&m);
    return 1;
}

void sub_053e90(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_laser l;
    struct melee_obj *p;

    s = o->owner;
    l.x = o->pos.x;
    l.y = o->pos.y;
    l.facing = o->wait2;
    l.dx = fixmul(0x1800000, fcos(l.facing));
    l.dy = fixmul(0x1800000, fsin(l.facing));
    l.flags = o->flags & 3 | 0x100;
    l.life = 4;
    l.color = 0xE;
    p = weapon_spawn_laser(&l);
    p->owner = s;
    melee_object_append(p);
    o->commit = 0;
    o->wait2 = 8;
    play_sfx(0xEC5, 1, 0);
}

void sub_053f60(struct melee_obj *o)
{
    int ax, ay;
    int dx, dy;
    struct melee_ship *s;
    struct melee_obj *t;
    unsigned char a, follow;

    o->owner->special_reload++;
    if (400 - o->life <= 6 || (o->flags & 0x20))
        return;
    s = o->owner;
    a = o->facing;
    follow = 1;
    if ((((unsigned char)o->life & 1) || o->f43 || sub_049660(o, &a) >= 0) && (s->crew == 0 || o->life >= 0x7D)) {
        o->flags |= 0x100;
    } else if (s->crew) {
        dy = s->ent->old.y;
        dx = s->ent->old.x - o->old.x;
        dy -= o->old.y;
        dx = coord_delta_wrap_x(dx);
        dy = coord_delta_wrap_y(dy);
        a = ((unsigned short)vec_angle_from_xy(dy, dx) + 8) / 16 * 16;
        o->flags &= ~0x100;
        follow = 0;
    }
    t = o->f43;
    if (o->wait2 > 0)
        o->wait2--;
    if (t) {
        dx = t->old.x - o->old.x;
        dy = t->old.y - o->old.y;
        dx = coord_delta_wrap_x(dx);
        dy = coord_delta_wrap_y(dy);
        ax = abs(dx) >> 16;
        ay = abs(dy) >> 16;
        if (o->wait2 == 0 && (unsigned)(ax * ax + ay * ay) < 0x14400) {
            o->wait2 = vec_angle_from_xy(dy, dx);
            o->commit = sub_053e90;
        }
        if (follow) {
            a = t->facing;
            if (o->wait & 1) {
                dx += fixmul(0xF00000, fcos(a - 0x40));
                dy += fixmul(0xF00000, fsin(a - 0x40));
            } else {
                dx += fixmul(0xF00000, fcos(a + 0x40));
                dy += fixmul(0xF00000, fsin(a + 0x40));
            }
            a = vec_angle_from_xy(dy, dx);
        }
    }
    o->flags |= 0x20;
    o->facing = (a + 8) / 16 * 16;
    vec_set_polar(&o->vel, 0x400000, a);
}

