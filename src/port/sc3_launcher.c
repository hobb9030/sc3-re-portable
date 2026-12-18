/* PORT-ONLY: the launcher screen - see include/sc3/sc3_launcher.h for why.
 *
 * One layout, two states.  The rows are bands of the screen: the six settings
 * rows are 22 pixels tall and start at ROW_Y0, the four buttons live in two
 * lines below them.  `row_rect` and `button_rect` are what both the drawing and
 * the hit testing use, which is the only way a click stays on what it looks
 * like it is on.
 */
#include "sc3/sc3_launcher.h"

#include "sc3/sc3_clock.h"
#include "sc3/sc3_font8.h"
#include "sc3/sc3_input.h"
#include "sc3/sc3_pvl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROW_X       16
#define ROW_W       608
#define ROW_Y0      76
#define ROW_H       22
#define LABEL_X     24
#define VALUE_X     152
#define STATUS_X    548
#define BTN_Y       268
#define BTN_H       24
#define INFO_Y      330
#define NOTE_Y      356
#define HINT_Y      444

/* The palette entries (see sc3_launcher_palette): a grey ramp, a blue ramp and a
 * warm one, exactly the shape of the port's own demo palette. */
#define COL_BG      0
#define COL_DIM     8
#define COL_TEXT    15
#define COL_BRIGHT  24
#define COL_OK      250
#define COL_BAD     232
#define COL_WARM    236
#define COL_BAND    8
#define COL_SEL     24

typedef struct launcher_rect {
    int x, y, w, h;
} launcher_rect;

/* --- layout --------------------------------------------------------------- */

/* The band of a *settings* row (the buttons have boxes of their own). */
static void row_rect(int row, launcher_rect *r)
{
    r->x = ROW_X;
    r->w = ROW_W;
    r->h = ROW_H;
    r->y = ROW_Y0 + row * ROW_H;
}

static const char *button_label(int row)
{
    switch (row) {
    case SC3_LROW_UNPACK:   return "Unpack";
    case SC3_LROW_PLAY:     return "Play";
    case SC3_LROW_CONTINUE: return "Continue";
    case SC3_LROW_QUIT:     return "Quit";
    default:                return NULL;
    }
}

/* The buttons left to right; NULL-safe.  Returns 0 for a row that is not a button.
 * Unpack is drawn first because it is the one to press when nothing else is lit. */
static int button_rect(int row, launcher_rect *r)
{
    static const int order[] = { SC3_LROW_UNPACK, SC3_LROW_PLAY, SC3_LROW_CONTINUE,
                                 SC3_LROW_QUIT };
    int x = ROW_X;
    int i;

    for (i = 0; i < (int)(sizeof(order) / sizeof(order[0])); i++) {
        const char *label = button_label(order[i]);
        int w = (int)sc3_font8_width(label) + 24;

        if (order[i] == row) {
            r->x = x;
            r->y = BTN_Y;
            r->w = w;
            r->h = BTN_H;
            return 1;
        }
        x += w + 10;
    }
    return 0;
}

/* --- the palette ---------------------------------------------------------- */

void sc3_launcher_palette(sc3_palette *pal)
{
    int i;

    if (pal == NULL)
        return;
    sc3_palette_black(pal);
    /* 0..31 a grey ramp, 32..223 blue, 224..255 warm - the demo loop's ramp, so
     * a launcher on a machine without the game still looks like this port. */
    for (i = 0; i < 32; i++) {
        int v = i * SC3_PAL_MAX / 31;

        sc3_palette_set(pal, i, v, v, v);
    }
    for (i = 32; i < 224; i++) {
        int v = (i - 32) * SC3_PAL_MAX / 191;

        sc3_palette_set(pal, i, v / 6, v / 4, v / 2);
    }
    for (i = 224; i < 256; i++) {
        int v = (i - 224) * SC3_PAL_MAX / 31;

        sc3_palette_set(pal, i, v, v / 2, v / 8);
    }
}

