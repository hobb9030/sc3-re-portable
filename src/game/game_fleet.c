/* The game's fleets and ships. */
#include "game_fleet.h"

#include "game_colony.h"

#include "sc3/sc3_fixed.h"
#include "game_battle.h"    /* battle_autoresolve, a meeting in the plot's second half */
#include "game_encounter.h" /* the arrival/meeting hooks' encounter state */
#include "game_hooks.h"
#include "game_objects.h"
#include "game_orbit.h"     /* orbit_enter_planet */
#include "game_story.h"     /* sub_011e70 / sub_011e80, the scenario's handlers */
#include "game_system.h"    /* system_view_refresh_fleet_window */

#include <stdlib.h>
#include <string.h>

int fleet_max;
struct fleet *fleet_array;
char (*fleet_hook_a)(int fleet, short system);
void (*fleet_hook_b)(int fleet, short system);
int (*fleet_hook_c)(int a, int b);
int (*fleet_hook_d)(int fleet, short planet);
int ship_pool_size;
struct ship *ship_pool;

static struct fleet_init *init_table;
static int *encounter_fleet;

int fleet_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    init_table = (struct fleet_init *)sc3_data_at_n(data, SC3_FLEET_INIT_TABLE_VA,
                                                    (size_t)SC3_FLEET_INIT_COUNT * sizeof(struct fleet_init));
    encounter_fleet = (int *)sc3_data_at_n(data, SC3_ENCOUNTER_FLEET_VA, sizeof(int));
    if (init_table == NULL || encounter_fleet == NULL)
        return -1;
    return 0;
}

int fleet_world_ready(void)
{
    return init_table != NULL;
}

/* --- ../src/ship.c ------------------------------------------------------- */
void ship_pool_init(void)
{
    ship_pool_size = 4000;
    ship_pool = (struct ship *)malloc((size_t)ship_pool_size * sizeof(struct ship));
    if (ship_pool != NULL)
        memset(ship_pool, 0, (size_t)ship_pool_size * sizeof(struct ship));
}

void ship_pool_free(void)
{
    free(ship_pool);
    ship_pool = NULL;
    ship_pool_size = 0;
}

struct ship *ship_alloc(void)
{
    int i;
    struct ship *s;

    for (i = 0; i < ship_pool_size; i++)
        if (ship_pool[i].type == 0)
            break;
    if (i < ship_pool_size)
        s = &ship_pool[i];
    else
        s = (struct ship *)malloc(sizeof(struct ship));
    if (s != NULL)
        memset(s, 0, sizeof(struct ship));
    return s;
}

struct ship *ship_free(struct ship *s)
{
    struct ship *next;

    next = s->next;
    memset(s, 0, sizeof(struct ship));
    return next;
}

void fleet_append_ship(struct fleet *f, struct ship *s)
{
    struct ship *p;

    p = f->ships;
    if (p) {
        while (p->next)
            p = p->next;
        p->next = s;
    } else {
        f->ships = s;
    }
    f->count++;
}

struct ship *fleet_add_ship(int n, signed char type, int crew)
{
    struct fleet *f;
    struct ship *s;

    s = NULL;
    f = fleet_get(n);
    if (f) {
        s = ship_alloc();
        if (s == NULL)
            return NULL;
        s->type = type;
        if (crew == -1)
            s->crew = res_dispatch(type, 0);
        else
            s->crew = (signed char)crew;
        fleet_append_ship(f, s);
        if (f->planet == *orbit_planet_ptr() && *orbit_planet_ptr() != -1)
            ui_post_event(0x4000, 0x12);
    }
    return s;
}

void fleet_set_ships_race(int n, signed char race)
{
    struct ship *s;

    for (s = fleet_ship_next(n, NULL); s; s = s->next)
        s->type = race;
}

int fleet_split_race(int n, signed char race)
{
    struct fleet *f, *g;
    struct ship *s, *next;
    int count, m;

    f = fleet_get(n);
    if (!f)
        return -1;
    count = 0;
    for (s = f->ships; s; s = s->next)
        if (s->type == race)
            count++;
    if (count == 0)
        return -1;
    if (count == f->count)
        return n;
    m = fleet_duplicate(n);
    /* PORT-ONLY: fleet_duplicate -> fleet_create may `realloc` the array (it grows
     * by 32 when every slot is used), which leaves `f` pointing into the freed
     * block; ../src/ship.c:97 keeps it (DOS's heap leaves the old block as it
     * was), the port takes the fleet again */
    f = fleet_get(n);
    g = fleet_get(m);
    if (!g || !f)
        return n;
    for (s = f->ships; s; s = next) {
        next = s->next;
        if (s->type == race)
            ship_transfer(f, g, s);
    }
    return m;
}

