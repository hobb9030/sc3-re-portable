/* The game's drawing primitives and blitters.
 *
 * Ported one to one from ../src: draw.c, drawbox.c, drawcirc.c, drawpix.c,
 * fillrect.c, scrlrect.c, vidblit.c and the drafts wip/drawwip.c (draw_line,
 * fill_rect_engine) and wip/gfxrect.c (scroll_rect_up, draw_box_ex, xor_rect) and
 * wip/vidwip.c (blit_engine, blit_clipped, blit_surface_raw).
 *
 * They are the behaviour the reconstruction verified with Tools/rebuild/equiv.py
 * (all of these drafts behave like the original); byte identity stops mattering
 * here, so the drafts are exactly what a port wants.
 */
#ifndef SC3_GAME_DRAW_H
#define SC3_GAME_DRAW_H

#include "sc3/sc3_types.h"
#include "game_video.h"

/* --- ../src/draw.c ------------------------------------------------------- */
int move_to(short x, short y);
int line_to(short x, short y);

/* --- ../src/drawpix.c ---------------------------------------------------- */
int   set_draw_mode(short mode);      /* 0 copy, 1 and, 2 or, 3 xor, 0x7F replay */
short get_color(void);
int   set_color(short c);
short get_pixel(short x, short y);
int   put_pixel_noclip(short x, short y, short c);
int   put_pixel(short x, short y, short c);

/* --- ../src/wip/drawwip.c ------------------------------------------------ */
int draw_line(short x1, short y1, short x2, short y2);
int fill_rect_engine(short x1, short y1, short x2, short y2, short flags);

/* --- ../src/fillrect.c --------------------------------------------------- */
void fill_rect(int mode, int x1, int y1, int x2, int y2);

/* --- ../src/wip/gfxrect.c, ../src/drawbox.c, ../src/drawcirc.c, ../src/gfxbox.c */
void scroll_rect_up(int dy, int x1, int y1, int x2, int y2);
void draw_box_ex(int x1, int y1, int x2, int y2, int flags);
void draw_box(int x1, int y1, int x2, int y2, int flags);
/* ../src/wip/uivolwip.c: the volume screen's ring - mode 2 also tints
 * every row it crosses by `add` */
void draw_circle_tinted(int mode, int cx, int cy, int r, int add, short color);
void replace_color_rect(int x, int y, int w, int h, int from, int to);
void xor_rect(short x, short y, int w, int h, int v);
void draw_circle(int mode, int cx, int cy, int r, int color, int pixel);
void set_box_colors(int face, int light, int depth, int shadow, int shade);
void reset_box_colors(void);

/* --- ../src 0x22FC0: the separator of every screen's panels ---------------
 * Three lines (colours 0xF, 7, 8) and the two pixels that join them; the
 * arguments are (x1, x2, y, y2) as the original's `draw_window_separator(0,
 * 0x256, 0xED, 0xEC, 0x1DF)` reads: the horizontal line at `y` from `x1` to
 * `x2`, and the vertical one at `x` down to `y2`. */
void draw_window_separator(short x1, short x2, short x, short y, short y2);

/* --- ../src/scrlrect.c, ../src/vidblit.c, ../src/wip/vidwip.c ------------ */
int  scroll_rect(short x1, short y1, short x2, short y2, short dx, short dy);
int  blit_raw(short x1, short y1, short x2, short y2, struct surface *dst, short dx, short dy);
int  blit_engine(short mode, struct surface *src, short sx1, short sy1, short sx2, short sy2,
                 struct surface *dst, short dx, short dy);
int  blit_clipped(short mode, struct surface *src, short sx, short sy,
                  short x1, short y1, short x2, short y2);
void blit_surface_raw(int mode, struct surface *src, struct surface *dst);

#endif /* SC3_GAME_DRAW_H */
