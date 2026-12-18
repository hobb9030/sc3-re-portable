/* The GUI widget engine - see game_widget.h for what is ported and what is a
 * counted stand-in. */
#include "game_widget.h"

#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_clock.h"     /* clock_pause: a group holds the game */
#include "game_colony.h"
#include "game_mem.h"
#include "game_piccache.h"
#include "game_text.h"
#include "game_uishade.h"   /* sub_015170/sub_015210: the bevel of a group */
#include "game_video.h"
#include "game_world.h"     /* world_at: a template's tip is an image address */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The counters of the widget kinds.  The original keeps them as globals; only
 * kind 2 has a real array in the port. */
static int widget2_counter;
static int widget4_counter;
static int widget5_counter;
static int widget3_counter;
static int widget1_counter;
static int widget6_counter;

static struct widget2 widget2_array[SC3_WIDGET2_MAX];

static struct gui_group gui_groups[SC3_GUI_GROUP_MAX];
static int gui_depth;

static char gui_draw_enabled = 1;

/* The widget being pressed (the original's gui_pressed_index/gui_pressed_kind)
 * and the one under the mouse with the tick it got there. */
static int gui_pressed_index = -1;
static signed char gui_pressed_kind = -1;
static int hover_index = -1;
static int hover_time;
static unsigned char hover_kind = 0xFF;

static struct sprite gui_tooltip_save;

/* --- widgets of kinds 1, 3, 4, 5 and 6: counted stand-ins ------------------ */

static void widget_kind_stub(const char *what)
{
    (void)what;
    hook_widget_kinds++;
}



void gui_groups_reset(void)
{
    memset(gui_groups, 0, sizeof(gui_groups));
}

struct gui_group *gui_group_ptr(int g)
{
    if (g < 0 || g >= gui_depth)
        return NULL;
    return &gui_groups[g];
}

int gui_group_depth(void)
{
    return gui_depth;
}

void gui_group_set_flags(int g, unsigned short f, char on)
{
    if (g >= 0 && g < gui_depth) {
        if (on)
            gui_groups[g].flags |= f;
        else
            gui_groups[g].flags = (unsigned short)(gui_groups[g].flags & ~f);
    }
}

char gui_group_test_flag(int g, unsigned short f)
{
    if (g < 0 || g >= gui_depth)
        return 0;
    return (char)((gui_groups[g].flags & f) == f);
}

void gui_group_set_title(int g, char *title)
{
    if (g >= 0 && g < gui_depth)
        gui_groups[g].title = title;
}

int gui_group_array_base(int g, char kind)
{
    if (g < 0 || g >= gui_depth || kind < 1 || kind > 6)
        return 0;
    return gui_groups[g].base[kind - 1];
}

static int kind_count(char kind)
{
    switch (kind) {
    case 1: return widget1_counter;
    case 2: return widget2_counter;
    case 3: return widget3_counter;
    case 4: return widget4_counter;
    case 5: return widget5_counter;
    case 6: return widget6_counter;
    }
    return 0;
}

int gui_group_array_count(int g, char kind)
{
    if (g < 0 || g >= gui_depth || kind < 1 || kind > 6)
        return 0;
    if (g == gui_depth - 1)
        return kind_count(kind) - gui_groups[g].base[kind - 1];
    return gui_groups[g + 1].base[kind - 1] - gui_groups[g].base[kind - 1];
}

int gui_group_hit_test(int x, int y)
{
    int i;

    for (i = 0; i < gui_depth; i++) {
        if (x >= gui_groups[i].x1 && x < gui_groups[i].x2 && y >= gui_groups[i].y1
                && y < gui_groups[i].y2 && !gui_group_test_flag(i, 1))
            return i;
    }
    return -1;
}

int gui_group_push(int x1, int y1, int x2, int y2, char draw)
{
    struct gui_group *g;

    if (gui_depth >= SC3_GUI_GROUP_MAX)
        return -1;
    g = &gui_groups[gui_depth];
    memset(g, 0, sizeof(*g));
    g->x1 = x1;
    g->y1 = y1;
    g->x2 = x2;
    g->y2 = y2;
    /* the box is clamped to the screen, keeping its size when it does not fit */
    if (g->x2 > 639) {
        if (g->x1 * 2 - g->x2 >= 0) {
            int w = g->x2 - g->x1;

            g->x2 = g->x1;
            g->x1 -= w;
        } else {
            int w = g->x2 - 639;

            g->x2 = 639;
            g->x1 -= w;
        }
    }
    if (g->x1 < 0) {
        g->x2 -= g->x1;
        g->x1 = 0;
    }
    if (g->y2 > 479) {
        if (g->y1 * 2 - g->y2 >= 0) {
            int h = g->y2 - g->y1;

            g->y2 = g->y1;
            g->y1 -= h;
        } else {
            int h = g->y2 - 479;

            g->y2 = 479;
            g->y1 -= h;
        }
    }
    if (g->y1 < 0) {
        g->y2 -= g->y1;
        g->y1 = 0;
    }
    g->base[0] = widget1_counter;
    g->base[1] = widget2_counter;
    g->base[2] = widget3_counter;
    g->base[3] = widget4_counter;
    g->base[4] = widget5_counter;
    g->base[5] = widget6_counter;
    g->save = sprite_init();
    set_draw_origin(0, 0);
    capture_rect(&g->save, g->x1, g->y1, g->x2, g->y2);
    gui_depth++;
    gui_draw_enabled = draw;
    return gui_depth - 1;
}

/* The image's own `gui_group_push` (wip/guiwip2.c, 0x23920): a group *descriptor*
 * out of SC3.EXE (0x0AEEB4 for the game-speed slider is one) copied onto the
 * stack and moved by a point, the box clamped to the 640x480 screen by flipping
 * it over the point or else pushing it back, the first widget of each kind
 * remembered and the screen under it saved.  The clock stops while a group is
 * open - that is what makes a dialog hold the game. */
int gui_group_push_record(const struct gui_group *d, struct sc3_point p)
{
    struct gui_group *g;
    int w, gidx;

    if (d == NULL || gui_depth >= SC3_GUI_GROUP_MAX)
        return -1;
    gidx = gui_depth;
    g = &gui_groups[gidx];
    *g = *d;
    g->x1 += p.x;
    g->x2 += p.x;
    g->y1 += p.y;
    g->y2 += p.y;
    if (g->x2 > 639) {
        if (g->x1 - (g->x2 - g->x1) >= 0) {
            w = g->x2 - g->x1;
            g->x2 = g->x1;
            g->x1 -= w;
        } else {
            w = g->x2 - 639;
            g->x2 = 639;
            g->x1 -= w;
        }
    }
    if (g->x1 < 0) {
        g->x2 -= g->x1;
        g->x1 = 0;
    }
    if (g->y2 > 479) {
        if (g->y1 * 2 - g->y2 >= 0) {
            w = g->y2 - g->y1;
            g->y2 = g->y1;
            g->y1 -= w;
        } else {
            w = g->y2 - 479;
            g->y2 = 479;
            g->y1 -= w;
        }
    }
    if (g->y1 < 0) {
        g->y2 -= g->y1;
        g->y1 = 0;
    }
    g->base[0] = widget1_counter;
    g->base[1] = widget2_counter;
    g->base[2] = widget3_counter;
    g->base[3] = widget4_counter;
    g->base[4] = widget5_counter;
    g->base[5] = widget6_counter;
    g->save = sprite_init();
    set_draw_origin(0, 0);
    capture_rect(&g->save, g->x1, g->y1, g->x2, g->y2);
    gui_depth++;
    clock_pause();
    return gidx;
}

void gui_group_pop(void)
{
    int g;

    g = gui_depth - 1;
    if (g < 0)
        return;
    draw_sprite_at(&gui_groups[g].save, (short)gui_groups[g].x1, (short)gui_groups[g].y1);
    sprite_free(&gui_groups[g].save);
    widget1_remove_n(widget1_counter - gui_groups[g].base[0]);
    widget2_remove_n(widget2_counter - gui_groups[g].base[1]);
    widget3_remove_n(widget3_counter - gui_groups[g].base[2]);
    widget4_remove_n(widget4_counter - gui_groups[g].base[3]);
    widget5_remove_n(widget5_counter - gui_groups[g].base[4]);
    widget6_remove_n(widget6_counter - gui_groups[g].base[5]);
    memset(&gui_groups[g], 0, sizeof(struct gui_group));
    gui_depth--;
    /* ../src/guigrp2.c:20: the group held the game clock while it was up
     * (`gui_group_push_record` pauses it), and gives it back here.  Without
     * this the world clock stayed frozen after the first orbit or colony dialog
     * closed - only the next view change resumed it. */
    clock_resume();
}

void gui_groups_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        gui_group_pop();
}

void gui_groups_remove_all(void)
{
    gui_groups_remove_n(gui_depth);
}

void gui_group_redraw(void)
{
    if (gui_depth != 0)
        gui_group_draw(gui_depth - 1);
}

