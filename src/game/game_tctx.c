/* The game's text contexts, portable.  See game_tctx.h for what is ported.
 *
 * Everything here is taken from ../src (byte-exact C) or from the drafts in
 * ../src/wip (behaviour-checked with Tools/rebuild/equiv.py; text_context_write
 * and text_printf were additionally run against the original in unicorn).  The
 * porting tax of PORTING.md applies: the strings that the original reads out of
 * the game's _DATA (0x0AC4A4..0x0AC4C8) become literals with the same bytes, the
 * region records lose the fields only the unported UI list uses, and the
 * allocations of the original's region lists are plain malloc/realloc/free
 * instead of the game's movable-block pool (`mem_set_owner` bookkeeping is a
 * crash reporter, not behaviour).
 */
#include "game_tctx.h"

#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_sprite.h"
#include "game_text.h"
#include "game_video.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- ../src/tctx.h, the per-context state --------------------------------- */
int text_ctx_count;
int text_ctx_cur = -1;
int ctx_cur_x[TEXT_CTX_MAX];
int ctx_cur_y[TEXT_CTX_MAX];
int ctx_wrap[TEXT_CTX_MAX];
char ctx_buf[TEXT_CTX_MAX][TEXT_CTX_BUF];
int ctx_left[TEXT_CTX_MAX];
int ctx_y[TEXT_CTX_MAX];
int ctx_dirty[TEXT_CTX_MAX];
int ctx_bottom[TEXT_CTX_MAX];
int ctx_x[TEXT_CTX_MAX];
int ctx_w[TEXT_CTX_MAX];
int ctx_bg[TEXT_CTX_MAX];
int ctx_font[TEXT_CTX_MAX];
int ctx_fg[TEXT_CTX_MAX];
int ctx_more[TEXT_CTX_MAX];

/* The strings of the original's data object, byte for byte:
 *   0x0AC4A4 "- MORE -"  0x0AC4B4 " "  0x0AC4B8 "<NULL>\n"  0x0AC4C0 ""
 * (the self tests read the image and compare, so a wrong literal fails). */
static const char more_mark[] = "- MORE -";
static const char space_buf[] = " ";
/* Writable arrays, not `const`: `draw_text_range`/`text_width_range` put a
 * temporary NUL into the string they are given (`../src/tctxrng.c`), and the
 * original's strings are bytes of `_DATA`.  As `const char[]` these two lived in
 * `.rdata` and the write was an access violation - the story tests' crash. */
static char null_text[] = "<NULL>\n";
static char empty_text[] = "";

/* --- the region lists, 0x079A00-0x079F40 -------------------------------- */
static struct text_region *region_list[TEXT_CTX_MAX];   /* 0x117AE4 */
static int region_count[TEXT_CTX_MAX];                  /* 0x117ABC */
static int region_color = 15;                           /* 0x117B18 */

/* 0x07B420, called by pop_text_context: the original also drops the entry of
 * the UI list module (0x07B040, not ported) and recounts its two cursor slots.
 * The list itself lives in 0x117B70 (ten dwords, FUN_0007B4A0) with its state
 * in 0xDDF00/04/08/0C/10, so the bookkeeping is kept here; nothing in this layer
 * reads it back. */
static int ui_list_entry[TEXT_CTX_MAX] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int ui_list_cur = -1;
static int ui_list_count;
static int ui_list_x = -1, ui_list_y = -1, ui_list_z = -1;

void text_region_reset(void)
{
    int i;

    for (i = 0; i < TEXT_CTX_MAX; i++) {
        free(region_list[i]);
        region_list[i] = NULL;
        region_count[i] = 0;
    }
    region_color = 15;
    /* 0x117B24 = 0x1A is a field of the UI list module, not of this layer. */
}

int text_region_color(int c)
{
    int old = region_color;

    region_color = c;
    return old;
}

int text_region_count(int n)
{
    if (n < 0 || n >= TEXT_CTX_MAX)
        return 0;
    return region_count[n];
}

const struct text_region *text_region_get(int n, int index)
{
    if (n < 0 || n >= TEXT_CTX_MAX || index < 0 || index >= region_count[n])
        return NULL;
    return &region_list[n][index];
}