/* --- state ---------------------------------------------------------------- */

static void copy_str(char *dst, size_t cap, const char *src)
{
    if (dst == NULL || cap == 0)
        return;
    snprintf(dst, cap, "%s", src != NULL ? src : "");
}

static void count_saves(sc3_launcher *l)
{
    sc3_find f;

    l->saves = 0;
    if (l->cfg.game_dir[0] == '\0')
        return;
    /* the saves are the game's own, and `resolve_save_path` puts them here */
    if (sc3_path_find_first(l->cfg.game_dir, "*.SAV", &f) != 0)
        return;
    do {
        l->saves++;
    } while (l->saves < 999 && sc3_path_find_next(&f) == 0);
    sc3_path_find_close(&f);
}

void sc3_launcher_refresh(sc3_launcher *l)
{
    if (l == NULL)
        return;
    sc3_cfg_validate(&l->cfg, &l->chk);
    count_saves(l);
}

void sc3_launcher_init(sc3_launcher *l, const sc3_cfg *cfg)
{
    if (l == NULL || cfg == NULL)
        return;
    memset(l, 0, sizeof(*l));
    l->cfg = *cfg;
    l->action = -1;
    l->row = 0;
    /* Nothing was chosen yet?  Then look for the game where a portable copy is
     * usually sitting (sc3_game\ and sc3_data\ next to the executable, the two
     * folders this project has always used) and pre-fill the fields with what
     * was found.  The player still presses Play: the port never silently
     * decides that some directory is "the" installation. */
    if (l->cfg.game_dir[0] == '\0' || l->cfg.data_dir[0] == '\0')
        sc3_cfg_probe(&l->cfg);
    sc3_launcher_refresh(l);
    /* A configured copy must not cost a keystroke: the cursor starts on Play
     * when there is something to play, and on the first row otherwise. */
    l->row = sc3_launcher_button_enabled(l, SC3_LROW_PLAY) ? SC3_LROW_PLAY
                                                          : SC3_LROW_GAME;
    if (l->chk.note[0] != '\0')
        copy_str(l->note, sizeof(l->note), l->chk.note);
}

const char *sc3_launcher_action_name(int action)
{
    switch (action) {
    case SC3_LAUNCHER_PLAY:     return "play";
    case SC3_LAUNCHER_CONTINUE: return "continue";
    default:                    return "quit";
    }
}

/* --- the folder browser --------------------------------------------------- */

static void browse_target_path(const sc3_launcher *l, char *out, size_t cap)
{
    switch (l->browse_target) {
    case SC3_LROW_GAME: copy_str(out, cap, l->cfg.game_dir); break;
    default:            copy_str(out, cap, l->cfg.data_dir); break;
    }
}

static void browse_set_target(sc3_launcher *l, const char *path)
{
    switch (l->browse_target) {
    case SC3_LROW_GAME: copy_str(l->cfg.game_dir, sizeof(l->cfg.game_dir), path); break;
    default:            copy_str(l->cfg.data_dir, sizeof(l->cfg.data_dir), path); break;
    }
}

static void browse_reload(sc3_launcher *l)
{
    sc3_find f;

    l->browse_count = 0;
    l->browse_cur = 0;
    copy_str(l->browse_names[l->browse_count++], SC3_LAUNCHER_NAME_MAX, ".. (up one level)");
    copy_str(l->browse_names[l->browse_count++], SC3_LAUNCHER_NAME_MAX, "> use this folder <");
    if (sc3_path_dir_first(l->browse_dir, &f) != 0) {
        /* an empty or unreadable directory is not an error: the two entries
         * above are what a player needs to get out of it again */
        if (l->browse_dir[0] != '\0' && !sc3_path_is_dir(l->browse_dir))
            copy_str(l->note, sizeof(l->note), "that folder does not exist");
        return;
    }
    do {
        copy_str(l->browse_names[l->browse_count], SC3_LAUNCHER_NAME_MAX, f.name);
        l->browse_count++;
    } while (l->browse_count < SC3_LAUNCHER_LIST_MAX - 1 && sc3_path_dir_next(&f) == 0);
    sc3_path_find_close(&f);
}

