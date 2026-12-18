/* The battle's (HyperMelee's) menu bar - see game_melee_menubar.h.
 *
 * The bodies are ../src's (menubar.c, mchoice.c, meleemnu.c, mmenubar.c) and
 * the draft wip/menubarwip.c; what changes is only what the port calls what:
 *
 *  - the image's variables are reached through MELEE_AT (the battle binds the
 *    image, `melee_battle_bind`), and the two initialised row tables are read
 *    out of the image's `_TEXT` at 0x2FD00/0x2FD18 (`../src/names.csv` calls
 *    them "not code": wcc386 put the local arrays there);
 *  - the draft's `struct menubar_rows rows; rows = menubar_rows;` copies the
 *    table; the port indexes the image's table directly (it is read only);
 *  - `sub_041c20`/`sub_041e20` of `../src/mmenubar.c` are the joystick and the
 *    mouse device functions, `joy1_button_state` (0x41C20) and
 *    `mouse_button_state` (0x41E20), and `player1_button_state` (0x41D60) is the
 *    keyboard's - all game_input.h's.
 */
#include "game_melee_menubar.h"

#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_melee.h"
#include "game_melee_battle.h"
#include "game_menubar.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>

/* The image's two row tables: they live in `_TEXT` (wcc386 put the local arrays
 * of the original's functions there), so they come from the code object -
 * `sc3_data_code_at`, read only.  `melee_battle_bind` binds them. */
static const unsigned short *menubar_rows;  /* 0x2FD00: 12 rows */
static const unsigned short *choice_rows;   /* 0x2FD18: 2 x 3    */

int melee_menubar_bind(const struct sc3_data *exe_image)
{
    menubar_rows = NULL;
    choice_rows = NULL;
    if (exe_image == NULL)
        return -1;
    menubar_rows = (const unsigned short *)sc3_data_code_at(exe_image, SC3_MENUBAR_ROWS_VA,
                                                            SC3_MENUBAR_BUTTONS * 2);
    choice_rows = (const unsigned short *)sc3_data_code_at(exe_image, SC3_CHOICE_ROWS_VA,
                                                           2 * 3 * 2);
    return menubar_rows != NULL && choice_rows != NULL ? 0 : -1;
}

int melee_menubar_is_bound(void)
{
    return menubar_rows != NULL && choice_rows != NULL;
}

unsigned char *melee_menu_hidden_ptr(void)
{
    return (unsigned char *)MELEE_AT(SC3_MENUBAR_HIDDEN_VA);
}

unsigned char *melee_fleet_ready_ptr(void)
{
    return (unsigned char *)MELEE_AT(SC3_MENUBAR_ENABLED_VA);
}

unsigned char *melee_p2_kind_ptr(void)
{
    return (unsigned char *)MELEE_AT(SC3_MENUBAR_P2_KIND_VA);
}

unsigned char *melee_device_choice_ptr(unsigned short p)
{
    return (unsigned char *)MELEE_AT(SC3_MENUBAR_CHOICE_VA) + p;
}

unsigned char *melee_skill_choice_ptr(unsigned short p)
{
    return (unsigned char *)MELEE_AT(SC3_MENUBAR_CHOICE_VA + 2) + p;
}

unsigned char *melee_link_choice_ptr(unsigned short p)
{
    return (unsigned char *)MELEE_AT(SC3_MENUBAR_CHOICE_VA + 4) + p;
}

unsigned short *melee_side_value_ptr(unsigned short p)
{
    return (unsigned short *)(MELEE_AT(SC3_MENUBAR_SIDE_VA) + p * 2);
}

/* --- ../src/menubar.c: 0x30ED0-0x3104F ---------------------------------- */
int player_category_icon(unsigned short p)
{
    switch (player_category[p]) {
    case 0:
        return 0xB;
    case 1:
        return 0xC;
    case 2:
        return 0xD;
    }
    return 0;
}

char *melee_no_button_label(void)
{
    return NULL;
}

