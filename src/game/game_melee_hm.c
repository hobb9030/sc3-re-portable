/* HyperMelee's screen - see game_melee_hm.h.
 *
 * The bodies are ../src/wip/hmscrwip.c's `hyper_melee_screen` and
 * wip/mrestwip.c's `melee_restart_confirm_dialog` (both `equiv.py`-verified in
 * the draft's rewrite rounds but waiting for events, so the verifier cannot run
 * them), and ../src/radio.c's `melee_clear_screen`.  What changes is only what
 * the port calls what:
 *
 *  - the image's variables and strings are reached through MELEE_AT and the
 *    accessors of the header (the battle binds the image);
 *  - the drafts' `struct ev` is `struct ui_event` (`ev.pos.x`/`.y`);
 *  - `ini_set`/`ini_delete` are the port's stand-ins (game_hooks.c) and
 *    `melee_device_setup_dialogs` is the documented stub of the next slice;
 *  - `melee_no_button_label(p)` is the matched `melee_no_button_label()` - the
 *    original's callers pass an argument the function ignores;
 *  - the screen draws with the starfield of game_melee.h and the widgets of
 *    game_menubar.h.
 */
#include "game_melee_hm.h"
#include "game_log.h"

#include "game_audio.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_melee.h"
#include "game_melee_battle.h"
#include "game_melee_dev.h"
#include "game_melee_fleet.h"
#include "game_melee_fleetset.h"
#include "game_melee_menubar.h"
#include "game_menubar.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define M_HIDDEN  (*melee_menu_hidden_ptr())
#define M_READY   (*melee_fleet_ready_ptr())
#define M_SAVED   (*melee_ready_saved_ptr())
#define M_MPICK   (*melee_modem_pick_ptr())
#define M_MCOPY   (*melee_modem_copy_ptr())
#define M_MODEM   (*melee_modem_mode_ptr())
#define M_PORT    (*melee_serial_port_ptr())
#define M_BAUD    (*melee_serial_baud_ptr())
#define M_NUMBER  melee_modem_number_str()
#define M_SIDE(p) (*melee_side_value_ptr(p))
#define M_PLAYER  melee_player_ptr()
#define M_SCORE   melee_score_ptr()

#define HUMAN(k) ((k) == 1 || (k) == 2 || (k) == 3)
#define HIT(i, X, Y) ((X) >= ui_button_bar[i].x && (X) <= ui_button_bar[i].x + ui_button_bar[i].w && \
                      (Y) >= ui_button_bar[i].y && (Y) <= ui_button_bar[i].y + ui_button_bar[i].h)
/* the button of fleet 2 is shown (with the score of side 2) unless the other
 * player is remote */
#define FLEET2_REFRESH(txt) { \
    old = ui_button_bar[9].enabled; \
    ui_button_bar[9].enabled = (char)(player_input[1].kind == 4 ? 0 : M_READY); \
    if (old != ui_button_bar[9].enabled) { \
        push_draw_origin(ui_button_bar[9].x + 1, ui_button_bar[9].y + 1); \
        draw_picture_id((unsigned)((ui_button_bar[9].enabled == 0) + 0x28)); \
        pop_draw_origin(); \
        load_font(2); \
        set_text_outline_color(-1); \
        set_text_colors(ui_button_bar[9].enabled ? 10 : 7, (ui_button_bar[9].enabled != 0) - 1); \
        sprintf(txt, hm_str(SC3_HM_STR_SCORE), M_SCORE[1]); \
        set_text_pos(ui_button_bar[9].x + 0x22 - text_width((unsigned char *)(txt)), \
                     ui_button_bar[9].y + 0x1C); \
        if (ui_button_bar[9].enabled) { \
            set_color(0); \
            fill_rect(2, ui_button_bar[9].x + 0x10, ui_button_bar[9].y + 0x1A, \
                      ui_button_bar[9].x + 0x21, ui_button_bar[9].y + 0x21); \
        } \
        draw_text((unsigned char *)(txt)); \
    } }