void ship_transfer(struct fleet *from, struct fleet *to, struct ship *s)
{
    struct ship *p;

    p = to->ships;
    if (p) {
        while (p->next)
            p = p->next;
        p->next = s;
    } else {
        to->ships = s;
    }
    to->count++;
    if (s == from->ships) {
        from->ships = from->ships->next;
        from->count--;
    } else {
        for (p = from->ships; p; p = p->next)
            if (s == p->next) {
                p->next = p->next->next;
                from->count--;
                break;
            }
    }
    s->next = NULL;
}

void fleet_move_ship(int from, int to, struct ship *s)
{
    struct fleet *f, *t;

    f = fleet_get(from);
    t = fleet_get(to);
    if (f && t)
        ship_transfer(f, t, s);
}

void ship_remove(int n, struct ship *s)
{
    struct fleet *f;
    struct ship *p;

    f = fleet_get(n);
    if (!f || !s)
        return;
    if (f->planet == *orbit_planet_ptr() && *orbit_planet_ptr() != -1)
        ui_post_event(0x4000, 0x12);
    if (s == f->ships) {
        f->ships = s->next;
        ship_free(s);
        f->count--;
    } else {
        for (p = f->ships; p; p = p->next)
            if (s == p->next)
                break;
        if (p != NULL && s == p->next) {
            p->next = s->next;
            ship_free(s);
            f->count--;
        }
    }
    if (f->count <= 0)
        fleet_destroy(n);
}

struct ship *fleet_ship_next(int n, struct ship *prev)
{
    struct fleet *f;

    f = fleet_get(n);
    if (!f)
        return NULL;
    if (prev)
        return prev->next;
    return f->ships;
}

struct ship *fleet_find_ship_type3(void)
{
    struct ship *s;

    for (s = fleet_ship_next(0, NULL); s; s = s->next)
        if (s->type == (signed char)3)
            break;
    return s;
}

char fleet_has_ship_of_race(int n, signed char race)
{
    struct ship *s;
    struct fleet *f = fleet_get(n);

    if (f == NULL)
        return 0;
    for (s = f->ships; s; s = s->next)
        if (race == s->type && s->crew > (signed char)0)
            return 1;
    return 0;
}

unsigned char *fleet_tally_ships(void)
{
    unsigned char (*t)[132][29];
    int i;
    struct fleet *f;
    struct ship *s;
    unsigned char side;
    signed char race;
    short sys;

    t = (unsigned char (*)[132][29])malloc(4 * 132 * 29);
    if (t) {
        memset(t, 0, 4 * 132 * 29);
        for (i = 0; i < fleet_count(); i++) {
            f = fleet_get(i);
            if (!f)
                continue;
            side = (unsigned char)f->side;
            s = f->ships;
            sys = f->system;
            if (sys < 0 || sys >= 132)
                continue;
            for (; s; s = s->next) {
                race = s->type;
                if (race < 0 || race >= 29)
                    continue;
                switch (side) {
                case 0:
                    t[2][sys][race]++;
                    break;
                case 1:
                    t[1][sys][race]++;
                    break;
                case 2:
                    t[0][sys][race]++;
                    break;
                case 3:
                    t[3][sys][race]++;
                    break;
                default:
                    break;
                }
            }
        }
    }
    return (unsigned char *)t;
}

/* --- ../src/fltcreat.c --------------------------------------------------- */
int fleet_create(short planet, signed char side)
{
    int i;
    struct fleet *f;
    struct planet *p;

    for (i = 0; i < fleet_max; i++)
        if (!fleet_array[i].flags.b.used)
            break;
    if (i >= fleet_max) {
        fleet_max += 32;
        fleet_array = (struct fleet *)realloc(fleet_array,
                                             (size_t)fleet_max * sizeof(struct fleet));
        memset(&fleet_array[fleet_max - 32], 0, 32 * sizeof(struct fleet));
    }
    f = &fleet_array[i];
    memset(f, 0, sizeof(struct fleet));
    f->system = (short)planet_get_system(planet);
    f->target = -1;
    f->planet = planet;
    f->flags.w |= 0x8080;
    p = planet_get(planet);
    if (p) {
        f->x = p->gx << 16;
        f->y = p->gy << 16;
    } else {
        f->x = 0;
        f->y = 0;
    }
    f->side = side;
    return i;
}

