/* The fleet editor of HyperMelee - see game_melee_fleetset.h.
 *
 * The bodies are ../src's (fcatrows.c, fcathov.c, mfleet2.c/3.c/4.c, mfltio.c,
 * mfltdlg.c) and the four drafts of wip/ (mfscrwip.c, mfltwip.c, mfnavwip.c,
 * mfsetwip.c).  What changes is what the port calls what:
 *
 *  - the image's variables and strings are reached through MELEE_AT / the
 *    accessors of the header (the battle binds the image, `melee_battle_bind`);
 *  - `open_handle(name, "r+b")` is `game_files_open_path` - a path handle is a
 *    memory buffer in the port, and `close_handle` writes a "w+b" one back
 *    (game_files.h);
 *  - the drafts' `struct ev` is `struct ui_event` (`ev.pos.x`/`.y` for
 *    `ev.x`/`ev.y`), and `ui_button_bar[...].tooltip = (unsigned)dat_0a9...` is
 *    a host pointer to the image's string (`fleet_str`);
 *  - `melee_starfield_init`/`_free` are `game_melee_starfield_init`/`_free`.
 */
#include "game_melee_fleetset.h"

#include "game_audio.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_files.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_melee.h"
#include "game_melee_battle.h"
#include "game_melee_menubar.h"
#include "game_menubar.h"
#include "game_piccache.h"
#include "game_savedlg.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the image's variables ----------------------------------------------- */
#define CATALOGUE_TOP     melee_catalogue_top_ptr()
#define CATALOGUE_OFFSET  (*melee_catalogue_offset_ptr())
#define CATALOGUE_BUTTONS (*melee_catalogue_buttons_ptr())
#define CATALOGUE_STEP    (*melee_catalogue_step_ptr())
#define CLASS_COUNT       (*melee_class_count_ptr())
#define SCORE_LIMIT       melee_score_limit_ptr()
#define SIDE(p)           (*melee_side_value_ptr(p))

#define MELEE_PLAYER  melee_player_ptr()
#define MELEE_NAMES   melee_names_ptr()
#define MELEE_SCORE   melee_score_ptr()

/* The fleet screen's button base of the draft: `B = ui_button_count`. */
#define M (ui_button_count - CATALOGUE_BUTTONS)
#define N ui_button_count
#define HIT(i, px, py) ((px) >= ui_button_bar[i].x && (px) <= ui_button_bar[i].x + ui_button_bar[i].w && \
                        (py) >= ui_button_bar[i].y && (py) <= ui_button_bar[i].y + ui_button_bar[i].h)

/* PORT-ONLY: the image's `fleet_name` is a heap pointer the dialogs set; the
 * port keeps the pointer itself (../src/mfltdlg.c mallocs and frees it). */
static char *fleet_name;

char **fleet_name_cell(void)
{
    return &fleet_name;
}

static char *fleet_str(uint32_t va)
{
    return (char *)MELEE_AT(va);
}

unsigned short *melee_catalogue_top_ptr(void)
{
    return (unsigned short *)MELEE_AT(SC3_CATALOGUE_TOP_VA);
}

short *melee_catalogue_offset_ptr(void)
{
    return (short *)MELEE_AT(SC3_CATALOGUE_OFFSET_VA);
}

unsigned short *melee_catalogue_buttons_ptr(void)
{
    return (unsigned short *)MELEE_AT(SC3_CATALOGUE_BUTTONS_VA);
}

short *melee_catalogue_step_ptr(void)
{
    return (short *)MELEE_AT(SC3_CATALOGUE_STEP_VA);
}

const unsigned short *melee_catalogue_brake_dist_ptr(void)
{
    return (const unsigned short *)MELEE_AT(SC3_CATALOGUE_BRAKE_VA);
}

short *melee_class_count_ptr(void)
{
    return (short *)MELEE_AT(SC3_FLEET_CLASS_COUNT_VA);
}

unsigned short *melee_score_limit_ptr(void)
{
    return (unsigned short *)MELEE_AT(SC3_FLEET_SCORE_LIMIT_VA);
}

/* 0x0C1968 holds the address of the image's "FLEET" (0x0A9130). */
char *fleet_dir_name_str(void)
{
    const uint32_t *cell = (const uint32_t *)MELEE_AT(SC3_FLEET_DIR_NAME_VA);

    if (*cell == 0)
        return NULL;
    return (char *)MELEE_AT(*cell);
}

/* The directory the fleet list is walked in: the game's own directory.  The
 * original's `save_file_find_first()` is `"\%s*.SAV"` joined onto the game's
 * path (`game_path_join(5, ...)`), so with `save_dir` = "FLEET" it looks for
 * `FLEET*.SAV` next to the game - `fleet_dir_name` is a name *prefix*, not a
 * directory.  `../src/mfltdlg.c`'s fleet_dir_has_files does the same. */
static const char *fleet_game_dir(void)
{
    const char *dir = game_files_game_dir();

    if (dir != NULL && dir[0] != '\0')
        return dir;
    return ".";
}

/* --- ../src/mmenu.c: the classes the catalogue offers (main_menu_loop) ----
 * The fleet editor's catalogue shows `melee_class_count` rows; the main menu
 * counts the available classes into it once, on the way in. */
void melee_count_available_classes(void)
{
    short i;

    /* the image's variable: a test or a driver that runs the menu without the
     * battle bound (no `game_melee_init`) has nowhere to count into */
    if (melee_image == NULL)
        return;
    *melee_class_count_ptr() = 0;
    for (i = 0; i < 27; i++)
        if (melee_classes[i].avail)
            (*melee_class_count_ptr())++;
}

/* --- ../src/fcatrows.c: the seven rows of the catalogue (0x393A0) -------- */
void fleet_catalogue_draw_rows(unsigned short top)
{
    char buf[60];
    unsigned short i, c = 0;

    ui_tooltip_erase();
    set_clip_rect(0x259, 0x15, 0x27C, 0x109);
    load_font(2);
    set_text_outline_color(-1);
    set_text_colors(0xF, -1);
    for (i = 0; i < 7; i++) {
        if (i < CLASS_COUNT)
            while (melee_class_info[c = (top + i) % 25].available == 0)
                top++;
        set_draw_origin(0x259, i * 0x23 + 0x14);
        draw_sprite(get_cached_picture(0x31, 1));
        if (i < CLASS_COUNT) {
            set_draw_origin(0x25A, i * 0x23 + 0x15);
            draw_sprite(get_cached_picture(melee_class_info[c].icon, 1));
            sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), melee_class_info[c].cost);
            set_text_pos(0x27C - text_width((unsigned char *)buf),
                         (i + 1) * 0x23 + 0x15 - cursor_h - 1);
            draw_text((unsigned char *)buf);
        }
    }
    reset_clip_rect();
    set_draw_origin(0, 0);
    ui_tooltip_set_hover();
}

