/* The interface's text helpers - ../src/uishade3.c (SC3.EXE 0x15AE0-0x15B9F).
 *
 * Four tiny functions every screen uses to put a string or a number somewhere:
 * `sub_015ae0` is a point-in-box test, `sub_015b10` draws a string at (x, y) in
 * a colour, `sub_015b40` draws a number at the *current* text position (that is
 * how a screen continues a line it has already started) and `sub_015b60` draws a
 * right-aligned number.  The `uishade*.c` files of the original are the rest of
 * this module (shading tables); they arrive with the screens that need them.
 */
#ifndef SC3_GAME_UISHADE_H
#define SC3_GAME_UISHADE_H

#include "sc3/sc3_types.h"
#include "game_input.h"        /* struct sc3_point */

/* ../src/uishade3.c */
char sub_015ae0(struct sc3_point p, int x1, int y1, int x2, int y2);
void sub_015b10(int x, int y, int color, unsigned char *s);
void sub_015b40(int n);
void sub_015b60(int n, int x, int y);

/* ../src/uishade4.c: dim a w x h rectangle from (x, y) to the 16 grey entries. */
void sub_015a50(int x, int y, int w, int h);

/* ../src/uishade.c / uishade2.c: the three grey lookup tables and the shading of
 * a box with them (the bevel of a widget group is 3/7 for the fill and 10/1 for
 * the two edges). */
void sub_015040(int level, int step);
/* ../src/wip/uishawip.c: fills the flat grey table (0x0E0580) */
void sub_015360(void);
/* ../src/uishade2.c: a rectangle through that table, with and without a bias */
void sub_0153d0(int x1, int x2, int y1, int y2);
void sub_015450(int x1, int x2, int y1, int y2, int add);
/* ../src/upanel.c: the title band over an interface panel */
void ui_draw_panel_title(char *s);
void ui_erase_panel_title(void);
void sub_015170(int x1, int x2, int y1, int y2, int level, int step);
void sub_015210(int x1, int x2, int y1, int y2, int level, int step);

#endif /* SC3_GAME_UISHADE_H */
