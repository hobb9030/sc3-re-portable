/* The ships of a battle: their crew and energy, their movement, their weapon
 * pass, the ion trail, warping in and out, taking damage and dying.
 *
 *   ../src/mship.c   0x46730  crew/energy, damage, the two ships
 *   ../src/mship2.c  0x46C20  the ion trail, the warp, movement, weapons
 *   ../src/mship3.c  0x47270  entity_play_animation (game_melee_entity.c)
 *   ../src/mship4.c  0x47490  the death sequence, the beginning of an
 *                             explosion, melee_spawn_ship (the starfield is P4's)
 *   ../src/wip/mthrust.c      ship_apply_thrust (0x46950)
 *   ../src/wip/mshipwip.c     ship_spawn_explosion (0x472A0)
 *   ../src/shiphit.c          ship_on_hit (0x471F0)
 *   ../src/wip/mlaunwip.c     melee_launch_next_ship (0x44F50),
 *                             melee_fleet_generate (0x45310)
 *   ../src/sprset.c           melee_battle_background_setup
 *   ../src/netfleet.c         melee_reset_player_fleet
 *
 * `melee_launch_next_ship` asks the ship-select screen which ship fights next,
 * exactly as `../src/wip/mlaunwip.c` does: a human player chooses on the screen
 * (game_melee_fleet.c), a computer player picks a slot at random and the screen
 * takes it, and a remote player's choice arrives over the link (which the port
 * does not have, so `melee_link_active()` is 0 and the net calls never run).
 *
 * Netplay is not ported: `link_active` is 0, and the three net calls below are
 * the answers a game without a link gets.
 */
#include "game_melee_battle.h"

#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_video.h"

#include "sc3/sc3_fixed.h"

#include <stdio.h>
#include <stdlib.h>             /* abs: the hit test's acceleration vector */
#include <string.h>

/* --- the battle's own variables ----------------------------------------- */
#define VA_MELEE_ABORT     0x000C1204u
#define VA_MELEE_ROUND_OVER 0x000C1205u
#define VA_MELEE_STATE     0x000C120Au
#define VA_MELEE_SCALE     0x000C1210u
#define VA_MELEE_SETS_PACKED 0x000C1200u
#define VA_MELEE_DEVICE    0x000C1284u
#define VA_MELEE_PLAYER    0x000C1288u
#define VA_MELEE_NAMES     0x000C162Cu
#define VA_MELEE_SCORE     0x000C1694u
#define VA_LINK_KIND       0x000C2874u
#define VA_LINK_ACTIVE     0x000C2876u
#define VA_NET_PENDING     0x000C2D54u
#define VA_SELECT_AT_ONCE  0x000C1207u     /* dat_0c1207: the computer selects */
#define VA_SHIP_EFFECTS    0x000C2DA8u     /* explosion_sprites[5]            */
#define VA_LINK_DEVICE     0x000F84DAu     /* dat_0f84da                      */
#define VA_NAME_ION_TRAIL  0x000A98ACu
#define VA_NAME_EXPLOSION  0x000A98C4u
#define VA_NAME_WARP       0x000A98B8u

