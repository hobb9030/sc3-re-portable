/* The weapons module, 0x100000-0x100000: a mechanical translation of `projimp.c`, `projimp4.c`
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

struct melee_obj *projectile_impact(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    signed char dmg, d;
    struct melee_obj *e, *w;
    unsigned char a;

    if (!(o->flags & 0x80)) {
        dmg = o->mass;
        if (dmg && ((by->flags & 0x400) || by->life == 1)) {
            entity_take_damage(by, dmg);
            if (by->hp)
                o->flags |= 0x80;
        }
        if (!(by->flags & 0x400) || !(by->flags & 0x80) && o->hp <= by->mass) {
            play_sfx(dmg / 2 + 0xE76 < 0xE79 ? dmg / 2 + 0xE76 : 0xE79, 1, 0);
            if (entity_get_class(o) != (char)2)
                o->flags |= 0x10;
            o->hp = 0;
            o->life = 0;
            o->flags |= 0xC0;
            w = e = melee_object_new(dat_0a98d0);
            melee_object_append(e);
            e->flags = o->flags & 3 | 0x448;
            entity_set_class(e, 4);
            e->old.x = at.x;
            e->old.y = at.y;
            a = o->vel.angle;
            d = o->wait2;
            if (d > 0) {
                e->old.x += fixmul(d << 16, fcos(a));
                e->old.y += fixmul(d << 16, fsin(a));
            }
            w->facing = a;
            entity_set_sprite_set(w, o->f47);
            if (((unsigned char *)w->set)[5] < 2) {
                w->life = 1;
            } else {
                w->life = ((unsigned char *)w->set)[5];
                w->update = entity_play_animation;
                w->wait2 = 0;
                w->wait = 0;
            }
            return w;
        }
    }
    return 0;
}

struct melee_obj *weapon_spawn_laser(struct melee_laser *l)
{
    struct melee_obj *o;

    o = melee_object_new(dat_0a98e0);
    o->hp = 1;
    o->mass = 1;
    o->flags = l->flags | 0x408;
    o->life = 1;
    o->hit = projectile_impact;
    o->wait2 = 1;
    o->f47 = 7;
    o->old.x = l->x + fixmul(l->life << 18, fcos(l->facing));
    o->old.y = l->y + fixmul(l->life << 18, fsin(l->facing));
    entity_set_class(o, 2);
    entity_set_color(o, l->color);
    vec_set_xy(&o->vel, l->dx + (l->x - o->old.x), l->dy + (l->y - o->old.y));
    return o;
}

struct melee_obj *weapon_spawn_missile(struct melee_missile *m)
{
    struct melee_obj *o;
    unsigned char a;
    unsigned short u;
    int vx, vy;

    a = m->facing;
    o = melee_object_new(dat_0a98e8);
    o->hp = m->hp;
    o->mass = m->mass;
    o->flags = m->flags | 0x408;
    o->life = m->life;
    o->facing = a;
    entity_set_class(o, 4);
    entity_set_sprite_set(o, m->sprite);
    o->update = m->update;
    o->hit = projectile_impact;
    o->wait2 = m->wait2;
    if (!m->f47)
        o->f47 = 7;
    else
        o->f47 = m->f47;
    u = a;
    o->old.x = m->x + fixmul(fixmul(m->dist << 16, 0x2BDC1), fcos(u));
    o->old.y = m->y + fixmul(fixmul(m->dist << 16, 0x2BDC1), fsin(u));
    vx = fixmul(m->speed << 17, fcos(u));
    vy = fixmul(m->speed << 17, fsin(u));
    vec_set_xy(&o->vel, vx, vy);
    o->old.x -= vx;
    o->old.y -= vy;
    return o;
}