void gui_group_draw(int g)
{
    int i;

    if (!gui_draw_enabled || g < 0 || g >= gui_depth)
        return;
    if (gui_group_test_flag(g, 1))
        return;
    draw_begin();
    draw_sprite_at(&gui_groups[g].save, (short)gui_groups[g].x1, (short)gui_groups[g].y1);
    /* the bevelled frame of wip/guiwip2.c: the shading subsystem's own two calls,
     * level 3 step 7 for the fill and level 10 step 1 for the two edges */
    sub_015170(gui_groups[g].x1, gui_groups[g].x2, gui_groups[g].y1, gui_groups[g].y2, 3, 7);
    sub_015210(gui_groups[g].x1, gui_groups[g].x2, gui_groups[g].y1, gui_groups[g].y2, 10, 1);
    if (gui_groups[g].title != NULL && gui_groups[g].title[0] != '\0') {
        int x = (gui_groups[g].x1 + gui_groups[g].x2
                 - text_width((unsigned char *)gui_groups[g].title)) / 2;

        load_font(1);
        set_text_pos(x + 2, gui_groups[g].y1 + 12);
        set_text_colors(15, -1);
        draw_text((unsigned char *)gui_groups[g].title);
    }
    /* The widgets of kind 1 inside the group: the draft (`wip/guiwip2.c:221-243`)
     * draws a two-line bevel around each, dark on the top and the left, bright on
     * the right and the bottom - which is why the buttons of a dialog have an
     * outline and the buttons of a bare screen do not. */
    for (i = gui_groups[g].base[0]; i < widget1_counter; i++) {
        struct widget1 *b;
        int w, h, bx1, by1, bx2, by2;

        if (g != gui_depth - 1 && i >= gui_groups[g + 1].base[0])
            break;
        if (widget1_test_flags(i, 1))
            continue;
        b = widget1_ptr(i);
        if (b == NULL)
            continue;
        if (b->pic != (unsigned)-1 && b->sprite != NULL && b->sprite->frames != NULL) {
            const struct surface *sf = &b->sprite->frames[b->frame];

            w = sf->w;
            h = sf->h;
        } else {
            w = h = 0x22;
        }
        bx1 = b->x - 1;
        by1 = b->y - 1;
        bx2 = bx1 + w + 1;
        by2 = by1 + h + 1;
        set_color(8);
        move_to((short)bx1, (short)by2);
        line_to((short)bx1, (short)by1);
        line_to((short)bx2, (short)by1);
        set_color(0xF);
        move_to((short)bx2, (short)by1);
        line_to((short)bx2, (short)by2);
        line_to((short)bx1, (short)by2);
    }
    /* And the kind-3 sliders of the group: one bright edge pass, level 1 step 10
     * (`wip/guiwip2.c:244-252`). */
    for (i = gui_groups[g].base[2]; i < widget3_counter; i++) {
        const struct widget3 *s;

        if (g != gui_depth - 1 && i >= gui_groups[g + 1].base[2])
            break;
        if (widget3_test_flags(i, 1))
            continue;
        s = widget3_ptr(i);
        if (s == NULL)
            continue;
        sub_015210(s->x1 - 1, s->x2 + 1, s->y1 - 1, s->y2 + 1, 1, 10);
    }
    /* the widgets of kind 2 of this group */
    for (i = gui_groups[g].base[1]; i < widget2_counter; i++)
        if (i >= gui_groups[g].base[1]
                && (g == gui_depth - 1 || i < gui_groups[g + 1].base[1]))
            widget2_draw_one(i);
    draw_end();
}

/* --- the engine (gui.c) --------------------------------------------------- */

int gui_init(void)
{
    gui_tooltip_save = sprite_init();
    gui_groups_reset();
    gui_depth = 0;
    widget1_reset();
    widget2_reset();
    widget3_reset();
    widget4_reset();
    widget5_reset();
    widget6_reset();
    gui_pressed_index = -1;
    gui_pressed_kind = -1;
    gui_draw_enabled = 1;
    return 0;
}

void gui_shutdown(void)
{
    sprite_free(&gui_tooltip_save);
    gui_groups_remove_all();
    widget1_remove_all();
    widget2_remove_all();
    widget3_remove_all();
    widget4_remove_all();
    widget5_remove_all();
    widget6_remove_all();
}

void gui_set_draw_enabled(char on)
{
    gui_draw_enabled = on;
}

char gui_draw_enabled_get(void)
{
    return gui_draw_enabled;
}

void gui_hover_reset(void)
{
    hover_index = -1;
    hover_time = get_ticks();
}

/* 0x23630: the saved screen under a tooltip comes back before the next frame's
 * drawing (the original draws `dat_0e5710` here and frees it). */
void gui_draw_deferred(void)
{
    set_draw_origin(0, 0);
    if (gui_tooltip_save.used) {
        draw_sprite(&gui_tooltip_save);
        sprite_free(&gui_tooltip_save);
    }
}

/* A tip pointer of a template copied out of the image is a *virtual address*
 * (e.g. 0x0A6148 in the galaxy map's button records, 0x0A5F74 in the orbit
 * panel's), and the original dereferences it because its image is at that
 * address.  The port resolves it through `world_at` *before* touching it; a
 * host pointer (the values the port's own setters store, always well above the
 * image's 0x10000..0x11E000 window) is dereferenced as it is. */
static const char *gui_tip_string(const char *tip)
{
    const char *s;

    if (tip == NULL)
        return NULL;
    if ((uintptr_t)tip < 0x140000u) {
        s = (const char *)world_at((uint32_t)(uintptr_t)tip);
        return (s != NULL && *s != '\0') ? s : NULL;
    }
    return *tip != '\0' ? tip : NULL;
}

/* 0x23680: what the game's loop draws every frame after the screen - the six
 * widget kinds' clock (`widget6_draw_all`, whose only caller in the image is
 * this function: a scan for a call to 0x27C90 finds 0x2368C) and then the hover
 * panel of the widget under the mouse, 1000 ticks after the hover began.  The
 * time widget at (0,469)-(75,479) was invisible in the port because this body
 * was the empty stand-in of game_hooks.c - nothing drew the clock at all. */
void gui_draw_tooltip(struct sc3_point m)
{
    const char *tip = NULL;
    int i = hover_index;

    widget6_draw_all();
    if (i >= 0) {
        switch (hover_kind) {
        case 1:
            if (widget1_ptr(i) != NULL)
                tip = widget1_ptr(i)->tip;
            break;
        case 2:
            if (widget2_ptr(i) != NULL)
                tip = widget2_ptr(i)->tip;
            break;
        case 3:
            if (widget3_ptr(i) != NULL)
                tip = widget3_ptr(i)->label;
            break;
        case 4:
            if (widget4_ptr(i) != NULL)
                tip = (const char *)(intptr_t)widget4_ptr(i)->f26;
            break;
        case 5:
            if (widget5_ptr(i) != NULL)
                tip = (const char *)(intptr_t)widget5_ptr(i)->f1e;
            break;
        case 6:
            if (widget6_ptr(i) != NULL)
                tip = (const char *)(intptr_t)widget6_ptr(i)->f12;
            break;
        default:
            break;
        }
    }
    tip = gui_tip_string(tip);
    if (tip != NULL && get_ticks() - hover_time > 1000) {
        int x1, y1, x2, y2;
        int tw;

        load_font(5);
        tw = text_width((unsigned char *)tip);
        x1 = m.x - tw / 2 + 4;
        x2 = tw + x1 + 4;
        y1 = m.y + 0x14;
        y2 = cursor_h + y1 + 3;
        if (x1 < 0) {
            x2 -= x1;
            x1 = 0;
        }
        if (x2 > 0x27F) {
            i = x2 - 0x27F;
            x2 = 0x27F;
            x1 -= i;
        }
        if (y1 < 0) {
            y2 -= y1;
            y1 = 0;
        }
        if (y2 > 0x1DF) {
            y1 -= y2 - 0x1DF;
            y2 = 0x1DF;
        }
        draw_begin();
        set_draw_origin(0, 0);
        capture_rect(&gui_tooltip_save, x1, y1, x2, y2);
        set_color(0xE);
        fill_rect(2, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
        set_color(0);
        fill_rect(1, x1, y1, x2, y2);
        set_text_pos(x1 + 2, y1 + 3);
        set_text_colors(0, 0xE);
        draw_text((unsigned char *)tip);
        draw_end();
    }
}

void gui_draw_all(void)
{
    draw_begin();
    gui_group_redraw();
    widget1_draw_all();
    widget2_draw_all();
    widget3_draw_all();
    widget4_draw_all();
    widget5_draw_all();
    draw_end();
}

char gui_dispatch_event(struct gui_event *e)
{
    int r = 0;

    if (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)1)
        r = widget1_handle_event(e);
    if (!r && (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)2))
        r = widget2_handle_event(e);
    if (!r && (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)3))
        r = widget3_handle_event(e);
    if (!r && (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)4))
        r = widget4_handle_event(e);
    if (!r && (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)5))
        r = widget5_handle_event(e);
    if (!r && (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)6))
        r = widget6_handle_event(e);
    if (!r && (gui_pressed_kind == (signed char)-1 || gui_pressed_kind == (signed char)0))
        r = gui_group_handle_event(e);              /* ../src/guigrp3.c */
    return (char)r;
}

/* --- widgets of kind 2 (widget2*.c) --------------------------------------- */

void widget2_reset(void)
{
    memset(widget2_array, 0, sizeof(widget2_array));
    widget2_counter = 0;
}

int widget2_count(void)
{
    return widget2_counter;
}

struct widget2 *widget2_ptr(int n)
{
    if (n < 0 || n >= widget2_counter)
        return NULL;
    return &widget2_array[n];
}

int widget2_add_one(struct widget2 *w)
{
    char save;
    int n;

    save = gui_draw_enabled;
    gui_draw_enabled = 0;
    n = widget2_counter;
    if (w == NULL || n == SC3_WIDGET2_MAX) {
        gui_draw_enabled = save;
        return -1;
    }
    widget2_counter++;
    widget2_array[n] = *w;
    if (gui_depth != 0) {
        widget2_array[n].x1 += gui_groups[gui_depth - 1].x1;
        widget2_array[n].y1 += gui_groups[gui_depth - 1].y1;
        widget2_array[n].x2 += gui_groups[gui_depth - 1].x1;
        widget2_array[n].y2 += gui_groups[gui_depth - 1].y1;
    }
    if (widget2_array[n].pic != (unsigned)-1)
        widget2_array[n].sprite = get_cached_picture(widget2_array[n].pic, 1);
    gui_draw_enabled = save;
    return n;
}

int widget2_add_n(struct widget2 *w, int n)
{
    int first, i;

    first = widget2_counter;
    if (w == NULL)
        return -1;
    for (i = 0; i < n && widget2_counter < SC3_WIDGET2_MAX; i++)
        widget2_add_one(&w[i]);
    if (i < n)
        return -1;
    return first;
}

void widget2_remove_last(void)
{
    int n;

    n = widget2_counter - 1;
    if (widget2_counter == 0)
        return;
    if (hover_kind == 2 && n == hover_index) {
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = get_ticks();
    }
    memset(&widget2_array[n], 0, sizeof(struct widget2));
    widget2_counter--;
}

void widget2_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        widget2_remove_last();
}

void widget2_remove_all(void)
{
    widget2_remove_n(widget2_counter);
}

void widget2_set_flags(int n, unsigned short f, char on)
{
    if (n >= 0 && n < widget2_counter) {
        if (on)
            widget2_array[n].flags |= f;
        else
            widget2_array[n].flags = (unsigned short)(widget2_array[n].flags & ~f);
        widget2_draw_one(n);
    }
}

