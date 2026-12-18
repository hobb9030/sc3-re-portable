/* The game's world model: races, star systems, planets. */
#include "game_world.h"

#include "game_colony.h"
#include "game_fleet.h"
#include "game_hooks.h"
#include "game_objects.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const sc3_data *image;

static struct race        *races;
static struct planet      *planets;
static struct star_system *systems;
static struct planet_remap_entry *remap;
static char               *name_buf;
static int                *bounds;          /* [0] max_x, [1] min_y, [2] max_z */
static short              *current_system;  /* 0x0B4850: the system the player is in */
/* 0x0B496C: `race_met`, short[29] (../src/sysmisc.c).  It is one of the GOLB
 * fields a save keeps (../src/clock.c:72-84 over the table at 0x28AFC), so it is
 * the image's array: a private copy was neither saved nor loaded, and New Game
 * did not get RESTART.DAT's values either. */
static short              *race_met_table;

int world_init(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    image = data;
    races = (struct race *)sc3_data_at_n(data, SC3_RACE_TABLE_VA,
                                        (size_t)SC3_RACE_COUNT * sizeof(struct race));
    planets = (struct planet *)sc3_data_at_n(data, SC3_PLANET_TABLE_VA,
                                            (size_t)SC3_PLANET_COUNT * sizeof(struct planet));
    systems = (struct star_system *)sc3_data_at_n(data, SC3_SYSTEM_TABLE_VA,
                                                 (size_t)SC3_SYSTEM_COUNT * sizeof(struct star_system));
    remap = (struct planet_remap_entry *)sc3_data_at_n(data, SC3_PLANET_REMAP_VA, 7 * 4);
    name_buf = (char *)sc3_data_at_n(data, SC3_PLANET_NAME_VA, 64);
    bounds = (int *)sc3_data_at_n(data, SC3_PLANET_MAX_X_VA, 3 * sizeof(int));
    current_system = (short *)sc3_data_at_n(data, SC3_CURRENT_SYSTEM_VA, sizeof(short));
    race_met_table = (short *)sc3_data_at_n(data, SC3_RACE_MET_VA,
                                            (size_t)SC3_RACE_COUNT * sizeof(short));
    if (races == NULL || planets == NULL || systems == NULL || remap == NULL
            || name_buf == NULL || bounds == NULL || current_system == NULL
            || race_met_table == NULL)
        return -1;
    return 0;
}

int world_ready(void)
{
    return races != NULL && planets != NULL && systems != NULL;
}

void *world_at(uint32_t va)
{
    if (image == NULL)
        return NULL;
    return sc3_data_at(image, va);
}

struct race *race_table(void)
{
    return races;
}

struct planet *planet_table(void)
{
    return planets;
}

struct star_system *star_system_table(void)
{
    return systems;
}

int *planet_bounds(void)
{
    return bounds;
}

/* --- ../src/race.c ------------------------------------------------------- */
struct race *race_get(signed char r)
{
    if (r >= 0 && r < (signed char)SC3_RACE_COUNT)
        return &races[r];
    return NULL;
}

int race_count(void)
{
    return SC3_RACE_COUNT;
}

char race_get_class(signed char r)
{
    struct race *p = race_get(r);

    if (p)
        return p->cls;
    return 1;
}

/* 0x286E0: the kind of a race (0..3) - its icon family (the colony's facility
 * set, the dig site's and the orbit view's icons).
 *
 * The original is a dispatch, not a field read: `cmp al, 0x1C / ja -> 0`, then
 * `jmp dword ptr [eax*4 + 0x28668]` into four stubs that return 3, 1, 2 and 0
 * (`Tools/rebuild/disasm.py 286E0`).  The 0x1D dwords at 0x28668 are therefore
 * the whole function, and `race_kind_of_table` below is that table.
 *
 * This body used to read the first byte of `race->env` - a field of the race
 * record that has nothing to do with the icon family - and the damage was a
 * picture id, not a wrong icon: race 10 (Human) came out as kind **7**, the
 * colony screen indexes its "nothing stored" pictures with
 * `store_none[race_get_kind(race)]` (`../src/colview2.c:197`), kind 7 reads two
 * dwords past that four-dword table (0x0B03D8) and lands on a **0** - picture
 * id 0, which is `STAR000.PIC` record 0, the main menu's 640x480 background.
 * Loading it through the picture cache then put *that* picture's 768-byte
 * palette back into `palette_lut` (the cache saves the palette a picture brought
 * and restores it on every hit), so the colony screen was presented with the
 * main menu's palette: the surface, the buildings and the sliders all drew with
 * the right indices and the wrong colours.  The kind also picks the facility
 * icon set, so the buildings were the wrong race family's as well. */