static void browse_open(sc3_launcher *l, int row)
{
    l->browsing = 1;
    l->browse_target = row;
    browse_target_path(l, l->browse_dir, sizeof(l->browse_dir));
    if (l->browse_dir[0] == '\0') {
        /* nothing chosen yet: start where the executable is */
        char exe_dir[SC3_PATH_MAX];

        if (sc3_path_exe_dir(exe_dir, sizeof(exe_dir)) >= 0)
            copy_str(l->browse_dir, sizeof(l->browse_dir), exe_dir);
    }
    browse_reload(l);
}

static void browse_enter(sc3_launcher *l)
{
    char path[SC3_PATH_MAX];

    if (l->browse_cur == 1) {                    /* "use this folder" */
        browse_set_target(l, l->browse_dir);
        l->browsing = 0;
        sc3_launcher_refresh(l);
        return;
    }
    if (l->browse_cur == 0) {                    /* up one level */
        if (sc3_path_parent(path, sizeof(path), l->browse_dir) >= 0
                && strcmp(path, l->browse_dir) != 0) {
            copy_str(l->browse_dir, sizeof(l->browse_dir), path);
            browse_reload(l);
        }
        return;
    }
    if (sc3_path_join(path, sizeof(path), l->browse_dir, l->browse_names[l->browse_cur]) >= 0
            && sc3_path_is_dir(path)) {
        copy_str(l->browse_dir, sizeof(l->browse_dir), path);
        browse_reload(l);
    }
}

static void browse_key(sc3_launcher *l, int scancode)
{
    switch (scancode) {
    case SC3_SCAN_UP:
        if (l->browse_cur > 0)
            l->browse_cur--;
        break;
    case SC3_SCAN_DOWN:
        if (l->browse_cur + 1 < l->browse_count)
            l->browse_cur++;
        break;
    case SC3_SCAN_ENTER:
        browse_enter(l);
        break;
    case SC3_SCAN_ESC:
        l->browsing = 0;
        break;
    default:
        break;
    }
}

/* --- the rows ------------------------------------------------------------- */

static void cycle_value(sc3_launcher *l, int delta)
{
    switch (l->row) {
    case SC3_LROW_SCALE:
        l->cfg.scale += delta;
        if (l->cfg.scale < SC3_CFG_SCALE_MIN)
            l->cfg.scale = SC3_CFG_SCALE_MAX;
        if (l->cfg.scale > SC3_CFG_SCALE_MAX)
            l->cfg.scale = SC3_CFG_SCALE_MIN;
        break;
    case SC3_LROW_INTRO:
        l->cfg.skip_intro = !l->cfg.skip_intro;
        break;
    case SC3_LROW_AUDIO:
        l->cfg.audio_muted = !l->cfg.audio_muted;
        break;
    default:
        break;
    }
}

/* The one place that decides whether a button may be pressed, so the drawing can
 * grey the same button out for the same reason. */
int sc3_launcher_button_enabled(const sc3_launcher *l, int row)
{
    switch (row) {
    case SC3_LROW_UNPACK:
        /* only when there is something to unpack *and* the folder is missing it */
        return l->chk.volume_ok && !l->chk.game_ok;
    case SC3_LROW_PLAY:
        return l->chk.exe_ok && l->chk.data_ok;
    case SC3_LROW_CONTINUE:
        return l->chk.exe_ok && l->chk.data_ok && l->saves > 0;
    case SC3_LROW_QUIT:
        return 1;
    default:
        return 0;
    }
}

