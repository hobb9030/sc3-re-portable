/* The game's drawing primitives, ported from ../src.
 *
 * Every function here is the original C - the reconstruction's drafts where no
 * byte-exact version exists (draw_line, fill_rect_engine, draw_box_ex,
 * scroll_rect_up, xor_rect), all of them verified behaviourally with
 * Tools/rebuild/equiv.py.  The only edits are on the portability list of
 * PORTING.md: the DOS-only helpers became the portable memory and video layers,
 * and `min` is SC3_MIN.
 */
#include "game_draw.h"
#include "game_mem.h"

#include <stdlib.h>
#include <string.h>

/* --- ../src/draw.c ------------------------------------------------------- */
int move_to(short x, short y)
{
    line_x = x;
    line_y = y;
    return 0;
}

int line_to(short x, short y)
{
    draw_line(line_x, line_y, x, y);
    return 0;
}

/* --- ../src/drawpix.c ---------------------------------------------------- */
int set_draw_mode(short mode)
{
    if (mode == 0x7F) {
        if (draw_undo == NULL)
            mode = 0;
        else
            draw_undo_pos = 0;
    } else if (mode & (short)0x80) {
        if (draw_undo == NULL)
            draw_undo = (unsigned char *)malloc(0x8C0);
        if (draw_undo != NULL) {
            memset(draw_undo, 0, 0x8C0);
            draw_undo_pos = 0;
        } else {
            mode = (short)(mode & ~0x80);
        }
    } else if (mode == 0x100) {
        if (draw_undo != NULL) {
            free(draw_undo);
            draw_undo = NULL;
        }
        mode = 0;
    }
    draw_mode = mode;
    return 0;
}

short get_color(void)
{
    return draw_color;
}

int set_color(short c)
{
    draw_color = c;
    return 0;
}

short get_pixel(short x, short y)
{
    if (x < clip_left || x > clip_right || y < clip_top || y > clip_bottom)
        return 0;
    return *get_pixel_addr(x, y);
}

int put_pixel_noclip(short x, short y, short c)
{
    unsigned char *p;

    p = get_pixel_addr(x, y);
    if (draw_mode & (short)0x80)
        draw_undo[draw_undo_pos++] = *p;
    switch (draw_mode & ~0x80) {
    case 0:
        *p = (unsigned char)c;
        break;
    case 3:
        *p = (unsigned char)(*p ^ c);
        break;
    case 1:
        *p = (unsigned char)(*p & c);
        break;
    case 2:
        *p = (unsigned char)(*p | c);
        break;
    case 0x7F:
        *p = draw_undo[draw_undo_pos++];
        break;
    }
    mark_dirty_rows(y, y);
    return 0;
}

int put_pixel(short x, short y, short c)
{
    if (x < clip_left || x > clip_right || y < clip_top || y > clip_bottom)
        return 0;
    return put_pixel_noclip(x, y, c);
}

