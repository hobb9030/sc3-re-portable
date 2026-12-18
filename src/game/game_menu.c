/* The game's own menu (interface mode 6) - see game_menu.h. */
#include "game_menu.h"

#include "game_clock.h"
#include "game_draw.h"
#include "game_hooks.h"
#include "game_volume.h"  /* ui_volume_control: the F5 panel */
#include "game_iface.h"
#include "game_piccache.h"
#include "game_savedlg.h"   /* save_game_dialog / load_game_dialog */
#include "game_sprite.h"
#include "game_video.h"
#include "game_widget.h"

/* 0x0AEF84 / 0x0AEF88 / 0x0A10BC / 0x0A10D4 in the image.  The two strings are
 * the question of the exit confirmation and its title; they are pointers into
 * the image's data object and are handed to `ui_confirm_yes_no` of the save/load
 * dialogs (game_savedlg.h). */
static char menu_return_mode;               /* 0x0AEF84 */
static const struct widget1 *menu_buttons;  /* 0x0AEF88 */
static const unsigned char *exit_prompt;    /* 0x0A10D4 */
static const unsigned char *exit_title;     /* 0x0A10BC */

#define SC3_MENU_RETURN_MODE_VA  0x000AEF84u
#define SC3_MENU_EXIT_TITLE_VA   0x000A10BCu
#define SC3_MENU_EXIT_PROMPT_VA  0x000A10D4u

int menu_init_world(const sc3_data *data)
{
    char *ret = (char *)sc3_data_at_n(data, SC3_MENU_RETURN_MODE_VA, 1);

    menu_buttons = (const struct widget1 *)sc3_data_at_n(
        data, SC3_MENU_BUTTONS_VA, SC3_MENU_BUTTONS * 0x1E);
    exit_title = (const unsigned char *)sc3_data_at(data, SC3_MENU_EXIT_TITLE_VA);
    exit_prompt = (const unsigned char *)sc3_data_at(data, SC3_MENU_EXIT_PROMPT_VA);
    if (ret != NULL)
        *ret = 0;
    menu_return_mode = 0;
    return (menu_buttons != NULL && ret != NULL) ? 0 : -1;
}

int menu_world_ready(void)
{
    return menu_buttons != NULL;
}

char interface_menu_return_mode(void)
{
    return menu_return_mode;
}

/* 0x16060: the exit confirmation.  The box itself is the save/load dialogs'
 * `ui_confirm_yes_no` (savedlg 0x171B0, game_savedlg.c); with no player to ask it
 * answers "yes", which is what keeps Quit and the mode-6 Escape working. */
char confirm_exit_adventure(void)
{
    return ui_confirm_yes_no((unsigned char *)exit_prompt, (unsigned char *)exit_title);
}

/* 0x16090: the panel - the fullscreen depth goes up, the panel's picture and
 * its fill are drawn, the five buttons are added (Load greyed out when no game
 * was ever saved) and the mode the menu came from is remembered. */
void interface_menu_open(void)
{
    draw_begin();
    interface_enter_fullscreen(0);
    draw_sprite(get_cached_picture(0xDC0020u, 1));
    set_color(0x1A);
    fill_rect(2, 0x259, 0xFB, 0x27C, 0x11E);
    if (menu_buttons != NULL)
        widget1_add_n((struct widget1 *)menu_buttons, SC3_MENU_BUTTONS);
    widget1_set_flags(1, 2, !any_save_file_exists());
    gui_draw_all();
    draw_end();
    menu_return_mode = interface_get_pending_mode();
    clock_pause();
}

/* 0x16100 */
void interface_menu_close(void)
{
    gui_shutdown();
    interface_leave_fullscreen();
    clock_resume();
}

/* 0x16180: the events of mode 6.  Esc asks whether to leave the game, the
 * right button goes back to the screen the menu came from, and the five buttons
 * are Save (0), Load (1), Volume (2), Back (3) and Quit (4). */
void interface_menu_handler(struct ui_event *e)
{
    if (e == NULL)
        return;
    switch (e->type) {
    case SC3_EV_ENTER_VIEW:
        interface_menu_open();
        break;
    case SC3_EV_LEAVE_VIEW:
        interface_menu_close();
        break;
    case UI_EVENT_KEY:
        if (e->key == 0x1B && confirm_exit_adventure())
            interface_stop();
        break;
    case UI_EVENT_BUTTON_DOWN:
        if (e->key == 2)
            interface_set_mode(menu_return_mode);
        break;
    case SC3_EV_WIDGET:
        if (e->key != 3)
            break;
        switch (e->f8) {
        case 3:
            interface_set_mode(menu_return_mode);
            gui_hover_reset();
            break;
        case 0:
            draw_end();
            save_game_dialog();
            draw_begin();
            widget1_set_flags(1, 2, !any_save_file_exists());
            gui_hover_reset();
            break;
        case 1:
            draw_end();
            interface_set_pending_mode(menu_return_mode);
            if (load_game_dialog())
                interface_set_mode((unsigned char)interface_get_pending_mode());
            draw_begin();
            gui_hover_reset();
            break;
        case 2:
            draw_end();
            ui_volume_control();
            draw_begin();
            gui_hover_reset();
            break;
        case 4:
            if (confirm_exit_adventure())
                interface_stop();
            gui_hover_reset();
            break;
        default:
            gui_hover_reset();
            break;
        }
        break;
    default:
        break;
    }
}