/* --- ../src/fcathov.c: the highlighted row (0x389C0) --------------------- */
void fleet_catalogue_draw_hover_row(short n)
{
    char buf[60];
    unsigned short row, i, k, c = 0;

    draw_begin();
    k = 0;
    row = (unsigned short)(n - (ui_button_count - CATALOGUE_BUTTONS - 6));
    for (i = 0; i <= row; i++) {
        while (melee_class_info[c = (CATALOGUE_TOP[melee_edit_side] + k) % 25].available == 0)
            k++;
        k++;
    }
    ui_tooltip_erase();
    set_draw_origin(0x259, row * 0x23 + 0x14);
    draw_sprite(get_cached_picture(0x31, 1));
    if (row < CLASS_COUNT) {
        set_draw_origin(0x25A, row * 0x23 + 0x15);
        draw_sprite(get_cached_picture(melee_class_info[c].icon, 1));
        load_font(2);
        set_text_outline_color(-1);
        set_text_colors(0xF, -1);
        sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), melee_class_info[c].cost);
        set_text_pos(0x27C - text_width((unsigned char *)buf),
                     (row + 1) * 0x23 + 0x15 - cursor_h - 1);
        draw_text((unsigned char *)buf);
    }
    set_draw_origin(0, 0);
    ui_tooltip_set_hover();
    draw_end();
}

/* --- wip/mfscrwip.c: scrolling the catalogue (0x39510) ------------------ */
void fleet_catalogue_scroll(short n, unsigned short x1, unsigned short y1, short x2, short y2)
{
    char buf[60];
    short c, base, old;

    set_clip_rect((short)x1, (short)y1, x2, y2);
    load_font(2);
    set_text_outline_color(-1);
    set_text_colors(0xF, -1);
    if (n >= 1) {
        scroll_rect((short)x1, (short)y1, x2, (short)(y2 - n), (short)x1, (short)(y1 + n));
        CATALOGUE_OFFSET += n;
        base = (short)(y1 + CATALOGUE_OFFSET);
        while (!melee_class_info[c = CATALOGUE_TOP[melee_edit_side]].available)
            CATALOGUE_TOP[melee_edit_side] = (unsigned short)((CATALOGUE_TOP[melee_edit_side] + 24) % 25);
        set_draw_origin((int)x1, base - 1);
        draw_sprite(get_cached_picture(0x31, 1));
        set_draw_origin(x1 + 1, base);
        draw_sprite(get_cached_picture(melee_class_info[c].icon, 1));
        if (cursor_h - 0x22 <= CATALOGUE_OFFSET) {
            sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), melee_class_info[c].cost);
            set_text_pos(0x27C - text_width((unsigned char *)buf), base + 0x23 - cursor_h - 1);
            draw_text((unsigned char *)buf);
        }
        if (CATALOGUE_OFFSET >= 1) {
            do
                c = (short)(CATALOGUE_TOP[melee_edit_side] =
                                (unsigned short)((CATALOGUE_TOP[melee_edit_side] + 24) % 25));
            while (!melee_class_info[c].available);
            CATALOGUE_OFFSET -= 0x23;
            base -= 0x23;
            set_draw_origin((int)x1, base - 1);
            draw_sprite(get_cached_picture(0x31, 1));
            set_draw_origin(x1 + 1, base);
            draw_sprite(get_cached_picture(melee_class_info[c].icon, 1));
            if (CATALOGUE_OFFSET >= cursor_h - 0x22) {
                sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), melee_class_info[c].cost);
                set_text_pos(0x27C - text_width((unsigned char *)buf), base + 0x23 - cursor_h - 1);
                draw_text((unsigned char *)buf);
            }
        }
    } else if (n <= -1) {
        scroll_rect((short)x1, (short)(y1 - n), x2, (short)(y2 + 1), (short)x1, (short)y1);
        old = CATALOGUE_OFFSET = (short)(CATALOGUE_OFFSET + n);
        base = (short)(y1 + CATALOGUE_OFFSET + 0xF5);
        while (!melee_class_info[c = (short)((CATALOGUE_TOP[melee_edit_side] + 7) % 25)].available)
            CATALOGUE_TOP[melee_edit_side] = (unsigned short)((CATALOGUE_TOP[melee_edit_side] + 1) % 25);
        set_draw_origin((int)x1, base - 1);
        draw_sprite(get_cached_picture(0x31, 1));
        set_draw_origin(x1 + 1, base);
        draw_sprite(get_cached_picture(melee_class_info[c].icon, 1));
        if (CATALOGUE_OFFSET <= -0x22) {
            sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), melee_class_info[c].cost);
            set_text_pos(0x27C - text_width((unsigned char *)buf), base - cursor_h + 0x22);
            draw_text((unsigned char *)buf);
        }
        CATALOGUE_OFFSET %= 0x23;
        if (CATALOGUE_OFFSET != old) {
            do
                c = (short)(CATALOGUE_TOP[melee_edit_side] =
                                (unsigned short)((CATALOGUE_TOP[melee_edit_side] + 26) % 25));
            while (!melee_class_info[c].available);
            base += 0x23;
            set_draw_origin((int)x1, base - 1);
            draw_sprite(get_cached_picture(0x31, 1));
            set_draw_origin(x1 + 1, base);
            draw_sprite(get_cached_picture(melee_class_info[c].icon, 1));
            if (CATALOGUE_OFFSET <= -0x22) {
                sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), melee_class_info[c].cost);
                set_text_pos(0x27C - text_width((unsigned char *)buf), base - cursor_h + 0x22);
                draw_text((unsigned char *)buf);
            }
        }
    }
    reset_clip_rect();
    set_draw_origin(0, 0);
}

/* --- wip/mfltwip.c: the rows' tooltips ----------------------------------- */
void fleet_catalogue_update_row_labels(void)
{
    unsigned short top, i, c;

    top = CATALOGUE_TOP[melee_edit_side];
    for (i = 0; i < 7; i++)
        if (i < CLASS_COUNT) {
            while (melee_class_info[c = (top + i) % 25].available == 0)
                top++;
            ui_button_bar[(unsigned short)(ui_button_count - CATALOGUE_BUTTONS - 6) + i].tooltip =
                melee_ship_defs[c]->tooltip;
        }
}