#define ABORT()        (*(signed char *)(melee_image + (VA_MELEE_ABORT - melee_image_base)))
#define ROUND_OVER()   (*(signed char *)(melee_image + (VA_MELEE_ROUND_OVER - melee_image_base)))
#define MELEE_STATE()  (*(unsigned short *)(melee_image + (VA_MELEE_STATE - melee_image_base)))
#define MELEE_SCALE()  (*(unsigned short *)(melee_image + (VA_MELEE_SCALE - melee_image_base)))
#define LINK_ACTIVE()  (*(short *)(melee_image + (VA_LINK_ACTIVE - melee_image_base)))
#define LINK_KIND()    (*(signed char *)(melee_image + (VA_LINK_KIND - melee_image_base)))
#define LINK_DEVICE()  (*(unsigned short *)(melee_image + (VA_LINK_DEVICE - melee_image_base)))
#define MELEE_DEVICE   ((short *)(melee_image + (VA_MELEE_DEVICE - melee_image_base)))
#define MELEE_PLAYER   ((short (*)[0x1C])(melee_image + (VA_MELEE_PLAYER - melee_image_base)))
#define MELEE_NAMES    ((short (*)[25])(melee_image + (VA_MELEE_NAMES - melee_image_base)))
#define MELEE_SCORE    ((unsigned short *)(melee_image + (VA_MELEE_SCORE - melee_image_base)))
#define SELECT_AT_ONCE() (*(signed char *)(melee_image + (VA_SELECT_AT_ONCE - melee_image_base)))
#define NET_PENDING()  (*(signed char *)(melee_image + (VA_NET_PENDING - melee_image_base)))
#define EXPLOSION_SETS ((unsigned char *)(melee_image + (VA_SHIP_EFFECTS - melee_image_base)))
#define NAME_ION_TRAIL ((char *)(melee_image + (VA_NAME_ION_TRAIL - melee_image_base)))
#define NAME_EXPLOSION ((char *)(melee_image + (VA_NAME_EXPLOSION - melee_image_base)))
#define NAME_WARP      ((char *)(melee_image + (VA_NAME_WARP - melee_image_base)))

struct melee_ship *melee_fleet[2];
/* --- the battle's state of the image ------------------------------------ */
signed char *melee_abort_ptr(void)          { return &ABORT(); }
signed char *melee_round_over_ptr(void)     { return &ROUND_OVER(); }
unsigned short *melee_state_ptr(void)       { return &MELEE_STATE(); }
short *melee_device_ptr(void)               { return MELEE_DEVICE; }
short (*melee_player_ptr(void))[0x1C]       { return MELEE_PLAYER; }
short (*melee_names_ptr(void))[25]          { return MELEE_NAMES; }
unsigned short *melee_score_ptr(void)       { return MELEE_SCORE; }
unsigned char *melee_explosion_sets(void)   { return EXPLOSION_SETS; }

int melee_player_count(int side)
{
    return MELEE_PLAYER[side & 1][0];
}

int melee_link_active(void)
{
    return LINK_ACTIVE();
}

int melee_link_kind(void)
{
    return LINK_KIND();
}

void melee_set_link(int active, int kind)
{
    LINK_ACTIVE() = (short)active;
    LINK_KIND() = (signed char)kind;
}

signed char *melee_link_kind_ptr(void)
{
    return &LINK_KIND();
}

/* --- the calls the port does not have yet -------------------------------- */
/* ../src/mbanner.c draws a box and a line of text over the arena; the font is
 * the port's, the banner is P6's set-up screens' company.  A battle generates a
 * computer fleet with it once per round. */
void melee_message_banner(unsigned short color, char *s)
{
    (void)color;
    (void)s;
}

void present_screen_cursor(void)
{
}

char net_exchange_player_device(char send_first, char one_way)
{
    (void)send_first;
    (void)one_way;
    return 0;
}

short net_send_msg(unsigned short v)
{
    (void)v;
    return 0;
}

char net_sync_control_state(char master)
{
    (void)master;
    return 0;
}

short net_exchange_fleet(unsigned short side)
{
    (void)side;
    return 0;
}

/* --- ../src/mship.c ------------------------------------------------------ */
void ship_add_crew_energy(struct melee_ship *s, signed char crew, signed char energy)
{
    if (s && s->ent) {
        s->crew = (signed char)(s->crew + crew);
        s->energy = (signed char)(s->energy + energy);
        melee_draw_player_crew_bar((unsigned short)((s->ent->flags & 2) >> 1));
    }
}

char ship_add_energy(struct melee_ship *s, signed char e)
{
    char ok;

    ok = 1;
    if (e >= 0) {
        if (s->energy + e > s->max_energy)
            e = (signed char)(s->max_energy - s->energy);
    } else if (-e > s->energy) {
        ok = 0;
    }
    if (!ok) {
        s->flags |= 0x20;
    } else {
        s->flags &= (unsigned char)~0x20;
        ship_add_crew_energy(s, 0, e);
        s->regen_wait = s->regen_reload;
    }
    return ok;
}