void melee_player_labels_setup(void)
{
    unsigned short i, b;

    for (i = 0; i < 2; i++) {
        b = (unsigned short)(i ? 5 : 0);
        switch (player_category[i]) {
        case 0:
            ui_button_bar[b].tooltip = (char *)MELEE_AT(SC3_MB_STR_HUMAN);
            ui_button_bar[b + 1].tooltip = (char *)MELEE_AT(SC3_MB_STR_KEYBOARD);
            ui_button_bar[b + 2].tooltip = (char *)MELEE_AT(SC3_MB_STR_JOYSTICK);
            ui_button_bar[b + 3].tooltip = (char *)MELEE_AT(SC3_MB_STR_MOUSE);
            break;
        case 1:
            ui_button_bar[b].tooltip = (char *)MELEE_AT(SC3_MB_STR_COMPUTER);
            ui_button_bar[b + 1].tooltip = (char *)MELEE_AT(SC3_MB_STR_STANDARD);
            ui_button_bar[b + 2].tooltip = (char *)MELEE_AT(SC3_MB_STR_GOOD);
            ui_button_bar[b + 3].tooltip = (char *)MELEE_AT(SC3_MB_STR_AWESOME);
            break;
        case 2:
            ui_button_bar[b].tooltip = (char *)MELEE_AT(SC3_MB_STR_REMOTE);
            ui_button_bar[b + 1].tooltip = (char *)MELEE_AT(SC3_MB_STR_MODEM);
            ui_button_bar[b + 2].tooltip = (char *)MELEE_AT(SC3_MB_STR_NETWORK);
            ui_button_bar[b + 3].tooltip = (char *)MELEE_AT(SC3_MB_STR_SERIAL);
            break;
        }
    }
}

/* --- wip/menubarwip.c: 0x31050-0x311EF ---------------------------------- */
void melee_menubar_setup(void)
{
    unsigned short i;

    ui_button_count = SC3_MENUBAR_BUTTONS;
    for (i = 0; i < SC3_MENUBAR_BUTTONS; i++) {
        ui_button_bar[i].x = 0x259;
        ui_button_bar[i].w = 0x24;
        ui_button_bar[i].h = 0x24;
        ui_button_bar[i].label = (char *)MELEE_AT(SC3_MB_STR_BLANK);
        ui_button_bar[i].tooltip = (char *)MELEE_AT(SC3_MB_STR_BLANK);
        ui_button_bar[i].y = menubar_rows[i];
        ui_button_bar[i].color = 7;
        ui_button_bar[i].hi = 15;
        ui_button_bar[i].lo = 8;
        ui_button_bar[i].enabled = 1;
    }
    ui_button_bar[0].tooltip = (char *)MELEE_AT(SC3_MB_STR_P1_SELECT);
    ui_button_bar[5].tooltip = (char *)MELEE_AT(SC3_MB_STR_P2_SELECT);
    ui_button_bar[10].tooltip = (char *)MELEE_AT(SC3_MB_STR_FIGHT);
    ui_button_bar[11].tooltip =
        (char *)MELEE_AT(*melee_state_ptr() ? SC3_MB_STR_RESTART : SC3_MB_STR_QUIT);
    ui_button_bar[4].tooltip = (char *)MELEE_AT(SC3_MB_STR_SETUP_P1);
    ui_button_bar[9].tooltip = (char *)MELEE_AT(SC3_MB_STR_SETUP_P2);
    melee_player_labels_setup();
    if (((!*melee_side_value_ptr(0)
          && (player_input[0].kind == 1 || player_input[0].kind == 2 || player_input[0].kind == 3))
         || (!*melee_side_value_ptr(1)
             && (player_input[1].kind == 1 || player_input[1].kind == 2 || player_input[1].kind == 3)))
        && !interface_is_running())
        ui_button_bar[10].enabled = 0;
    ui_button_bar[4].enabled = *melee_fleet_ready_ptr();
    ui_button_bar[9].enabled =
        (char)(player_input[1].kind == 4 ? 0 : *melee_fleet_ready_ptr());
    ui_button_bar[3].enabled =
        (char)(player_input[1].kind != 3 || player_category[0] ? 1 : 0);
    ui_button_bar[8].enabled =
        (char)(player_input[0].kind != 3 || player_category[1] ? 1 : 0);
}

