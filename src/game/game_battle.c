#include "game_battle.h"

#include "game_random.h"
#include "game_system.h"

static unsigned char (*matrix)[SC3_SHIP_CLASSES];

int battle_init_world(const sc3_data *data)
{
    matrix = (unsigned char (*)[SC3_SHIP_CLASSES])sc3_data_at_n(
        data, SC3_BATTLE_MATRIX_VA, (size_t)SC3_SHIP_CLASSES * SC3_SHIP_CLASSES);
    return matrix != NULL ? 0 : -1;
}

int battle_world_ready(void)
{
    return matrix != NULL;
}

unsigned char (*battle_matrix_ptr(void))[SC3_SHIP_CLASSES]
{
    return matrix;
}

/* --- ../src/battduel.c: 0x2CDA0 -----------------------------------------
 * The ship that fights first is chosen at random, then the two trade blows: each
 * round does `(rand()%100 * 10 * power + 5000) / 10000` crew damage, where
 * `power` is at least 10 however weak the matrix says the matchup is.  The
 * answer is whether the *second* ship lost. */
char battle_duel_round(struct ship *a, struct ship *b)
{
    int dmg;
    short crew[2];
    int power[2];
    int i;

    if (matrix == NULL || a == NULL || b == NULL)
        return 0;
    crew[0] = a->crew;
    crew[1] = b->crew;
    power[0] = matrix[a->type][b->type] > 10u ? (int)matrix[a->type][b->type] : 10;
    power[1] = matrix[b->type][a->type] > 10u ? (int)matrix[b->type][a->type] : 10;
    i = sub_06171c() % 2;
    while (crew[i]) {
        dmg = (sub_06171c() % 100 * 10 * power[i] + 5000) / 10000;
        i ^= 1;
        crew[i] = (short)(crew[i] - (dmg < crew[i] ? dmg : crew[i]));
    }
    a->crew = (signed char)crew[0];
    b->crew = (signed char)crew[1];
    return crew[1] > crew[0] ? 1 : 0;
}

/* --- ../src/battauto.c: 0x2CC00 -----------------------------------------
 * The attacker's first ship is picked at random, then each side sends the ship
 * of its own that is strongest against the other side's current one, and the two
 * duel.  A lost duel takes that ship out of its fleet; the fleet that runs out
 * first is destroyed. */
void battle_autoresolve(int a, int b)
{
    struct fleet *fa, *fb;
    struct ship *sa = NULL, *sb = NULL;
    struct ship *s;
    int na, nb;
    int i, k, best;
    int turn;
    signed char ra, rb = 0;

    if (matrix == NULL)
        return;
    fa = fleet_get(a);
    fb = fleet_get(b);
    if (fa == NULL || fb == NULL)
        return;
    na = fa->count;
    nb = fb->count;
    if (na <= 0 || nb <= 0)
        return;

    /* the attacker's first ship, chosen by the generator */
    k = sub_06171c() % na;
    sa = fa->ships;
    while (k-- > 0 && sa != NULL)
        sa = sa->next;
    if (sa == NULL)
        return;
    ra = sa->type;
    turn = 2;

    while (na > 0 && nb > 0) {
        if (turn == 2) {
            best = -1;
            s = fb->ships;
            for (i = 0; i < nb && s != NULL; i++) {
                unsigned char v = matrix[(unsigned char)s->type][(unsigned char)ra];

                if ((int)v > best) {
                    best = (int)v;
                    sb = s;
                }
                s = s->next;
            }
            if (sb == NULL)
                break;
            rb = sb->type;
        } else {
            best = -1;
            s = fa->ships;
            for (i = 0; i < na && s != NULL; i++) {
                unsigned char v = matrix[(unsigned char)s->type][(unsigned char)rb];

                if ((int)v > best) {
                    best = (int)v;
                    sa = s;
                }
                s = s->next;
            }
            if (sa == NULL)
                break;
            ra = sa->type;
        }
        if (battle_duel_round(sa, sb)) {
            ship_remove(a, sa);
            na--;
            turn = 1;
        } else {
            ship_remove(b, sb);
            nb--;
            turn = 2;
        }
    }
    if (nb) {
        fleet_destroy(a);
        system_view_refresh_fleet_window(b);
    } else {
        system_view_refresh_fleet_window(a);
        fleet_destroy(b);
    }
}