/* --- ../src/wip/drawwip.c ------------------------------------------------ */
int draw_line(short x1, short y1, short x2, short y2)
{
    int dx, dy, xstep, ystep, i, n2, ax, ay;
    short t, n, err, step;
    unsigned char *p;

    line_y = y2;
    dx = x2 - x1;
    line_x = x2;
    dy = y2 - y1;
    if (draw_mode == 0) {
        if (dx == 0) {
            if (x1 < clip_left || x1 > clip_right)
                return 0;
            if (y1 > y2) {
                t = y1;
                y1 = y2;
                y2 = t;
            }
            if (y1 < clip_top) {
                if (clip_top > y2)
                    return 0;
                y1 = clip_top;
            }
            if (y2 > clip_bottom) {
                if (clip_bottom < y1)
                    return 0;
                y2 = clip_bottom;
            }
            n = (short)(y2 - y1 + 1);
            p = get_pixel_addr(x1, y1);
            while (n-- > 0) {
                *p = (unsigned char)draw_color;
                p += screen_pitch;
            }
            return 0;
        }
        if (dy == 0) {
            if (y1 < clip_top || y1 > clip_bottom)
                return 0;
            if (x2 < x1) {
                t = x1;
                x1 = x2;
                x2 = t;
            }
            if (x1 < clip_left) {
                if (x2 < clip_left)
                    return 0;
                x1 = clip_left;
            }
            if (x2 > clip_right) {
                if (clip_right < x1)
                    return 0;
                x2 = clip_right;
            }
            memset(get_pixel_addr(x1, y1), draw_color, (size_t)(x2 - x1 + 1));
            return 0;
        }
        if (abs(dx) == abs(dy)) {
            if (x2 < x1) {
                t = x1;
                x1 = x2;
                x2 = t;
                t = y1;
                y1 = y2;
                y2 = t;
            }
            if (x1 < clip_left) {
                if (x2 < clip_left)
                    return 0;
                if (y1 < y2)
                    y1 = (short)(y1 + (clip_left - x1));
                else
                    y1 = (short)(y1 - (clip_left - x1));
                x1 = clip_left;
            }
            if (x2 > clip_right) {
                if (x1 > clip_right)
                    return 0;
                if (y1 < y2)
                    y2 = (short)(y2 - (x2 - clip_right));
                else
                    y2 = (short)(y2 + (x2 - clip_right));
                x2 = clip_right;
            }
            if (y1 < y2) {
                if (y1 < clip_top) {
                    if (clip_top > y2)
                        return 0;
                    x1 = (short)(x1 + (clip_top - y1));
                    y1 = clip_top;
                }
                if (y2 > clip_bottom) {
                    if (clip_bottom < y1)
                        return 0;
                    x2 = (short)(x2 - (y2 - clip_bottom));
                }
                step = (short)(screen_pitch + 1);
            } else {
                if (y2 < clip_top) {
                    if (y1 < clip_top)
                        return 0;
                    x2 = (short)(x2 - (clip_top - y2));
                    y2 = clip_top;
                }
                if (y1 > clip_bottom) {
                    if (clip_bottom < y2)
                        return 0;
                    x1 = (short)(x1 + (y1 - clip_bottom));
                    y1 = clip_bottom;
                }
                step = (short)(1 - screen_pitch);
            }
            n = (short)(x2 - x1 + 1);
            p = get_pixel_addr(x1, y1);
            while (n-- > 0) {
                *p = (unsigned char)draw_color;
                p += step;
            }
            return 0;
        }
    }
    if (dx == 0 && dy == 0) {
        put_pixel(x1, y1, draw_color);
        return 0;
    }
    if (x1 < clip_left && x2 < clip_left)
        return 0;
    if (x1 > clip_right && x2 > clip_right)
        return 0;
    if (x1 < clip_left) {
        y1 = (short)(y1 + (clip_left - x1) * dy / dx);
        x1 = clip_left;
    } else if (x1 > clip_right) {
        y1 = (short)(y1 - (x1 - clip_right) * dy / dx);
        x1 = clip_right;
    }
    if (x2 < clip_left) {
        y2 = (short)(y2 + (clip_left - x2) * dy / dx);
        x2 = clip_left;
    } else if (x2 > clip_right) {
        y2 = (short)(y2 - (x2 - clip_right) * dy / dx);
        x2 = clip_right;
    }
    if (y1 < clip_top && clip_top > y2)
        return 0;
    if (y1 > clip_bottom && clip_bottom < y2)
        return 0;
    if (y1 < clip_top) {
        x1 = (short)(x1 + (clip_top - y1) * dx / dy);
        if (x1 <= clip_left)
            x1 = clip_left;
        if (x1 >= clip_right)
            x1 = clip_right;
        y1 = clip_top;
    } else if (y1 > clip_bottom) {
        x1 = (short)(x1 - (y1 - clip_bottom) * dx / dy);
        if (x1 <= clip_left)
            x1 = clip_left;
        if (x1 >= clip_right)
            x1 = clip_right;
        y1 = clip_bottom;
    }
    if (y2 < clip_top) {
        x2 = (short)(x2 + (clip_top - y2) * dx / dy);
        if (x2 <= clip_left)
            x2 = clip_left;
        if (x2 >= clip_right)
            x2 = clip_right;
        y2 = clip_top;
    } else if (y2 > clip_bottom) {
        x2 = (short)(x2 - (y2 - clip_bottom) * dx / dy);
        if (x2 <= clip_left)
            x2 = clip_left;
        if (x2 >= clip_right)
            x2 = clip_right;
        y2 = clip_bottom;
    }
    dx = x2 - x1;
    dy = y2 - y1;
    if (dy < 0) {
        ystep = -screen_pitch;
        dy = -dy;
    } else {
        ystep = screen_pitch;
    }
    if (dx < 0) {
        xstep = -1;
        dx = -dx;
    } else {
        xstep = 1;
    }
    if (draw_mode == 0) {
        p = get_pixel_addr(x1, y1);
        err = 0;
        if (dx > dy) {
            n = (short)(dx + 1);
            if ((short)xstep > 0) {
                if ((short)ystep > 0) {
                    while (n-- != 0) {
                        *p++ = (unsigned char)draw_color;
                        err = (short)(err + dy);
                        if (err > dx) {
                            p += screen_pitch;
                            err = (short)(err - dx);
                        }
                    }
                } else {
                    while (n-- != 0) {
                        *p++ = (unsigned char)draw_color;
                        err = (short)(err + dy);
                        if (err > dx) {
                            p -= screen_pitch;
                            err = (short)(err - dx);
                        }
                    }
                }
            } else {
                if ((short)ystep > 0) {
                    while (n-- != 0) {
                        *p-- = (unsigned char)draw_color;
                        err = (short)(err + dy);
                        if (err > dx) {
                            p += screen_pitch;
                            err = (short)(err - dx);
                        }
                    }
                } else {
                    while (n-- != 0) {
                        *p-- = (unsigned char)draw_color;
                        err = (short)(err + dy);
                        if (err > dx) {
                            p -= screen_pitch;
                            err = (short)(err - dx);
                        }
                    }
                }
            }
        } else {
            n = (short)(dy + 1);
            if ((short)xstep > 0) {
                if ((short)ystep > 0) {
                    while (n-- != 0) {
                        *p = (unsigned char)draw_color;
                        p += screen_pitch;
                        err = (short)(err + dx);
                        if (err > 0) {
                            p++;
                            err = (short)(err - dy);
                        }
                    }
                } else {
                    while (n-- != 0) {
                        *p = (unsigned char)draw_color;
                        p -= screen_pitch;
                        err = (short)(err + dx);
                        if (err > 0) {
                            p++;
                            err = (short)(err - dy);
                        }
                    }
                }
            } else {
                if ((short)ystep > 0) {
                    while (n-- != 0) {
                        *p = (unsigned char)draw_color;
                        p += screen_pitch;
                        err = (short)(err + dx);
                        if (err > 0) {
                            p--;
                            err = (short)(err - dy);
                        }
                    }
                } else {
                    while (n-- != 0) {
                        *p = (unsigned char)draw_color;
                        p -= screen_pitch;
                        err = (short)(err + dx);
                        if (err > 0) {
                            p--;
                            err = (short)(err - dy);
                        }
                    }
                }
            }
        }
    } else {
        dx = x2 - x1;
        dy = y2 - y1;
        n2 = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        for (i = 0; i <= n2; i++) {
            ax = i * dx + n2 / 2;
            ay = i * dy + n2 / 2;
            put_pixel_noclip((short)(x1 + ax / n2), (short)(y1 + ay / n2), draw_color);
        }
    }
    mark_dirty_rows(y1, y2);
    return 0;
}

