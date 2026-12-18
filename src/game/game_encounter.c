/* Encounters - see game_encounter.h. */
#include "game_encounter.h"
#include "game_log.h"

#include "game_colony.h"
#include "game_dialog.h"
#include "game_fleet.h"
#include "game_hooks.h"
#include "game_melee_hm.h"  /* hyper_melee_screen */
#include "game_world.h"     /* race_get_ship_race? no: fleet_get_ship_race is the fleet's */

#include <stdlib.h>
#include <string.h>

/* The transient pair the original keeps in its .bss. */
static int enc_fleet = -1;
static char enc_flag;

static struct melee_data md;

/* --- binding ------------------------------------------------------------ */

static short *bind_short(const sc3_data *d, uint32_t va, size_t n)
{
    return (short *)sc3_data_at_n(d, va, n * sizeof(short));
}

int encounter_init_world(const sc3_data *data)
{
    memset(&md, 0, sizeof(md));
    if (data == NULL)
        return -1;
    md.device = bind_short(data, SC3_MELEE_DEVICE_VA, 2);
    md.player = bind_short(data, SC3_MELEE_PLAYER_VA, 2 * 28);
    md.menu_hidden = (char *)sc3_data_at_n(data, SC3_MELEE_MENU_VA, 1);
    md.names = bind_short(data, SC3_MELEE_NAMES_VA, 2 * SC3_MELEE_ROSTER);
    md.side = (unsigned short *)sc3_data_at_n(data, SC3_MELEE_SIDE_VA, 2 * sizeof(short));
    md.score = (unsigned short *)sc3_data_at_n(data, SC3_MELEE_SCORE_VA, 2 * sizeof(short));
    md.classes = bind_short(data, SC3_MELEE_CLASS_VA,
                            SC3_MELEE_CLASSES * SC3_MELEE_CLASS_SHORTS);
    md.rosters = (struct ship **)sc3_data_at_n(data, SC3_MELEE_ROSTER_VA,
                                               2 * SC3_MELEE_ROSTER * sizeof(void *));
    md.before = (struct ship **)sc3_data_at_n(data, SC3_MELEE_BEFORE_VA,
                                              2 * SC3_MELEE_ROSTER * sizeof(void *));
    md.overflow = bind_short(data, SC3_MELEE_OVERFLOW_VA, 2);
    md.race_class = bind_short(data, SC3_MELEE_RACE_CLASS_VA, SC3_RACE_COUNT);
    md.skip_battles = (char *)sc3_data_at_n(data, SC3_MELEE_SKIP_VA, 1);
    if (md.device == NULL || md.player == NULL || md.menu_hidden == NULL
            || md.names == NULL || md.side == NULL || md.score == NULL
            || md.classes == NULL || md.rosters == NULL || md.before == NULL
            || md.overflow == NULL || md.race_class == NULL || md.skip_battles == NULL) {
        memset(&md, 0, sizeof(md));
        return -1;
    }
    enc_fleet = -1;
    enc_flag = 0;
    md.ready = 1;
    return 0;
}

int encounter_world_ready(void)
{
    return md.ready;
}

const struct melee_data *melee_data(void)
{
    return md.ready ? &md : NULL;
}

void encounter_set_battles_skipped(int skipped)
{
    if (md.skip_battles != NULL)
        *md.skip_battles = skipped ? 1 : 0;
}

int *encounter_fleet_ptr(void)
{
    return &enc_fleet;
}

char *encounter_flag_ptr(void)
{
    return &enc_flag;
}

/* --- ../src/encount.c: 0x2C5E0-0x2C69F ---------------------------------- */

/* Which fleet the flagship met.  When `b` is the player's own fleet (0) the
 * other side came to the player and the flag says so; otherwise only `a` can be
 * the player's. */
void encounter_mark(int a, int b)
{
    enc_fleet = -1;
    if (b == 0) {
        enc_fleet = a;
        enc_flag = 1;
        return;
    }
    enc_flag = 0;
    if (a == 0)
        enc_fleet = b;
}

void encounter_clear(void)
{
    enc_flag = 0;
    enc_fleet = -1;
}

char encounter_is_none(void)
{
    return (char)(enc_fleet == -1);
}

char encounter_is_active(void)
{
    return (char)(enc_fleet != -1);
}

int encounter_get_fleet(void)
{
    return enc_fleet;
}

char encounter_get_flag(void)
{
    return enc_flag;
}

/* "-1 is 'no fleet'" is what the slots compare against, so a met fleet that has
 * not been answered yet is pending. */
char encounter_is_pending(void)
{
    if (!encounter_get_flag() && encounter_is_active())
        return 1;
    return 0;
}

/* --- ../src/encdlg.c: 0x2CB90-0x2CBFF ----------------------------------- */

/* The player's fleet arrived at a colony of another race: the colony's race
 * greets it (node 0xFFFF = the race's own entrance) and the planet is marked as
 * "contact made" (flag 2).  `../src` reads the record's `side`, which is the
 * same byte the port calls `race` (it sits at +0x09). */
void first_contact_colony(struct colony *c)
{
    if (c == NULL)
        return;
    enc_fleet = -1;
    race_dialog_start(c->race, 0xFFFFu);
    planet_set_flag(*orbit_planet_ptr(), 2, 1);
}

/* A fleet that is not the player's says hello: the encounter remembers it and the
 * race's own entrance runs.  A side-0 fleet (the player's own) is not an
 * encounter, so nothing happens. */
void encounter_start_dialog(int n)
{
    if ((char)fleet_get_side(n)) {
        enc_fleet = n;
        race_dialog_start((signed char)fleet_get_ship_race(n), 0xFFFFu);
    }
}

