/* The game's blitters and rectangle scroll, ported from ../src.
 *
 * blit_engine is the one function every screen goes through: mode 0 copies, 3
 * xors, 4 copies through the transparent colour, 5 fills through the mask.  The
 * original does the 32-bit-wide XOR as `*(long *)p ^= *(long *)q`; here it is a
 * 4-byte memcpy in and out, which is the same operation without assuming that
 * the addresses are aligned (they are not: a blit starts on an arbitrary column).
 */
#include "game_draw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t load_u32(const unsigned char *p)
{
    uint32_t v = 0;

    memcpy(&v, p, sizeof v);
    return v;
}

static void store_u32(unsigned char *p, uint32_t v)
{
    memcpy(p, &v, sizeof v);
}

/* --- ../src/wip/vidwip.c ------------------------------------------------- */
int blit_engine(short mode, struct surface *src, short sx1, short sy1, short sx2, short sy2,
                struct surface *dst, short dx, short dy)
{
    unsigned char *d, *s, *p, *q;
    short sw, dw, w, h, n, r;
    unsigned char c;

    draw_busy++;
    if (src->packed && NULL == (src = decompress_surface(src, 0)))
        return -999;
    /* PORT-ONLY: the source is clipped at its top and left edge as well.  The
     * original clips only the destination; a rectangle that starts above or left
     * of the screen (the galaxy map's "NNN PARSECS" label near the top edge,
     * `capture_rect` -> `blit_raw`) read memory in front of the screen buffer -
     * harmless in DOS, a read before a heap block here (AddressSanitizer, the
     * `--monkey` runs).  Moving the start onto the surface and the destination
     * by the same amount keeps every visible pixel where it was. */
    if (sx1 < 0) {
        dx = (short)(dx - sx1);
        sx1 = 0;
    }
    if (sy1 < 0) {
        dy = (short)(dy - sy1);
        sy1 = 0;
    }
    sw = (short)src->w;
    dw = (short)dst->w;
    s = *src->pixels + sx1 + sy1 * sw;
    d = *dst->pixels + dx + dy * dw;
    w = (short)(sx2 - sx1);
    w = (short)(w + 1);
    w = SC3_MIN(w, (short)(sw - sx1));
    w = SC3_MIN(w, (short)(dw - dx));
    if (dx < 0) {
        w = (short)(w + dx);
        s += -dx;
        d += -dx;
    }
    h = (short)(sy2 - sy1 + 1);
    h = SC3_MIN(h, (short)(src->h - sy1));
    h = SC3_MIN(h, (short)(dst->h - dy));
    if (dy < 0) {
        s += -dy * sw;
        d += -dy * dw;
        h = (short)(h + dy);
    }
    /* PORT-ONLY: nothing left after the clipping - `memmove(d, s, (size_t)w)`
     * with a negative width would copy gigabytes */
    if (w <= 0 || h <= 0) {
        draw_busy--;
        return 0;
    }
    switch ((int)mode) {
    case 0:
        while (h-- > 0) {
            memmove(d, s, (size_t)w);
            s += sw;
            d += dw;
        }
        break;
    case 3:
        r = (short)(w & 3);
        while (h-- > 0) {
            p = d;
            q = s;
            n = (short)(w / 4);
            while (n > 0) {
                store_u32(p, load_u32(p) ^ load_u32(q));
                p += 4;
                q += 4;
                n--;
            }
            n = r;
            while (n > 0) {
                *p = (unsigned char)(*p ^ *q);
                p++;
                q++;
                n--;
            }
            s += sw;
            d += dw;
        }
        break;
    case 4:
        while (h-- > 0) {
            n = w;
            p = d;
            q = s;
            while (n > 0) {
                if (*q != transparent_color)
                    *p = *q;
                n--;
                p++;
                q++;
            }
            s += sw;
            d += dw;
        }
        break;
    case 5:
        c = (unsigned char)get_color();
        while (h-- > 0) {
            n = w;
            p = d;
            q = s;
            while (n > 0) {
                if (*q != transparent_color)
                    *p = c;
                n--;
                p++;
                q++;
            }
            s += sw;
            d += dw;
        }
        break;
    default:
        break;
    }
    draw_busy--;
    return 0;
}

