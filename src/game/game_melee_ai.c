/* The computer-controlled ships: what one sees in a frame and what it does.
 *
 *   ../src/mshipai.c   0x480A0  sub_0480a0 (would these two meet?), sub_048230
 *                               (turn towards an angle), sub_048290 (thrust),
 *                               sub_048320 (fly at a target)
 *   ../src/wip/mshaiwip.c       sub_048610 (0x48610: dodge, then attack)
 *   ../src/mshipai2.c  0x48AA0  sub_048aa0 (one target, by its mode)
 *   ../src/mshipai4.c  0x48AD0  ship_ai_weapon_would_hit (0x48AD0)
 *   ../src/mshipai3.c  0x48C00  sub_048c00 (the AI routine of a class),
 *                               sub_048d40 (its "how good is this ship" figure)
 *                               and ship_ai_scan_targets (0x48C00: the five
 *                               slots of `struct ai` a ship fills per frame)
 *
 * A ship's AI routine is the class's fifth behaviour (the +0x43 pointer of the
 * image's template); `ship_ai_scan_targets` builds the five targets and hands
 * them over.  The slot numbering is the original's: 0 the nearest ship, 1 the
 * nearest crew pod or own-side object, 2 a threat, 3 a heavy object on a
 * collision course, 4 the nearest object without an owner.
 */
#include "game_melee_battle.h"
#include "game_input.h"
#include "game_trace.h"     /* the oracle's trace of what the AI is handed */

#include <stdlib.h>

/* --- ../src/mshipai.c --------------------------------------------------- */
short sub_0480a0(struct melee_obj *o, struct melee_obj *t, unsigned char n, short r)
{
    struct melee_obj b;
    int by;
    int i;
    int ay;
    melee_hitpt at;
    int ax;
    int bx;
    struct melee_obj a;

    if ((o->flags & 0x400) && o->life < n)
        n = (unsigned char)o->life;
    if ((t->flags & 0x400) && t->life < n)
        n = (unsigned char)t->life;
    vec_get(&o->vel, &ax, &ay);
    vec_get(&t->vel, &bx, &by);
    a = *o;
    b = *t;
    if (r) {
        a.f48 = r;
        b.f48 = r;
    } else {
        a.f48 = -1;
        b.f48 = -1;
    }
    for (i = 1; i <= n; i++) {
        if (melee_check_collision(&a, &b, 1, &at))
            return (short)i;
        a.old.x = coord_wrap_x(a.old.x + ax);
        a.old.y = coord_wrap_y(a.old.y + ay);
        b.old.x = coord_wrap_x(b.old.x + bx);
        b.old.y = coord_wrap_y(b.old.y + by);
    }
    return 0;
}

char sub_048230(struct melee_obj *o, unsigned char ang)
{
    struct melee_ship *s;

    s = o->owner;
    ang = (unsigned char)(ang - o->facing);
    if ((unsigned char)(ang + 8) > 0x10) {
        if (ang == (unsigned char)0x80)
            ang = (unsigned char)(ang + (melee_rand(0) & 1 ? 0x10 : -0x10));
        if (ang < (unsigned char)0x80) {
            s->keys |= 2;
            o->facing++;
        } else {
            s->keys |= 1;
            o->facing--;
        }
        return 1;
    }
    return 0;
}

char sub_048290(struct melee_obj *o, unsigned char ang)
{
    struct melee_ship *s;
    char go;

    s = o->owner;
    if (s->keys & 4)
        go = 1;
    else
        go = (char)(((unsigned char)(ang - o->vel.angle) || !(SHIP_STATE(s) & 0xC0) || (SHIP_STATE(s) & 0x100))
                    && (((ang = (unsigned char)(ang - o->facing + 0x40)) >= 0x38 && ang <= 0x48)
                        || ((SHIP_STATE(s) & 0x40) && ang <= (unsigned char)0x80)));
    if (go) {
        ship_apply_thrust(o);
        s->keys |= 4;
    }
    return go;
}

