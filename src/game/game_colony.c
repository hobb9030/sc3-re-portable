/* The game's colonies and economy. */
#include "game_colony.h"

#include "game_fleet.h"

#include "game_hooks.h"
#include "game_objects.h"
#include "game_system.h"    /* system_view_refresh_fleet_window */
#include "game_world.h"

#include <stdlib.h>
#include <string.h>

/* the growing list (the original keeps the pointer in its BSS, the port here) */
struct colony *colony_list;
int colony_count;
int (*colony_hook)(struct colony *c);

/* the tables, bound inside the loaded image */
static struct build_entry *build;
static struct colony_init *init_table;
static signed char (*schedule)[SC3_COLONY_ACTIONS];
static int *colonies_count;             /* the image's colony_count (a mirror) */
static int *colonies_time;
static int *colonies_dt;
static int *colonies_phase;
static short *orbit_planet;
static int *world_time;
static int *world_day;                 /* 0x0E5820: the day the event queue counts */
static int *join_cost;                 /* 0x0B48C4: what joining race 5 costs (below) */

int colony_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    build = (struct build_entry *)sc3_data_at_n(data, SC3_BUILD_TABLE_VA,
                                                (size_t)SC3_COLONY_ACTIONS * sizeof(struct build_entry));
    init_table = (struct colony_init *)sc3_data_at_n(data, SC3_COLONY_INIT_TABLE_VA,
                                                    26 * sizeof(struct colony_init));
    schedule = (signed char (*)[SC3_COLONY_ACTIONS])sc3_data_at_n(
        data, SC3_COLONY_SCHEDULE_VA, 4 * SC3_COLONY_ACTIONS);
    colonies_count = (int *)sc3_data_at_n(data, SC3_COLONY_COUNT_VA, sizeof(int));
    colonies_time = (int *)sc3_data_at_n(data, SC3_COLONY_TIME_VA, sizeof(int));
    colonies_dt = (int *)sc3_data_at_n(data, SC3_COLONY_DT_VA, sizeof(int));
    colonies_phase = (int *)sc3_data_at_n(data, SC3_COLONY_PHASE_VA, sizeof(int));
    orbit_planet = (short *)sc3_data_at_n(data, SC3_ORBIT_PLANET_VA, sizeof(short));
    world_time = (int *)sc3_data_at_n(data, SC3_WORLD_TIME_VA, sizeof(int));
    world_day = (int *)sc3_data_at_n(data, SC3_WORLD_DAY_VA, sizeof(int));
    join_cost = (int *)sc3_data_at_n(data, SC3_JOIN_COST_VA, sizeof(int));
    if (build == NULL || init_table == NULL || schedule == NULL || colonies_count == NULL
            || colonies_time == NULL || colonies_dt == NULL || colonies_phase == NULL
            || orbit_planet == NULL || world_time == NULL || world_day == NULL
            || join_cost == NULL)
        return -1;
    colony_count = 0;
    return 0;
}

int colony_world_ready(void)
{
    return build != NULL;
}

struct build_entry *build_table(void)
{
    return build;
}

struct colony_init *colony_init_table(void)
{
    return init_table;
}

signed char (*colony_schedule(void))[SC3_COLONY_ACTIONS]
{
    return schedule;
}

int *colony_count_ptr(void)
{
    return colonies_count;
}

int *colony_time_ptr(void)
{
    return colonies_time;
}

int *colony_dt_ptr(void)
{
    return colonies_dt;
}

int *colony_phase_ptr(void)
{
    return colonies_phase;
}

short *orbit_planet_ptr(void)
{
    return orbit_planet;
}

int *world_time_ptr(void)
{
    return world_time;
}

/* 0x0E5820: the game's day counter, which the event queue compares against. */
int *world_day_ptr(void)
{
    return world_day;
}

/* --- ../src/wip/colwip.c ------------------------------------------------- */
struct colony *colony_find(short planet)
{
    int i;
    struct colony *c;

    if (planet >= 0)
        for (i = 0; i < colony_count; i++)
            if (planet == colony_list[i].planet) {
                c = &colony_list[i];
                goto done;
            }
    c = NULL;
done:
    return c;
}

/* --- ../src/colcreat.c --------------------------------------------------- */
void colonies_free(void)
{
    if (colony_list) {
        free(colony_list);
        colony_list = NULL;
        colony_count = 0;
        *colonies_count = 0;
    }
}

struct colony *colony_create(short planet, signed char race, short pop)
{
    struct colony *c;
    int i;
    int off;