/* 0x079A80: paint one record.  The **flags byte decides the paint**, not the
 * type - and that is the one thing the port had inverted.  The disassembly of
 * sub_079A80 (the body `../src` does not have; its callers do) copies the
 * 0x20-byte record to the stack and then reads `byte [esp+1]` - the record's
 * *second* byte, the push's `b` argument - comparing it with 1 and 2: 1 fills
 * the interior in the region colour, 2 fills it in colour 13, anything else
 * draws nothing.  The first byte (the push's `a` argument) is only the jump
 * table selector of sub_079B80 (types 0/1 -> this routine, 4 -> the sprite,
 * 2/5 and 3/6 -> the UI list's cases).  The port painted by the *type*, so
 * every text context pushed as `(…, 1, 0)` - every push_text_context call,
 * the dialogue's line band included - painted its rectangle, while the
 * original leaves it transparent over whatever the screen drew: the reference
 * dialogue frame (docs/img/dialog.png) shows the text band over the picture,
 * with no fill. */
void text_region_draw(int n, int index)
{
    const struct text_region *r = text_region_get(n, index);

    if (r == NULL || (r->flags & TEXT_REGION_HIDDEN))
        return;
    if (r->flags == 1) {
        set_color((short)region_color);
        fill_rect(2, r->x + 1, r->y + 1, r->x2 - 1, r->y2 - 1);
        set_color(0);
    } else if (r->flags == 2) {
        set_color(13);
        fill_rect(2, r->x + 1, r->y + 1, r->x2 - 1, r->y2 - 1);
        set_color(0);
    } else {
        return;
    }
    fill_rect(1, r->x, r->y, r->x2, r->y2);
}

/* 0x079B80: append a record to context n's list and draw it if it is a panel.
 * Returns the index of the record, or -1 when the context does not exist.  The
 * original grows the list by exactly one record each time and does not check the
 * allocation; the port checks and rolls the count back instead of crashing. */
int text_region_push(int n, int x, int y, int x2, int y2, int type, int flags)
{
    struct text_region *list;
    int index;

    if (n < 0 || n >= text_ctx_count)
        return -1;
    index = region_count[n]++;
    if (index == 0) {
        list = (struct text_region *)malloc(sizeof(*list));
    } else {
        list = (struct text_region *)realloc(region_list[n],
                                             ((size_t)index + 1) * sizeof(*list));
    }
    if (list == NULL) {
        region_count[n]--;
        return -1;
    }
    region_list[n] = list;
    list[index].type = (unsigned char)type;
    list[index].flags = (unsigned char)flags;
    list[index].x = x;
    list[index].y = y;
    list[index].x2 = x2;
    list[index].y2 = y2;
    switch (type) {
    case 0:
    case TEXT_REGION_PANEL:          /* types 0 and 1 -> 0x079A80, which paints
                                      * only when the *flags* byte is 1 or 2 */
        text_region_draw(n, index);
        break;
    default:
        /* 2, 5 and 3, 6 are the UI list's cases (0x079CB2/0x079C95) and 4 the
         * captured-sprite one; they are never pushed from this layer. */
        break;
    }
    return index;
}

/* 0x079CC0: drop the records from `from` on and shrink the list.  The original
 * frees the block a type-3 record holds (0x07AC00); no such record can exist
 * here, so that part is not reproduced. */
void text_region_pop(int n, int from)
{
    struct text_region *list;

    if (n < 0 || n >= text_ctx_count)
        return;
    if (from < 0 || from > region_count[n])
        return;
    if (from == 0) {
        free(region_list[n]);
        region_list[n] = NULL;
    } else {
        list = (struct text_region *)realloc(region_list[n], ((size_t)from + 1) * sizeof(*list));
        if (list != NULL)
            region_list[n] = list;
    }
    region_count[n] = (signed char)from;        /* the original stores a char */
}

/* 0x079F40: repaint the whole rectangle of a record in the region colour, with
 * the draw bracket of the original (draw_begin_rect/draw_end) around it. */
void text_region_clear(int n, int index)
{
    const struct text_region *r = text_region_get(n, index);

    if (r == NULL)
        return;
    set_color((short)region_color);
    draw_begin_rect((short)r->x, (short)r->y, (short)r->x2, (short)r->y2);
    fill_rect(2, r->x, r->y, r->x2, r->y2);
    draw_end();
}

/* The bookkeeping of 0x07B420 (see the comment at the state). */
static void ui_list_reset(int n)
{
    int i;

    if (n < 0 || n >= TEXT_CTX_MAX)
        return;
    ui_list_entry[n] = -1;
    if (n == ui_list_cur)
        ui_list_cur = -1;
    ui_list_count = 0;
    for (i = 0; i < 2; i++) {           /* the original's loop covers two slots */
        if (ui_list_entry[i] != -1) {
            ui_list_count = i + 1;
            if (ui_list_cur < 0)
                ui_list_cur = i;
        }
    }
    ui_list_x = -1;
    ui_list_y = -1;
    ui_list_z = -1;
}

