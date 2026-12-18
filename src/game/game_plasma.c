/* The planet surface - see game_plasma.h. */
#include "game_plasma.h"

#include "game_colony.h"    /* orbit_planet_ptr */
#include "game_random.h"    /* sub_06171c - the game's own generator */
#include "game_sprite.h"    /* read_picture_header */
#include "game_video.h"     /* get_pixel_addr, palette_lut */
#include "game_world.h"     /* planet_get, planet_is_visited, the bounds */

#include <stdlib.h>
#include <string.h>

/* --- the variables of the image ------------------------------------------ */
static unsigned char **map_var;         /* 0x0B0D78: the buffer              */
static int *step_var;                   /* 0x0B0D6C                          */
static int *levels_var;                 /* 0x0B0D70: 256                     */
static int *depth_var;                  /* 0x0B0D74                          */
static signed char *scale_var;          /* 0x0B0D7C: 7                       */
static int *rough_var;                  /* 0x0E1504: scale * 8               */
static int *temp_min_var;               /* 0x0B2F0C                          */
static int *temp_max_var;               /* 0x0B2F10                          */

/* Until `plasma_init_world` binds the image's variables the module keeps its own,
 * initialised with the values the image holds (a static initializer for 256, 7
 * and 8 * 7), so a headless test can run without SC3.EXE. */
static unsigned char *local_map;
static int local_step, local_levels = 0x100, local_depth;
static signed char local_scale = 7;
static int local_rough = 56;
static int local_temp_min, local_temp_max;

static unsigned char **map(void)
{
    return map_var != NULL ? map_var : &local_map;
}

static int *step(void)
{
    return step_var != NULL ? step_var : &local_step;
}

static int *levels(void)
{
    return levels_var != NULL ? levels_var : &local_levels;
}

static int *depth(void)
{
    return depth_var != NULL ? depth_var : &local_depth;
}

static signed char *scale(void)
{
    return scale_var != NULL ? scale_var : &local_scale;
}

static int *rough(void)
{
    return rough_var != NULL ? rough_var : &local_rough;
}

static int *temp_min(void)
{
    return temp_min_var != NULL ? temp_min_var : &local_temp_min;
}

static int *temp_max(void)
{
    return temp_max_var != NULL ? temp_max_var : &local_temp_max;
}

/* ../src/plasma.h's MAP(x, y): the map is a plain byte plane of 640 x 480. */
#define MAP(x, y) ((*map())[(x) + (y) * SC3_PLASMA_ROW])

int plasma_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    map_var = (unsigned char **)sc3_data_at_n(data, SC3_PLASMA_MAP_VA, sizeof(unsigned char *));
    step_var = (int *)sc3_data_at_n(data, SC3_PLASMA_STEP_VA, sizeof(int));
    levels_var = (int *)sc3_data_at_n(data, SC3_PLASMA_LEVELS_VA, sizeof(int));
    depth_var = (int *)sc3_data_at_n(data, SC3_PLASMA_DEPTH_VA, sizeof(int));
    scale_var = (signed char *)sc3_data_at_n(data, SC3_PLASMA_SCALE_VA, sizeof(signed char));
    rough_var = (int *)sc3_data_at_n(data, SC3_PLASMA_ROUGH_VA, sizeof(int));
    temp_min_var = (int *)sc3_data_at_n(data, SC3_PLASMA_TEMP_MIN_VA, sizeof(int));
    temp_max_var = (int *)sc3_data_at_n(data, SC3_PLASMA_TEMP_MAX_VA, sizeof(int));
    if (map_var == NULL || step_var == NULL || levels_var == NULL || depth_var == NULL
            || scale_var == NULL || rough_var == NULL || temp_min_var == NULL
            || temp_max_var == NULL) {
        map_var = NULL;
        step_var = NULL;
        levels_var = NULL;
        depth_var = NULL;
        scale_var = NULL;
        rough_var = NULL;
        temp_min_var = NULL;
        temp_max_var = NULL;
        return -1;
    }
    return 0;
}

/* --- ../src/plasma.c ----------------------------------------------------- */

/* 0x1E690: `dat_0b0d78 = malloc(0x4B000); if (dat_0b0d78) memset(...)`.  The
 * buffer is an ordinary malloc in the original too - it is not one of the game's
 * movable memory blocks, so it does not go through mem_alloc. */
void plasma_map_alloc(void)
{
    *map() = (unsigned char *)malloc(SC3_PLASMA_SIZE);
    if (*map() != NULL)
        memset(*map(), 0, SC3_PLASMA_SIZE);
}

/* 0x1E6A0. */
void plasma_map_free(void)
{
    if (*map() != NULL) {
        free(*map());
        *map() = NULL;
    }
}

/* --- ../src/plasma3.c ---------------------------------------------------- */