int fill_rect_engine(short x1, short y1, short x2, short y2, short flags)
{
    unsigned short t, w, h;
    unsigned char *p;

    if (x2 < x1) {
        t = (unsigned short)x1;
        x1 = x2;
        x2 = (short)t;
    }
    if (y1 > y2) {
        t = (unsigned short)y1;
        y1 = y2;
        y2 = (short)t;
    }
    if ((flags & (short)4) && x2 - x1 > draw_corner * 2 && y2 - y1 > draw_corner * 2) {
        draw_line((short)(x1 + draw_corner), y1, (short)(x2 - draw_corner), y1);
        draw_line((short)(x1 + draw_corner), y2, (short)(x2 - draw_corner), y2);
        draw_line(x1, (short)(y1 + draw_corner), x1, (short)(y2 - draw_corner));
        draw_line(x2, (short)(y1 + draw_corner), x2, (short)(y2 - draw_corner));
        put_pixel((short)(x1 + 1), (short)(y1 + 4), draw_color);
        put_pixel((short)(x1 + 1), (short)(y1 + 3), draw_color);
        put_pixel((short)(x1 + 2), (short)(y1 + 2), draw_color);
        put_pixel((short)(x1 + 3), (short)(y1 + 1), draw_color);
        put_pixel((short)(x1 + 4), (short)(y1 + 1), draw_color);
        put_pixel((short)(x1 + 1), (short)(y2 - 4), draw_color);
        put_pixel((short)(x1 + 1), (short)(y2 - 3), draw_color);
        put_pixel((short)(x1 + 2), (short)(y2 - 2), draw_color);
        put_pixel((short)(x1 + 3), (short)(y2 - 1), draw_color);
        put_pixel((short)(x1 + 4), (short)(y2 - 1), draw_color);
        put_pixel((short)(x2 - 1), (short)(y1 + 4), draw_color);
        put_pixel((short)(x2 - 1), (short)(y1 + 3), draw_color);
        put_pixel((short)(x2 - 2), (short)(y1 + 2), draw_color);
        put_pixel((short)(x2 - 3), (short)(y1 + 1), draw_color);
        put_pixel((short)(x2 - 4), (short)(y1 + 1), draw_color);
        put_pixel((short)(x2 - 1), (short)(y2 - 4), draw_color);
        put_pixel((short)(x2 - 1), (short)(y2 - 3), draw_color);
        put_pixel((short)(x2 - 2), (short)(y2 - 2), draw_color);
        put_pixel((short)(x2 - 3), (short)(y2 - 1), draw_color);
        put_pixel((short)(x2 - 4), (short)(y2 - 1), draw_color);
    } else if (flags & (short)1) {
        draw_line(x1, y1, x2, y1);
        if (y1 < y2) {
            draw_line(x1, y2, x2, y2);
            if (y2 - y1 > 1) {
                draw_line(x1, y1, x1, y2);
                draw_line(x2, y1, x2, y2);
            }
        }
    } else if (draw_mode == 0 && x1 == 0 && x2 == 639 && y1 >= 0 && y2 <= 479) {
        memset(get_pixel_addr(0, y1), draw_color, (size_t)((y2 - y1 + 1) * screen_pitch));
    } else {
        if (x1 < clip_left) {
            if (x2 < clip_left)
                return 0;
            x1 = clip_left;
        }
        if (y1 < clip_top) {
            if (clip_top > y2)
                return 0;
            y1 = clip_top;
        }
        if (x2 > clip_right) {
            if (x1 > clip_right)
                return 0;
            x2 = clip_right;
        }
        if (y2 > clip_bottom) {
            if (clip_bottom < y1)
                return 0;
            y2 = clip_bottom;
        }
        w = (unsigned short)(x2 - x1 + 1);
        h = (unsigned short)(y2 - y1);
        h = (unsigned short)(h + 1);
        p = get_pixel_addr(x1, y1);
        switch (draw_mode) {
        case 0:
            while (h-- > 0) {
                memset(p, draw_color, w);
                p += screen_pitch;
            }
            break;
        case 3:
            while (h-- > 0) {
                memxor(p, draw_color, (int)w);
                p += screen_pitch;
            }
            break;
        }
    }
    mark_dirty_rows(y1, y2);
    return 0;
}

