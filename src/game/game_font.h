/* The game's text module, portable: fonts, metrics, colours, glyph drawing.
 *
 * Ported from ../src: font.c (all of it - the font cache, load_font, the palette
 * of a font file, metrics, colours, position, draw_text), fontcur.c (the text
 * cursor), and the draft wip/draw_glyph.c, which is the actual renderer and was
 * verified behaviourally with Tools/rebuild/equiv.py.
 *
 * A font file is a `.FNT` asset (kind 2) with this header:
 *   f5, f6 (glyph kind: 1 = 1 bpp, >1 = the file also carries a palette),
 *   row_bytes, first, last, height, leading, width, gap, fe
 * followed - when `width < 0` - by a width table of last+1 bytes, - when
 * `gap < 0` - by a kerning table, and then the glyph bitmap:
 *   (last - first + 1) * row_bytes * leading bytes.
 *
 * Not ported yet: text ids (0xF0000000nn) resolved through SC3STR.DAT, and the
 * text contexts of tctx*.c.  draw_text already accepts plain strings.
 */
#ifndef SC3_GAME_FONT_H
#define SC3_GAME_FONT_H

#include "sc3/sc3_types.h"

/* ../src/font.h, unchanged: one slot of the font cache, 0x1B bytes. */
SC3_PACK_PUSH
struct font {
    short       lru;        /* +0x00: loads since the last use            */
    char        f2;         /* +0x02                                      */
    char        lang;       /* +0x03: graphics_mode when loaded           */
    signed char id;         /* +0x04: font number, -2 empty, -1 built-in  */
    char        f5;         /* +0x05: the file header                     */
    signed char f6;         /* +0x06: > 1 - the file has a palette        */
    signed char row_bytes;  /* +0x07: bytes per glyph row                 */
    unsigned char first;    /* +0x08: first character                     */
    unsigned char last;     /* +0x09: last character                      */
    signed char height;     /* +0x0A                                      */
    signed char leading;    /* +0x0B                                      */
    signed char width;      /* +0x0C: < 0 - widths come from the table    */
    signed char gap;        /* +0x0D: < 0 - proportional font with kerning*/
    char        fe;         /* +0x0E                                      */
    signed char **widths;   /* +0x0F                                      */
    signed char **kern;     /* +0x13: high/low nibble - left/right bearing*/
    unsigned char **bitmap; /* +0x17                                      */
};
SC3_PACK_POP

extern struct font font_cache[2];
extern struct font *cur_font;
extern int text_x, text_y;
extern int text_color, text_bg, outline_color;
extern int tab_width;
extern int cursor_visible, cursor_w, cursor_h, cursor_half_w, cursor_half_h;
extern char graphics_mode;

void init_text_system(void);
void font_cache_free_all(void);
void font_cache_free_slot(struct font *f);
struct font *font_cache_lru_slot(void);
struct font *load_font(int n);
struct font *current_font(void);
void load_font_palette(int n);

int  set_tab_width(int w);
int  font_line_height(void);
int  char_width(unsigned c);
int  text_width(unsigned char *s);

void get_text_colors(int *fg, int *bg);
void set_text_colors(int fg, int bg);
int  set_text_outline_color(int c);
void get_text_pos(int *x, int *y);
void set_text_pos(int x, int y);

void draw_text(unsigned char *s);
void draw_text_shadowed(int color, int x, int y, unsigned char *s);
void draw_glyph(int c);

void text_cursor_invert(void);
int  text_cursor_set_visible(int v);

/* `text_get` lives in game_text.c: it resolves text ids (0xF0ffffnn) through
 * SC3STR.DAT; a plain string pointer comes back unchanged. */
unsigned char *text_get(unsigned char *id);

#endif /* SC3_GAME_FONT_H */
