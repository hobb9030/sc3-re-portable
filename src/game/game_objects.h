/* The game's artifacts, resources and dig sites, portable.
 *
 * Ported from ../src: objects.c (the table of 123 objects, the kind maps, the
 * resource pool, research points, resource units, consume/mark/assign), the 53
 * per-ship-class stat functions that `res_dispatch`/`res_handler` dispatch to
 * (they are constants: a crew and a cost per ship class, spread over the melee
 * modules in the original), digsite.c, digreset.c, digbegin.c, digsave.c and the
 * drafts wip/digwip.c (digsite_advance) and wip/sprseq-free parts.
 *
 * Tables bound inside the loaded image:
 *   object_table     0x0B49C0, 123 x 0x22
 *   resource_pool    0x0B535A (int), research_points 0x0B50F6, ru_amount 0x0B5338
 *   digsite_table    0x0B3360, 28 x 0x16, digsite_ticks 0x0B35C8
 */
#ifndef SC3_GAME_OBJECTS_H
#define SC3_GAME_OBJECTS_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_OBJECT_TABLE_VA   0x000B49C0u
#define SC3_OBJECT_COUNT      123
#define SC3_RESOURCE_POOL_VA  0x000B535Au
#define SC3_RESEARCH_VA       0x000B50F6u
#define SC3_RU_AMOUNT_VA      0x000B5338u
#define SC3_DIGSITE_TABLE_VA  0x000B3360u
#define SC3_DIGSITE_COUNT     28
#define SC3_DIGSITE_TICKS_VA  0x000B35C8u

SC3_PACK_PUSH
struct object {                     /* 0x22 bytes */
    short where;                    /* +0x00: planet, -1 absent, -2 used */
    int value;                      /* +0x02 */
    char pad6[2];
    unsigned short flags;           /* +0x08 */
    unsigned amount;                /* +0x0A */
    char pade[0x14];
};

struct object_rec {
    char pad[10];
    unsigned amount;                /* +0x0A */
};

struct digsite {                    /* 0x16 bytes */
    short planet;                   /* +0x00 */
    char pad2[4];
    signed char object;             /* +0x06: -1 = taken */
    int needed;                     /* +0x07 */
    union {
        unsigned short w;
        struct dig_bits {
            unsigned char collected : 1;
            unsigned char begun : 1;
            unsigned char done : 1;
        } b;
    } flags;                        /* +0x0B */
    int progress;                   /* +0x0D */
    unsigned char rate;             /* +0x11 */
    signed char kind;               /* +0x12 */
    char f13;
    short amount;                   /* +0x14 */
};
SC3_PACK_POP

int  objects_init_world(const sc3_data *data);
int  objects_world_ready(void);

extern int *resource_pool_ptr(void);
extern int *research_points_ptr(void);
extern int *ru_amount_ptr(void);
extern struct digsite *digsite_table(void);

/* ../src/objects.c */
struct object *object_get(signed char o);
int  object_capacity(void);
void object_set_flag(signed char o, unsigned short flag, char on);
char object_test_flag(signed char o, unsigned short flag);
void object_set_value(signed char o, int v);
signed char object_kind_of_res(signed char k);
signed char res_of_object(signed char k);
signed char object_of_kind(signed char k);
char res_object_available(unsigned char k);
char res_dispatch(unsigned char k, unsigned char arg);
int  res_handler(unsigned char k);
int  object_value_by_compact(signed char k);
int  res_value(signed char k);
int  object_value(signed char o);
int  resource_pool_get(void);
void research_points_inc(void);
void research_points_add(int n);
void resource_pool_add(int n);
void resource_pool_spend(int n);
int  ru_get(void);
void ru_spend(int n);
char object_is_absent(signed char o);
void object_consume(signed char o);
void object_mark_used(signed char o);
void object_assign_to_planet(short planet, signed char o);

/* ../src/digsite.c, digreset.c, digbegin.c, digsave.c, wip/digwip.c */
struct digsite *digsite_get(short n);
int  digsite_capacity(void);
int  digsite_find_by_planet(short planet);
int  digsite_rate_max(void);
char digsite_test_flag(short n, unsigned short flag);
void digsite_set_flag(short n, unsigned short flag, char on);
void digsite_special_reset(void);
void digsite_collect(void);
void digsite_reset_planet(short planet);
void digsite_begin(short n);
void digsite_advance(void);

#endif /* SC3_GAME_OBJECTS_H */