/* --- ../src/fleetget.c --------------------------------------------------- */
struct fleet *fleet_get(int n)
{
    /* The original tests `n < 0 && n >= fleet_max` - a `&&` that never fails, so
     * an out-of-range index reads past the array.  The port must not, so the
     * bounds test is the one the code obviously means. */
    if (n < 0 || n >= fleet_max)
        return NULL;
    if (!fleet_array[n].flags.b.used)
        return NULL;
    return &fleet_array[n];
}

char fleet_test_flag(int n, unsigned short flag)
{
    struct fleet *f = fleet_get(n);

    if (f && (f->flags.w & flag) == flag)
        return 1;
    return 0;
}

void fleet_set_flag(int n, unsigned short flag, char on)
{
    struct fleet *f = fleet_get(n);

    if (f) {
        if (on)
            f->flags.w |= flag;
        else
            f->flags.w &= (unsigned short)~flag;
    }
}

int fleet_get_ship_race(int n)
{
    struct ship *s;

    s = fleet_ship_next(n, NULL);
    if (s)
        return s->type;
    return -1;
}

void fleet_hold(int n, int target)
{
    struct fleet *f;
    struct planet *p;

    f = fleet_get(n);
    if (!f)
        return;
    if (f->flags.b.at_planet) {
        p = planet_get(f->planet);
        if (p) {
            f->x = p->gx << 16;
            f->y = p->gy << 16;
        }
        if (n == 0)
            galaxy_post_refresh();
    }
    f->planet = -1;
    f->flags.b.moving = 1;
    f->flags.b.at_planet = 0;
    f->target = target;
    f->depart = *world_time_ptr();
}

void fleet_set_planet(int n, short planet)
{
    struct fleet *f;

    f = fleet_get(n);
    if (f) {
        f->planet = planet_remap_id(planet);
        f->system = (short)planet_get_system(f->planet);
        fleet_arrive(n);
    }
}

/* --- ../src/fleetdup.c --------------------------------------------------- */
int fleet_get_or_create(short planet, signed char side)
{
    int n;
    struct fleet *f;

    n = -1;
    for (;;) {
        n = fleet_find_next_by_planet(planet, n);
        if (n == -1) {
            n = fleet_create(planet, side);
            break;
        }
        f = fleet_get(n);
        if (f == NULL)
            continue;
        if (side != f->side || f->flags.b.orbiting)
            continue;
        if (f->count < (unsigned char)25)
            break;
        if (n && f->count < (unsigned char)25)
            break;
    }
    return n;
}

int fleet_duplicate(int n)
{
    struct fleet *src, *dst;
    int m;

    src = fleet_get(n);
    if (!src)
        return -1;
    m = fleet_create(src->planet, src->side);
    /* PORT-ONLY: fleet_create may have `realloc`ed the array (a full one grows by
     * 32), so `src` of ../src/fleetdup.c:34 may point into the freed block - the
     * copy is taken from the fleet itself (a split of a full array, e.g. the
     * fleet window's `fleet_split_by_selection`, copied freed memory) */
    src = fleet_get(n);
    dst = fleet_get(m);
    if (dst == NULL || src == NULL)
        return m;
    *dst = *src;
    dst->count = 0;
    dst->ships = NULL;
    return m;
}

void fleet_clear(struct fleet *f)
{
    struct ship *s;

    if (f->planet == *orbit_planet_ptr())
        ui_post_event(0x4000, 0x12);
    s = f->ships;
    while (s)
        s = ship_free(s);
    memset(f, 0, sizeof(struct fleet));
    f->target = -1;
}

void fleet_destroy(int n)
{
    struct fleet *f;

    f = fleet_get(n);
    if (f) {
        fleet_clear(f);
        system_view_refresh_fleet_window(n);
    }
}

void fleet_set_handlers(int n, int (*on_arrive)(int, short), int (*on_meet)(int, int))
{
    struct fleet *f;

    f = fleet_get(n);
    if (f) {
        f->on_arrive = on_arrive;
        f->on_meet = on_meet;
    }
}

