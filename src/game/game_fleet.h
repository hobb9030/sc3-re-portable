/* The game's fleets and ships, portable.
 *
 * Ported from ../src: ship.c (the pool of 4000 ship records, add/move/split/
 * remove/walk, the tally by side, system and race), fleet.c (the 47 starting
 * fleets, three ships at every colony, a guard at every dig site, the four
 * hooks), fltcreat.c, fleetget.c, fleetdup.c, fleetspd.c, fleetstr.c,
 * fleethst.c, fltfind.c, fltside.c and the drafts wip/fleetwip.c
 * (fleet_enter_system) and wip/fltupd.c-free parts.
 *
 * A fleet is a 0x30-byte record in an array that starts at 64 entries and grows
 * by 32; ships are 8-byte records from one pool of 4000.  Positions are 16.16
 * fixed point on the galaxy map, and the galaxy coordinates themselves live in
 * the planet and system records (`gx`, `gy`), which is why this file needs the
 * world tables bound first.
 *
 * Not ported yet: the movement and meetings (fleet_set_destination,
 * fleet_update_all, fleet_arrive, fleet_meet, the encounters and the automatic
 * battle).  Their calls are in game_hooks.c until they are.
 */
#ifndef SC3_GAME_FLEET_H
#define SC3_GAME_FLEET_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "game_world.h"

#define SC3_FLEET_INIT_TABLE_VA 0x000C0ECCu
#define SC3_FLEET_INIT_COUNT    47
#define SC3_ENCOUNTER_FLEET_VA  0x000C1018u

SC3_PACK_PUSH
struct ship {                       /* 8 bytes */
    signed char type;               /* +0x00: race of the ship */
    signed char crew;               /* +0x01 */
    unsigned char b2;               /* +0x02 */
    unsigned char kind;             /* +0x03 */
    struct ship *next;              /* +0x04 */
};

union fleet_flags {
    unsigned short w;
    struct {
        unsigned char b0 : 1, b1 : 1, b2 : 1, b3 : 1, b4 : 1;
        unsigned char orbiting : 1; /* 0x0020 */
        unsigned char moving : 1;   /* 0x0040 */
        unsigned char at_planet : 1;/* 0x0080 */
        unsigned char h0 : 7;
        unsigned char used : 1;     /* 0x8000 */
    } b;
};

struct fleet {                      /* 0x30 bytes */
    short system;                   /* +0x00 */
    short planet;                   /* +0x02: -1 = in space */
    union fleet_flags flags;        /* +0x04 */
    int target;                     /* +0x06 */
    int x, y;                       /* +0x0A */
    int dx, dy;                     /* +0x12 */
    int arrive;                     /* +0x1A */
    int depart;                     /* +0x1E */
    signed char side;               /* +0x22 */
    int (*on_arrive)(int fleet, short planet);  /* +0x23 */
    int (*on_meet)(int fleet, int other);       /* +0x27 */
    unsigned char count;            /* +0x2B */
    struct ship *ships;             /* +0x2C */
};

struct fleet_init {                 /* 7 bytes */
    short planet;
    signed char race;
    int count;
};
SC3_PACK_POP

/* Bind the fleet tables inside the loaded image (after world_init). */
int  fleet_init_world(const sc3_data *data);
int  fleet_world_ready(void);

extern int fleet_max;
extern struct fleet *fleet_array;
/* The four hooks `../src/iface.c:280` installs, in the order it installs them:
 * a = 0x12850 (the player's fleet entering system 0x83), b = 0x11BC0 (a fleet
 * entering a system), c = 0x12520 (two fleets meeting), d = 0x10780 (a fleet
 * arriving at a planet).  `../src/wip/fleetwip.c` calls the first one with the
 * fleet alone; its body reads the system as a second parameter, which the
 * original gets from the register the caller happens to leave it in.  The port
 * passes the system, because that is what the hook is written to look at. */
extern char (*fleet_hook_a)(int fleet, short system);
extern void (*fleet_hook_b)(int fleet, short system);
extern int (*fleet_hook_c)(int a, int b);
extern int (*fleet_hook_d)(int fleet, short planet);
extern int ship_pool_size;
extern struct ship *ship_pool;

/* ../src/ship.c */
void ship_pool_init(void);
void ship_pool_free(void);
struct ship *ship_alloc(void);
struct ship *ship_free(struct ship *s);
void fleet_append_ship(struct fleet *f, struct ship *s);
struct ship *fleet_add_ship(int n, signed char type, int crew);
void fleet_set_ships_race(int n, signed char race);
int  fleet_split_race(int n, signed char race);
void ship_transfer(struct fleet *from, struct fleet *to, struct ship *s);
void fleet_move_ship(int from, int to, struct ship *s);
void ship_remove(int n, struct ship *s);
struct ship *fleet_ship_next(int n, struct ship *prev);
struct ship *fleet_find_ship_type3(void);
char fleet_has_ship_of_race(int n, signed char race);
unsigned char *fleet_tally_ships(void);

/* ../src/fleet.c, fltcreat.c, fleetget.c, fleetdup.c, fleetspd.c, fleetstr.c,
 * fleethst.c, fltfind.c, fltside.c, wip/fleetwip.c */
void fleets_init_scenario(void);
void fleets_shutdown(void);
/* The save loader's window on the array: a slot without the "used" test (the
 * record read into it carries its own flag), and the array taken down and back
 * up to the size the file names. */
struct fleet *fleet_slot(int n);
void fleets_free_for_load(void);
void fleets_alloc_for_load(int n);
void fleet_set_hook_a(char (*hook)(int fleet, short system));
void fleet_set_hook_b(void (*hook)(int fleet, short system));
void fleet_set_hook_c(int (*hook)(int a, int b));
void fleet_set_hook_d(int (*hook)(int fleet, short planet));
int  fleet_count(void);
int  fleet_create(short planet, signed char side);
int  fleet_get_or_create(short planet, signed char side);
int  fleet_duplicate(int n);
void fleet_clear(struct fleet *f);
void fleet_destroy(int n);
void fleet_set_handlers(int n, int (*on_arrive)(int, short), int (*on_meet)(int, int));
char fleet_enter_system(int n, short system);
int  vec_length(int x1, int y1, int x2, int y2);
void fleet_set_destination(int n, short planet);
void fleet_transfer_ships(int from, int to, int max);
void fleet_update_all(void);
/* ../src/wip/fleetwip.c and ../src/fltmeet.c: what a fleet does when it gets
 * there and when it meets another one - the arrival and meeting hooks, the
 * encounters they start and (once the plot's second half has begun) the
 * automatic battle of two hostile sides. */
void fleet_arrive(int n);
void fleet_meet(int a, int b);
int  fleet_get_speed(int n);
void fleet_hold(int n, int target);
void fleet_set_planet(int n, short planet);
struct fleet *fleet_get(int n);
char fleet_test_flag(int n, unsigned short flag);
void fleet_set_flag(int n, unsigned short flag, char on);
int  fleet_get_ship_race(int n);
int  fleet_get_side(int n);
int  fleet_no_side(void);
void fleet_set_side(int n, signed char side);
int  fleet_strength(int n);
int  fleet_count_at_system(short system, signed char side);
int  fleet_find_orbiting(short planet);
int  fleet_find_next_by_planet(short planet, int prev);
int  fleet_find_next_docked(short planet, int prev);
char fleet_hostile_present(void);

#endif /* SC3_GAME_FLEET_H */
