/* The game's text contexts, portable: windows for text output.
 *
 * Ported from ../src: tctx.c (text_contexts_reset), tctxpush.c, tctxsel.c,
 * tctxrng.c, tctxputc.c, the drafts wip/tctxwip.c (text_context_newline) and
 * wip/txtwip2.c (text_context_write, text_printf - behaviour-checked against the
 * original in unicorn), and wip/tctxout.c (text_wrap_height).
 *
 * A context is a rectangle with a font, two colours, a cursor inside it,
 * margins, a 16-byte buffer for an unfinished word and a "- MORE -" pause; the
 * game keeps at most 10 of them, and text_context_cur names the one that
 * text_context_write writes to.  Up to 0x68F10-0x6A450 of SC3.EXE.
 *
 * The contexts are drawn by the second layer ported here, the region lists at
 * 0x079A00-0x079F40: every context owns a list of records (0x20 bytes each in
 * the original, `struct text_region` here).  Pushing a record of type 0 or 1
 * calls the record's painter (0x079A80), and the painter fills only when the
 * record's **flags** byte is 1 (the region colour, with a colour-0 border) or 2
 * (colour 13); the push_text_context call passes flags 0, so a text context is
 * *transparent* - it leaves whatever the screen drew and only its text shows.
 * (The port used to paint by the type byte, which made every text context a
 * filled rectangle - the dialogue's line band was the visible one.)
 * `text_region_clear` repaints the whole rectangle in the region colour
 * (text_context_activate), `text_region_pop` drops records and frees the list.
 *
 * Not ported here (they wait for the keyboard, and the port has no keyboard
 * translation yet - see ../kbd.c and game_hooks.h): text_box_open,
 * text_box_close, text_msgbox (wip/tctxout.c at 0x6A4E0) and text_input_line
 * (tinline.c at 0x6A250).
 */
#ifndef SC3_GAME_TCTX_H
#define SC3_GAME_TCTX_H

#include "sc3/sc3_types.h"

#define TEXT_CTX_MAX     10     /* the original's ten levels (0xDC54C)      */
#define TEXT_CTX_BUF     16     /* ctx_buf[n] - an unfinished word          */

/* One record of a context's region list (0x117AE4[n] + i * 0x20 in the
 * original).  Only types 1 and 2 are reachable from this layer: 1 is the text
 * panel, 2 a filled panel (0x07B4A0's callers, the UI list module at 0x07B040,
 * use 3, 4 and 6 - not ported, so their extra fields are not kept). */
SC3_PACK_PUSH
struct text_region {
    unsigned char type;         /* +0x00: 1 = panel, 2 = filled panel       */
    unsigned char flags;        /* +0x01: 0x80 = present but not drawn      */
    int32_t x, y, x2, y2;       /* +0x02, +0x06, +0x0A, +0x0E: the corners  */
};
SC3_PACK_POP

#define TEXT_REGION_PANEL  1
#define TEXT_REGION_FILLED 2
#define TEXT_REGION_HIDDEN 0x80

/* --- ../src/tctx.h ------------------------------------------------------- */
extern int text_ctx_count;
extern int text_ctx_cur;
extern int ctx_cur_x[TEXT_CTX_MAX];
extern int ctx_cur_y[TEXT_CTX_MAX];
extern int ctx_wrap[TEXT_CTX_MAX];
extern char ctx_buf[TEXT_CTX_MAX][TEXT_CTX_BUF];
extern int ctx_left[TEXT_CTX_MAX];
extern int ctx_y[TEXT_CTX_MAX];
extern int ctx_dirty[TEXT_CTX_MAX];
extern int ctx_bottom[TEXT_CTX_MAX];
extern int ctx_x[TEXT_CTX_MAX];
extern int ctx_w[TEXT_CTX_MAX];
extern int ctx_bg[TEXT_CTX_MAX];
extern int ctx_font[TEXT_CTX_MAX];
extern int ctx_fg[TEXT_CTX_MAX];
extern int ctx_more[TEXT_CTX_MAX];

/* --- the region lists (0x079A00-0x079F40) --------------------------------
 * The colour is the one a region is painted with; the original keeps it in
 * 0x117B18 and text_context_restore/activate swap the context's background into
 * it for the duration of the repaint (0x079A70). */
void text_region_reset(void);
int  text_region_color(int c);
int  text_region_push(int n, int x, int y, int x2, int y2, int type, int flags);
void text_region_pop(int n, int from);
void text_region_clear(int n, int index);
void text_region_draw(int n, int index);
int  text_region_count(int n);
const struct text_region *text_region_get(int n, int index);

/* --- ../src/tctx.c, tctxpush.c, tctxsel.c -------------------------------- */
/* ../src/wip/tctxout.c, tctxbcl.c, tinline.c: the text boxes and the line input */
int  text_box_open(int x, int y, char *fmt, ...);
int  text_msgbox(char *fmt, ...);
void text_box_close(void);
int  text_input_line(char *buf, int size);

void text_contexts_reset(void);
int  push_text_context(int x, int y, int x2, int y2);
void pop_text_context(int n);
void text_contexts_close(int clear);
void set_text_context(int n, int font, int fg, int bg);
void text_context_box(int n, int flags);
void text_context_restore(int n);
void text_context_activate(int n);
void text_context_get_origin(int n, int *x, int *y);
void text_context_get_cursor(int n, int *x, int *y);
void text_context_set_indent(int n, int x, int y);
int  text_context_select(int n);
void text_context_mark(int on);
int  text_context_take(void);
void text_context_flush(void);
void text_context_set_more(void);
void text_context_no_more(void);
void text_context_set_margins(int left, int right);

/* --- ../src/tctxrng.c, wip/tctxwip.c, wip/txtwip2.c ---------------------- */
void draw_text_range(unsigned char *s, unsigned char *e);
int  text_width_range(unsigned char *s, unsigned char *e);
int  text_context_newline(int n);
void text_context_putc(int c);

/* Writes s into context n with word wrap; returns the number of character
 * cells written (the original returns it in eax too, its declared type in
 * ../src/tctx.h is the decompiler's `byte *`).
 *
 * s must be writable, as in the original: the word scan of draw_text_range /
 * text_width_range cuts a word by writing a NUL at its end and restoring the
 * character afterwards, so a string literal or a `const` buffer is not allowed. */
int  text_context_write(int n, unsigned char *s);

/* printf into the current context: the format is a text id or a plain string,
 * %s arguments go through text_get. */
void text_printf(char *fmt, ...);

/* How tall a word-wrapped text would be (wip/tctxout.c, 0x696F0). */
int  text_wrap_height(char *s, int x, int y, int w);

#endif /* SC3_GAME_TCTX_H */