/* the names of the five keys of player p, spaces as '_' */
#define KEY_NAMES(p, k) { \
    for (k = 0; k < 5; k++) { \
        switch (k) { \
        case 0: strcpy(keys[k], key_name(player_key_bindings(p)[0])); break; \
        case 1: strcpy(keys[k], key_name(player_key_bindings(p)[1])); break; \
        case 2: strcpy(keys[k], key_name(player_key_bindings(p)[2])); break; \
        case 3: strcpy(keys[k], key_name(player_key_bindings(p)[3])); break; \
        case 4: strcpy(keys[k], key_name(player_key_bindings(p)[4])); break; \
        } \
        n = (unsigned short)strlen(keys[k]); \
        for (i = 0; i < n; i++) \
            if (keys[k][i] == ' ') \
                keys[k][i] = '_'; \
    } }
#define FIGHT_PICTURE(off) { \
    if (off) { \
        if (ui_button_bar[10].enabled) { \
            push_draw_origin(ui_button_bar[10].x + 1, ui_button_bar[10].y + 1); \
            draw_picture_id(0x25); \
            pop_draw_origin(); \
            ui_button_bar[10].enabled = 0; \
        } \
    } else if (!ui_button_bar[10].enabled) { \
        push_draw_origin(ui_button_bar[10].x + 1, ui_button_bar[10].y + 1); \
        draw_picture_id(0x24); \
        pop_draw_origin(); \
        ui_button_bar[10].enabled = 1; \
    } }
#define JOY_BUTTONS(p) { \
    player_input[p].button_state = (void *)(p ? (player_category[0] == 0 \
                                   && *melee_device_choice_ptr(0) == 2 ? joy2_button_state \
                                                                       : joy1_button_state) \
                                            : joy1_button_state); \
    if (p == 0 && player_category[1] == 0 && *melee_device_choice_ptr(1) == 2) \
        player_input[1].button_state = (void *)joy2_button_state; }
#define JOY_CAL(p, j) (joy_cal_ptr(p)[j])

static char *hm_str(uint32_t va)
{
    return (char *)MELEE_AT(va);
}

unsigned char *melee_ready_saved_ptr(void)
{
    return (unsigned char *)MELEE_AT(SC3_HM_READY_SAVED_VA);
}

unsigned char *melee_modem_pick_ptr(void)
{
    return (unsigned char *)MELEE_AT(SC3_HM_MODEM_PICK_VA);
}

unsigned char *melee_modem_copy_ptr(void)
{
    return (unsigned char *)MELEE_AT(SC3_HM_MODEM_COPY_VA);
}

int *melee_modem_mode_ptr(void)
{
    return (int *)MELEE_AT(SC3_HM_MODEM_MODE_VA);
}

int *melee_serial_port_ptr(void)
{
    return (int *)MELEE_AT(SC3_HM_SERIAL_PORT_VA);
}

int *melee_serial_baud_ptr(void)
{
    return (int *)MELEE_AT(SC3_HM_SERIAL_BAUD_VA);
}

char *melee_modem_number_str(void)
{
    return (char *)MELEE_AT(SC3_HM_MODEM_NUMBER_VA);
}

/* The image's `joy_cal` (0x0C285C: short[2][4], the min/max of the two axes). */
static const short *joy_cal_ptr(int p)
{
    return (const short *)MELEE_AT(0x000C285Cu) + (p & 1) * 4;
}

/* 0x0C13EC is an array of pointers into the image: the name of a scan code. */
char *key_name(int scan)
{
    const uint32_t *cell;

    if (scan < 0 || scan > 0x58)
        return "";
    cell = (const uint32_t *)MELEE_AT(0x000C13ECu) + scan;
    if (*cell == 0)
        return "";
    return (char *)MELEE_AT(*cell);
}

/* --- ../src/radio.c: clearing the battle screen ------------------------- */
void melee_clear_screen(void)
{
    draw_begin();
    clear_screen(0);
    draw_end();
}

/* --- wip/mfsetwip.c's neighbour: the device setup ----------------------- */
/* wip/mdevswip.c's melee_device_setup_dialogs is game_melee_dev.c's now (the
 * keyboard's bindings, the joystick's calibration, the mouse's axes and the
 * link's settings); the screen calls it when the chosen item is pressed again. */