/* --- ../src/tctx.c ------------------------------------------------------- */
void text_contexts_reset(void)
{
    int i;

    text_ctx_count = 0;
    for (i = 0; i < TEXT_CTX_MAX; i++)
        ctx_w[i] = 0;
    text_region_reset();
}

/* --- ../src/tctxpush.c --------------------------------------------------- */
int push_text_context(int x, int y, int x2, int y2)
{
    int n;

    if (text_ctx_count == TEXT_CTX_MAX)
        return -1;
    n = text_ctx_count++;
    ctx_font[n] = current_font()->id;
    get_text_colors(&ctx_fg[n], &ctx_bg[n]);
    ctx_x[n] = x;
    ctx_y[n] = y;
    ctx_w[n] = x2;
    ctx_bottom[n] = y2;
    ctx_left[n] = x;
    ctx_wrap[n] = x2;
    ctx_cur_x[n] = cursor_half_w;
    ctx_cur_y[n] = cursor_half_h;
    ctx_more[n] = -1;
    ctx_dirty[n] = 0;
    ctx_buf[n][0] = 0;
    text_region_push(n, x, y, x2, y2, TEXT_REGION_PANEL, 0);
    if (text_ctx_cur < 0)
        text_ctx_cur = n;
    return n;
}

/* --- ../src/tctxsel.c ---------------------------------------------------- */
void set_text_context(int n, int font, int fg, int bg)
{
    if (n < 0 || n >= text_ctx_count)
        return;
    ctx_font[n] = font;
    ctx_fg[n] = fg;
    ctx_bg[n] = bg;
    load_font(font);
    set_text_colors(fg, bg);
}

void text_context_box(int n, int flags)
{
    if (n < 0 || n >= text_ctx_count)
        return;
    draw_box(ctx_x[n], ctx_y[n], ctx_w[n], ctx_bottom[n], flags);
}

void pop_text_context(int n)
{
    int old, i;

    if (n < 0 || n >= text_ctx_count)
        return;
    ui_list_reset(n);
    text_region_pop(n, 0);
    /* The reconstruction's two lines: text_ctx_cur is set to n and then cleared
     * by the very next test, so the effect is always -1 (the `old` branch is
     * unreachable - Watcom's code shape, kept as it is). */
    old = text_ctx_cur;
    text_ctx_cur = n;
    if (text_ctx_cur == n)
        text_ctx_cur = -1;
    else
        text_ctx_cur = old;
    text_ctx_count = 0;
    ctx_w[n] = 0;
    for (i = 0; i < TEXT_CTX_MAX; i++)
        if (ctx_w[i])
            text_ctx_count = i + 1;
}

void text_contexts_close(int clear)
{
    int i;

    if (clear)
        clear_screen(0);
    for (i = 0; i < text_ctx_count; i++) {
        text_ctx_cur = i;
        ctx_w[i] = 0;
        ui_list_reset(i);
        text_region_pop(i, 0);
    }
    text_ctx_count = 0;
    text_ctx_cur = -1;
}

void text_context_restore(int n)
{
    int old;

    if (n < 0)
        n = text_ctx_cur;
    if (n < 0 || n >= text_ctx_count)
        return;
    load_font(ctx_font[n]);
    ctx_cur_x[n] = cursor_half_w;
    ctx_cur_y[n] = cursor_half_h;
    ctx_more[n] = -1;
    old = text_region_color(ctx_bg[n]);
    /* 0x079E80 was never decompiled: like 0x079F40 it repaints the context's
     * rectangle in the region colour, which is what a restored screen wants. */
    text_region_clear(n, 0);
    text_region_color(old);
}

void text_context_activate(int n)
{
    int old;

    if (n < 0)
        n = text_ctx_cur;
    if (n < 0 || n >= text_ctx_count)
        return;
    load_font(ctx_font[n]);
    ctx_cur_x[n] = cursor_half_w;
    ctx_cur_y[n] = cursor_half_h;
    ctx_more[n] = -1;
    old = text_region_color(ctx_bg[n]);
    text_region_clear(n, 0);
    text_region_color(old);
}