static const unsigned char race_kind_of_table[SC3_RACE_KIND_COUNT] = {
    0, 3, 1, 2, 0, 1, 2, 3, 0, 1, 2, 0, 3, 1, 2, 3,
    3, 3, 3, 0, 1, 1, 2, 0, 3, 1, 2, 3, 3
};

int race_get_kind(signed char r)
{
    if ((unsigned char)r > (unsigned char)(SC3_RACE_KIND_COUNT - 1))
        return 0;
    return (int)race_kind_of_table[(unsigned char)r];
}

/* the table the image holds, as the test reads it (`test_colony_view` compares
 * it with the body above, entry by entry) */
int race_kind_table_entry(int i)
{
    if (i < 0 || i >= (int)SC3_RACE_KIND_COUNT)
        return -1;
    return (int)race_kind_of_table[i];
}

/* 0x28560: how well race `r` fits a planet sampled at surface temperature
 * `temp`.
 *
 * The race record carries a four-byte environment vector at +0x05 and a
 * temperature band (+0x09 the minimum, +0x0D the maximum); the *planet* carries
 * the four bytes it is being sampled against at +0x18..+0x1B.  The answer is the
 * worst of the four env distances or six times the temperature overshoot,
 * whichever is larger, mapped onto 0..100 by `(0x100 - t) * 100 / 256` - so a
 * perfect fit is 100 and a hopeless one is 0.  That last 256 (rather than the
 * obvious 100) is the original's, and it is what makes the orbit view's bars
 * land on its three colour bands: `<= 0x21`, `<= 0x43`, else. */
int race_planet_suitability(signed char r, short planet, int temp)
{
    struct race *rc = race_get(r);
    struct planet *p = planet_get(planet);
    int d[4];
    int worst;
    int t;
    int i;

    if (rc == NULL || p == NULL)
        return 0;
    for (i = 0; i < 4; i++) {
        d[i] = (int)p->env[i] - (int)rc->env[i];
        if (d[i] < 0)
            d[i] = -d[i];
    }
    worst = d[0];
    for (i = 1; i < 4; i++)
        if (worst < d[i])
            worst = d[i];
    if (temp < rc->temp_min)
        t = rc->temp_min - temp;
    else if (rc->temp_max < temp)
        t = temp - rc->temp_max;
    else
        t = 0;
    t = t * 6;
    if (t > 0x100)
        t = 0x100;
    if (t < worst)
        t = worst;
    return ((0x100 - t) * 100) / 256;
}

/* The name of a race, from the table of pointers at 0x0B35CC (the labels of the
 * system screen ask for it: "<race> Colony" for an unnamed planet).  The names
 * are strings of the image, so the pointer goes through `world_at`.  Index 3 is
 * the literal "Colony" - that is what `colony+9` (the race of the colony) holds
 * for a colony of no known race. */
char *race_name(signed char r)
{
    const unsigned *table = (const unsigned *)world_at(SC3_RACE_NAMES_VA);
    uint32_t va;

    if (table == NULL || r < 0 || r >= (signed char)SC3_RACE_COUNT)
        return NULL;
    va = table[r];
    if (va == 0)
        return NULL;
    return (char *)world_at(va);
}

char race_test_flag(signed char r, unsigned short flag)
{
    if (race_get(r) && (races[r].flags & flag))
        return 1;
    return 0;
}

void race_set_flag(signed char r, unsigned short flag, char on)
{
    struct race *p = race_get(r);

    if (p) {
        if (on)
            p->flags |= flag;
        else
            p->flags &= (unsigned short)~flag;
    }
}

/* ../src/race.c has no body for these two - the dialog slots call them
 * (dlg08.c:82, dlg10.c:124, dlg22.c:80) and they read `struct race.node` at
 * +0x03, which the reconstruction names "dialog node" - so this is the field
 * accessor the slots mean. */
short race_get_dialog_node(signed char r)
{
    struct race *p = race_get(r);

    if (p)
        return p->node;
    return -1;
}

void race_set_dialog_node(signed char r, short node)
{
    struct race *p = race_get(r);

    if (p)
        p->node = node;
}

/* ../src/sysmisc.c: whether the player has met a race (a separate table of 29
 * shorts, `race_met` at 0x0B496C - bound in world_init). */
void race_set_met(signed char r)
{
    if (race_met_table != NULL && r >= 0 && r < (signed char)SC3_RACE_COUNT)
        race_met_table[r] = 1;
}