char ship_add_crew(struct melee_ship *s, signed char c)
{
    char ok;

    ok = 1;
    if (c > 0) {
        if (s->crew + c > s->max_crew)
            c = (signed char)(s->max_crew - s->crew);
    } else if (c < 0) {
        if (s->crew <= -c) {
            c = (signed char)-s->crew;
            ok = 0;
        }
    }
    ship_add_crew_energy(s, c, 0);
    return ok;
}

void entity_take_damage(struct melee_obj *o, signed char dmg)
{
    if (o->flags & 4) {
        if (!ship_add_crew(o->owner, (signed char)-dmg)) {
            o->life = 0;
            o->flags |= 0x40;
        }
        return;
    }
    if (o->mass > 100)
        return;
    if (dmg < o->hp) {
        o->hp = (unsigned char)(o->hp - dmg);
    } else {
        o->hp = 0;
        o->life = 0;
        o->flags |= 0x40;
    }
}

void melee_get_player_ships(struct melee_obj **a, struct melee_obj **b)
{
    struct melee_obj *o;

    *a = NULL;
    *b = NULL;
    for (o = melee_object_first(); o; o = o ? o->next : NULL) {
        if (o->flags & 4) {
            if ((o->flags & 2) >> 1)
                *b = o;
            else
                *a = o;
        }
    }
}

struct melee_obj *melee_get_other_ship(struct melee_obj *s)
{
    struct melee_obj *o;

    for (o = melee_object_first(); o; o = o ? o->next : NULL)
        if ((o->flags & 4) && o != s && o->owner->crew)
            return o;
    return NULL;
}

/* --- ../src/mship2.c ---------------------------------------------------- */
void ship_ion_trail(struct melee_obj *o)
{
    struct melee_obj *t;
    unsigned char a, c;
    short off;

    if (o->flags & 4) {
        t = melee_object_new(NAME_ION_TRAIL);
        a = o->facing;
        off = (short)entity_sprite_bottom_offset(o);
        melee_object_insert_before(t, melee_object_first());
        t->wait2 = 1;
        t->life = t->wait2 & 0xFF;
        t->flags = 0x448;
        entity_set_class(t, 1);
        entity_set_color(t, 0x12);
        t->old = o->old;
        a = (unsigned char)(a + 0x80);
        t->old.x += fixmul(off << 16, fcos(a));
        t->old.y += fixmul(off << 16, fsin(a));
        t->on_death = ship_ion_trail;
        t->owner = o->owner;
        t->pos = t->old;
        t->life = (unsigned short)(t->life - 1);
        t->flags |= 0x800;
        return;
    }
    c = (unsigned char)entity_get_color(o);
    if (c < 0x1E) {
        o->life = o->wait2;
        entity_set_color(o, (unsigned char)(c + 1));
        o->flags &= (unsigned short)~0x30;
        o->flags |= 0x20;
    }
}

void ship_warp_update(struct melee_obj *o)
{
    struct melee_obj *t, *w;
    unsigned char a;

    if (o->flags & 4) {
        if (o->flags & 8) {
            o->life = 15;
            o->update = ship_warp_update;
            o->commit = NULL;
            entity_set_class(o, 0);
            o->flags |= 0x460;
        } else if (o->life < 15) {
            if (o->life == 1 && o->owner->crew) {
                entity_set_class(o, 4);
                vec_zero(&o->vel);
                o->update = ship_update_movement;
                o->flags &= (unsigned short)~0x460;
                o->commit = ship_update_weapons;
                o->flags |= 0x20;
            }
            return;
        }
    }
    if (!(o->owner->ent->flags & 0x40)) {
        o->update = NULL;
        return;
    }
    w = t = melee_object_new(NAME_WARP);
    melee_object_append(t);
    a = o->facing;
    t->wait2 = 1;
    t->life = t->wait2 & 0xFF;
    t->flags = 0x448;
    entity_set_class(t, 3);
    entity_set_color(t, 0x12);
    entity_set_sprite_set(t, o->owner->sprites[0]);
    t->old = o->old;
    t->facing = o->facing;
    if (!(o->flags & 4)) {
        t->old.x += fixmul(0x15E0000, fcos(a));
        t->old.y += fixmul(0x15E0000, fsin(a));
        o->update = NULL;
    } else if (o->owner->crew) {
        t->old.x -= fixmul(fixmul(0x15E0000, fcos(a)), (int)(o->life - 1) << 16);
        t->old.y -= fixmul(fixmul(0x15E0000, fsin(a)), (int)(o->life - 1) << 16);
        t->old.x = coord_wrap_x(t->old.x);
        t->old.y = coord_wrap_y(t->old.y);
    }
    w->update = ship_warp_update;
    w->on_death = ship_ion_trail;
    w->owner = o->owner;
}