void text_context_get_origin(int n, int *x, int *y)
{
    if (n < 0 || n >= text_ctx_count) {
        *x = 0;
        *y = 0;
        return;
    }
    *x = ctx_x[n];
    *y = ctx_y[n];
}

void text_context_get_cursor(int n, int *x, int *y)
{
    if (n < 0 || n >= text_ctx_count) {
        *x = 0;
        *y = 0;
        return;
    }
    *x = ctx_cur_x[n];
    *y = ctx_cur_y[n];
}

void text_context_set_indent(int n, int x, int y)
{
    if (n < 0)
        n = text_ctx_cur;
    if (n < 0 || n >= text_ctx_count)
        return;
    ctx_cur_x[n] = x;
    ctx_cur_y[n] = y;
    set_text_pos(ctx_left[n] + x, y + ctx_y[n]);
}

int text_context_select(int n)
{
    int old;

    if (n == -1)
        return text_ctx_cur;
    if (n < 0 || n >= text_ctx_count)
        return text_ctx_cur;
    old = text_ctx_cur;
    text_ctx_cur = n;
    load_font(ctx_font[n]);
    return old;
}

void text_context_mark(int on)
{
    if (text_ctx_cur >= 0 && on)
        ctx_dirty[text_ctx_cur] = 1;
}

int text_context_take(void)
{
    int d;

    if (text_ctx_cur < 0)
        return 0;
    d = ctx_dirty[text_ctx_cur];
    if (d) {
        text_context_flush();
        ctx_dirty[text_ctx_cur] = 0;
    }
    return d;
}

void text_context_flush(void)
{
    if (text_ctx_cur < 0 || ctx_dirty[text_ctx_cur] == 0)
        return;
    ctx_dirty[text_ctx_cur] = 0;
    text_context_write(text_ctx_cur, (unsigned char *)ctx_buf[text_ctx_cur]);
    ctx_buf[text_ctx_cur][0] = 0;
    ctx_dirty[text_ctx_cur] = 1;
}

void text_context_set_more(void)
{
    if (text_ctx_cur < 0)
        return;
    load_font(ctx_font[text_ctx_cur]);
    ctx_more[text_ctx_cur] = ctx_cur_y[text_ctx_cur] - cursor_half_h;
}

void text_context_no_more(void)
{
    if (text_ctx_cur < 0)
        return;
    ctx_more[text_ctx_cur] = -1;
}

void text_context_set_margins(int left, int right)
{
    int n = text_ctx_cur;

    if (n < 0)
        return;
    load_font(ctx_font[n]);
    text_context_flush();
    if (left >= 0) {
        left = left * cursor_w + ctx_x[n];
        ctx_cur_x[n] -= left - ctx_left[n];
        if (ctx_cur_x[n] < cursor_half_w)
            ctx_cur_x[n] = cursor_half_w;
        ctx_left[n] = left;
    }
    if (right >= 0)
        ctx_wrap[n] = ctx_w[n] - right * cursor_w;
}

/* --- ../src/tctxrng.c ---------------------------------------------------- */
void draw_text_range(unsigned char *s, unsigned char *e)
{
    unsigned char c;

    if (s < e) {
        c = *e;
        *e = 0;
        draw_text(s);
        *e = c;
    }
}

int text_width_range(unsigned char *s, unsigned char *e)
{
    unsigned char c;
    int w;

    if (s <= e) {
        c = *e;
        *e = 0;
        w = text_width(s);
        *e = c;
        return w;
    }
    return 0;
}

/* --- ../src/wip/tctxwip.c: text_context_newline -------------------------- */
int text_context_newline(int n)
{
    int x, y, top, bottom;

    bottom = ctx_bottom[n];
    top = ctx_y[n];
    x = ctx_left[n] + cursor_half_w;
    if (bottom - top - cursor_h * 2 < ctx_cur_y[n])
        scroll_rect_up(cursor_h, ctx_x[n] + cursor_half_w, cursor_half_h + top, ctx_w[n] - 1,
                       bottom - cursor_half_h);
    else
        ctx_cur_y[n] += cursor_h;
    ctx_cur_x[n] = cursor_half_w;
    if (bottom - top - cursor_h * 2 < ctx_cur_y[n]) {
        y = top + ctx_cur_y[n];
        if (ctx_more[n] >= cursor_h) {
            ctx_more[n] -= cursor_h;
        } else if (ctx_more[n] != -1) {
            ctx_more[n] = ctx_cur_y[n] - cursor_half_h - cursor_h;
            set_text_pos(x, y);
            hook_text_pages++;
            draw_text((unsigned char *)more_mark);
            draw_end();
            /* the original spins until an event arrives and then takes a key:
             * the port has no event loop yet, so poll_event stands in and the
             * page break does not block (see game_hooks.h) */
            while (!poll_event())
                ;
            poll_key();
            draw_begin();
            set_color((short)(text_bg < 0 ? 0 : text_bg));
            fill_rect(2, x, y, text_width((unsigned char *)more_mark) + x - 1, y + cursor_h - 1);
        }
    } else {
        y = top + ctx_cur_y[n];
    }
    set_text_pos(x, y);
    return 0;
}

