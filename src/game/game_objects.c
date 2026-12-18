/* The game's artifacts, resources and dig sites. */
#include "game_objects.h"

#include "game_colony.h"
#include "game_hooks.h"
#include "game_world.h"

#include <string.h>

static struct object *objects;
static struct digsite *digsites;
static int *pool;
static int *research;
static int *ru_units;
static int *dig_ticks;

int objects_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    objects = (struct object *)sc3_data_at_n(data, SC3_OBJECT_TABLE_VA,
                                             (size_t)SC3_OBJECT_COUNT * sizeof(struct object));
    digsites = (struct digsite *)sc3_data_at_n(data, SC3_DIGSITE_TABLE_VA,
                                               (size_t)SC3_DIGSITE_COUNT * sizeof(struct digsite));
    pool = (int *)sc3_data_at_n(data, SC3_RESOURCE_POOL_VA, sizeof(int));
    research = (int *)sc3_data_at_n(data, SC3_RESEARCH_VA, sizeof(int));
    ru_units = (int *)sc3_data_at_n(data, SC3_RU_AMOUNT_VA, sizeof(int));
    dig_ticks = (int *)sc3_data_at_n(data, SC3_DIGSITE_TICKS_VA, sizeof(int));
    if (objects == NULL || digsites == NULL || pool == NULL || research == NULL
            || ru_units == NULL || dig_ticks == NULL)
        return -1;
    return 0;
}

int objects_world_ready(void)
{
    return objects != NULL && digsites != NULL;
}

int *resource_pool_ptr(void)
{
    return pool;
}

int *research_points_ptr(void)
{
    return research;
}

int *ru_amount_ptr(void)
{
    return ru_units;
}

struct digsite *digsite_table(void)
{
    return digsites;
}

/* --- the per-ship-class stats --------------------------------------------
 * In the original each of these sits at the end of a ship module (chmmr3.c,
 * w4b420.c, ...) and returns a constant: the crew of the class for
 * res_dispatch, the strength for res_handler.  They are reproduced verbatim. */