void ship_update_movement(struct melee_obj *o)
{
    struct melee_ship *s;
    void *w;
    unsigned short r;

    s = o->owner;
    s->flags &= (unsigned char)~0x1F;
    if (o->flags & 8) {
        if (s->pre)
            s->pre(o);
        w = o->f43;
        if (w != NULL)
            goto other;
        play_sfx(0xF20, 1, w);
        ship_warp_update(o);
        return;
    other:
        o->f43 = NULL;
        if (melee_get_other_ship(o))
            melee_play_battle_music();
        return;
    }
    SHIP_STATE(s) |= s->keys & 0x1F;
    if (s->regen_wait > 0) {
        s->regen_wait--;
    } else if (s->energy < s->max_energy || s->regen < 0) {
        ship_add_energy(s, s->regen);
    }
    if (s->pre)
        s->pre(o);
    if (o->wait > 0) {
        o->wait--;
    } else if (s->keys & 3) {
        if (s->keys & 1)
            o->facing = (unsigned char)(o->facing - s->turn_rate);
        else
            o->facing = (unsigned char)(o->facing + s->turn_rate);
        o->flags |= 0x20;
        o->wait = s->turn_reload;
    }
    if (o->wait2 > 0) {
        o->wait2--;
        return;
    }
    if (s->keys & 4) {
        r = ship_apply_thrust(o);
        SHIP_STATE(s) &= ~0x1C0;
        SHIP_STATE(s) |= r;
        o->wait2 = s->thrust_reload;
        if (entity_get_class(o) != (char)3 || entity_get_color(o))
            ship_ion_trail(o);
    }
}

void ship_update_weapons(struct melee_obj *o)
{
    struct melee_ship *s;
    struct melee_obj *out[6];
    int n, i;

    s = o->owner;
    if (s->crew == 0)
        return;
    if (s->weapon_wait > 0) {
        s->weapon_wait--;
    } else if ((s->keys & 8) && ship_add_energy(s, (signed char)-s->weapon_cost)) {
        /* The original calls the class's weapon unconditionally; the port keeps
         * a class without one (P5 wires all 27) from crashing. */
        n = s->weapon ? s->weapon(o, out) : 0;
        if (n) {
            for (i = 0; i < n; i++) {
                if (out[i]) {
                    out[i]->owner = s;
                    melee_object_append(out[i]);
                }
            }
            play_sfx(s->sfx[0], 1, NULL);
        }
        s->weapon_wait = s->weapon_reload;
    }
    if (s->special_wait > 0)
        s->special_wait--;
    if (s->special)
        s->special(o);
}