int sc3_launcher_unpack(sc3_launcher *l)
{
    char dest[SC3_PATH_MAX];
    sc3_pvl_unpack_report rep;
    int rc;

    if (l == NULL)
        return -2;
    if (!l->chk.volume_ok) {
        copy_str(l->note, sizeof(l->note),
                 "no STARCON3.001 was found: set the data folder to the CD, or name "
                 "the volume in --volume");
        return -2;
    }
    /* the folder the executable is in, or the port's own writable home (sc3_cfg) */
    if (sc3_cfg_unpack_dir(dest, sizeof(dest)) < 0) {
        copy_str(l->note, sizeof(l->note), "cannot tell where this executable is");
        return -2;
    }
    rc = sc3_pvl_unpack(l->chk.volume_path, dest, &rep);
    if (rc == 0) {
        snprintf(l->note, sizeof(l->note),
                 "unpacked %d file(s), %llu byte(s)%s%s", rep.written, rep.bytes,
                 rep.seeds ? " (LEGEND.INI left as it is)" : "", " - press Play");
        /* the folder that now holds the game half is the game folder */
        copy_str(l->cfg.game_dir, sizeof(l->cfg.game_dir), dest);
        /* wherever we ended up, remember it: the fallback folder must not have to
         * be discovered twice */
        copy_str(l->cfg.volume, sizeof(l->cfg.volume), l->chk.volume_path);
        /* PORT-ONLY: the disc the volume came from is the game's data folder.
         * `Play` is gated on the data half (`chk.data_ok`), and a copy that has
         * just unpacked usually has no `data_dir` yet - so without this the button
         * stays grey until `sc3_cfg_probe` guesses a folder, and a copy whose CD
         * data is nowhere near the executable has nothing to guess from. */
        sc3_cfg_data_dir_from_volume(&l->cfg);
    } else if (rc == -2) {
        snprintf(l->note, sizeof(l->note), "the volume could not be read: %s", rep.err);
    } else if (rep.failed_name[0] != '\0') {
        snprintf(l->note, sizeof(l->note), "%s failed: %s", rep.failed_name, rep.err);
    } else {
        copy_str(l->note, sizeof(l->note), rep.err[0] ? rep.err : "the unpack failed");
    }
    sc3_launcher_refresh(l);
    return rc;
}

static void activate_row(sc3_launcher *l)
{
    if (l->row == SC3_LROW_GAME || l->row == SC3_LROW_DATA) {
        browse_open(l, l->row);
        return;
    }
    if (l->row == SC3_LROW_SCALE || l->row == SC3_LROW_INTRO || l->row == SC3_LROW_AUDIO) {
        cycle_value(l, 1);
        return;
    }
    if (l->row == SC3_LROW_QUIT) {
        l->action = SC3_LAUNCHER_QUIT;
        return;
    }
    if (l->row == SC3_LROW_UNPACK) {
        /* this one *does* something even when it is not lit - it says why not */
        sc3_launcher_unpack(l);
        return;
    }
    if (!sc3_launcher_button_enabled(l, l->row)) {
        /* say *why* instead of doing nothing: this is the whole point of the
         * screen - a player has to know what is missing */
        if (l->row == SC3_LROW_CONTINUE)
            copy_str(l->note, sizeof(l->note), "there is no save in the save folder yet");
        else if (l->chk.note[0] != '\0')
            copy_str(l->note, sizeof(l->note), l->chk.note);
        else
            copy_str(l->note, sizeof(l->note), "the game folder and the data folder are required");
        return;
    }
    l->action = l->row == SC3_LROW_PLAY ? SC3_LAUNCHER_PLAY
                                         : SC3_LAUNCHER_CONTINUE;
}

