/* The GUI widget engine.
 *
 * Ported from ../src: gui.c (the event dispatcher, gui_init, gui_draw_all),
 * guigrp.c … guigrp5.c (the stack of groups: push, pop, flags, titles, hit test,
 * redraw) and widget2.c/widget21.c/widget22.c/widget23.c/widget24.c/widget25.c
 * (widgets of kind 2 — hot rectangles with a picture and a tip, the kind the
 * orbit view uses for its crew slots).
 *
 * `gui_group_push` and `gui_group_draw` come from the drafts `wip/guiwip2.c`:
 * ../src has no reconstruction of them, and the drafts read as complete (the
 * porting rules accept a verified draft over no code).
 *
 * Widgets of kinds 1, 3, 4, 5 and 6 are not ported yet: their entry points are
 * stand-ins that count the calls in `hook_widget_kinds`, so a screen that needs
 * them fails loudly in a test instead of silently doing nothing.
 */
#ifndef SC3_GAME_WIDGET_H
#define SC3_GAME_WIDGET_H

#include "game_sprite.h"
#include "game_input.h"     /* struct sc3_point, the position a group is moved by */

#define SC3_GUI_GROUP_MAX   2       /* the stack is 0x98 bytes of 0x4C-byte groups */
#define SC3_WIDGET2_MAX     100
#define SC3_WIDGET4_MAX     100
#define SC3_WIDGET5_MAX     100
#define SC3_WIDGET3_MAX     20      /* ../src/widget31.c: dat_0e5400[20] */
#define SC3_WIDGET1_MAX     16      /* ../src/widget1.c: ui_menu2_bar[16]   */
#define SC3_WIDGET6_MAX     1       /* ../src/widget6.c: dat_0e56f8[1]      */

/* Widget kind 2: a hot rectangle with an optional picture and tip.  0x1E bytes. */
/* The layouts below are the image's own (`#pragma pack(1)` in ../src/widget*.c).
 * They must stay byte-identical to the templates the screens are built from
 * (`dat_0b0db4` and friends): `widget*_add_n` copies the records of the image
 * straight into these arrays, so one missing byte shifts every record after the
 * first.  The fields ../src leaves as `padNN` are kept here under the name of
 * what the image actually stores in them (a tip pointer, and one spare int). */
SC3_PACK_PUSH
struct widget2 {
    int x1, y1, x2, y2;             /* +0x00 */
    unsigned short flags;           /* +0x10: 1 hidden, 2 not clickable, 4 highlighted, 8 undrawn */
    char *tip;                      /* +0x12: a string of the image (pad12/pad14) */
    unsigned pic;                   /* +0x16: -1 = none */
    struct sprite *sprite;          /* +0x1A */
};

/* Widget kind 4: a bar.  0x2A bytes. */
struct widget4 {
    int x1, y1, x2, y2;             /* +0x00 */
    int min;                        /* +0x10 */
    int value;                      /* +0x14 */
    int max;                        /* +0x18 */
    unsigned short flags;           /* +0x1C: 1 hidden, 4 vertical, 8 horizontal, 0x10 drawn */
    int color_full;                 /* +0x1E */
    int color_empty;                /* +0x22 */
    int f26;                        /* +0x26: pad1e[0xC] in ../src/widget4.c */
};

/* Widget kind 5: a text label.  0x22 bytes.  The layout is ../src/wset5.c's:
 * +0x10 is the text *pointer* (it can also point at an int/short/char the label
 * prints), +0x16 the colour, +0x1A the background, +0x1E a free field. */
struct widget5 {
    int x1, y1, x2, y2;             /* +0x00 */
    char *text;                     /* +0x10 */
    unsigned short flags;           /* +0x14: 1 hidden, 2 text, 4 int, 8 short, 0x10 char,
                                     *        0x20 left, 0x40 centre, 0x80 right */
    int color;                      /* +0x16 */
    int bg;                         /* +0x1A */
    int f1e;                        /* +0x1E */
};

