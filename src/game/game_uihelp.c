/* The help screens - see game_uihelp.h.
 *
 * The bodies are ../src/uihelp.c's `sub_016b90` (0x16B90), ../src/uihelp3.c's
 * `ui_draw_help_frame` (0x16BE0) and ../src/uihelp2.c's
 * `ui_wait_key_or_timeout` (0x16EE0), `ui_play_help_pages` (0x16F40) and
 * `show_help_screen` (0x17060), copied statement for statement.  All five are
 * `equiv.py`-equivalent to the image's own code (300 runs each), and their
 * callees are ported: the drawing (game_draw.c, game_video.c), the text contexts
 * (game_tctx.c), the font (game_font.c), the sprites and the picture cache
 * (game_sprite.c, game_piccache.c), the keyboard, the mouse and
 * `poll_event` (game_input.c), the clock (game_clock.c) and the two timers
 * (game_hooks.c).
 *
 * What the port changes, and only this:
 *
 *  1. A page's `title`/`text` is an image address, so it goes through
 *     `uihelp_str` before it is drawn - in the original the field *is* a
 *     pointer, because the image sits at that address.
 *  2. The eight page lists are bound once from the loaded image instead of
 *     being absolute-address externs; the counts are the ones
 *     `show_help_screen`'s disassembly moves into `edx` before each call
 *     (0x37, 0x24, 0x2D, 0x1E and four times 2).
 *  3. `game_uihelp_*` count what a run played (a test hook);
 *     `game_uihelp_pages` is the port's own, nothing in the original calls it.
 */
#include "game_uihelp.h"

#include "game_clock.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_tctx.h"
#include "game_video.h"

#include <string.h>

int game_uihelp_pages_played;
int game_uihelp_pictures;
int game_uihelp_waits;

/* 1 while `show_help_screen` has its pages up - see the header. */
static int uihelp_active;

int game_uihelp_is_active(void)
{
    return uihelp_active;
}

/* The image's own data. */
static const sc3_data *uh_data;

/* The "%s\n\n" of a titled page and the prompt of the last page. */
static char *uh_title_fmt;
static char *uh_prompt;

/* The eight lists, in the order `show_help_screen` switches on `which`. */
struct help_table {
    char which;
    uint32_t va;
    int count;
};

static const struct help_table uh_tables[] = {
    { 1, SC3_HELP_MAIN_VA,     0x37 },      /* the quadrant/system help, F1 */
    { 2, SC3_HELP_SYSTEM_VA,   0x24 },
    { 3, SC3_HELP_ORBIT_VA,    0x2D },
    { 4, SC3_HELP_COLONY_VA,   0x1E },
    { 6, SC3_HELP_CONTROLS_VA, 2    },
    { 7, SC3_HELP_TITLE_VA,    2    },      /* "STAR CONTROL 3 HELP" */
    { 8, SC3_HELP_MENU_VA,     2    },      /* "MAIN MENU HELP" */
    { 9, SC3_HELP_MELEE_VA,    2    }       /* "HYPER MELEE HELP" */
};

static char *uihelp_str(uint32_t va)
{
    if (va == 0 || uh_data == NULL)
        return NULL;
    return (char *)sc3_data_at(uh_data, va);
}

int game_uihelp_init_world(const sc3_data *data)
{
    size_t i;

    if (data == NULL)
        return -1;
    uh_data = data;
    for (i = 0; i < sizeof(uh_tables) / sizeof(uh_tables[0]); i++) {
        if (sc3_data_at(data, uh_tables[i].va) == NULL)
            return -1;
    }
    uh_title_fmt = uihelp_str(SC3_HELP_TITLE_FMT_VA);
    uh_prompt = uihelp_str(SC3_HELP_PROMPT_VA);
    if (uh_title_fmt == NULL || uh_prompt == NULL)
        return -1;
    return 0;
}

const struct help_page *game_uihelp_pages(char which, int *count_out)
{
    size_t i;

    for (i = 0; i < sizeof(uh_tables) / sizeof(uh_tables[0]); i++) {
        if (uh_tables[i].which == which && uh_data != NULL) {
            if (count_out != NULL)
                *count_out = uh_tables[i].count;
            return (const struct help_page *)sc3_data_at(uh_data, uh_tables[i].va);
        }
    }
    if (count_out != NULL)
        *count_out = 0;
    return NULL;
}

/* --- ../src/uihelp.c: a picture over the whole screen -------------------- */
void sub_016b90(int pic)
{
    game_uihelp_pictures++;
    draw_begin();
    if (pic == -1) {
        clear_screen(0);
        read_picture_header(0xD20000);
        clear_palette();
    } else {
        draw_sprite(get_cached_picture((unsigned)pic, 1));
    }
    draw_end();
    commit_palette();
}

