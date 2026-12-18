/* The volume control panel (F5, and the mode-6 menu's Volume entry) - see
 * game_volume.h.
 *
 * The bodies are `../src/wip/uivolwip.c:199-375` (`ui_volume_control`, 0x16400,
 * a rewrite-round draft: 36 lines by shape, equivalent under `equiv.py`, the only
 * remaining differences register-level) and `../src/wip/upanwip.c:37-47`
 * (`ui_draw_slider`, 0x16330, which that draft's header calls byte-for-byte).
 * `../src` has neither body - `src/upanel.c` stops at 0x1632F - so the port says
 * so here and keeps the drafts' shape.
 *
 * The data is the image's own: `volume_items` at 0x0AF040 (six records of
 * `{char *label; char on; unsigned char vol}`, `src/names.csv:979`) and the five
 * strings at 0x0A1110 (the title), 0x0A1120/24/28 ("On", "Off", the empty field
 * of the two buttons) and 0x0A112C (the "%s %s" the rows are drawn with).  The
 * original *writes back* into `volume_items` - the panel's state lives there -
 * so the port reads and writes the image's bytes rather than keeping a copy.
 */
#include "game_volume.h"

#include "game_audio.h"
#include "game_dialog.h"     /* dialog_text_mode_get/set */
#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"      /* save_screenshot_pcx */
#include "game_iface.h"      /* interface_enter_fullscreen / leave */
#include "game_input.h"
#include "game_sprite.h"
#include "game_uishade.h"

#include <stdio.h>
#include <string.h>

#define VOLUME_ITEMS_VA   0x000AF040u
#define VOLUME_COUNT      6
#define VOL_ROWS          VOLUME_COUNT

/* The image's strings, resolved once the image is bound. */
#define VOLUME_TITLE_VA   0x000A1110u    /* "Volume Control"        */
#define VOLUME_ON_VA      0x000A1120u    /* "On"                    */
#define VOLUME_OFF_VA     0x000A1124u    /* "Off"                   */
#define VOLUME_BLANK_VA   0x000A1128u    /* "" (the two buttons)    */
#define VOLUME_FORMAT_VA  0x000A112Cu    /* "%s %s"                 */

/* The record is 6 bytes in the image: a host pointer, the on/off byte and the
 * volume, packed - `SC3_PACK_PUSH` is what makes the stride 6 (SOURCE.md's rule:
 * a struct that views an image record goes inside the packing). */
SC3_PACK_PUSH
struct volume_item {
    char *label;
    char on;
    unsigned char vol;
};
SC3_PACK_POP

static const sc3_data *vol_data;

static struct volume_item *vol_items(void)
{
    return (struct volume_item *)sc3_data_at(vol_data, VOLUME_ITEMS_VA);
}

/* An image string: it is a virtual address in the data object, never a host
 * pointer (the same rule the GUI's tips follow). */
static char *vol_str(uint32_t va)
{
    return (char *)sc3_data_at(vol_data, va);
}

/* A row's label is stored the same way - a VA - so it goes through `vol_str`.
 * (The draft could use the field directly because a DOS build's pointer *is* the
 * address; here the image is a host buffer somewhere else entirely.) */
static char *vol_item_label(const struct volume_item *it)
{
    return vol_str((uint32_t)(uintptr_t)it->label);
}

int volume_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    if (sc3_data_at(data, VOLUME_ITEMS_VA) == NULL
            || sc3_data_at(data, VOLUME_TITLE_VA) == NULL
            || sc3_data_at(data, VOLUME_FORMAT_VA) == NULL)
        return -1;
    vol_data = data;
    return 0;
}

int volume_item_count(void)
{
    return VOLUME_COUNT;
}

/* For the tests: the panel's state is the image's bytes, so they can read the
 * table back after driving the screen. */
int volume_item_on(int i)
{
    const struct volume_item *it = vol_items();

    if (it == NULL || i < 0 || i >= VOLUME_COUNT)
        return -1;
    return it[i].on ? 1 : 0;
}

int volume_item_volume(int i)
{
    const struct volume_item *it = vol_items();

    if (it == NULL || i < 0 || i >= VOLUME_COUNT)
        return -1;
    return (int)it[i].vol;
}

char *volume_item_label(int i)
{
    const struct volume_item *it = vol_items();

    if (it == NULL || i < 0 || i >= VOLUME_COUNT)
        return NULL;
    return vol_item_label(&it[i]);
}

/* --- ../src/wip/upanwip.c:37-47, ui_draw_slider (0x16330) ----------------- */
void ui_draw_slider(short x1, short y1, short x2, short y2, char active,
                    unsigned char value)
{
    set_color(0xF);
    draw_line(x1, y1, x1, y2);
    draw_line(x2, y1, x2, y2);
    set_color(0);
    fill_rect_engine(x1 + 1, y1, x2 - 1, y2, 2);
    set_color((short)(active ? 4 : 0x12));
    fill_rect_engine(x1 + 1, y1, (short)((x2 - x1 - 2) * value / 127 + (x1 + 1)), y2, 2);
}