/* --- ../src/wip/mthrust.c: ship_apply_thrust (0x46950) ------------------ */
unsigned short ship_apply_thrust(struct melee_obj *o)
{
    short max;
    int ny;
    struct melee_ship *s;
    unsigned o2;
    unsigned char face;
    int y;
    int x;
    int nx;
    struct melee_vec *v;
    unsigned m2;
    short acc;
    unsigned n2;
    unsigned char a;
    int p;
    struct melee_vec t;
    int q;
    unsigned short r;

    v = &o->vel;
    s = o->owner;
    face = o->facing;
    acc = (short)(s->f1e * 2);
    max = (short)(s->f1d * 2);
    if (acc == max) {
        vec_set_polar(v, max << 16, face);
        return 0x80;
    }
    a = v->angle;
    if (a == face && (int)(r = (unsigned short)(SHIP_STATE(s) & 0xC0)) && !(SHIP_STATE(s) & 0x100))
        return r;
    vec_get(v, &x, &y);
    nx = x + fixmul(acc << 16, fcos(face));
    ny = y + fixmul(acc << 16, fsin(face));
    p = abs(nx) >> 16;
    q = abs(ny) >> 16;
    n2 = (unsigned)(p * p + q * q);
    m2 = (unsigned)(max * max);
    if (n2 <= m2) {
        vec_set_xy(v, nx, ny);
    } else {
        p = abs(x) >> 16;
        q = abs(y) >> 16;
        o2 = (unsigned)(p * p + q * q);
        if (((SHIP_STATE(s) & 0x100) && n2 <= 0x1FA4) || n2 < o2) {
            vec_set_xy(v, nx, ny);
            return 0xC0;
        }
        if (a == face) {
            if (o2 <= m2)
                vec_set_polar(v, max << 16, face);
            return 0x80;
        }
        t = *v;
        vec_add(&t, fixmul(acc / 2 << 16, fcos(face)) - fixmul(acc << 16, fcos(a)),
                fixmul(acc / 2 << 16, fsin(face)) - fixmul(acc << 16, fsin(a)));
        vec_get(&t, &x, &y);
        if (o2 > m2) {
            if (o2 < o2)            /* sic: the original never computes the new length */
                *v = t;
            return 0xC0;
        }
        *v = t;
    }
    return 0;
}

/* --- ../src/shiphit.c: ship_on_hit (0x471F0) ---------------------------- */
void ship_on_hit(struct melee_obj *o, struct melee_obj *by, melee_hitpt at)
{
    unsigned char dmg;
    unsigned short f;

    (void)at;
    f = by->flags;
    if (!(f & 0x400)) {
        o->flags |= 0x80;
        if (by->mass > 100) {
            dmg = (unsigned char)(o->hp >> 2);
            if (!dmg)
                dmg = 1;
            entity_take_damage(o, (signed char)dmg);
            play_sfx(dmg / 2 + 0xE76 < 0xE79 ? dmg / 2 + 0xE76 : 0xE79, 1, NULL);
        }
    }
}

/* --- ../src/wip/mshipwip.c: ship_spawn_explosion (0x472A0) -------------- */
void ship_spawn_explosion(struct melee_obj *o)
{
    unsigned char a;
    signed char n;
    signed char d;
    struct melee_obj *e, *w;

    switch ((unsigned char)(0x24 - o->life)) {
    case 0:
    case 1:
    case 2:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
        n = 1;
        break;
    case 25:
        o->update = NULL;
        n = 1;
        break;
    case 3:
    case 4:
    case 5:
    case 18:
    case 19:
        n = 2;
        break;
    case 15:
        entity_set_class(o, 0);
        o->flags |= 0x20;
        /* fall through */
    default:
        n = 3;
    }
    do {
        w = e = melee_object_new(NAME_EXPLOSION);
        melee_object_append(e);
        e->flags = 0x448;
        e->life = 9;
        entity_set_class(e, 4);
        entity_set_sprite_set(e, EXPLOSION_SETS[(unsigned)melee_rand(1) % 5]);
        a = (unsigned char)melee_rand(1);
        d = (signed char)(melee_rand(1) % 8 * 10);
        if ((unsigned char)melee_rand(1) < 0x55)
            d = (signed char)(d + 0x20);
        w->old.x = o->old.x + fixmul(d << 16, fcos(a));
        w->old.y = o->old.y + fixmul(d << 16, fsin(a));
        w->update = entity_play_animation;
        a = (unsigned char)melee_rand(1);
        d = (signed char)(melee_rand(1) % 5 * 10);
        vec_set_xy(&w->vel, fixmul(d << 16, fcos(a)), fixmul(d << 16, fsin(a)));
    } while (--n);
}