/* --- ../src/fillrect.c --------------------------------------------------- */
void fill_rect(int mode, int x1, int y1, int x2, int y2)
{
    fill_rect_engine((short)x1, (short)y1, (short)x2, (short)y2, (short)mode);
}

/* --- ../src/wip/gfxrect.c ------------------------------------------------ */
void scroll_rect_up(int dy, int x1, int y1, int x2, int y2)
{
    mark_dirty_rows((short)y1, (short)y2);
    scroll_rect((short)x1, (short)(y1 + dy), (short)x2, (short)y2, (short)x1, (short)y1);
    set_color((short)(text_bg < 0 ? 0 : text_bg));
    fill_rect_engine((short)x1, (short)(y2 - dy), (short)x2, (short)y2, 2);
}

/* flags: 1 dark border, 2 dark outline, 4 raised, 8 sunk, 0x10 recolour the
   inside, 0x20 fill with box_face */
void draw_box_ex(int x1, int y1, int x2, int y2, int flags)
{
    unsigned char hi[0x100], lo[0x100];
    unsigned short i, w, h, n, w1, skip;
    unsigned char *p, *top, *bottom;

    if ((flags & 0x20) || ((flags & 4) && !(flags & 0x10))) {
        set_color((short)box_face);
        fill_rect(2, x1, y1, x2, y2);
    }
    if (flags & 0x10) {
        for (i = 0; i < 0x100; i++) {
            hi[i] = (unsigned char)i;
            lo[i] = (unsigned char)i;
        }
        for (i = (unsigned short)box_shadow; i < (unsigned short)(box_shade - box_light); i++)
            hi[i] = (unsigned char)(i + box_light);
        for (i = (unsigned short)(box_shade - box_light); i < (unsigned short)box_shade; i++)
            hi[i] = (unsigned char)box_shade;
        for (i = (unsigned short)box_shadow; i < (unsigned short)(box_shadow + box_depth); i++)
            lo[i] = (unsigned char)box_shadow;
        for (i = (unsigned short)(box_shadow + box_depth); i < (unsigned short)box_shade; i++)
            lo[i] = (unsigned char)(i - box_depth);
        if (flags & 4) {
            top = hi;
            bottom = lo;
        } else {
            top = lo;
            bottom = hi;
        }
        w = (unsigned short)(x2 - x1 + 1);
        h = (unsigned short)(y2 - y1 + 1);
        p = get_pixel_addr((short)x1, (short)y1);
        n = w;
        while (n--) {
            *p = top[*p];
            p++;
        }
        p += screen_pitch - w;
        w1 = (unsigned short)(w - 1);
        skip = (unsigned short)(screen_pitch - w1);
        h--;
        while (h-- > 1) {
            *p = top[*p];
            p += w1;
            *p = bottom[*p];
            p += skip;
        }
        n = w;
        while (n--) {
            *p = bottom[*p];
            p++;
        }
    } else {
        set_color(0);
        if (flags & 2) {
            move_to((short)x1, (short)(y1 - 1));
            line_to((short)x2, (short)(y1 - 1));
            move_to((short)x1, (short)(y2 + 1));
            line_to((short)x2, (short)(y2 + 1));
            move_to((short)(x1 - 1), (short)y1);
            line_to((short)(x1 - 1), (short)y2);
            move_to((short)(x2 + 1), (short)y1);
            line_to((short)(x2 + 1), (short)y2);
        } else if (flags & 1) {
            fill_rect(1, x1 - 1, y1 - 1, x2 + 1, y2 + 1);
        }
        if (flags & 4) {
            set_color(15);
            move_to((short)x1, (short)y2);
            line_to((short)x1, (short)y1);
            line_to((short)x2, (short)y1);
            set_color(6);
            move_to((short)(x1 + 1), (short)y2);
            line_to((short)x2, (short)y2);
            line_to((short)x2, (short)(y1 + 1));
        } else if (flags & 8) {
            set_color(6);
            move_to((short)x1, (short)y2);
            line_to((short)x1, (short)y1);
            line_to((short)x2, (short)y1);
            set_color(15);
            move_to((short)(x1 + 1), (short)y2);
            line_to((short)x2, (short)y2);
            line_to((short)x2, (short)(y1 + 1));
        }
    }
}