/* Widget kind 3: a slider or a scroll bar.  0x26 bytes.
 *
 * The field ORDER is the image's and it is not the obvious one: `step` (the
 * visible part of the range) comes **first**, then `min`, `value`, `max`.  That
 * is what `../src/wset3.h` says, what the draft `wip/guiwip2.c` says, and what
 * the original's own code proves: `slider_set_max` (0x247F0) compares the
 * argument with `[edx+0xE541C]`, stores it there, loads `[edx+0xE5414]` as the
 * minimum, `[edx+0xE5410]` as the step and `[edx+0xE5418]` as the value
 * (`imul edx, eax, 0x26` off `dat_0e5400` = 0x0E5400), and `slider_set_value`
 * (0x24720) compares with `[edx+0xE5418]`.  It matters because the screens copy
 * the templates out of `SC3.EXE` straight into these records: the orbit view's
 * cargo slider (`0x0B16A0`) carries `step = 0x0E`, the 14 rows it can show, and
 * a port with the fields in another order reads that 14 as the *value* and
 * starts the list scrolled. */
struct widget3 {
    int x1, y1, x2, y2;             /* +0x00 */
    int step;                       /* +0x10: the visible part of the range */
    int min;                        /* +0x14 */
    int value;                      /* +0x18 */
    int max;                        /* +0x1C */
    unsigned short flags;           /* +0x20: 1 hidden, 2 not draggable, 4 vertical,
                                     *        8 horizontal, 0x10 a bar, 0x20/0x40 a
                                     *        thumb, 0x80 the filled part is red */
    char *label;                    /* +0x22: the string next to it ("Scroll
                                     *        Inventory" for the cargo slider);
                                     *        `pad22[4]` in ../src/widget3.c */
};

/* Widget kind 1: a button with a picture (or a framed box).  0x1E bytes.
 * The four bytes at +0x12 are a tip pointer in the image too (`pad12`/`pad14`
 * in ../src/widget1.c); +0x16 holds the picture (0x00DC0004 = pack 220 record 4
 * for the first orbit button). */
struct widget1 {
    int x, y;                       /* +0x00 */
    int frames;                     /* +0x08: frames of the picture (at least 1) */
    int frame;                      /* +0x0C: the frame drawn */
    unsigned short flags;           /* +0x10: 1 hidden, 2 drawn, 4 pressed (offset by
                                     *        1,1), 8 back to the normal frame, 0x10 disabled */
    char *tip;                      /* +0x12 */
    unsigned pic;                   /* +0x16: -1 = none */
    struct sprite *sprite;          /* +0x1A */
};

/* Widget kind 6: the clock.  0x16 bytes, and the game has one of them. */
struct widget6 {
    int x1, y1, x2, y2;             /* +0x00 */
    unsigned short flags;           /* +0x10: 2 hidden */
    int f12;                        /* +0x12: pad12[4] in ../src/widget6.c */
};

/* A group of widgets drawn over the screen it saved. */
struct gui_group {
    int x1, y1, x2, y2;             /* +0x00: the clamped box */
    int base[6];                    /* +0x10: the first widget of each kind */
    unsigned short flags;           /* +0x28: 1 hidden */
    char *title;                    /* +0x2A */
    struct sprite save;             /* +0x2E: the screen under the group */
};
SC3_PACK_POP

/* The original's GUI event (`struct ev` in ../src): 1 key down, 2 mouse move,
 * 4 a click, 8 a release - the same 0x14-byte record as `struct ui_event`, so
 * the interface can hand its event straight over (a cast, as the original does:
 * both names are `struct ev` there). */
struct gui_event {
    unsigned type;
    int key;
    int f8;
    short x, y;
    int time;           /* +0x10, as struct ui_event's */
};

/* --- the engine ----------------------------------------------------------- */
int  gui_init(void);                /* resets the groups and the widget kinds */
void gui_shutdown(void);
void gui_set_draw_enabled(char on);
char gui_draw_enabled_get(void);
void gui_draw_all(void);
void gui_draw_deferred(void);
void gui_hover_reset(void);
/* 0x23680: the frame's last draw - the six kinds' clock (widget6_draw_all) and
 * the hover panel of the widget under the mouse (`m` is the mouse position) */
void gui_draw_tooltip(struct sc3_point m);
char gui_dispatch_event(struct gui_event *e);

/* --- the group stack ------------------------------------------------------ */
int  gui_group_push(int x1, int y1, int x2, int y2, char draw);
int  gui_group_push_record(const struct gui_group *d, struct sc3_point p);
void gui_group_pop(void);
struct gui_group *gui_group_ptr(int g);
void gui_group_set_title(int g, char *title);
void gui_group_set_flags(int g, unsigned short f, char on);
char gui_group_test_flag(int g, unsigned short f);
int  gui_group_hit_test(int x, int y);
void gui_group_redraw(void);
void gui_group_draw(int g);
int  gui_group_array_base(int g, char kind);
int  gui_group_array_count(int g, char kind);
int  gui_group_depth(void);
void gui_groups_reset(void);
void gui_groups_remove_all(void);
void gui_groups_remove_n(int n);