/* --- ../src/uihelp3.c: one page ------------------------------------------ */
void ui_draw_help_frame(struct help_page *p)
{
    int r;
    int ctx;
    int x;
    int b;
    int h;
    int y;
    char *title = uihelp_str(p->title);
    char *text = uihelp_str(p->text);

    draw_begin();
    load_font(1);
    set_text_colors(0xE, -1);
    if (text)
        h = text_wrap_height(text, 1, 1, p->value);
    else
        h = 0;
    h += cursor_h;
    if ((p->flags & 0x100) && title)
        h += cursor_h * 2;
    if (p->x)
        x = p->x;
    else
        x = (0x280 - p->value) / 2;
    r = p->value + x;
    y = p->y;
    b = y + h;
    if (!(p->flags & 0x200)) {
        set_color(0);
        fill_rect(2, x, y, r, b);
        set_color(0xE);
        fill_rect(1, x, y, r, b);
    }
    ctx = push_text_context(x, y, r, b + cursor_h * 2);
    text_context_select(ctx);
    if ((p->flags & 0x100) && title) {
        text_context_set_indent(ctx, (p->value - text_width((unsigned char *)title)) / 2,
                                cursor_half_h);
        text_printf(uh_title_fmt, title);
    }
    if (text) {
        if (p->flags & 0x400)
            text_context_set_indent(ctx, (p->value - text_width((unsigned char *)text)) / 2,
                                    cursor_half_h + (title ? cursor_h * 2 : 0));
        text_printf(text);
    }
    pop_text_context(ctx);
    if (p->flags & 0xF000) {
        /* The original leaves `t` unset for an arrow direction that is none of
         * 0x1000/0x2000/0x4000/0x8000 (it then marks a dirty band from a stack
         * garbage to the arrow's end); no page of the eight lists has one, and
         * the port starts it at 0 so the compiler's /W4 is happy. */
        int t = 0;
        int ay;
        int ax;
        short my;
        short mx;

        ax = p->ax;
        ay = p->ay;
        set_color(0xE);
        switch (p->flags & 0xF000) {
        case 0x1000:
        case 0x2000:
            if ((p->flags & 0xF000) != 0x1000)
                x = r;
            t = (b + y) / 2;
            mx = (short)((ax + x) / 2);
            draw_line((short)x, (short)t, mx, (short)t);
            line_to(mx, (short)ay);
            break;
        case 0x4000:
        case 0x8000:
            mx = (short)((r + x) / 2);
            if ((p->flags & 0xF000) != 0x4000)
                y = b;
            t = y;
            my = (short)((ay + y) / 2);
            draw_line(mx, (short)t, mx, my);
            line_to((short)ax, my);
            break;
        }
        line_to((short)ax, (short)ay);
        mark_dirty_rows((short)t, (short)ay);
    }
    draw_end();
}

/* --- ../src/uihelp2.c: the waits and the page loop ----------------------- */
void ui_wait_key_or_timeout(int t)
{
    game_uihelp_waits++;
    key_flush();
    mouse_wait_release();
    if (t) {
        set_timer(t);
        while (!poll_event() && !timer_expired())
            ;
    } else {
        while (!poll_event())
            ;
    }
}

void ui_play_help_pages(struct help_page *pages, int n)
{
    int i;
    struct help_page *p;

    if (pages == NULL)
        return;
    for (i = 0; i < n; i++) {
        p = &pages[i];
        game_uihelp_pages_played++;
        switch (p->flags & 0xF) {
        case 1:
            sub_016b90(p->value);
            break;
        case 2:
            ui_draw_help_frame(p);
            if (p->text && !(p->flags & 0x800))
                ui_wait_key_or_timeout((int)(strlen(uihelp_str(p->text)) * 20));
            break;
        case 4:
            ui_wait_key_or_timeout(p->value);
            break;
        case 8:
            ui_wait_key_or_timeout(250);
            draw_begin();
            load_font(1);
            /* `uh_prompt` is NULL only before `game_uihelp_init_world`, which is
             * a state the original cannot be in (its string is at 0x0AF064). */
            if (uh_prompt != NULL)
                draw_text_shadowed(0xE, (0x27F - text_width((unsigned char *)uh_prompt)) / 2,
                                   0x1C7, (unsigned char *)uh_prompt);
            draw_end();
            ui_wait_key_or_timeout(0);
            break;
        }
        mouse_wait_release();
        if (poll_key() == 0x1B)
            break;
    }
}

void show_help_screen(char which)
{
    struct sprite save;
    char depth;
    const struct help_page *pages;
    int count;

    game_uihelp_pages_played = 0;
    game_uihelp_pictures = 0;
    game_uihelp_waits = 0;

    clock_pause();
    depth = (char)get_draw_depth();
    if (depth)
        draw_end();
    set_draw_origin(0, 0);
    save = sprite_init();
    capture_rect(&save, 0, 0, 0x27F, 0x1DF);
    pages = game_uihelp_pages(which, &count);
    uihelp_active = 1;
    if (pages != NULL && count > 0)
        ui_play_help_pages((struct help_page *)pages, count);
    uihelp_active = 0;
    mouse_wait_release();
    key_flush();
    draw_sprite(&save);
    sprite_free(&save);
    if (depth)
        draw_begin();
    if (which != (char)7 && which != (char)8 && which != (char)6)
        clock_resume();
}
