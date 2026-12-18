/* The save and load dialogs - see game_savedlg.h. */
#include "game_savedlg.h"

#include "game_draw.h"
#include "game_files.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_saveload.h"
#include "game_sprite.h"
#include "game_uishade.h"
#include "game_video.h"
#include "game_widget.h"    /* clock_format */

#include "sc3/sc3_path.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The image's strings, byte for byte (the self test compares them with
 * SC3_SD_STR_* - PORTING.md rule 3). */
static const char sd_str_empty[] = "";
static const char sd_str_new[] = "[New Save File]";
static const char sd_str_save_title[] = "Save Game";
static const char sd_str_space[] = " ";
static const char sd_str_overwrite[] = "Overwrite previous saved game?";
static const char sd_str_load_title[] = "Load Game";
static const char sd_str_load_ask[] = "Load game:";
static const char sd_str_yesno[] = "[Y/N]";

/* The original's globals of the subsystem: the directory (LEGEND.INI's SAVEDIR,
 * empty in the port until set_save_dir says otherwise), the 0x50-byte header the
 * list's names come from, the row the name editor works on, and the two sprites
 * the titled dialog saves the screen in. */
static char sd_dir[SC3_PATH_MAX];
static char sd_name_buf[SC3_PATH_MAX];
static char sd_pattern_buf[SC3_PATH_MAX];
static struct sprite sd_title_save;
static struct sprite sd_screen_save;
static int sd_list_sel_y;
static int sd_ask;
static int sd_active;                   /* a dialog is on the screen (port-only) */

void save_dialog_reset(void)
{
    sd_dir[0] = '\0';
    sd_ask = 0;
    sd_active = 0;
    sd_name_buf[0] = '\0';
    sd_pattern_buf[0] = '\0';
    sd_list_sel_y = 0;
    memset(&sd_title_save, 0, sizeof(sd_title_save));
    memset(&sd_screen_save, 0, sizeof(sd_screen_save));
}

int save_dialog_active(void)
{
    return sd_active;
}

void set_save_dir(char *dir)
{
    snprintf(sd_dir, sizeof(sd_dir), "%s", (dir != NULL) ? dir : "");
}

void save_dialog_set_ask(int ask)
{
    sd_ask = ask ? 1 : 0;
}

int save_dialog_ask(void)
{
    return sd_ask;
}

const char *save_dir_name(void)
{
    return sd_dir;
}

/* The directory the list is taken from: the one set_save_dir named, or the game's
 * own (where `RESTART.DAT` and a new save live) when it is empty. */
static const char *sd_list_dir(void)
{
    const char *dir;

    if (sd_dir[0] != '\0')
        return sd_dir;
    dir = game_files_game_dir();
    if (dir != NULL && dir[0] != '\0')
        return dir;
    return ".";
}

/* 0x173C0: the search pattern of the list.  The original builds it into a
 * 16-byte buffer with `sprintf` (so a long directory overflows it); the port
 * keeps the output and clamps. */
char *save_file_find_first(void)
{
    snprintf(sd_pattern_buf, sizeof(sd_pattern_buf), "%s*.SAV", sd_dir);
    return sd_pattern_buf;
}

/* 0x17400: the name of save file n.  The original's guard is `n < 0 && n > 999`
 * - an `&&` that is never true, so every n builds a name; the port keeps it. */
char *save_file_name(int n)
{
    if (n < 0 && n > 999)
        return (char *)sd_str_empty;
    snprintf(sd_name_buf, sizeof(sd_name_buf), "%s%03d.SAV", sd_dir, n);
    return sd_name_buf;
}

/* --- savedlg.c: 0x17170 -------------------------------------------------- */
int ui_draw_centered_text(int y, unsigned char *s)
{
    draw_text_shadowed(0xF, (0x27F - text_width(s)) / 2, y, s);
    return y + cursor_h;
}

/* --- savedlg3.c: 0x175C0 / 0x17680 --------------------------------------- */
void ui_draw_titled_dialog(unsigned char *title)
{
    int w;

    load_font(1);
    w = text_width(title) + 0x3D;
    sd_title_save = sprite_init();
    capture_rect(&sd_title_save, 0x3C, 0x1E, w, cursor_h + 0x1E);
    draw_text_shadowed(0xF, 0x3C, 0x1E, title);
    sd_screen_save = sprite_init();
    capture_rect(&sd_screen_save, 0, 0, 0x27F, 0x1DF);
}