void xor_rect(short x, short y, int w, int h, int v)
{
    unsigned char *p;
    int skip, n;

    mark_dirty_rows(y, (short)(y + h - 1));
    p = get_pixel_addr(x, y);
    skip = screen_pitch - w;
    while (h-- > 0) {
        n = w;
        while (n-- > 0)
            *p++ ^= (unsigned char)v;
        p += skip;
    }
}

/* --- ../src/drawbox.c ---------------------------------------------------- */
void draw_box(int x1, int y1, int x2, int y2, int flags)
{
    mark_dirty_rows((short)(y1 - 1), (short)(y2 + 1));
    if (flags & 4) {
        draw_box_ex(x1, y1, x2, y2, flags);
        draw_box_ex(x1 + 1, y1 + 1, x2 - 1, y2 - 1, flags);
    } else {
        draw_box_ex(x1, y1, x2, y2, flags);
        draw_box_ex(x1 - 1, y1 - 1, x2 + 1, y2 + 1, flags);
    }
}

void replace_color_rect(int x, int y, int w, int h, int from, int to)
{
    int skip, n;
    unsigned char *p;

    mark_dirty_rows((short)y, (short)(y + h - 1));
    p = get_pixel_addr((short)x, (short)y);
    skip = screen_pitch - w;
    while (h-- > 0) {
        n = w;
        while (n-- > 0) {
            if (*p == (unsigned char)from)
                *p = (unsigned char)to;
            p++;
        }
        p += skip;
    }
}