char race_is_met(signed char r)
{
    if (race_met_table != NULL && r >= 0 && r < (signed char)SC3_RACE_COUNT)
        return (char)(race_met_table[r] == 1);
    return 0;
}

/* --- ../src/race.c: a race changes class, and its fleets and colonies follow */
void race_set_class(signed char r, signed char cls)
{
    struct race *p = race_get(r);
    short c;
    int i, n;
    struct fleet *f;

    if (p == NULL)
        return;
    p->cls = cls;
    ui_post_event(0x4000, 0x13);
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f && f->side != cls) {
            n = fleet_split_race(i, r);
            if (fleet_get_ship_race(n) == r)
                fleet_set_side(n, cls);
        }
    }
    for (c = 0; c < 0x404; c++)
        if (colony_get_race(c) == r)
            colony_reset_priority(c, cls);
}

/* --- ../src/system2.c ---------------------------------------------------- */
struct star_system *system_get(short n)
{
    if (n >= 0 && n < (short)SC3_SYSTEM_COUNT)
        return &systems[n];
    return NULL;
}

char *system_name(short n)
{
    struct star_system *s = system_get(n);

    if (s == NULL)
        return NULL;
    /* The field holds a virtual address of the original image. */
    return (char *)world_at((uint32_t)(size_t)s->name);
}

int system_data_x(short n)
{
    return system_get(n) ? systems[n].x : 0;
}

int system_data_y(short n)
{
    return system_get(n) ? systems[n].y : 0;
}

int system_data_z(short n)
{
    return system_get(n) ? systems[n].z : 0;
}

int system_get_planet_count(short n)
{
    struct star_system *s = system_get(n);

    if (s)
        return s->planets;
    return 0;
}

int system_get_first_planet(short n)
{
    return system_get(n) ? systems[n].first_planet : -1;
}

char system_test_flag(short n, unsigned short flag)
{
    struct star_system *s = system_get(n);
    if (s && (s->flags & flag))
        return 1;
    return 0;
}

/* `current_system` (0x0B4850) - the system the player is in.  Its home was
 * game_fleet.c until the system screen needed it too; the variable is the world
 * model's, so it is bound here. */
short *current_system_ptr(void)
{
    return current_system;
}

/* ../src/system2.c:119 - the distance of two systems in the galaxy's units,
 * floored: the fuel range and the galaxy map's colours both use it. */
int system_distance(short a, short b)
{
    struct star_system *sa = system_get(a);
    struct star_system *sb = system_get(b);
    int dx, dy, dz;

    if (sa == NULL || sb == NULL)
        return 0;
    dx = sa->x - sb->x;
    dy = sa->y - sb->y;
    dz = sa->z - sb->z;
    return (int)floor(sqrt((double)(dx * dx + dy * dy + dz * dz)));
}

/* ../src/galmap.c:100 - the three special systems (0x80, 0x81, 0x82) cannot be
 * left: the Quadrant button dims for them and so does the system screen's first
 * button. */
char system_is_navigable(void)
{
    short sys;

    if (current_system == NULL)
        return 1;
    sys = *current_system;
    if (sys != 0x80 && sys != 0x81 && sys != 0x82)
        return 1;
    return 0;
}

void system_set_flag(short n, unsigned short flag, char on){
    struct star_system *s = system_get(n);

    if (s) {
        if (on)
            s->flags |= flag;
        else
            s->flags &= (unsigned short)~flag;
    }
}

void system_mark_visited(short n)
{
    system_set_flag(n, 4, 1);
}

/* ../src/system2.c:92.  Note where the original writes its three last fields:
 * *after* the `if (s)` block, so an out-of-range system dereferences NULL.  The
 * port keeps the writes inside the guard (a bounds check, like fleet_get's). */
void system_reset_contents(short n)
{
    struct star_system *s;
    struct fleet *f;
    short p, last;
    int i;

    s = system_get(n);
    if (s == NULL)
        return;
    p = (short)system_get_first_planet(n);
    last = (short)(p + system_get_planet_count(n));
    for (; p <= last; p++) {
        planet_reset_visit(p);
        digsite_reset_planet(p);
    }
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && n == f->system)
            fleet_destroy(i);
    }
    s->planets = 0;
    s->f12 = 0;
    system_set_flag(n, 0x80, 1);
}

/* --- ../src/planet.c ----------------------------------------------------- */
struct planet *planet_get(short n)
{
    if (n < 0 || n > (short)SC3_PLANET_COUNT)
        return NULL;
    return &planets[n];
}

char planet_test_flag(short n, unsigned short flag)
{
    struct planet *p = planet_get(n);

    if (p && (p->flags.w & flag))
        return 1;
    return 0;
}

