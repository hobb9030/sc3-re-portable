/* The planet surface: the plasma height map - ../src/plasma.c, plasma2.c,
 * plasma3.c, plaspal.c and the draft wip/plaswip.c.
 *
 * The screen the orbit view shows for an *unvisited* planet is not a picture:
 * it is a height field generated at run time and shaded with a 32-colour
 * gradient.  Five functions and eight variables of the image do the work:
 *
 *   plasma_map_alloc         0x1E690  0x4B000 bytes (640x480, row 0x280)
 *   plasma_map_free          0x1E6A0
 *   plasma_map_build_palette 0x1E6E0  the gradient at 192..223 + the markers
 *   plasma_map_sample        0x1E870  the temperature at a point (race fit)
 *   plasma_map_generate      0x1E900  diamond-square, one level
 *   plasma_map_init          0x1EDF0  four random corners, then the whole map
 *
 * Variables of the image (all of them bound by `plasma_init_world`):
 *   0x0B0D78  unsigned char *plasma_map     the buffer
 *   0x0B0D6C  int  plasma_step              the step of the current level
 *   0x0B0D70  int  plasma_levels            256 (a static initializer)
 *   0x0B0D74  int  plasma_depth             the recursion depth
 *   0x0B0D7C  char plasma_scale             7
 *   0x0E1504  int  plasma_rough             scale * 8 = 56, set by init
 *   0x0B2F0C  int  plasma_temp_min          the palette's temperature range
 *   0x0B2F10  int  plasma_temp_max
 *
 * The randomness is the game's own generator (`sub_06171c`, see game_random.h);
 * `orbit_draw_planet_surface` seeds it per planet with
 * `current_system * 0xE1 + orbit_planet`, which is what makes the surface of a
 * planet reproducible.
 *
 * Porting notes: the height map is written with `get_pixel_addr` - straight into
 * the frame buffer, without the clip rectangle - exactly as the original does,
 * because the subdivision stays inside the rectangle it was started on.  The map
 * buffer itself is a plain `malloc`, again as in the original: it is not one of
 * the game's movable blocks.
 */
#ifndef SC3_GAME_PLASMA_H
#define SC3_GAME_PLASMA_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_input.h"                 /* struct sc3_point */

#define SC3_PLASMA_MAP_VA       0x000B0D78u
#define SC3_PLASMA_STEP_VA      0x000B0D6Cu
#define SC3_PLASMA_LEVELS_VA    0x000B0D70u
#define SC3_PLASMA_DEPTH_VA     0x000B0D74u
#define SC3_PLASMA_SCALE_VA     0x000B0D7Cu
#define SC3_PLASMA_ROUGH_VA     0x000E1504u
#define SC3_PLASMA_TEMP_MIN_VA  0x000B2F0Cu
#define SC3_PLASMA_TEMP_MAX_VA  0x000B2F10u

#define SC3_PLASMA_ROW          0x280     /* bytes per row of the map          */
#define SC3_PLASMA_SIZE         0x4B000   /* 640 x 480                         */
#define SC3_PLASMA_BASE_COLOR   0xC0      /* a height v is drawn as v/8 + 0xC0 */

/* Binds the eight variables inside the loaded image.  Returns 0, or -1 when they
 * are not there (the port then keeps local copies with the image's own values). */
int  plasma_init_world(const sc3_data *data);

/* ../src/plasma.c */
void plasma_map_alloc(void);
void plasma_map_free(void);

/* ../src/plasma3.c - 0x1EDF0: the four corners and the whole subdivision. */
void plasma_map_init(void);

/* ../src/wip/plaswip.c - 0x1E900 (the draft `equiv.py` verified). */
void plasma_map_generate(int x1, int y1, int x2, int y2);

/* ../src/plasma2.c - 0x1E870: the surface temperature at a point. */
int  plasma_map_sample(struct sc3_point pt);

/* ../src/plaspal.c - 0x1E6E0: the 32-colour gradient the heights are drawn with,
 * read from the palette-only records 0x2580001 and 0x2580000 of the CD. */
void plasma_map_build_palette(void);

/* --- for the self tests --------------------------------------------------- */
unsigned char *plasma_map_bytes(void);    /* the bound buffer, or NULL         */
int  plasma_levels(void);                 /* the bound 256                     */
int  plasma_value(int x, int y);          /* a height, 0 outside the buffer    */

#endif /* SC3_GAME_PLASMA_H */