/* --- wip/mrestwip.c: "Restart Game?" (0x330B0) -------------------------- */
char melee_restart_confirm_dialog(void)
{
    char buf[60];
    unsigned short x1, y2, x2, y1;
    unsigned short x;
    short cur = 0;
    short prev = 0;
    struct ui_event ev;
    short sel;
    unsigned short i;
    unsigned short my = 0;
    unsigned short mx = 0;
    char ok;

    game_crumb("hyper_melee_screen");
    memset(&ev, 0, sizeof(ev));
    ui_tooltip_erase();
    x1 = 0xD1;
    y1 = 0xA0;
    x2 = 0x1A7;
    y2 = 0xD2;
    tooltip_hover = -1;
    tooltip_shown = -1;
    draw_begin();
    set_color(7);
    fill_rect(2, 0xD2, 0xA1, 0x1A6, 0xD1);
    move_to(0xD1, 0xD2);
    set_color(8);
    line_to(0x1A7, 0xD2);
    line_to(0x1A7, 0xA0);
    set_color(0xF);
    line_to(0xD1, 0xA0);
    line_to(0xD1, 0xD2);
    load_font(1);
    strcpy(buf, hm_str(0x000A8E1Cu));       /* "Restart Game?" */
    x = (unsigned short)((0xD6 - text_width((unsigned char *)buf)) / 2 + 0xD1);
    set_text_pos(x + 1, 0xA8);
    set_text_colors(0xD5, -1);
    draw_text((unsigned char *)buf);
    set_text_pos(x, 0xA7);
    set_text_colors(0x1E, -1);
    draw_text((unsigned char *)buf);
    ui_button_bar[ui_button_count].x = 0xD3;
    ui_button_bar[ui_button_count].y = 0xC0;
    ui_button_bar[ui_button_count].w = 0x66;
    ui_button_bar[ui_button_count].h = 0x10;
    ui_button_bar[ui_button_count].label = hm_str(0x000A8E2Cu);   /* "Cancel" */
    ui_button_bar[ui_button_count].color = 7;
    ui_button_bar[ui_button_count].hi = 0xF;
    ui_button_bar[ui_button_count].lo = 8;
    ui_button_bar[ui_button_count].enabled = 1;
    ui_widget_draw((short)ui_button_count++, 0x1E);
    ui_button_bar[ui_button_count].x = 0x13E;
    ui_button_bar[ui_button_count].y = 0xC0;
    ui_button_bar[ui_button_count].w = 0x66;
    ui_button_bar[ui_button_count].h = 0x10;
    ui_button_bar[ui_button_count].label = hm_str(0x000A8E34u);   /* "OK" */
    ui_button_bar[ui_button_count].color = 7;
    ui_button_bar[ui_button_count].hi = 0xF;
    ui_button_bar[ui_button_count].lo = 8;
    ui_button_bar[ui_button_count].enabled = 1;
    ui_widget_draw((short)ui_button_count, 0xC);
    draw_end();
    key_flush();
    cur = prev = (short)ui_button_count;
    do {
        sel = -1;
        ui_get_event(0x7FFF, &ev);
        switch (ev.type) {
        case 1:
            switch (ev.key) {
            case 0xD:
                sel = cur;
                break;
            case 0x1B:
                sel = (short)ui_button_count;
                break;
            case 'C':
            case 'c':
                sel = (short)(ui_button_count - 1);
                break;
            case 0x14D:
                if (cur++ > ui_button_count)
                    cur = (short)(ui_button_count - 1);
                break;
            case 0x14B:
                if (cur-- < ui_button_count - 1)
                    cur = (short)ui_button_count;
                break;
            }
            break;
        case 4:
            mx = (unsigned short)ev.pos.x;
            my = (unsigned short)ev.pos.y;
            for (i = (unsigned short)(ui_button_count - 1); i <= (unsigned short)ui_button_count; i++)
                if (mx >= ui_button_bar[i].x && mx <= ui_button_bar[i].x + ui_button_bar[i].w &&
                    my >= ui_button_bar[i].y && my <= ui_button_bar[i].y + ui_button_bar[i].h) {
                    sel = (short)i;
                    break;
                }
            break;
        }
        if (sel >= 0) {
            ui_widget_highlight(sel, prev);
            prev = cur = sel;
            if (!ui_widget_run_button(sel, NULL, (char)(ev.type == 4)))
                sel = -1;
        } else if (cur != prev) {
            ui_tooltip_erase();
            ui_widget_highlight(cur, prev);
            prev = cur;
        }
    } while (sel < ui_button_count - 1);
    ok = (char)(sel == ui_button_count);
    ui_button_count--;
    draw_begin();
    set_color(0);
    fill_rect(2, x1, y1, x2, y2);
    set_clip_rect(0, 0, 0x255, 0x1DF);
    game_melee_draw_starfield(0x19);
    reset_clip_rect();
    draw_end();
    return ok;
}