void planet_set_flag(short n, unsigned short flag, char on)
{
    struct planet *p = planet_get(n);

    if (p) {
        if (on)
            p->flags.w |= flag;
        else
            p->flags.w &= (unsigned short)~flag;
    }
}

void planet_mark_explored(short n)
{
    planets[n].flags.w |= SC3_PLANET_FLAG_EXPLORED;
    system_mark_visited(planets[n].system);
}

int planet_get_system(short n)
{
    if (n < 0 || n >= (short)SC3_PLANET_COUNT)
        return -1;
    return planets[n].system;
}

/* ../src/planvis.c:4 - the planet the plot wipes.  `planet_get` being real is
 * the whole guard: the story calls it for a range of ids that includes moons. */
void planet_reset_visit(short n)
{
    if (planet_get(n) != NULL) {
        colony_clear(n);
        digsite_reset_planet(n);
        planet_set_flag(n, 1, 1);
    }
}

short planet_prev_visible(short n)
{
    while (n > 0) {
        if (!(planets[n].flags.w & SC3_PLANET_FLAG_MOON))
            break;
        n--;
    }
    return n;
}

int planet_get_min_y(void)
{
    return bounds[1];
}

int planet_get_max_z(void)
{
    return bounds[2];
}

/* --- ../src/planname.c --------------------------------------------------- */
int planet_index_in_system(short n)
{
    if (n < 0)
        return -1;
    return n - planet_prev_visible(n);
}

/* ../src/wip/planwip.c: the ordinal of a planet inside its system, counting the
 * planets (moons are not counted) from the system's first planet. */
int planet_ordinal_in_system(short n)
{
    short first;
    int k;

    first = (short)system_get_first_planet((short)planet_get_system(n));
    k = 0;
    for (; n >= first; n--)
        if (!(planets[n].flags.w & SC3_PLANET_FLAG_MOON))
            k++;
    return k;
}

char planet_same_system(short a, short b)
{
    if (a >= 0 && b >= 0 && planet_prev_visible(a) == planet_prev_visible(b))
        return 1;
    return 0;
}

char *planet_format_name(short n)
{
    short sys;
    int idx;
    char *sysname;

    sys = (short)planet_get_system(n);
    if (sys >= 0) {
        sysname = system_name(sys);
        if (sysname == NULL)
            sysname = (char *)"<ERROR>";
        idx = planet_index_in_system(n);
        sprintf(name_buf, "%s %d%c", sysname, planet_ordinal_in_system(n),
                idx ? idx + 0x60 : 0);
    } else {
        memcpy(name_buf, "<ERROR>", 8);
    }
    return name_buf;
}

int planet_get_x(short n)
{
    if (n < 0 || n >= (short)SC3_PLANET_COUNT)
        return 0;
    return planets[n].x;
}

short planet_remap_id(short id)
{
    int i;

    for (i = 0; 7 > i; i++)
        if (id == remap[i].from)
            return remap[i].to;
    return id;
}

char planet_is_visited(short n)
{
    return planet_test_flag(n, 0x100);
}

/* --- ../src/planbnd.c ---------------------------------------------------- */
void planet_compute_bounds(void)
{
    unsigned i;

    bounds[0] = 0;
    bounds[1] = 0;
    bounds[2] = 0;
    for (i = 0; i < SC3_PLANET_COUNT; i++) {
        bounds[0] = planets[i].x > bounds[0] ? planets[i].x : bounds[0];
        bounds[1] = planets[i].y < bounds[1] ? planets[i].y : bounds[1];
        bounds[2] = planets[i].z > bounds[2] ? planets[i].z : bounds[2];
    }
}

/* ../src/sysmisc.c: how many races the player has met. */
int race_met_count(void)
{
    int i, n;

    n = 0;
    for (i = 0; race_met_table != NULL && i < (int)SC3_RACE_COUNT; i++)
        if (race_met_table[i] == 1)
            n++;
    return n;
}

char race_met_enough(void)
{
    return (char)(race_met_count() >= 13);
}

/* ../src/racedlg.c: a race's strength is every fleet of its side plus every
 * colony's population - what the dialogue's "how strong are you" answers read. */
int race_strength(signed char r)
{
    int i;
    int sum;
    struct fleet *f;
    struct colony *c;

    sum = 0;
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && r == f->side)
            sum += fleet_strength(i);
    }
    for (i = 0; i < SC3_PLANET_COUNT; i++) {
        c = colony_find((short)i);
        if (c != NULL && r == c->race)
            sum += c->pop;
    }
    return sum;
}
