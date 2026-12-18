/* The game's colonies and economy, portable.
 *
 * Ported from ../src: colony.c, colclear.c, colcreat.c, colflag.c, colhost.c,
 * colpick.c, colprod.c, colrate.c, colrate2.c, colact.c and the drafts
 * wip/colwip.c (colony_find) and wip/colwip.c (colony_create, colony_pick_action).
 *
 * A colony is a 0x50-byte record; the list grows by realloc, exactly as the
 * original does.  Every colony divides its population between 12 actions by
 * priority and runs them in one of four phase orders (colony_schedule), which is
 * what the production tick below does.
 *
 * The tables come from the data object of the player's SC3.EXE:
 *   build_table        0x0C1024, 12 x 10 bytes (max level, base, step, priority)
 *   colony_init_table  0x0C10DC, 26 x 10 bytes (planet, race, pop, a, b)
 *   colony_schedule    0x0C10AC, 4 x 12 bytes
 *   orbit_planet       0x0B4852 (short), world_time 0x0E5824, colony_time 0x0C10A8
 *
 * The UI, the fleets, the artifacts and the dig sites are not ported yet: their
 * calls go to src/game/game_hooks.c, which answers them the way a game without
 * those subsystems can (and records the totals the tests look at).
 */
#ifndef SC3_GAME_COLONY_H
#define SC3_GAME_COLONY_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_BUILD_TABLE_VA        0x000C1024u
#define SC3_COLONY_INIT_TABLE_VA  0x000C10DCu
#define SC3_COLONY_SCHEDULE_VA    0x000C10ACu
#define SC3_COLONY_COUNT_VA       0x000C10A0u
#define SC3_COLONY_TIME_VA        0x000C10A8u
#define SC3_COLONY_DT_VA          0x000E5850u
#define SC3_COLONY_PHASE_VA       0x000E5854u
#define SC3_ORBIT_PLANET_VA       0x000B4852u
#define SC3_WORLD_TIME_VA         0x000E5824u
#define SC3_WORLD_DAY_VA          0x000E5820u
#define SC3_JOIN_COST_VA          0x000B48C4u   /* int: join_cost (../src/sysmisc.c) */

#define SC3_COLONY_ACTIONS 12

SC3_PACK_PUSH
struct colony {                     /* 0x50 bytes */
    short planet;                   /* +0x00: -1 = deleted */
    short a, b;                     /* +0x02 */
    unsigned short flags;           /* +0x06 */
    signed char side;               /* +0x08 */
    signed char race;               /* +0x09 */
    signed char ship_race;          /* +0x0A */
    signed char eff;                /* +0x0B: percent */
    int growth;                     /* +0x0C: to 10000 */
    short pop;                      /* +0x10 */
    int raw;                        /* +0x12 */
    int material;                   /* +0x16 */
    int ru;                         /* +0x1A */
    signed char stored_object;      /* +0x1E: -1 = none */
    signed char building;           /* +0x1F: facility being built, -1 = none */
    unsigned char prio[SC3_COLONY_ACTIONS];   /* +0x20 */
    unsigned char level[SC3_COLONY_ACTIONS];  /* +0x2C */
    unsigned char rate[4];          /* +0x38 */
    int progress_ship;              /* +0x3C */
    int progress_store;             /* +0x40 */
    int progress_build;             /* +0x44 */
    int progress_research;          /* +0x48 */
    int research;                   /* +0x4C */
};

struct build_entry {                /* 10 bytes */
    unsigned char max;
    int base;
    int step;
    signed char prio;
};

struct colony_init {                /* 10 bytes */
    short planet;
    signed char race;
    char pad3;
    short pop;
    short a, b;
};
SC3_PACK_POP

/* Resolves the tables and the scalar globals inside the loaded image. */
int  colony_init_world(const sc3_data *data);
int  colony_world_ready(void);

/* The bound tables and state. */
struct build_entry *build_table(void);
struct colony_init *colony_init_table(void);
signed char (*colony_schedule(void))[SC3_COLONY_ACTIONS];
int  *colony_count_ptr(void);
int  *colony_time_ptr(void);
int  *colony_dt_ptr(void);
int  *colony_phase_ptr(void);
short *orbit_planet_ptr(void);
int  *world_time_ptr(void);
int  *world_day_ptr(void);                          /* 0x0E5820: the game's day counter */

extern struct colony *colony_list;      /* the growing array (host memory) */
extern int colony_count;
extern int (*colony_hook)(struct colony *c);

/* ../src/colony.c, colclear.c, colcreat.c, colflag.c, colhost.c, colpick.c,
 * colprod.c, colrate.c, colrate2.c, colact.c, wip/colwip.c */
void colony_set_hook(int (*hook)(struct colony *c));
void colonies_init_scenario(void);
void colonies_free(void);
struct colony *colony_create(short planet, signed char race, short pop);
struct colony *colony_find(short planet);
void colony_clear(short planet);
char colony_is_player_active(void);
char colony_test_flag(short planet, unsigned short flag);
void colony_set_flag(short planet, unsigned short flag, char on);
void colony_adjust_rate_all_race(signed char race, int delta);

/* ../src/sysmisc.c */
void cost_add(int n);
int  cost_get(short colony);
char can_afford(short colony);
char colonies_side5_all_flagged(void);
void colony_join_side5(short c);
void colony_set_rate_all_race(signed char race, unsigned char which, unsigned char v);
void colony_set_rate(short planet, unsigned char which, unsigned char v);
void colony_reset_priority(short planet, signed char side);
signed char colony_get_side(short planet);
signed char colony_get_race(short planet);
void colony_set_race(short planet, signed char race);
int  colony_can_host_object(short planet);
void colony_store_object(short planet, signed char object);
char colony_has_facility(short planet);
int  colony_get_production(short planet);
signed char planet_richest_owner(short sys);   /* 0x2B830 */
void colony_sub_production(short planet, int n);
void colony_add_production(short planet, int n);
void colony_collect_ru(void);
void colony_collect_research(void);
void colony_collect_stored_object(void);
int  colony_apply_rate7(short planet);
int  colony_apply_rate0(short planet);
int  colony_build_cost(struct colony *c, unsigned char k);
int  build_action_cost(unsigned char k, unsigned char level);
void colony_apportion_points(struct colony *c, int *points);
void production_advance(void);
void colony_production_tick(struct colony *c);
void colony_run_action(struct colony *c, int *points, int action);
int  colony_pick_action(struct colony *c);

#endif /* SC3_GAME_COLONY_H */