    if (++colony_count == 1)
        colony_list = (struct colony *)malloc(sizeof(struct colony));
    else
        colony_list = (struct colony *)realloc(colony_list,
                                              (size_t)colony_count * sizeof(struct colony));
    c = &colony_list[colony_count - 1];
    memset(c, 0, sizeof(struct colony));
    c->rate[3] = 100;
    c->rate[1] = 100;
    c->rate[0] = 100;
    c->rate[2] = 100;
    c->progress_ship = 0;
    c->progress_store = 0;
    c->progress_build = 0;
    c->progress_research = 0;
    c->eff = 100;
    c->ship_race = race;
    c->a = (short)(sub_06171c() % 550 + 24);
    c->b = (short)(sub_06171c() % 192 + 264);
    c->material = 0;
    c->ru = 0;
    c->building = 3;
    c->raw = 0;
    c->research = 0;
    c->race = race;
    c->side = race_get_class(race);
    c->stored_object = -1;
    c->pop = pop;
    c->planet = planet;
    off = 0;
    for (i = 0; i < SC3_COLONY_ACTIONS; i++) {
        switch (i) {
        case 0:
        case 2:
        case 5:
        case 8:
            c->level[i] = 1;
            break;
        default:
            c->level[i] = 0;
            break;
        }
        c->prio[i] = *(&build[0].prio + off);
        off += (int)sizeof(struct build_entry);
    }
    planet_set_flag(planet, 0x10, 1);
    *colonies_count = colony_count;
    return c;
}

/* --- ../src/colony.c ----------------------------------------------------- */
void colony_set_hook(int (*hook)(struct colony *c))
{
    colony_hook = hook;
}

void colonies_init_scenario(void)
{
    unsigned i;
    struct colony *c;
    struct race *r;
    struct planet *p;

    colony_count = 0;
    for (i = 0; i < 26; i++) {
        c = colony_create(init_table[i].planet, init_table[i].race, init_table[i].pop);
        c->a = init_table[i].a;
        c->b = init_table[i].b;
        if (init_table[i].planet == 0x1CD)
            c->level[3] = 1;
        if (init_table[i].pop > 0x78)
            c->level[0] = 2;
        r = race_get(init_table[i].race);
        p = planet_get(init_table[i].planet);
        if (r != NULL && p != NULL) {
            /* The original reads the race entry through its own view of it and
             * writes three ints into the planet record: env[0..3] at +5, the
             * temperature pair at +9 and +0x0D. */
            int r5;
            int r9;
            int rd;

            memcpy(&r5, (const char *)r + 5, 4);
            memcpy(&r9, (const char *)r + 9, 4);
            memcpy(&rd, (const char *)r + 13, 4);
            p->y = r9;
            p->z = rd;
            memcpy(p->env, &r5, 4);
        }
    }
    planet_set_flag(0x147, 0x800, 1);
    planet_set_flag(0x1A2, 0x800, 1);
    planet_set_flag(0x389, 0x800, 1);
}

/* --- ../src/colclear.c --------------------------------------------------- */
void colony_clear(short planet)
{
    struct colony *c = colony_find(planet);

    if (c) {
        c->planet = -1;
        c->race = -1;
        planet_set_flag(planet, 0x10, 0);
    }
}

/* --- ../src/colflag.c ---------------------------------------------------- */
char colony_is_player_active(void)
{
    struct colony *c = colony_find(*orbit_planet);

    if (c && c->side == 0 && c->rate[0] > 0)
        return 1;
    return 0;
}

char colony_test_flag(short planet, unsigned short flag)
{
    struct colony *c = colony_find(planet);

    if (c && (c->flags & flag))
        return 1;
    return 0;
}

void colony_set_flag(short planet, unsigned short flag, char on)
{
    struct colony *c = colony_find(planet);

    if (c) {
        if (on)
            c->flags |= flag;
        else
            c->flags &= (unsigned short)~flag;
    }
}

/* --- ../src/colrate.c ---------------------------------------------------- */
void colony_reset_priority(short planet, signed char side)
{
    struct colony *c = colony_find(planet);
    unsigned i;

    if (c) {
        c->side = side;
        for (i = 0; i < SC3_COLONY_ACTIONS; i++)
            c->prio[i] = (unsigned char)build[i].prio;
    }
}

signed char colony_get_side(short planet)
{
    struct colony *c = colony_find(planet);

    if (!c)
        return -1;
    return c->side;
}

signed char colony_get_race(short planet)
{
    struct colony *c = colony_find(planet);

    if (!c)
        return -1;
    return c->race;
}