/* --- ../src/fleetspd.c --------------------------------------------------- */
int fleet_get_speed(int n)
{
    if (n == 0)
        return 0x3C00000;
    return 0x2800000;
}

/* --- ../src/fleetstr.c --------------------------------------------------- */
void fleet_set_side(int n, signed char side)
{
    struct fleet *f = fleet_get(n);

    if (f)
        f->side = side;
}

int fleet_strength(int n)
{
    struct fleet *f;
    signed char race;

    f = fleet_get(n);
    if (f) {
        race = (signed char)fleet_get_ship_race(n);
        return res_dispatch(race, 0) * f->count;
    }
    return 0;
}

int fleet_count_at_system(short system, signed char side)
{
    int i, count;
    struct fleet *f;

    count = 0;
    for (i = 0; i < fleet_max; i++) {
        f = fleet_get(i);
        if (f && system == f->system && side == f->side)
            count++;
    }
    return count;
}

/* --- ../src/fleethst.c --------------------------------------------------- */
char fleet_hostile_present(void)
{
    int i;
    struct fleet *f;

    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f && (f->side == (signed char)2 || f->side == (signed char)9)
                && f->system == *current_system_ptr())
            return 1;
    }
    return 0;
}

/* --- ../src/fltfind.c ---------------------------------------------------- */
int fleet_find_orbiting(short planet)
{
    int i;

    for (i = 0; i < fleet_max; i++)
        if (planet == fleet_array[i].planet && fleet_array[i].flags.b.orbiting)
            return i;
    return -1;
}

int fleet_find_next_by_planet(short planet, int i)
{
    for (i++; i < fleet_max; i++)
        if (fleet_array[i].flags.b.used && fleet_array[i].flags.b.at_planet
                && fleet_array[i].planet == planet)
            return i;
    return -1;
}

int fleet_find_next_docked(short planet, int i)
{
    struct fleet *f;

    for (i++; i < fleet_max; i++) {
        f = &fleet_array[i];
        if (f->flags.b.used && f->flags.b.at_planet && planet == f->planet
                && !f->flags.b.orbiting)
            return i;
    }
    return -1;
}

/* --- ../src/fltside.c ---------------------------------------------------- */
int fleet_no_side(void)
{
    return -1;
}

int fleet_get_side(int n)
{
    struct fleet *f = fleet_get(n);

    if (f)
        return f->side;
    return fleet_no_side();
}

/* --- ../src/wip/fleetwip.c: fleet_enter_system --------------------------- */
char fleet_enter_system(int n, short system)
{
    struct fleet *f;
    struct star_system *s;

    f = fleet_get(n);
    s = system_get(system);
    if (!f || !s)
        return 0;
    if (fleet_hook_a && !fleet_hook_a(n, system))
        return 0;
    f->planet = -1;
    f->target = -1;
    f->system = system;
    f->flags.b.moving = 0;
    f->flags.b.at_planet = 0;
    f->x = s->gx << 16;
    f->y = s->gy << 16;
    if (f->side == (signed char)2 && system == *current_system_ptr()) {
        interface_set_mode(2);
        play_sfx(0xF14, 1, NULL);
    }
    if (fleet_hook_b)
        fleet_hook_b(n, system);
    return 1;
}

/* --- ../src/fleet.c ------------------------------------------------------ */
void fleet_set_hook_a(char (*hook)(int fleet, short system))
{
    fleet_hook_a = hook;
}

void fleet_set_hook_b(void (*hook)(int fleet, short system))
{
    fleet_hook_b = hook;
}

void fleet_set_hook_c(int (*hook)(int a, int b))
{
    fleet_hook_c = hook;
}

void fleet_set_hook_d(int (*hook)(int fleet, short planet))
{
    fleet_hook_d = hook;
}

int fleet_count(void)
{
    return fleet_max;
}