/* --- wip/mfnavwip.c: the catalogue scrolling while an arrow is held ------
 * (0x39A50; `dat_0e5fe4` is the step, `dat_0e5fe6` the highlighted button and
 * `dat_0c18f6` the braking distance of a step / 4.) */
unsigned melee_fleet_list_navigate(unsigned short dir)
{
    unsigned short i;
    int t;
    unsigned short mx;
    short stop;
    unsigned short my;
    short rest;
    struct ui_event ev;
    unsigned short d;

    memset(&ev, 0, sizeof(ev));
    CATALOGUE_STEP = 2;
    CATALOGUE_OFFSET = 0;
    draw_begin();
    if (dir == 1)
        draw_picture_id(9);
    else
        draw_picture_id(10);
    draw_end();
    play_sfx(0xF1D, 0, NULL);
    stop = 0;
    do {
        t = get_ticks() + 0x50;
        draw_begin();
        ui_get_event(3, &ev);
        switch (ev.type) {
        case 1:
            switch (ev.key) {
            case 0x1B:
                goto done;
            case 0xD:
                if (*melee_catalogue_hilite_ptr() >= ui_button_count - CATALOGUE_BUTTONS + 5)
                    goto done;
            case 0x147:
            case 0x148:
            case 0x149:
            case 0x14B:
            case 0x14D:
            case 0x14F:
            case 0x150:
            case 0x151:
                stop = 1;
            }
            break;
        case 2:
            stop = 1;
            mx = (unsigned short)ev.pos.x;
            my = (unsigned short)ev.pos.y;
            for (i = (unsigned short)(ui_button_count - CATALOGUE_BUTTONS + 1);
                 i <= (unsigned short)(ui_button_count - CATALOGUE_BUTTONS + 2); i++)
                if (mx >= ui_button_bar[i].x && mx <= ui_button_bar[i].x + ui_button_bar[i].w &&
                    my >= ui_button_bar[i].y && my <= ui_button_bar[i].y + ui_button_bar[i].h) {
                    if (i == dir + (ui_button_count - CATALOGUE_BUTTONS))
                        stop = 0;
                    break;
                }
            break;
        }
        fleet_catalogue_scroll(dir == 1 ? CATALOGUE_STEP : (short)-CATALOGUE_STEP,
                               0x259, 0x15, 0x27C, 0x109);
        while (get_ticks() < t && !stop) {
            draw_end();
            draw_begin();
            ui_get_event(3, &ev);
            switch (ev.type) {
            case 1:
                switch (ev.key) {
                case 0x1B:
                    goto done;
                case 0xD:
                    if (*melee_catalogue_hilite_ptr() >= ui_button_count - CATALOGUE_BUTTONS + 5)
                        goto done;
                case 0x147:
                case 0x148:
                case 0x149:
                case 0x14B:
                case 0x14D:
                case 0x14F:
                case 0x150:
                case 0x151:
                    stop = 1;
                }
                break;
            case 2:
                stop = 1;
                mx = (unsigned short)ev.pos.x;
                my = (unsigned short)ev.pos.y;
                for (i = (unsigned short)(ui_button_count - CATALOGUE_BUTTONS - 6);
                     i <= (unsigned short)(ui_button_count - CATALOGUE_BUTTONS + 2); i++)
                    if (mx >= ui_button_bar[i].x && mx <= ui_button_bar[i].x + ui_button_bar[i].w &&
                        my >= ui_button_bar[i].y && my <= ui_button_bar[i].y + ui_button_bar[i].h) {
                        if (i == dir + (ui_button_count - CATALOGUE_BUTTONS))
                            stop = 0;
                        break;
                    }
                break;
            }
        }
        CATALOGUE_STEP = (short)(CATALOGUE_STEP + 2 < 0xC ? CATALOGUE_STEP + 2 : 0xC);
        draw_end();
    } while (!stop);
    draw_begin();
    if (dir == 1)
        draw_picture_id(7);
    else
        draw_picture_id(8);
    ui_widget_draw_label((short)(ui_button_count - CATALOGUE_BUTTONS + dir), 0x1E);
    draw_end();
    CATALOGUE_STEP = (short)((CATALOGUE_STEP / 2 + 1) / 2 * 4);
    d = melee_catalogue_brake_dist_ptr()[CATALOGUE_STEP / 4];
    rest = (short)((d - (dir == 1 ? 0x23 - CATALOGUE_OFFSET : CATALOGUE_OFFSET + 0x23) % 0x23 + 0x23) % 0x23);
    rest = (short)((0x23 - rest) % 0x23);
    draw_begin();
    while (CATALOGUE_STEP) {
        t = get_ticks() + 0x1E;
        fleet_catalogue_scroll(dir == 1 ? CATALOGUE_STEP : (short)-CATALOGUE_STEP,
                               0x259, 0x15, 0x27C, 0x109);
        while (get_ticks() < t) {
            draw_end();
            draw_begin();
        }
        if (rest >= CATALOGUE_STEP)
            rest = (short)(rest - CATALOGUE_STEP);
        else if (rest == CATALOGUE_STEP)
            rest ^= CATALOGUE_STEP;
        else {
            CATALOGUE_STEP = (short)(CATALOGUE_STEP - 4 > 0 ? CATALOGUE_STEP - 4 : 0);
            if (rest < 4 && CATALOGUE_STEP == 0) {
                CATALOGUE_STEP = rest;
                rest = 0;
            }
        }
        draw_end();
        draw_begin();
    }
    fleet_catalogue_draw_rows(CATALOGUE_TOP[melee_edit_side]);
    draw_end();
    sfx_stop(0xF1D);
    fleet_catalogue_update_row_labels();
    if (ev.type == 1 && (ev.key == 0x148 || ev.key == 0x150 || ev.key == 0xD || ev.key == 0x14B ||
        ev.key == 0x14D || ev.key == 0x147 || ev.key == 0x149 || ev.key == 0x151 || ev.key == 0x14F))
done:
        return (unsigned)ev.key;
    return 0;
}

/* --- ../src/mfleet3.c: a ship of a class joins the fleet (0x392F0) ------- */
void fleet_roster_add_ship(unsigned short cls)
{
    play_sfx(0xF1E, 1, NULL);
    fleet_draw_ship_slot(1, -1, cls, (unsigned short)MELEE_PLAYER[melee_edit_side][0]);
    MELEE_NAMES[melee_edit_side][MELEE_PLAYER[melee_edit_side][0]] = (short)cls;
    MELEE_PLAYER[melee_edit_side][1 + cls]++;
    MELEE_PLAYER[melee_edit_side][0]++;
    MELEE_SCORE[melee_edit_side] =
        (unsigned short)(MELEE_SCORE[melee_edit_side] + melee_class_info[cls].cost);
}