void colony_set_race(short planet, signed char race)
{
    struct colony *c = colony_find(planet);

    if (c) {
        c->race = race;
        c->ship_race = race;
    }
}

/* --- ../src/colrate2.c --------------------------------------------------- */
void colony_adjust_rate_all_race(signed char race, int delta)
{
    int i;
    struct colony *c;

    for (i = 0; colony_count > i; i++) {
        if (colony_list[i].race == race) {
            c = colony_find(colony_list[i].planet);
            if (c)
                colony_set_rate(colony_list[i].planet, 0, (unsigned char)(c->rate[0] + delta));
        }
    }
}

void colony_set_rate_all_race(signed char race, unsigned char which, unsigned char v)
{
    int i;

    for (i = 0; i < colony_count; i++)
        if (colony_list[i].race == race)
            colony_set_rate(colony_list[i].planet, which, v);
}

void colony_set_rate(short planet, unsigned char which, unsigned char v)
{
    struct colony *c = colony_find(planet);

    if (c) {
        switch (which) {
        case 0:
            c->rate[0] = v;
            break;
        case 3:
            c->rate[3] = v;
            break;
        case 1:
            c->rate[1] = v;
            break;
        case 2:
            c->rate[2] = v;
            break;
        }
    }
}

/* --- ../src/colhost.c ---------------------------------------------------- */
int colony_can_host_object(short planet)
{
    struct colony *c;

    if ((c = colony_find(planet)) != NULL) {
        if (c->side == 0 && c->level[9] > 0 && c->stored_object == (signed char)-1)
            return 1;
        return 0;
    }
    return 0;
}

/* --- ../src/colprod.c ---------------------------------------------------- */
void colony_store_object(short planet, signed char object)
{
    struct colony *c = colony_find(planet);

    if (c) {
        c->progress_store = 0;
        c->stored_object = object;
    }
}

char colony_has_facility(short planet)
{
    struct colony *c = colony_find(planet);

    if (c && c->side == 0 && c->level[11] > 0)
        return 1;
    return 0;
}

int colony_get_production(short planet)
{
    struct colony *c = colony_find(planet);

    if (c)
        return c->ru;
    return 0;
}

void colony_sub_production(short planet, int n)
{
    struct colony *c = colony_find(planet);

    if (c)
        c->ru -= n;
}

void colony_add_production(short planet, int n)
{
    struct colony *c = colony_find(planet);

    if (c)
        c->ru += n;
}

void colony_collect_ru(void)
{
    struct colony *c = colony_find(*orbit_planet);

    if (c && c->side == 0 && c->ru > 0) {
        resource_pool_add(c->ru);
        c->ru = 0;
    }
}

void colony_collect_research(void)
{
    struct colony *c = colony_find(*orbit_planet);

    if (c && c->side == 0 && c->research > 0) {
        research_points_add(c->research);
        c->research = 0;
        play_sfx(0xF1A, 1, NULL);
    }
}

void colony_collect_stored_object(void)
{
    struct colony *c = colony_find(*orbit_planet);

    if (c && c->side == 0 && c->stored_object != (signed char)-1
            && object_test_flag(c->stored_object, 0x20)) {
        object_consume(c->stored_object);
        c->stored_object = -1;
        play_sfx(0xF1A, 1, NULL);
    }
}

int colony_apply_rate7(short planet)
{
    struct colony *c = colony_find(planet);

    if (c)
        return build_action_cost(7, c->level[7]);
    return 0;
}

int colony_apply_rate0(short planet)
{
    struct colony *c = colony_find(planet);

    if (c)
        return build_action_cost(0, c->level[0]);
    return 0;
}

int colony_build_cost(struct colony *c, unsigned char k)
{
    if ((k == 2 && c->building == -1) || (k == 9 && c->stored_object == (signed char)-1))
        return 0;
    return build_action_cost(k, c->level[k]);
}

int build_action_cost(unsigned char k, unsigned char level)
{
    if (level == 0 && k != 4 && k != 7)
        return 0;
    return build[k].base + (int)level * build[k].step;
}