void ui_erase_titled_dialog(void)
{
    draw_sprite(&sd_screen_save);
    sprite_free(&sd_screen_save);
    draw_sprite(&sd_title_save);
    sprite_free(&sd_title_save);
}

/* --- savedlg4.c: 0x17C30 .. 0x17F5F -------------------------------------- */
void free_save_file_list(struct save_entry *list)
{
    unsigned k;

    if (list != NULL) {
        k = 0;
        do {
            if (list[k].name != NULL)
                free(list[k].name);
        } while (++k < SC3_SD_ENTRIES);
        free(list);
    }
}

/* `set_save_dir(save_dir_name)` of ../src/savedlg4.c:24, 37 and 68: the save
 * dialogs and this test start by pointing the directory back at the game's
 * saves, because the HyperMelee fleet dialogs point it at "FLEET" and leave it
 * there (../src/mfltdlg.c).  The port's "the game's saves" is the empty name
 * (`sd_list_dir`: the game directory).  The port lacked the three calls, so
 * after the fleet editor the campaign's Save and Load listed - and wrote - the
 * fleet files. */
static void sd_use_game_saves(void)
{
    set_save_dir((char *)"");
}

/* 0x17C80: is there a save file in the directory? */
char any_save_file_exists(void)
{
    sc3_find f;
    int ok;

    sd_use_game_saves();
    ok = sc3_path_find_first(sd_list_dir(), "*.SAV", &f) == 0;
    sc3_path_find_close(&f);
    return (char)ok;
}

/* 0x17D00: the Save Game menu.  A list of the directory's saves with "[New Save
 * File]" first; picking the first one names the save after the game clock, any
 * other asks before overwriting, and then the name editor has the last word.
 * `save_header` is what the save's own HEADER chunk writes. */
static void save_game_dialog_body(void)
{
    struct save_entry *list;
    int sel;

    if (!sd_ask) {
        hook_ui_events++;               /* no player: cancel, as the stand-in did */
        return;
    }
    draw_begin();
    interface_enter_fullscreen(0);
    ui_draw_titled_dialog((unsigned char *)sd_str_save_title);
    draw_end();
    sd_use_game_saves();
    list = enum_save_files(1, SC3_SAVE_HEADER_SIZE);
    if (list == NULL) {
        ui_erase_titled_dialog();
        interface_leave_fullscreen();
        return;
    }
    sel = ui_select_from_list(list);
    if (sel >= 0) {
        save_header = (char *)malloc(SC3_SAVE_HEADER_SIZE);
        if (save_header != NULL) {
            memset(save_header, 0, SC3_SAVE_HEADER_SIZE);
            if (sel == 0) {
                /* `strcpy`+`strcat` into 0x50 bytes in the original; the clock
                 * is "Day %d, %03d:%02d", so it always fits, but the copy is
                 * clamped here all the same */
                snprintf(save_header, SC3_SAVE_HEADER_SIZE, "%s%s", clock_format(),
                         sd_str_space);
            } else {
                snprintf(save_header, SC3_SAVE_HEADER_SIZE, "%s", list[sel].name);
            }
        }
        if (sel == 0 || ui_confirm_yes_no((unsigned char *)sd_str_overwrite, (unsigned char *)save_header))
            if (ui_input_name_dialog(save_header, SC3_SAVE_HEADER_SIZE))
                save_game(save_file_name(list[sel].n));
        free(save_header);
        save_header = NULL;
    }
    free_save_file_list(list);
    ui_erase_titled_dialog();
    interface_leave_fullscreen();
}

/* The port's wrappers: a dialog's own event loop is the only moment a frame pump
 * should play the list instead of the game (`save_dialog_active`). */
void save_game_dialog(void)
{
    sd_active++;
    save_game_dialog_body();
    sd_active--;
}

/* 0x17E30: the Load Game menu.  The list has no "[New Save File]" entry, so an
 * empty directory has nothing to pick and Esc is the only way out. */
