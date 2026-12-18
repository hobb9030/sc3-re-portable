/* The battle itself: a round of HyperMelee and the frame the game runs.
 *
 *   ../src/mupdate.c   0x44AC0  melee_entity_update, sub_044bb0
 *   ../src/mupdate3.c  0x44BE0  melee_entity_collisions (one object against the
 *                               rest of the list)
 *   ../src/mupdate2.c  0x44DC0  melee_collision_pass, melee_update_world
 *   ../src/mlaunch.c   0x45600  melee_start_round
 *   ../src/mloop.c     0x2F910  game_main_loop (the round structure)
 *   ../src/wip/meleewip.c       game_frame_update (the frame loop)
 *   ../src/uimusic.c            melee_play_battle_music
 *
 * `game_main_loop` and `game_frame_update` are the interface's loop: they poll
 * the keyboard, the mouse and (over a link) the network, and they end a round
 * by showing the ship select screen.  None of that exists in P5 - the hand at
 * the keyboard is P6's - so the port's driver runs the same sequence of world
 * operations without them:
 *
 *     melee_collision_pass(); melee_update_world(); render one frame;
 *
 * and the round ends when a side's fleet is empty or a ship's death says the
 * battle is over (`melee_abort`).  What the port *does* keep is the whole of
 * the simulation: the two passes, the collision pass, the object updates, the
 * commit pass, the death sequences and the launch of the next ship.
 */
#include "game_melee_battle.h"

#include "game_draw.h"
#include "game_video.h"

#include <stdio.h>

#define VA_BATTLE_MUSIC 0x000C1604u

#define BATTLE_MUSIC  ((short *)(melee_image + (VA_BATTLE_MUSIC - melee_image_base)))

/* --- the shipped object's own variables --------------------------------- */
static int battle_frames;               /* melee_frame                          */
static int battle_over;
static int battle_winner = -1;

/* --- ../src/uimusic.c: melee_play_battle_music (0x2FE00) ---------------- */
void melee_play_battle_music(void)
{
    int i;

    if (melee_link_active()) {
        if (melee_link_kind() == (char)3)
            music_play_with_trigger(0x1D, 0);
        else
            music_stop(-2);
    } else {
        for (i = 0; i < 2; i++)
            if (music_is_playing(BATTLE_MUSIC[i]))
                return;
        music_play_with_trigger(BATTLE_MUSIC[sub_06171c() & 1], 0);
    }
}

/* --- ../src/mupdate.c --------------------------------------------------- */
void melee_entity_update(struct melee_obj *o)
{
    unsigned short f;
    int vx, vy;

    if (o->life == 0) {
        if (o->owner)
            melee_object_clear_owner(o);
        o->flags |= 0x10;
        if (o->on_death)
            o->on_death(o);
        if ((*melee_abort_ptr()))
            return;
    }
    f = o->flags;
    if (!(f & 0x10)) {
        if (f & 8) {
            o->pos = o->old;
            if (f & 4)
                f &= (unsigned short)~8;
        }
        if (o->update && !(f & 8)) {
            o->update(o);
            f = o->flags;
        }
        if (!(f & 0x2000)) {
            vx = o->vel.x;
            vy = o->vel.y;
            if (vx || vy) {
                o->flags |= 0x20;
                o->pos.x = coord_wrap_x(o->pos.x + vx);
                o->pos.y = coord_wrap_y(o->pos.y + vy);
            }
        }
        if (f & 0x400)
            o->life--;
    }
    o->flags = (unsigned short)((f & 0xEF7F) | 0x800);
}

void sub_044bb0(struct melee_obj *o)
{
    if (o->commit)
        o->commit(o);
    o->old = o->pos;
    o->flags = (unsigned short)((o->flags & 0xF7D7) | 0x1000);
}

/* --- ../src/mupdate3.c -------------------------------------------------- */
unsigned short melee_entity_collisions(struct melee_obj *p, struct melee_obj *self,
                                       unsigned short kind, unsigned short mask)
{
    melee_hitpt at;
    struct melee_obj *o;
    unsigned short sf, of;
    unsigned f;

    for (;;) {
        o = p;
        if (!p)
            break;
        if (!(p->flags & mask)) {
            melee_entity_update(p);
            if ((*melee_abort_ptr()))
                return 0;
        }
        p = p ? p->next : NULL;
        if (o == self)
            continue;
        if (o->flags & 0x50u)
            continue;
        f = o->flags & self->flags;
        if (f & 0x80)
            continue;
        if ((f & 0x100) && self->owner == o->owner)
            continue;
        if (self->mass == 0 && o->mass == 0)
            continue;
        sf = self->flags;
        of = o->flags;
        if ((sf | of) & 0x400) {
            if ((sf & 8) && self->life > 1)
                continue;
            if ((of & 8) && o->life > 1)
                continue;
        }
        if (melee_check_collision(self, o, kind, &at) != 1)
            continue;
        of = o->flags;
        sf = self->flags;
        if (of & 4) {
            if (o->hit)
                o->hit(o, self, at);
            if (self->hit)
                self->hit(self, o, at);
        } else {
            if (self->hit)
                self->hit(self, o, at);
            if (o->hit)
                o->hit(o, self, at);
        }
        if (self->flags & 0x80) {
            if (!(sf & 0x80) && !(sf & 0x400) && !(of & 0x400))
                melee_collision_response(self, o);
        } else if (self->flags & 0x50) {
            self->flags |= 0x80;
        }
    }
    return (unsigned short)(self->flags & 0x80);
}