void colony_apportion_points(struct colony *c, int *points)
{
    int i, total, excess, sum2, cost, v;

    total = 0;
    sum2 = 0;
    for (i = 0; i < SC3_COLONY_ACTIONS; i++)
        total += c->prio[i];
    if (total == 0)
        total = 1;
    excess = 0;
    for (i = 0; i < SC3_COLONY_ACTIONS; i++) {
        cost = colony_build_cost(c, (unsigned char)i);
        v = c->pop * c->prio[i] / total;
        if (v > cost) {
            excess += v - cost;
            points[i] = cost;
        } else {
            points[i] = v;
        }
    }
    for (i = 0; i < SC3_COLONY_ACTIONS; i++)
        if (colony_build_cost(c, (unsigned char)i) > points[i])
            sum2 += c->prio[i];
    if (sum2 == 0)
        sum2 = 1;
    if (excess > 0) {
        for (i = 0; i < SC3_COLONY_ACTIONS; i++) {
            cost = colony_build_cost(c, (unsigned char)i);
            if (cost > points[i]) {
                v = c->prio[i] * excess / sum2 + points[i];
                if (v > cost)
                    points[i] = cost;
                else
                    points[i] = v;
            }
        }
    }
}

void production_advance(void)
{
    int i;

    *colonies_dt = (*world_time - *colonies_time) * 100 / 1500;
    *colonies_time = *world_time;
    for (i = 0; i < colony_count; i++)
        if (colony_list[i].planet != -1)
            colony_production_tick(&colony_list[i]);
    (*colonies_phase)++;
    *colonies_phase %= 4;
}

/* --- ../src/colpick.c ---------------------------------------------------- */
int colony_pick_action(struct colony *c)
{
    int lvl, max, i, best, bp, n;

    lvl = c->level[0];
    max = build[0].max;
    n = colony_build_cost(c, 0);
    if (c->pop > n * 3 / 4 && lvl < max)
        return 0;
    lvl = c->level[7];
    max = build[7].max;
    if (colony_build_cost(c, 7) * 3 / 4 < c->material && lvl < max)
        return 7;
    max = build[4].max;
    lvl = c->level[4];
    if (colony_build_cost(c, 4) * 3 / 4 < c->ru && lvl < max)
        return 4;
    best = -1;
    bp = 0;
    /* The original walks 13 entries; prio[12] is level[0] and build[12] is the
     * byte right after the table, so this quirk is kept as it is. */
    for (i = 0; i <= SC3_COLONY_ACTIONS; i++)
        if (c->level[i] < build[i].max && c->prio[i] > bp) {
            bp = c->prio[i];
            best = i;
        }
    return best;
}

/* --- ../src/colact.c ----------------------------------------------------- */
void colony_production_tick(struct colony *c)
{
    int points[SC3_COLONY_ACTIONS];
    int i, cap;

    colony_apportion_points(c, points);
    for (i = 0; i < SC3_COLONY_ACTIONS; i++)
        colony_run_action(c, points, schedule[*colonies_phase][i]);
    c->growth += *colonies_dt;
    if (c->growth > 10000) {
        if ((unsigned)melee_rand(0) / 330 < (unsigned)(c->rate[0] * 5 / 100)) {
            c->growth = 0;
            cap = colony_build_cost(c, 0);
            c->pop++;
            if (c->pop > cap)
                c->pop = (short)cap;
        }
    }
}

