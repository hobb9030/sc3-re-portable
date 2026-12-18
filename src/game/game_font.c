/* The game's text module: font cache, metrics, glyphs. */
#include "game_font.h"

#include "game_draw.h"
#include "game_files.h"
#include "game_mem.h"
#include "game_text.h"
#include "game_video.h"

#include <stdio.h>
#include <string.h>

/* --- module state (../src/font.h) ---------------------------------------- */
struct font font_cache[2];
struct font *cur_font;
int text_x, text_y;
int text_color, text_bg, outline_color;
int tab_width;
int cursor_visible, cursor_w, cursor_h, cursor_half_w, cursor_half_h;
char graphics_mode;

/* --- ../src/font.c ------------------------------------------------------- */
void init_text_system(void)
{
    int i;

    cursor_visible = 0;
    for (i = 0; i < 2; i++) {
        font_cache[i].lru = 0;
        font_cache[i].id = -2;
        font_cache[i].widths = NULL;
        font_cache[i].kern = NULL;
        font_cache[i].bitmap = NULL;
    }
    tab_width = 24;
    text_color = 15;
    text_bg = 0;
    outline_color = -1;
    text_x = 0;
    text_y = 0;
    load_font(0);
}

void font_cache_free_slot(struct font *f)
{
    if (f->id != -2) {
        f->id = -2;
        if (f->widths) {
            mem_free(f->widths);
            f->widths = NULL;
        }
        if (f->kern) {
            mem_free(f->kern);
            f->kern = NULL;
        }
        if (f->bitmap) {
            mem_free(f->bitmap);
            f->bitmap = NULL;
        }
    }
    cur_font = font_cache;
}

void font_cache_free_all(void)
{
    int i;

    for (i = 0; i < 2; i++)
        font_cache_free_slot(&font_cache[i]);
}

struct font *font_cache_lru_slot(void)
{
    struct font *f = font_cache;
    int a = font_cache[0].lru;
    int b = font_cache[1].lru;

    if (b > a)
        f++;
    font_cache_free_slot(f);
    return f;
}

struct font *load_font(int n)
{
    int i, fh, size, retried;

    for (i = 0; i < 2; i++)
        font_cache[i].lru++;
    for (i = 0; i < 2; i++) {
        if (font_cache[i].id == (signed char)n && font_cache[i].lang == graphics_mode) {
            font_cache[i].lru = 0;
            cur_font = &font_cache[i];
            goto done;
        }
    }
    cur_font = font_cache_lru_slot();
    retried = 0;
    goto retry;
fail:
    font_cache_free_all();
    file_close(fh);
    if (retried)
        n = -1;
    else
        retried = 1;
retry:
    if (n == -1)
        fh = 0;
    else
        fh = open_asset_file(2, n);
    cur_font->lru = 0;
    cur_font->lang = graphics_mode;
    if (n == -1 || fh == 0) {
        cur_font->id = -1;
        cur_font->f5 = 0;
        cur_font->f6 = 0;
        cur_font->row_bytes = 0;
        cur_font->first = 0;
        cur_font->last = 255;
        cur_font->height = 0;
        cur_font->leading = 16;
        cur_font->width = 8;
        cur_font->gap = 0;
        cur_font->fe = 0;
        goto done;
    }
    cur_font->id = (signed char)n;
    cur_font->f5 = (char)file_getc(fh);
    cur_font->f6 = (signed char)file_getc(fh);
    cur_font->row_bytes = (signed char)file_getc(fh);
    cur_font->first = (unsigned char)file_getc(fh);
    cur_font->last = (unsigned char)file_getc(fh);
    cur_font->height = (signed char)file_getc(fh);
    cur_font->leading = (signed char)file_getc(fh);
    cur_font->width = (signed char)file_getc(fh);
    cur_font->gap = (signed char)file_getc(fh);
    cur_font->fe = (char)file_getc(fh);
    size = cur_font->last + 1;
    if (cur_font->width < 0) {
        if ((cur_font->widths = (signed char **)mem_alloc((unsigned)size)) == NULL)
            goto fail;
        mem_set_owner(cur_font->widths, 15);
        file_read(fh, *cur_font->widths, (unsigned)size);
    }
    if (cur_font->gap < 0) {
        if ((cur_font->kern = (signed char **)mem_alloc((unsigned)size)) == NULL)
            goto fail;
        mem_set_owner(cur_font->kern, 15);
        file_read(fh, *cur_font->kern, (unsigned)size);
    }
    size = (cur_font->last - cur_font->first + 1) * cur_font->row_bytes * cur_font->leading;
    if ((cur_font->bitmap = (unsigned char **)mem_alloc((unsigned)size)) == NULL)
        goto fail;
    mem_set_owner(cur_font->bitmap, 15);
    file_read(fh, *cur_font->bitmap, (unsigned)size);
    file_close(fh);
done:
    cursor_w = char_width('M');
    cursor_h = font_line_height();
    cursor_half_w = cursor_w / 2;
    cursor_half_h = cursor_h / 2;
    return cur_font;
}