/* --- ../src/wip/txtwip2.c: text_context_write ---------------------------- */
int text_context_write(int n, unsigned char *s)
{
    char buf[128];
    int top, cursor, left, count;
    signed char *p, *e;
    int w, avail, x;

    if (n < 0 || n >= text_ctx_count)
        return 0;
    draw_begin();
    cursor = text_cursor_set_visible(0);
    if (ctx_dirty[n]) {
        /* The original copies without a length check into this 128-byte local;
         * with a long s that overflows its stack frame.  The port stops at the
         * buffer, which changes nothing for the short words the buffer is for. */
        strcpy(buf, ctx_buf[n]);
        strncat(buf, (char *)s, sizeof(buf) - strlen(buf) - 1);
        ctx_buf[n][0] = 0;
        p = (signed char *)buf;
    } else {
        p = (signed char *)s;
    }
    left = ctx_left[n];
    top = ctx_y[n];
    load_font(ctx_font[n]);
    set_text_colors(ctx_fg[n], ctx_bg[n]);
    set_text_pos(left + ctx_cur_x[n], top + ctx_cur_y[n]);
    count = 0;
    e = p;                      /* an empty s leaves e unwritten in the original */
    if (*p) {
        do {
            for (e = p; *e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\v' && *e != '-';
                 e++)
                ;
            if (*e == 0 && ctx_dirty[n])
                break;          /* keep the unfinished word for the next call */
            if (*e == '-')
                e++;
            w = text_width_range((unsigned char *)p, (unsigned char *)e);
            avail = ctx_w[n] - left - cursor_half_w;
            if (w > avail - cursor_half_w) {
                avail -= ctx_cur_x[n];
                w = 0;
                for (e = p; *e && w + char_width(*e) <= avail; e++)
                    w += char_width(*e);
            } else {
                avail -= ctx_cur_x[n];
                if (w > avail) {
                    count += avail / cursor_w;
                    if (text_context_newline(n))
                        goto out;
                }
            }
            draw_text_range((unsigned char *)p, (unsigned char *)e);
            x = ctx_cur_x[n] + w;
            ctx_cur_x[n] = x;
            count += e - p;
            switch ((unsigned char)*e) {
            case '\t':
                p = ++e;
                if (ctx_w[n] - left - x - cursor_half_w > tab_width) {
                    w = tab_width * ((ctx_cur_x[n] - cursor_half_w) / tab_width + 1);
                    ctx_cur_x[n] = cursor_half_w + w;
                    count += w / cursor_w;
                    set_text_pos(left + ctx_cur_x[n], top + ctx_cur_y[n]);
                }
                break;
            case '\n':
            case '\v':
                e++;
                w = text_context_newline(n);
                p = e;
                if (w)
                    goto out;
                break;
            case ' ':
                w = char_width(' ');
                avail = ctx_w[n] - left - ctx_cur_x[n] - cursor_half_w;
                p = ++e;
                if (w <= avail) {
                    draw_text((unsigned char *)space_buf);
                    ctx_cur_x[n] += w;
                    count++;
                } else {
                    if (text_context_newline(n))
                        goto out;
                }
                break;
            default:
                p = e;
            }
        } while (*p);
    }
    if (p < e) {
        if (ctx_dirty[n] && (unsigned)(e - p) < TEXT_CTX_BUF) {
            strcpy(ctx_buf[n], (char *)p);
        } else {
            draw_text((unsigned char *)p);
            ctx_cur_x[n] += text_width((unsigned char *)p);
            count += e - p;
        }
    }
    if (ctx_w[n] - left - cursor_half_w <= ctx_cur_x[n] && cursor)
        text_context_newline(n);
out:
    set_text_pos(left + ctx_cur_x[n], top + ctx_cur_y[n]);
    text_cursor_set_visible(cursor);
    draw_end();
    return count;
}