/* --- wip/hmscrwip.c: the screen (0x36E40) ------------------------------- */

/* The port's own: a frame budget for a driver with no hand on the keyboard, and
 * the record of how the screen was left.  `main_menu_loop` has had a budget for
 * the same reason since the driver needed to run it headless; without one here
 * a `--play --menu-choice 0` run spins forever (the loop's only exit is the Quit
 * entry or Esc, and the pump cannot say "the budget is spent" - its type is
 * `void`).  Zero means "no budget", which is what the game does. */
static int hm_frame_limit;
static int hm_frames;
static const char *hm_left_by;
/* What the screen had when it left (the caller's `ui_button_count` is the main
 * menu's again by then, so the report has to be taken here): the bar's size,
 * whether Fight was live, the two fleets' ships and scores, and whether the
 * fleet directory held any FLEET*.SAV. */
static int hm_record[7];

static void hm_take_record(void)
{
    short (*pl)[0x1C] = melee_player_ptr();
    unsigned short *sc = melee_score_ptr();

    hm_record[0] = ui_button_count;
    hm_record[1] = (int)ui_button_bar[10].enabled;
    hm_record[2] = (pl != NULL) ? (int)pl[0][0] : -1;
    hm_record[3] = (pl != NULL) ? (int)pl[1][0] : -1;
    hm_record[4] = (sc != NULL) ? (int)sc[0] : -1;
    hm_record[5] = (sc != NULL) ? (int)sc[1] : -1;
    /* `fleet_dir_has_files()` is deliberately *not* called here: it sets the save
     * directory to "FLEET" and leaves it there, and a later save then lands in
     * the game directory as `FLEETnnn.SAV` - which the *next* `melee_fleets_load_both`
     * reads as a fleet file and turns into a garbage roster (found the hard way:
     * a 22 470-byte save named FLEET000.SAV made the fleet test hang). */
    hm_record[6] = -1;
}

void hyper_melee_set_frame_limit(int frames)
{
    hm_frame_limit = frames;
}

int hyper_melee_frames(void)
{
    return hm_frames;
}

const char *hyper_melee_left_by(void)
{
    return hm_left_by != NULL ? hm_left_by : "-";
}

int hyper_melee_record(int i)
{
    if (i < 0 || i > 6)
        return -1;
    return hm_record[i];
}