void colony_run_action(struct colony *c, int *points, int action)
{
    int v, crew, f, b;

    switch (action) {
    case 5:
        v = points[5] * 8 * *colonies_dt / 100 * c->eff / 100 * c->rate[0] / 100
            * planet_get_x(c->planet) / 0x4000;
        c->raw += v;
        if (c->raw > 100000)
            c->raw = 100000;
        break;
    case 8:
        v = points[8] * 8 * c->eff / 100 * c->rate[0] / 100 * *colonies_dt / 100;
        if (v > c->raw)
            v = c->raw;
        c->raw -= v;
        c->material += v;
        v = colony_build_cost(c, 7);
        if (c->material > v)
            c->material = v;
        break;
    case 3:
        if (c->level[3] == 0)
            break;
        v = points[3] * 8 * c->eff / 100 * c->rate[0] / 100 * *colonies_dt / 100;
        if (v > c->raw)
            v = c->raw;
        c->raw -= v;
        c->ru += v / 30;
        if (*orbit_planet == c->planet) {
            colony_collect_ru();
        } else {
            v = colony_build_cost(c, 4);
            if (c->ru > v)
                c->ru = v;
        }
        break;
    case 2:
        if (c->building == -1)
            break;
        v = points[2] * 6 * c->eff / 100 * c->rate[0] / 100 * c->rate[1] / 100
            * *colonies_dt / 100;
        if (v > c->material)
            v = c->material;
        c->material -= v;
        c->progress_build += v * 5;
        if (c->progress_build <= 100000)
            break;
        c->progress_build = 0;
        b = c->building;
        if (c->level[b] < build[b].max) {
            switch (c->building) {
            case 2:
                c->level[1]++;
                c->level[2] = c->level[1];
                break;
            case 11:
                if (c->level[10] == 0)
                    ui_post_event(0x4000, 8);
                c->level[10]++;
                c->level[11] = c->level[10];
                break;
            default:
                c->level[c->building]++;
                break;
            }
            if (c->planet == *orbit_planet && interface_is_mode(4))
                ui_post_event(0x40, c->building);
        }
        c->building = (signed char)colony_pick_action(c);
        break;
    case 6:
        v = points[6] * 7 * c->eff / 100 * c->rate[0] / 100 * *colonies_dt / 100;
        if (v > c->material)
            v = c->material;
        c->material -= v;
        c->progress_research += v * 5;
        if (c->progress_research <= 100000)
            break;
        c->progress_research = 0;
        c->research++;
        if (c->planet == *orbit_planet)
            colony_collect_research();
        break;
    case 11:
        if (c->level[11] == 0)
            break;
        if (c->progress_ship < 100000) {
            v = points[11] * 15 * c->eff / 100 * c->rate[0] / 100 * c->rate[3] / 100
                * *colonies_dt / 100;
            if (v > c->material)
                v = c->material;
            c->material -= v;
            c->progress_ship += v / 5;
        }
        if (c->progress_ship < 100000)
            break;
        c->progress_ship = 100000;
        crew = res_dispatch(c->ship_race, 0);
        if (c->ship_race == (signed char)0x17)
            crew /= 2;
        if (crew >= c->pop / 2)
            break;
        c->progress_ship = 0;
        if (colony_hook && colony_hook(c))
            break;
        f = fleet_get_or_create(c->planet, c->side);
        c->pop = (short)(c->pop - crew / 2);
        if (c->planet == *orbit_planet)
            play_sfx(0xF1B, 1, NULL);
        fleet_add_ship(f, c->ship_race, crew);
        system_view_refresh_fleet_window(f);
        break;
    case 9:
        if (c->stored_object == (signed char)-1)
            break;
        if (c->progress_store >= 100000)
            break;
        v = points[9] * 10 * c->eff / 100 * c->rate[0] / 100 * c->rate[2] / 100
            * *colonies_dt / 100;
        if (v > c->material)
            v = c->material;
        c->material -= v;
        c->progress_store += v * 10;
        if (c->progress_store < 100000)
            break;
        c->progress_store = 100000;
        object_set_flag(c->stored_object, 0x20, 1);
        if (c->planet == *orbit_planet)
            colony_collect_stored_object();
        break;
    default:
        break;
    }
}

/* --- ../src/sysmisc.c: joining a colony to the side of race 5 ---------------
 * `join_cost` is the image's int at 0x0B48C4 (10000 in SC3.EXE and RESTART.DAT),
 * one of the GOLB fields a save keeps (../src/clock.c:72-84).  The port used to
 * keep a private counter that started at 0 and was neither saved nor loaded.
 * `colony_join_side5`'s fleet loop needs the current system and is left out with
 * a note. */
void cost_add(int n)
{
    if (join_cost != NULL)
        *join_cost += n;
}

int cost_get(short colony)
{
    (void)colony;
    return join_cost != NULL ? *join_cost : 0;
}

char can_afford(short colony)
{
    return (char)(ru_get() >= cost_get(colony));
}

/* ../src/sysmisc.c: whether every colony of race 5 has the "joined" flag. */
char colonies_side5_all_flagged(void)
{
    short c;
    char r;

    for (c = 0; c < (short)0x404; c++)
        if (colony_get_race(c) == (signed char)5 && (r = colony_test_flag(c, 1)) == 0)
            return r;
    return 1;
}

/* ../src/sysmisc.c: the colony joins the side of race 5 - the ships of the race
 * in the current system change side too, which the port cannot do yet. */
void colony_join_side5(short c)
{
    if (colony_get_race(c) != (signed char)5)
        return;
    ru_spend(cost_get(c));
    colony_reset_priority(c, 0);
    colony_set_flag(c, 1, 1);
    cost_add(5000);
}
/* 0x2B830 (../src/names_world.csv: a planet query that walks the colonies of a
 * system): the side of the colony with the most resource units there, or 0xFF
 * when the system has none.  The story's raid looks a system up with it. */
signed char planet_richest_owner(short sys)
{
    int best = -1;
    signed char owner = (signed char)-1;
    int p = system_get_first_planet(sys);
    int n = system_get_planet_count(sys);
    struct colony *c;

    for (; n > 0; n--, p++) {
        c = colony_find((short)p);
        if (c != NULL && best < c->ru) {
            best = c->ru;
            owner = c->side;
        }
    }
    return owner;
}