/* --- ../src/tctxputc.c --------------------------------------------------- */
void text_context_putc(int c)
{
    c &= 0xFF;
    text_context_write(text_ctx_cur, (unsigned char *)&c);
}

/* --- ../src/wip/txtwip2.c: text_printf ----------------------------------- */
void text_printf(char *fmt, ...)
{
    char out[80];
    signed char spec[16];
    int near_, lng, far_;
    va_list ap;
    char *fmt0;
    char save = 0;
    int len, pad, brk;
    int i;
    int d;
    int k;
    int width;
    int left;
    signed char *q;
    signed char *s;

    if (text_ctx_cur < 0)
        return;
    fmt0 = fmt;
    fmt = (char *)text_get((unsigned char *)fmt);
    if (fmt == NULL) {
        text_context_write(text_ctx_cur, (unsigned char *)null_text);
        return;
    }
    if (*fmt == 0) {
        text_context_write(text_ctx_cur, (unsigned char *)empty_text);
        return;
    }
    va_start(ap, fmt);
    brk = -1;
    k = 0;
    for (i = 0; fmt[i]; i++) {
        if (fmt[i] == '%') {
            far_ = 0;
            near_ = 0;
            lng = 0;
            if (k > 0) {
                out[k] = 0;
                text_context_write(text_ctx_cur, (unsigned char *)out);
                k = 0;
            }
            out[0] = 0;
            q = spec;
            *q++ = fmt[i++];
            left = 0;
            switch (fmt[i]) {
            case '-':
                left = 1;
                /* fall through */
            case '+':
                *q++ = fmt[i++];
            }
            width = 0;
            while ((d = isdigit((unsigned char)fmt[i])) != 0) {
                width = width * 10 + fmt[i] - '0';
                *q++ = fmt[i++];
            }
            if (fmt[i] == '.') {
                *q++ = fmt[i++];
                while (isdigit((unsigned char)fmt[i]))
                    *q++ = fmt[i++];
            }
            switch (fmt[i]) {
            case 'F':
                far_ = 1;
                *q = fmt[i];
                q++;
                i++;
                break;
            case 'N':
                near_ = 1;
                *q = fmt[i];
                q++;
                i++;
                break;
            case 'L':
            case 'h':
            case 'l':
                lng = 1;
                *q++ = fmt[i++];
                break;
            }
            *q++ = fmt[i];
            *q = 0;
            switch (fmt[i]) {
            case 'X':
            case 'c':
            case 'd':
            case 'i':
            case 'o':
            case 'u':
            case 'x':
                if (lng)
                    sprintf(out, (char *)spec, va_arg(ap, long));
                else
                    sprintf(out, (char *)spec, va_arg(ap, int));
                if (out[0])
                    text_context_write(text_ctx_cur, (unsigned char *)out);
                break;
            case 'p':
                sprintf(out, (char *)spec, va_arg(ap, void *));
                if (out[0])
                    text_context_write(text_ctx_cur, (unsigned char *)out);
                break;
            case 's':
                if (far_ || near_)
                    s = va_arg(ap, signed char *);
                else
                    s = va_arg(ap, signed char *);
                if (!near_)
                    s = (signed char *)text_get((unsigned char *)s);
                if (s != NULL) {
                    len = (int)strlen((char *)s);
                    if (!left && len < width) {
                        pad = width - len;
                        while (pad-- >= 0)      /* one space too many: as in the original */
                            text_context_putc(' ');
                        k = 0;  /* only here: k keeps its value otherwise - as in the
                                 * original (a %-Ns with padding leaves k at -2) */
                    }
                    while (*s) {
                        out[k++] = (char)*s++;
                        switch ((unsigned char)*s) {
                        case 0:
                        case '\n':
                        case '\v':
                        case ' ':
                            break;
                        default:
                            if (k < (int)sizeof(out) - 1)
                                continue;
                        }
                        out[k] = 0;
                        text_context_write(text_ctx_cur, (unsigned char *)out);
                        k = 0;
                    }
                    if (left && len < width) {
                        /* The index of out[] serves as the counter, so the original
                         * leaves k at -2 and the next character of fmt is written two
                         * bytes *before* out[] - a stack corruption in the original.
                         * The port keeps the padding (one space too many, as above)
                         * and pins k to 0 instead of reproducing the overflow. */
                        k = width - len;
                        while (k-- >= 0)
                            text_context_putc(' ');
                        k = 0;
                    }
                }
                if (!near_)
                    fmt = (char *)text_get((unsigned char *)fmt0);  /* s's text may have replaced it */
                break;
            }
            if (strchr("cdiouxXps", fmt[i]) != NULL)
                continue;
        }
        if (k >= (int)sizeof(out) - 1) {
            if (brk >= 0) {
                save = out[brk];
                out[brk] = 0;
            } else {
                out[k] = 0;
            }
            text_context_write(text_ctx_cur, (unsigned char *)out);
            if (brk >= 0) {
                out[brk] = save;
                k -= brk;
                memmove(out, out + brk, (size_t)k);
            } else {
                k = 0;
            }
            brk = -1;
        }
        out[k++] = fmt[i];
        switch (fmt[i]) {
        case ' ':
        case '-':
        case '\n':
        case '\v':
            brk = k;
        }
    }
    if (k > 0) {
        out[k] = 0;
        text_context_write(text_ctx_cur, (unsigned char *)out);
    }
    va_end(ap);
}