/* --- ../src/encmelee.c: 0x14CD0-0x14D7F --------------------------------- */

/* The battle view's own state, cleared before and after a fight: the two rosters
 * (and the copy taken before it), the class of each slot, the per-class counts,
 * the sides, the score and the device.  Melee_player[p][0] (the number of ships)
 * is *not* touched here - only the roster builder sets it. */
void sector_view_reset(unsigned char side)
{
    const struct melee_data *m = melee_data();
    unsigned short p, i;

    if (m == NULL)
        return;
    for (p = 0; p < 2; p++) {
        for (i = 0; i < SC3_MELEE_ROSTER; i++) {
            m->names[p * SC3_MELEE_ROSTER + i] = -1;
            m->rosters[p * SC3_MELEE_ROSTER + i] = NULL;
            m->before[p * SC3_MELEE_ROSTER + i] = NULL;
        }
        for (i = 0; i < SC3_MELEE_CLASSES; i++)
            m->player[p * 28 + 1 + i] = 0;
        m->side[p] = side;
        m->score[p] = 0;
        m->device[p] = -1;
    }
}

/* --- wip/encmewip.c: 0x14D80 -------------------------------------------- */

/* The two fleets become the melee rosters: every live ship of each gets a slot,
 * in fleet order, with its class from the race table (the +1 the table carries is
 * taken off), the per-class counters grow and the score adds up the classes'
 * costs.  A fleet with more than 25 ships keeps the rest in `overflow`. */
void sub_014d80(int a, int b)
{
    const struct melee_data *m = melee_data();
    struct fleet *f;
    struct ship *s;
    unsigned short n, i, p, c;
    short k;

    if (m == NULL)
        return;
    sector_view_reset(1);
    for (p = 0; p < 2; p++) {
        n = 0;
        c = 0;
        f = fleet_get(p ? b : a);
        if (f != NULL && (s = f->ships) != NULL) {
            while (c < SC3_MELEE_ROSTER) {
                k = (short)(m->race_class[s->type] - 1);
                /* `s->alive` of ../src/encmele2.c is the ship record's +0x01,
                 * which the port calls `crew`: a ship without crew is dead */
                if (s->crew) {
                    m->before[p * SC3_MELEE_ROSTER + n] = s;
                    m->rosters[p * SC3_MELEE_ROSTER + n] = s;
                    m->names[p * SC3_MELEE_ROSTER + n] = k;
                    m->player[p * 28 + 1 + k]++;
                    c++;
                }
                s = s->next;
                n++;
                if (s == NULL)
                    break;
            }
        }
        m->overflow[p] = (short)(n - c);
        m->player[p * 28] = (short)c;
    }
    for (p = 0; p < 2; p++)
        for (i = 0; i < SC3_MELEE_ROSTER; i++)
            if (m->names[p * SC3_MELEE_ROSTER + i] >= 0)
                m->score[p] += (unsigned short)m->classes[m->names[p * SC3_MELEE_ROSTER + i]
                                                         * SC3_MELEE_CLASS_SHORTS];
}

/* --- ../src/encmele2.c: 0x14FB0, 0x14EE0, 0x14FD0 ----------------------- */

/* Did the player keep a ship of class 3 (and any ship at all)?  That is what a
 * battle's winner is decided by in the encounter's sense. */
char sub_014fb0(void)
{
    const struct melee_data *m = melee_data();

    if (m == NULL)
        return 0;
    if (m->player[4] && m->player[0])
        return 1;
    return 0;
}

/* The rosters go back into the fleets: a ship that was in the battle and is not
 * alive any more is removed from its fleet, and a fleet left without ships (or
 * whose player lost every slot) is destroyed. */
void sub_014ee0(int a, int b)
{
    const struct melee_data *m = melee_data();
    struct ship *s;
    unsigned short p, i, j;
    int f;
    char found;

    if (m == NULL)
        return;
    for (p = 0; p < 2; p++) {
        f = p ? b : a;
        for (i = 0; i < SC3_MELEE_ROSTER; i++) {
            s = m->before[p * SC3_MELEE_ROSTER + i];
            if (s == NULL)
                continue;
            found = 0;
            if (s->crew) {
                for (j = 0; j < SC3_MELEE_ROSTER; j++) {
                    if (s == m->rosters[p * SC3_MELEE_ROSTER + j]) {
                        found = 1;
                        break;
                    }
                }
            }
            if (!found)
                ship_remove(f, s);
        }
        if (fleet_get(f) == NULL)
            continue;                   /* already gone: the reconstruction would
                                         * read a NULL record */
        if (!m->player[p * 28] || !fleet_get(f)->count)
            fleet_destroy(f);
    }
}

/* A battle from a conversation: builds the rosters, opens the battle view and
 * syncs the result back.  The skip-battles byte (0x0AEF62) is the original's
 * own LEGEND.INI option; the port's image data keeps it 0, so a meeting's fight
 * runs the melee (the self test walks one). */
char encounter_run_melee(int a, int b)
{
    const struct melee_data *m = melee_data();
    char r;


    if (m == NULL)
        return 1;
    if (*m->skip_battles) {
        play_sfx(0xE76, 1, NULL);
        fleet_destroy(b);
        r = 1;
    } else {
        game_log("battle: fleet %d against fleet %d", a, b);
        sub_014d80(a, b);
        *m->menu_hidden = 1;
        hyper_melee_screen();
        r = sub_014fb0();
        game_log("battle: over, the result %d", (int)r);
        sub_014ee0(a, b);
        sector_view_reset(0);
    }
    return r;
}