/* --- ../src/mship4.c ---------------------------------------------------- */
void ship_death_sequence(struct melee_obj *o)
{
    short t;
    struct melee_ship *s;
    struct melee_obj *p;

    s = o->owner;
    if (!s)
        return;
    if (o->flags & 4) {
        if ((s->special_wait = s->crew) != 0)
            s->crew = 0;
        music_stop(-2);
        o->wait = (unsigned char)(o->flags & 3);
        t = 1;
        for (p = melee_object_first(); p; p = p ? p->next : NULL) {
            if (s == p->owner) {
                p->owner = NULL;
                if (!(p->flags & 0x4000) || p->update != sub_049f30) {
                    entity_set_class(p, 0);
                    p->set = NULL;
                    p->life = 0;
                    p->flags = 0x450;
                    p->update = NULL;
                    p->commit = NULL;
                    p->on_death = NULL;
                    p->hit = NULL;
                }
            }
            if (p->owner && (SHIP_STATE(p->owner) & 0x200)) {
                t = (short)((int)sfx_duration_ms(p->owner->death_sfx) * 25 / 1000);
                play_sfx(p->owner->death_sfx, 1, NULL);
                p->owner->flags2 &= (unsigned char)~2;
            }
        }
        o->on_death = ship_death_sequence;
        o->owner = s;
        o->life = (unsigned short)(t + 12);
    }
    if (o->life) {
        o->flags &= (unsigned short)~0x10;
        return;
    }
    ROUND_OVER() = 1;
    o->owner = NULL;
    entity_set_class(o, 0);
    o->set = NULL;
    sprite_sets_gc();
    if (melee_launch_next_ship(o->wait, 1)) {
        if (LINK_ACTIVE())
            net_exchange_player_device((char)(LINK_KIND() == (char)3 ? LINK_DEVICE() == 0 : LINK_DEVICE()), 0);
        if (melee_get_other_ship(o)) {
            sfx_stop(-2);
            melee_play_battle_music();
        }
    } else {
        ABORT() = 1;
    }
}

void ship_start_explosion(struct melee_obj *o)
{
    struct melee_obj *other;

    music_stop(-2);
    other = melee_get_other_ship(o);
    if (other && other->owner)
        other->owner->flags2 |= 2;
    o->owner->flags2 &= (unsigned char)~2;
    ship_add_energy(o->owner, (signed char)-o->owner->energy);
    o->life = 0x24;
    o->update = ship_spawn_explosion;
    o->commit = NULL;
    o->on_death = ship_death_sequence;
    o->f43 = NULL;
    o->flags &= (unsigned short)~0x450;
    o->flags |= 0x440;
    vec_zero(&o->vel);
    play_sfx(0xE7A, 1, NULL);
}

void melee_spawn_ship(struct melee_ship *s, unsigned short player)
{
    struct melee_obj *o;

    s->keys = 0;
    s->regen_wait = 0;
    s->weapon_wait = 0;
    s->special_wait = 0;
    o = melee_object_new(s->name);
    melee_object_insert_before(o, melee_object_first());
    sprite_sets_preload_list(s->sprites, 5);
    sfx_prepare_list(s->sfx, 4);
    entity_set_sprite_set(o, s->sprites[0]);
    s->ent = o;
    o->mass = s->mass;
    o->flags = (unsigned short)((s->side & 3) | 0x10C);
    o->wait = 0;
    o->f24 = s->turn_rate;
    o->wait2 = 0;
    o->life = 1;
    o->facing = (unsigned char)(melee_rand(1) % 16 << 4);
    do {
        o->old.x = (int)(melee_rand(1) % 10000) << 16;
        o->old.y = (int)(melee_rand(1) % 10000) << 16;
        o->pos = o->old;
    } while (sub_050550(o) || sub_050700(o));
    o->update = ship_update_movement;
    o->commit = ship_update_weapons;
    o->on_death = ship_start_explosion;
    o->hit = ship_on_hit;
    vec_zero(&o->vel);
    o->f43 = NULL;
    o->owner = s;
    if (interface_is_running() && melee_rosters[player][MELEE_DEVICE[player]] != NULL) {
        unsigned char *r = melee_rosters[player][MELEE_DEVICE[player]];

        o->owner->f1c = r[3];
        o->owner->crew = (signed char)r[1];
        if (o->owner->crew > o->owner->max_crew)
            o->owner->max_crew = o->owner->crew;
    } else {
        o->owner->f1c = s->f1c;
    }
    if (o->owner->f1c && s->init)
        s->init(o);
    if (MELEE_DEVICE[0] >= 0 && MELEE_DEVICE[1] >= 0) {
        melee_redraw_scene();
    } else if (MELEE_STATE() == 2) {
        clear_screen(0);
        melee_redraw_scene();
    }
}

