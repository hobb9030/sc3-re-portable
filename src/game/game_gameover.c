/* The game-over screen - see game_gameover.h.
 *
 * The bodies are ../src/gameover.c's, byte for byte (the functions are small
 * and their callees are all ported): `game_over_message` indexes the image's
 * 22-entry table of *image addresses* - the port converts an entry with
 * `sc3_data_at` - `game_over_show` is the one-line fall-through, and
 * `game_over_screen` is the screen: the menu music, `fade_out_palette` (now in
 * game_video.c), picture 1, the pushed text context, the wait for any event
 * (`poll_event`, which answers 1 at once in a headless run - "no pump, no
 * wait"), and the interface stopped.
 */
#include "game_gameover.h"

#include "game_audio.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_iface.h"
#include "game_sprite.h"
#include "game_tctx.h"
#include "game_video.h"

#include <string.h>

/* The image's own data: the table of the texts (0xDBC24, char *[22]), the
 * "Something went wrong..." fallback (0xABBDC) and the "%s\n" format (0xABBF4). */
#define GAME_OVER_MESSAGES_VA   0x000DBC24u
#define GAME_OVER_MESSAGES      22
#define GAME_OVER_FALLBACK_VA   0x000ABBDCu
#define GAME_OVER_FORMAT_VA     0x000ABBF4u

static const sc3_data *go_data;

static char *go_str(uint32_t va)
{
    return (char *)sc3_data_at(go_data, va);
}

int game_over_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    go_data = data;
    if (sc3_data_at(data, GAME_OVER_MESSAGES_VA) == NULL ||
        sc3_data_at(data, GAME_OVER_FALLBACK_VA) == NULL ||
        sc3_data_at(data, GAME_OVER_FORMAT_VA) == NULL)
        return -1;
    return 0;
}

char *game_over_message(short n)
{
    const uint32_t *table;

    if (go_data == NULL)
        return "";
    if (n >= 0 && n < GAME_OVER_MESSAGES) {
        table = (const uint32_t *)sc3_data_at(go_data, GAME_OVER_MESSAGES_VA);
        return go_str(table[n]);
    }
    return go_str(GAME_OVER_FALLBACK_VA);
}

void game_over_show(short n)
{
    game_over_screen(game_over_message(n));
}

void game_over_screen(char *text)
{
    int ctx;

    melee_play_menu_music();
    draw_begin();
    fade_out_palette(palette_lut, 1);
    clear_screen(0);
    draw_end();
    draw_begin();
    set_draw_origin(0, 0);
    draw_picture_id(1);
    commit_palette();
    interface_enter_fullscreen(1);
    ctx = push_text_context(0x50, 0x78, 0x230, 0x140);
    text_context_select(ctx);
    set_text_context(ctx, 1, 0xF, -1);
    text_printf(go_str(GAME_OVER_FORMAT_VA), text);
    draw_end();
    while (!poll_event())
        ;
    pop_text_context(ctx);
    interface_leave_fullscreen();
    interface_stop();
}