void hyper_melee_screen(void)
{
    struct ui_event ev;
    char line[80], keys[5][13], txt[60], txt2[60];
    short i, sel, cur, prev, k, k2, x, y2, x2, j;
    unsigned short n, p, already;
    short y;
    unsigned short old;
    int running;

    memset(&ev, 0, sizeof(ev));
    hm_frames = 0;
    hm_left_by = "quit";
    running = interface_is_running();
    if (!running)
        melee_fleets_load_both();
    for (i = 0; i < 2; i++)
        M_SIDE(i) = (unsigned short)(M_PLAYER[i][0] != 0 || player_input[i].kind >= 5);
    melee_menubar_setup();
    if (ui_button_bar[10].enabled)
        cur = prev = 10;
    else if (M_READY)
        cur = prev = 4;
    else
        cur = prev = 11;
    melee_menubar_redraw(cur);
    do {
        hm_frames++;
        if (hm_frame_limit > 0 && hm_frames > hm_frame_limit) {
            /* the port's own exit: a headless driver has no hand to press Esc */
            hm_left_by = "budget";
            break;
        }
        if (!M_HIDDEN) {
            sel = -1;
            ui_get_event(0x7FFF, &ev);
            switch (ev.type) {
            case 1:
                switch (ev.key) {
                case 0x1FF:
                    save_screenshot_pcx();
                    break;
                case 0x13B:
                case 0x186:
                    show_help_screen(9);
                    break;
                case 'F':
                case 'f':
                    sel = 10;
                    break;
                case 'R':
                case 'r':
                    if (*melee_state_ptr() != 0)
                        sel = 11;
                    break;
                case 0x1B:
                    sel = 11;
                    break;
                case '1':
                    sel = 4;
                    break;
                case '2':
                    sel = 9;
                    break;
                case 'Q':
                case 'q':
                    if (*melee_state_ptr() == 0)
                        sel = 11;
                    break;
                case 0xD:
                    sel = cur;
                    break;
                case 0x148:
                    do
                        cur = (short)((cur - 1 + ui_button_count) % ui_button_count);
                    while (!ui_button_bar[cur].enabled);
                    break;
                case 0x150:
                    do
                        cur = (short)((cur + 1) % ui_button_count);
                    while (!ui_button_bar[cur].enabled);
                    break;
                }
                break;
            case 2:
                x = (short)ev.pos.x;
                y = (short)ev.pos.y;
                tooltip_hover = -1;
                for (i = 0; i < ui_button_count; i++)
                    if (HIT(i, x, y)) {
                        tooltip_hover = i;
                        break;
                    }
                ui_tooltip_set_hover();
                break;
            case 4:
                x2 = (short)ev.pos.x;
                y2 = (short)ev.pos.y;
                for (j = 0; j < ui_button_count; j++)
                    if (HIT(j, x2, y2)) {
                        sel = j;
                        break;
                    }
                break;
            }
            ui_tooltip_draw();
            if (sel >= 0) {
                ui_tooltip_erase();
                if (ui_button_bar[sel].enabled) {
                    ui_widget_highlight(sel, prev);
                    if (sel == 1 || sel == 2 || sel == 3 || sel == 6 || sel == 7 || sel == 8) {
                        p = (unsigned short)((sel == 1 || sel == 2 || sel == 3) ? 0 : 1);
                        already = (unsigned short)melee_player_submenu_draw(p, (unsigned short)sel, 0);
                        switch (sel) {
                        case 1:
                        case 6:
                            switch (player_category[p]) {
                            case 0:
                                ui_button_bar[p ? 3 : 8].enabled = 1;
                                *melee_device_choice_ptr(p) = 1;
                                player_input[p].kind = 1;
                                player_input[p].button_state =
                                    (void *)(p ? player2_button_state : player1_button_state);
                                if (*melee_state_ptr() == 0 && p)
                                    *melee_link_kind_ptr() = 0;
                                KEY_NAMES(p, k);
                                sprintf(line, hm_str(SC3_HM_STR_KEYBOARD1), p + 1, p + 1,
                                        keys[0], keys[1], keys[2], keys[3], keys[4]);
                                ini_set(0, line);
                                break;
                            case 1:
                                sprintf(line, hm_str(SC3_HM_STR_AWESOME), p + 1);
                                ini_delete(line);
                                sprintf(line, hm_str(SC3_HM_STR_GOOD), p + 1);
                                ini_delete(line);
                                sprintf(line, hm_str(SC3_HM_STR_STANDARD), p + 1);
                                ini_set(0, line);
                                player_input[p].kind = 5;
                                *melee_skill_choice_ptr(p) = 5;
                                player_input[p].button_state = NULL;
                                break;
                            case 2:
                                if (!melee_link_active() || !*melee_state_ptr()) {
                                    player_input[p].kind = 4;
                                    player_input[p].button_state = (void *)net_melee_frame_sync;
                                    M_MODEM = M_MPICK;
                                    *melee_link_kind_ptr() = 2;
                                    *melee_link_choice_ptr(p) = 2;
                                    FIGHT_PICTURE(M_SIDE(1 - p) == 0 && HUMAN(player_input[1 - p].kind));
                                    if (M_MODEM == 2 || M_MODEM != 1 && !M_NUMBER[0]) {
                                        sprintf(line, hm_str(SC3_HM_STR_MODEM_A), p + 1, M_PORT, M_BAUD);
                                        ini_set(0, line);
                                    } else if (M_MODEM == 1 || M_NUMBER[0]) {
                                        sprintf(line, hm_str(SC3_HM_STR_MODEM_D), p + 1, M_PORT, M_BAUD,
                                                M_NUMBER);
                                        ini_set(0, line);
                                    }
                                }
                                break;
                            }
                            break;
                        case 2:
                        case 7:
                            switch (player_category[p]) {
                            case 0:
                                ui_button_bar[p ? 3 : 8].enabled = 1;
                                if (*melee_state_ptr() == 0 && p)
                                    *melee_link_kind_ptr() = 0;
                                *melee_device_choice_ptr(p) = 2;
                                player_input[p].kind = 2;
                                JOY_BUTTONS(p);
                                sprintf(line, hm_str(SC3_HM_STR_JOYSTICK1), p + 1, p + 1,
                                        JOY_CAL(p, 2), JOY_CAL(p, 3), JOY_CAL(p, 0), JOY_CAL(p, 1));
                                ini_set(0, line);
                                break;
                            case 1:
                                sprintf(line, hm_str(SC3_HM_STR_STANDARD2), p + 1);
                                ini_delete(line);
                                sprintf(line, hm_str(SC3_HM_STR_AWESOME), p + 1);
                                ini_delete(line);
                                sprintf(line, hm_str(SC3_HM_STR_GOOD2), p + 1);
                                ini_set(0, line);
                                player_input[p].kind = 6;
                                *melee_skill_choice_ptr(p) = 6;
                                player_input[p].button_state = NULL;
                                break;
                            case 2:
                                if (!melee_link_active() || !*melee_state_ptr()) {
                                    player_input[p].kind = 4;
                                    *melee_link_choice_ptr(p) = 3;
                                    player_input[p].button_state = (void *)net_melee_frame_sync;
                                    *melee_link_kind_ptr() = 3;
                                    sprintf(line, hm_str(SC3_HM_STR_NETWORK), p + 1);
                                    ini_set(0, line);
                                }
                                break;
                            }
                            break;
                        case 3:
                        case 8:
                            switch (player_category[p]) {
                            case 0:
                                if (player_input[1 - p].kind != 3) {
                                    if (*melee_state_ptr() == 0 && p)
                                        *melee_link_kind_ptr() = 0;
                                    *melee_device_choice_ptr(p) = 3;
                                    player_input[p].kind = 3;
                                    player_input[p].button_state = (void *)mouse_button_state;
                                    sprintf(line, hm_str(SC3_HM_STR_MOUSE), p + 1,
                                            *MELEE_AT(0x000E5E45u) ? 'R' : 'A',
                                            *MELEE_AT(0x000E5E44u) ? 'R' : 'A');
                                    ini_set(0, line);
                                    if (player_category[1 - p] == 0) {
                                        ui_button_bar[p ? 3 : 8].enabled = 0;
                                        melee_player_submenu_draw((unsigned short)(1 - p), 0, 1);
                                    }
                                } else {
                                    ui_widget_highlight(prev, sel);
                                    sel = -1;
                                }
                                break;
                            case 1:
                                sprintf(line, hm_str(SC3_HM_STR_GOOD), p + 1);
                                ini_delete(line);
                                sprintf(line, hm_str(SC3_HM_STR_STANDARD2), p + 1);
                                ini_delete(line);
                                sprintf(line, hm_str(SC3_HM_STR_AWESOME2), p + 1);
                                ini_set(0, line);
                                *melee_skill_choice_ptr(p) = 7;
                                player_input[p].kind = 7;
                                player_input[p].button_state = NULL;
                                break;
                            case 2:
                                if (!melee_link_active() || !*melee_state_ptr()) {
                                    player_input[p].kind = 4;
                                    player_input[p].button_state = (void *)net_melee_frame_sync;
                                    *melee_link_kind_ptr() = 1;
                                    *melee_link_choice_ptr(p) = 1;
                                    M_MODEM = 3;
                                    M_BAUD = 9600;
                                    sprintf(line, hm_str(SC3_HM_STR_CABLE), p + 1, M_PORT, 9600);
                                    ini_set(0, line);
                                }
                                break;
                            }
                            break;
                        }
                        if (sel >= 0) {
                            prev = cur = sel;
                            if (ui_widget_run_button(sel, hm_str(0x000A8C58u), (char)(ev.type == 4))) {
                                draw_begin();
                                ui_widget_draw_label(10, (short)(ui_button_bar[10].enabled ? 0x1E : 0x4C));
                                melee_player_submenu_draw(p, (unsigned short)sel, 1);
                                draw_end();
                                if (already && !(melee_link_active() && *melee_state_ptr()
                                                 && (sel == 6 || sel == 7 || sel == 8))) {
                                    ui_tooltip_free();
                                    melee_device_setup_dialogs(p);
                                    if (*melee_state_ptr() == 0 && player_category[1] == 2) {
                                        if (sel == 6)
                                            M_MPICK = M_MCOPY = (unsigned char)M_MODEM;
                                        else if (sel == 8)
                                            M_MCOPY = (unsigned char)M_MODEM;
                                    }
                                    ui_tooltip_reset();
                                } else if ((sel == 6 || sel == 8) && *melee_state_ptr() == 0)
                                    M_MCOPY = (unsigned char)M_MODEM;
                            } else
                                sel = -1;
                        }
                    } else if (sel == 0 || sel == 5) {
                        p = (unsigned short)(sel != 0);
                        switch (player_category[p]) {
                        case 0:
                            ui_button_bar[p ? 3 : 8].enabled = 1;
                            switch (*melee_skill_choice_ptr(p)) {
                            case 5:
                                sprintf(line, hm_str(SC3_HM_STR_STANDARD), p + 1);
                                break;
                            case 6:
                                sprintf(line, hm_str(SC3_HM_STR_GOOD2), p + 1);
                                break;
                            case 7:
                                sprintf(line, hm_str(SC3_HM_STR_AWESOME2), p + 1);
                                break;
                            }
                            ini_set(0, line);
                            player_input[p].button_state = NULL;
                            player_input[p].kind = *melee_skill_choice_ptr(p);
                            player_category[p] = 1;
                            break;
                        case 1:
                            ui_button_bar[p ? 3 : 8].enabled = 1;
                            if (p && *melee_state_ptr() == 0) {
                                player_input[p].button_state = (void *)net_melee_frame_sync;
                                M_MODEM = M_MCOPY;
                                switch (*melee_link_choice_ptr(p)) {
                                case 2:
                                    if (M_MODEM == 2)
                                        sprintf(line, hm_str(SC3_HM_STR_MODEM_A), p + 1, M_PORT, M_BAUD);
                                    else if (M_MODEM == 1)
                                        sprintf(line, hm_str(SC3_HM_STR_MODEM_D), p + 1, M_PORT, M_BAUD,
                                                M_NUMBER);
                                    break;
                                case 3:
                                    sprintf(line, hm_str(SC3_HM_STR_NETWORK), p + 1);
                                    break;
                                case 1:
                                    sprintf(line, hm_str(SC3_HM_STR_CABLE), p + 1, M_PORT, M_BAUD);
                                    break;
                                }
                                *melee_link_kind_ptr() = (signed char)*melee_link_choice_ptr(p);
                                ini_set(0, line);
                                player_input[p].kind = 4;
                                player_category[p] = 2;
                                FLEET2_REFRESH(txt);
                                break;
                            }
                            /* fall through */
                        case 2:
                            if (*melee_state_ptr() == 0 || player_category[p] != 2) {
                                if (*melee_state_ptr() == 0 && player_category[p] == 2)
                                    *melee_link_kind_ptr() = 0;
                                ui_button_bar[p ? 3 : 8].enabled = (char)(player_input[p].kind != 3);
                                switch (*melee_device_choice_ptr(p)) {
                                case 1:
                                    player_input[p].button_state =
                                        (void *)(p ? player2_button_state : player1_button_state);
                                    KEY_NAMES(p, k2);
                                    sprintf(line, hm_str(SC3_HM_STR_KEYBOARD2), p + 1, p + 1,
                                            keys[0], keys[1], keys[2], keys[3], keys[4]);
                                    break;
                                case 2:
                                    JOY_BUTTONS(p);
                                    sprintf(line, hm_str(SC3_HM_STR_JOYSTICK2), p + 1, p + 1,
                                            JOY_CAL(p, 2), JOY_CAL(p, 3), JOY_CAL(p, 0), JOY_CAL(p, 1));
                                    break;
                                case 3:
                                    player_input[p].button_state = (void *)mouse_button_state;
                                    sprintf(line, hm_str(SC3_HM_STR_MOUSE), p + 1,
                                            *MELEE_AT(0x000E5E45u) ? 'R' : 'A',
                                            *MELEE_AT(0x000E5E44u) ? 'R' : 'A');
                                    ini_set(0, line);
                                    break;
                                }
                                ini_set(0, line);
                                player_input[p].kind = *melee_device_choice_ptr(p);
                                if (*melee_state_ptr() == 0 && player_category[p] == 2)
                                    FLEET2_REFRESH(txt2);
                                player_category[p] = 0;
                                if (*melee_state_ptr() == 0)
                                    M_MCOPY = (unsigned char)M_MODEM;
                            }
                            break;
                        }
                        M_SIDE(p) = (unsigned short)(M_PLAYER[p][0] != 0);
                        FIGHT_PICTURE(M_SIDE(p) == 0 && HUMAN(player_input[p].kind)
                                      || M_SIDE(1 - p) == 0 && HUMAN(player_input[1 - p].kind));
                        prev = cur = sel;
                        if (ui_widget_run_button(sel, melee_no_button_label(), (char)(ev.type == 4))) {
                            draw_begin();
                            ui_widget_draw_label(10, (short)(ui_button_bar[10].enabled ? 0x1E : 0x4C));
                            melee_player_submenu_draw(p, (unsigned short)sel, 1);
                            draw_end();
                        } else
                            sel = -1;
                    } else {
                        prev = cur = sel;
                        if (!ui_widget_run_button(sel, NULL, (char)(ev.type == 4)))
                            sel = -1;
                    }
                } else
                    sel = -1;
            } else if (cur != prev) {
                ui_tooltip_erase();
                ui_widget_highlight(cur, prev);
                prev = cur;
            }
        } else {
            sel = 10;
            M_HIDDEN = 0;
        }
        switch (sel) {
        case 10:
            ui_tooltip_free();
            if (player_input[1].kind == 4)
                melee_clear_screen();
            if (*melee_state_ptr() == 0)
                M_SAVED = M_READY;
            game_main_loop();
            for (i = 0; i < 2; i++)
                M_SIDE(i) = (unsigned short)(M_PLAYER[i][0] != 0
                                             || player_input[i].kind >= 5 && !interface_is_running());
            if (*melee_state_ptr() != 0) {
                M_READY = 0;
            } else {
                music_set_sequence_volume(-2, 0, 2000);
                delay_ticks(2000);
                melee_play_menu_music();
                M_READY = M_SAVED;
                if (ui_button_bar[10].enabled)
                    cur = prev = 10;
                else if (M_SAVED)
                    cur = prev = 4;
                else
                    cur = prev = 11;
            }
            if (!interface_is_running() || M_SIDE(0) && M_SIDE(1)) {
                melee_menubar_setup();
                melee_menubar_redraw(cur);
            } else {
                set_draw_origin(0, 0);
                sel = 11;
            }
            ui_tooltip_reset();
            break;
        case 4:
        case 9:
            ui_tooltip_free();
            melee_fleet_setup_screen((unsigned short)(sel != 4));
            for (i = 0; i < 2; i++)
                M_SIDE(i) = (unsigned short)(M_PLAYER[i][0] != 0 || player_input[i].kind >= 5);
            ui_tooltip_reset();
            melee_menubar_setup();
            melee_menubar_redraw(cur);
            break;
        case 11:
            if (*melee_state_ptr() != 0 && !interface_is_running()) {
                if (melee_restart_confirm_dialog()) {
                    music_set_sequence_volume(-2, 0, 2000);
                    delay_ticks(2000);
                    melee_play_menu_music();
                    melee_end(0);
                    ui_button_bar[0].enabled = 1;
                    ui_button_bar[1].enabled = 1;
                    ui_button_bar[2].enabled = 1;
                    ui_button_bar[3].enabled = 1;
                    M_READY = M_SAVED;
                    ui_button_bar[4].enabled = (char)M_READY;
                    ui_button_bar[9].enabled = (char)(player_input[1].kind == 4 ? 0 : M_READY);
                    if (ui_button_bar[10].enabled)
                        cur = prev = 10;
                    else if (M_READY)
                        cur = prev = 4;
                    else
                        cur = prev = 11;
                    melee_menubar_redraw(cur);
                }
                sel = -1;
            }
            break;
        }
    } while (sel != 11);
    hm_take_record();
    ui_tooltip_erase();
}