/* --- ../src/netfleet.c: melee_reset_player_fleet ------------------------ */
void melee_reset_player_fleet(unsigned short p)
{
    int i;

    for (i = 0; i < 25; i++)
        MELEE_NAMES[p][i] = -1;
    for (i = 0; i < 27; i++)
        MELEE_PLAYER[p][i + 1] = 0;
    MELEE_PLAYER[p][0] = 0;
    MELEE_SCORE[p] = 0;
}

/* --- ../src/wip/mlaunwip.c: melee_launch_next_ship (0x44F50) ------------
 * The roster's bookkeeping, the score, the device, and the ship's record are
 * the original's; what a human player's choice is comes from the ship-select
 * screen (game_melee_fleet.c), and the computer's own choice is the draft's
 * random available slot, which the screen then takes. */
struct melee_ship *melee_launch_next_ship(int side, short lost)
{
    int player;
    short sel;
    short flag;
    short *mp;
    struct melee_obj *a;
    struct melee_obj *b;
    struct melee_ship *ship;
    unsigned char kind;
    short n;

    sel = -1;
    key_flush();
    player = (side & 2) >> 1;
    mp = MELEE_PLAYER[player];
    ship = &melee_ships[player];
    if (lost) {
        MELEE_PLAYER[player][ship->cls]--;
        MELEE_SCORE[player] = (unsigned short)(MELEE_SCORE[player] - melee_classes[ship->cls - 1].cost);
        MELEE_NAMES[player][MELEE_DEVICE[player]] = MELEE_NAMES[player][--MELEE_PLAYER[player][0]];
        if (interface_is_running()) {
            melee_rosters[player][MELEE_DEVICE[player]] = melee_rosters[player][MELEE_PLAYER[player][0]];
            melee_rosters[player][MELEE_PLAYER[player][0]] = NULL;
            if (ship->cls == 4)
                *mp = 0;
        }
        MELEE_NAMES[player][MELEE_PLAYER[player][0]] = -1;
    }
    MELEE_DEVICE[player] = -1;
    if (*mp < 1)
        return NULL;
    melee_get_player_ships(&a, &b);
    if (a != NULL || b != NULL)
        melee_battle_background_setup();
    present_screen_cursor();
    NET_PENDING() = 1;
    flag = 0;
    kind = melee_player_inputs[player].kind;
    if (kind == (unsigned char)4) {
        /* a remote player: the choice arrives over the link */
        sel = 25;
        melee_ship_select_screen(&sel, &flag, (unsigned short)player);
    } else {
        if (kind < (unsigned char)5 && !SELECT_AT_ONCE()) {
            /* a human player chooses on the screen; a player who leaves it
             * gives the round up */
            if (!melee_ship_select_screen(&sel, &flag, (unsigned short)player) || sel < 0) {
                NET_PENDING() = 0;
                return NULL;
            }
        } else {
            /* the computer picks an available slot ... */
            do {
                do
                    sel = (short)(sub_06171c() % 25);
                while (MELEE_NAMES[player][sel] < 0);
            } while (interface_is_running() && *mp > 1
                     && melee_ship_defs[MELEE_NAMES[player][sel]]->cls == 4);
            /* ... and the screen takes it at once (its pictures of a computer
             * choosing are only drawn when *slot is 30) */
            melee_ship_select_screen(&sel, &flag, (unsigned short)player);
            flag = 1;
        }
        if (LINK_ACTIVE() && net_send_msg((unsigned short)sel) <= 0) {
            NET_PENDING() = 0;
            return NULL;
        }
    }
    NET_PENDING() = 0;
    if (sel < 0 || sel >= 29 || MELEE_NAMES[player][sel] < 0)
        return NULL;
    play_sfx(0xF1E, 1, NULL);
    n = MELEE_NAMES[player][sel];
    MELEE_DEVICE[player] = sel;
    *ship = *melee_ship_defs[n];
    melee_queue_ship_clear(side);
    if (LINK_ACTIVE()) {
        /* ../src reseeds the generator from the clock and syncs the two ends;
         * a game without a link never gets here. */
        sub_061740((int)get_ticks());
        net_sync_control_state((char)(LINK_KIND() == (char)3));
    }
    ship->input = melee_player_inputs[player].button_state;
    /* `../src/wip/mlaunwip.c` writes this line as `ship->flags |= side` - its
     * struct view calls +0x29 "flags" -, but the image's own instruction
     * 0x452E9 is `or edi, [ebp + 0x29]`: the launch ORs the side into the ship
     * record's +0x29, the port's `side` (`melee_spawn_ship` then takes the low
     * two bits of it for the object's own side).  Writing +0x17 - the record's
     * `flags` byte - left both ships flagged side 0: they were friendlies to
     * each other, a round could not end on damage, and the ship-select screen
     * found no "Opponent". */
    ship->side |= (unsigned short)side;
    melee_spawn_ship(ship, (unsigned short)player);
    /* PORT-ONLY: the take-off sound's time (round 4, bug 6: "no sound when a
     * ship is chosen before the battle").  The launch plays 0xF1E (0.96 s) and
     * stops every effect again at its end (../src/wip/mlaunwip.c:136-148; the
     * image's sfx_stop, 0x66700, stops every playing effect for -1 and -2).
     * What the player heard of it was the time `melee_spawn_ship` took between
     * the two - the load of the ship's five battle sprite sets and four sounds
     * from the CD (../src/mship4.c:140-141, ../src/sprset2.c:19-66), long enough
     * on the machines of 1996 for the sound.  The port's load takes a few
     * milliseconds, so the sound was stopped before the mixer had rendered one
     * buffer of it (46 ms) and every launch was silent.  The port gives the
     * launch the length of its sound instead of the length of a CD load: it
     * waits until the take-off has played (the original stood still in its load
     * the same way, nothing drawn or read), and only then stops the effects. */
    sfx_wait(0xF1E);
    sfx_stop(-1);
    return ship;
}