void fleets_init_scenario(void)
{
    unsigned i;
    int k, fleet;
    short p;
    signed char race, race2;
    struct colony *c;
    int ds;

    fleet_max = 64;
    fleet_array = (struct fleet *)malloc((size_t)fleet_max * sizeof(struct fleet));
    if (fleet_array == NULL)
        return;
    memset(fleet_array, 0, (size_t)fleet_max * sizeof(struct fleet));
    ship_pool_init();

    for (i = 0; i < SC3_FLEET_INIT_COUNT; i++) {
        race = init_table[i].race;
        fleet = fleet_create(init_table[i].planet,
                             init_table[i].planet == (short)0x3E0 ? 1 : race_get_class(race));
        for (k = 0; k < init_table[i].count; k++)
            fleet_add_ship(fleet, race, -1);
        if (race == (signed char)0x15)
            fleet_set_handlers(fleet, NULL, sub_011e70);
        if (race == (signed char)0x1C)
            fleet_set_handlers(fleet, NULL, sub_011e80);
        if (race == (signed char)0x0E)
            fleet_set_flag(fleet, 0x200, 1);
        if (race == (signed char)4 && init_table[i].planet != (short)0x66)
            fleet_set_flag(fleet, 0x200, 1);
    }
    fleet_enter_system(0, 0x3D);

    for (p = 0; p < (short)0x404; p++) {
        c = colony_find(p);
        if (c) {
            /* The original reaches the colony through `struct fleet_colony`, whose
             * `side` field sits at +9 - which in `struct colony` is the *race*.
             * That is what makes the three ships carry the race as their type. */
            race2 = c->race;
            fleet = fleet_create(p, race_get_class(race2));
            for (k = 0; k < 3; k++) {
                fleet_add_ship(fleet, race2, -1);
                if (race2 == (signed char)0x0D)
                    fleet_set_flag(fleet, 0x200, 1);
            }
        }
        ds = digsite_find_by_planet(p);
        if (ds >= 0) {
            /* ../src/fleet.c:44 also asks the dig site itself: one that is
             * already collected gets no ship.  Dropping that test put three
             * fleets and three ships too many into a fresh `RESTART.DAT`. */
            const struct digsite *d = digsite_get((short)ds);

            if (d != NULL && !d->flags.b.collected)
                fleet_add_ship(fleet_create(p, 2), 4, -1);
        }
    }
}

void fleets_shutdown(void)
{
    int i;

    for (i = 0; i < fleet_max; i++)
        fleet_destroy(i);
    ship_pool_free();
    free(fleet_array);
    fleet_array = NULL;
    fleet_max = 0;
}

/* --- ../src/fleet.c: what a load needs of the array ---------------------------
 * The loader reads a fleet index and then a record into that slot; the original
 * does the same, trusting the file.  The port keeps the bounds test, and takes
 * the array down and up again around the read, because the file carries its own
 * size (RESTART.DAT's is 128, not the 64 a scenario starts from). */
struct fleet *fleet_slot(int n)
{
    if (n < 0 || n >= fleet_max)
        return NULL;
    return &fleet_array[n];
}

void fleets_free_for_load(void)
{
    int i;

    for (i = 0; i < fleet_max; i++)
        if (fleet_array[i].flags.b.used)
            fleet_clear(&fleet_array[i]);
    free(fleet_array);
    fleet_array = NULL;
    fleet_max = 0;
}

void fleets_alloc_for_load(int n)
{
    fleet_max = 0;
    if (n <= 0)
        return;
    fleet_array = (struct fleet *)malloc((size_t)n * sizeof(struct fleet));
    if (fleet_array == NULL)
        return;
    memset(fleet_array, 0, (size_t)n * sizeof(struct fleet));
    fleet_max = n;
    if (ship_pool == NULL)
        ship_pool_init();
}

/* --- ../src/vecmath.c: the length of a vector ---------------------------------- */
int vec_length(int x1, int y1, int x2, int y2)
{
    x2 -= x1;
    y2 -= y1;
    x2 = sc3_fixmul(x2, 0x8000);
    y2 = sc3_fixmul(y2, 0x8000);
    return sc3_fixmul(sc3_fixsqrt(sc3_fixmul(x2, x2) + sc3_fixmul(y2, y2)), 0x20000);
}