struct font *current_font(void)
{
    return cur_font;
}

void load_font_palette(int n)
{
    struct font f;
    signed char mask[32];
    long fh, pos, i, size;
    unsigned char *p;

    if (n == -1)
        return;
    fh = open_asset_file(2, n);
    if (fh == 0)
        return;
    f.f5 = (char)file_getc(fh);
    f.f6 = (signed char)file_getc(fh);
    f.row_bytes = (signed char)file_getc(fh);
    f.first = (unsigned char)file_getc(fh);
    f.last = (unsigned char)file_getc(fh);
    f.height = (signed char)file_getc(fh);
    f.leading = (signed char)file_getc(fh);
    f.width = (signed char)file_getc(fh);
    f.gap = (signed char)file_getc(fh);
    f.fe = (char)file_getc(fh);
    pos = 10;
    if (f.f6 > 1) {
        size = f.last;
        size += 1;
        if (f.width < 0)
            pos += size;
        if (f.gap < 0)
            pos += size;
        pos += (f.last - f.first + 1) * f.row_bytes * f.leading;
        seek_asset(fh, (unsigned)pos);
        file_read(fh, mask, 32);
        p = palette_lut;
        for (i = 0; i < 256; i++, p += 3) {
            if (mask[i / 8] & (1 << (i % 8))) {
                file_read(fh, p, 3);
                palette_lut_changed();
            }
        }
    }
    file_close(fh);
}

int set_tab_width(int w)
{
    int old = tab_width;

    if (w > 0)
        tab_width = w;
    return old;
}

int font_line_height(void)
{
    if (cur_font->leading > 1)
        return cur_font->leading + cur_font->height;
    return 8;
}

int char_width(unsigned c)
{
    unsigned w;

    switch (c) {
    case 9:
        w = (unsigned)tab_width;
        break;
    case 10:
        w = 0;
        break;
    default:
        if (cur_font->gap < 0) {
            int k = cur_font->kern[0][c];

            w = (unsigned)(cur_font->widths[0][c] + ((k >> 4) & 15));
            w += (unsigned)(k & 15);
            if (outline_color >= 0)
                w++;
            return (int)w;
        }
        if (cur_font->width < 0)
            w = (unsigned)(cur_font->gap + cur_font->widths[0][c]);
        else
            w = (unsigned)(cur_font->width + cur_font->gap);
        break;
    }
    if (outline_color >= 0)
        w++;
    return (int)w;
}

int text_width(unsigned char *s)
{
    int w = 0;

    s = text_get(s);
    if (s == NULL)
        return 0;
    while (*s)
        w += char_width(*s++);
    return w;
}

void get_text_colors(int *fg, int *bg)
{
    *fg = text_color;
    *bg = text_bg;
}

void set_text_colors(int fg, int bg)
{
    text_color = fg;
    text_bg = bg;
}

int set_text_outline_color(int c)
{
    int old = outline_color;

    outline_color = c;
    return old;
}

void get_text_pos(int *x, int *y)
{
    if (x)
        *x = text_x;
    if (y)
        *y = text_y;
}

void set_text_pos(int x, int y)
{
    text_x = x;
    text_y = y;
}

void draw_text(unsigned char *s)
{
    s = text_get(s);
    if (s == NULL)
        return;
    if (cur_font->id == -1) {
        fprintf(stderr, "%s", (char *)s);
        return;
    }
    while (*s)
        draw_glyph(*s++);
}

void draw_text_shadowed(int color, int x, int y, unsigned char *s)
{
    text_x = x + 1;
    text_y = y + 1;
    text_color = 0;
    text_bg = -1;
    draw_text(s);
    text_color = color;
    text_x = x;
    text_y = y;
    draw_text(s);
}