char widget2_test_flags(int n, unsigned short f)
{
    if (n < 0 || n >= widget2_counter)
        return 0;
    return (char)((widget2_array[n].flags & f) == f);
}

void widget2_set_tip(int n, char *tip)
{
    if (n >= 0 && n < widget2_counter)
        widget2_array[n].tip = tip;
}

void widget2_set_picture(int n, unsigned pic)
{
    if (n < 0 || n >= widget2_counter)
        return;
    widget2_array[n].pic = pic;
    widget2_array[n].sprite = (pic != (unsigned)-1) ? get_cached_picture(pic, 1) : NULL;
    widget2_draw_one(n);
}

void widget2_draw_one(int n)
{
    int x1, y1, x2, y2;

    if (n < 0 || n >= widget2_counter)
        return;
    x1 = widget2_array[n].x1;
    y1 = widget2_array[n].y1;
    x2 = widget2_array[n].x2;
    y2 = widget2_array[n].y2;
    if (gui_draw_enabled && !widget2_test_flags(n, 1) && !widget2_test_flags(n, 8)) {
        /* ../src/widget25.c:44 opens the bracket unconditionally - the port had it
         * inside this rectangle test while `draw_end()` below is unconditional,
         * so every widget that does not cover the cursor pushed `draw_busy` one
         * step further negative and the bracket-balance test broke. */
        draw_begin();
        if (widget2_array[n].pic != (unsigned)-1 && widget2_array[n].sprite != NULL) {
            draw_sprite_at(widget2_array[n].sprite, (short)(x1 + 1), (short)(y1 + 1));
        } else {
            set_color(0);
            fill_rect(2, x1, y1, x2, y2);
        }
        set_color(widget2_test_flags(n, 4) ? 0xF : 8);
        fill_rect(1, x1, y1, x2, y2);
        draw_end();
    }
}

void widget2_draw_all(void)
{
    int i, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[1];
    draw_begin();
    for (i = start; i < widget2_counter; i++)
        widget2_draw_one(i);
    draw_end();
}

int widget2_hit_test(int x, int y)
{
    int n, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[1];
    for (n = start; n < widget2_counter; n++)
        if (x >= widget2_array[n].x1 && x < widget2_array[n].x2 && y >= widget2_array[n].y1
                && y < widget2_array[n].y2 && !widget2_test_flags(n, 1))
            return n;
    return -1;
}

/* ../src/widget24.c: the mouse over a widget, pressing one, releasing it.  The
 * original posts `sub_015ca0(0x2000, 4, index, centre, 0)`; the port's event
 * queue carries the type and the argument, so the index *is* the argument. */
char widget2_handle_event(struct gui_event *e)
{
    int n;

    if (e == NULL)
        return 0;
    if (gui_pressed_index == -1) {
        switch (e->type) {
        case 4:
            hover_kind = 0xFF;
            hover_index = -1;
            hover_time = 0;
            if (e->key == 1) {
                n = widget2_hit_test(e->x, e->y);
                if (n != -1 && !widget2_test_flags(n, 2)) {
                    gui_pressed_kind = 2;
                    gui_pressed_index = n;
                }
                if (gui_pressed_index != -1) {
                    widget2_set_flags(gui_pressed_index, 4,
                                      (char)!widget2_test_flags(gui_pressed_index, 4));
                    widget2_draw_one(gui_pressed_index);
                    return 1;
                }
            }
            break;
        case 2:
            n = widget2_hit_test(e->x, e->y);
            if (e->key == 1 && n != -1 && !widget2_test_flags(n, 2)) {
                gui_pressed_kind = 2;
                gui_pressed_index = n;
                widget2_set_flags(n, 4, 1);
                widget2_draw_one(gui_pressed_index);
            } else if (n == -1) {
                if (hover_kind == 2) {
                    hover_index = n;
                    hover_kind = 0xFF;
                    hover_time = get_ticks();
                    return 0;
                }
            } else if (n != hover_index || hover_kind != 2) {
                hover_index = n;
                hover_kind = 2;
                hover_time = get_ticks();
                return 0;
            }
            break;
        default:
            break;
        }
    } else {
        if (e->type == 8 || (e->type == 2 && e->key == 0)) {
            /* ../src/widget24.c:85-93: the release carries the widget's index in
             * the event's `f8` and the **centre** of the widget in its point -
             * the screens read `e->f8` as "which hot rectangle" (`game_orbit.c`,
             * `game_colony_view.c`).  Posting `4 + index` as the key instead made
             * every rectangle act as index 0 and sent index 1 to the slider
             * branch, so this is the original's call, not a `ui_post_event`. */
            struct sc3_point p;

            p.x = 0;
            p.y = 0;
            if (gui_pressed_index >= 0 && gui_pressed_index < widget2_counter) {
                p.x = (short)((widget2_array[gui_pressed_index].x1
                               + widget2_array[gui_pressed_index].x2) / 2);
                p.y = (short)((widget2_array[gui_pressed_index].y1
                               + widget2_array[gui_pressed_index].y2) / 2);
            }
            sub_015ca0(0x2000, 4, gui_pressed_index, p, 0);
            gui_pressed_index = -1;
            gui_pressed_kind = -1;
            return 1;
        }
        if (e->type == 2) {
            n = widget2_hit_test(e->x, e->y);
            if (n != gui_pressed_index && !widget2_test_flags(n, 2)) {
                widget2_set_flags(gui_pressed_index, 4, 0);
                widget2_draw_one(gui_pressed_index);
                gui_pressed_index = n;
                if (n == -1) {
                    gui_pressed_kind = -1;
                } else {
                    widget2_set_flags(n, 4, 1);
                    widget2_draw_one(gui_pressed_index);
                }
            }
            return 1;
        }
    }
    return 0;
}

/* --- widgets of kind 4 (widget4*.c, w4fpos.c, wip/widg44wp.c) --------------
 * The bars.  Their draw/hit-test come from the draft wip/widg44wp.c: ../src has
 * no reconstruction of those two functions, and the draft reads as complete. */
static struct widget4 widget4_array[SC3_WIDGET4_MAX];

void widget4_reset(void)
{
    memset(widget4_array, 0, sizeof(widget4_array));
    widget4_counter = 0;
}

int widget4_count(void)
{
    return widget4_counter;
}

struct widget4 *widget4_ptr(int n)
{
    if (n < 0 || n >= widget4_counter)
        return NULL;
    return &widget4_array[n];
}

int widget4_add_one(struct widget4 *w)
{
    int n;

    n = widget4_counter;
    if (w == NULL || n == SC3_WIDGET4_MAX)
        return -1;
    widget4_counter++;
    widget4_array[n] = *w;
    if (gui_depth != 0) {
        widget4_array[n].x1 += gui_groups[gui_depth - 1].x1;
        widget4_array[n].y1 += gui_groups[gui_depth - 1].y1;
        widget4_array[n].x2 += gui_groups[gui_depth - 1].x1;
        widget4_array[n].y2 += gui_groups[gui_depth - 1].y1;
    }
    return n;
}

int widget4_add_n(struct widget4 *w, int n)
{
    char save;
    int first, i;

    save = gui_draw_enabled;
    gui_draw_enabled = 0;
    first = widget4_counter;
    if (w == NULL) {
        gui_draw_enabled = save;
        return -1;
    }
    for (i = 0; i < n && widget4_counter < SC3_WIDGET4_MAX; i++)
        widget4_add_one(&w[i]);
    gui_draw_enabled = save;
    if (i < n)
        return -1;
    return first;
}

void widget4_remove_last(void)
{
    int n;

    n = widget4_counter - 1;
    if (widget4_counter == 0)
        return;
    if (hover_kind == 4 && n == hover_index) {
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = get_ticks();
    }
    memset(&widget4_array[n], 0, sizeof(struct widget4));
    widget4_counter--;
}

void widget4_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        widget4_remove_last();
}

void widget4_remove_all(void)
{
    widget4_remove_n(widget4_counter);
}

void widget4_set_flags(int n, unsigned short f, char on)
{
    if (n >= 0 && n < widget4_counter) {
        if (on)
            widget4_array[n].flags |= f;
        else
            widget4_array[n].flags = (unsigned short)(widget4_array[n].flags & ~f);
        widget4_draw_one(n);
    }
}

char widget4_test_flags(int n, unsigned short f)
{
    if (n < 0 || n >= widget4_counter)
        return 0;
    return (char)((widget4_array[n].flags & f) == f);
}

/* w4fpos.c: where the full part of the bar ends */
int widget4_fill_pos(int n)
{
    int x1, y1, x2, y2, pos = 0, m;

    if (n < 0 || n >= widget4_counter)
        return 0;
    x1 = widget4_array[n].x1;
    y1 = widget4_array[n].y1;
    x2 = widget4_array[n].x2;
    y2 = widget4_array[n].y2;
    if (widget4_test_flags(n, 0x10)) {
        if (widget4_test_flags(n, 8)) {
            m = widget4_array[n].min;
            if (m >= widget4_array[n].max)
                pos = x1;
            else
                pos = x1 + (x2 - x1) * (widget4_array[n].value - m) / (widget4_array[n].max - m);
        }
        if (widget4_test_flags(n, 4)) {
            m = widget4_array[n].min;
            if (m >= widget4_array[n].max)
                pos = y1;
            else
                pos = (widget4_array[n].value - m) * (y2 - y1) / (widget4_array[n].max - m) + y1;
        }
    }
    return pos;
}

int widget4_hit_test(int x, int y)
{
    int n, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[3];
    for (n = start; n < widget4_counter; n++)
        if (x >= widget4_array[n].x1 && x < widget4_array[n].x2 && y >= widget4_array[n].y1
                && y < widget4_array[n].y2 && !widget4_test_flags(n, 1))
            return n;
    return -1;
}

