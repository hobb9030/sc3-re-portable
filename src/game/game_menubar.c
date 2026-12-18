#include "game_menubar.h"
#include "game_log.h"

#include "game_draw.h"
#include "game_files.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_melee_hm.h"
#include "game_melee_fleetset.h"
#include "game_piccache.h"
#include "game_player_cfg.h"   /* load_player_configs (0x2EF20) */
#include "game_savedlg.h"   /* any_save_file_exists / load_game_dialog */
#include "game_saveload.h"
#include "game_story.h"
#include "game_sprite.h"
#include "game_video.h"

#include <string.h>

struct ui_widget ui_button_bar[SC3_UI_WIDGET_MAX];
int ui_button_count;
struct player_input player_input[2];
unsigned char player_category[2];
unsigned char joy_present[2];

struct sprite tooltip_sprite;
int tooltip_time;
short tooltip_hover;
short tooltip_shown;

static const sc3_data *menu_data;
static short menu_modem_mode;           /* 0x0E5E3E: copied from the netplay mode */
static int menu_frames;
static int menu_frame_limit;
static int menu_choice = -1;            /* the driver's synthetic press */
static int menu_last_choice = -1;

int menubar_init_world(const sc3_data *data)
{
    menu_data = data;
    memset(ui_button_bar, 0, sizeof(ui_button_bar));
    ui_button_count = 0;
    memset(player_input, 0, sizeof(player_input));
    /* A fresh configuration is a keyboard for both players: the original reads
     * it from the player config files (load_player_configs, 0x2EF20), which are
     * not ported - see game_hooks.c.  A joystick is never reported, because the
     * BIOS call that looks for one (int 15h, ax=8400h) has no meaning here.
     * Player 1's device function is the image's own initial value (0x0C2824
     * holds the address 0x41D60 there). */
    player_input[0].kind = 1;
    player_input[1].kind = 1;
    player_input[0].button_state = (void *)player1_button_state;
    player_input[1].button_state = NULL;
    player_category[0] = 0;
    player_category[1] = 0;
    joy_present[0] = 0;
    joy_present[1] = 0;
    tooltip_sprite = sprite_init();
    tooltip_time = -1;
    tooltip_hover = -1;
    tooltip_shown = -1;
    menu_modem_mode = 0;
    return data != NULL ? 0 : -1;
}

int menubar_world_ready(void)
{
    return menu_data != NULL;
}

/* The strings of the menu live in the image at 0x0A8C58. */
static char *menu_str(uint32_t va)
{
    if (menu_data == NULL)
        return NULL;
    return (char *)sc3_data_at(menu_data, va);
}

/* --- the tooltips (0x2FD30-0x2FFF0) ------------------------------------- */

void ui_tooltip_reset(void)
{
    tooltip_sprite = sprite_init();
    tooltip_time = -1;
    tooltip_hover = -1;
    tooltip_shown = -1;
}

/* 0x2FF80: the captured piece of screen goes back and the sprite is freed. */
void ui_tooltip_erase(void)
{
    if (!tooltip_sprite.used)
        return;
    draw_begin();
    push_draw_origin(0, 0);
    draw_sprite(&tooltip_sprite);
    pop_draw_origin();
    sprite_free(&tooltip_sprite);
    draw_end();
}

/* 0x2FFC0: a new entry under the mouse restarts the delay - 1000 ticks - and
 * erases the tip that is up. */
void ui_tooltip_set_hover(void)
{
    if (tooltip_shown == tooltip_hover)
        return;
    if (tooltip_hover < 0)
        tooltip_time = -1;
    else
        tooltip_time = get_ticks() + 1000;
    tooltip_shown = tooltip_hover;
    ui_tooltip_erase();
}

void ui_tooltip_free(void)
{
    sprite_free(&tooltip_sprite);
}

/* 0x2FD80: after the delay, the entry's tooltip is boxed under the mouse.  The
 * box is clipped to the screen at 479/639 and the piece of screen it covers is
 * captured first, so erasing it is a blit. */