/* --- ../src/wip/tctxout.c: text_wrap_height ------------------------------ */
int text_wrap_height(char *s, int x, int y, int w)
{
    signed char *p, *e;
    int lines, cx, wdt, t, full, avail, part, lim, rem, sw;

    lines = 1;
    cx = cursor_half_w;
    p = (signed char *)text_get((unsigned char *)s);
    if (p == NULL)
        return y;               /* an id that does not resolve: no text, no height */
    if (*p) {
        avail = w - x;
        do {
            for (e = p; *e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\v' && *e != '-';
                 e++)
                ;
            if (*e == '-')
                e++;
            wdt = text_width_range((unsigned char *)p, (unsigned char *)e);
            lim = avail - cursor_half_w;
            full = lim - cursor_half_w;
            part = lim - cx;
            if (wdt > full) {
                wdt ^= wdt;
                t = part;
                for (e = p; *e && wdt + char_width(*e) <= t; e++)
                    wdt += char_width(*e);
            } else if (wdt > part) {
                lines++;
                cx = cursor_half_w;
            }
            cx += wdt;
            rem = avail - cx;
            switch ((unsigned char)*e) {
            case '\t':
                p = ++e;
                if (rem - cursor_half_w > tab_width)
                    cx = tab_width * ((cx - cursor_half_w) / tab_width + 1) + cursor_half_w;
                break;
            case '\n':
            case '\v':
                cx = cursor_half_w;
                p = ++e;
                lines++;
                break;
            case ' ':
                p = ++e;
                sw = char_width(' ');
                if (sw <= rem - cursor_half_w) {
                    cx += sw;
                } else {
                    cx = cursor_half_w;
                    lines++;
                }
                break;
            default:
                p = e;
            }
        } while (*p);
    }
    return cursor_h * lines + y;
}

/* ======================================================================== */
/* ../src/wip/tctxout.c, tctxbcl.c and tinline.c: the text boxes and the     */
/* line input.  A box saves the screen under it, pushes a text context, draws */
/* its frame and writes the text into it; closing pops the context and paints */
/* the saved screen back.  One box at a time (`text_box_ctx[1]`).            */
/* ======================================================================== */
#define TEXT_BOX_MAX 1

static int text_box_depth;
static int text_box_ctx[TEXT_BOX_MAX];
static struct sprite text_box_bg[TEXT_BOX_MAX];
static int text_box_cursor;

/* ../src/tctxbcl.c:6 - close the box of text_box_open and restore the screen */
void text_box_close(void)
{
    if (text_box_depth <= 0)
        return;
    text_box_depth--;
    draw_begin();
    pop_text_context(text_box_ctx[text_box_depth]);
    push_draw_origin(0, 0);
    draw_sprite(&text_box_bg[text_box_depth]);
    sprite_free(&text_box_bg[text_box_depth]);
    pop_draw_origin();
    text_context_write(text_ctx_cur, (unsigned char *)empty_text);
    if (text_box_depth == 0)
        text_cursor_set_visible(text_box_cursor);
    draw_end();
}

/* ../src/wip/tctxout.c:144 - open a box with `fmt` in it.  (-1, -1) centres it.
 * The size is measured from the text: the widest line plus a character cell, the
 * line count times the cell height plus two rows and a pixel.  Returns the
 * context's index, or -1 when all ten are in use. */