/* --- ../src/drawcirc.c --------------------------------------------------- */
void draw_circle(int mode, int cx, int cy, int r, int color, int pixel)
{
    int x, y, d;

    x = y = 0;
    y = r;
    d = 3 - 2 * r;
    set_color((short)color);
    for (x = 0; x <= y; x++) {
        if (mode == 2) {
            draw_line((short)(cx + x), (short)(cy + y), (short)(cx + x), (short)(cy - y));
            draw_line((short)(cx - x), (short)(cy + y), (short)(cx - x), (short)(cy - y));
            draw_line((short)(cx + y), (short)(cy + x), (short)(cx + y), (short)(cy - x));
            draw_line((short)(cx - y), (short)(cy + x), (short)(cx - y), (short)(cy - x));
        }
        put_pixel((short)(cx + x), (short)(cy + y), (short)pixel);
        put_pixel((short)(cx + x), (short)(cy - y), (short)pixel);
        put_pixel((short)(cx - x), (short)(cy + y), (short)pixel);
        put_pixel((short)(cx - x), (short)(cy - y), (short)pixel);
        put_pixel((short)(cx + y), (short)(cy + x), (short)pixel);
        put_pixel((short)(cx + y), (short)(cy - x), (short)pixel);
        put_pixel((short)(cx - y), (short)(cy + x), (short)pixel);
        put_pixel((short)(cx - y), (short)(cy - x), (short)pixel);
        if (d < 0)
            d = d + 4 * x + 6;
        else {
            d = d + 4 * (x - y) + 10;
            y--;
        }
    }
}

/* --- ../src/gfxbox.c ----------------------------------------------------- */
void set_box_colors(int face, int light, int depth, int shadow, int shade)
{
    box_face = face;
    box_light = light;
    box_depth = abs(depth);
    box_shadow = shadow;
    box_shade = shade;
}

void reset_box_colors(void)
{
    box_face = 10;
    box_light = 4;
    box_depth = 3;
    box_shadow = 0x11;
    box_shade = 0x1F;
}

/* 0x22FC0: the bevel between the panels of a screen.  Three lines (0xF, 7, 8)
 * plus the two pixels that close the corner - `system_view_redraw` calls it as
 * `draw_window_separator(0, 0x256, 0xED, 0xEC, 0x1DF)`, i.e. the horizontal
 * line at y=0xEC from x=0 to 0x256 and the vertical one at x=0xED down to
 * 0x1DF, each line one pixel lower and to the right than the one before. */