void ui_tooltip_draw(void)
{
    unsigned short x1, y1, x2, y2;
    short mx = 0, my = 0;
    struct ui_widget *w;

    if (tooltip_hover < 0)
        return;
    if (get_ticks() <= tooltip_time)
        return;
    mouse_get_state(&mx, &my);
    if (tooltip_sprite.used && tooltip_sprite.surf.x == mx
            && tooltip_sprite.surf.y == my)
        return;
    if (tooltip_hover >= ui_button_count)
        return;
    w = &ui_button_bar[tooltip_hover];
    draw_begin();
    push_draw_origin(0, 0);
    if (tooltip_sprite.used) {
        draw_sprite(&tooltip_sprite);
        sprite_free(&tooltip_sprite);
    }
    if (w->tooltip != NULL && *w->tooltip != 0) {
        load_font(1);
        x1 = (unsigned short)(mx - text_width((unsigned char *)w->tooltip) / 2);
        y1 = (unsigned short)(my + 20);
        x2 = (unsigned short)(text_width((unsigned char *)w->tooltip) + x1 + 4);
        y2 = (unsigned short)((short)cursor_h + y1 + 2);
        if (y2 > 479) {
            y1 = (unsigned short)(479 - (y2 - y1));
            y2 = 479;
        }
        if (x2 > 639) {
            x1 = (unsigned short)(639 - (x2 - x1));
            x2 = 639;
        }
        capture_rect(&tooltip_sprite, x1, y1, x2, y2);
        set_color(0);
        fill_rect(1, x1, y1, x2, y2);
        set_color(SC3_MENU_COLOR_TOOLTIP_BG);
        fill_rect(2, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
        set_text_pos(x1 + 2, y1 + 2);
        set_text_colors(0, SC3_MENU_COLOR_TOOLTIP_BG);
        draw_text((unsigned char *)w->tooltip);
    }
    pop_draw_origin();
    draw_end();
}

/* --- the widget bar (0x300C0-0x303EF) -----------------------------------
 * `ui_button_count` counts the entries a screen has put in the bar; an index
 * may also be *equal* to it, because that is the original's idiom for "the next
 * free one": `ui_widget_draw(ui_button_count++, ...)` (../src/wip/mdevswip.c)
 * draws an entry it is about to count, and the melee's ship-select screen
 * (game_melee_fleet.c) keeps its one button at that index without counting it.
 * The original's drawers have no count check at all; the port's upper bound is
 * therefore `>`, not `>=`. */

/* 0x30210 (../src/uiframe.c): the bevelled frame of an entry - the fill, then
 * the light edge from the top right round to the bottom left and the dark one
 * back, with a white pixel at two corners. */
void ui_widget_draw_frame(short n)
{
    short x1, y1, x2, y2;
    struct ui_widget *w;

    if (n < 0 || n > ui_button_count)
        return;
    w = &ui_button_bar[n];
    if (w->label == NULL || *w->label == 0)
        return;
    x1 = (short)(w->x + 2);
    y1 = (short)(w->y + 2);
    x2 = (short)(w->x + w->w - 4);
    y2 = (short)(w->y + w->h - 4);
    set_color(w->color);
    fill_rect(1, x1, y1, x2 + 1, y2 + 1);
    set_color(w->hi);
    move_to((short)(x2 + 2), (short)(y1 - 1));
    line_to((short)(x1 - 1), (short)(y1 - 1));
    line_to((short)(x1 - 1), (short)(y2 + 2));
    set_color(w->lo);
    line_to((short)(x2 + 2), (short)(y2 + 2));
    line_to((short)(x2 + 2), (short)(y1 - 1));
    put_pixel((short)(x1 - 1), (short)(y2 + 2), 7);
    put_pixel((short)(x2 + 2), (short)(y1 - 1), 7);
}

/* 0x300C0 (../src/uilabel.c): the entry's text, centred in it, drawn twice -
 * once one pixel down and right in 0xD5 as a shadow and once in `color`. */
void ui_widget_draw_label(short n, short color)
{
    short x, y, x2, y2;
    struct ui_widget *w;

    draw_begin();
    if (n < 0 || n > ui_button_count) {
        draw_end();
        return;
    }
    w = &ui_button_bar[n];
    if (w->label != NULL && *w->label != 0) {
        x = (short)(w->x + 2);
        y = (short)(w->y + 2);
        x2 = (short)(w->x + w->w - 3);
        y2 = (short)(w->y + w->h - 3);
        set_color(w->color);
        fill_rect(2, x, y, x2, y2);
        load_font(1);
        x = (short)((w->w - text_width((unsigned char *)w->label) + 1) / 2 + (w->x + 1));
        y = (short)((w->h - cursor_h + 1) / 2 + (w->y + 1));
        set_text_pos(x + 1, y + 1);
        set_text_colors(0xD5, -1);
        draw_text((unsigned char *)w->label);
        set_text_pos(x, y);
        set_text_colors(color, -1);
        draw_text((unsigned char *)w->label);
    }
    draw_end();
}

void ui_widget_draw(short n, short color)
{
    ui_widget_draw_frame(n);
    ui_widget_draw_label(n, color);
}

/* 0x30380: a new text for an entry, redrawn at once. */
void ui_widget_set_label(short n, char *label, short color)
{
    if (n < 0 || n > ui_button_count)
        return;
    ui_button_bar[n].label = label;
    ui_widget_draw_label(n, color);
}

/* 0x303C0 (../src/uihilit.c): the entry that was highlighted goes back to the
 * normal colour and the new one is drawn in 0xC. */
void ui_widget_highlight(short cur, short prev)
{
    draw_begin();
    if (prev >= 0)
        ui_widget_draw_label(prev, SC3_MENU_COLOR_NORMAL);
    if (cur >= 0)
        ui_widget_draw_label(cur, SC3_MENU_COLOR_SELECT);
    draw_end();
}

/* The hit test every caller of run_button and the loop itself spell out. */
short ui_button_at(int x, int y)
{
    short i;

    for (i = 0; i < ui_button_count; i++) {
        struct ui_widget *w = &ui_button_bar[i];

        if (x >= w->x && x <= w->x + w->w && y >= w->y && y <= w->y + w->h)
            return i;
    }
    return -1;
}

/* 0x303F0: the press.  The entry is captured, drawn one pixel down and right
 * (the pressed look), the frame blinks while the mouse is held and moved over
 * and off it, and the release puts the captured piece back.  It answers whether
 * the press and the release landed on the same entry, which is what makes a
 * click that drags off an entry not fire it. */
char ui_widget_run_button(short n, char *label, char use_mouse)
{
    struct sprite cap;
    struct ui_widget *w;
    short start = -1;
    short end = -1;
    short inside;
    short x1, y1, x2, y2;
    short mx = 0, my = 0;
    int keep;

    if (n < 0 || n > ui_button_count)
        return 0;
    w = &ui_button_bar[n];
    if (use_mouse) {
        mouse_get_state(&mx, &my);
        start = ui_button_at(mx, my);
    }
    play_sfx(0xF10, 1, NULL);
    draw_begin();
    push_draw_origin(0, 0);
    cap = sprite_init();
    y1 = (short)(w->y + 2);
    x1 = (short)(w->x + 2);
    y2 = (short)(w->y + w->h - 3);
    x2 = (short)(w->x + w->w - 3);
    capture_rect(&cap, x1, y1, x2, y2);
    set_color(w->color);
    move_to((short)(x1 - 1), (short)(y2 + 1));
    line_to((short)(x1 - 1), (short)(y1 - 1));
    line_to((short)(x2 + 1), (short)(y1 - 1));
    draw_sprite_at(&cap, (short)(x1 + 1), (short)(y1 + 1));
    draw_end();
    delay_ticks(0x96);

    if (mouse_buttons() != 0) {
        inside = start;
        keep = 1;
        while (keep) {
            struct ui_event e;

            ui_get_event(0x7FFF, &e);
            if (e.type > 1) {
                if (e.type < 3) {
                    short hit = ui_button_at(e.pos.x, e.pos.y);

                    if (hit < 0) {
                        tooltip_shown = -1;
                        tooltip_hover = -1;
                    }
                    if (hit != inside) {
                        ui_tooltip_erase();
                        draw_begin();
                        if (hit == n) {
                            set_color(w->color);
                            move_to((short)(x1 - 1), (short)(y2 + 1));
                            line_to((short)(x1 - 1), (short)(y1 - 1));
                            line_to((short)(x2 + 1), (short)(y1 - 1));
                            draw_sprite_at(&cap, (short)(x1 + 1), (short)(y1 + 1));
                        } else {
                            draw_sprite_at(&cap, x1, y1);
                            ui_widget_draw_frame(n);
                            set_color(0xF);
                            move_to((short)(x1 - 1), (short)(y2 + 1));
                            line_to((short)(x1 - 1), (short)(y1 - 1));
                            line_to((short)(x2 + 1), (short)(y1 - 1));
                        }
                        draw_end();
                        inside = hit;
                    }
                } else if (e.type == 8) {
                    keep = 0;
                }
            }
        }
    }

    if (use_mouse) {
        mouse_get_state(&mx, &my);
        end = ui_button_at(mx, my);
    }
    draw_begin();
    if (label == NULL || *label == 0) {
        draw_sprite_at(&cap, x1, y1);
        ui_widget_draw_frame(n);
    } else {
        ui_widget_set_label(n, label, SC3_MENU_COLOR_SELECT);
    }
    if (cap.used)
        sprite_free(&cap);
    pop_draw_origin();
    set_color(0xF);
    move_to((short)(x1 - 1), (short)(y2 + 1));
    line_to((short)(x1 - 1), (short)(y1 - 1));
    line_to((short)(x2 + 1), (short)(y1 - 1));
    draw_end();
    return start == end ? 1 : 0;
}

/* --- the main menu (0x30840-0x30A0F) ------------------------------------ */

/* 0x30840: five entries in a column at x 0x259, y 0x121 + 0x26 each, 0x24 by
 * 0x24.  The label of each is the empty string - the texts are on the
 * background pictures - and the tooltip is the name.  Load (2) is greyed out
 * when there is no save file. */
void ui_main_menu_setup(void)
{
    unsigned short i;
    char *blank = menu_str(SC3_MENU_STR_BLANK);

    ui_button_count = SC3_MENU_BUTTONS;
    for (i = 0; i < SC3_MENU_BUTTONS; i++) {
        struct ui_widget *w = &ui_button_bar[i];

        w->x = 0x259;
        w->w = 0x24;
        w->h = 0x24;
        w->label = blank;
        w->tooltip = blank;
        w->lo = 8;
        w->enabled = 1;
        w->y = i * 0x26 + 0x121;
        w->color = 7;
        w->hi = 0x0F;
    }
    if (!any_save_file_exists())
        ui_button_bar[SC3_MENU_LOAD_GAME].enabled = 0;
    ui_button_bar[SC3_MENU_MELEE].tooltip = menu_str(SC3_MENU_STR_MELEE);
    ui_button_bar[SC3_MENU_NEW_GAME].tooltip = menu_str(SC3_MENU_STR_NEW);
    ui_button_bar[SC3_MENU_LOAD_GAME].tooltip = menu_str(SC3_MENU_STR_LOAD);
    ui_button_bar[SC3_MENU_CREDITS].tooltip = menu_str(SC3_MENU_STR_CREDITS);
    ui_button_bar[SC3_MENU_QUIT].tooltip = menu_str(SC3_MENU_STR_QUIT);
}

/* 0x30910: the two background pictures, the five entries in the colour of
 * their state (0x4C off, 0xC selected, 0x1E normal) and the marker over the
 * Load entry when it is off. */
void ui_main_menu_draw(short sel)
{
    short i;

    draw_begin();
    clear_screen(0);
    set_draw_origin(0, 0);
    draw_picture_id(SC3_MENU_BG_1);
    draw_picture_id(SC3_MENU_BG_2);
    ui_main_menu_setup();
    for (i = 0; i < ui_button_count; i++) {
        short color;

        if (!ui_button_bar[i].enabled)
            color = SC3_MENU_COLOR_OFF;
        else if (i == sel)
            color = SC3_MENU_COLOR_SELECT;
        else
            color = SC3_MENU_COLOR_NORMAL;
        ui_widget_draw(i, color);
    }
    if (!ui_button_bar[SC3_MENU_LOAD_GAME].enabled) {
        push_draw_origin(ui_button_bar[SC3_MENU_LOAD_GAME].x + 1,
                         ui_button_bar[SC3_MENU_LOAD_GAME].y + 1);
        draw_picture_id(SC3_MENU_DISABLED);
        pop_draw_origin();
    }
    set_palette(palette_lut);
    draw_end();
}

/* 0x309E0: 1-3 human, 4 remote, 5-7 computer. */
unsigned char player_category_from_device(unsigned short n)
{
    if (n > 1)
        return 0;
    switch (player_input[n].kind) {
    case 4:
        return 2;
    case 5:
    case 6:
    case 7:
        return 1;
    }
    return 0;
}

/* 0x30A10: the loop.  It returns only when the player quits (the fifth entry or
 * Esc); every other choice is an adventure or a screen that comes back here and
 * the menu is drawn again afterwards.
 *
 * Two hooks are the port's own: a frame budget, so a driver can run the loop
 * without a player, and a synthetic choice, so it can press a button. */
void main_menu_loop(void)
{
    struct ui_event ev;
    short cur = 0;              /* the entry the keyboard would activate */
    short prev = 0;             /* the entry drawn highlighted */
    short sel;
    short mx = 0x140, my = 0xF0;
    int choices = 0;

    menu_frames = 0;
    menu_last_choice = -1;
    ui_main_menu_draw(0);
    load_player_configs();
    /* the classes the catalogue offers (../src/mmenu.c:88-95) */
    melee_count_available_classes();
    if (get_draw_depth())
        draw_end();
    mouse_get_state(&mx, &my);
    set_cursor_arrow();
    /* `dat_0e5e3e = modem_mode`: the netplay mode is copied for the screens that
     * follow.  There is no netplay in the port, so it is 0. */
    menu_modem_mode = 0;
    ui_tooltip_reset();
    if (!any_save_file_exists())
        show_help_screen(7);

    for (;;) {
        if (menu_frame_limit > 0 && menu_frames >= menu_frame_limit)
            break;
        menu_frames++;

        ui_get_event(0x7FFF, &ev);
        sel = -1;
        switch (ev.type) {
        case UI_EVENT_KEY:
            switch (ev.key) {
            case 0x1FF:
                save_screenshot_pcx();
                break;
            case 0x13B:
            case 0x186:
                show_help_screen(8);
                break;
            case 0x1B:
                sel = SC3_MENU_QUIT;
                break;
            case 0xD:
                sel = cur;
                break;
            case 0x148:
                do {
                    cur = (short)((cur - 1 + ui_button_count) % ui_button_count);
                } while (!ui_button_bar[cur].enabled);
                break;
            case 0x150:
                do {
                    cur = (short)((cur + 1) % ui_button_count);
                } while (!ui_button_bar[cur].enabled);
                break;
            default:
                break;
            }
            break;
        case UI_EVENT_MOVED:
            mx = (short)ev.pos.x;
            my = (short)ev.pos.y;
            tooltip_hover = ui_button_at(mx, my);
            ui_tooltip_set_hover();
            break;
        case UI_EVENT_BUTTON_DOWN:
            mx = (short)ev.pos.x;
            my = (short)ev.pos.y;
            sel = ui_button_at(mx, my);
            break;
        default:
            break;
        }
        /* the driver's press, taken where a click would have been */
        if (menu_choice >= 0 && choices == 0 && menu_frames == 1) {
            sel = (short)menu_choice;
            choices++;
        }
        ui_tooltip_draw();
        if (sel >= 0) {
            ui_tooltip_erase();
            if (sel < ui_button_count && ui_button_bar[sel].enabled) {
                ui_widget_highlight(sel, prev);
                cur = sel;
                prev = sel;
                if (!ui_widget_run_button(sel, NULL, ev.type == UI_EVENT_BUTTON_DOWN ? 1 : 0))
                    sel = -1;
                else
                    menu_last_choice = sel;
            } else {
                sel = -1;
            }
        } else if (cur != prev) {
            ui_tooltip_erase();
            ui_widget_highlight(cur, prev);
            prev = cur;
        }

        if (sel >= 0)
            game_log("main menu: entry %d", (int)sel);
        switch (sel) {
        case SC3_MENU_MELEE:
            ui_tooltip_free();
            hyper_melee_screen();
            /* The original saves LEGEND.INI into its install directory
             * (`menu_str(SC3_MENU_STR_HOME)`, the image's "C:\SC3\"); the port's
             * install directory is where it read the INI from. */
            ini_save((char *)game_files_game_dir());
            break;
        case SC3_MENU_NEW_GAME:
        case SC3_MENU_LOAD_GAME:
            ui_tooltip_free();
            init_game_subsystems();
            read_picture_header(SC3_MENU_BG_2);
            if ((sel == SC3_MENU_NEW_GAME && load_game(menu_str(SC3_MENU_STR_RESTART)))
                    || (sel == SC3_MENU_LOAD_GAME && load_game_dialog())) {
                if (sel == SC3_MENU_NEW_GAME)
                    sub_010320();
                game_interface_loop();
            }
            shutdown_game_subsystems();
            break;
        case SC3_MENU_CREDITS:
            ui_tooltip_free();
            credits_screen(0);
            break;
        default:
            break;
        }
        if (sel == SC3_MENU_MELEE || sel == SC3_MENU_NEW_GAME
                || sel == SC3_MENU_LOAD_GAME || sel == SC3_MENU_CREDITS) {
            ui_main_menu_draw(cur);
            mouse_wait_release();
            ui_tooltip_reset();
        } else if (sel == SC3_MENU_QUIT) {
            break;
        }
    }
    ui_tooltip_erase();
    /* `link_active`: a netplay game would tell the other side; there is none. */
}

void main_menu_set_frame_limit(int frames)
{
    menu_frame_limit = frames;
}

int main_menu_frames(void)
{
    return menu_frames;
}

void main_menu_set_choice(int button)
{
    menu_choice = button;
}

int main_menu_last_choice(void)
{
    return menu_last_choice;
}
