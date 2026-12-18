/* The credits screen - see game_credits.h.
 *
 * The bodies are ../src/halfspr.c's `sub_013df0` (a sprite at half size: every
 * other pixel and row) and `sub_013f60` (a colour faded in from black to
 * 0x3F), and ../src/wip/halfswip.c's `palette_set_black` (0x13FB0, a draft
 * whose 36-line listing was rewritten to the original's stack slots) and
 * `sub_013ff0` (the credits).  The port changes only the data access: the
 * table is read through `sc3_data_at`, and an entry's 4-byte field is a text's
 * image address for kinds 4/5 and a picture id for kinds 0-3.
 */
#include "game_credits.h"

#include "game_audio.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>
#include <string.h>

/* The image's own data (in the data object, 0x0A0000-0x11E000). */
#define CREDITS_TABLE_VA    0x000AE82Cu    /* 0x110 entries of 6 bytes        */
#define CREDITS_CORNERS_VA  0x000AE80Cu    /* int x, y [4]                    */
#define CREDITS_ENTRIES     0x110

/* ../src/mousedrw.c: the original's software cursor; the window's own cursor
 * presents instead, so this is the port's no-op (game_melee_ship.c). */
void present_screen_cursor(void);

SC3_PACK_PUSH
struct credit {                     /* 6 bytes, packed */
    unsigned short kind;            /* 0-3 a picture in a corner, 4 a title, 5 a line */
    uint32_t value;                 /* the picture id, or the text's image address */
};
SC3_PACK_POP

static const sc3_data *cr_data;

static char *cr_str(uint32_t va)
{
    return (char *)sc3_data_at(cr_data, va);
}

static struct credit *cr_table(void)
{
    return (struct credit *)sc3_data_at(cr_data, CREDITS_TABLE_VA);
}

static int *cr_corners(void)
{
    return (int *)sc3_data_at(cr_data, CREDITS_CORNERS_VA);
}

int credits_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    cr_data = data;
    if (sc3_data_at(data, CREDITS_TABLE_VA) == NULL ||
        sc3_data_at(data, CREDITS_CORNERS_VA) == NULL)
        return -1;
    return 0;
}

/* --- ../src/halfspr.c: sub_013df0, a sprite at half size ----------------- */
static int sub_013df0(struct sprite *s, short x, short y)
{
    struct surface *f;
    short y1;
    unsigned char *dst;
    short x1;
    short i;
    short w;
    short x2;
    short h;
    short y2;
    unsigned char *src;

    if (s == NULL || s->magic != SPRITE_MAGIC)
        return -999;
    if (!s->used)
        return -999;
    f = next_sprite_frame(s);
    if (!f->w || !f->h)
        return -999;
    if (f->packed) {
        f = decompress_surface(f, 0);
        if (f == NULL)
            return -999;
    }
    src = *f->pixels;
    dst = get_pixel_addr(x, y);
    x1 = (short)(f->x + draw_x);
    y1 = (short)(f->y + draw_y);
    x2 = (short)(x1 + f->w - 1);
    y2 = (short)(y1 + f->h - 1);
    w = (short)((x2 - x1 + 1) / 2);
    h = (short)((y2 - y1 + 1) / 2);
    while (h-- > 0) {
        for (i = 0; i < w; i++) {
            *dst++ = *src;
            src += 2;
        }
        dst += screen_pitch - w;
        src += (x2 - x1 + 2) & ~1;
    }
    mark_dirty_rows((short)(y + y1), (short)(y + y2));
    return 0;
}

/* --- ../src/halfspr.c: sub_013f60, a colour faded in from black ---------- */
static void sub_013f60(char slow, int n)
{
    unsigned char rgb[3];
    int i;

    for (i = 0; i < 0x40; i += 2) {
        rgb[0] = (unsigned char)i;
        rgb[1] = (unsigned char)i;
        rgb[2] = (unsigned char)i;
        delay_ticks(slow ? 0x1E : 0x14);
        set_palette_range(rgb, n, n);
        /* PORT-ONLY: the original's `set_palette_range` is the DAC write, so each
         * of these 32 steps is on the screen by itself; the port's LUT is presented
         * with the next frame and nothing here draws one, so without the commit the
         * line appeared at once instead of fading in (and the same for
         * `palette_set_black` below, which fades it back out). */
        commit_palette();
    }
}

/* --- 0x13FB0: palette_set_black ----------------------------------------- */
static void palette_set_black(int n)
{
    unsigned char rgb[3];

    rgb[0] = 0;
    rgb[1] = 0;
    rgb[2] = 0;
    set_palette_range(rgb, n, n);
    commit_palette();                   /* PORT-ONLY: the DAC step, see above */
}