/* 0x1EDF0: four random corners, then the whole subdivision.  The corners are
 * stored through MAP() without parentheses around the arguments (`MAP(x, y2 - 1)`
 * is `map[x + y2 - 0x280]`), which is how the original's macro reads too. */
void plasma_map_init(void)
{
    unsigned short c[4];
    int i;
    int x2, y2;

    x2 = 0x254;
    y2 = 0x1DF;
    if (*map() == NULL)
        return;
    memset(*map(), 0, SC3_PLASMA_SIZE);
    *rough() = *scale() * 8;
    for (i = 0; i < 4; i++)
        c[i] = (unsigned short)(((sub_06171c() & 0x7FFF) / *levels() * (*levels() - 1) >> 7) + 1);
    MAP(0, 0xF0) = (unsigned char)c[0];
    *get_pixel_addr(0, 0xF0) = (unsigned char)(c[0] / 8 + SC3_PLASMA_BASE_COLOR);
    MAP(x2 - 1, 0xF0) = (unsigned char)c[1];
    *get_pixel_addr((short)(x2 - 1), 0xF0) = (unsigned char)(c[1] / 8 + SC3_PLASMA_BASE_COLOR);
    MAP(x2 - 1, y2 - 1) = (unsigned char)c[2];
    *get_pixel_addr((short)(x2 - 1), (short)(y2 - 1)) =
        (unsigned char)(c[2] / 8 + SC3_PLASMA_BASE_COLOR);
    MAP(0, y2 - 1) = (unsigned char)c[3];
    *get_pixel_addr(0, (short)(y2 - 1)) = (unsigned char)(c[3] / 8 + SC3_PLASMA_BASE_COLOR);
    *depth() = 0;
    plasma_map_generate(0, 0xF0, x2 - 1, y2 - 1);
}

/* --- ../src/wip/plaswip.c ------------------------------------------------ */

/* 0x1E900: one level of the diamond-square subdivision.  The draft this comes
 * from was rewritten from the assembly and `equiv.py` ran it 300 times against
 * the original (96 % coverage), so the shape below is the original's: the random
 * part is computed *before* the neighbours are averaged in, the clamp is
 * `>= levels` / `< 1`, and the recursion tests `>= 2` on both axes. */
void plasma_map_generate(int x1, int y1, int x2, int y2)
{
    int ym;
    int xm;
    int sum;
    int v;
    unsigned char *p;

    (*depth())++;
    *step() = 0x140 >> *depth();
    xm = (x1 + x2) >> 1;
    ym = (y1 + y2) >> 1;
    v = MAP(xm, y1);
    if (v == 0) {
        v = *step() * (((sub_06171c() & 0x7FFF) - 0x3FFF) * *rough()) >> 18;
        v += (MAP(x1, y1) + MAP(x2, y1) + 1) >> 1;
        if (v >= *levels())
            v = *levels() - 1;
        else if (v < 1)
            v = 1;
        MAP(xm, y1) = (unsigned char)v;
        *get_pixel_addr((short)xm, (short)y1) = (unsigned char)(v / 8 + SC3_PLASMA_BASE_COLOR);
    }
    sum = v;
    v = MAP(x2, ym);
    if (v == 0) {
        v = *rough() * ((sub_06171c() & 0x7FFF) - 0x3FFF) * *step() >> 18;
        v += (MAP(x2, y1) + MAP(x2, y2) + 1) >> 1;
        if (v >= *levels())
            v = *levels() - 1;
        else if (v < 1)
            v = 1;
        MAP(x2, ym) = (unsigned char)v;
        *get_pixel_addr((short)x2, (short)ym) = (unsigned char)(v / 8 + SC3_PLASMA_BASE_COLOR);
    }
    sum += v;
    v = MAP(xm, y2);
    if (v == 0) {
        v = *step() * (((sub_06171c() & 0x7FFF) - 0x3FFF) * *rough()) >> 18;
        v += (MAP(x1, y2) + MAP(x2, y2) + 1) >> 1;
        if (v >= *levels())
            v = *levels() - 1;
        else if (v < 1)
            v = 1;
        MAP(xm, y2) = (unsigned char)v;
        *get_pixel_addr((short)xm, (short)y2) = (unsigned char)(v / 8 + SC3_PLASMA_BASE_COLOR);
    }
    sum += v;
    v = MAP(x1, ym);
    if (v == 0) {
        v = *rough() * ((sub_06171c() & 0x7FFF) - 0x3FFF) * *step() >> 18;
        v += (MAP(x1, y1) + MAP(x1, y2) + 1) >> 1;
        if (v >= *levels())
            v = *levels() - 1;
        else if (v < 1)
            v = 1;
        MAP(x1, ym) = (unsigned char)v;
        *get_pixel_addr((short)x1, (short)ym) = (unsigned char)(v / 8 + SC3_PLASMA_BASE_COLOR);
    }
    sum += v;
    p = &MAP(xm, ym);
    if (*p == 0) {
        v = (sum + 2) >> 2;
        *p = (unsigned char)v;
        *get_pixel_addr((short)xm, (short)ym) =
            (unsigned char)((unsigned short)v / 8 + SC3_PLASMA_BASE_COLOR);
    }
    if (xm - x1 >= 2 || ym - y1 >= 2)
        plasma_map_generate(x1, y1, xm, ym);
    if (x2 - xm >= 2 || ym - y1 >= 2)
        plasma_map_generate(xm, y1, x2, ym);
    if (x2 - xm >= 2 || y2 - ym >= 2)
        plasma_map_generate(xm, ym, x2, y2);
    if (xm - x1 >= 2 || y2 - ym >= 2)
        plasma_map_generate(x1, ym, xm, y2);
    (*depth())--;
}