static char load_game_dialog_body(void)
{
    struct save_entry *list;
    int sel;

    if (!sd_ask) {
        hook_ui_events++;               /* no player: "no game was loaded" */
        return 0;
    }
    draw_begin();
    interface_enter_fullscreen(0);
    ui_draw_titled_dialog((unsigned char *)sd_str_load_title);
    draw_end();
    sd_use_game_saves();
    list = enum_save_files(0, SC3_SAVE_HEADER_SIZE);
    if (list == NULL) {
        ui_erase_titled_dialog();
        interface_leave_fullscreen();
        return 0;
    }
    sel = ui_select_from_list(list);
    ui_erase_titled_dialog();
    if (sel >= 0) {
        save_header = (char *)malloc(SC3_SAVE_HEADER_SIZE);
        if (save_header == NULL) {
            free_save_file_list(list);
            interface_leave_fullscreen();
            return 0;
        }
        memset(save_header, 0, SC3_SAVE_HEADER_SIZE);
        snprintf(save_header, SC3_SAVE_HEADER_SIZE, "%s", list[sel].name);
        if (ui_confirm_yes_no((unsigned char *)sd_str_load_ask, (unsigned char *)save_header)) {
            /* PORT-ONLY: the load's own answer.  The original's body ignores it and
             * the menu then enters the loop on whatever `load_game` left behind -
             * a file whose shape does not match (a state save without the dialog's
             * name header, a truncated file) used to hang the loader's sentinel
             * loops or enter a half-built world.  "It answered no" is the honest
             * sixth answer of this dialog: nothing was loaded. */
            if (!load_game(save_file_name(list[sel].n)))
                sel = -1;
        } else
            sel = -1;
        free(save_header);
        save_header = NULL;
    }
    free_save_file_list(list);
    interface_leave_fullscreen();
    return (char)(sel >= 0);
}

char load_game_dialog(void)
{
    char loaded;

    sd_active++;
    loaded = load_game_dialog_body();
    sd_active--;
    return loaded;
}

/* --- wip/savdlwip.c: 0x171B0 .. 0x17A40 ---------------------------------- */

/* 0x171B0: "Overwrite previous saved game?" and the like.  The box is drawn over
 * a saved copy of the screen, the mouse picks Y or N (or the keyboard does) and
 * the copy is put back. */
char ui_confirm_yes_no(unsigned char *text, unsigned char *title)
{
    struct sprite save;
    struct ui_event ev;
    int sel;
    char depth;
    int y;
    int key;

    if (!sd_ask) {
        /* a run with no player: the port's stand-in answer, which keeps Quit
         * and the interface's Escape working */
        hook_ui_events++;
        return 1;
    }
    push_draw_origin(0, 0);
    load_font(1);
    depth = (char)get_draw_depth();
    if (!depth)
        draw_begin();
    replace_color_rect(0x3C, 0x3C, 0x21A, 0x17D, 0xF, 8);
    save = sprite_init();
    capture_rect(&save, 0, 0x78, 0x27F, cursor_h * 3 + 0x78);
    y = ui_draw_centered_text(0x78, text);
    y = ui_draw_centered_text(y, title);
    ui_draw_centered_text(y, (unsigned char *)sd_str_yesno);
    draw_end();
    mouse_warp(0x13F, (short)(cursor_half_h + y));
    sel = -1;
    key = 0;
    memset(&ev, 0, sizeof(ev));
    do {
        ui_get_event(0xF, &ev);
        switch (ev.type) {
        case 2:
            draw_begin();
            replace_color_rect(0, y, 0x280, cursor_h, 0xE, 0xF);
            if (ev.pos.y >= y && ev.pos.y <= y + cursor_h) {
                sel = ev.pos.x >= 0x140;
                replace_color_rect(ev.pos.x < 0x140 ? 0x136 : 0x142, y, 7, cursor_h, 0xF, 0xE);
            } else {
                sel = -1;
            }
            draw_end();
            break;
        case 4:
            if (sel == 0)
                key = 'Y';
            else if (sel == 1)
                key = 'N';
            break;
        case 1:
            key = (int)toupper(ev.key);
            break;
        default:
            break;
        }
    } while (key != 'Y' && key != 'N');
    play_sfx(0xF22, 1, NULL);
    draw_sprite(&save);
    sprite_free(&save);
    pop_draw_origin();
    if (depth)
        draw_begin();
    return (char)(key == 'Y');
}

/* 0x17430: the directory's save files as a list.  Each hit is inserted by its
 * number in *descending* order (`n > list[i].n` moves the tail up), its 0x50-byte
 * name header is read out of the file, and a list built for saving starts with
 * "[New Save File]" whose number is one past the highest.
 *
 * One thing the original does not survive: its "[New Save File]" entry points at
 * a string in the image, and `free_save_file_list` frees every name.  The port
 * gives that entry a heap copy, so the free is right. */
struct save_entry *enum_save_files(char with_new, int size)
{
    sc3_find f;
    int len;
    struct save_entry *list;
    struct save_entry *e;
    int h;
    int n;
    int i;
    unsigned k;
    int count;
    char *num;
    int found;