/* --- ../src/wip/fleetwip.c: fleet_set_destination ------------------------------ */
void fleet_set_destination(int n, short planet)
{
    struct fleet *f;
    struct planet *p;
    struct star_system *s;
    int x, y, ty, tx, speed, dist, k;

    f = fleet_get(n);
    if (!f)
        return;
    if (f->flags.b.at_planet) {
        p = planet_get(f->planet);
        if (p == NULL)
            return;
        x = f->x = p->gx << 16;
        y = f->y = p->gy << 16;
        if (n == 0)
            galaxy_post_refresh();
    } else {
        x = f->x;
        y = f->y;
    }
    f->target = -1;
    f->flags.b.moving = 1;
    f->flags.b.at_planet = 0;
    f->planet = planet;
    if (planet == -1) {
        s = system_get(f->system);
        if (s == NULL)
            return;
        tx = s->gx;
        ty = s->gy;
    } else {
        p = planet_get(planet);
        if (p == NULL)
            return;
        tx = p->gx;
        ty = p->gy;
    }
    ty <<= 16;
    tx <<= 16;
    speed = fleet_get_speed(n);
    dist = vec_length(x, y, tx, ty);
    if (dist == 0)
        k = 0x10000;
    else
        k = sc3_fixdiv(speed, dist);
    f->dx = sc3_fixmul(tx - x, k);
    f->dy = sc3_fixmul(ty - y, k);
    f->arrive = sc3_fixdiv(dist, speed) + *world_time_ptr();
    f->depart = *world_time_ptr();
}

/* --- ../src/wip/fleetwip.c: fleet_transfer_ships -------------------------------- */
void fleet_transfer_ships(int from, int to, int max)
{
    struct fleet *f, *t;

    f = &fleet_array[from];
    t = &fleet_array[to];
    while (f->count > 0 && t->count < max)        ship_transfer(f, t, f->ships);
    if (f->count == 0)
        fleet_destroy(from);
    else
        system_view_refresh_fleet_window(from);
    system_view_refresh_fleet_window(to);
}

/* --- ../src/fltupd.c: fleet_update_all ----------------------------------------- */
void fleet_update_all(void)
{
    int tx, y, x, speed, i, t, ty, dist, k, vx, vy, dx, dy, tgt;
    struct fleet *f, *g;
    struct planet *p;

    for (i = 0; i < fleet_max; i++) {
        f = fleet_get(i);
        if (!f || !f->flags.b.moving)
            continue;
        tgt = f->target;
        if (tgt == -1) {
            t = *world_time_ptr() - f->depart;
            f->x += sc3_fixmul(t, f->dx);
            f->y += sc3_fixmul(t, f->dy);
            if (*world_time_ptr() > f->arrive)
                fleet_arrive(i);
            else
                f->depart = *world_time_ptr();
            continue;
        }
        g = &fleet_array[tgt];
        if (!g->flags.b.used || f->system != g->system) {
            f->target = -1;
            f->flags.b.moving = 0;
            continue;
        }
        speed = fleet_get_speed(i);
        x = f->x;
        y = f->y;
        g = &fleet_array[tgt];
        if (g->flags.b.at_planet) {
            p = planet_get(g->planet);
            if (p == NULL)
                continue;
            tx = p->gx << 16;
            ty = p->gy << 16;
        } else {
            tx = g->x;
            ty = g->y;
        }
        dx = tx - x;
        if (dx < 0)
            dx = -dx;
        dy = ty - y;
        if (dy < 0)
            dy = -dy;
        if (dx <= 0x80000 && dy <= 0x80000) {
            fleet_meet(i, tgt);
            continue;
        }
        dist = vec_length(x, y, tx, ty);
        if (dist == 0)
            dist = 0x10000;
        k = sc3_fixdiv(speed, dist);
        vx = sc3_fixmul(tx - x, k);
        vy = sc3_fixmul(ty - y, k);
        t = *world_time_ptr() - f->depart;
        f->x += sc3_fixmul(t, vx);
        f->y += sc3_fixmul(t, vy);
        f->depart = *world_time_ptr();
    }
}

/* --- ../src/wip/fleetwip.c: fleet_arrive ---------------------------------- */
/* A fleet that has reached its target.  The player's own fleet enters the
 * planet's orbit; every fleet at that planet is tallied by side and the meeting
 * handlers run in order (the other side's first, then this one's, then the game's
 * meeting hook); then this fleet's arrival handlers, then the colony's first
 * contact, then the encounter dialog of the last fleet met - or, once the plot's
 * second half has begun, an automatic battle between the two sides. */