static signed char stat_sub_04a3d0(unsigned char a) { return a ? 12 : 6; }
static signed char stat_sub_04afe0(unsigned char a) { (void)a; return 0x2A; }
static signed char stat_sub_04b8e0(unsigned char a) { (void)a; return 0x28; }
static signed char stat_sub_04bd00(unsigned char a) { (void)a; return 0x28; }
static signed char stat_sub_04c790(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_04cab0(unsigned char a) { (void)a; return 0x28; }
static signed char stat_sub_04d750(unsigned char a) { return a ? 0x18 : 0x14; }
static signed char stat_sub_04dbb0(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_04e740(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_04ea50(unsigned char a) { (void)a; return 0x2A; }
static signed char stat_sub_04ee70(unsigned char a) { (void)a; return 0x12; }
static signed char stat_sub_04f5c0(unsigned char a) { (void)a; return 0x2A; }
static signed char stat_sub_04fd40(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_050100(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_050530(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_051be0(unsigned char a) { return a ? 0x18 : 0x10; }
static signed char stat_sub_052510(unsigned char a) { return a ? 0x1E : 0x14; }
static signed char stat_sub_052c60(unsigned char a) { return a ? 0x10 : 8; }
static signed char stat_sub_0531f0(unsigned char a) { return a ? 8 : 4; }
static signed char stat_sub_053630(unsigned char a) { (void)a; return 0x28; }
static signed char stat_sub_053970(unsigned char a) { (void)a; return 0x1E; }
static signed char stat_sub_053de0(unsigned char a) { (void)a; return 0x2A; }
static signed char stat_sub_054770(unsigned char a) { (void)a; return 0x2A; }
static signed char stat_sub_054c60(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_055110(unsigned char a) { (void)a; return 0x14; }
static signed char stat_sub_055760(unsigned char a) { (void)a; return 10; }
static signed char stat_sub_055d60(unsigned char a) { (void)a; return 0x14; }

static int stat_sub_04a410(void) { return 1000; }
static int stat_sub_04aff0(void) { return 1000; }
static int stat_sub_04b8f0(void) { return 1000; }
static int stat_sub_04c7a0(void) { return 1000; }
static int stat_sub_04cac0(void) { return 1000; }
static int stat_sub_04d790(void) { return 1000; }
static int stat_sub_04dbc0(void) { return 1000; }
static int stat_sub_04e750(void) { return 1000; }
static int stat_sub_04ea60(void) { return 1000; }
static int stat_sub_04ee80(void) { return 1000; }
static int stat_sub_04f5d0(void) { return 1000; }
static int stat_sub_04fd50(void) { return 1000; }
static int stat_sub_050110(void) { return 1000; }
static int stat_sub_050540(void) { return 1000; }
static int stat_sub_051c20(void) { return 1000; }
static int stat_sub_052550(void) { return 1000; }
static int stat_sub_052ca0(void) { return 1000; }
static int stat_sub_053230(void) { return 1000; }
static int stat_sub_053640(void) { return 1000; }
static int stat_sub_053980(void) { return 1000; }
static int stat_sub_053df0(void) { return 1000; }
static int stat_sub_054780(void) { return 1000; }
static int stat_sub_054c70(void) { return 1000; }
static int stat_sub_055120(void) { return 1000; }
static int stat_sub_055770(void) { return 1000; }
static int stat_sub_055d70(void) { return 1000; }

/* --- ../src/objects.c ---------------------------------------------------- */
struct object *object_get(signed char o)
{
    if (o >= 0 && o < (signed char)SC3_OBJECT_COUNT)
        return &objects[o];
    return NULL;
}

int object_capacity(void)
{
    return SC3_OBJECT_COUNT;
}

void object_set_flag(signed char o, unsigned short flag, char on)
{
    struct object *p = object_get(o);

    if (p) {
        if (on)
            p->flags |= flag;
        else
            p->flags &= (unsigned short)~flag;
    }
}

char object_test_flag(signed char o, unsigned short flag)
{
    struct object *p = object_get(o);

    if (p)
        return (p->flags & flag) == flag;
    return 0;
}

void object_set_value(signed char o, int v)
{
    struct object *p = object_get(o);

    if (p)
        p->value = v;
}

signed char object_kind_of_res(signed char k)
{
    switch ((unsigned char)k) {
    case 0: return 27;
    case 1: return 28;
    case 2: return 29;
    case 3: return 30;
    case 4: return 31;
    case 5: return 32;
    case 6: return 33;
    case 7: return 34;
    case 8: return 35;
    case 9: return 36;
    case 10: return 37;
    case 12: return 38;
    case 13: return 39;
    case 14: return 40;
    case 15: return 41;
    case 17: return 42;
    case 18: return 43;
    case 19: return 44;
    case 20:
    case 21: return 45;
    case 22: return 47;
    case 23: return 48;
    case 24: return 49;
    case 25: return 50;
    case 26: return 51;
    case 27: return 52;
    case 28: return 53;
    case 11:
    case 16:
    default: return -1;
    }
}

signed char res_of_object(signed char k)
{
    switch ((unsigned char)k) {
    case 0:
    case 27: return 0;
    case 1:
    case 28: return 1;
    case 2:
    case 29: return 2;
    case 9:
    case 30:
    case 37: return 10;
    case 3:
    case 31: return 4;
    case 4:
    case 32: return 5;
    case 5:
    case 33: return 6;
    case 6:
    case 34: return 7;
    case 7:
    case 35: return 8;
    case 8:
    case 36: return 9;
    case 10:
    case 38: return 12;
    case 11:
    case 39: return 13;
    case 12:
    case 40: return 14;
    case 13:
    case 41: return 15;
    case 14: return 16;
    case 15:
    case 42: return 17;
    case 16:
    case 43: return 18;
    case 17:
    case 44: return 19;
    case 18:
    case 45: return 20;
    case 46: return 21;
    case 20:
    case 47: return 22;
    case 21:
    case 48: return 23;
    case 22:
    case 49: return 24;
    case 23:
    case 50: return 25;
    case 24:
    case 51: return 26;
    case 25:
    case 52: return 27;
    case 26:
    case 53: return 28;
    case 19:
    default: return -1;
    }
}

signed char object_of_kind(signed char k)
{
    switch ((unsigned char)k) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 2;
    case 3:
    case 10: return 9;
    case 4: return 3;
    case 5: return 4;
    case 6: return 5;
    case 7: return 6;
    case 8: return 7;
    case 9: return 8;
    case 12: return 10;
    case 13: return 11;
    case 14: return 12;
    case 15: return 13;
    case 17: return 15;
    case 18: return 16;
    case 19: return 17;
    case 20: return 18;
    case 22: return 20;
    case 23: return 21;
    case 24: return 22;
    case 25: return 23;
    case 26: return 24;
    case 27: return 25;
    case 28: return 26;
    case 11:
    case 16:
    case 21:
    default: return -1;
    }
}

char res_object_available(unsigned char k)
{
    signed char o;

    o = -1;
    switch (k) {
    case 1: o = 102; break;
    case 2: o = 103; break;
    case 5: o = 104; break;
    case 6: o = 105; break;
    case 7: o = 106; break;
    case 8: o = 107; break;
    case 9: o = 108; break;
    case 10: o = 109; break;
    case 12: o = 110; break;
    case 14: o = 111; break;
    case 15: o = 112; break;
    case 17: o = 113; break;
    case 18: o = 114; break;
    case 19: o = 115; break;
    case 22: o = 116; break;
    case 23: o = 117; break;
    case 24: o = 118; break;
    case 25: o = 119; break;
    case 26: o = 120; break;
    case 27: o = 121; break;
    case 28: o = 122; break;
    case 0:
    case 3:
    case 4:
    case 11:
    case 13:
    case 16:
    case 20:
    case 21:
    default: break;
    }
    if (o != (signed char)-1)
        return object_is_absent(o) && object_test_flag(o, 0x20);
    return 0;
}

char res_dispatch(unsigned char k, unsigned char arg)
{
    switch (k) {
    case 0: return (char)stat_sub_04a3d0(arg);
    case 1: return (char)stat_sub_04afe0(arg);
    case 2: return (char)stat_sub_04b8e0(arg);
    case 3: return (char)stat_sub_04bd00(arg);
    case 4: return (char)stat_sub_04c790(arg);
    case 5: return (char)stat_sub_04cab0(arg);
    case 6: return (char)stat_sub_04d750(arg);
    case 7: return (char)stat_sub_04dbb0(arg);
    case 8: return (char)stat_sub_04e740(arg);
    case 9: return (char)stat_sub_04ea50(arg);
    case 10: return (char)stat_sub_04ee70(arg);
    case 12: return (char)stat_sub_04f5c0(arg);
    case 13: return (char)stat_sub_04fd40(arg);
    case 14: return (char)stat_sub_050100(arg);
    case 15: return (char)stat_sub_050530(arg);
    case 17: return (char)stat_sub_051be0(arg);
    case 18: return (char)stat_sub_052510(arg);
    case 19: return (char)stat_sub_052c60(arg);
    case 20: return (char)stat_sub_0531f0(arg);
    case 21: return (char)stat_sub_053630(arg);
    case 22: return (char)stat_sub_053970(arg);
    case 23: return (char)stat_sub_053de0(arg);
    case 24: return (char)stat_sub_054770(arg);
    case 25: return (char)stat_sub_054c60(arg);
    case 26: return (char)stat_sub_055110(arg);
    case 27: return (char)stat_sub_055760(arg);
    case 28: return (char)stat_sub_055d60(arg);
    default: break;
    }
    return 0;
}

int res_handler(unsigned char k)
{
    switch (k) {
    case 0: return stat_sub_04a410();
    case 1: return stat_sub_04aff0();
    case 2: return stat_sub_04b8f0();
    case 4: return stat_sub_04c7a0();
    case 5: return stat_sub_04cac0();
    case 6: return stat_sub_04d790();
    case 7: return stat_sub_04dbc0();
    case 8: return stat_sub_04e750();
    case 9: return stat_sub_04ea60();
    case 10: return stat_sub_04ee80();
    case 12: return stat_sub_04f5d0();
    case 13: return stat_sub_04fd50();
    case 14: return stat_sub_050110();
    case 15: return stat_sub_050540();
    case 17: return stat_sub_051c20();
    case 18: return stat_sub_052550();
    case 19: return stat_sub_052ca0();
    case 20: return stat_sub_053230();
    case 21: return stat_sub_053640();
    case 22: return stat_sub_053980();
    case 23: return stat_sub_053df0();
    case 24: return stat_sub_054780();
    case 25: return stat_sub_054c70();
    case 26: return stat_sub_055120();
    case 27: return stat_sub_055770();
    case 28: return stat_sub_055d70();
    default: break;
    }
    return 0;
}

int object_value_by_compact(signed char k)
{
    return object_value(object_of_kind(k));
}

int res_value(signed char k)
{
    return object_value(object_kind_of_res(k));
}

int object_value(signed char o)
{
    if (o != (signed char)-1)
        return objects[(unsigned char)o].value;
    return 0;
}

int resource_pool_get(void)
{
    return *pool;
}

void research_points_inc(void)
{
    (*research)++;
    ui_post_event(0x4000, 3);
}

void research_points_add(int n)
{
    *research += n;
    ui_post_event(0x4000, 3);
}

void resource_pool_add(int n)
{
    *pool += n;
    ui_post_event(0x4000, 2);
}

void resource_pool_spend(int n)
{
    int v = *pool - n;

    if (v <= 0)
        v = 0;
    *pool = v;
    ui_post_event(0x4000, 2);
}

int ru_get(void)
{
    return *ru_units;
}

void ru_spend(int n)
{
    if (n > *ru_units)
        *ru_units = 0;
    else
        *ru_units -= n;
}

char object_is_absent(signed char o)
{
    struct object *p = object_get(o);

    if (p)
        return (char)(p->where == -1);
    return 0;
}

void object_consume(signed char o)
{
    struct object *p = object_get(o);

    if (p) {
        p->where = -1;
        object_set_flag(o, 4, 1);
        ui_post_event(0x4000, 4);
    }
}

void object_mark_used(signed char o)
{
    struct object *p = object_get(o);

    if (p) {
        p->where = -2;
        ui_post_event(0x4000, 4);
    }
}

void object_assign_to_planet(short planet, signed char o)
{
    if (object_get(o) && colony_can_host_object(planet)) {
        play_sfx(0xF21, 1, NULL);
        object_mark_used(o);
        colony_store_object(planet, o);
        objects[(unsigned char)o].where = planet;
    }
}

/* --- ../src/digsite.c ---------------------------------------------------- */
struct digsite *digsite_get(short n)
{
    if (n >= 0 && n < (short)SC3_DIGSITE_COUNT)
        return &digsites[n];
    return NULL;
}

int digsite_capacity(void)
{
    return SC3_DIGSITE_COUNT;
}

int digsite_find_by_planet(short planet)
{
    int i;

    for (i = 0; i < SC3_DIGSITE_COUNT; i++)
        if (planet == digsites[i].planet)
            return i;
    return -1;
}

int digsite_rate_max(void)
{
    return 20;
}

char digsite_test_flag(short n, unsigned short flag)
{
    struct digsite *p = digsite_get(n);

    if (p && (p->flags.w & flag) == flag)
        return 1;
    return 0;
}

void digsite_set_flag(short n, unsigned short flag, char on)
{
    struct digsite *p = digsite_get(n);

    if (p) {
        if (on)
            p->flags.w |= flag;
        else
            p->flags.w &= (unsigned short)~flag;
    }
}

/* --- ../src/digreset.c --------------------------------------------------- */
void digsite_special_reset(void)
{
    struct digsite *p = digsite_get((short)digsite_find_by_planet(0x156));

    if (p) {
        p->object = 0x41;
        p->needed = 1;
        p->flags.w = 0;
    }
}

/* --- ../src/digbegin.c --------------------------------------------------- */
void digsite_begin(short n)
{
    struct digsite *p = digsite_get(n);

    if (p && !p->flags.b.begun) {
        p->flags.b.begun = 1;
        p->progress = 0;
        planet_set_flag(p->planet, 0x20, 1);
    }
}

/* --- ../src/digsave.c ---------------------------------------------------- */
void digsite_collect(void)
{
    struct digsite *p;
    struct object_rec *o;

    p = digsite_get((short)digsite_find_by_planet(*orbit_planet_ptr()));
    if (p && p->flags.b.done && p->object != (signed char)-1) {
        object_consume(p->object);
        p->object = -1;
        p->flags.b.collected = 1;
        o = (struct object_rec *)object_get(object_of_kind(p->kind));
        if (o) {
            o->amount += (unsigned)p->amount;
            p->amount = 0;
            ui_post_event(0x4000, 0x13);
        }
        play_sfx(0xF1A, 1, NULL);
    }
}

void digsite_reset_planet(short planet)
{
    short n;

    n = (short)digsite_find_by_planet(planet);
    if (n != -1) {
        digsite_set_flag(n, 2, 0);
        digsite_set_flag(n, 4, 0);
        digsite_set_flag(n, 1, 1);
    }
}

/* --- ../src/wip/digwip.c: digsite_advance -------------------------------- */
void digsite_advance(void)
{
    struct digsite *q, *p;
    unsigned i;
    int dt, add, n;

    dt = (get_ticks() - *dig_ticks) / 1000;
    *dig_ticks = get_ticks();
    for (i = 0; i < SC3_DIGSITE_COUNT; i++) {
        q = digsite_get((short)i);
        p = q;
        if (p->flags.b.begun && !p->flags.b.done) {
            add = p->amount * dt * p->rate / 100 * 100 / 100;
            if (add <= 1)
                add = 1;
            p->progress += add;
            ui_post_event(0x4000, 0x10);
            n = q->needed;
            if (q->progress >= n) {
                q->flags.b.done = 1;
                q->progress = n;
                ui_post_event(0x4000, 0x11);
                digsite_collect();
            }
        }
    }
}