    list = (struct save_entry *)malloc(SC3_SD_ENTRIES * sizeof(struct save_entry));
    if (list == NULL)
        return NULL;
    for (k = 0; k < SC3_SD_ENTRIES; k++) {
        list[k].n = -1;
        list[k].name = NULL;
    }
    if (with_new) {
        list[0].n = 1000;
        count = 1;
    } else {
        count = 0;
    }
    /* The offset of the number inside the DTA's name.  The original takes it
     * from the pointer at 0x0AFFB8, which is dat_0a5d04 - the empty string; the
     * file name the DTA holds starts with the digits.  (`../src/wip/savdlwip.c`
     * reads `strlen(save_dir)` there, which only works while the directory is
     * empty - and it is what the port's sd_dir is by default.) */
    len = (int)strlen(sd_str_empty);
    found = sc3_path_find_first(sd_list_dir(), "*.SAV", &f) == 0;
    if (found) {
        do {
            num = f.name + len;
            n = atoi(num);
            if ((signed char)f.name[len] >= '0' && (signed char)f.name[len] <= '9' && n <= 999) {
                for (i = 0; i < count; i++) {
                    if (n > list[i].n) {
                        memmove(&list[i] + 1, &list[i],
                                (size_t)(count - i) * sizeof(struct save_entry));
                        break;
                    }
                }
                h = game_files_open_path(save_file_name(n), (char *)"r");
                if (h != 0) {
                    e = &list[i];
                    e->n = (short)n;
                    e->name = (char *)malloc((size_t)size);
                    if (e->name != NULL) {
                        memset(e->name, 0, (size_t)size);
                        read_handle(h, e->name, size);
                        e->name[size - 1] = 0;
                        count++;
                    }
                    close_handle(h);
                }
            }
        } while (sc3_path_find_next(&f) == 0);
    }
    sc3_path_find_close(&f);
    if (with_new) {
        list[0].n = (short)(list[1].n + 1);
        list[0].name = (char *)malloc(sizeof(sd_str_new));
        if (list[0].name != NULL)
            memcpy(list[0].name, sd_str_new, sizeof(sd_str_new));
    }
    return list;
}

/* 0x176A0: the picker.  Rows of `cursor_h + 2` pixels from y 0x3C, the arrows and
 * Page Up/Down moving the selection, the mouse picking a row (or scrolling when
 * it goes above or below the list), Enter and a click returning the row, Esc -1
 * (the original's 0x3E9 keeps the loop going). */
