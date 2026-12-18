/* 8-bit palettized surfaces: the pixel model of the original.
 *
 * The game draws into plain byte planes (VGA mode 13h, mode X planes and a
 * 640x480 VESA page) through `struct surface`.  Everything above this layer is
 * portable: a surface is a width, a height, a pitch and a pointer, so the same
 * drawing code runs on a VGA card, on a DIB section or on an SDL3 texture.
 *
 * NOTE: this is the *host* surface.  The game's own `struct surface` (packed,
 * with a movable-memory handle) stays what it is in ../src/surface.h; the port
 * converts between the two at the platform boundary.
 */
#ifndef SC3_SURFACE_H
#define SC3_SURFACE_H

#include "sc3_types.h"

typedef struct sc3_surface {
    int32_t  w, h;        /* size in pixels                                  */
    int32_t  pitch;       /* bytes per row (>= w)                            */
    uint8_t *pixels;      /* owned when owns != 0                            */
    int32_t  owns;
} sc3_surface;

/* A VGA DAC palette: 256 entries of 6-bit RGB (0..63), as the original
 * programs it through ports 0x3C8/0x3C9. */
#define SC3_PAL_MAX 63

typedef struct sc3_palette {
    uint8_t rgb[256][3];
} sc3_palette;

/* --- surfaces ------------------------------------------------------------- */
int  sc3_surface_create(sc3_surface *s, int32_t w, int32_t h);
void sc3_surface_destroy(sc3_surface *s);
void sc3_surface_wrap(sc3_surface *s, uint8_t *pixels, int32_t w, int32_t h, int32_t pitch);

void sc3_surface_fill(sc3_surface *s, uint8_t color);
void sc3_surface_clear(sc3_surface *s);
void sc3_surface_hline(sc3_surface *s, int32_t x1, int32_t x2, int32_t y, uint8_t color);
void sc3_surface_rect(sc3_surface *s, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint8_t color);
void sc3_surface_pixel(sc3_surface *s, int32_t x, int32_t y, uint8_t color);
int  sc3_surface_get(const sc3_surface *s, int32_t x, int32_t y);   /* -1 outside */

/* Blit with clipping (the portable form of blit_clipped / blit_engine, which
 * are drafts in ../src/wip/vidwip.c). */
void sc3_surface_blit(sc3_surface *dst, int32_t dx, int32_t dy,
                      const sc3_surface *src, int32_t sx, int32_t sy,
                      int32_t w, int32_t h);

/* --- palettes ------------------------------------------------------------- */
void sc3_palette_grey(sc3_palette *p);                        /* 0..63 ramp        */
void sc3_palette_set(sc3_palette *p, int i, int r, int g, int b);
void sc3_palette_black(sc3_palette *p);
/* dst = src * num / den per component - the fade the original does every frame
 * (gfx.c programs the DAC from a faded copy). */
void sc3_palette_fade(sc3_palette *dst, const sc3_palette *src, int num, int den);

/* 6-bit -> 8-bit expansion used by every backend when it hands the palette to
 * the host: (v << 2) | (v >> 4). */
uint8_t sc3_pal_to8(uint8_t v6);

#endif /* SC3_SURFACE_H */