int blit_clipped(short mode, struct surface *src, short sx, short sy,
                 short x1, short y1, short x2, short y2)
{
    short ex, ey;

    if (x2 >= clip_left && x1 <= clip_right && y2 >= clip_top && y1 <= clip_bottom) {
        draw_busy++;
        if (x1 < clip_left) {
            sx = (short)(sx + (clip_left - x1));
            x1 = clip_left;
        }
        if (y1 < clip_top) {
            sy = (short)(sy + (clip_top - y1));
            y1 = clip_top;
        }
        if (x2 > clip_right)
            x2 = clip_right;
        if (y2 > clip_bottom)
            y2 = clip_bottom;
        ex = (short)(x2 + sx - x1);
        ey = (short)(sy + y2 - y1);
        blit_engine(mode, src, sx, sy, ex, ey, &screen_surface, x1, y1);
        mark_dirty_rows(y1, y2);
        draw_busy--;
    }
    return 0;
}

void blit_surface_raw(int mode, struct surface *src, struct surface *dst)
{
    unsigned char *s, *d, *p, *q;
    short sw, dw, w, h, n, r;
    unsigned char c;

    draw_busy++;
    sw = (short)src->w;
    dw = (short)dst->w;
    s = *src->pixels + dst->x + dst->y * sw;
    d = *dst->pixels + src->x + src->y * dw;
    w = !(src->w - dst->x >= dst->w - src->x) ? (short)(src->w - dst->x)
                                              : (short)(dst->w - src->x);
    if (src->x < 0) {
        w = (short)(w + src->x);
        s += -src->x;
        d += -src->x;
    }
    h = SC3_MIN((short)(src->h - dst->y), (short)(dst->h - src->y));
    if (src->y < 0) {
        h = (short)(h + src->y);
        s += -src->y * sw;
        d += -src->y * dw;
    }
    switch (mode) {
    case 0:
        while (h-- > 0) {
            memmove(d, s, (size_t)w);
            s += sw;
            d += dw;
        }
        break;
    case 3:
        r = (short)(w & 3);
        while (h-- > 0) {
            p = d;
            q = s;
            n = (short)(w / 4);
            while (n > 0) {
                store_u32(p, load_u32(p) ^ load_u32(q));
                p += 4;
                q += 4;
                n--;
            }
            n = r;
            while (n > 0) {
                *p = (unsigned char)(*p ^ *q);
                p++;
                q++;
                n--;
            }
            s += sw;
            d += dw;
        }
        break;
    case 4:
        while (h-- > 0) {
            n = w;
            p = d;
            q = s;
            while (n > 0) {
                if (*q != transparent_color)
                    *p = *q;
                n--;
                p++;
                q++;
            }
            s += sw;
            d += dw;
        }
        break;
    case 5:
        c = (unsigned char)get_color();
        while (h-- > 0) {
            n = w;
            p = d;
            q = s;
            while (n > 0) {
                if (*q != transparent_color)
                    *p = c;
                n--;
                p++;
                q++;
            }
            s += sw;
            d += dw;
        }
        break;
    default:
        break;
    }
    draw_busy--;
}

/* --- ../src/vidblit.c ---------------------------------------------------- */
int blit_raw(short x1, short y1, short x2, short y2, struct surface *dst, short dx, short dy)
{
    draw_busy++;
    blit_engine(0, &screen_surface, x1, y1, x2, y2, dst, dx, dy);
    draw_busy--;
    return 0;
}

/* --- ../src/scrlrect.c --------------------------------------------------- */
int scroll_rect(short x1, short y1, short x2, short y2, short dx, short dy)
{
    short h, n, row;

    if (x2 - x1 + 1 + dx >= clip_left && dx <= clip_right
            && y2 - y1 + 1 + dy >= clip_top && dy <= clip_bottom) {
        draw_busy++;
        if (dx < clip_left) {
            x1 = (short)(x1 + (clip_left - dx));
            dx = clip_left;
        }
        if (dy < clip_top) {
            y1 = (short)(y1 + (clip_top - dy));
            dy = clip_top;
        }
        if (x2 - x1 + 1 + dx > clip_right)
            x2 = (short)(x1 + (clip_right - dx));
        if (y2 - y1 + 1 + dy > clip_bottom)
            y2 = (short)(clip_bottom - dy + y1);
        h = (short)(y2 - y1 + 1);
        if (y1 >= dy) {
            blit_engine(0, &screen_surface, x1, y1, x2, y2, &screen_surface, dx, dy);
        } else {
            row = (short)(dy + h - 1);
            n = h;
            while (n-- > 0) {
                blit_engine(0, &screen_surface, x1, y2, x2, y2, &screen_surface, dx, row);
                row--;
                y2--;
            }
        }
        mark_dirty_rows(dy, (short)(dy + h - 1));
        draw_busy--;
    }
    return 0;
}