void sub_048320(struct melee_obj *o, struct melee_aitgt *t)
{
    unsigned short side;
    struct melee_obj *e;
    int ox;
    int oy;
    unsigned short bit;
    unsigned char away;
    int dx;
    int ex;
    unsigned char ang;
    struct melee_ship *es;
    struct melee_vec ov;
    short mode;
    unsigned char d;
    struct melee_ship *s;
    int dy;
    struct melee_vec ev;
    int ey;

    ov = o->vel;
    vec_get_scaled(&ov, &ox, &oy, (short)t->dist);
    o->pos.x = o->old.x + ox;
    o->pos.y = o->old.y + oy;
    e = t->obj;
    ev = e->vel;
    vec_get_scaled(&ev, &ex, &ey, (short)t->dist);
    dx = e->old.x + ex - o->pos.x;
    dy = e->old.y + ey - o->pos.y;
    dx = coord_delta_wrap_x(dx);
    dy = coord_delta_wrap_y(dy);
    ang = (unsigned char)vec_angle_from_xy(dy, dx);
    mode = 0;
    if (o->wait == 0)
        mode = 3;
    if (o->wait2 == 0) {
        if ((e->flags & 4) || (e->flags & 3) == (o->flags & 3) || e->update == sub_049f30)
            mode |= 4;
    }
    away = (unsigned char)(ang + 0x80);
    if ((e->flags & 4) && e->mass <= 10) {
        s = o->owner;
        es = e->owner;
        if (s->f47 < 150 || s->f49 <= 200) {
            if (t->dist < 24)
                goto done;
            if (s->f1d * 2 / 3 >= es->f1d && !(SHIP_STATE(es) & 0x40))
                goto done;
        }
        side = es->side;
        if (s->f47 >= 45) {
            d = t->f4;
            for (bit = 0x80; bit <= 0x400; bit <<= 1, d = (unsigned char)(d + 0x40)) {
                if ((side & bit) && (unsigned char)(away - d + 0x20) <= (unsigned char)0x40
                        && (ex || ey) && (unsigned char)(ev.angle + 0x80 - d + 0x30) <= 0x60) {
                    ang = away;
                    break;
                }
            }
        }
        if (ang != away && (ex || ey) && t->dist >= 24
                && (unsigned char)(ang - ev.angle + 0x20) <= (unsigned char)0x40) {
            if ((unsigned char)(ev.angle - ov.angle + 0x20) <= (unsigned char)0x40
                    && (((SHIP_STATE(s) & 0x80) && !(SHIP_STATE(s) & 0x40)) || (side & 0x1000)))
                ang = away;
            else if ((unsigned char)(away - o->facing + 0x20) <= (unsigned char)0x40)
                ang = away;
        }
    }
done:
    if (mode & 3)
        sub_048230(o, ang);
    if (mode & 4)
        sub_048290(o, ang);
}