/* --- ../src/wip/mlaunwip.c: melee_fleet_generate (0x45310) -------------- */
short melee_fleet_generate(unsigned short side)
{
    unsigned short i, n;
    short cls;

    if (melee_player_inputs[side].kind == (unsigned char)4) {
        /* a remote player's fleet arrives over the link: no link, no fleet */
        return 0;
    }
    if (melee_player_inputs[side].kind >= (unsigned char)5 && MELEE_PLAYER[side][0] < 1) {
        melee_reset_player_fleet(side);
        n = 0;
        for (i = 0; i < 25; i++) {
            do
                cls = (short)(sub_06171c() % 25);
            while (melee_classes[cls].avail == 0);
            if (MELEE_SCORE[1 - side] && melee_classes[cls].cost + MELEE_SCORE[side] > MELEE_SCORE[1 - side])
                break;
            MELEE_SCORE[side] = (unsigned short)(MELEE_SCORE[side] + melee_classes[cls].cost);
            MELEE_PLAYER[side][cls + 1]++;
            MELEE_NAMES[side][i] = cls;
            n++;
            if ((MELEE_SCORE[1 - side] && MELEE_SCORE[1 - side] <= MELEE_SCORE[side]) || n == 25)
                break;
        }
        MELEE_PLAYER[side][0] = (short)n;
        for (; n < 25; n++) {
            sub_06171c();
            MELEE_NAMES[side][n] = -1;
        }
    }
    return 1;
}

/* --- ../src/sprset.c: melee_battle_background_setup --------------------- */
void melee_battle_background_setup(void)
{
    int r;

    sprite_set_free_frames(&melee_sets[2]);
    r = (int)(melee_rand(1) % 99);
    melee_sets[2].pic1 = (unsigned)(r + 0x1000B);
    melee_sets[2].pic2 = (unsigned)(r + 0x650000);
    sprite_set_load_frames(&melee_sets[2]);
    /* ../src/sprset.c:14-15: the planet is rescaled to the battle's own scale.
     * The body (`melee_rescale_sprite_set`) has been ported all along - it was
     * just never called from here. */
    if (MELEE_SCALE() != 100)
        melee_rescale_sprite_set(2, (int)MELEE_SCALE());
}