/* --- ../src/plasma2.c ---------------------------------------------------- */

/* 0x1E870: the temperature at a point of the height map.  With no map the
 * original returns the planet table's `min_y` (the coldest end of the range). */
int plasma_map_sample(struct sc3_point pt)
{
    int r, v;

    if (*map() == NULL)
        return planet_get_min_y();
    r = planet_get_max_z() - planet_get_min_y();
    v = MAP(pt.x, pt.y) * r / 256;
    return (planet_get_max_z() - v) * (*temp_max() - *temp_min()) / 256 + *temp_min();
}

/* --- ../src/plaspal.c ---------------------------------------------------- */

/* 0x1E6E0: the palette the surface is shaded with.  Record 1 of pack 0x258 is
 * the temperature ramp, record 0 the screen's own palette; both are records
 * without pixels, which is why `read_picture_header` is all it takes.  For a
 * visited planet the original only reads the second one. */
void plasma_map_build_palette(void)
{
    unsigned char pal[768];
    struct planet *p;
    int range, span, base, i, j, k;

    p = planet_get(*orbit_planet_ptr());
    if (p != NULL && !planet_is_visited(*orbit_planet_ptr())) {
        /* ../src/plasma.h views the planet record as { char pad[0x10]; int
         * temp_min, temp_max; } - so the two ints are the record's +0x10 and
         * +0x14 (y and z of ../src/planet.h).  The image does exactly that:
         * `mov eax,[edx+0x10]` / `mov eax,[edx+0x14]` at 0x1E746. */
        const int *temps = (const int *)((const char *)p + 0x10);

        read_picture_header(0x2580001u);
        memcpy(pal, palette_lut, (size_t)768);
        read_picture_header(0x2580000u);
        *temp_min() = temps[0];
        *temp_max() = temps[1];
        span = *temp_max() - *temp_min();
        range = planet_get_max_z() - planet_get_min_y();
        if (range == 0)
            range++;
        base = (*temp_max() - planet_get_min_y()) * 255 / range;
        for (j = 0x240, i = 0; j != 0x2A0; j += 3, i++) {
            k = (base - i * (span * 8) / range) * 3;
            /* the original indexes `pal` with no bound at all; with a planet
             * whose bounds are degenerate `k` leaves the 768 bytes */
            if (k < 0 || k > 765)
                k = 0;
            palette_lut[j] = pal[k];
            palette_lut[j + 1] = pal[k + 1];
            palette_lut[j + 2] = pal[k + 2];
        }
        palette_lut[0x21C] = 0x3F;
        palette_lut[0x21D] = 0;
        palette_lut[0x21E] = 0;
        palette_lut[0x21F] = 0x10;
        palette_lut[0x220] = 0;
        palette_lut[0x221] = 0;
        palette_lut[0x216] = 0x3F;
        palette_lut[0x217] = 0x3F;
        palette_lut[0x218] = 0;
        palette_lut[0x219] = 0x10;
        palette_lut[0x21A] = 0x10;
        palette_lut[0x21B] = 0;
        palette_lut[0x210] = 0;
        palette_lut[0x211] = 0x3F;
        palette_lut[0x212] = 0;
        palette_lut[0x213] = 0;
        palette_lut[0x214] = 0x10;
        palette_lut[0x215] = 0;
        palette_dirty = 1;
        return;
    }
    read_picture_header(0x2580000u);
    palette_lut_changed();
}

/* --- for the self tests --------------------------------------------------- */
unsigned char *plasma_map_bytes(void)
{
    return *map();
}

int plasma_levels(void)
{
    return *levels();
}

int plasma_value(int x, int y)
{
    if (*map() == NULL || x < 0 || y < 0 || x >= 640 || y >= 480)
        return 0;
    return MAP(x, y);
}