/* --- ../src/wip/mshaiwip.c: sub_048610 (0x48610) ------------------------ */
void sub_048610(struct melee_obj *o, struct melee_aitgt *t)
{
    unsigned short bit;
    unsigned short f49;
    unsigned char q;
    short mode;
    unsigned char ang;
    unsigned char rel;
    unsigned char m;
    char hit;
    unsigned short side;
    struct melee_vec ov;
    int ox;
    struct melee_ship *s;
    struct melee_obj *e;
    int oy;
    struct melee_ship *es;
    int dx;
    unsigned char want;
    unsigned char d;
    unsigned char c;
    int ex;
    int dy;
    int ey;
    struct melee_vec ev;

    ov = o->vel;
    vec_get_scaled(&ov, &ox, &oy, (short)t->dist);
    o->pos.x = o->old.x + ox;
    o->pos.y = o->old.y + oy;
    e = t->obj;
    ev = e->vel;
    vec_get_scaled(&ev, &ex, &ey, (short)t->dist);
    dy = e->old.y + ey - o->pos.y;
    dx = coord_delta_wrap_x(e->old.x + ex - o->pos.x);
    dy = coord_delta_wrap_y(dy);
    ang = (unsigned char)vec_angle_from_xy(dy, dx);
    want = (unsigned char)(ang + 0x80);
    rel = (unsigned char)vec_angle_from_xy(oy - ey, ox - ex);
    mode = 0;
    if (o->wait == 0)
        mode = 3;
    if (o->wait2 == 0)
        mode |= 4;
    m = t->mode;
    s = o->owner;
    if (m == (unsigned char)1) {
        want = (unsigned char)(want - t->f4);
        if (want != 0) {
            if (want <= (unsigned char)0x80)
                c = 2;
            else
                c = m;
        } else {
            c = (unsigned char)(o->facing - t->f4);
            c = (unsigned char)(((c & 0x7F) == 0 ? (int)(short)(melee_rand(0) & m) != 0 : c < (unsigned char)0x80) + 1);
        }
        if (c == 1)
            ang = (unsigned char)(t->f4 - 0x30);
        else
            ang = (unsigned char)(t->f4 + 0x30);
        goto turn;
    }
    if (e->mass > 100) {
        c = (unsigned char)(ang - o->facing + 0x40);
        if (s->f1e != s->f1d)
            mode &= ~4;
        if (c > (unsigned char)0x80) {
            want = ang;
            goto set;
        }
        if (c == (unsigned char)0x40 && rel != ang) {
            want = rel;
            goto set;
        }
        if (c != 0 && c != (unsigned char)0x80) {
            if (mode & 4)
                goto set;
            if (c >= (unsigned char)0x20 && c <= 0x60)
                goto set;
        }
        want = o->facing;
        if ((unsigned char)(o->facing - rel + 0x40) > (unsigned char)0x80)
            want = rel;
        if (o->wait2 == 0)
            mode |= 4;
        goto set;
    }
    f49 = s->f49;
    q = (unsigned char)(want - t->f4 + 0x20);
    if (e->flags & 4) {
        es = e->owner;
        d = t->f4;
        side = es->side;
        for (bit = 0x80; bit <= 0x400; bit <<= 1, d = (unsigned char)(d + 0x40)) {
            q = (unsigned char)(want - d + 0x20);
            if ((side & bit) && q <= (unsigned char)0x40 && (abs(ex) >= 1 || abs(ey) >= 1)
                    && (unsigned char)(ev.angle + 0x80 - d + 0x20) <= (unsigned char)0x40) {
                if (f49 >= 4000 || t->dist > 0x20)
                    break;
                goto set;
            }
        }
        if (t->dist <= 8 && s->f1d <= es->f1d)
            goto turn;
    }
    if (!(SHIP_STATE(s) & 0xC0) && sub_0480a0(o, e, 0x28, 0x190)) {
        if ((unsigned char)(ang - o->facing + 0x20) <= (unsigned char)0x40 || q > (unsigned char)0x40)
            goto set;
        ang = o->facing;
        goto turn;
    }
    hit = (char)sub_0480a0(o, e, 10, (short)(f49 * 3 / 4));
    if (!hit)
        goto turn;
    if (s->f1e != s->f1d && (SHIP_STATE(s) & 0xC0)) {
        if ((unsigned char)(want - vec_angle_from_xy(oy, ox) + 0x22) > 0x44
                && !sub_0480a0(o, e, 0x1E, 0x190)) {
            mode &= ~4;
            goto turn;
        }
    }
    if (hit != 1 && s->f1e == s->f1d)
        goto turn;
    if (mode & 3) {
        sub_048230(o, want);
        mode &= ~3;
    }
    if ((unsigned char)(ang - vec_angle_from_xy(oy, ox) + 0x22) > 0x44)
        goto set;
    ang = o->facing;
    goto turn;
set:
    ang = want;
turn:
    if (mode & 3)
        sub_048230(o, ang);
    if (mode & 4)
        sub_048290(o, ang);
}

/* --- ../src/mshipai2.c: sub_048aa0 (0x48AA0) --------------------------- */
void sub_048aa0(struct melee_obj *o, struct melee_aitgt *t)
{
    if (!t->dist)
        t->dist = 1;
    switch (t->mode) {
    case 0:
        sub_048320(o, t);
        break;
    case 1:
    case 2:
        sub_048610(o, t);
        break;
    }
}