/* --- ../src/wip/draw_glyph.c --------------------------------------------- */
void draw_glyph(int c)
{
    unsigned char *src, *p;
    unsigned bits, mask, omask, cur, prev;
    short y0;
    int w, adv, h, k, row_bytes, rowlen, n, y, row;

    y0 = (short)text_y;
    if (cursor_visible)
        text_cursor_invert();
    switch (c) {
    case 9:
        text_x += tab_width - text_x % tab_width;
        if (text_x < 639)
            break;
        /* fall through: past the right edge */
    case 10:
        text_x = 0;
        text_y += cursor_h;
        break;
    default:
        w = cur_font->width < 0 ? cur_font->widths[0][c] : cur_font->width;
        if (cur_font->gap < 0) {
            k = cur_font->kern[0][c];
            adv = w + ((k >> 4) & 15) + (k & 15);
        } else {
            adv = w + cur_font->gap;
        }
        if (text_x < 0 || text_y < 0 || 639 - w < text_x || 479 - cursor_h < text_y)
            break;
        h = cur_font->leading;
        if (text_bg >= 0 && outline_color < 0) {
            set_color((short)text_bg);
            fill_rect_engine((short)text_x, (short)text_y, (short)(text_x + adv - 1),
                             (short)(text_y + cursor_h - 1), 2);
        }
        if (cur_font->gap < 0) {
            k = (k >> 4) & 15;
            text_x += k;
            adv -= k;
        }
        if (c >= cur_font->first && c <= cur_font->last) {
            src = *cur_font->bitmap + (c - cur_font->first) * cur_font->row_bytes * h;
            row_bytes = cur_font->row_bytes;
            if (cur_font->f6 == 1)
                rowlen = (w + 7) / 8;
            else
                rowlen = w;
            p = get_pixel_addr((short)text_x, (short)text_y);
            if (outline_color < 0) {
                for (y = h; y > 0; y--) {
                    if (cur_font->f6 == 1) {
                        n = w;
                        while (n > 0) {
                            bits = *src++;
                            for (mask = 0x80; mask && n > 0; mask >>= 1) {
                                if (bits & mask)
                                    *p = (unsigned char)text_color;
                                p++;
                                n--;
                            }
                        }
                    } else {
                        for (n = w; n > 0; n--) {
                            bits = *src++;
                            if (bits != 0xFF)
                                *p = (unsigned char)bits;
                            p++;
                        }
                    }
                    src += row_bytes - rowlen;
                    p += screen_pitch - w;
                }
            } else {
                w += 2;
                h += 2;
                for (row = 0; row < h; row++) {
                    if (cur_font->f6 == 1) {
                        prev = 0;
                        cur = 0;
                        if (row > 1)
                            cur = src[-row_bytes];
                        if (row < h - 1)
                            cur |= *src;
                        if (row > 0 && row < h - 2)
                            cur |= src[row_bytes];
                        if (row > 0 && row < h - 1) {
                            bits = *src++;
                        } else {
                            src++;
                            bits = 0;
                        }
                        if ((prev & 3) || (cur & 0x80))
                            *p = (unsigned char)outline_color;
                        n = w - 1;
                        p++;
                        while (n > 0) {
                            if (bits & 0x80)
                                *p = (unsigned char)text_color;
                            else if ((prev & 1) || (cur & 0xC0))
                                *p = (unsigned char)outline_color;
                            omask = 0xE0;
                            mask = 0x40;
                            p++;
                            n--;
                            for (; mask > 1 && n > 0; omask >>= 1, mask >>= 1, p++, n--) {
                                if (bits & mask)
                                    *p = (unsigned char)text_color;
                                else if (cur & omask)
                                    *p = (unsigned char)outline_color;
                            }
                            if (n > 0) {
                                prev = cur;
                                cur = 0;
                                if (n >= 3) {
                                    if (row > 1)
                                        cur = src[-row_bytes];
                                    if (row < h - 1)
                                        cur |= *src;
                                    if (row > 0 && row < h - 2)
                                        cur |= src[row_bytes];
                                }
                                if (bits & 1)
                                    *p = (unsigned char)text_color;
                                else if ((prev & 3) || (cur & 0x80))
                                    *p = (unsigned char)outline_color;
                                n--;
                                p++;
                                if (n > 1) {
                                    if (row > 0 && row < h - 1) {
                                        bits = *src++;
                                    } else {
                                        src++;
                                        bits = 0;
                                    }
                                } else {
                                    bits = 0;
                                }
                            }
                        }
                        p += screen_pitch - w;
                        if (row > 0)
                            src += row_bytes - rowlen;
                        else
                            src -= rowlen;
                    } else {
                        for (n = w; n > 0; n--) {
                            bits = *src++;
                            if (bits != 0xFF)
                                *p = (unsigned char)bits;
                            p++;
                        }
                    }
                }
            }
        }
        text_x += adv;
        if (outline_color >= 0)
            text_x++;
    }
    if (cursor_visible)
        text_cursor_invert();
    mark_dirty_rows(y0, (short)(text_y + cursor_h - 1));
}

/* --- ../src/fontcur.c ---------------------------------------------------- */
void text_cursor_invert(void)
{
    xor_rect((short)text_x, (short)text_y, cursor_w, cursor_h, 15);
}

int text_cursor_set_visible(int v)
{
    int old = cursor_visible;

    if (old != v)
        text_cursor_invert();
    cursor_visible = v;
    return old;
}
