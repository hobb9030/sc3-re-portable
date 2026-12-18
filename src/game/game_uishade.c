/* The interface's text helpers - see game_uishade.h. */
#include "game_uishade.h"

#include "game_font.h"
#include "game_draw.h"      /* put_pixel */
#include "game_sprite.h"    /* sprite_init, capture_rect, draw_sprite */
#include "game_video.h"

#include <stdio.h>

/* 0x15A50: dim a rectangle by replacing every pixel with a grey level worked
 * out from the *colour* the palette entry currently holds - `t < 9` (almost
 * black) becomes index 0, everything else `t / 47 + 0x10`, so the result is one
 * of the 16 grey entries 0x10..0x1F.  This is what the interface uses to put a
 * screen behind a menu.  ../src/uishade4.c calls its parameters (x, y, w, h)
 * while ../src/iface.c calls them (x1, y1, x2, y2): the body proves it is a
 * *size*, `w` columns and `h` rows from (x, y). */
void sub_015a50(int x, int y, int w, int h)
{
    unsigned char *p;
    unsigned char *c;
    int skip;
    int n;
    int t;

    if (w <= 0 || h <= 0)
        return;
    mark_dirty_rows((short)y, (short)(y + h - 1));
    p = get_pixel_addr((short)x, (short)y);
    if (p == NULL)
        return;
    skip = screen_pitch - w;
    while (h-- > 0) {
        n = w;
        while (n-- > 0) {
            c = &palette_lut[*p * 3];
            t = (unsigned char)(c[0] + c[1] + c[2]);
            *p++ = (unsigned char)(t < 9 ? 0 : t / 47 + 0x10);
        }
        p += skip;
    }
}

/* 0x15040: the three grey lookup tables every other shading function uses.
 *
 * `level` is how much of the picture's brightness survives (10 = none) and
 * `step` picks the grey band; for each of the 256 palette entries the entry's
 * own colour (`palette_lut` mean of its three components) is mixed with the
 * band and offset by 0x10, which is where the interface's 16-step grey ramp
 * lives.  Three tables come out of one pass - the band itself (0x0E0680, what
 * `sub_015a50`/`sub_015170` fill with), a brighter one (`step - 1`, 0x0E0780,
 * the top and left edge of a bevel) and a darker one (`step + 4`, 0x0E0880,
 * its bottom and right edge).  ../src/uishade.c calls 0x0E0780 "darker" and
 * 0x0E0880 "lighter", which is the wrong way round: the `step - 1` table is the
 * one with the smaller multiplier and the smaller grey index.
 *
 * The table is rebuilt only when the parameters change, which is why the
 * original keeps them in 0x0AEF64/0x0AEF68. */
static int shade_level = -1, shade_step = -1;
static unsigned char shade_grey[256];     /* 0x0E0680: the band              */
static unsigned char shade_bright[256];   /* 0x0E0780: `step - 1`            */
static unsigned char shade_dark[256];     /* 0x0E0880: `step + 4`            */

void sub_015040(int level, int step)
{
    int lo, hi, base;
    int i, j, a;

    if (shade_level == level && shade_step == step)
        return;
    lo = step - 1;
    if (lo < 0)
        lo = 0;
    hi = step + 4;
    if (hi > 0xF)
        hi = 0xF;
    base = 10 - level;
    for (i = 0, j = 0; i < 0xFF; i++, j += 3) {
        a = level * (((int)palette_lut[j] + palette_lut[j + 1] + palette_lut[j + 2]) / 3 >> 2);
        shade_grey[i] = (unsigned char)((a + step * base) / 10 + 0x10);
        shade_dark[i] = (unsigned char)((a + lo * base) / 10 + 0x10);
        shade_bright[i] = (unsigned char)((a + hi * base) / 10 + 0x10);
    }
    shade_level = level;
    shade_step = step;
}

/* The shading of a rectangle: `sub_015170` fills it with the band and
 * `sub_015210` puts the two edges on it.  Both take the *box*, not a size. */
void sub_015170(int x1, int x2, int y1, int y2, int level, int step)
{
    unsigned char *p;
    int w, skip, y, n;

    if (x1 >= 0x256 || y1 >= 0x1E0)
        return;
    sub_015040(level, step);
    if (x2 >= 0x256)
        x2 = 0x255;
    if (y2 > 0x1DF)
        y2 = 0x1DF;
    if (x2 < x1 || y2 < y1)
        return;
    w = x2 - x1 + 1;
    p = get_pixel_addr((short)x1, (short)y1);
    if (p == NULL)
        return;
    skip = screen_pitch - w;
    for (y = y1; y <= y2; y++) {
        n = w;
        while (n-- > 0) {
            *p = shade_grey[*p];
            p++;
        }
        p += skip;
    }
}