void widget4_draw_one(int n)
{
    int i, b, y, x1, y1, x2, y2, pos, dx, dy, w, h;

    if (n < 0 || n >= widget4_counter)
        return;
    if (!gui_draw_enabled || widget4_test_flags(n, 1))
        return;
    x1 = widget4_array[n].x1;
    y1 = widget4_array[n].y1;
    x2 = widget4_array[n].x2;
    y2 = widget4_array[n].y2;
    pos = widget4_fill_pos(n);
    draw_begin();
    if (widget4_test_flags(n, 0x10)) {
        set_color(0);
        fill_rect(2, x1, y1, x2, y2);
        if (widget4_array[n].value != widget4_array[n].min) {
            if (widget4_test_flags(n, 8)) {
                dx = pos - x1;
                w = x2 - x1;
                b = x1 + 1;
                for (i = 0; i < w; i += 3) {
                    set_color(i < dx ? (short)widget4_array[n].color_full
                                     : (short)widget4_array[n].color_empty);
                    fill_rect(2, x1, y1, b, y2);
                    x1 += 3;
                    b += 3;
                }
            } else {
                dy = pos - y1;
                h = y2 - y1;
                b = y1 + 1;
                y = y1;
                for (i = 0; i < h; i += 3) {
                    set_color(i < dy ? (short)widget4_array[n].color_full
                                     : (short)widget4_array[n].color_empty);
                    fill_rect(2, x1, y, x1, b);
                    b += 3;
                    y += 3;
                }
            }
        }
    }
    draw_end();
}

/* 0x25DC0: set a bar's value, growing its range to include it, and redraw.
 * `min` follows the value down, `max` follows it up. */
void bar_set_value(int n, int v)
{
    struct widget4 *b = widget4_ptr(n);

    if (b == NULL || v == b->value)
        return;
    b->value = v;
    if (b->value <= b->min)
        b->min = b->value;
    if (b->value >= b->max)
        b->max = b->value;
    widget4_draw_one(n);
}

/* 0x25? : the slider of index N (the colony view's `struct slider`, whose label
 * is the widget3 `tip` field at +0x22) */
struct widget3 *slider_ptr(int n)
{
    return widget3_ptr(n);
}

void widget4_draw_all(void)
{
    int i, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[3];
    draw_begin();
    for (i = start; i < widget4_counter; i++)
        widget4_draw_one(i);
    draw_end();
}

/* ../src/widget44.c: only the widget under the mouse is tracked; a bar is not
 * pressable in the original either (it returns 0 whatever happens). */
char widget4_handle_event(struct gui_event *e)
{
    int n;

    if (e == NULL || gui_pressed_index != -1)
        return 0;
    switch (e->type) {
    case 4:
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = 0;
        break;
    case 2:
        n = widget4_hit_test(e->x, e->y);
        if (n == -1) {
            if (hover_kind != 4)
                return 0;
            hover_index = n;
            hover_kind = 0xFF;
        } else {
            if (n == hover_index && hover_kind == 4)
                return 0;
            hover_index = n;
            hover_kind = 4;
        }
        hover_time = get_ticks();
        break;
    default:
        break;
    }
    return 0;
}

/* --- widgets of kind 5 (widget5*.c, wset5.c, wip/widg55wp.c) ---------------
 * The text labels.  The draw comes from the draft wip/widg55wp.c (../src has no
 * reconstruction of it): the label prints the string at +0x10, or the int, short
 * or char it points at, in the colour and on the background the setters store. */
static struct widget5 widget5_array[SC3_WIDGET5_MAX];

void widget5_reset(void)
{
    memset(widget5_array, 0, sizeof(widget5_array));
    widget5_counter = 0;
}

int widget5_count(void)
{
    return widget5_counter;
}

struct widget5 *widget5_ptr(int n)
{
    if (n < 0 || n >= widget5_counter)
        return NULL;
    return &widget5_array[n];
}

int widget5_add_one(struct widget5 *w)
{
    int n;

    n = widget5_counter;
    if (w == NULL || n == SC3_WIDGET5_MAX)
        return -1;
    widget5_counter++;
    widget5_array[n] = *w;
    if (gui_depth != 0) {
        widget5_array[n].x1 += gui_groups[gui_depth - 1].x1;
        widget5_array[n].y1 += gui_groups[gui_depth - 1].y1;
        widget5_array[n].x2 += gui_groups[gui_depth - 1].x1;
        widget5_array[n].y2 += gui_groups[gui_depth - 1].y1;
    }
    return n;
}

int widget5_add_n(struct widget5 *w, int n)
{
    int first, i;

    first = widget5_counter;
    if (w == NULL)
        return -1;
    for (i = 0; i < n && widget5_counter < SC3_WIDGET5_MAX; i++)
        widget5_add_one(&w[i]);
    if (i < n)
        return -1;
    return first;
}

void widget5_remove_last(void)
{
    int n;

    n = widget5_counter - 1;
    if (widget5_counter == 0)
        return;
    if (hover_kind == 5 && n == hover_index) {
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = get_ticks();
    }
    memset(&widget5_array[n], 0, sizeof(struct widget5));
    widget5_counter--;
}

void widget5_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        widget5_remove_last();
}

void widget5_remove_all(void)
{
    widget5_remove_n(widget5_counter);
}

void widget5_set_flags(int n, unsigned short f, char on)
{
    if (n >= 0 && n < widget5_counter) {
        if (on)
            widget5_array[n].flags |= f;
        else
            widget5_array[n].flags = (unsigned short)(widget5_array[n].flags & ~f);
        widget5_draw_one(n);
    }
}

char widget5_test_flags(int n, unsigned short f)
{
    if (n < 0 || n >= widget5_counter)
        return 0;
    return (char)((widget5_array[n].flags & f) == f);
}

void label_set_text(int n, char *s)
{
    if (n >= 0 && n < widget5_counter && s != widget5_array[n].text) {
        widget5_array[n].text = s;
        widget5_draw_one(n);
    }
}

void label_set_color(int n, int c)
{
    if (n >= 0 && n < widget5_counter && c != widget5_array[n].color) {
        widget5_array[n].color = c;
        widget5_draw_one(n);
    }
}

/* ../src/wset5.c compares the new background with the *colour*, as the original
 * does (a quirk of the module, kept). */
void label_set_bg(int n, int c)
{
    if (n >= 0 && n < widget5_counter && c != widget5_array[n].color) {
        widget5_array[n].bg = c;
        widget5_draw_one(n);
    }
}

void label_set_f1e(int n, int v)
{
    if (n >= 0 && n < widget5_counter)
        widget5_array[n].f1e = v;
}

int widget5_hit_test(int x, int y)
{
    int n, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[4];
    for (n = start; n < widget5_counter; n++)
        if (x >= widget5_array[n].x1 && x < widget5_array[n].x2 && y >= widget5_array[n].y1
                && y < widget5_array[n].y2 && !widget5_test_flags(n, 1))
            return n;
    return -1;
}

void widget5_draw_one(int n)
{
    char buf[32];
    int x = 0, y = 0, x1, y1, x2, y2;
    char *s = NULL;

    if (n < 0 || n >= widget5_counter)
        return;
    if (!gui_draw_enabled || widget5_test_flags(n, 1))
        return;
    x1 = widget5_array[n].x1;
    y1 = widget5_array[n].y1;
    x2 = widget5_array[n].x2;
    y2 = widget5_array[n].y2;
    draw_begin();
    set_color((short)widget5_array[n].bg);
    fill_rect(2, x1, y1, x2, y2);
    if (widget5_test_flags(n, 2))
        s = widget5_array[n].text;
    if (widget5_test_flags(n, 4) && widget5_array[n].text != NULL) {
        sprintf(buf, "%d", *(int *)widget5_array[n].text);
        s = buf;
    }
    if (widget5_test_flags(n, 8) && widget5_array[n].text != NULL) {
        sprintf(buf, "%d", (int)*(short *)widget5_array[n].text);
        s = buf;
    }
    if (widget5_test_flags(n, 0x10) && widget5_array[n].text != NULL) {
        sprintf(buf, "%d", (int)*(signed char *)widget5_array[n].text);
        s = buf;
    }
    if (s != NULL) {
        load_font(2);
        x = x1;
        y = y1;
        if (widget5_test_flags(n, 0x40))
            x = (x1 + x2 - text_width((unsigned char *)s)) / 2 - 2;
        if (widget5_test_flags(n, 0x80))
            x = x2 - text_width((unsigned char *)s) - 4;
        set_text_pos(x + 2, y + 2);
        set_text_colors(widget5_array[n].color, widget5_array[n].bg);
        draw_text((unsigned char *)s);
    }
    draw_end();
}

void widget5_draw_all(void)
{
    int i, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[4];
    draw_begin();
    for (i = start; i < widget5_counter; i++)
        widget5_draw_one(i);
    draw_end();
}

/* ../src/widget54.c: a label only tracks the mouse under it. */
char widget5_handle_event(struct gui_event *e)
{
    int n;

    if (e == NULL || gui_pressed_index != -1)
        return 0;
    switch (e->type) {
    case 4:
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = 0;
        break;
    case 2:
        n = widget5_hit_test(e->x, e->y);
        if (n == -1) {
            if (hover_kind != 5)
                return 0;
            hover_index = n;
            hover_kind = 0xFF;
        } else {
            if (n == hover_index && hover_kind == 5)
                return 0;
            hover_index = n;
            hover_kind = 5;
        }
        hover_time = get_ticks();
        break;
    default:
        break;
    }
    return 0;
}

/* --- widgets of kind 3 (widget3*.c, w4fpos-like geometry, wip drafts) ------
 * Sliders and scroll bars.  The array holds 20, not 100 (`dat_0e5400[20]` in
 * ../src/widget31.c).  The thumb geometry, the drag and the draw come from the
 * drafts wip/widg35wp.c and wip/widgwip2.c; ../src has no reconstruction of
 * them, and they read as complete. */
static struct widget3 widget3_array[SC3_WIDGET3_MAX];

#define W3MIN(a, b) ((a) < (b) ? (a) : (b))
#define W3MAX(a, b) ((a) > (b) ? (a) : (b))

void widget3_reset(void)
{
    memset(widget3_array, 0, sizeof(widget3_array));
    widget3_counter = 0;
}

int widget3_count(void)
{
    return widget3_counter;
}

struct widget3 *widget3_ptr(int n)
{
    if (n < 0 || n >= widget3_counter)
        return NULL;
    return &widget3_array[n];
}

int widget3_add_one(struct widget3 *w)
{
    char save;
    int n;

    save = gui_draw_enabled;
    gui_draw_enabled = 0;
    n = widget3_counter;
    if (w == NULL || n == SC3_WIDGET3_MAX) {
        gui_draw_enabled = save;
        return -1;
    }
    widget3_counter++;
    widget3_array[n] = *w;
    if (gui_depth != 0) {
        widget3_array[n].x1 += gui_groups[gui_depth - 1].x1;
        widget3_array[n].y1 += gui_groups[gui_depth - 1].y1;
        widget3_array[n].x2 += gui_groups[gui_depth - 1].x1;
        widget3_array[n].y2 += gui_groups[gui_depth - 1].y1;
    }
    gui_draw_enabled = save;
    return n;
}

