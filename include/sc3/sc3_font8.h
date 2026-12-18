/* PORT-ONLY: an 8x8 font for the one screen that cannot use the game's font.
 *
 * Every other screen of this port draws its text with the game's own font
 * module - `init_text_system` / `draw_text`, reading the *.FNT files out of the
 * game directory.  The launcher (src/port/sc3_launcher.c) exists precisely
 * because that directory is not known yet, so it needs a font of its own.  It
 * is a plain 8x8 cell, ASCII 32..126, drawn with the surface primitives; nothing
 * of the game's data is involved, which is also why it is safe to publish.
 */
/* The guard is _INCLUDED, not _H: SC3_FONT8_H is the cell's height. */
#ifndef SC3_FONT8_H_INCLUDED
#define SC3_FONT8_H_INCLUDED

#include "sc3_types.h"
#include "sc3_surface.h"

#define SC3_FONT8_W 8
#define SC3_FONT8_H 8

/* Is the pixel at (row, col) of character `ch` ink?  0 outside the table. */
int sc3_font8_bit(int ch, int row, int col);

/* `text` at (x, y), one cell per character, blank cells untouched.  Stops at
 * the right or bottom edge of the surface instead of wrapping. */
void sc3_font8_draw(sc3_surface *s, int32_t x, int32_t y, const char *text, uint8_t color);

/* How many pixels `text` takes (characters * SC3_FONT8_W). */
int32_t sc3_font8_width(const char *text);

/* The longest prefix of `text` that fits in `max_px`, and the rest as the
 * return value's offset - a file path is longer than the screen is wide. */
int32_t sc3_font8_fit(const char *text, int32_t max_px);

/* A path as it is drawn in a field of `max_px`: the tail is kept, the head is
 * replaced by "...", because the end of a path is what says where it points. */
void sc3_font8_elide_path(char *out, size_t cap, const char *path, int32_t max_px);

#endif /* SC3_FONT8_H_INCLUDED */