int text_box_open(int x, int y, char *fmt, ...)
{
    char buf[0x200];
    signed char *p;
    va_list ap;
    int n, old, w, h, lw, x1, y1, x2, y2;

    if (text_box_depth >= TEXT_BOX_MAX)
        text_box_close();
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (text_ctx_count == TEXT_CTX_MAX)
        return -1;
    load_font(1);
    set_text_colors(15, -1);
    w = 0;
    h = 0;
    lw = 0;
    for (p = (signed char *)buf; *p; p++) {
        if (*p == '\n' || *p == '\v') {
            h += cursor_h;
            lw = 0;
        } else {
            lw += char_width((unsigned)(unsigned char)*p);
            if (lw > w)
                w = lw;
        }
    }
    h += cursor_h * 2 + 1;
    w += cursor_w;
    x1 = x < 0 ? (639 - w) / 2 : cursor_w * x;
    y1 = y < 0 ? (479 - h) / 3 : y * cursor_h;
    y2 = h + y1;
    x2 = w + x1;
    draw_begin();
    if (text_box_depth == 0)
        text_box_cursor = text_cursor_set_visible(0);
    else
        text_cursor_set_visible(0);
    push_draw_origin(0, 0);
    text_box_bg[text_box_depth] = sprite_init();
    capture_rect(&text_box_bg[text_box_depth], x1, y1, x2, y2);
    pop_draw_origin();
    n = push_text_context(x1, y1, x2, y2);
    draw_box(x1, y1, x2, y2, 0x24);
    old = text_ctx_cur;
    text_ctx_cur = n;
    text_printf(buf);
    text_ctx_cur = old;
    text_box_ctx[text_box_depth++] = n;
    draw_end();
    set_text_outline_color(-1);
    return n;
}

/* ../src/wip/tctxout.c:116 - the box with `fmt` in it, then wait for a key or a
 * click: a click closes it and answers the last key, a key answers itself */
int text_msgbox(char *fmt, ...)
{
    char buf[0x200];
    va_list ap;
    int key;

    palette_init_grey();
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    text_box_open(-1, -1, (char *)"%s", buf);
    key = 0;
    for (;;) {
        if (mouse_buttons()) {
            text_box_close();
            return key;
        }
        if (key_pressed())
            key = key_get();
        if (key)
            break;
    }
    text_box_close();
    return key;
}

/* ../src/tinline.c:29 - edit `buf` (at most size - 1 characters) at the current
 * context's cursor.  Enter ends it with 1, Esc or Ctrl-C clear the text and end
 * it with 0, a mouse button ends it with 1 when the text is not empty; a
 * backspace takes the last character back.  (The original has no caller; the
 * port keeps it for the save dialog's name field, which uses its own editor.) */
int text_input_line(char *buf, int size)
{
    int x, y, vis, prev;
    char *p;
    int c, ok, max;

    if (text_ctx_count < 1)
        return 0;
    if (text_ctx_cur < 0)
        text_ctx_cur = text_ctx_count - 1;
    prev = text_context_take();
    text_printf(buf);
    draw_begin();
    vis = text_cursor_set_visible(1);
    draw_end();
    ok = 0;
    for (p = buf; *p; p++)
        ;
    max = size - 1;
    for (;;) {
        if (mouse_buttons()) {
            ok = p > buf;
            goto done;
        }
        if (!key_pressed())
            continue;
        c = key_get();
        switch (c) {
        case '\r':
            ok = 1;
            goto done;
        case 3:
        case 27:
            draw_begin();
            text_cursor_set_visible(0);
            while (p > buf) {
                *--p = 0;
                text_context_get_cursor(text_ctx_cur, &x, &y);
                x -= cursor_w;
                text_context_set_indent(text_ctx_cur, x, y);
                text_context_putc(' ');
                text_context_set_indent(text_ctx_cur, x, y);
            }
            draw_end();
            goto done;
        case 8:
            if (p > buf) {
                *--p = 0;
                text_context_get_cursor(text_ctx_cur, &x, &y);
                x -= cursor_w;
                draw_begin();
                text_cursor_set_visible(0);
                text_context_set_indent(text_ctx_cur, x, y);
                text_context_putc(' ');
                text_context_set_indent(text_ctx_cur, x, y);
                text_cursor_set_visible(1);
                draw_end();
            }
            break;
        default:
            if (c >= ' ' && c < 0x7F && p - buf < max) {
                *p++ = (char)c;
                *p = '\0';
                text_context_putc(c);
            }
        }
    }
done:
    draw_begin();
    text_cursor_set_visible(vis);
    draw_end();
    text_context_mark(prev);
    return ok;
}