/* --- ../src/mfleet2.c: the two score bars (0x38Dxx) ---------------------- */
void fleet_draw_scores(void)
{
    char buf[20];

    load_font(2);
    set_text_outline_color(-1);
    set_text_colors(0xC, melee_edit_side != 0 ? 0 : 0x24);
    sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), MELEE_SCORE[0]);
    set_text_pos(0x27C - text_width((unsigned char *)buf), 0x11E);
    set_color((short)(melee_edit_side != 0 ? 0 : 0x24));
    fill_rect(2, 0x25A, 0x11D, 0x27B, 0x123);
    draw_text((unsigned char *)buf);
    set_text_colors(10, melee_edit_side != 0 ? 0x24 : 0);
    sprintf(buf, fleet_str(SC3_FLEET_STR_SCORE), MELEE_SCORE[1]);
    set_text_pos(0x27C - text_width((unsigned char *)buf), 0x12E);
    set_color((short)(melee_edit_side != 0 ? 0x24 : 0));
    fill_rect(2, 0x25A, 0x12D, 0x27B, 0x133);
    draw_text((unsigned char *)buf);
}

/* --- ../src/mfleet4.c: the whole fleet screen (0x3A180) ------------------ */
void melee_fleet_screen_redraw(void)
{
    int i;

    draw_begin();
    clear_screen(0);
    game_melee_draw_starfield(0x19);
    draw_picture_id(4);
    if (CLASS_COUNT > 7) {
        draw_picture_id(7);
        draw_picture_id(8);
    }
    for (i = ui_button_count - CATALOGUE_BUTTONS + 1; i <= ui_button_count; i++)
        ui_widget_draw((short)i, (short)(i == ui_button_count ? 0xC : 0x1E));
    if (!ui_button_bar[ui_button_count - 2].enabled) {
        push_draw_origin(ui_button_bar[ui_button_count - 2].x + 1,
                         ui_button_bar[ui_button_count - 2].y + 1);
        draw_picture_id(0x2C);
        pop_draw_origin();
    }
    fleet_slots_redraw_all();
    fleet_catalogue_draw_rows(CATALOGUE_TOP[melee_edit_side]);
    fleet_draw_scores();
    draw_end();
}

/* --- ../src/mfltio.c: a fleet file (0x387E0) ----------------------------- */
void fleet_load_file(int side, char *name)
{
    int fh;
    int sum;
    unsigned i, c;
    int n;

    fh = game_files_open_path(name, fleet_str(0x000A9080u));   /* "r+b"      */
    sum = 0;
    if (fh != 0) {
        load_chunk_fleet_name(fh);
        MELEE_SCORE[side] = 0;
        for (i = 0; i < 27; i++) {
            read_handle(fh, &MELEE_PLAYER[side][1 + i], 2);
            sum += MELEE_PLAYER[side][i + 1];
        }
        MELEE_PLAYER[side][0] = (short)sum;
        for (i = 0; i < 25; i++)
            MELEE_NAMES[side][i] = -1;
        /* The original writes `MELEE_NAMES[side][n++]` with no bound: a file whose
         * counts add up to more than the 25 roster slots runs past the array (and
         * a *save* read as a fleet - a 22 470-byte file with arbitrary shorts at
         * +0x20 - does exactly that).  The port stops at the roster's size, the
         * same "bounds check where the original reads out of bounds" the porting
         * tax allows (`fleet_get`, `fleet_tally_ships`). */
        for (c = 0, n = 0; c < 27; c++) {
            for (i = 0; i < (unsigned)MELEE_PLAYER[side][c + 1] && n < 25; i++) {
                MELEE_NAMES[side][n] = (short)c;
                n++;
                MELEE_SCORE[side] = (unsigned short)(MELEE_SCORE[side] + melee_class_info[c].cost);
            }
        }
        if (MELEE_SCORE[side] != 0)
            SIDE((unsigned short)side) = (unsigned short)1;
        close_handle(fh);
    }
}

void fleet_save_file(int side, char *name)
{
    int fh;
    int i;

    fh = game_files_open_path(name, fleet_str(0x000A9084u));   /* "w+b"      */
    if (fh != 0) {
        save_chunk_fleet_name(fh);
        for (i = 0; i < 27; i++)
            write_handle(fh, &MELEE_PLAYER[side][1 + i], 2);
        close_handle(fh);
    }
}

/* --- ../src/mfltdlg.c: the fleet name chunk, the two fleets, the dialogs -
 * (0x3CE70-0x3D131) */
void load_chunk_fleet_name(int fh)
{
    char buf[0x20];

    memset(buf, 0, 0x20);
    read_handle(fh, buf, 0x20);
    if (fleet_name != NULL)
        memcpy(fleet_name, buf, 0x20);
}

void save_chunk_fleet_name(int fh)
{
    if (fleet_name != NULL)
        write_handle(fh, fleet_name, 0x20);
}

void melee_fleets_load_both(void)
{
    set_save_dir(fleet_dir_name_str());
    fleet_load_file(0, save_file_name(0));
    fleet_load_file(1, save_file_name(1));
}

char fleet_dir_has_files(void)
{
    sc3_find f;
    int ok;

    set_save_dir(fleet_dir_name_str());
    ok = sc3_path_find_first(fleet_game_dir(), "FLEET*.SAV", &f) == 0;
    sc3_path_find_close(&f);
    return (char)ok;
}

void save_fleet_dialog(void)
{
    struct save_entry *list;
    int sel;

    draw_begin();
    ui_draw_titled_dialog((unsigned char *)fleet_str(SC3_FLEET_STR_SAVE_DLG));
    draw_end();
    set_save_dir(fleet_dir_name_str());
    list = enum_save_files(1, 0x20);
    sel = ui_select_from_list(list);
    if (sel >= 0) {
        fleet_name = (char *)malloc(0x20);
        memset(fleet_name, 0, 0x20);
        if (sel > 0)
            strcpy(fleet_name, list[sel].name);
        if (ui_input_name_dialog(fleet_name, 0x20))
            fleet_save_file(fleet_get_current_side(), save_file_name(list[sel].n));
        free(fleet_name);
        fleet_name = NULL;
    }
    free_save_file_list(list);
    ui_erase_titled_dialog();
}