int widget3_add_n(struct widget3 *w, int n)
{
    int first, i;

    first = widget3_counter;
    if (w == NULL)
        return -1;
    for (i = 0; i < n && widget3_counter < SC3_WIDGET3_MAX; i++)
        widget3_add_one(&w[i]);
    if (i < n)
        return -1;
    return first;
}

void widget3_remove_last(void)
{
    int n;

    n = widget3_counter - 1;
    if (widget3_counter == 0)
        return;
    if (hover_kind == 3 && n == hover_index) {
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = get_ticks();
    }
    memset(&widget3_array[n], 0, sizeof(struct widget3));
    widget3_counter--;
}

void widget3_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        widget3_remove_last();
}

void widget3_remove_all(void)
{
    widget3_remove_n(widget3_counter);
}

void widget3_set_flags(int n, unsigned short f, char on)
{
    if (n >= 0 && n < widget3_counter) {
        if (on)
            widget3_array[n].flags |= f;
        else
            widget3_array[n].flags = (unsigned short)(widget3_array[n].flags & ~f);
        widget3_draw_one(n);
    }
}

char widget3_test_flags(int n, unsigned short f)
{
    if (n < 0 || n >= widget3_counter)
        return 0;
    return (char)((widget3_array[n].flags & f) == f);
}

int widget3_hit_test(int x, int y)
{
    int n, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[2];
    for (n = start; n < widget3_counter; n++)
        if (x >= widget3_array[n].x1 && x < widget3_array[n].x2 && y >= widget3_array[n].y1
                && y < widget3_array[n].y2 && !widget3_test_flags(n, 1))
            return n;
    return -1;
}

/* wip/widg35wp.c: the rectangle of the thumb (or of the filled part) */
void widget3_thumb_rect(int n, int out[4])
{
    int x1, y1, x2, y2, range, w, h, hw, hh;

    if (n < 0 || n >= widget3_counter) {
        out[0] = out[1] = out[2] = out[3] = 0;
        return;
    }
    x1 = widget3_array[n].x1;
    y1 = widget3_array[n].y1;
    x2 = widget3_array[n].x2;
    y2 = widget3_array[n].y2;
    out[0] = x1;
    out[1] = y1;
    out[2] = x2;
    out[3] = y2;
    range = widget3_array[n].max - widget3_array[n].min;
    if (widget3_test_flags(n, 0x10) && range != 0) {
        if (widget3_test_flags(n, 8)) {
            out[0] = (widget3_array[n].value - widget3_array[n].min) * (x2 - x1) / range + x1;
            out[1] = y1;
            out[2] = out[0] + widget3_array[n].step * (x2 - x1) / range;
            out[3] = y2;
        } else {
            out[0] = x1;
            out[1] = (widget3_array[n].value - widget3_array[n].min) * (y2 - y1) / range + y1;
            out[2] = x2;
            out[3] = out[1] + widget3_array[n].step * (y2 - y1) / range;
        }
    }
    if (widget3_test_flags(n, 0x20) || widget3_test_flags(n, 0x40)) {
        w = x2 - x1;
        h = y2 - y1;
        hw = w / 2;
        hh = h / 2;
        if (range != 0) {
            if (widget3_test_flags(n, 8)) {
                out[0] = (w - hh) * (widget3_array[n].value - widget3_array[n].min) / range + x1;
                out[2] = out[0] + hh;
            } else {
                out[1] = (h - hw) * (widget3_array[n].value - widget3_array[n].min) / range + y1;
                out[3] = hw + out[1];
            }
        } else if (widget3_test_flags(n, 8)) {
            out[0] = x1;
            out[2] = x1 + hh;
        } else {
            out[1] = y1;
            out[3] = y1 + hw;
        }
    }
}

/* wip/widg35wp.c: dragging moves the value between min and max - step */
void widget3_drag_update(int n, int x, int y)
{
    int t[4], w, span, pos, range;

    if (n < 0 || n >= widget3_counter)
        return;
    widget3_thumb_rect(n, t);
    range = widget3_array[n].max - widget3_array[n].min - widget3_array[n].step;
    if (widget3_test_flags(n, 8)) {
        w = t[2] - t[0];
        span = widget3_array[n].x2 - widget3_array[n].x1 - w;
        pos = W3MIN(W3MAX(x - widget3_array[n].x1 - w / 2, 0), span);
        if (span != 0)
            widget3_array[n].value = range * pos / span + widget3_array[n].min;
        else
            widget3_array[n].value = widget3_array[n].min;
    }
    if (widget3_test_flags(n, 4)) {
        w = t[3] - t[1];
        span = widget3_array[n].y2 - widget3_array[n].y1 - w;
        pos = W3MIN(W3MAX(y - widget3_array[n].y1 - w / 2, 0), span);
        if (span != 0)
            widget3_array[n].value = range * pos / span + widget3_array[n].min;
        else
            widget3_array[n].value = widget3_array[n].min;
    }
}

void widget3_draw_one(int n)
{
    int t[4], x1, y1, x2, y2;

    if (n < 0 || n >= widget3_counter)
        return;
    if (!gui_draw_enabled || widget3_test_flags(n, 1))
        return;
    x1 = widget3_array[n].x1;
    y1 = widget3_array[n].y1;
    x2 = widget3_array[n].x2;
    y2 = widget3_array[n].y2;
    widget3_thumb_rect(n, t);
    draw_begin();
    if (widget3_test_flags(n, 0x10)) {
        set_color(8);
        fill_rect(2, x1, y1, x2, y2);
        if (widget3_array[n].max - widget3_array[n].min > widget3_array[n].step) {
            set_color(7);
            fill_rect(2, t[0], t[1], t[2], t[3]);
            set_color(0x37);
            move_to((short)t[2], (short)t[1]);
            line_to((short)t[2], (short)t[3]);
            line_to((short)t[0], (short)t[3]);
            set_color(0x1F);
            move_to((short)t[0], (short)t[3]);
            line_to((short)t[0], (short)t[1]);
            line_to((short)t[2], (short)t[1]);
        }
    }
    if (widget3_test_flags(n, 0x20) || widget3_test_flags(n, 0x40)) {
        set_color(0);
        fill_rect(2, x1, y1, x2, y2);
        if (widget3_test_flags(n, 0x40)
                && widget3_array[n].max - widget3_array[n].min != 0) {
            set_color(widget3_test_flags(n, 0x80) ? (short)2 : (short)4);
            fill_rect(2, x1, y1, t[0], y2);
            set_color(0x15);
            fill_rect(1, x1, y1, x2, y2);
            set_color(0x1A);
            move_to((short)x1, (short)y2);
            line_to((short)x2, (short)y2);
            line_to((short)x2, (short)(y1 - 1));
        }
        set_color(7);
        fill_rect(2, t[0], t[1], t[2], t[3]);
        set_color(0x37);
        fill_rect(1, t[0], t[1], t[2], t[3]);
        set_color(0x1F);
        move_to((short)t[0], (short)(t[3] - 1));
        line_to((short)t[0], (short)t[1]);
        line_to((short)t[2], (short)t[1]);
    }
    draw_end();
}

void widget3_draw_all(void)
{
    int i, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[2];
    draw_begin();
    for (i = start; i < widget3_counter; i++)
        widget3_draw_one(i);
    draw_end();
}

/* ../src/widget34.c: pressing a slider starts a drag, every move updates it and
 * posts event 0x2000 with key 5 and the widget's index. */
char widget3_handle_event(struct gui_event *e)
{
    int n;

    if (e == NULL)
        return 0;
    if (gui_pressed_index == -1) {
        switch (e->type) {
        case 4:
            hover_kind = 0xFF;
            hover_index = -1;
            hover_time = 0;
            if (e->key == 1) {
                n = widget3_hit_test(e->x, e->y);
                if (n != -1 && !widget3_test_flags(n, 2)) {
                    gui_pressed_index = n;
                    gui_pressed_kind = 3;
                }
                if (gui_pressed_index != -1) {
                    widget3_drag_update(gui_pressed_index, e->x, e->y);
                    widget3_draw_one(gui_pressed_index);
                    /* ../src/widget34.c:46: the index goes into `f8` and the
                     * event's own point into the event - the screens read both
                     * (`game_colony_view.c:592-597`, `game_orbit.c:1405`) */
                    {
                        struct sc3_point p;

                        p.x = (short)e->x;
                        p.y = (short)e->y;
                        sub_015ca0(0x2000, 5, gui_pressed_index, p, 0);
                    }
                    return 1;
                }
            }
            break;
        case 2:
            n = widget3_hit_test(e->x, e->y);
            if (n == -1) {
                if (hover_kind == 3) {
                    hover_index = n;
                    hover_kind = 0xFF;
                    hover_time = get_ticks();
                }
            } else if (n != hover_index || hover_kind != 3) {
                hover_index = n;
                hover_kind = 3;
                hover_time = get_ticks();
                return 0;
            }
            break;
        default:
            break;
        }
    } else {
        switch (e->type) {
        case 8:
            widget3_drag_update(gui_pressed_index, e->x, e->y);
            widget3_draw_one(gui_pressed_index);
            {
                struct sc3_point p;

                p.x = (short)e->x;
                p.y = (short)e->y;
                sub_015ca0(0x2000, 5, gui_pressed_index, p, 0);
            }
            gui_pressed_kind = -1;
            gui_pressed_index = -1;
            return 1;
        case 2:
            widget3_drag_update(gui_pressed_index, e->x, e->y);
            widget3_draw_one(gui_pressed_index);
            {
                struct sc3_point p;

                p.x = (short)e->x;
                p.y = (short)e->y;
                sub_015ca0(0x2000, 5, gui_pressed_index, p, 0);
            }
            return 1;
        default:
            break;
        }
    }
    return 0;
}

/* wip/guiwip2.c: the slider setters keep min/max consistent with the value */
void slider_set_value(int n, int v)
{
    if (n >= 0 && n < widget3_counter && v != widget3_array[n].value) {
        widget3_array[n].value = v;
        widget3_array[n].min = W3MIN(widget3_array[n].min, widget3_array[n].value);
        widget3_array[n].max = W3MAX(widget3_array[n].max, widget3_array[n].value);
        widget3_draw_one(n);
    }
}