/* --- ../src/mupdate2.c -------------------------------------------------- */
void melee_collision_pass(void)
{
    struct melee_obj *o, *n;

    for (o = melee_object_first(); o; o = n) {
        if (!(o->flags & 0x800)) {
            melee_entity_update(o);
            if ((*melee_abort_ptr()))
                return;
        }
        n = o ? o->next : NULL;
        if (!(o->flags & 0x50) && !(o->flags & 0x80))
            melee_entity_collisions(n, o, 1, 0x800);
    }
}

void melee_update_world(void)
{
    struct melee_obj *o, *p, *n;

    o = melee_object_first();
    while (o) {
        if (o->flags & 0x800) {
            if (!(o->flags & 0x80))
                o->flags &= (unsigned short)~0x200;
            else
                o->flags &= (unsigned short)~0x80;
        } else {
            p = o;
            do {
                if (!(p->flags & 0x800)) {
                    melee_entity_update(p);
                    if ((*melee_abort_ptr()))
                        return;
                }
                n = p ? p->next : NULL;
                if (!(p->flags & 0x50) && !(p->flags & 0x80))
                    melee_entity_collisions(melee_object_first(), p, 1, 0x1800);
                p = n;
            } while (p);
        }
        if (o->flags & 0x10) {
            n = o ? o->next : NULL;
            melee_object_free(o);
        } else {
            sub_044bb0(o);
            n = o ? o->next : NULL;
        }
        o = n;
    }
}

/* --- ../src/mlaunch.c: melee_start_round (0x45600) ---------------------- */
char melee_start_round(void)
{
    struct melee_ship *s;

    if ((*melee_state_ptr()) == 0) {
        if (!melee_fleet_generate(0))
            return 0;
        if (!melee_fleet_generate(1))
            return 0;
        if (melee_player_count(0) == 0 || melee_player_count(1) == 0)
            return 0;
    }
    s = melee_launch_next_ship(1, 0);
    if (!s)
        return 0;
    melee_fleet[0] = s;
    s = melee_launch_next_ship(2, 0);
    if (!s)
        return 0;
    melee_fleet[1] = s;
    (*melee_state_ptr()) = 1;
    return 1;
}

/* --- the wrapper's entry ------------------------------------------------
 * `game_main_loop` (game_melee_loop.c) runs the game's own rounds and asks
 * `melee_start_round` for the fleets.  A driver that wants a short battle first
 * generates the two fleets itself (`melee_fleet_generate`) and keeps the first N
 * ships: `melee_start_round` then finds them and does not regenerate. */
