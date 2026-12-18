/* The game's world model, portable: races, star systems, planets.
 *
 * Ported from ../src: race.c, planet.c, planname.c, planvis.c (the planet part),
 * planbnd.c, the draft wip/planwip.c (planet_ordinal_in_system) and the system
 * part of system2.c.  All of them are pure logic over tables that live in the
 * game's data object, so the only thing this file does differently is resolve
 * those tables from the image loaded out of the player's SC3.EXE.
 *
 * A pointer stored in the data object (`struct star_system.name`) holds a
 * 32-bit virtual address of the original image, not a host pointer: it goes
 * through `world_at()`, never through a cast.
 *
 * Sizes, as in the reconstruction:
 *   struct race          0x15 bytes, 29 entries   at 0x0B3640
 *   struct planet        0x2C bytes, 1028 entries at 0x0B5A90
 *   struct star_system   0x1A bytes, 132 entries  at 0x0B3AE8
 */
#ifndef SC3_GAME_WORLD_H
#define SC3_GAME_WORLD_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* The addresses of the tables in the retail image. */
#define SC3_RACE_TABLE_VA    0x000B3640u
#define SC3_RACE_KIND_TABLE_VA 0x00028668u  /* u32[0x1D]: the jump table of race_get_kind */
#define SC3_RACE_KIND_COUNT  0x1Du          /* 0x286E0 answers 0 for a race above this */
#define SC3_CURRENT_SYSTEM_VA 0x000B4850u   /* short: the system the player is in */
#define SC3_RACE_NAMES_VA    0x000B35CCu   /* 29 pointers to the race names */
#define SC3_RACE_COUNT       29
#define SC3_RACE_MET_VA      0x000B496Cu   /* short[29]: 1 = met (race_met, a GOLB field) */
#define SC3_PLANET_TABLE_VA  0x000B5A90u
#define SC3_PLANET_COUNT     1028
#define SC3_SYSTEM_TABLE_VA  0x000B3AE8u
#define SC3_SYSTEM_COUNT     132
#define SC3_PLANET_REMAP_VA  0x000C0B4Cu
#define SC3_PLANET_NAME_VA   0x000E5830u
#define SC3_PLANET_MAX_X_VA  0x000C0B40u
#define SC3_PLANET_MIN_Y_VA  0x000C0B44u
#define SC3_PLANET_MAX_Z_VA  0x000C0B48u

/* ../src/race.c */
SC3_PACK_PUSH
struct race {                       /* 0x15 bytes */
    unsigned short flags;           /* +0x00 */
    char cls;                       /* +0x02: side */
    short node;                     /* +0x03: dialog node */
    unsigned char env[4];           /* +0x05 */
    int temp_min, temp_max;         /* +0x09 */
    char pad[4];
};

/* ../src/planet.h */
struct planet {                     /* 0x2C bytes */
    short system;                   /* +0x00 */
    union {
        unsigned short w;
        struct {
            unsigned char b0 : 1;
            unsigned char explored : 1;
            unsigned char b2 : 1, b3 : 1, b4 : 1, b5 : 1, b6 : 1;
            unsigned char moon : 1;
        } b;
    } flags;                        /* +0x02 */
    char pad4[8];
    int x, y, z;                    /* +0x0C */
    unsigned char env[4];           /* +0x18 */
    char pad1c[6];
    short gx, gy;                   /* +0x22: position on the galaxy map */
    char pad26[6];
};

/* ../src/system2.c */
struct star_system {                /* 0x1A bytes */
    char *name;                     /* +0x00: a virtual address, see world_at() */
    char pad4[4];
    unsigned short flags;           /* +0x08 */
    short x, y, z;                  /* +0x0A */
    short planets;                  /* +0x10 */
    short f12;                      /* +0x12 */
    short first_planet;             /* +0x14 */
    short gx, gy;                   /* +0x16: position on the galaxy map */
};

struct planet_remap_entry {
    short from, to;
};
SC3_PACK_POP

/* The flag bits the original's bit fields stand for. */
#define SC3_PLANET_FLAG_EXPLORED 0x0002u
#define SC3_PLANET_FLAG_MOON     0x0080u

/* Resolves the tables inside the loaded image.  Returns 0 on success, -1 when a
 * table is not inside the data object. */
int  world_init(const sc3_data *data);
int  world_ready(void);

/* A virtual address inside the loaded image as a host pointer. */
void *world_at(uint32_t va);

/* ../src/race.c */
struct race *race_get(signed char r);
int  race_count(void);
char race_get_class(signed char r);
char *race_name(signed char r);
int  race_get_kind(signed char r);                  /* 0x286E0: the icon family, 0..3 */
int  race_kind_table_entry(int i);                  /* the same table, for the test */
int  race_planet_suitability(signed char r, short planet, int temp);   /* 0x28560 */
char race_test_flag(signed char r, unsigned short flag);
void race_set_flag(signed char r, unsigned short flag, char on);
short race_get_dialog_node(signed char r);          /* struct race.node at +0x03 */
void race_set_dialog_node(signed char r, short node);
/* ../src/racedlg.c: the fleets of the race's side plus its colonies' pop */
int  race_strength(signed char r);
void race_set_class(signed char r, signed char cls); /* the fleets follow the race */
void race_set_met(signed char r);                   /* ../src/sysmisc.c */
char race_is_met(signed char r);
int  race_met_count(void);
char race_met_enough(void);

/* ../src/system2.c */
struct star_system *system_get(short n);
char *system_name(short n);                 /* the name behind system_get(n)->name */
int  system_data_x(short n);
int  system_data_y(short n);
int  system_data_z(short n);
int  system_get_planet_count(short n);
int  system_get_first_planet(short n);
char system_test_flag(short n, unsigned short flag);
int  system_distance(short a, short b);   /* ../src/system2.c:119 */
/* 0x0B4850 and ../src/galmap.c:100 */
short *current_system_ptr(void);
char system_is_navigable(void);
void system_set_flag(short n, unsigned short flag, char on);
void system_mark_visited(short n);
/* ../src/system2.c:92 - a system the plot wipes: every planet of it loses its
 * colony and its dig site, every fleet in it is destroyed, and the flag 0x80
 * says "its contents were reset" (the story's three "the system is empty now"
 * events depend on it). */
void system_reset_contents(short n);

/* ../src/planet.c, planname.c, planvis.c, planbnd.c, wip/planwip.c */
struct planet *planet_get(short n);
char planet_test_flag(short n, unsigned short flag);
void planet_set_flag(short n, unsigned short flag, char on);
void planet_mark_explored(short n);
int  planet_get_system(short n);
/* ../src/planvis.c:4 - a planet the plot wipes: its colony and its dig site go,
 * and its flag 1 ("visited") is raised. */
void planet_reset_visit(short n);
short planet_prev_visible(short n);
int  planet_index_in_system(short n);
int  planet_ordinal_in_system(short n);
char planet_same_system(short a, short b);
char *planet_format_name(short n);
int  planet_get_x(short n);
short planet_remap_id(short id);
char planet_is_visited(short n);
void planet_compute_bounds(void);
int  planet_get_min_y(void);
int  planet_get_max_z(void);

/* The tables, for the self tests and for the code that follows. */
struct race *race_table(void);
struct planet *planet_table(void);
struct star_system *star_system_table(void);
int *planet_bounds(void);                   /* [max_x, min_y, max_z] */

#endif /* SC3_GAME_WORLD_H */