/* --- widgets of kind 2 ---------------------------------------------------- */
void widget2_reset(void);
int  widget2_add_one(struct widget2 *w);
int  widget2_add_n(struct widget2 *w, int n);
void widget2_remove_last(void);
void widget2_remove_n(int n);
void widget2_remove_all(void);
void widget2_set_flags(int n, unsigned short f, char on);
char widget2_test_flags(int n, unsigned short f);
void widget2_set_tip(int n, char *tip);
void widget2_set_picture(int n, unsigned pic);
struct widget2 *widget2_ptr(int n);         /* bounds-checked, NULL outside */
int  widget2_hit_test(int x, int y);
void widget2_draw_one(int n);
void widget2_draw_all(void);
char widget2_handle_event(struct gui_event *e);
int  widget2_count(void);

/* --- widgets of kind 4 (bars) --------------------------------------------- */
void widget4_reset(void);
int  widget4_add_one(struct widget4 *w);
int  widget4_add_n(struct widget4 *w, int n);
void widget4_remove_last(void);
void widget4_remove_n(int n);
void widget4_remove_all(void);
void widget4_set_flags(int n, unsigned short f, char on);
void bar_set_value(int n, int v);        /* ../src 0x25DC0 */
struct widget3 *slider_ptr(int n);       /* the colony view's slider */
char widget4_test_flags(int n, unsigned short f);
struct widget4 *widget4_ptr(int n);         /* bounds-checked, NULL outside */
int  widget4_hit_test(int x, int y);
void widget4_draw_one(int n);
void widget4_draw_all(void);
char widget4_handle_event(struct gui_event *e);
int  widget4_count(void);
int  widget4_fill_pos(int n);               /* where the full part ends */

/* --- ../src/wset3*.c, wset4*.c, wset5.c, wset6.c, widget52.c: the range
 * setters and getters, by index and by index in a group -------------------- */
void slider_set_step(int n, int v);
void slider_set_step_group(int g, int n, int v);
int  slider_get_step(int n);
int  slider_get_step_group(int g, int n);
int  slider_get_min(int n);
int  slider_get_min_group(int g, int n);
void slider_set_label(int n, char *s);
void slider_set_label_group(int g, int n, char *s);
int  bar_get_min(int n);
int  bar_get_min_group(int g, int n);
int  bar_get_value(int n);
int  bar_get_value_group(int g, int n);
int  bar_get_max(int n);
int  bar_get_max_group(int g, int n);
void bar_set_f26(int n, int v);
void bar_set_f26_group(int g, int n, int v);
struct widget4 *widget4_ptr_n(int n);
struct widget4 *widget4_ptr_group(int g, int n);
void label_set_color_group(int g, int n, int c);
void label_set_bg_group(int g, int n, int c);
void label_set_f1e_group(int g, int n, int v);
int  widget5_get_value(int n);
void widget6_set_f12(int n, int v);
void widget6_set_f12_group(int g, int n, int v);
/* ../src/guigrp3.c: the group stack's own event pass */
char gui_group_handle_event(struct gui_event *e);

/* --- widgets of kind 5 (text labels) -------------------------------------- */
void widget5_reset(void);
int  widget5_add_one(struct widget5 *w);
int  widget5_add_n(struct widget5 *w, int n);
void widget5_remove_last(void);
void widget5_remove_n(int n);
void widget5_remove_all(void);
void widget5_set_flags(int n, unsigned short f, char on);
char widget5_test_flags(int n, unsigned short f);
struct widget5 *widget5_ptr(int n);
int  widget5_hit_test(int x, int y);
void widget5_draw_one(int n);
void widget5_draw_all(void);
char widget5_handle_event(struct gui_event *e);
int  widget5_count(void);
void label_set_text(int n, char *s);
void label_set_color(int n, int c);
void label_set_bg(int n, int c);
void label_set_f1e(int n, int v);