int ui_select_from_list(struct save_entry *list)
{
    struct ui_event ev;
    int rows;
    int end;
    int bottom;
    int last;
    int page;
    int result;
    int top;
    int row_h;
    struct save_entry *p;
    int i;
    int y;
    int sel;

    i = 0;
    p = list;
    /* the last row: `n == -1` ends the list.  A list of all 1001 entries fills
     * the array before that marker appears, and then `last` is the last slot -
     * the original leaves it unset there; the port starts it at that value. */
    last = SC3_SD_ENTRIES - 1;
    for (;;) {
        if (p->n < 0) {
            last = i - 1;
            break;
        }
        i++;
        p++;
        if (i >= SC3_SD_ENTRIES)
            break;
    }
    load_font(1);
    row_h = cursor_h + 2;
    rows = 0x17D / row_h;
    if (last < rows)
        bottom = (last + 1) * row_h + 0x3C;
    else
        bottom = 0x1B8;
    mouse_warp((short)(cursor_w * 6 + 0x3C), (short)(cursor_half_h + 0x3C));
    top = 0;
    result = 0x3E9;
    page = rows - 1;
    sel = last < 0 ? -1 : 0;            /* PORT-ONLY: -1 without a row, see below */
    /* the original reads `ev.pos` for the very first frame before any event has
     * arrived; the port starts it zeroed, which means "the mouse is outside" */
    memset(&ev, 0, sizeof(ev));
    do {
        draw_begin();
        y = 0x3C;
        draw_sprite(&sd_screen_save);
        if (rows > 0) {
            end = top + rows;
            for (i = top; i < end; i++) {
                if (i > last)
                    break;
                if (i == sel && sub_015ae0(ev.pos, 0x3C, 0x3C, 0x255, bottom)) {
                    draw_text_shadowed(0xE, 0x3C, y, (unsigned char *)list[sel].name);
                    sd_list_sel_y = y;
                } else {
                    draw_text_shadowed(0xF, 0x3C, y, (unsigned char *)list[i].name);
                }
                y += row_h;
            }
        }
        draw_end();
        ui_get_event(0xF, &ev);
        switch (ev.type) {
        case 1:
            switch (ev.key) {
            case 0x1B:
                result = -1;
                break;
            case 0xD:
                if (sub_015ae0(ev.pos, 0x3C, 0x3C, 0x255, bottom))
                    result = sel;
                else
                    result = -1;
                break;
            case 0x148:
                if (--sel < 0)
                    sel = 0;
                break;
            case 0x150:
                if (++sel > last)
                    sel = last;
                break;
            case 0x149:
                sel -= page;
                if (sel < 0)
                    sel = 0;
                break;
            case 0x151:
                sel += page;
                if (sel > last)
                    sel = last;
                break;
            default:
                break;
            }
            break;
        case 4:
            if (ev.key == 1 && sub_015ae0(ev.pos, 0x3C, 0x3C, 0x255, bottom))
                result = sel;
            else
                result = -1;
            break;
        default:
            y = ev.pos.y;
            if (y < 0x3C) {
                if (--sel < 0)
                    sel = 0;
                delay_ticks(0x14);
            } else if (y > 0x1B8) {
                if (++sel > last)
                    sel = last;
                delay_ticks(0x14);
            } else {
                sel = top + (y - 0x3C) / row_h;
                if (sel > last)
                    sel = last;
            }
            break;
        }
        /* PORT-ONLY: a list without a row (`last` == -1, a load without saved
         * games).  The mouse's `sel = last` made the selection -1, `top` followed
         * it, and the next frame drew `list[-1].name` - a pointer read from before
         * the array; and Enter answered row 0, the list's terminator.  The DOS
         * build read harmless bytes there; a host crashes.  Without a row the
         * selection stays -1 (Enter and a click cancel) and the view at row 0. */
        if (last < 0)
            sel = -1;
        else if (sel < top)
            top = sel;
        else if (sel > top + rows - 1)
            top = sel - rows + 1;
        if (ev.type == 1 && sub_015ae0(ev.pos, 0x3C, 0x3C, 0x255, bottom))
            mouse_warp(ev.pos.x, (short)((sel - top) * row_h + 0x3C + cursor_half_h));
    } while (result == 0x3E9);
    play_sfx(0xF22, 1, NULL);
    return result;
}

/* 0x17A40: the name editor.  The selected row is redrawn as the player types;
 * Backspace shortens it, printable characters append while they fit, Enter keeps
 * the name and Esc (or the right button) throws it away. */
char ui_input_name_dialog(char *name, int size)
{
    struct sprite list;
    int y2;
    struct sprite line;
    int key;
    int x;
    struct ui_event ev;
    int len;

    load_font(1);
    y2 = sd_list_sel_y + cursor_h;
    draw_begin();
    replace_color_rect(0x3C, 0x3C, 0x21A, 0x17D, 0xF, 8);
    list = sprite_init();
    capture_rect(&list, 0x3C, 0x3C, 0x255, 0x1B8);
    draw_sprite(&sd_screen_save);
    line = sprite_init();
    capture_rect(&line, 0x3C, sd_list_sel_y, 0x255, y2);
    draw_sprite(&list);
    sprite_free(&list);
    draw_end();
    len = (int)strlen(name);
    key = 0;
    memset(&ev, 0, sizeof(ev));
    do {
        draw_begin();
        draw_sprite(&line);
        x = text_width((unsigned char *)name) + 0x3C;
        draw_text_shadowed(0xE, 0x3C, sd_list_sel_y, (unsigned char *)name);
        set_color(0xE);
        draw_line((short)x, (short)y2, (short)(x + 8), (short)y2);
        draw_end();
        ui_get_event(0xF, &ev);
        switch (ev.type) {
        case 1:
            key = ev.key;
            if (key == 8 && len > 0) {
                name[--len] = 0;
            } else if (key >= 0x20 && key <= 0x7F && len < size - 1
                       && x < 0x255 - cursor_w * 4) {
                name[len++] = (char)key;
                name[len] = 0;
            }
            break;
        case 4:
            if (ev.key == 2) {
                play_sfx(0xF22, 1, NULL);
                key = 0x1B;
            }
            break;
        default:
            break;
        }
    } while (key != 0xD && key != 0x1B);
    sprite_free(&line);
    return (char)(key == 0xD);
}