void sc3_launcher_key(sc3_launcher *l, int scancode)
{
    if (l == NULL)
        return;
    if (l->browsing) {
        browse_key(l, scancode);
        return;
    }
    switch (scancode) {
    case SC3_SCAN_UP:
        if (l->row > 0)
            l->row--;
        break;
    case SC3_SCAN_DOWN:
        if (l->row + 1 < SC3_LROW_COUNT)
            l->row++;
        break;
    case SC3_SCAN_LEFT:
        cycle_value(l, -1);
        break;
    case SC3_SCAN_RIGHT:
        cycle_value(l, 1);
        break;
    case SC3_SCAN_SPACE:
        cycle_value(l, 1);
        break;
    case SC3_SCAN_ENTER:
        activate_row(l);
        break;
    case SC3_SCAN_ESC:
        if (l->browsing)
            l->browsing = 0;
        else
            l->action = SC3_LAUNCHER_QUIT;
        break;
    default:
        break;
    }
}

void sc3_launcher_click(sc3_launcher *l, int x, int y)
{
    int row;

    if (l == NULL)
        return;

    if (l->browsing) {
        /* a click picks a line of the listing; a second one opens it */
        int line = (y - ROW_Y0) / ROW_H;

        if (line < 0 || line >= l->browse_count)
            return;
        if (line == l->browse_cur)
            browse_enter(l);
        else
            l->browse_cur = line;
        return;
    }

    for (row = 0; row < SC3_LROW_COUNT; row++) {
        launcher_rect r;
        int inside;

        if (row < SC3_LROW_PLAY) {
            row_rect(row, &r);
            inside = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
        } else {
            button_rect(row, &r);
            inside = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
        }
        if (!inside)
            continue;
        if (row >= SC3_LROW_PLAY) {
            l->row = row;
            activate_row(l);             /* a button is meant to be clicked once */
        } else if (row == l->row) {
            activate_row(l);             /* a second click on a row opens it */
        } else {
            l->row = row;
        }
        return;
    }
}

/* --- drawing -------------------------------------------------------------- */

static void draw_hband(sc3_surface *s, int y, int h, uint8_t color)
{
    sc3_surface_rect(s, 0, y, SC3_LAUNCHER_W - 1, y + h - 1, color);
}

static void draw_field(sc3_surface *s, int y, const char *label, const char *value,
                       int ok, int selected)
{
    char shown[SC3_PATH_MAX];

    if (selected)
        draw_hband(s, y, ROW_H, COL_BAND);
    sc3_font8_draw(s, LABEL_X, y + 3, label, COL_DIM);
    sc3_font8_elide_path(shown, sizeof(shown), value != NULL ? value : "",
                         (STATUS_X - VALUE_X - 8));
    sc3_font8_draw(s, VALUE_X, y + 3, shown, COL_TEXT);
    sc3_font8_draw(s, STATUS_X, y + 3, ok ? "[ ok ]" : "[ -- ]", ok ? COL_OK : COL_BAD);
}

static void draw_option(sc3_surface *s, int y, const char *label, const char *value,
                        int selected)
{
    if (selected)
        draw_hband(s, y, ROW_H, COL_BAND);
    sc3_font8_draw(s, LABEL_X, y + 3, label, COL_DIM);
    sc3_font8_draw(s, VALUE_X, y + 3, value, COL_TEXT);
}

static void draw_button(sc3_surface *s, const sc3_launcher *l, int row)
{
    launcher_rect r;
    const char *label = button_label(row);
    int on = sc3_launcher_button_enabled(l, row);

    if (!button_rect(row, &r))
        return;
    sc3_surface_rect(s, r.x, r.y, r.x + r.w - 1, r.y + r.h - 1, COL_DIM);
    sc3_surface_rect(s, r.x + 1, r.y + 1, r.x + r.w - 2, r.y + r.h - 2,
                     (l->row == row && on) ? COL_SEL : COL_BG);
    sc3_font8_draw(s, r.x + 12, r.y + 8, label,
                   on ? ((l->row == row) ? COL_BRIGHT : COL_TEXT) : COL_DIM);
}