/* --- ../src/mshipai4.c: ship_ai_weapon_would_hit (0x48AD0) ------------- */
char ship_ai_weapon_would_hit(struct melee_obj *o, struct melee_obj *t, short range)
{
    struct melee_ship *s;
    struct melee_obj copy;
    struct melee_obj *out[6];
    struct melee_obj *e;
    signed char n;
    char hit;
    int x;
    int y;
    int i;

    s = o->owner;
    copy = *o;
    vec_get(&copy.vel, &x, &y);
    copy.pos.x = copy.old.x + x;
    copy.pos.y = copy.old.y + y;
    copy.old = copy.pos;
    n = s->weapon ? (signed char)s->weapon(&copy, out) : 0;
    hit = 0;
    if (game_trace_enabled()) {
        game_trace_line("W in rng=%u n=%d tflags=%04x tlife=%d tpos=%d,%d range=%d",
                        rand_value(), (int)n, (unsigned)t->flags, (int)t->life,
                        t->pos.x, t->pos.y, (int)range);
        for (i = 0; i < (int)n && i < 6; i++) {
            if (out[i] != NULL)
                game_trace_line("W o%d name=%s flags=%04x life=%d pos=%d,%d old=%d,%d"
                                " mass=%d vang=%d f48=%d",
                                i, out[i]->name, (unsigned)out[i]->flags,
                                (int)out[i]->life, out[i]->pos.x, out[i]->pos.y,
                                out[i]->old.x, out[i]->old.y, (int)out[i]->mass,
                                (int)out[i]->vel.angle, (int)out[i]->f48);
        }
    }
    for (i = 0; i < n; i++) {
        e = out[i];
        if (e) {
            if (e->flags & 8)
                e->pos = e->old;
            /* the original parks the two "which frame is this" variables of the
             * collision code for the trial shot */
            MU(0x0C21F0) = 4;
            MU(0x0C21F4) = 0x0F;
            {
                short d = sub_0480a0(e, t, (unsigned char)e->life, range);

                if (game_trace_enabled())
                    game_trace_line("W hit%d epos=%d,%d eold=%d,%d dist=%d",
                                    i, e->pos.x, e->pos.y, e->old.x, e->old.y, (int)d);
                if (d) {
                    hit = 1;
                    break;
                }
            }
        }
    }
    MU(0x0C21F0) = 0xFF;
    MU(0x0C21F4) = 0xFF;
    for (i = 0; i < n; i++)
        melee_object_free(out[i]);
    return hit;
}

/* --- ../src/mshipai3.c ------------------------------------------------- */
void sub_048c00(struct melee_obj *o, struct melee_aitgt *a, int n)
{
    struct melee_ship *s;
    char busy, done;
    short range;

    s = o->owner;
    if (!o->wait || !o->wait2)
        busy = 0;
    else
        busy = 1;
    done = 1;
    if (s->weapon_wait == 0) {
        s->keys &= ~8;
        if (!(s->side & 4))
            done = 0;
    }
    switch (melee_player_inputs[(o->flags & 2) >> 1].kind) {
    case 7:
        range = 0;
        break;
    case 6:
        range = 0x50;
        break;
    default:
        range = 0xA0;
        break;
    }
    if (key_last_code() == 0x143) {
        n = 1;
        a[0].mode = 0;
    }
    for (n--; n >= 0; n--) {
        if (!a[n].obj)
            continue;
        if (!busy && (n != 2 || !a[n].mode || (a[n].obj->flags & 0x4000) || s->f47 >= 0x2D)) {
            sub_048aa0(o, &a[n]);
            busy = 1;
        }
        if (!done && (n == 0 || (n == 2 && a[n].mode != (unsigned char)1))) {
            done = ship_ai_weapon_would_hit(o, a[n].obj, range);
            if (done)
                s->keys |= 8;
        }
    }
}

void sub_048d40(struct melee_ship *s)
{
    short n, d;

    n = (short)(s->f1d * s->f1e);
    d = (short)((signed char)s->turn_reload + (signed char)s->thrust_reload);
    if (d > 0)
        n = (short)(n / d);
    else
        n = (short)(n / 2);
    s->f47 = (unsigned short)n;
}