/* --- ../src/mchoice.c: 0x311F0-0x3169F ---------------------------------- */
char melee_player_choice_loop(unsigned short p, unsigned short sel, char draw)
{
    const unsigned short *rows = choice_rows;
    unsigned short k;
    char hit;

    hit = 0;
    for (k = 0; k < 3; k++) {
        if (draw)
            set_draw_origin(p ? 0x25A : 0x25A, rows[p * 3 + k]);
        switch (player_category[p]) {
        case 0:
            switch (k) {
            case 0:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_device_choice_ptr(p) == 1;
                if (draw)
                    draw_picture_id(*melee_device_choice_ptr(p) == 1 ? 0xE : 0x17);
                break;
            case 1:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_device_choice_ptr(p) == 2;
                if (draw)
                    draw_picture_id(*melee_device_choice_ptr(p) == 2 ? 0xF : 0x18);
                break;
            case 2:
                if (player_input[1 - p].kind == 3) {
                    if (draw)
                        draw_picture_id(0x20);
                } else {
                    if (sel == (p ? 5 : 0) + k + 1)
                        hit = *melee_device_choice_ptr(p) == 3;
                    if (draw)
                        draw_picture_id(*melee_device_choice_ptr(p) == 3 ? 0x10 : 0x19);
                }
                break;
            }
            break;
        case 1:
            switch (k) {
            case 0:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_skill_choice_ptr(p) == 5;
                if (draw)
                    draw_picture_id(*melee_skill_choice_ptr(p) == 5 ? 0x14 : 0x1D);
                break;
            case 1:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_skill_choice_ptr(p) == 6;
                if (draw)
                    draw_picture_id(*melee_skill_choice_ptr(p) == 6 ? 0x15 : 0x1E);
                break;
            case 2:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_skill_choice_ptr(p) == 7;
                if (draw)
                    draw_picture_id(*melee_skill_choice_ptr(p) == 7 ? 0x16 : 0x1F);
                break;
            }
            break;
        case 2:
            switch (k) {
            case 0:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_link_choice_ptr(p) == 2;
                if (draw)
                    draw_picture_id(*melee_link_choice_ptr(p) == 2 ? 0x13 : 0x1C);
                break;
            case 1:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_link_choice_ptr(p) == 3;
                if (draw)
                    draw_picture_id(*melee_link_choice_ptr(p) == 3 ? 0x11 : 0x1A);
                break;
            case 2:
                if (sel == (p ? 5 : 0) + k + 1)
                    hit = *melee_link_choice_ptr(p) == 1;
                if (draw)
                    draw_picture_id(*melee_link_choice_ptr(p) == 1 ? 0x12 : 0x1B);
                break;
            }
            break;
        }
    }
    if (draw)
        set_draw_origin(0, 0);
    return hit;
}

/* --- ../src/meleemnu.c: 0x316A0-0x316FF --------------------------------- */
char melee_player_submenu_draw(unsigned short p, unsigned short sel, unsigned char flag)
{
    push_draw_origin(0x25A, p ? 0xCC : 5);
    draw_picture_id(player_category_icon(p));
    pop_draw_origin();
    melee_player_labels_setup();
    return melee_player_choice_loop(p, sel, (char)flag);
}