static void draw_browser(const sc3_launcher *l, sc3_surface *s)
{
    char title[SC3_PATH_MAX];
    char shown[SC3_PATH_MAX];
    const char *what = l->browse_target == SC3_LROW_GAME ? "game folder"
                     : l->browse_target == SC3_LROW_DATA ? "data folder" : "save folder";
    int top;
    int i;

    sc3_surface_fill(s, COL_BG);
    snprintf(title, sizeof(title), "Choose the %s", what);
    sc3_font8_draw(s, ROW_X, 10, title, COL_BRIGHT);
    sc3_font8_draw(s, ROW_X, 26, "Enter opens, the first line uses this folder, Esc goes back",
                   COL_DIM);
    sc3_font8_elide_path(shown, sizeof(shown), l->browse_dir, ROW_W);
    sc3_font8_draw(s, ROW_X, 48, shown, COL_OK);
    draw_hband(s, 62, 1, COL_DIM);

    /* the window shows 17 lines and scrolls with the cursor */
    top = 0;
    if (l->browse_cur > 16)
        top = l->browse_cur - 16;
    for (i = top; i < l->browse_count && i < top + 17; i++) {
        int y = ROW_Y0 + (i - top) * ROW_H;

        if (i == l->browse_cur)
            draw_hband(s, y, ROW_H, COL_BAND);
        sc3_font8_elide_path(shown, sizeof(shown), l->browse_names[i],
                             SC3_LAUNCHER_W - 2 * LABEL_X);
        sc3_font8_draw(s, LABEL_X, y + 3, shown,
                       i == l->browse_cur ? COL_BRIGHT : COL_TEXT);
    }
    if (l->browse_count == 0)
        sc3_font8_draw(s, LABEL_X, ROW_Y0 + 3, "(nothing here)", COL_DIM);

    sc3_font8_draw(s, ROW_X, HINT_Y, "Up/Down move   Enter open   Esc back", COL_DIM);
    if (l->note[0] != '\0')
        sc3_font8_draw(s, ROW_X, HINT_Y + 14, l->note, COL_BAD);
}

void sc3_launcher_draw(const sc3_launcher *l, sc3_surface *s)
{
    char value[64];
    char line[256];

    if (l == NULL || s == NULL)
        return;
    if (l->browsing) {
        draw_browser(l, s);
        return;
    }

    sc3_surface_fill(s, COL_BG);
    sc3_font8_draw(s, ROW_X, 10, "Star Control 3 - portable core", COL_BRIGHT);
    sc3_font8_draw(s, ROW_X, 24, "Point the port at your own copy of the game, then Play.",
                   COL_DIM);
    sc3_font8_draw(s, ROW_X, 38, "The answer is remembered in sc3_port.cfg next to the exe.",
                   COL_DIM);
    draw_hband(s, 56, 1, COL_DIM);

    draw_field(s, ROW_Y0 + SC3_LROW_GAME * ROW_H, "game folder", l->cfg.game_dir,
               l->chk.exe_ok, l->row == SC3_LROW_GAME);
    draw_field(s, ROW_Y0 + SC3_LROW_DATA * ROW_H, "data folder", l->cfg.data_dir,
               l->chk.data_ok, l->row == SC3_LROW_DATA);

    snprintf(value, sizeof(value), "%dx  (%dx%d)", l->cfg.scale,
             SC3_LAUNCHER_W * l->cfg.scale, SC3_LAUNCHER_H * l->cfg.scale);
    draw_option(s, ROW_Y0 + SC3_LROW_SCALE * ROW_H, "window", value,
                l->row == SC3_LROW_SCALE);
    draw_option(s, ROW_Y0 + SC3_LROW_INTRO * ROW_H, "intro",
                l->cfg.skip_intro ? "skipped" : "played", l->row == SC3_LROW_INTRO);
    draw_option(s, ROW_Y0 + SC3_LROW_AUDIO * ROW_H, "sound",
                l->cfg.audio_muted ? "muted" : "as the game says", l->row == SC3_LROW_AUDIO);

    {
        int row;

        for (row = SC3_LROW_PLAY; row < SC3_LROW_COUNT; row++)
            draw_button(s, l, row);
    }

    /* the checks: what was found, in the words of the thing that was looked for */
    snprintf(line, sizeof(line), "SC3.EXE %s   SC3STR.DAT %s   fonts %d   STAR000.PIC %s   saves %s",
             l->chk.exe_ok ? "found" : "missing",
             l->chk.text_ok ? "found" : "missing",
             l->chk.fonts,
             l->chk.data_ok ? "found" : "missing",
             l->chk.save_ok ? "writable" : "not writable");
    sc3_font8_draw(s, ROW_X, INFO_Y, line, COL_DIM);
    /* The packed game half: one line, because it is the one thing on this screen
     * that is neither a folder nor a preference. */
    if (l->chk.volume_ok && !l->chk.game_ok) {
        snprintf(line, sizeof(line),
                 "game half: not unpacked - %d files inside STARCON3.001, press Unpack",
                 l->chk.members);
        sc3_font8_draw(s, ROW_X, INFO_Y + 14, line, COL_WARM);
    } else if (l->chk.game_ok) {
        snprintf(line, sizeof(line), "game half: unpacked in %s", l->cfg.game_dir);
        sc3_font8_draw(s, ROW_X, INFO_Y + 14, line, COL_DIM);
    } else if (l->saves > 0) {
        snprintf(line, sizeof(line), "%d save file(s) in the save folder", l->saves);
        sc3_font8_draw(s, ROW_X, INFO_Y + 14, line, COL_DIM);
    }
    if (l->note[0] != '\0')
        sc3_font8_draw(s, ROW_X, NOTE_Y + 14, l->note, COL_BAD);

    draw_hband(s, HINT_Y - 6, 1, COL_DIM);
    sc3_font8_draw(s, ROW_X, HINT_Y, "Up/Down move   Left/Right change   Enter opens   Esc quits",
                   COL_DIM);
}