void fleet_arrive(int n)
{
    struct fleet *f, *g;
    int i, player, ally, last, enemy;
    short planet;
    struct colony *c;


    f = fleet_get(n);
    if (f == NULL)
        return;                         /* ../src reads it unguarded */
    last = enemy = ally = player = -1;
    planet = f->planet;
    f->flags.b.moving = 0;
    f->flags.b.at_planet = 1;
    if (!fleet_test_flag(0, 0x40))
        system_view_sfx_stop();
    if (n == 0)
        orbit_enter_planet(planet);
    *encounter_flag_ptr() = 0;
    for (i = 0; i < fleet_max; i++) {
        g = &fleet_array[i];
        if (!g->flags.b.used || g->flags.b.orbiting || !g->flags.b.at_planet)
            continue;
        if (!planet_same_system(g->planet, planet))
            continue;
        switch ((unsigned char)g->side) {
        case 0:
            player = i;
            break;
        case 1:
            ally = i;
            break;
        case 2:
        case 9:
            enemy = i;
            break;
        default:
            break;
        }
        last = i;
        if (i != n) {
            encounter_mark(i, n);
            if (g->on_meet && g->on_meet(i, n))
                return;
            encounter_mark(n, i);
            if (f->on_meet && f->on_meet(n, i))
                return;
            if (fleet_hook_c && fleet_hook_c(n, i))
                return;
        }
        if (player >= 0 && enemy >= 0)
            break;
    }
    *encounter_fleet_ptr() = -1;
    if (f->on_arrive && f->on_arrive(n, planet))
        return;
    if (fleet_hook_d && fleet_hook_d(n, planet))
        return;
    if (n == 0 && (c = colony_find(planet)) != NULL) {
        /* the colony's own record: ../src's `struct fleet_colony` reads the byte
         * at +0x09, which in `struct colony` is the race */
        first_contact_colony(c);
        return;
    }
    if (n == 0 && last > 0) {
        if (enemy > 0)
            last = enemy;
        else if (ally > 0)
            last = ally;
        encounter_start_dialog(last);
        return;
    }
    if (planet == fleet_array[0].planet && n != 0) {
        encounter_start_dialog(n);
        return;
    }
    if (story_second_half() && player > 0 && enemy > 0)
        battle_autoresolve(player, enemy);
}

/* --- ../src/fltmeet.c: 0x2C6A0-0x2C87F ----------------------------------- */
/* Two fleets have met: both stop, a meeting at a planet pulls `a` down onto that
 * planet, the two sides' handlers and the game's meeting hook run, then the
 * encounter dialog (the player's fleet meeting someone, or someone meeting the
 * player's) or - once the plot's second half has begun - an automatic battle of
 * two hostile sides; two fleets of the same side finally merge (up to 25 ships). */
void fleet_meet(int a, int b)
{
    struct fleet *fa, *fb, *g;
    signed char sa, sb;
    int from, to, n;

    fa = fleet_get(a);
    fb = fleet_get(b);
    if (fa == NULL || fb == NULL)
        return;                         /* ../src reads the array unguarded */
    sa = fa->side;
    sb = fb->side;
    g = fb;
    fa->target = -1;
    fa->flags.b.moving = 0;
    if (fb->flags.b.at_planet) {
        fa->flags.b.at_planet = 1;
        fa->planet = fb->planet;
    }
    if (fa->side == 0 && g->side == 0) {
        g->target = -1;
        g->flags.b.moving = 0;
        if (!g->flags.b.at_planet)
            g->planet = -1;
    }
    if (!fleet_test_flag(0, 0x40))
        system_view_sfx_stop();
    if (a == 0 && fa->flags.b.at_planet)
        orbit_enter_planet(fa->planet);
    encounter_mark(b, a);
    if (g->on_meet && g->on_meet(b, a))
        return;
    encounter_mark(a, b);
    if (fa->on_meet && fa->on_meet(a, b))
        return;
    if (fleet_hook_c && fleet_hook_c(a, b))
        return;
    *encounter_fleet_ptr() = -1;
    if (fa->flags.b.at_planet) {
        if (fa->on_arrive && fa->on_arrive(a, fa->planet))
            return;
        if (fleet_hook_d && fleet_hook_d(a, fa->planet))
            return;
    }
    if (a == 0) {
        encounter_start_dialog(b);
    } else if (sa != 0 && b == 0) {
        encounter_start_dialog(a);
    } else if (story_second_half()
               && ((sa == 0 && sb == (signed char)2) || (sa == (signed char)2 && sb == 0))) {
        battle_autoresolve(a, b);
    }
    if (sa == sb) {
        /* the original's `a = b ? a : a` is a dead test kept for the shape of
         * the code: it decides nothing, the `a == 0` below does */
        n = 25;
        from = a;
        to = b;
        if (a == 0) {
            n = 25;
            from = b;
            to = a;
        }
        fleet_transfer_ships(from, to, n);
    }
}