void slider_set_max(int n, int v)
{
    if (n >= 0 && n < widget3_counter && v != widget3_array[n].max) {
        widget3_array[n].max = v;
        widget3_array[n].min = W3MIN(widget3_array[n].min, widget3_array[n].max);
        widget3_array[n].value = W3MAX(widget3_array[n].min,
                                       W3MIN(widget3_array[n].max - widget3_array[n].step,
                                             widget3_array[n].value));
        widget3_draw_one(n);
    }
}

int slider_get_value(int n)
{
    if (n < 0 || n >= widget3_counter)
        return 0;
    return widget3_array[n].value;
}

/* --- widgets of kind 1 (widget1*.c, wip/widgwip2.c, wip/widg14wp.c) --------
 * Buttons with a picture.  The array holds 16 (`ui_menu2_bar[16]` in
 * ../src/widget1.c).  draw_one and handle_event come from the drafts
 * wip/widgwip2.c and wip/widg14wp.c; ../src has no reconstruction of them. */
static struct widget1 widget1_array[SC3_WIDGET1_MAX];

void widget1_reset(void)
{
    memset(widget1_array, 0, sizeof(widget1_array));
    widget1_counter = 0;
}

int widget1_count(void)
{
    return widget1_counter;
}

struct widget1 *widget1_ptr(int n)
{
    if (n < 0 || n >= widget1_counter)
        return NULL;
    return &widget1_array[n];
}

int widget1_add_one(struct widget1 *w)
{
    char save, disabled;
    int n, frames;

    save = gui_draw_enabled;
    gui_draw_enabled = 0;
    n = widget1_counter;
    if (w == NULL || n == SC3_WIDGET1_MAX) {
        gui_draw_enabled = save;
        return -1;
    }
    widget1_counter++;
    widget1_array[n] = *w;
    if (gui_depth != 0) {
        widget1_array[n].x += gui_groups[gui_depth - 1].x1;
        widget1_array[n].y += gui_groups[gui_depth - 1].y1;
    }
    frames = widget1_array[n].frames < 1 ? 1 : widget1_array[n].frames;
    widget1_array[n].frames = frames;
    disabled = widget1_test_flags(n, 0x10) ? 1 : 0;
    if (!disabled)
        widget1_set_flags(n, 2, 0);
    if (widget1_array[n].pic != (unsigned)-1)
        widget1_array[n].sprite = get_cached_picture(widget1_array[n].pic,
                                                     (unsigned)(frames + (disabled != 0)));
    gui_draw_enabled = save;
    return n;
}

int widget1_add_n(struct widget1 *w, int n)
{
    int first, i;

    first = widget1_counter;
    if (w == NULL)
        return -1;
    for (i = 0; i < n && widget1_counter < SC3_WIDGET1_MAX; i++)
        widget1_add_one(&w[i]);
    return first;
}

void widget1_remove_last(void)
{
    int n;

    n = widget1_counter - 1;
    if (widget1_counter == 0)
        return;
    if (hover_kind == 1 && n == hover_index) {
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = get_ticks();
    }
    memset(&widget1_array[n], 0, sizeof(struct widget1));
    widget1_counter--;
}

void widget1_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        widget1_remove_last();
}

void widget1_remove_all(void)
{
    widget1_remove_n(widget1_counter);
}

void widget1_set_flags(int n, unsigned short f, char on)
{
    if (n >= 0 && n < widget1_counter) {
        if (on)
            widget1_array[n].flags |= f;
        else
            widget1_array[n].flags = (unsigned short)(widget1_array[n].flags & ~f);
        widget1_draw_one(n);
    }
}

char widget1_test_flags(int n, unsigned short f)
{
    if (n < 0 || n >= widget1_counter)
        return 0;
    return (char)((widget1_array[n].flags & f) == f);
}

static void widget1_size(int n, int *w, int *h)
{
    /* a picture that did not load leaves an empty sprite: fall back to the box */
    if (widget1_array[n].pic != (unsigned)-1 && widget1_array[n].sprite != NULL
            && widget1_array[n].sprite->used != 0 && widget1_array[n].sprite->frames != NULL
            && widget1_array[n].frame < (int)widget1_array[n].sprite->used) {
        *w = widget1_array[n].sprite->frames[widget1_array[n].frame].w;
        *h = widget1_array[n].sprite->frames[widget1_array[n].frame].h;
    } else {
        *w = 0x22;
        *h = 0x22;
    }
}

int widget1_hit_test(int x, int y)
{
    int n, start, w, h;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[0];
    for (n = start; n < widget1_counter; n++) {
        widget1_size(n, &w, &h);
        if (x >= widget1_array[n].x && x < widget1_array[n].x + w
                && y >= widget1_array[n].y && y < widget1_array[n].y + h
                && !widget1_test_flags(n, 1))
            return n;
    }
    return -1;
}

/* wip/widgwip2.c: the picture (or a framed box) at the button's place, offset by
 * one when the button is pressed, with the screen under its lower and right
 * edges saved and put back so the frame looks flat. */
void widget1_draw_one(int n)
{
    struct sprite below, right;
    int x, y, x0, y0, w, h, fw, fh;
    int cur;

    if (n < 0 || n >= widget1_counter)
        return;
    if (!gui_draw_enabled || widget1_test_flags(n, 1))
        return;
    x0 = widget1_array[n].x;
    y0 = widget1_array[n].y;
    x = x0;
    y = y0;
    widget1_size(n, &w, &h);
    below = sprite_init();
    right = sprite_init();
    set_draw_origin(0, 0);
    capture_rect(&below, x0, (short)(y0 + h), (short)(x0 + w), (short)(h + y0));
    capture_rect(&right, (short)(x0 + w), (short)y0, (short)(x0 + w), (short)(y0 + h));
    cur = widget1_test_flags(n, 2) ? widget1_array[n].frames : widget1_array[n].frame;
    if (widget1_test_flags(n, 4)) {
        x += 1;
        y++;
    }
    draw_begin();
    if (widget1_array[n].pic != (unsigned)-1 && widget1_array[n].sprite != NULL
            && widget1_array[n].sprite->used != 0 && widget1_array[n].sprite->frames != NULL) {
        /* a picture pack with fewer records than the template names leaves a
         * short sequence: draw the first frame instead of reading past it */
        if (cur < 0 || cur >= (int)widget1_array[n].sprite->used)
            cur = 0;
        widget1_array[n].sprite->cur = (unsigned char)cur;
        draw_sprite_at(widget1_array[n].sprite, (short)x, (short)y);
    } else {
        fw = 0x22;
        fh = 0x22;
        set_color(0xF);
        fill_rect(1, x, y, fw + x, y + fh);
        set_color(8);
        move_to((short)x, (short)y);
        line_to((short)(x + fw), (short)y);
        move_to((short)x, (short)y);
        line_to((short)x, (short)(y + fh));
    }
    draw_sprite_at(&below, (short)x0, (short)(y0 + h));
    draw_sprite_at(&right, (short)(x0 + w), (short)y0);
    draw_end();
    sprite_free(&below);
    sprite_free(&right);
}

/* 0x25270 and 0x25280: the frame a widget1 draws (../src widget1.c's
 * `pad12`/`pad14` are the `ui_menu2_bar[n].frame` field at +0x0C).  The getter
 * does not bounds-check in the original; the port returns 0 outside. */
int widget1_get_frame(int n)
{
    if (n < 0 || n >= widget1_counter)
        return 0;
    return widget1_array[n].frame;
}

void widget1_set_frame(int n, int frame)
{
    if (n >= 0 && n < widget1_counter)
        widget1_array[n].frame = frame;
}

void widget1_draw_all(void)
{
    int i, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[0];
    draw_begin();
    for (i = start; i < widget1_counter; i++)
        widget1_draw_one(i);
    draw_end();
}

/* wip/widg14wp.c: a press highlights the button (offset 1,1), the release on it
 * advances the frame and posts event 0x2000 with key 3. */
char widget1_handle_event(struct gui_event *e)
{
    int n, w, h;

    if (e == NULL)
        return 0;
    if (gui_pressed_index == -1) {
        switch (e->type) {
        case 4:
            hover_kind = 0xFF;
            hover_index = -1;
            hover_time = 0;
            if (e->key == 1) {
                n = widget1_hit_test(e->x, e->y);
                if (n != -1 && !widget1_test_flags(n, 2)) {
                    gui_pressed_index = n;
                    gui_pressed_kind = 1;
                }
                if (gui_pressed_index != -1) {
                    play_sfx(0xF10, 1, 0);
                    widget1_set_flags(gui_pressed_index, 4, 1);
                    widget1_set_flags(gui_pressed_index, 8, 0);
                    widget1_draw_one(gui_pressed_index);
                    return 1;
                }
            }
            break;
        case 2:
            n = widget1_hit_test(e->x, e->y);
            if (n == -1) {
                if (hover_kind == 1) {
                    hover_index = n;
                    hover_kind = 0xFF;
                    hover_time = get_ticks();
                }
            } else if (n != hover_index || hover_kind != 1) {
                hover_index = n;
                hover_kind = 1;
                hover_time = get_ticks();
                return 0;
            }
            break;
        default:
            break;
        }
        return 0;
    }
    if (e->type == 8 || (e->type == 2 && e->key == 0)) {
        widget1_size(gui_pressed_index, &w, &h);
        if (widget1_array[gui_pressed_index].x <= e->x
                && e->x < (int)(w + widget1_array[gui_pressed_index].x)
                && widget1_array[gui_pressed_index].y <= e->y
                && e->y < (int)(h + widget1_array[gui_pressed_index].y)) {
            struct sc3_point p;

            widget1_set_flags(gui_pressed_index, 8, 1);
            widget1_set_flags(gui_pressed_index, 4, 0);
            if (++widget1_array[gui_pressed_index].frame == widget1_array[gui_pressed_index].frames)
                widget1_array[gui_pressed_index].frame = 0;
            widget1_draw_one(gui_pressed_index);
            /* ../src/wip/widg14wp.c:120: `sub_015ca0(0x2000, 3, gui_pressed_index,
             * e->p, 0)` - the click carries *which* button was pressed in the
             * event's `n` field (the port's `f8`).  Posting ui_post_event(0x2000, 3)
             * dropped it, so every panel button of the screens (the galaxy map's
             * 7..10, the system screen's 0/2/3/4, the orbit view's 0..4) read as
             * button 0: the colony screen could not be reached from the orbit
             * view at all.  The width of this bug: only a click on a live button
             * could show it - the tests posted their events themselves. */
            p.x = e->x;
            p.y = e->y;
            sub_015ca0(0x2000, 3, gui_pressed_index, p, 0);
        }
        gui_pressed_kind = -1;
        gui_pressed_index = -1;
        return 1;
    }
    if (e->type != 2)
        return 0;
    widget1_size(gui_pressed_index, &w, &h);
    if (e->x < widget1_array[gui_pressed_index].x
            || e->x >= (int)(w + widget1_array[gui_pressed_index].x)
            || e->y < widget1_array[gui_pressed_index].y
            || e->y >= (int)(h + widget1_array[gui_pressed_index].y)) {
        widget1_set_flags(gui_pressed_index, 4, 0);
        widget1_draw_one(gui_pressed_index);
    } else {
        widget1_set_flags(gui_pressed_index, 4, 1);
        widget1_draw_one(gui_pressed_index);
    }
    return 1;
}