char load_fleet_dialog(void)
{
    struct save_entry *list;
    int sel;

    draw_begin();
    ui_draw_titled_dialog((unsigned char *)fleet_str(SC3_FLEET_STR_LOAD_DLG));
    draw_end();
    set_save_dir(fleet_dir_name_str());
    list = enum_save_files(0, 0x20);
    sel = ui_select_from_list(list);
    if (sel >= 0) {
        fleet_name = (char *)malloc(0x20);
        memset(fleet_name, 0, 0x20);
        strcpy(fleet_name, list[sel].name);
        fleet_load_file(fleet_get_current_side(), save_file_name(list[sel].n));
        free(fleet_name);
        fleet_name = NULL;
    }
    free_save_file_list(list);
    ui_erase_titled_dialog();
    return (char)(sel >= 0);
}

/* --- wip/mfsetwip.c: the fleet screen (0x3A280) -------------------------- */
void melee_fleet_setup_screen(unsigned short side)
{
    struct ui_event ev;
    short c, i, sel, old, prev, hover, cur, on_slots, flash;
    short mx = 0, my = 0, cx = 0, cy = 0;
    unsigned short sum, k, cls = 0;
    int n;
    int t_arrow, t_hover, t_flash;

    memset(&ev, 0, sizeof(ev));
    t_arrow = -1;
    t_flash = -1;
    *melee_flash_timer_ptr() = 10000;
    on_slots = 0;
    cur = -1;
    game_melee_starfield_init();
    CATALOGUE_BUTTONS = 6;
    melee_edit_side = side;
    for (i = 0; i < 7; i++) {
        ui_button_bar[N + i].x = 0x259;
        ui_button_bar[N + i].label = fleet_str(SC3_FLEET_STR_EMPTY);
        ui_button_bar[N + i].tooltip = fleet_str(SC3_FLEET_STR_EMPTY);
        ui_button_bar[N + i].y = i * 0x23 + 0x15;
        ui_button_bar[N + i].h = 0x23;
        ui_button_bar[N + i].w = 0x24;
        ui_button_bar[N + i].enabled = 1;
    }
    for (i = 0; i < CATALOGUE_BUTTONS; i++) {
        ui_button_bar[i + N + 7].x = 0x259;
        ui_button_bar[i + N + 7].w = 0x24;
        ui_button_bar[i + N + 7].h = 0x24;
        ui_button_bar[i + N + 7].label = fleet_str(SC3_FLEET_STR_EMPTY);
        ui_button_bar[i + N + 7].tooltip = fleet_str(SC3_FLEET_STR_EMPTY);
        ui_button_bar[i + N + 7].color = 7;
        ui_button_bar[i + N + 7].hi = 0xF;
        ui_button_bar[i + N + 7].lo = 0x4D;
        ui_button_bar[i + N + 7].enabled = 1;
    }
    ui_button_bar[N + 7].y = 3;
    ui_button_bar[N + 8].y = 0x109;
    ui_button_bar[N + 9].y = 0x147;
    ui_button_bar[N + 10].y = 0x16D;
    ui_button_bar[N + 8].h = 0x12;
    ui_button_bar[N + 7].h = 0x12;
    ui_button_bar[N + 10].enabled = fleet_dir_has_files();
    ui_button_count += CATALOGUE_BUTTONS + 6;
    ui_button_bar[N - 1].y = 0x193;
    ui_button_bar[N].y = 0x1B9;
    for (i = (short)(N + 1); i <= (short)(N + 2); i++) {
        ui_button_bar[i].x = 0x259;
        ui_button_bar[i].w = 0x24;
        ui_button_bar[i].h = 7;
    }
    ui_button_bar[N + 1].y = 0x11D;
    ui_button_bar[N + 2].y = 0x12D;
    ui_button_bar[N].label = fleet_str(SC3_FLEET_STR_EMPTY);
    ui_button_bar[N - 1].label = fleet_str(SC3_FLEET_STR_EMPTY);
    ui_button_bar[N].tooltip = fleet_str(SC3_FLEET_STR_DONE);
    ui_button_bar[N - 1].tooltip = fleet_str(SC3_FLEET_STR_RESET);
    ui_button_bar[N - 2].tooltip = fleet_str(SC3_FLEET_STR_LOAD);
    ui_button_bar[N - 3].tooltip = fleet_str(SC3_FLEET_STR_SAVE);
    ui_button_bar[N + 1].tooltip = fleet_str(melee_edit_side ? SC3_FLEET_STR_OPP_SCORE : SC3_FLEET_STR_YOUR_SCORE);
    ui_button_bar[N + 2].tooltip = fleet_str(melee_edit_side ? SC3_FLEET_STR_YOUR_SCORE : SC3_FLEET_STR_OPP_SCORE);
    fleet_catalogue_update_row_labels();
    for (i = 0; i < 27; i++)
        get_cached_picture(melee_class_info[i].icon, 1);
    for (mx = 0; mx < 2; mx++) {
        sum = 0;
        for (c = 0; c < 27; c++)
            sum = (unsigned short)(sum + MELEE_PLAYER[mx][1 + c]);
        if ((player_input[mx].kind == 1 || player_input[mx].kind == 2 || player_input[mx].kind == 3)
            && MELEE_PLAYER[mx][0] != sum) {
            for (i = 0; i < 25; i++)
                MELEE_NAMES[mx][i] = -1;
            k = 0;
            for (c = 0; c < 27; c++)
                for (my = 0; my < MELEE_PLAYER[mx][1 + c]; my++) {
                    MELEE_NAMES[mx][k] = (short)k;
                    k++;
                }
        }
    }
    *melee_catalogue_hilite_ptr() = (short)N;
    prev = (short)N;
    t_hover = get_ticks();
    hover = -1;
    flash = 0;
    ui_tooltip_reset();
    melee_fleet_screen_redraw();
    do {
        ui_get_event(0x7FFF, &ev);
        sel = -1;
        switch (ev.type) {
        case 1:
            switch (ev.key) {
            case 0x1FF:
                save_screenshot_pcx();
                break;
            case 'L':
            case 'l':
                sel = (short)(N - 3);
                hover = -1;
                break;
            case 'S':
            case 's':
                sel = (short)(N - 2);
                hover = -1;
                break;
            case 'R':
            case 'r':
                sel = (short)(N - 1);
                hover = -1;
                break;
            case 0x1B:
            case 'D':
            case 'd':
                sel = (short)N;
                hover = -1;
                break;
            case 0xD:
                if (on_slots) {
                    mx = melee_slot_pos[cur].x;
                    my = melee_slot_pos[cur].y;
                    sel = (short)(N + 1);
                } else
                    sel = *melee_catalogue_hilite_ptr();
                break;
            case 0x148:
            case 0x150:
                if (on_slots) {
                    old = cur;
                    cur = fleet_slot_find_nearest(old, cx,
                                                  (short)((ev.key == 0x148 ? -0x28 : 0x28)
                                                          + melee_slot_pos[old].y),
                                                  0, (short)(ev.key == 0x148 ? -1 : 1));
                    if (cur < 0) {
                        cur = fleet_slot_find_nearest(old, melee_slot_pos[old].x,
                                                      (short)(ev.key == 0x148 ? 0x1DF : 0), 0,
                                                      (short)(ev.key == 0x148 ? -1 : 1));
                        if (cur < 0)
                            cur = old;
                    }
                    cx = (short)((melee_slot_pos[old].x + melee_slot_pos[cur].x) / 2);
                    cy = (short)((melee_slot_pos[cur].y + melee_slot_pos[old].y) / 2);
                    if (flash) {
                        flash = 0;
                        fleet_draw_ship_slot(1, -1, (unsigned short)MELEE_NAMES[melee_edit_side][old],
                                             (unsigned short)old);
                    }
                } else if (ev.key == 0x148) {
                    if (--*melee_catalogue_hilite_ptr() == M + 1)
                        *melee_catalogue_hilite_ptr() = (short)M;
                    else if (*melee_catalogue_hilite_ptr() == M - 7)
                        *melee_catalogue_hilite_ptr() = (short)(M + 1);
                    else if (*melee_catalogue_hilite_ptr() == M)
                        *melee_catalogue_hilite_ptr() = (short)N;
                } else if (ev.key == 0x150) {
                    if (++*melee_catalogue_hilite_ptr() > N)
                        *melee_catalogue_hilite_ptr() = (short)(M + 1);
                    else if (*melee_catalogue_hilite_ptr() == M + 2)
                        *melee_catalogue_hilite_ptr() = (short)(M - 6);
                    else if (*melee_catalogue_hilite_ptr() == M + 1)
                        *melee_catalogue_hilite_ptr() = (short)(M + 2);
                }
                break;
            case 0x14B:
            case 0x14D:
                if (!on_slots) {
                    cur = fleet_slot_find_nearest(
                        -1, (short)(ev.key == 0x14D ? 0 : ui_button_bar[*melee_catalogue_hilite_ptr()].x),
                        (short)(ui_button_bar[*melee_catalogue_hilite_ptr()].h / 2
                                + ui_button_bar[*melee_catalogue_hilite_ptr()].y),
                        0, 0);
                    if (cur >= 0) {
                        cx = melee_slot_pos[cur].x;
                        cy = melee_slot_pos[cur].y;
                        on_slots = 1;
                        draw_begin();
                        ui_tooltip_erase();
                        flash = 0;
                        t_flash = -1;
                        if (*melee_catalogue_hilite_ptr() < M + 1)
                            fleet_catalogue_draw_hover_row(*melee_catalogue_hilite_ptr());
                        else if (*melee_catalogue_hilite_ptr() > M + 2)
                            ui_widget_draw_label(*melee_catalogue_hilite_ptr(), 0x1E);
                        draw_end();
                    }
                } else {
                    old = cur;
                    cur = fleet_slot_find_nearest(old, melee_slot_pos[old].x, cy,
                                                  (short)(ev.key == 0x14D ? 1 : -1), 0);
                    if (cur < 0) {
                        if (flash)
                            fleet_draw_ship_slot(1, -1,
                                                 (unsigned short)MELEE_NAMES[melee_edit_side][old],
                                                 (unsigned short)old);
                        on_slots = 0;
                        cur = -1;
                        flash = 0;
                        draw_begin();
                        ui_tooltip_erase();
                        if (*melee_catalogue_hilite_ptr() < M + 1)
                            replace_color_rect(ui_button_bar[*melee_catalogue_hilite_ptr()].x,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].y,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].w,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].h, 0, 0xC);
                        else if (*melee_catalogue_hilite_ptr() > M + 2)
                            ui_widget_draw_label(*melee_catalogue_hilite_ptr(), 0xC);
                        ui_tooltip_set_hover();
                        draw_end();
                    } else {
                        cx = (short)((melee_slot_pos[cur].x + melee_slot_pos[old].x) / 2);
                        cy = (short)((melee_slot_pos[old].y + melee_slot_pos[cur].y) / 2);
                        if (flash) {
                            flash = 0;
                            fleet_draw_ship_slot(1, -1,
                                                 (unsigned short)MELEE_NAMES[melee_edit_side][old],
                                                 (unsigned short)old);
                        }
                    }
                }
                break;
            case 0x147:
            case 0x149:
            case 0x14F:
            case 0x151:
                if (!on_slots) {
                    cur = fleet_slot_find_nearest(
                        -1,
                        (short)(ev.key == 0x149 || ev.key == 0x151
                                    ? 0
                                    : ui_button_bar[*melee_catalogue_hilite_ptr()].x),
                        (short)((ev.key == 0x147 || ev.key == 0x149
                                     ? -ui_button_bar[*melee_catalogue_hilite_ptr()].h
                                     : ui_button_bar[*melee_catalogue_hilite_ptr()].h * 3)
                                / 2 + ui_button_bar[*melee_catalogue_hilite_ptr()].y),
                        0, 0);
                    if (cur >= 0) {
                        cx = melee_slot_pos[cur].x;
                        cy = melee_slot_pos[cur].y;
                        draw_begin();
                        on_slots = 1;
                        ui_tooltip_erase();
                        t_flash = -1;
                        flash = 0;
                        if (*melee_catalogue_hilite_ptr() < M + 1)
                            fleet_catalogue_draw_hover_row(*melee_catalogue_hilite_ptr());
                        else if (*melee_catalogue_hilite_ptr() > M + 2)
                            ui_widget_draw_label(*melee_catalogue_hilite_ptr(), 0x1E);
                        ui_tooltip_set_hover();
                        draw_end();
                    }
                } else {
                    old = cur;
                    cur = fleet_slot_find_nearest(old, melee_slot_pos[old].x, melee_slot_pos[old].y,
                                                  (short)(ev.key == 0x149 || ev.key == 0x151 ? 1 : -1),
                                                  (short)(ev.key == 0x14F || ev.key == 0x151 ? 1 : -1));
                    if (cur < 0) {
                        cur = fleet_slot_find_nearest(
                            old,
                            (short)(ev.key == 0x14F || ev.key == 0x147
                                        ? melee_slot_pos[old].x + 0x90
                                        : melee_slot_pos[old].x - 0x90),
                            (short)(ev.key == 0x14F || ev.key == 0x151
                                        ? melee_slot_pos[old].y - 400
                                        : melee_slot_pos[old].y + 400),
                            (short)(ev.key == 0x149 || ev.key == 0x151 ? 1 : -1),
                            (short)(ev.key == 0x14F || ev.key == 0x151 ? 1 : -1));
                        if (cur < 0)
                            cur = old;
                    }
                    if (cur == old) {
                        if (flash)
                            fleet_draw_ship_slot(1, -1,
                                                 (unsigned short)MELEE_NAMES[melee_edit_side][old],
                                                 (unsigned short)old);
                        draw_begin();
                        ui_tooltip_erase();
                        on_slots = 0;
                        flash = 0;
                        cur = -1;
                        if (*melee_catalogue_hilite_ptr() < M + 1)
                            replace_color_rect(ui_button_bar[*melee_catalogue_hilite_ptr()].x,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].y,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].w,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].h, 0, 0xC);
                        else if (*melee_catalogue_hilite_ptr() > M + 2)
                            ui_widget_draw_label(*melee_catalogue_hilite_ptr(), 0xC);
                        ui_tooltip_set_hover();
                        draw_end();
                    } else {
                        cx = (short)((melee_slot_pos[old].x + melee_slot_pos[cur].x) / 2);
                        cy = (short)((melee_slot_pos[old].y + melee_slot_pos[cur].y) / 2);
                        if (flash) {
                            flash = 0;
                            fleet_draw_ship_slot(1, -1,
                                                 (unsigned short)MELEE_NAMES[melee_edit_side][old],
                                                 (unsigned short)old);
                        }
                    }
                }
                break;
            }
            break;
        case 2:
            mx = ev.pos.x;
            my = ev.pos.y;
            tooltip_hover = sel;
            for (i = (short)(M - 6); i <= (short)(M + 2); i++)
                if (HIT(i, mx, my)) {
                    sel = i;
                    break;
                }
            for (i = (short)(M - 6); i <= (short)(N + 2); i++)
                if (HIT(i, mx, my)) {
                    tooltip_hover = i;
                    break;
                }
            if (hover >= 0 && sel != hover)
                fleet_catalogue_draw_hover_row(hover);
            if (sel == M + 1 || sel == M + 2) {
                t_arrow = get_ticks();
                if (get_ticks() >= t_hover + 0x96) {
                    t_hover = get_ticks();
                    if (CLASS_COUNT > 7) {
                        sel = (short)(sel - (N - CATALOGUE_BUTTONS));
                        ev.key = (int)melee_fleet_list_navigate((unsigned short)sel);
                        if (ev.key) {
                            sel = -1;
                            if (ev.key) {
                                ui_post_event(1, ev.key);
                                break;
                            }
                        }
                    }
                    sel = -1;
                }
            } else if (sel >= 0) {
                draw_begin();
                ui_tooltip_erase();
                if (sel != hover)
                    replace_color_rect(ui_button_bar[sel].x, ui_button_bar[sel].y,
                                       ui_button_bar[sel].w, ui_button_bar[sel].h, 0, 0xC);
                if (*melee_catalogue_hilite_ptr() > M + 2)
                    ui_widget_draw_label(*melee_catalogue_hilite_ptr(), 0x1E);
                ui_tooltip_set_hover();
                draw_end();
                hover = *melee_catalogue_hilite_ptr() = prev = sel;
                sel = -1;
                t_hover = get_ticks();
                ui_tooltip_set_hover();
                break;
            }
            hover = -1;
            t_hover = get_ticks();
            ui_tooltip_set_hover();
            break;
        case 4:
            mx = ev.pos.x;
            my = ev.pos.y;
            for (i = (short)(M - 6); i <= (short)N; i++)
                if (HIT(i, mx, my)) {
                    sel = i;
                    break;
                }
            if (mx < 0x256)
                sel = (short)(N + 1);
            break;
        }
        ui_tooltip_draw();
        if (sel >= 0) {
            if (sel >= M + 1)
                ui_tooltip_erase();
            if (flash && cur >= 0) {
                flash = 0;
                fleet_draw_ship_slot(1, -1, (unsigned short)MELEE_NAMES[melee_edit_side][cur],
                                     (unsigned short)cur);
            }
            if (sel < M + 1 && MELEE_PLAYER[melee_edit_side][0] < 25) {
                sum = (unsigned short)(sel - (M - 6));
                n = 0;
                if ((short)sum < CLASS_COUNT)
                    for (k = 0; k <= sum; k++) {
                        while (!melee_class_info[cls = (unsigned short)((n + CATALOGUE_TOP[melee_edit_side]) % 25)].available)
                            n++;
                        n++;
                    }
                if (prev > M + 2)
                    ui_widget_draw_label(prev, 0x1E);
                if ((short)sum < CLASS_COUNT) {
                    if (melee_class_info[cls].cost + MELEE_SCORE[melee_edit_side]
                        <= SCORE_LIMIT[melee_edit_side])
                        fleet_roster_add_ship(cls);
                    fleet_draw_scores();
                    t_arrow = -1;
                    continue;
                }
            } else if (sel > N && MELEE_PLAYER[melee_edit_side][0]) {
                fleet_ship_slot_grab(mx, my, -1, 1, 1);
                fleet_draw_scores();
                if (ev.type == 1) {
                    cur = fleet_slot_find_nearest(-1, cx, cy, 0, 0);
                    if (cur < 0) {
                        draw_begin();
                        ui_tooltip_erase();
                        on_slots = 0;
                        if (*melee_catalogue_hilite_ptr() < M + 1)
                            replace_color_rect(ui_button_bar[*melee_catalogue_hilite_ptr()].x,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].y,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].w,
                                               ui_button_bar[*melee_catalogue_hilite_ptr()].h, 0, 0xC);
                        else if (*melee_catalogue_hilite_ptr() > M + 2)
                            ui_widget_draw_label(*melee_catalogue_hilite_ptr(), 0xC);
                        ui_tooltip_set_hover();
                        draw_end();
                        cur = -1;
                        flash = 0;
                        t_arrow = -1;
                        continue;
                    }
                }
            } else if (ui_button_bar[sel].enabled) {
                if (sel >= N - 3) {
                    if (M + 3 <= prev) {
                        if (prev == M + 4 && !ui_button_bar[M + 4].enabled)
                            goto act;
                        ui_widget_highlight(sel, prev);
                        *melee_catalogue_hilite_ptr() = prev = sel;
                        if (!ui_widget_run_button(sel, NULL, (char)(ev.type == 4)))
                            sel = -1;
                    } else {
                        draw_begin();
                        ui_widget_draw_label(sel, 0xC);
                        draw_end();
                        *melee_catalogue_hilite_ptr() = prev = sel;
                        if (!ui_widget_run_button(sel, NULL, (char)(ev.type == 4)))
                            sel = -1;
                    }
                }
            act:
                if (sel == N - 1) {
                    for (i = 0; i < 25; i++)
                        MELEE_NAMES[melee_edit_side][i] = -1;
                    for (i = 0; i < 27; i++)
                        MELEE_PLAYER[melee_edit_side][1 + i] = 0;
                    MELEE_SCORE[melee_edit_side] = 0;
                    MELEE_PLAYER[melee_edit_side][0] = 0;
                    melee_fleet_screen_redraw();
                } else if (sel == N - 2) {
                    load_fleet_dialog();
                    melee_fleet_screen_redraw();
                } else if (sel == N - 3) {
                    save_fleet_dialog();
                    if (ui_button_bar[N - 2].enabled == fleet_dir_has_files()) {
                        ui_button_bar[N - 2].enabled = fleet_dir_has_files();
                        melee_fleet_screen_redraw();
                    }
                }
                tooltip_hover = -1;
            }
            t_arrow = -1;
        } else if (prev != *melee_catalogue_hilite_ptr()) {
            ui_tooltip_erase();
            if (*melee_catalogue_hilite_ptr() >= M + 3) {
                if (hover >= 0 && *melee_catalogue_hilite_ptr() >= 0 && hover != *melee_catalogue_hilite_ptr()) {
                    fleet_catalogue_draw_hover_row(hover);
                    hover = -1;
                    t_hover = get_ticks();
                }
                if (prev < M + 3) {
                    if (prev >= M + 6) {
                        draw_begin();
                        ui_widget_draw_label(prev, 0x1E);
                        draw_end();
                    }
                    prev = -1;
                }
                if (M + 4 == *melee_catalogue_hilite_ptr() && !ui_button_bar[M + 4].enabled)
                    ui_post_event(1, ev.key);
                else {
                    ui_widget_highlight(*melee_catalogue_hilite_ptr(), prev);
                    prev = *melee_catalogue_hilite_ptr();
                }
                t_arrow = -1;
            } else {
                if (prev >= M + 3)
                    ui_widget_draw_label(prev, 0x1E);
                if (hover >= 0 && *melee_catalogue_hilite_ptr() >= 0
                    && hover != *melee_catalogue_hilite_ptr() && prev < M + 1)
                    fleet_catalogue_draw_hover_row(hover);
                if (*melee_catalogue_hilite_ptr() >= M + 1 && *melee_catalogue_hilite_ptr() <= M + 2) {
                    if (t_arrow >= 0) {
                        if (get_ticks() >= t_arrow + 0xE1) {
                            if (hover >= 0 && *melee_catalogue_hilite_ptr() >= 0
                                && hover != *melee_catalogue_hilite_ptr())
                                fleet_catalogue_draw_hover_row(hover);
                            if (CLASS_COUNT > 7) {
                                ev.key = (int)melee_fleet_list_navigate(
                                    (unsigned short)(*melee_catalogue_hilite_ptr() - N + CATALOGUE_BUTTONS));
                                if (ev.key)
                                    switch (ev.key) {
                                    case 0xD:
                                    case 0x1B:
                                    case 0x147:
                                    case 0x148:
                                    case 0x149:
                                    case 0x14B:
                                    case 0x14D:
                                    case 0x14F:
                                    case 0x150:
                                    case 0x151:
                                        ui_post_event(1, ev.key);
                                    }
                            }
                            t_arrow = -1;
                            prev = *melee_catalogue_hilite_ptr();
                            hover = -1;
                            t_hover = get_ticks();
                            continue;
                        }
                    } else
                        t_arrow = get_ticks();
                    hover = -1;
                    t_hover = get_ticks();
                } else if (M + 1 > *melee_catalogue_hilite_ptr()) {
                    draw_begin();
                    ui_tooltip_erase();
                    replace_color_rect(ui_button_bar[*melee_catalogue_hilite_ptr()].x,
                                       ui_button_bar[*melee_catalogue_hilite_ptr()].y,
                                       ui_button_bar[*melee_catalogue_hilite_ptr()].w,
                                       ui_button_bar[*melee_catalogue_hilite_ptr()].h, 0, 0xC);
                    ui_tooltip_set_hover();
                    draw_end();
                    hover = prev = sel = *melee_catalogue_hilite_ptr();
                    t_arrow = -1;
                }
            }
        } else if (on_slots) {
            if (get_ticks() >= t_flash + (flash ? 0x19 : 100)) {
                fleet_draw_ship_slot(1, (short)(flash ? -1 : 0x12),
                                     (unsigned short)MELEE_NAMES[melee_edit_side][cur],
                                     (unsigned short)cur);
                flash = (short)!flash;
                t_flash = get_ticks();
            }
        } else {
            mouse_get_state(&mx, &my);
            sel = -1;
            for (i = (short)(M + 1); i <= (short)(M + 2); i++)
                if (HIT(i, mx, my)) {
                    sel = i;
                    break;
                }
            if (sel >= 0 && t_arrow >= 0 && CLASS_COUNT > 7) {
                if (hover >= 0 && sel >= 0 && sel != hover)
                    fleet_catalogue_draw_hover_row(hover);
                if (get_ticks() >= t_arrow + 0x96) {
                    if (CLASS_COUNT > 7) {
                        ev.key = (int)melee_fleet_list_navigate(
                            (unsigned short)(sel - N + CATALOGUE_BUTTONS));
                        if (ev.key)
                            switch (ev.key) {
                            case 0xD:
                            case 0x1B:
                            case 0x147:
                            case 0x148:
                            case 0x149:
                            case 0x14B:
                            case 0x14D:
                            case 0x14F:
                            case 0x150:
                            case 0x151:
                                ui_post_event(1, ev.key);
                            }
                    }
                    t_arrow = -1;
                }
            } else
                t_arrow = get_ticks();
        }
    } while (sel != N);
    if ((player_input[1].kind == 1 || player_input[1].kind == 2 || player_input[1].kind == 3)
        && MELEE_PLAYER[1][0])
        SIDE(1) = 1;
    if ((player_input[0].kind == 1 || player_input[0].kind == 2 || player_input[0].kind == 3)
        && MELEE_PLAYER[0][0])
        SIDE(0) = 1;
    ui_button_count -= CATALOGUE_BUTTONS - 1;
    game_melee_starfield_free();
    ui_tooltip_erase();
}