/* --- the run -------------------------------------------------------------- */

/* `--dump`: the screen as a binary PPM (P6), the same format every other dump of
 * this port writes, so a launcher frame can be looked at - or compared - without
 * a window.  The palette is the launcher's own, so the file is exactly what a
 * window would show. */
static void launcher_dump(const sc3_launcher *l, const sc3_surface *s, const char *path)
{
    sc3_palette pal;
    FILE *f;
    int32_t y;

    if (path == NULL)
        return;
    f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "launcher: cannot write %s\n", path);
        return;
    }
    sc3_launcher_palette(&pal);
    fprintf(f, "P6\n%d %d\n255\n", (int)s->w, (int)s->h);
    for (y = 0; y < s->h; y++) {
        const uint8_t *row = s->pixels + (size_t)y * (size_t)s->pitch;
        int32_t x;

        for (x = 0; x < s->w; x++) {
            uint8_t idx = row[x];
            uint8_t rgb[3];

            rgb[0] = sc3_pal_to8(pal.rgb[idx][0]);
            rgb[1] = sc3_pal_to8(pal.rgb[idx][1]);
            rgb[2] = sc3_pal_to8(pal.rgb[idx][2]);
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    printf("launcher: the screen is in %s\n", path);
    (void)l;
}

int sc3_launcher_run(const sc3_platform *platform, sc3_cfg *cfg, int max_frames,
                     const char *dump_path)
{
    static sc3_launcher launcher;         /* ~7 KB: not a frame's business */
    sc3_platform_config pcfg;
    sc3_surface screen;
    sc3_palette pal;
    /* The window procedure writes into this buffer through `win.input`, and the
     * game keeps that pointer after this call returns: a stack frame would be
     * written through once it is gone. */
    static sc3_input in;
    char err[256];
    int headless;

    if (platform == NULL || cfg == NULL)
        return SC3_LAUNCHER_QUIT;
    headless = strcmp(platform->name, "null") == 0;   /* the null backend */

    if (sc3_surface_create(&screen, SC3_LAUNCHER_W, SC3_LAUNCHER_H) != 0) {
        fprintf(stderr, "launcher: out of memory\n");
        return SC3_LAUNCHER_QUIT;
    }
    sc3_launcher_palette(&pal);
    sc3_launcher_init(&launcher, cfg);
    launcher.cfg.scale = cfg->scale > 0 ? cfg->scale : 1;

    memset(&pcfg, 0, sizeof(pcfg));
    pcfg.title = "Star Control 3 - portable";
    pcfg.width = SC3_LAUNCHER_W;
    pcfg.height = SC3_LAUNCHER_H;
    pcfg.scale = launcher.cfg.scale;
    pcfg.headless_frames = headless ? (max_frames > 0 ? max_frames : 1) : 0;
    err[0] = '\0';
    if (platform->init(&pcfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "launcher: backend %s failed: %s\n", platform->name, err);
        sc3_surface_destroy(&screen);
        return SC3_LAUNCHER_QUIT;
    }

    if (headless) {
        /* No hand: the screen answers what it would have answered, so ctest can
         * check the *decision* (and the wording of the reason) without a
         * window. */
        sc3_launcher_draw(&launcher, &screen);
        launcher_dump(&launcher, &screen, dump_path);
        platform->present(&screen, &pal);
        launcher.frames = 1;
        if (sc3_launcher_button_enabled(&launcher, SC3_LROW_PLAY)) {
            launcher.action = SC3_LAUNCHER_PLAY;
            printf("launcher: action=play game=%s data=%s\n",
                   launcher.cfg.game_dir, launcher.cfg.data_dir);
        } else {
            launcher.action = SC3_LAUNCHER_QUIT;
            printf("launcher: action=quit reason=%s\n",
                   launcher.note[0] != '\0' ? launcher.note : launcher.chk.note);
        }
    } else {
        memset(&in, 0, sizeof(in));
        sc3_clock_reset(platform->ticks_ms());
        for (;;) {
            int key;

            if (!platform->poll(&in) || in.quit) {
                launcher.action = SC3_LAUNCHER_QUIT;
                break;
            }
            sc3_clock_update(platform->ticks_ms());
            while ((key = sc3_input_pop_key(&in)) >= 0) {
                sc3_launcher_key(&launcher, key);
                if (launcher.action >= 0)
                    break;
            }
            if (launcher.action < 0 && (in.mouse_pressed & SC3_MOUSE_LEFT) != 0)
                sc3_launcher_click(&launcher, in.mouse_x, in.mouse_y);
            in.mouse_pressed = 0;         /* the press was this frame's */
            sc3_launcher_draw(&launcher, &screen);
            platform->present(&screen, &pal);
            launcher.frames++;
            if (launcher.action >= 0)
                break;
            if (max_frames > 0 && launcher.frames >= max_frames) {
                launcher.action = SC3_LAUNCHER_QUIT;
                break;
            }
            platform->sleep_ms(SC3_FRAME_MS);
        }
    }

    if (dump_path != NULL && !headless)
        launcher_dump(&launcher, &screen, dump_path);
    /* PORT-ONLY: the window stays open.  The game runs in it (the backend keeps
     * one window per process), so closing it here would throw away the back
     * buffer, its colour table and every frame in it, and hand the game a fresh,
     * empty one - the state behind the white, then black, screen.  The caller
     * owns the teardown: `main` closes it when the answer is Quit, and the game's
     * own shutdown does when it plays. */
    sc3_surface_destroy(&screen);

    /* Whatever was chosen, the folders are worth keeping: a player who browsed
     * into the right directory and then quit must not have to find it twice. */
    launcher.cfg.scale = launcher.cfg.scale > 0 ? launcher.cfg.scale : 1;
    if (sc3_cfg_save(&launcher.cfg) == 0)
        printf("launcher: wrote %s\n", launcher.cfg.path);
    else
        fprintf(stderr, "launcher: cannot write '%s'\n", launcher.cfg.path);
    *cfg = launcher.cfg;
    return launcher.action;
}