void sub_015210(int x1, int x2, int y1, int y2, int level, int step)
{
    int i;

    (void)level;
    (void)step;
    if (x1 > 0x256 || y1 > 0x1DF)
        return;
    if (y2 > 0x1DF)
        y2 = 0x1DF;
    if (x2 >= 0x256)
        x2 = 0x255;
    for (i = x1; i < x2; i++)
        put_pixel((short)i, (short)y2, (short)shade_bright[*get_pixel_addr((short)i, (short)y2)]);
    for (i = y1; i < y2 + 1; i++)
        put_pixel((short)x2, (short)i, (short)shade_bright[*get_pixel_addr((short)x2, (short)i)]);
    for (i = x1; i < x2; i++)
        put_pixel((short)i, (short)y1, (short)shade_dark[*get_pixel_addr((short)i, (short)y1)]);
    for (i = y1; i < y2; i++)
        put_pixel((short)x1, (short)i, (short)shade_dark[*get_pixel_addr((short)x1, (short)i)]);
}

/* 0x15AE0: is the point inside the box? */
char sub_015ae0(struct sc3_point p, int x1, int y1, int x2, int y2)
{
    if (p.x >= x1 && p.x <= x2 && p.y >= y1 && p.y <= y2)
        return 1;
    return 0;
}

/* 0x15B10: a string at (x, y), in `color`, with the outline off.  The original
 * sets the position *before* the colours (that order matters nowhere, but the
 * three calls are what every screen does). */
void sub_015b10(int x, int y, int color, unsigned char *s)
{
    set_text_pos(x, y);
    set_text_colors(color, -1);
    set_text_outline_color(-1);
    draw_text(s);
}

/* 0x15B40: a number at the current position - the caller has just drawn the
 * text before it (a space, usually), which is why the position is not set. */
void sub_015b40(int n)
{
    unsigned char buf[100];

    sprintf((char *)buf, "%d", n);
    draw_text(buf);
}

/* 0x15B60: a number whose right edge is at (x, y). */
void sub_015b60(int n, int x, int y)
{
    unsigned char buf[100];

    sprintf((char *)buf, "%d", n);
    set_text_pos(x - text_width(buf), y);
    draw_text(buf);
}

/* --- ../src/wip/uishawip.c's sub_015360 and ../src/uishade2.c ---------------
 * `sub_015360` builds the *flat* grey table (0x0E0580: a pixel's palette entry
 * mapped to its average brightness), which the other two paint a rectangle
 * through: `sub_0153d0` maps every pixel through it and `sub_015450` adds a
 * constant on top.  The three are the interface's "shade this area" primitives
 * the panels and the tooltips are drawn with. */
static unsigned char shade_flat[256];          /* 0x0E0580 */

void sub_015360(void)
{
    int i;

    for (i = 0; i < 255; i++)
        shade_flat[i] = (unsigned char)((palette_lut[i * 3 + 2]
                                         + (palette_lut[i * 3 + 1] + palette_lut[i * 3]))
                                        / 3 / 4 + 0x10);
}

void sub_0153d0(int x1, int x2, int y1, int y2)
{
    unsigned char *p;
    int w, skip, y, n;

    if (x1 >= 0x256 || y1 >= 0x1E0)
        return;
    if (x2 >= 0x256)
        x2 = 0x255;
    if (y2 > 0x1DF)
        y2 = 0x1DF;
    w = x2 - x1 + 1;
    p = get_pixel_addr((short)x1, (short)y1);
    skip = screen_pitch - w;
    for (y = y1; y <= y2; y++) {
        n = w;
        while (n-- > 0) {
            *p = shade_flat[*p];
            p++;
        }
        p += skip;
    }
}

void sub_015450(int x1, int x2, int y1, int y2, int add)
{
    unsigned char *p;
    int w, skip, y, n;

    if (x1 >= 0x256 || y1 >= 0x1E0)
        return;
    if (x2 >= 0x256)
        x2 = 0x255;
    if (y2 > 0x1DF)
        y2 = 0x1DF;
    w = x2 - x1 + 1;
    p = get_pixel_addr((short)x1, (short)y1);
    skip = screen_pitch - w;
    for (y = y1; y <= y2; y++) {
        n = w;
        while (n-- > 0) {
            *p = (unsigned char)(shade_flat[*p] + add);
            p++;
        }
        p += skip;
    }
}

/* --- ../src/upanel.c: the title band of an interface panel ------------------
 * The original saves the strip it is about to draw over in one sprite
 * (`dat_0af020`) and restores it on erase.  The port keeps a flag with it, so an
 * erase without a draw cannot free a sprite nobody captured. */
static struct sprite title_bg;
static int title_saved;

void ui_draw_panel_title(char *s)
{
    int w, x;

    load_font(1);
    w = text_width((unsigned char *)s) + 1;
    x = (0x27F - w) / 2;
    w += x;
    title_bg = sprite_init();
    capture_rect(&title_bg, x, 0x1E, w, cursor_h + 0x1E);
    title_saved = 1;
    draw_text_shadowed(0xF, x, 0x1E, (unsigned char *)s);
}

void ui_erase_panel_title(void)
{
    if (!title_saved)
        return;
    draw_sprite(&title_bg);
    sprite_free(&title_bg);
    title_saved = 0;
}