/* --- ../src/wip/halfswip.c: sub_013ff0, the credits --------------------- */
void credits_screen(char slow)
{
    struct sprite spr;
    struct credit *cr;
    unsigned i, j;
    int y = 0, x = 0, lines = 0, maxw = 0, w = 0, x2 = 0, w2 = 0;
    short sfx;
    char *p;

    if (cr_data == NULL)
        return;
    cr = cr_table();
    poll_input_event();
    mouse_wait_release();
    hide_mouse_cursor();
    set_palette_filter_hook(0);
    reset_palette_lut();
    clear_screen(0);
    present_screen_cursor();
    sfx_stop(-1);
    music_set_sequence_volume(-2, 0, 2000);
    delay_ticks(2000);
    music_play_with_trigger(6, 0);
    spr = sprite_init();
    sfx = 0;
    load_font(1);
    y = 0;
    for (i = 0; i < CREDITS_ENTRIES && !poll_event(); i++) {
        switch (cr[i].kind) {
        case 0:
        case 1:
        case 2:
        case 3:
            if (sfx)
                while (sfx_is_playing(sfx) && !poll_event())
                    ;
            sfx = 0;
            if (slow) {
                switch (cr[i].value) {
                case 0x3200011:
                    sfx = 0xF0C;
                    break;
                case 0x3200029:
                    sfx = 0xF0D;
                    break;
                case 0x320000C:
                    sfx = 0xF0E;
                    break;
                case 0x3200002:
                    sfx = 0xF0F;
                    break;
                }
            }
            lines = 0;
            maxw = 0;
            for (j = i + 1; j < CREDITS_ENTRIES; j++) {
                w = 0;
                switch (cr[j].kind) {
                case 4:
                    lines += 2;
                    w = text_width((unsigned char *)cr_str(cr[j].value));
                    break;
                case 5:
                    lines++;
                    w = text_width((unsigned char *)cr_str(cr[j].value)) + 0x10;
                    if (strchr(cr_str(cr[j].value), ':')) {
                        w += 0x14;
                        if (w > 0x13F)
                            w = 0x13F;
                    }
                    break;
                default:
                    j = CREDITS_ENTRIES;
                    break;
                }
                if (w > maxw)
                    maxw = w;
            }
            if (y > 0) {
                present_screen_cursor();
                delay_ticks(2000);
                fade_out_palette(palette_lut, 1);
                clear_screen(0);
                present_screen_cursor();
            }
            if (poll_event())
                break;
            x = (0x27F - maxw) / 2;
            y = (0x1DF - cursor_h * lines) / 2;
            read_picture_header(0x3200000);
            load_sprite(&spr, (unsigned)cr[i].value);
            sub_013df0(&spr, (short)cr_corners()[(short)cr[i].kind * 2],
                       (short)cr_corners()[(short)cr[i].kind * 2 + 1]);
            sprite_free(&spr);
            commit_palette();
            present_screen_cursor();
            if (sfx)
                play_sfx(sfx, 1, 0);
            break;
        case 4:
            y += cursor_h;
            palette_set_black(0xFF);
            set_text_colors(0xFF, -1);
            set_text_pos(x, y);
            draw_text((unsigned char *)cr_str(cr[i].value));
            present_screen_cursor();
            sub_013f60(slow, 0xFF);
            set_text_colors(0xF, -1);
            set_text_pos(x, y);
            draw_text((unsigned char *)cr_str(cr[i].value));
            y += cursor_h;
            present_screen_cursor();
            break;
        case 5: {
            char *text = cr_str(cr[i].value);

            palette_set_black(0xFF);
            p = strchr(text, ':');
            x2 = x + 0x10;
            if (p != NULL) {
                *p++ = 0;
                w2 = 0x27F - text_width((unsigned char *)p) - 0x32;
                set_text_colors(0xFF, -1);
                set_text_pos(x2, y);
                draw_text((unsigned char *)text);
                set_text_pos(w2, y);
                draw_text((unsigned char *)p);
                present_screen_cursor();
                sub_013f60(slow, 0xFF);
                set_text_colors(0xF, -1);
                set_text_pos(x2, y);
                draw_text((unsigned char *)text);
                set_text_pos(w2, y);
                draw_text((unsigned char *)p--);
                present_screen_cursor();
                *p = ':';
            } else {
                set_text_colors(0xFF, -1);
                set_text_pos(x2, y);
                draw_text((unsigned char *)text);
                present_screen_cursor();
                sub_013f60(slow, 0xFF);
                set_text_colors(0xF, -1);
                set_text_pos(x2, y);
                draw_text((unsigned char *)text);
                present_screen_cursor();
            }
            y += cursor_h;
            break;
        }
        }
    }
    sfx_stop(-2);
    music_set_sequence_volume(-2, 0, 4000);
    delay_ticks(1000);
    fade_out_palette(palette_lut, 1);
    clear_screen(0);
    present_screen_cursor();
    delay_ticks(3000);
    melee_play_menu_music();
    set_cursor_arrow();
    poll_input_event();
}