/* --- widget kind 6 (widget6*.c): the clock, of which the game has one ------ */
static struct widget6 widget6_array[SC3_WIDGET6_MAX];

void widget6_reset(void)
{
    memset(widget6_array, 0, sizeof(widget6_array));
    widget6_counter = 0;
}

int widget6_count(void)
{
    return widget6_counter;
}

struct widget6 *widget6_ptr(int n)
{
    if (n < 0 || n >= widget6_counter)
        return NULL;
    return &widget6_array[n];
}

int widget6_add_one(struct widget6 *w)
{
    char save;
    int n;

    save = gui_draw_enabled;
    gui_draw_enabled = 0;
    n = widget6_counter;
    if (w == NULL || n == SC3_WIDGET6_MAX) {
        gui_draw_enabled = save;
        return -1;
    }
    widget6_counter++;
    widget6_array[n] = *w;
    if (gui_depth != 0) {
        widget6_array[n].x1 += gui_groups[gui_depth - 1].x1;
        widget6_array[n].y1 += gui_groups[gui_depth - 1].y1;
        widget6_array[n].x2 += gui_groups[gui_depth - 1].x1;
        widget6_array[n].y2 += gui_groups[gui_depth - 1].y1;
    }
    gui_draw_enabled = save;
    return n;
}

int widget6_add_n(struct widget6 *w, int n)
{
    int first, i;

    first = widget6_counter;
    if (w == NULL)
        return -1;
    for (i = 0; i < n && widget6_counter < SC3_WIDGET6_MAX; i++)
        widget6_add_one(&w[i]);
    if (i < n)
        return -1;
    return first;
}

void widget6_remove_last(void)
{
    int n;

    n = widget6_counter - 1;
    if (widget6_counter == 0)
        return;
    if (hover_kind == 6 && n == hover_index) {
        hover_kind = 0xFF;
        hover_index = -1;
        hover_time = get_ticks();
    }
    memset(&widget6_array[n], 0, sizeof(struct widget6));
    widget6_counter--;
}

void widget6_remove_n(int n)
{
    int i;

    for (i = 0; i < n; i++)
        widget6_remove_last();
}

void widget6_remove_all(void)
{
    widget6_remove_n(widget6_counter);
}

void widget6_set_flags(int n, unsigned short f, char on)
{
    if (n >= 0 && n < widget6_counter) {
        if (on)
            widget6_array[n].flags |= f;
        else
            widget6_array[n].flags = (unsigned short)(widget6_array[n].flags & ~f);
        widget6_draw_one(n);
    }
}

char widget6_test_flags(int n, unsigned short f)
{
    if (n < 0 || n >= widget6_counter)
        return 0;
    return (char)((widget6_array[n].flags & f) == f);
}

/* ../src/widget64.c: "Day %d, %03d:%02d" from the world day and time */
char *clock_format(void)
{
    static char buf[32];
    unsigned short h, m, d;
    int *day = world_day_ptr();
    int *time = world_time_ptr();

    /* ../src/widget64.c:32 declares the two as `unsigned short`: the clock reads
     * the LOW 16 bits of world_time, i.e. the time of the current day
     * (world_day = world_time >> 16), so "hhh:mm" runs 000:00..655:35 and starts
     * again every day.  The port read the whole int and showed 2000, 3000...
     * "hours" into a day. */
    d = (unsigned short)((unsigned short)(day != NULL ? *day : 0) + 1);
    h = (unsigned short)((unsigned short)(time != NULL ? *time : 0) / 100);
    m = (unsigned short)((unsigned short)(time != NULL ? *time : 0) % 100);
    sprintf(buf, "Day %d, %03d:%02d", (int)d, (int)h, (int)m);
    return buf;
}

void widget6_draw_one(int n)
{
    int x1, y1, x2, y2;
    char *s;

    if (n < 0 || n >= widget6_counter)
        return;
    if (!gui_draw_enabled || widget6_test_flags(n, 2))
        return;
    x1 = widget6_array[n].x1;
    y1 = widget6_array[n].y1;
    x2 = widget6_array[n].x2;
    y2 = widget6_array[n].y2;
    draw_begin();
    set_color(0);
    fill_rect(2, x1, y1, x2, y2);
    set_color(7);
    fill_rect(1, x1, y1, x2, y2);
    s = clock_format();
    load_font(2);
    set_text_pos((x1 + x2 - text_width((unsigned char *)s)) / 2 + 2, y1 + 3);
    set_text_colors(0xF, -1);
    draw_text((unsigned char *)s);
    draw_end();
}

void widget6_draw_all(void)
{
    int i, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[5];
    draw_begin();
    for (i = start; i < widget6_counter; i++)
        widget6_draw_one(i);
    draw_end();
}

int widget6_hit_test(int x, int y)
{
    int n, start;

    start = 0;
    if (gui_depth != 0)
        start = gui_groups[gui_depth - 1].base[5];
    for (n = start; n < widget6_counter; n++)
        /* widget64.c:143 tests `<=`: the clock's right and bottom edge belong to
         * it, which is where the day/time box's frame ends */
        if (x >= widget6_array[n].x1 && x <= widget6_array[n].x2 && y >= widget6_array[n].y1
                && y <= widget6_array[n].y2 && !widget6_test_flags(n, 2))
            return n;
    return -1;
}

/* ../src/widget64.c: a press takes the clock, a release over it posts event
 * 0x2000 with key 6, the widget's index and the event's point. */
char widget6_handle_event(struct gui_event *e)
{
    int n;

    if (e == NULL)
        return 0;
    if (gui_pressed_index == -1) {
        switch (e->type) {
        case 4:
            hover_kind = 0xFF;
            hover_index = -1;
            hover_time = 0;
            /* widget64.c:67-71: without this branch `gui_pressed_index` is never
             * set and the release below never runs - the clock was unclickable,
             * so the game-speed slider it opens was unreachable. */
            if (e->key == 1 && (n = widget6_hit_test(e->x, e->y)) != -1) {
                gui_pressed_index = n;
                gui_pressed_kind = 6;
                return 1;
            }
            break;
        case 2:
            n = widget6_hit_test(e->x, e->y);
            if (n == -1) {
                if (hover_kind == 6) {
                    hover_index = n;
                    hover_kind = 0xFF;
                    hover_time = get_ticks();
                }
            } else if (n != hover_index || hover_kind != 6) {
                hover_index = n;
                hover_kind = 6;
                hover_time = get_ticks();
                return 0;
            }
            break;
        default:
            break;
        }
    } else if (e->type == 8) {
        if (widget6_hit_test(e->x, e->y) != -1) {
            struct sc3_point p;

            p.x = (short)e->x;
            p.y = (short)e->y;
            sub_015ca0(0x2000, 6, gui_pressed_index, p, 0);
        }
        gui_pressed_kind = -1;
        gui_pressed_index = -1;
        return 1;
    }
    return 0;
}

/* --- the accessors addressed inside a group (../src/wset*.c) ---------------
 * Every one of them is the plain accessor applied to
 * `(gui_group_depth ? gui_groups[g].wN_base : 0) + n`: the group's `base[kind-1]`
 * when a group is pushed, plain index `n` otherwise.  The `test` variants and
 * the frame/label/plain setters simply forward, which is what the original's
 * "falls through into the next function" comments describe. */
int widget_group_base(int g, int kind)
{
    if (gui_depth == 0 || g < 0 || g >= gui_depth || kind < 1 || kind > 6)
        return 0;
    return gui_groups[g].base[kind - 1];
}

/* kind 1 (../src/wset1.c, wset1b.c) */
void widget1_set_flags_group(int g, int n, unsigned short f, char on)
{
    widget1_set_flags(widget_group_base(g, 1) + n, f, on);
}

char widget1_test_flags_group(int g, int n, unsigned short f)
{
    return widget1_test_flags(widget_group_base(g, 1) + n, f);
}

void widget1_set_frame_group(int g, int n, int frame)
{
    widget1_set_frame(widget_group_base(g, 1) + n, frame);
}

int widget1_get_frame_group(int g, int n)
{
    return widget1_get_frame(widget_group_base(g, 1) + n);
}

void widget1_set_tip_group(int g, int n, char *tip)
{
    widget1_set_tip(widget_group_base(g, 1) + n, tip);
}

/* ../src/wset1.c does not bounds-check this one; the port keeps to the array */
void widget1_set_tip(int n, char *tip)
{
    if (n >= 0 && n < widget1_counter)
        widget1_array[n].tip = tip;
}

void widget1_set_picture_group(int g, int n, unsigned pic)
{
    widget1_set_picture(widget_group_base(g, 1) + n, pic);
}

/* ../src/wset1b.c: the frame count asked of the picture cache grows by one when
 * the button is disabled (the disabled frame sits next to the normal ones). */
void widget1_set_picture(int n, unsigned pic)
{
    int frames;
    char dis;

    if (n < 0 || n >= widget1_counter)
        return;
    widget1_array[n].pic = pic;
    dis = widget1_test_flags(n, 0x10);
    frames = widget1_array[n].frames + (dis != 0);
    if (frames < 1)
        frames = 1;
    widget1_array[n].sprite = (pic != (unsigned)-1) ? get_cached_picture(pic, (unsigned)frames)
                                                    : NULL;
    widget1_draw_one(n);
}

