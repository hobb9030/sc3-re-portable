/* 8-bit palettized surfaces and palettes. */
#include "sc3/sc3_surface.h"

#include <stdlib.h>
#include <string.h>

int sc3_surface_create(sc3_surface *s, int32_t w, int32_t h)
{
    size_t bytes;

    if (s == NULL || w <= 0 || h <= 0)
        return -1;
    bytes = (size_t)w * (size_t)h;
    s->pixels = (uint8_t *)malloc(bytes);
    if (s->pixels == NULL)
        return -1;
    s->w = w;
    s->h = h;
    s->pitch = w;
    s->owns = 1;
    memset(s->pixels, 0, bytes);
    return 0;
}

void sc3_surface_destroy(sc3_surface *s)
{
    if (s == NULL)
        return;
    if (s->owns)
        free(s->pixels);
    s->pixels = NULL;
    s->w = s->h = s->pitch = 0;
    s->owns = 0;
}

void sc3_surface_wrap(sc3_surface *s, uint8_t *pixels, int32_t w, int32_t h, int32_t pitch)
{
    s->pixels = pixels;
    s->w = w;
    s->h = h;
    s->pitch = pitch ? pitch : w;
    s->owns = 0;
}

void sc3_surface_fill(sc3_surface *s, uint8_t color)
{
    int32_t y;

    if (s == NULL || s->pixels == NULL)
        return;
    if (s->pitch == s->w) {
        memset(s->pixels, color, (size_t)s->w * (size_t)s->h);
        return;
    }
    for (y = 0; y < s->h; y++)
        memset(s->pixels + (size_t)y * (size_t)s->pitch, color, (size_t)s->w);
}

void sc3_surface_clear(sc3_surface *s)
{
    sc3_surface_fill(s, 0);
}

void sc3_surface_hline(sc3_surface *s, int32_t x1, int32_t x2, int32_t y, uint8_t color)
{
    uint8_t *row;

    if (s == NULL || s->pixels == NULL || y < 0 || y >= s->h)
        return;
    if (x1 > x2) {
        int32_t t = x1;

        x1 = x2;
        x2 = t;
    }
    x1 = SC3_CLAMP(x1, 0, s->w - 1);
    x2 = SC3_CLAMP(x2, 0, s->w - 1);
    row = s->pixels + (size_t)y * (size_t)s->pitch;
    /* The original fills with a rep stosb; same idea, one call. */
    memset(row + x1, color, (size_t)(x2 - x1 + 1));
}

void sc3_surface_rect(sc3_surface *s, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint8_t color)
{
    int32_t y;

    if (s == NULL || s->pixels == NULL)
        return;
    if (y1 > y2) {
        int32_t t = y1;

        y1 = y2;
        y2 = t;
    }
    y1 = SC3_CLAMP(y1, 0, s->h - 1);
    y2 = SC3_CLAMP(y2, 0, s->h - 1);
    for (y = y1; y <= y2; y++)
        sc3_surface_hline(s, x1, x2, y, color);
}

void sc3_surface_pixel(sc3_surface *s, int32_t x, int32_t y, uint8_t color)
{
    if (s == NULL || s->pixels == NULL || x < 0 || y < 0 || x >= s->w || y >= s->h)
        return;
    s->pixels[(size_t)y * (size_t)s->pitch + (size_t)x] = color;
}

int sc3_surface_get(const sc3_surface *s, int32_t x, int32_t y)
{
    if (s == NULL || s->pixels == NULL || x < 0 || y < 0 || x >= s->w || y >= s->h)
        return -1;
    return s->pixels[(size_t)y * (size_t)s->pitch + (size_t)x];
}

void sc3_surface_blit(sc3_surface *dst, int32_t dx, int32_t dy,
                      const sc3_surface *src, int32_t sx, int32_t sy,
                      int32_t w, int32_t h)
{
    int32_t y;

    if (dst == NULL || src == NULL || dst->pixels == NULL || src->pixels == NULL)
        return;
    if (w <= 0 || h <= 0)
        return;

    /* Clip the source rectangle against the source, then the destination. */
    if (sx < 0) {
        dx -= sx;
        w += sx;
        sx = 0;
    }
    if (sy < 0) {
        dy -= sy;
        h += sy;
        sy = 0;
    }
    if (sx + w > src->w)
        w = src->w - sx;
    if (sy + h > src->h)
        h = src->h - sy;
    if (dx < 0) {
        sx -= dx;
        w += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        h += dy;
        dy = 0;
    }
    if (dx + w > dst->w)
        w = dst->w - dx;
    if (dy + h > dst->h)
        h = dst->h - dy;
    if (w <= 0 || h <= 0)
        return;

    for (y = 0; y < h; y++) {
        const uint8_t *s = src->pixels + (size_t)(sy + y) * (size_t)src->pitch + (size_t)sx;
        uint8_t *d = dst->pixels + (size_t)(dy + y) * (size_t)dst->pitch + (size_t)dx;

        if (src == dst) {
            memmove(d, s, (size_t)w);       /* the original blits in place too */
        } else {
            memcpy(d, s, (size_t)w);
        }
    }
}

void sc3_palette_grey(sc3_palette *p)
{
    int i;

    for (i = 0; i < 256; i++)
        sc3_palette_set(p, i, i * SC3_PAL_MAX / 255, i * SC3_PAL_MAX / 255, i * SC3_PAL_MAX / 255);
}

void sc3_palette_set(sc3_palette *p, int i, int r, int g, int b)
{
    if (p == NULL || i < 0 || i > 255)
        return;
    p->rgb[i][0] = (uint8_t)SC3_CLAMP(r, 0, SC3_PAL_MAX);
    p->rgb[i][1] = (uint8_t)SC3_CLAMP(g, 0, SC3_PAL_MAX);
    p->rgb[i][2] = (uint8_t)SC3_CLAMP(b, 0, SC3_PAL_MAX);
}

void sc3_palette_black(sc3_palette *p)
{
    if (p != NULL)
        memset(p, 0, sizeof(*p));
}

void sc3_palette_fade(sc3_palette *dst, const sc3_palette *src, int num, int den)
{
    int i;

    if (dst == NULL || src == NULL)
        return;
    if (den <= 0)
        den = 1;
    for (i = 0; i < 256; i++) {
        dst->rgb[i][0] = (uint8_t)((int)src->rgb[i][0] * num / den);
        dst->rgb[i][1] = (uint8_t)((int)src->rgb[i][1] * num / den);
        dst->rgb[i][2] = (uint8_t)((int)src->rgb[i][2] * num / den);
    }
}

uint8_t sc3_pal_to8(uint8_t v6)
{
    return (uint8_t)((v6 << 2) | (v6 >> 4));
}