void ship_ai_scan_targets(struct melee_ship *s)
{
    char full;
    char busy;
    struct melee_obj *p;
    int enemy;
    struct melee_aitgt cur = { NULL, 0, 0, 0 };
    int ax;
    int dx;
    int dy;
    unsigned short steps;
    struct melee_aitgt ai[10];
    struct melee_obj *next;
    int ay;
    short n;
    struct melee_obj e;
    struct melee_ship *t;
    short size;
    struct srect r;

    if (s->f47 == 0)
        sub_048d40(s);
    e = *s->ent;
    if (!s->crew || !entity_get_class(&e))
        return;
    if (melee_player_inputs[(e.flags & 2) >> 1].kind == (unsigned char)5)
        s->special_wait++;
    for (n = 0; n <= 4; n++) {
        ai[n].mode = 3;
        ai[n].obj = NULL;
        ai[n].dist = 0xFFFF;
        /* The image writes these three and leaves `f4` (+0x04) alone, so a slot
         * whose mode is never set hands the class AI an uninitialised angle.  On
         * DOS that slot holds the same stack garbage every run and the original
         * is stable; on a host it varies - the same class of problem as the ray
         * test's out-of-bounds pixel read (game_melee_collide.c), and the port
         * makes it explicit for the same reason. */
        ai[n].f4 = 0;
    }
    n--;
    full = (char)(s->f1e == s->f1d && s->f47 >= 0x2D);
    busy = 1;
    if (e.wait == 0) {
        busy = 0;
        s->keys &= ~3;
    }
    if (e.wait2 == 0) {
        busy = 0;
        s->keys &= ~4;
    }
    entity_get_sprite_rect(&e, &r);
    size = (short)(r.x1 - r.x0 + (r.y1 - r.y0));
    for (p = melee_object_first(); p; p = next) {
        next = p ? p->next : NULL;
        cur.obj = p;
        if (p->flags & 0x50)
            continue;
        if ((p->flags & e.flags) & 0x80)
            continue;
        if (((p->flags & e.flags) & 0x100) && e.owner == p->owner)
            continue;
        if (!e.mass && !cur.obj->mass)
            continue;
        dx = coord_delta_wrap_x(cur.obj->pos.x - e.pos.x);
        dy = coord_delta_wrap_y(cur.obj->pos.y - e.pos.y);
        ax = (abs(dx) + 0x8000) >> 16;
        ay = (abs(dy) + 0x8000) >> 16;
        if (game_trace_enabled())
            game_trace_line("S rng=%u name=%s flags=%04x mass=%d life=%d vang=%d"
                            " d=%d,%d busy=%d full=%d size=%d efl=%04x f1d=%d"
                            " own=%d ownside=%04x ownfl=%02x ownf47=%d ownf49=%d",
                            rand_value(), cur.obj->name, (unsigned)cur.obj->flags,
                            (int)cur.obj->mass, (int)cur.obj->life,
                            (int)cur.obj->vel.angle, dx, dy, (int)busy, (int)full,
                            (int)size, (unsigned)e.flags, (int)s->f1d,
                            cur.obj->owner != NULL,
                            cur.obj->owner != NULL ? (unsigned)cur.obj->owner->side : 0u,
                            cur.obj->owner != NULL ? (unsigned)cur.obj->owner->flags : 0u,
                            cur.obj->owner != NULL ? (int)cur.obj->owner->f47 : -1,
                            cur.obj->owner != NULL ? (int)cur.obj->owner->f49 : -1);
        if (cur.obj->mass > 100) {
            /* a heavy object: avoid it when it is about to hit */
            if (full)
                steps = 0x10;
            else if (s->f47 > 0x2D)
                steps = 0x20;
            else
                steps = 0x30;
            cur.dist = (unsigned short)sub_0480a0(cur.obj, &e, (unsigned char)steps, size);
            if (busy || !cur.dist)
                continue;
            if (cur.dist > 1 || sub_0480a0(cur.obj, &e, 1, (short)((size + 0x23) * 4))
                    || sub_0480a0(cur.obj, &e, (unsigned char)(steps * 2), (short)((size + 0x28) * 4)) > 1) {
                cur.f4 = (unsigned char)vec_angle_from_xy(-dy, -dx);
                cur.mode = (unsigned char)((full == 0) + 1);
                ai[3] = cur;
            } else if (!full) {
                e.wait2++;
                if (e.wait)
                    busy = 1;
            }
        } else if (cur.obj->flags & 4) {
            /* a ship: attack it (mode 2) or not (mode 0) */
            t = cur.obj->owner;
            if (t->f47 == 0)
                sub_048d40(t);
            cur.dist = (unsigned short)(isqrt32((unsigned)(ax * ax + ay * ay)) >> 6);
            if (cur.dist > ai[0].dist)
                continue;
            if (!cur.dist)
                cur.dist = 1;
            ai[0].obj = cur.obj;
            ai[0].f4 = cur.obj->facing;
            ai[0].dist = cur.dist;
            if (busy || cur.obj->mass > 10
                    || (s->f49 < 4000
                        && (s->f49 <= 200
                            || (t->f49 >= 4000 && (t->side & 4))
                            || (s->f1d < t->f1d && s->f49 < t->f49))))
                ai[0].mode = 0;
            else
                ai[0].mode = 2;
            if ((unsigned)melee_rand(0) / 0x147 <= 1)
                ai[0].mode = 0;
            if ((t->side & 0x20) && ship_ai_weapon_would_hit(cur.obj, &e, 0)) {
                cur.dist = 1;
                cur.mode = 1;
                cur.f4 = ai[0].f4;
                ai[2] = cur;
            }
            if (t->side & 0x2000) {
                cur.mode = 1;
                ai[2] = cur;
            }
        } else if (!cur.obj->owner) {
            /* an object without an owner */
            if (cur.obj->flags & 0x400)
                continue;
            cur.dist = (unsigned short)(isqrt32((unsigned)(ax * ax + ay * ay)) >> 6);
            if (cur.dist >= ai[4].dist)
                continue;
            cur.f4 = cur.obj->vel.angle;
            cur.mode = 0;
            ai[4] = cur;
        } else {
            enemy = (cur.obj->flags & 3) != (e.flags & 3);
            if (enemy && cur.obj->update != sub_049f30 && ai[2].dist > 1 && cur.obj->life > 0) {
                /* a weapon of the other side */
                if (cur.obj->flags & 0x8000) {
                    if ((!(cur.obj->flags & 0x4400) && s->f1d > 0x20)
                            || (unsigned char)(cur.obj->vel.angle - vec_angle_from_xy(-dy, -dx) + 0x40) > (unsigned char)0x80) {
                        cur.dist = 0;
                    } else {
                        cur.dist = (unsigned short)(isqrt32((unsigned)(ax * ax + ay * ay)) >> 6);
                        cur.mode = 2;
                        if (full) {
                            if (!cur.dist)
                                cur.dist = 1;
                            else if (cur.dist > 0x10)
                                cur.dist = 0;
                        } else {
                            if (!cur.dist)
                                cur.dist = 1;
                            else if (cur.dist > 0x10 || (s->f47 >= 0x2D && cur.dist > 8))
                                cur.dist = 0;
                        }
                    }
                } else if (melee_player_inputs[(e.flags & 2) >> 1].kind != (unsigned char)7) {
                    cur.dist = 0;
                } else {
                    cur.dist = (unsigned short)sub_0480a0(cur.obj, &e, (unsigned char)cur.obj->life, 0xA0);
                    cur.mode = 1;
                }
                if (cur.dist > 0 && (cur.dist < ai[2].dist || (cur.dist == ai[2].dist && cur.mode == (unsigned char)1))) {
                    cur.f4 = cur.obj->vel.angle;
                    ai[2] = cur;
                }
            } else if (cur.obj->flags & 0x4000) {
                /* a crew pod, or an object of the own side */
                if ((!(cur.obj->flags & 0x100) && (cur.obj->flags & 3) == (e.flags & 3))
                        || cur.obj->update == sub_049f30) {
                    if (ai[1].dist > 1) {
                        cur.dist = (unsigned short)(isqrt32((unsigned)(ax * ax + ay * ay)) >> 6);
                        if (!cur.dist)
                            cur.dist = 1;
                        if (ai[1].dist > cur.dist
                                && (ai[0].dist > 0x20 || (ai[0].dist > 8 && s->ent == cur.obj->f43))) {
                            cur.mode = 0;
                            cur.f4 = 0;
                            ai[1] = cur;
                        }
                    }
                }
            }
        }
    }
    /* the oracle's trace: exactly what the class AI is handed (three slots:
     * ship, other, threat) plus the ship counters it may read */
    if (game_trace_enabled())
        game_trace_line("A rng=%u %d,%d,%d,%d %d,%d,%d,%d %d,%d,%d,%d"
                        " crew=%d f47=%d f49=%d ww=%d sw=%d keys=%d",
                        rand_value(),
                        (int)ai[0].mode, (int)ai[0].f4, (int)ai[0].dist,
                        ai[0].obj != NULL,
                        (int)ai[1].mode, (int)ai[1].f4, (int)ai[1].dist,
                        ai[1].obj != NULL,
                        (int)ai[2].mode, (int)ai[2].f4, (int)ai[2].dist,
                        ai[2].obj != NULL,
                        (int)s->crew, (int)s->f47, (int)s->f49,
                        (int)s->weapon_wait, (int)s->special_wait, (int)s->keys);
    s->ai(&e, (struct melee_ai *)ai, n);
}