/* kind 2 (../src/wset2.c) */
void widget2_set_flags_group(int g, int n, unsigned short f, char on)
{
    widget2_set_flags(widget_group_base(g, 2) + n, f, on);
}

char widget2_test_flags_group(int g, int n, unsigned short f)
{
    return widget2_test_flags(widget_group_base(g, 2) + n, f);
}

void widget2_set_tip_group(int g, int n, char *tip)
{
    widget2_set_tip(widget_group_base(g, 2) + n, tip);
}

void widget2_set_picture_group(int g, int n, unsigned pic)
{
    widget2_set_picture(widget_group_base(g, 2) + n, pic);
}

struct widget2 *widget2_ptr_checked(int n)
{
    if (n < 0 || n >= widget2_counter)
        return NULL;
    return &widget2_array[n];
}

/* kind 3 (../src/wset3c.c, wset3d.c, wip/guiwip2.c) */
void widget3_set_flags_group(int g, int n, unsigned short f, char on)
{
    widget3_set_flags(widget_group_base(g, 3) + n, f, on);
}

char widget3_test_flags_group(int g, int n, unsigned short f)
{
    return widget3_test_flags(widget_group_base(g, 3) + n, f);
}

int slider_get_value_group(int g, int n)
{
    return slider_get_value(widget_group_base(g, 3) + n);
}

int slider_get_max_group(int g, int n)
{
    int k = widget_group_base(g, 3) + n;

    if (k < 0 || k >= widget3_counter)
        return 0;
    return widget3_array[k].max;
}

void slider_set_value_group(int g, int n, int v)
{
    slider_set_value(widget_group_base(g, 3) + n, v);
}

void slider_set_max_group(int g, int n, int v)
{
    slider_set_max(widget_group_base(g, 3) + n, v);
}

/* kind 4 (../src/wset4c.c) */
void widget4_set_flags_group(int g, int n, unsigned short f, char on)
{
    widget4_set_flags(widget_group_base(g, 4) + n, f, on);
}

char widget4_test_flags_group(int g, int n, unsigned short f)
{
    return widget4_test_flags(widget_group_base(g, 4) + n, f);
}

/* ../src/wset4c.c: both colours redraw only when the value really changed */
void bar_set_color_full(int n, int c)
{
    if (n >= 0 && n < widget4_counter && c != widget4_array[n].color_full) {
        widget4_array[n].color_full = c;
        widget4_draw_one(n);
    }
}

void bar_set_color_empty(int n, int c)
{
    if (n >= 0 && n < widget4_counter && c != widget4_array[n].color_empty) {
        widget4_array[n].color_empty = c;
        widget4_draw_one(n);
    }
}

void bar_set_color_full_group(int g, int n, int c)
{
    bar_set_color_full(widget_group_base(g, 4) + n, c);
}

void bar_set_color_empty_group(int g, int n, int c)
{
    bar_set_color_empty(widget_group_base(g, 4) + n, c);
}

/* kind 5 (../src/wset5.c) */
void widget5_set_flags_group(int g, int n, unsigned short f, char on)
{
    widget5_set_flags(widget_group_base(g, 5) + n, f, on);
}

char widget5_test_flags_group(int g, int n, unsigned short f)
{
    return widget5_test_flags(widget_group_base(g, 5) + n, f);
}

void label_set_text_group(int g, int n, char *s)
{
    label_set_text(widget_group_base(g, 5) + n, s);
}

/* kind 6 (../src/wset6.c) */
void widget6_set_flags_group(int g, int n, unsigned short f, char on)
{
    widget6_set_flags(widget_group_base(g, 6) + n, f, on);
}

char widget6_test_flags_group(int g, int n, unsigned short f)
{
    return widget6_test_flags(widget_group_base(g, 6) + n, f);
}

/* ======================================================================== */
/* ../src/wset3.c, wset3b.c, wset3d.c, wset4.c, wset4b.c, wset4c.c,        */
/* wset5.c, wset6.c and widget52.c: the range setters and getters the       */
/* screens call by name, by index and by index in a group (the group        */
/* variants resolve the index through `widget_group_base`, which is the     */
/* original's `(gui_group_depth ? gui_groups[g].wN_base : 0) + n`).         */
/* ======================================================================== */

/* --- kind 3: sliders (../src/wset3.c, 0x24590-0x2460F) ------------------- */
void slider_set_step(int n, int v)
{
    if (n >= 0 && n < widget3_counter && v != widget3_array[n].step) {
        widget3_array[n].step = v;
        widget3_draw_one(n);
    }
}

void slider_set_step_group(int g, int n, int v)
{
    slider_set_step(widget_group_base(g, 3) + n, v);
}

int slider_get_step(int n)
{
    /* ../src/wset3.c's `return dat_0e5400[n].step` has no bounds test: an
     * out-of-range index reads the next record, so the port answers 0 */
    if (n < 0 || n >= widget3_counter)
        return 0;
    return widget3_array[n].step;
}

int slider_get_step_group(int g, int n)
{
    return slider_get_step(widget_group_base(g, 3) + n);
}

/* ../src/wset3b.c, 0x246D0-0x246FF: the minimum */
int slider_get_min(int n)
{
    if (n < 0 || n >= widget3_counter)
        return 0;
    return widget3_array[n].min;
}

int slider_get_min_group(int g, int n)
{
    return slider_get_min(widget_group_base(g, 3) + n);
}

/* ../src/wset3d.c, 0x248A0-0x2496F: the maximum and the label */
int slider_get_max(int n)
{
    if (n < 0 || n >= widget3_counter)
        return 0;
    return widget3_array[n].max;
}

void slider_set_label(int n, char *s)
{
    if (n >= 0 && n < widget3_counter)
        widget3_array[n].label = s;
}

void slider_set_label_group(int g, int n, char *s)
{
    slider_set_label(widget_group_base(g, 3) + n, s);
}

/* --- kind 4: bars (../src/wset4.c, wset4b.c, wset4c.c) ------------------- */
int bar_get_min(int n)
{
    struct widget4 *b = widget4_ptr(n);

    if (b == NULL)
        return 0;
    return b->min;
}

int bar_get_min_group(int g, int n)
{
    return bar_get_min(widget_group_base(g, 4) + n);
}

int bar_get_value(int n)
{
    struct widget4 *b = widget4_ptr(n);

    if (b == NULL)
        return 0;
    return b->value;
}

int bar_get_value_group(int g, int n)
{
    return bar_get_value(widget_group_base(g, 4) + n);
}

int bar_get_max(int n)
{
    struct widget4 *b = widget4_ptr(n);

    if (b == NULL)
        return 0;
    return b->max;
}

int bar_get_max_group(int g, int n)
{
    return bar_get_max(widget_group_base(g, 4) + n);
}

/* ../src/wset4c.c's `bar_set_f26`: the field at +0x26, which the colony view
 * carries as the bar's own datum (`pad1e[0xC]` in ../src/widget4.c) */
void bar_set_f26(int n, int v)
{
    struct widget4 *b = widget4_ptr(n);

    if (b != NULL)
        b->f26 = v;
}

void bar_set_f26_group(int g, int n, int v)
{
    bar_set_f26(widget_group_base(g, 4) + n, v);
}

/* ../src/wset4c.c's `widget4_ptr_n` answers `&dat_0e3748[n]` unchecked; the port
 * bounds its arrays (PORTING.md item 5), so this is the checked pointer */
struct widget4 *widget4_ptr_n(int n)
{
    return widget4_ptr(n);
}

struct widget4 *widget4_ptr_group(int g, int n)
{
    return widget4_ptr_n(widget_group_base(g, 4) + n);
}

/* --- kind 5: labels (../src/wset5.c, widget52.c) ------------------------- */
void label_set_color_group(int g, int n, int c)
{
    label_set_color(widget_group_base(g, 5) + n, c);
}

void label_set_bg_group(int g, int n, int c)
{
    label_set_bg(widget_group_base(g, 5) + n, c);
}

void label_set_f1e_group(int g, int n, int v)
{
    label_set_f1e(widget_group_base(g, 5) + n, v);
}

/* ../src/widget52.c: `return dat_0e2820[n].value` - the dword at +0x10 of the
 * label record, which the original's own struct views as an `int value` and
 * which the port stores as the text pointer.  A label whose flags say "int"
 * points it at the number it draws, so the dword *is* the value. */
int widget5_get_value(int n)
{
    if (n < 0 || n >= widget5_counter)
        return 0;
    return (int)(intptr_t)widget5_array[n].text;
}

/* --- kind 6: the clock (../src/wset6.c, 0x24FA0-0x2503F) ----------------- */
void widget6_set_f12(int n, int v)
{
    if (n >= 0 && n < widget6_counter)
        widget6_array[n].f12 = v;
}

void widget6_set_f12_group(int g, int n, int v)
{
    widget6_set_f12(widget_group_base(g, 6) + n, v);
}

/* --- ../src/guigrp3.c: the groups' own events (0x23E10-0x23F5F) ----------
 * Enter and Esc on the topmost group are posted as events 0x2000 with 1 and 2,
 * a click on a group is remembered as the widget being pressed and a release
 * away from it posts the click.  `gui_dispatch_event` calls this last (the
 * `gui_pressed_kind == 0` branch). */
char gui_group_handle_event(struct gui_event *e)
{
    struct sc3_point p;
    int top;
    int n;

    p.x = e->x;
    p.y = e->y;

    if (gui_pressed_index == -1) {
        switch (e->type) {
        case 4:
            if (gui_depth != 0) {
                gui_pressed_index = gui_depth - 1;
                gui_pressed_kind = 0;
            }
            break;
        case 1:
            if (gui_depth > 0) {
                top = gui_depth - 1;
                if (e->key == 13)
                    sub_015ca0(0x2000, 1, top, p, 0);
                if (e->key == 27) {
                    sub_015ca0(0x2000, 2, top, p, 0);
                    return (char)gui_depth;
                }
            }
            break;
        default:
            break;
        }
    } else {
        switch (e->type) {
        case 8:
            n = gui_group_hit_test(e->x, e->y);
            if (n != gui_pressed_index && e->key == 1)
                sub_015ca0(0x2000, 1, gui_pressed_index, p, 0);
            if (e->key == 2)
                sub_015ca0(0x2000, e->key, gui_pressed_index, p, 0);
            gui_pressed_kind = -1;
            gui_pressed_index = -1;
            break;
        default:
            break;
        }
    }
    return (char)gui_depth;
}