void draw_window_separator(short x1, short x2, short x, short y, short y2)
{
    short v;

    set_color(0xF);
    draw_line(x1, y, x2, y);
    draw_line(x, y, x, y2);
    set_color(7);
    v = (short)(y + 1);
    draw_line(x1, v, x2, v);
    draw_line((short)(x + 1), v, (short)(x + 1), y2);
    set_color(8);
    v = (short)(y + 2);
    draw_line(x1, v, x2, v);
    draw_line((short)(x + 2), v, (short)(x + 2), y2);
    put_pixel(x, v, 7);
    put_pixel(x2, v, 7);
}

/* --- ../src/wip/uivolwip.c: a circle drawn twice -------------------------
 * The volume screen's ring: the midpoint circle draws its eight symmetric
 * pixels, and with `mode == 2` every row it crosses is also filled by adding
 * `add` to the pixels already there (a tint over the panel, not a fill).  The
 * row mask keeps the four horizontal spans from being added twice, which is
 * why the rows are remembered in a 480-byte array. */
void draw_circle_tinted(int mode, int cx, int cy, int r, int add, short color)
{
    unsigned char done[0x1E0];
    int row, j, d, i, end, x, y;
    unsigned char *p, *s;

    if (r > 0x280)
        r = 0x280;
    memset(done, 0, sizeof done);
    if (mode == 2) {
        end = cx + r;
        x = cx - r;
        if (x < 0)
            x = 0;
        if (end > 0x256)
            end = 0x255;
        s = get_pixel_addr((short)x, (short)cy);
        for (; x <= end; x++)
            put_pixel((short)x, (short)cy, (short)(*s++ + add));
        done[cy] = 1;
    }
    y = r;
    d = 3 - 2 * y;
    for (x = 1; x <= y; x++) {
        if (mode == 2) {
            row = cy - y;
            if (row >= 0 && !done[row]) {
                done[row] = 1;
                i = cx - x + 1;
                end = cx + x;
                if (i < 0)
                    i = 0;
                if (end > 0x255)
                    end = 0x255;
                p = get_pixel_addr((short)i, (short)row);
                for (j = i; j < end; j++, p++)
                    *p = (unsigned char)(*p + add);     /* ../src: *p++ += add */
            }
            row = cy + y;
            if (row <= 0x1DF && !done[row]) {
                done[row] = 1;
                i = cx - x + 1;
                end = cx + x;
                if (i < 0)
                    i = 0;
                if (end > 0x255)
                    end = 0x255;
                p = get_pixel_addr((short)i, (short)row);
                for (j = i; j < end; j++, p++)
                    *p = (unsigned char)(*p + add);     /* ../src: *p++ += add */
            }
            row = cy - x;
            if (row >= 0 && !done[row]) {
                done[row] = 1;
                i = cx - y + 1;
                end = cx + y;
                if (i < 0)
                    i = 0;
                if (end > 0x255)
                    end = 0x255;
                p = get_pixel_addr((short)i, (short)row);
                for (j = i; j < end; j++, p++)
                    *p = (unsigned char)(*p + add);     /* ../src: *p++ += add */
            }
            row = cy + x;
            if (row <= 0x1DF && !done[row]) {
                done[row] = 1;
                i = cx - y + 1;
                end = cx + y;
                if (i < 0)
                    i = 0;
                if (end > 0x255)
                    end = 0x255;
                p = get_pixel_addr((short)i, (short)row);
                for (j = i; j < end; j++, p++)
                    *p = (unsigned char)(*p + add);     /* ../src: *p++ += add */
            }
        }
        put_pixel((short)(cx + x), (short)(cy + y), color);
        put_pixel((short)(cx + x), (short)(cy - y), color);
        put_pixel((short)(cx - x), (short)(cy + y), color);
        put_pixel((short)(cx - x), (short)(cy - y), color);
        put_pixel((short)(cx + y), (short)(cy + x), color);
        put_pixel((short)(cx + y), (short)(cy - x), color);
        put_pixel((short)(cx - y), (short)(cy + x), color);
        put_pixel((short)(cx - y), (short)(cy - x), color);
        if (d < 0) {
            d = d + 4 * x + 6;
        } else {
            d = d + 4 * (x - y) + 10;
            y--;
        }
    }
}