int game_melee_battle_prepare_fleets(unsigned seed, int kind0, int kind1, int fleet_limit)
{
    int s;

    if (!melee_battle_is_bound())
        return -1;
    sub_061740((int)seed);
    for (s = 0; s < 2; s++)
        melee_player_inputs[s].kind = (unsigned char)(s == 0 ? kind0 : kind1);
    melee_player_inputs[0].button_state = NULL;
    melee_player_inputs[1].button_state = NULL;
    if (!melee_fleet_generate(0) || !melee_fleet_generate(1))
        return -1;
    if (melee_player_count(0) < 1 || melee_player_count(1) < 1)
        return -1;
    if (fleet_limit > 0) {
        for (s = 0; s < 2; s++) {
            short *count = &melee_player_ptr()[s][0];
            int k;

            if (*count > fleet_limit) {
                for (k = fleet_limit; k < 25; k++)
                    melee_names_ptr()[s][k] = -1;
                *count = (short)fleet_limit;
            }
        }
    }
    return 0;
}
/* --- the driver --------------------------------------------------------- */
int game_melee_battle_start(unsigned seed, int kind0, int kind1, int cls0, int cls1,
                             int fleet_limit)
{
    int i;
    int side;

    if (!melee_battle_is_bound())
        return -1;
    while (game_melee_object_first() != NULL)
        melee_object_free(game_melee_object_first());
    sprite_sets_free_all();
    sub_061740((int)seed);
    battle_frames = 0;
    battle_over = 0;
    battle_winner = -1;
    (*melee_abort_ptr()) = 0;
    (*melee_round_over_ptr()) = 0;
    (*melee_state_ptr()) = 0;
    /* A round of the original's loop always begins with both devices unset:
     * `game_frame_update` and `melee_end` clear them (game_melee_loop.c), and
     * `melee_launch_next_ship` asks the fleet screen for a ship only then.  A
     * battle that ran before this one leaves the devices of the sides whose
     * ships died at -1, so without this a second battle of the same seed would
     * draw a different sequence from the starfield's reseed (which happens only
     * while both devices are -1). */
    melee_device_ptr()[0] = -1;
    melee_device_ptr()[1] = -1;
    for (i = 0; i < 2; i++) {
        melee_player_inputs[i].kind = (unsigned char)(i == 0 ? kind0 : kind1);
        melee_player_inputs[i].button_state = NULL;
    }
    if (cls0 > 0 && cls1 > 0) {
        /* the port's scripted battle: two named classes, one ship each */
        for (side = 0; side < 2; side++) {
            int cls = side == 0 ? cls0 : cls1;

            melee_reset_player_fleet((unsigned short)side);
            melee_player_ptr()[side][0] = 1;
            melee_player_ptr()[side][cls] = 1;
            melee_names_ptr()[side][0] = (short)(cls - 1);
            melee_score_ptr()[side] = melee_classes[cls - 1].cost;
            if (!melee_launch_next_ship(side ? 2 : 1, 0)) {
                fprintf(stderr, "melee: class %d does not launch\n", cls);
                return -1;
            }
        }
        (*melee_state_ptr()) = 2;
    } else {
        int s;

        if (!melee_start_round()) {
            fprintf(stderr, "melee: no fleets to fight with\n");
            return -1;
        }
        /* `melee_fleet_generate` builds a fleet worth a whole battle (up to 25
         * ships a side); a caller that wants a short one keeps the first N. */
        if (fleet_limit > 0) {
            for (s = 0; s < 2; s++) {
                short *count = &melee_player_ptr()[s][0];
                int k;

                if (*count > fleet_limit) {
                    for (k = fleet_limit; k < 25; k++)
                        melee_names_ptr()[s][k] = -1;
                    *count = (short)fleet_limit;
                }
            }
        }
    }
    battle_frames = 0;
    return 0;
}

/* --- ../src/wip/inputwip.c: melee_poll_player_input (0x2E8D0) -----------
 * One call per frame feeds both ships: a ship whose `input` is set takes the
 * keys its device function returns, a ship without one is flown by its AI
 * (`ship_ai_scan_targets`).  The port has no input devices yet (they are P6),
 * so a human ship of a P5 battle simply holds its keys at 0 - what a player who
 * touches nothing gets. */
short game_melee_poll_input(void)
{
    short r;
    int side;

    r = 0;
    for (side = 0; side < 2; side++) {
        struct melee_ship *s = melee_fleet[side];

        if (s == NULL || s->ent == NULL)
            continue;
        if (s->input != NULL) {
            unsigned char (*device)(void) = (unsigned char (*)(void))s->input;

            r = (short)device();
            s->keys = (signed char)r;
        } else {
            ship_ai_scan_targets(s);
        }
    }
    return r;
}

/* One frame of the battle: the two passes of the world, then the input of the
 * ships.  The original's frame also draws and waits for the frame time; a
 * headless battle draws only when it has to (game_melee_battle_render). */
int game_melee_battle_frame(void)
{
    if (battle_over)
        return 1;
    (*melee_abort_ptr()) = 0;
    melee_collision_pass();
    if (!(*melee_abort_ptr()))
        melee_update_world();
    if (!(*melee_abort_ptr()))
        game_melee_poll_input();
    battle_frames++;
    if ((*melee_abort_ptr()) || melee_player_count(0) == 0 || melee_player_count(1) == 0) {
        battle_over = 1;
        battle_winner = melee_player_count(0) == 0 ? 1 : (melee_player_count(1) == 0 ? 0 : -1);
    }
    return battle_over;
}

int game_melee_battle_frames(void)
{
    return battle_frames;
}

int game_melee_battle_over(void)
{
    return battle_over;
}

int game_melee_battle_winner(void)
{
    return battle_winner;
}

int game_melee_battle_ship_count(void)
{
    return game_melee_object_count();
}

struct melee_obj *game_melee_battle_ship(int side)
{
    if (side < 0 || side > 1)
        return NULL;
    return melee_ships[side].ent;
}

struct melee_ship *game_melee_battle_ship_record(int side)
{
    if (side < 0 || side > 1)
        return NULL;
    return &melee_ships[side];
}

/* The scene of a frame: the play area and the HUD (`melee_frame_step` without
/* The scene of a frame: the play area and the HUD (`melee_frame_step` without
 * its input and its timing). */
void game_melee_battle_render(void)
{
    struct melee_obj *a = melee_ships[0].ent;
    struct melee_obj *b = melee_ships[1].ent;

    clear_screen(0);
    melee_render_2d_scene(a, b);
    melee_draw_hud_ships(0);
    melee_draw_player_crew_bar(0);
    melee_draw_player_crew_bar(1);
}