/* --- ../src/wip/uivolwip.c:199-375, ui_volume_control (0x16400) ----------- */
void ui_volume_control(void)
{
    struct sprite back;
    unsigned char vol[3];
    char buf[0x50];
    char voice;
    char music;
    char sound;
    char text;
    struct volume_item *items;
    struct ui_event e;
    short y;
    int sel;
    int i;
    int key;
    int n;
    unsigned char v;

    items = vol_items();
    if (items == NULL)
        return;
    draw_begin();
    interface_enter_fullscreen(0);
    draw_end();
    load_font(1);
    items[0].on = music = music_enabled();
    items[1].on = sound = sound_enabled();
    items[2].on = voice = voice_enabled();
    items[3].on = text = dialog_text_mode_get();
    items[0].vol = vol[0] = music_volume();
    items[1].vol = vol[1] = sound_volume();
    items[2].vol = vol[2] = voice_volume();
    ui_draw_panel_title(vol_str(VOLUME_TITLE_VA));
    back = sprite_init();
    capture_rect(&back, 0xD2, 0x78, 0x1AD, 0x117);
    sel = 0;
    memset(&e, 0, sizeof(e));
    do {
        draw_begin();
        draw_sprite(&back);
        y = 0x78;
        for (i = 0; i < VOL_ROWS; i++) {
            sprintf(buf, vol_str(VOLUME_FORMAT_VA), vol_item_label(&items[i]),
                    i < 4 ? (items[i].on ? vol_str(VOLUME_ON_VA) : vol_str(VOLUME_OFF_VA))
                          : vol_str(VOLUME_BLANK_VA));
            draw_text_shadowed((short)((i != sel) + 0xE), 0xD2, y, (unsigned char *)buf);
            if (i < 3)
                ui_draw_slider(0x122, (short)(y + 1), 0x1A3, (short)(y + cursor_h - 1),
                               items[i].on, items[i].vol);
            y = (short)(y + cursor_h * 2);
        }
        draw_end();
        ui_get_event(0xF, &e);
        key = 0;
        switch (e.type) {
        case UI_EVENT_KEY:
            key = e.key;
            break;
        case UI_EVENT_MOVED:
            if (sub_015ae0(e.pos, 0xD2, 0x78, 0x1AD, 0x117))
                sel = (e.pos.y + cursor_half_h - 0x78) / (cursor_h * 2);
            else
                sel = -1;
            break;
        case UI_EVENT_BUTTON_DOWN:
            if (sel >= 0 && sel < 3 && e.pos.x >= 0x122) {
                if (items[sel].on) {
                    play_sfx(0xF23, 1, 0);
                    n = e.pos.x - 0x122;
                    if (n < 0)
                        n = 0;
                    if (n > 0x7F)
                        n = 0x7F;
                    v = (unsigned char)n;
                    switch (sel) {
                    case 0:
                        set_music_volume(items[sel].vol = v);
                        break;
                    case 1:
                        set_sound_volume(items[sel].vol = v);
                        break;
                    case 2:
                        set_voice_volume(items[sel].vol = v);
                        break;
                    default:
                        break;
                    }
                }
            } else if (sub_015ae0(e.pos, 0xD2, 0x78, 0x1AD, 0x117) && e.key == 1) {
                play_sfx(0xF22, 1, 0);
                key = 0xD;
            } else {
                play_sfx(0xF22, 1, 0);
                key = 0x1B;
            }
            break;
        default:
            break;
        }
        switch (key) {
        case 0x1FF:                         /* the screenshot key */
            save_screenshot_pcx();
            break;
        case 0x150:
            if (++sel >= VOL_ROWS)
                sel = 0;
            break;
        case 0x148:
            if (--sel < 0)
                sel = VOL_ROWS - 1;
            break;
        case 0x14B:                         /* left arrow: down by 13          */
            if (sel >= 0 && sel <= 2 && items[sel].on) {
                n = items[sel].vol - 13;
                if (n < 0)
                    n = 0;
                items[sel].vol = (unsigned char)n;
                switch (sel) {
                case 0:
                    set_music_volume(items[sel].vol);
                    break;
                case 1:
                    set_sound_volume(items[sel].vol);
                    break;
                case 2:
                    set_voice_volume(items[sel].vol);
                    break;
                default:
                    break;
                }
            }
            break;
        case 0x14D:                         /* right arrow: up by 13           */
            if (sel >= 0 && sel <= 2 && items[sel].on) {
                n = items[sel].vol + 13;
                if (n > 0x7F)
                    n = 0x7F;
                items[sel].vol = (unsigned char)n;
                switch (sel) {
                case 0:
                    set_music_volume(items[sel].vol);
                    break;
                case 1:
                    set_sound_volume(items[sel].vol);
                    break;
                case 2:
                    set_voice_volume(items[sel].vol);
                    break;
                default:
                    break;
                }
            }
            break;
        case 0xD:                           /* Enter: flip the row's switch     */
            switch (sel) {
            case 0:
                music_enable((char)!items[sel].on);
                items[sel].on = music_enabled();
                break;
            case 1:
                sound_enable((char)!items[sel].on);
                items[sel].on = sound_enabled();
                break;
            case 2:
                voice_enable((char)!items[sel].on);
                items[sel].on = voice_enabled();
                break;
            case 3:
                dialog_text_mode_set((char)!items[sel].on);
                items[sel].on = dialog_text_mode_get();
                break;
            default:
                break;
            }
            if (sel < 4) {
                key = 0;
                break;
            }
            if (sel == 4)                   /* OK: keep what was set           */
                break;
            /* the Cancel button falls through into Esc */
            /* FALLTHROUGH */
        case 0x1B:                          /* Esc: put back what it started with */
            music_enable(music);
            sound_enable(sound);
            voice_enable(voice);
            dialog_text_mode_set(text);
            set_music_volume(vol[0]);
            set_sound_volume(vol[1]);
            set_voice_volume(vol[2]);
            break;
        default:
            break;
        }
    } while (key != 0x1B && key != 0xD);
    ui_erase_panel_title();
    draw_sprite(&back);
    sprite_free(&back);
    interface_leave_fullscreen();
}