/* --- widgets of kind 3 (sliders and scroll bars) -------------------------- */
void widget3_reset(void);
int  widget3_add_one(struct widget3 *w);
int  widget3_add_n(struct widget3 *w, int n);
void widget3_remove_last(void);
void widget3_remove_n(int n);
void widget3_remove_all(void);
void widget3_set_flags(int n, unsigned short f, char on);
char widget3_test_flags(int n, unsigned short f);
struct widget3 *widget3_ptr(int n);
int  widget3_hit_test(int x, int y);
void widget3_thumb_rect(int n, int out[4]);
void widget3_drag_update(int n, int x, int y);
void widget3_draw_one(int n);
void widget3_draw_all(void);
char widget3_handle_event(struct gui_event *e);
int  widget3_count(void);
void slider_set_value(int n, int v);
void slider_set_max(int n, int v);
int  slider_get_value(int n);

/* --- widgets of kind 1 (buttons with a picture) --------------------------- */
void widget1_reset(void);
int  widget1_add_one(struct widget1 *w);
int  widget1_add_n(struct widget1 *w, int n);
void widget1_remove_last(void);
void widget1_remove_n(int n);
void widget1_remove_all(void);
void widget1_set_flags(int n, unsigned short f, char on);
char widget1_test_flags(int n, unsigned short f);
struct widget1 *widget1_ptr(int n);
int  widget1_hit_test(int x, int y);
void widget1_draw_one(int n);
void widget1_draw_all(void);
int  widget1_get_frame(int n);
void widget1_set_frame(int n, int frame);
char widget1_handle_event(struct gui_event *e);
int  widget1_count(void);

/* --- the same accessors, addressed inside a group -------------------------
 * ../src/wset1.c … wset6.c: every one of them is the plain accessor called with
 * `(gui_group_depth ? gui_groups[g].wN_base : 0) + n`, so outside a group they
 * degrade to the plain one.  The orbit view's dialogs are built entirely out of
 * them (the upgrade list, the crew lists and the cargo slider all live in the
 * group the dialog pushed). */
int  widget_group_base(int g, int kind);
void widget1_set_flags_group(int g, int n, unsigned short f, char on);
char widget1_test_flags_group(int g, int n, unsigned short f);
void widget1_set_frame_group(int g, int n, int frame);
int  widget1_get_frame_group(int g, int n);
void widget1_set_tip_group(int g, int n, char *tip);
void widget1_set_tip(int n, char *tip);
void widget1_set_picture_group(int g, int n, unsigned pic);
void widget1_set_picture(int n, unsigned pic);

void widget2_set_flags_group(int g, int n, unsigned short f, char on);
char widget2_test_flags_group(int g, int n, unsigned short f);
void widget2_set_tip_group(int g, int n, char *tip);
void widget2_set_picture_group(int g, int n, unsigned pic);
struct widget2 *widget2_ptr_checked(int n);     /* wip/guiwip2.c: NULL outside */

void widget3_set_flags_group(int g, int n, unsigned short f, char on);
char widget3_test_flags_group(int g, int n, unsigned short f);
int  slider_get_value_group(int g, int n);
int  slider_get_max(int n);
int  slider_get_max_group(int g, int n);
void slider_set_value_group(int g, int n, int v);
void slider_set_max_group(int g, int n, int v);

void widget4_set_flags_group(int g, int n, unsigned short f, char on);
char widget4_test_flags_group(int g, int n, unsigned short f);
void bar_set_color_full(int n, int c);          /* ../src/wset4c.c          */
void bar_set_color_empty(int n, int c);
void bar_set_color_full_group(int g, int n, int c);
void bar_set_color_empty_group(int g, int n, int c);

void widget5_set_flags_group(int g, int n, unsigned short f, char on);
char widget5_test_flags_group(int g, int n, unsigned short f);
void label_set_text_group(int g, int n, char *s);

void widget6_set_flags_group(int g, int n, unsigned short f, char on);
char widget6_test_flags_group(int g, int n, unsigned short f);

/* --- widgets of kind 6 (the clock) ---------------------------------------- */
void widget6_reset(void);
int  widget6_add_one(struct widget6 *w);
int  widget6_add_n(struct widget6 *w, int n);
void widget6_remove_last(void);
void widget6_remove_n(int n);
void widget6_remove_all(void);
void widget6_set_flags(int n, unsigned short f, char on);
char widget6_test_flags(int n, unsigned short f);
struct widget6 *widget6_ptr(int n);
int  widget6_hit_test(int x, int y);
void widget6_draw_one(int n);
void widget6_draw_all(void);
char widget6_handle_event(struct gui_event *e);
int  widget6_count(void);
char *clock_format(void);                   /* "Day %d, %03d:%02d" */

#endif