/* --- ../src/mmenubar.c: 0x31700-0x31B0F --------------------------------- */
void melee_menubar_redraw(short sel)
{
    char buf[20];
    char depth, r;
    short i;
    int y, x;

    key_flush();
    depth = (char)get_draw_depth();     /* the port's accessor is a short */
    if (!depth)
        draw_begin();
    clear_screen(0);
    if (melee_link_active()) {
        ui_button_bar[0].enabled = 0;
        if (player_category[0]) {
            ui_button_bar[1].enabled = 0;
            ui_button_bar[2].enabled = 0;
            ui_button_bar[3].enabled = 0;
        }
    }
    if (interface_is_running()) {
        switch (player_input[0].kind) {
        case 1:
            player_input[0].button_state = (void *)player1_button_state;
            break;
        case 2:
            player_input[0].button_state = (void *)joy1_button_state;
            break;
        case 3:
            player_input[0].button_state = (void *)mouse_button_state;
            break;
        }
        ui_button_bar[0].enabled = 1;
        player_input[1].button_state = NULL;
        player_input[1].kind = *melee_p2_kind_ptr();
        player_category[1] = 1;
        ui_button_bar[5].enabled = 0;
        ui_button_bar[4].enabled = 0;
        ui_button_bar[9].enabled = 0;
        ui_button_bar[11].enabled = 0;
    }
    if (!*melee_menu_hidden_ptr()) {
        if (!*melee_state_ptr())
            game_melee_starfield_init();
        ui_tooltip_reset();
        set_clip_rect(0, 0, 0x255, 0x1DF);
        game_melee_draw_starfield(0x19);
        reset_clip_rect();
        if (!*melee_state_ptr()) {
            melee_device_ptr()[1] = -1;
            melee_device_ptr()[0] = -1;
        }
        set_draw_origin(0, 0);
        draw_picture_id(3);
        for (i = 0; i < ui_button_count; i++)
            ui_widget_draw(i, (short)(ui_button_bar[i].enabled ? (i != sel ? 0x1E : 0xC) : 0x4C));
        if (!ui_button_bar[10].enabled) {
            push_draw_origin(ui_button_bar[10].x + 1, ui_button_bar[10].y + 1);
            draw_picture_id(0x25);
            pop_draw_origin();
        }
        if (!ui_button_bar[4].enabled) {
            push_draw_origin(ui_button_bar[4].x + 1, ui_button_bar[4].y + 1);
            draw_picture_id(0x27);
            pop_draw_origin();
        }
        if (!ui_button_bar[9].enabled) {
            push_draw_origin(ui_button_bar[9].x + 1, ui_button_bar[9].y + 1);
            draw_picture_id(0x29);
            pop_draw_origin();
        }
        melee_player_submenu_draw(0, 0, 1);
        melee_player_submenu_draw(1, 0, 1);
        load_font(2);
        set_text_outline_color(-1);
        set_text_colors(ui_button_bar[4].enabled ? 0xC : 7,
                        (ui_button_bar[4].enabled != 0) - 1);
        sprintf(buf, (char *)MELEE_AT(SC3_MB_STR_SCORE), melee_score_ptr()[0]);
        set_text_pos(ui_button_bar[4].x + 0x22 - text_width((unsigned char *)buf),
                     ui_button_bar[4].y + 0x1C);
        if (ui_button_bar[4].enabled) {
            set_color(0);
            fill_rect(2, ui_button_bar[4].x + 0x10, ui_button_bar[4].y + 0x1A,
                      ui_button_bar[4].x + 0x21, ui_button_bar[4].y + 0x21);
        }
        draw_text((unsigned char *)buf);
        set_text_colors(ui_button_bar[9].enabled ? 0xA : 7,
                        ui_button_bar[9].enabled ? 0 : -1);
        sprintf(buf, (char *)MELEE_AT(SC3_MB_STR_SCORE), melee_score_ptr()[1]);
        set_text_pos(ui_button_bar[9].x + 0x22 - text_width((unsigned char *)buf),
                     ui_button_bar[9].y + 0x1C);
        if (ui_button_bar[9].enabled) {
            set_color(0);
            fill_rect(2, ui_button_bar[9].x + 0x10, ui_button_bar[9].y + 0x1A,
                      ui_button_bar[9].x + 0x21, ui_button_bar[9].y + 0x21);
        }
        draw_text((unsigned char *)buf);
        r = interface_is_running();
        x = ui_button_bar[11].x + 1;
        y = ui_button_bar[11].y + 1;
        if (r) {
            push_draw_origin(x, y);
            draw_picture_id(0x2B);
            pop_draw_origin();
        } else if (*melee_state_ptr()) {
            push_draw_origin(x, y);
            draw_picture_id(0x2A);
            pop_draw_origin();
        }
        if (!*melee_state_ptr())
            game_melee_starfield_free();
        clear_palette();
        draw_end();
        commit_palette();
    } else {
        draw_end();
    }
    if (depth)
        draw_begin();
}
