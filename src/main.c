/* sc3_portable - the portable Star Control 3 core.
 *
 * What it does today:
 *   --selftest          the core self tests (same checks as ctest)
 *   --info              load the player's SC3.EXE and describe the image
 *   --demo (default)    a 640x480 8-bit frame loop: palette, starfield, a ring
 *                       drawn with the game's 16.16 math, keyboard and mouse
 *
 * It is deliberately not the game yet: what is here is the frame loop, the
 * value model, the drawing surface, the 100 Hz clock, the input model and the
 * data layer that turns the player's own SC3.EXE into the game's globals.
 * See README.md and PORTING.md for what goes in next.
 */
#include "sc3/sc3_types.h"

#include "game_audio.h"     /* PORT-ONLY: the audio=muted override, one run    */
#include "game_draw.h"
#include "game_artverbs.h"  /* art_verb_run: a unit's own verbs (--orbit-verb) */
#include "game_encounter.h"
#include "game_clock.h"
#include "game_colony.h"
#include "game_colony_view.h"
#include "game_crash.h"     /* the crash report: sc3_crash.txt next to the run log */
#include "game_log.h"       /* the run log (--log FILE) and the breadcrumbs */
#include "game_dialog.h"
#include "game_iface.h"
#include "game_melee.h"
#include "game_melee_battle.h"
#include "game_melee_fleet.h"      /* melee_edit_side_ptr, melee_slot_pos (the hand) */
#include "game_melee_fleetset.h"   /* fleet_dir_has_files, the HyperMelee report */
#include "game_melee_hm.h"         /* hyper_melee_set_frame_limit/frames/left_by */
#include "game_menu.h"
#include "game_movie.h"
#include "game_music.h"      /* music_regs_main (--music-regs) */
#include "game_menubar.h"
#include "game_orbit.h"
#include "game_queue.h"
#include "game_uishade.h"
#include "game_widget.h"
#include "game_files.h"
#include "game_fleet.h"
#include "game_galaxy.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_piccache.h"
#include "game_mem.h"
#include "game_objects.h"
#include "game_pic.h"
#include "game_plasma.h"
#include "game_random.h"
#include "game_savedlg.h"
#include "game_saveload.h"
#include "game_startup.h"   /* the DOS main's chain: game_startup_init/run/shutdown */
#include "game_story.h"
#include "game_battle.h"
#include "game_sprite.h"
#include "game_system.h"
#include "game_tctx.h"
#include "game_text.h"
#include "game_uihelp.h"
#include "game_trace.h"     /* --trace FILE: the oracle's trace */
#include "game_video.h"
#include "game_world.h"

#include "sc3/sc3_cfg.h"     /* PORT-ONLY: sc3_port.cfg (the installed start) */
#include "sc3/sc3_clock.h"
#include "sc3/sc3_config.h"
#include "sc3/sc3_data.h"
#include "sc3/sc3_fixed.h"
#include "sc3/sc3_input.h"
#include "sc3/sc3_launcher.h"   /* PORT-ONLY: the launcher's own screen        */
#include "sc3/sc3_mixer.h"
#include "sc3/sc3_path.h"
#include "sc3/sc3_platform.h"
#include "sc3/sc3_pvl.h"        /* PORT-ONLY: the retail CD's packed game half   */
#include "sc3/sc3_qvideo.h"
#include "sc3/sc3_selftest.h"
#include "sc3/sc3_surface.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_W 640
#define SCREEN_H 480

#define STAR_COUNT 220

typedef struct star {
    int32_t x, y;          /* 16.16 screen coordinates */
    int32_t speed;         /* 16.16 pixels per frame   */
    uint8_t color;
} star;

typedef struct demo_state {
    star    stars[STAR_COUNT];
    int32_t center_x, center_y;
    int32_t radius;
    int32_t angle;         /* 0..255 */
    const int32_t *sin_table;
    int32_t sin_table_owned[256];
    uint32_t rng;
} demo_state;

static uint32_t rng_next(uint32_t *state)
{
    *state = (*state * 1103515245u) + 12345u;
    return (*state >> 8) & 0xFFFFFF;
}

static void demo_build_palette(sc3_palette *pal)
{
    int i;

    /* 0..31 a grey ramp, so the bevelled box of the game's draw_box is readable:
     * remember box_face 10, box_light 4, box_depth 3, box_shadow 0x11,
     * box_shade 0x1F (../src/gfxbox.c).  32..223 blue, 224..255 warm. */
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

static void demo_init(demo_state *d)
{
    int i;

    memset(d, 0, sizeof(*d));
    d->rng = 0x12345678u;
    d->center_x = (SCREEN_W / 2) << 16;
    d->center_y = (SCREEN_H / 2) << 16;
    d->radius = 140 << 16;

    /* The real sin_table is data of the game (loaded from SC3.EXE); the demo
     * builds one of the same shape so it runs without the game files. */
    sc3_fixed_build_sin_table(d->sin_table_owned);
    d->sin_table = d->sin_table_owned;

    for (i = 0; i < STAR_COUNT; i++) {
        d->stars[i].x = (int32_t)(rng_next(&d->rng) % (SCREEN_W << 16));
        d->stars[i].y = (int32_t)(rng_next(&d->rng) % (SCREEN_H << 16));
        d->stars[i].speed = (int32_t)(1 + rng_next(&d->rng) % 5) << 16;
        d->stars[i].color = (uint8_t)(224 + (rng_next(&d->rng) % 32));
    }
}

static void demo_frame(demo_state *d, const sc3_input *in)
{
    int i;

    /* --- input ----------------------------------------------------------- */
    if (in != NULL) {
        int32_t step = 2 << 16;

        if (sc3_key_down(in, SC3_SCAN_LEFT))
            d->center_x -= step;
        if (sc3_key_down(in, SC3_SCAN_RIGHT))
            d->center_x += step;
        if (sc3_key_down(in, SC3_SCAN_UP))
            d->center_y -= step;
        if (sc3_key_down(in, SC3_SCAN_DOWN))
            d->center_y += step;
        if (in->mouse_buttons & SC3_MOUSE_LEFT) {
            d->center_x = in->mouse_x << 16;
            d->center_y = in->mouse_y << 16;
        }
    }
    d->angle = (d->angle + 1) & 0xFF;

    /* --- everything below is the game's own drawing code ------------------ */
    clear_screen(0);                        /* ../src/vidsurf.c */

    /* starfield: put_pixel, so the game's clip rectangle and draw mode apply */
    for (i = 0; i < STAR_COUNT; i++) {
        d->stars[i].y += d->stars[i].speed;
        if (d->stars[i].y >= (SCREEN_H << 16))
            d->stars[i].y -= (SCREEN_H << 16);
        put_pixel((short)(d->stars[i].x >> 16), (short)(d->stars[i].y >> 16),
                  (short)d->stars[i].color);
    }

    /* a ring: the game's draw_line fed by the game's 16.16 math */
    {
        int32_t px = 0;
        int32_t py = 0;
        int k;

        for (k = 0; k < 64; k++) {
            int32_t a = (d->angle + k * 4) & 0xFF;
            int32_t dx = sc3_fixmul(d->radius, sc3_fcos(d->sin_table, (uint16_t)a));
            int32_t dy = sc3_fixmul(d->radius, sc3_fsin(d->sin_table, (uint16_t)a));
            int32_t x = (d->center_x + dx) >> 16;
            int32_t y = (d->center_y + dy) >> 16;

            if (k > 0) {
                set_color((short)(240 + (k & 15)));
                draw_line((short)px, (short)py, (short)x, (short)y);
            }
            px = x;
            py = y;
        }
    }

    /* a bevelled panel: ../src/drawbox.c -> draw_box_ex, box_face inside */
    reset_box_colors();
    draw_box(8, 8, 216, 52, 4);
    set_color(15);
    fill_rect(0, 12, 12, 212, 14);          /* a title bar line */

    /* the bitwise root as a bar, through fill_rect (../src/fillrect.c) */
    {
        int32_t bar = sc3_fixsqrt(d->radius) >> 16;

        if (bar < 1)
            bar = 1;
        set_color(250);
        fill_rect(0, 12, 20, 12 + bar, 40);
    }

    /* the circle primitive: eight symmetric pixels around the ring centre */
    draw_circle(0, (int)(d->center_x >> 16), (int)(d->center_y >> 16), 40, 15, 12);

    /* a frame around the screen, drawn with the 1-pixel rect mode */
    set_color(25);
    fill_rect(1, 0, 0, SCREEN_W - 1, 1);
    fill_rect(1, 0, SCREEN_H - 2, SCREEN_W - 1, SCREEN_H - 1);
}

static uint64_t frame_checksum(const sc3_surface *s)
{
    uint64_t h = 1469598103934665603ull;
    int32_t y;

    for (y = 0; y < s->h; y++) {
        const uint8_t *row = s->pixels + (size_t)y * (size_t)s->pitch;
        int32_t x;

        for (x = 0; x < s->w; x++)
            h = (h ^ (uint64_t)row[x]) * 1099511628211ull;
    }
    return h;
}

/* `--dump MODE`: with a `--dump`, write the frame the *first* time the interface
 * is in mode MODE instead of at the end of the run.  A run that walks through
 * several screens (the scripted one ends in the save/load dialogs) dumps the last
 * thing it saw otherwise, which is not the screen you wanted to look at - the
 * colony frame was "mostly black" for exactly that reason.  Modes are the
 * interface's: 1 the galaxy map, 2 the system screen, 3 the orbit view, 4 the
 * colony, 6 the menu - and 7 the dialogue's own screen, which the interface
 * pushes no mode for (a conversation is entered from `fleet_arrive`), so 7 is
 * answered by the dialogue's redraw count instead. */
#define SC3_DUMP_MODE_DIALOG 7

static int dump_mode = -1;
static int dump_mode_done;

static int frame_dump(const sc3_surface *s, const sc3_palette *pal, const char *path);

/* the moment a screen is up: with `--dump MODE`, the frame it has just drawn */
static void frame_dump_if_mode(const sc3_surface *s, const sc3_palette *pal, const char *path)
{
    if (path == NULL || dump_mode < 0 || dump_mode_done)
        return;
    if (dump_mode == SC3_DUMP_MODE_DIALOG) {
        /* the conversation's screen: not an interface mode, so it is reached by
         * the redraw count instead (`dialog_screen_draws`) */
        if (dialog_screen_draws() == 0)
            return;
    } else if ((int)interface_mode_get() != dump_mode) {
        return;
    }
    dump_mode_done = 1;
    frame_dump(s, pal, path);
    /* SC3_PAL_TRACE=<file>: the 256 entries the dumped frame is presented with,
     * one `RRGGBB` per line, so a wrong palette can be named instead of guessed */
    {
        const char *trace = getenv("SC3_PAL_TRACE");

        if (trace != NULL && *trace != '\0') {
            FILE *t = fopen(trace, "w");
            int i;

            if (t != NULL) {
                for (i = 0; i < 256; i++)
                    fprintf(t, "%02X%02X%02X\n", pal->rgb[i][0], pal->rgb[i][1], pal->rgb[i][2]);
                fclose(t);
            }
        }
    }
}

/* Writes the frame as a binary PPM (P6) so a headless run can be looked at and
 * compared without a window.  Nothing of the game's own formats is touched. */
static int frame_dump(const sc3_surface *s, const sc3_palette *pal, const char *path)
{    FILE *f = fopen(path, "wb");
    int32_t y;
    int distinct = 0;
    uint8_t seen[256];
    int i;

    if (f == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        return -1;
    }
    memset(seen, 0, sizeof(seen));
    fprintf(f, "P6\n%d %d\n255\n", (int)s->w, (int)s->h);
    for (y = 0; y < s->h; y++) {
        const uint8_t *row = s->pixels + (size_t)y * (size_t)s->pitch;
        int32_t x;

        for (x = 0; x < s->w; x++) {
            uint8_t idx = row[x];
            uint8_t rgb[3];

            seen[idx] = 1;
            rgb[0] = sc3_pal_to8(pal->rgb[idx][0]);
            rgb[1] = sc3_pal_to8(pal->rgb[idx][1]);
            rgb[2] = sc3_pal_to8(pal->rgb[idx][2]);
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    for (i = 0; i < 256; i++)
        distinct += seen[i] ? 1 : 0;
    printf("dump=%s colours=%d\n", path, distinct);
    return 0;
}

/* The palette a frame is presented with once the game's own pictures are in play:
 * the contents of `palette_lut`, which the picture loads update in place.  A
 * record only replaces the range it names (read_picture_header), so the rest has
 * to come from palette_set_defaults - that is exactly how the original builds a
 * screen's palette. */
static void palette_from_lut(sc3_palette *pal)
{
    int i;

    for (i = 0; i < 256; i++)
        sc3_palette_set(pal, i, palette_lut[i * 3], palette_lut[i * 3 + 1],
                        palette_lut[i * 3 + 2]);
}

/* --- the dialogue's frames (`--dialog --dump`) ---------------------------
 * Three moments of a conversation are worth a file, and they are the three a
 * player can tell apart: the screen as it opens (`.open`), the frame *inside the
 * head's animation* (the dump's own name - the clip's palette is what once
 * blacked the frame), and the screen the walk ends on (`.end`). */
typedef struct dialog_dump_sink {
    sc3_surface *screen;
    sc3_palette *pal;
    const char *path;
} dialog_dump_sink;

static dialog_dump_sink g_dialog_dump;

static void dialog_dump_after_clip_frame(void)
{
    if (g_dialog_dump.path == NULL || g_dialog_dump.screen == NULL)
        return;
    palette_from_lut(g_dialog_dump.pal);
    frame_dump(g_dialog_dump.screen, g_dialog_dump.pal, g_dialog_dump.path);
    g_dialog_dump.path = NULL;              /* once: the first clip's first frame */
    dialog_clip_set_after(NULL);
}

static void demo_run(const sc3_platform *platform, const char *data_arg, int scale,
                     int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    demo_state demo;
    char err[256];
    int frames = 0;
    int running;
    uint32_t start_ms;

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - portable core";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 120)
                              : 0;

    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        return;
    }
    printf("backend=%s %dx%d scale=%d\n", platform->name, SCREEN_W, SCREEN_H, cfg.scale);
    if (data_arg != NULL) {
        sc3_data data;

        if (sc3_data_open(&data, data_arg, err, sizeof(err)) == 0) {
            char line[512];

            sc3_data_describe(&data, line, sizeof(line));
            printf("%s\n", line);
            sc3_data_close(&data);
        } else {
            printf("data: %s\n", err);
        }
    }

    /* The frame buffer is the game's own screen surface now, so the whole demo
     * runs through the ported drawing code. */
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    demo_build_palette(&pal);
    demo_init(&demo);

    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    start_ms = platform->ticks_ms();

    for (;;) {
        uint32_t frame_start;
        uint32_t spent;

        running = platform->poll(&in);
        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;

        frame_start = platform->ticks_ms();
        demo_frame(&demo, &in);
        platform->present(&screen, &pal);
        frames++;

        if (max_frames > 0 && frames >= max_frames)
            break;

        /* 25 fps: the frame rate of the original's battle loop.  The headless
         * backend keeps its own 40 ms per poll, so it never waits here. */
        spent = platform->ticks_ms() - frame_start;
        if (strcmp(platform->name, "null") != 0 && spent < (uint32_t)SC3_FRAME_MS)
            platform->sleep_ms((uint32_t)SC3_FRAME_MS - spent);
    }

    {
        uint32_t elapsed = platform->ticks_ms() - start_ms;

        printf("frames=%d elapsed_ms=%u checksum=%016llx\n", frames, (unsigned)elapsed,
               (unsigned long long)frame_checksum(&screen));
    }
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);

    game_video_shutdown();
    platform->shutdown();
}

/* Shows one record of the player's own .PIC pack: the whole path from the
 * container to the screen is the ported game code (LZ+Huffman decoder,
 * the .PIC reader, init_surface and blit_engine). */
static void run_picture(const sc3_platform *platform, const char *path, int index,
                        int scale, int max_frames, const char *dump_path)
{
    sc3_pic_file file;
    sc3_picture pic;
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    struct surface src;
    char err[256];
    int frames = 0;
    int running;
    uint32_t start_ms;

    err[0] = '\0';
    if (sc3_pic_open(path, &file, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    printf("%s: %d records\n", path, sc3_pic_count(&file));
    if (sc3_pic_load(&file, index, &pic, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        sc3_pic_close(&file);
        return;
    }
    printf("record %d: %dx%d, palette %d bytes at %d, %s\n", index, pic.width, pic.height,
           pic.palette_count, pic.palette_first, pic.has_palette ? "own palette" : "no palette");

    /* The palette of a record is partial: it replaces the range it names, the
     * rest comes from whatever was loaded before (read_picture_header). */
    sc3_palette_black(&pal);
    if (pic.has_palette && pic.palette_count > 0) {
        int first = pic.palette_first / 3;
        int count = pic.palette_count / 3;
        int i;

        for (i = 0; i < count && first + i < 256; i++)
            sc3_palette_set(&pal, first + i, pic.palette[i * 3], pic.palette[i * 3 + 1],
                            pic.palette[i * 3 + 2]);
    } else {
        sc3_palette_grey(&pal);
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - .PIC";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 30)
                              : 0;
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_picture_free(&pic);
        sc3_pic_close(&file);
        return;
    }

    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        goto done;
    }

    /* Put the decoded picture into a game surface and let the game's blitter
     * place it: this is init_surface + blit_engine, not a port-side copy. */
    {
        unsigned size = (unsigned)(pic.width * pic.height);
        unsigned char **handle = mem_alloc(size);
        int dx;
        int dy;

        if (handle == NULL) {
            fprintf(stderr, "out of memory for the picture\n");
            goto done;
        }
        memcpy(*handle, pic.pixels, size);
        init_surface(&src, handle, 0, 0, (short)pic.width, (short)pic.height, size);

        clear_screen(0);
        dx = (SCREEN_W - pic.width) / 2;
        dy = (SCREEN_H - pic.height) / 2;
        if (dx < 0)
            dx = 0;
        if (dy < 0)
            dy = 0;
        blit_engine(0, &src, 0, 0, (short)(pic.width - 1), (short)(pic.height - 1),
                    &screen_surface, (short)dx, (short)dy);
        release_surface_pixels(&src);
    }

    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    start_ms = platform->ticks_ms();

    for (;;) {
        running = platform->poll(&in);
        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }

    printf("frames=%d checksum=%016llx\n", frames,
           (unsigned long long)frame_checksum(&screen));
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);

done:
    game_video_shutdown();
    sc3_picture_free(&pic);
    sc3_pic_close(&file);
    platform->shutdown();
}

/* Plays a sprite sequence out of one of the player's .PIC packs: the game's
 * load_sprite_sequence, draw_sprite and blit_clipped do the work; the loop only
 * paces the frames. */
static void run_sprites(const sc3_platform *platform, const char *data_dir, int pack, int index,
                        int count, int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    struct sprite spr;
    struct rect r;
    char err[256];
    unsigned id = ((unsigned)pack << 16) | (unsigned)index;
    int loaded;
    int frames = 0;
    int running;
    uint32_t start_ms;
    int i;

    game_files_set_data_dir(data_dir);
    spr = sprite_init();
    if (count > 1) {
        loaded = load_sprite_sequence(&spr, id, count, 1);
    } else {
        loaded = load_sprite(&spr, id) ? 1 : 0;
    }
    if (loaded == 0) {
        fprintf(stderr, "cannot load sprites: pack %d record %d (data dir '%s')\n",
                pack, index, game_files_data_dir());
        return;
    }
    sprite_get_rect(&spr, &r);
    printf("pack %d record %d: %d frame(s), %dx%d, mode %d\n", pack, index, loaded,
           (int)r.w, (int)r.h, (int)spr.mode);

    /* The pack's palette is 6-bit, exactly as read_picture_header left it. */
    sc3_palette_black(&pal);
    for (i = 0; i < 256; i++)
        sc3_palette_set(&pal, i, palette_lut[i * 3], palette_lut[i * 3 + 1],
                        palette_lut[i * 3 + 2]);

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - sprites";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 30)
                              : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sprite_free(&spr);
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        goto done;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);

    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    start_ms = platform->ticks_ms();

    for (;;) {
        uint32_t frame_start;
        uint32_t spent;

        running = platform->poll(&in);
        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;

        frame_start = platform->ticks_ms();
        clear_screen(0);
        sprite_get_rect(&spr, &r);
        draw_sprite_at(&spr, (short)((SCREEN_W - r.w) / 2), (short)((SCREEN_H - r.h) / 2));
        platform->present(&screen, &pal);
        frames++;

        if (max_frames > 0 && frames >= max_frames)
            break;
        spent = platform->ticks_ms() - frame_start;
        if (strcmp(platform->name, "null") != 0 && spent < (uint32_t)SC3_FRAME_MS)
            platform->sleep_ms((uint32_t)SC3_FRAME_MS - spent);
    }

    printf("frames=%d checksum=%016llx\n", frames,
           (unsigned long long)frame_checksum(&screen));
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);

done:
    (void)start_ms;
    game_video_shutdown();
    sprite_free(&spr);
    platform->shutdown();
}

/* Draws text with the game's own font module: init_text_system, load_font,
 * draw_text, draw_glyph, the outline and the shadowed variant. */
static void run_text(const sc3_platform *platform, const char *game_dir, const char *text,
                     int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    char err[256];
    int frames = 0;
    int running;
    int i;
    int lit = 0;
    unsigned char *shown = (unsigned char *)text;

    game_files_set_game_dir(game_dir);

    /* The text database, so '@N' can resolve record N of SC3STR.DAT. */
    {
        char dbpath[SC3_PATH_MAX];
        char dberr[256];

        dberr[0] = '\0';
        if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") >= 0
                && text_database_open(dbpath, dberr, sizeof(dberr)) == 0) {
            printf("text database: %d segment(s), %d string(s)\n",
                   sc3_strdat_segments(text_database()),
                   sc3_strdat_records(text_database(), 0));
            if (text[0] == '@') {
                unsigned char *t = text_get(SC3_TEXT_ID(0, atoi(text + 1)));

                if (t != NULL)
                    shown = t;
                else
                    fprintf(stderr, "text record %s not found\n", text + 1);
            }
        } else if (dberr[0] != '\0') {
            printf("text database: %s\n", dberr);
        }
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - text";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 10)
                              : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    demo_build_palette(&pal);

    init_text_system();
    printf("font %d: %d..%d, %d bytes/row, leading %d, %s\n", (int)cur_font->id,
           (int)cur_font->first, (int)cur_font->last, (int)cur_font->row_bytes,
           (int)cur_font->leading, cur_font->width < 0 ? "proportional" : "fixed width");
    if (cur_font->id == -1)
        fprintf(stderr, "warning: no .FNT found, the built-in font prints to stderr\n");

    clear_screen(0);
    set_text_colors(15, -1);
    set_text_pos(20, 20);
    draw_text((unsigned char *)"Star Control 3 - portable text");
    set_text_colors(23, -1);
    set_text_pos(20, 40);
    draw_text(shown);

    set_text_outline_color(4);
    set_text_pos(20, 70);
    draw_text(shown);
    set_text_outline_color(-1);

    draw_text_shadowed(14, 20, 100, shown);

    load_font(2);
    set_text_colors(11, -1);
    set_text_pos(20, 130);
    draw_text(shown);
    load_font(0);

    for (i = 0; i < SCREEN_W * SCREEN_H; i++)
        lit += (*screen_surface.pixels)[i] != 0 ? 1 : 0;
    printf("drawn pixels=%d\n", lit);

    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    for (;;) {
        running = platform->poll(&in);
        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }
    printf("frames=%d checksum=%016llx\n", frames,
           (unsigned long long)frame_checksum(&screen));
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);

    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
}

/* The text context band of the orbit screen - `push_text_context(3, 0xB4, 0x255,
 * 0xE7)` in docs/subsystems/screens.md, 594 x 51 pixels - filled through the
 * ported text_context_write: the panel, word wrap, the hard line breaks and the
 * "- MORE -" pause, all from the game's own code. */
static void run_tctx(const sc3_platform *platform, const char *game_dir, int text_index,
                     int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    unsigned char *text = NULL;
    char dbpath[SC3_PATH_MAX];
    char err[256];
    int n, cells;
    int frames = 0;
    int running;

    game_files_set_game_dir(game_dir);

    err[0] = '\0';
    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") >= 0
            && text_database_open(dbpath, err, sizeof(err)) == 0)
        text = text_get(SC3_TEXT_ID(0, (unsigned)text_index));
    if (text == NULL) {
        fprintf(stderr, "text record %d not found: SC3STR.DAT must be next to SC3.EXE\n",
                text_index);
        return;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - text contexts";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 10) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    demo_build_palette(&pal);

    clear_screen(1);
    init_text_system();
    reset_box_colors();
    text_contexts_reset();

    /* the band, exactly as orbvbld.c (../src/orbvbld.c line 95) asks for it:
     * push_text_context(3, 0xB4, 0x255, 0xE7), then font 1, foreground 15,
     * background 0 */
    n = push_text_context(3, 180, 597, 231);
    set_text_context(n, 1, 15, 0);
    if (cur_font->id != 1) {
        fprintf(stderr, "font 1 not found, using font 0\n");
        set_text_context(n, 0, 15, 0);
    }
    text_context_set_more();                    /* arm the "- MORE -" pause */
    cells = text_context_write(n, text);
    printf("text context %d: %d cells, cursor %d,%d, regions %d, page breaks %d\n", n, cells,
           ctx_cur_x[n], ctx_cur_y[n], text_region_count(n), hook_text_pages);

    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    for (;;) {
        running = platform->poll(&in);
        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }
    printf("frames=%d checksum=%016llx\n", frames,
           (unsigned long long)frame_checksum(&screen));
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);

    text_contexts_close(0);
    text_database_close();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
}

/* Walks a conversation of the game's dialogue tree.  The tree, the text ids and
 * the transitions are the game's own (`dialog_run_tree`, `choice_follow`,
 * `dialog_say_line`, all ported); only the answer list is a stand-in, because the
 * widget layer of the dialog screen is not ported: the walk takes the first
 * answer that has not been asked yet, so it explores the whole conversation. */
static int dialog_lines;

static void dialog_trace_line(unsigned short node, const char *text)
{
    dialog_lines++;
    printf("node %4u (portrait %2d): %s\n", (unsigned)node, (int)choice_get_portrait(node),
           text != NULL ? text : "<computed text: needs the per-race slots>");
}

static unsigned short dialog_choose(unsigned short list, int count)
{
    const char *answer;
    unsigned short pick = 0xFFFFu;
    int i;

    printf("  [list 0x%04X: %d answer(s)]\n", (unsigned)list, count);
    for (i = 0; i < count; i++) {
        answer = dialog_answer_text(list, (unsigned short)i);
        printf("    %2d.%s %s\n", i + 1, choice_is_asked(list, (unsigned short)i) ? " (asked)" : "",
               answer != NULL ? answer : "<computed>");
    }
    /* The rule the answer list of the original follows
     * (`../src/wip/dlglist.c:58-89`): a row exists for an answer that is
     * **selected**, and "asked" only changes its colour - an asked answer stays
     * clickable, so "everything was asked already" is not a dead end.  The walk
     * used to take the first *unasked* answer and stop when there was none, which
     * is not a rule the game has. */
    for (i = 0; i < count; i++) {
        if (choice_is_selected(list, (unsigned short)i)
                && !choice_is_asked(list, (unsigned short)i)) {
            pick = (unsigned short)i;
            break;
        }
    }
    if (pick == 0xFFFFu) {
        for (i = 0; i < count; i++) {
            if (choice_is_selected(list, (unsigned short)i)) {
                pick = (unsigned short)i;
                break;
            }
        }
    }
    if (pick != 0xFFFFu)
        printf("  > takes answer %d\n", pick + 1);
    return pick;
}

/* The pump the dialogue's event loop needs: `ui_get_event` calls it whenever it
 * has nothing to report, exactly where the original's event loop would have been
 * serviced by the mouse cursor timer. */
typedef struct dialog_pump {
    const sc3_platform *platform;
    const sc3_surface *screen;
    const sc3_palette *pal;
    sc3_input in;
    int frames;
    int max_frames;
} dialog_pump;

static dialog_pump g_pump;

/* headless: there is nothing to service, but the dialogue must not wait for a
 * key nobody is going to press - every pump "presses" Space.  (Space, not Enter:
 * the menu's keyboard handler turns Enter into "press the entry under the
 * cursor", so a pump that typed Enter re-pressed New Game every third menu
 * frame and ran the game a hundred times per `--play` run.  Space skips a
 * movie or a conversation's line, and the menu ignores it.) */
static int dialog_pump_headless(void)
{
    input_scan_code(SC3_SCAN_SPACE);
    input_scan_code(SC3_SCAN_SPACE | 0x80);
    return 1;
}

static int dialog_pump_window(void)
{
    if (g_pump.platform == NULL)
        return 0;
    if (!g_pump.platform->poll(&g_pump.in) || g_pump.in.quit)
        return 0;
    input_frame(&g_pump.in);
    sc3_clock_update(g_pump.platform->ticks_ms());
    palette_from_lut((sc3_palette *)g_pump.pal);
    g_pump.platform->present(g_pump.screen, g_pump.pal);
    g_pump.frames++;
    return 1;
}

/* `--nested`: the conversation a *unit* opens over the current screen (the
 * ICOM/thresher path, `../src/artverb1.c:90`), as opposed to the full dialogue
 * screen `race_dialog_start` puts up. */
int want_nested;

static void run_dialog(const sc3_platform *platform, const char *game_dir, const char *exe_path,
                       int node, int race, int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_data data;
    char dbpath[SC3_PATH_MAX];
    char dialog_end_path[SC3_PATH_MAX];  /* the walk's last frame: "<dump>.end" */
    char err[256];

    game_files_set_game_dir(game_dir);
    err[0] = '\0';
    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") < 0
            || !sc3_file_exists(dbpath)) {
        fprintf(stderr, "dialogue: %s not found (game dir '%s')\n", dbpath, game_dir);
        return;
    }
    err[0] = '\0';
    if (text_database_open(dbpath, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        text_database_close();
        return;
    }
    /* Every module that reads the image - the same list the game's start-up
     * uses (`sc3_worlds_bind`).  This walk used to bind three of them by hand,
     * and a race whose conversation asks the fleet directory died on the melee
     * module's NULL image (`0x0C1968` through `MELEE_AT`). */
    err[0] = '\0';
    if (sc3_worlds_bind(&data, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (dialog_init(&data) != 0) {
        fprintf(stderr, "the dialogue tables are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    /* the head animates: `dialog_init` writes the flag off as a module default,
     * so the game turns it on *after* the init (`game_startup.c:386`) - this
     * driver never did, which is why a headless walk of a conversation played no
     * clip at all and the "the frame of the screen is flooded by the clip's
     * palette" defect could not be seen here. */
    dialog_set_clips(1);

    /* a frame buffer, because dialog_say_line draws its line into one */
    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - dialogue";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 1) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    /* the dialogue screen paints its own colours into palette_lut (dlgeng.c
     * rewrites 0xFC..0xFF before every line), so present that, not a stand-in */
    reset_palette_lut();
    palette_set_defaults();
    palette_from_lut(&pal);
    clear_screen(0);
    init_text_system();
    hooks_reset();
    dialog_lines = 0;
    if (input_init(&data) != 0) {
        fprintf(stderr, "the key tables are not in this SC3.EXE\n");
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    dialog_set_trace(dialog_trace_line);
    /* The frame a player sees *while the head animates*: the clip's palette chunk
     * must not keep the dialogue's low entries (it did - the frame around the
     * head went black, or blue).  `dialog_clip_set_after` is the original's own
     * hook for a clip frame (`../src/dlgclip.c:166-174`), so the dump is taken
     * inside the animation, not after the conversation. */
    if (dump_path != NULL && strcmp(platform->name, "null") == 0) {
        g_dialog_dump.screen = &screen;
        g_dialog_dump.pal = &pal;
        g_dialog_dump.path = dump_path;
        dialog_clip_set_after(dialog_dump_after_clip_frame);
    }
    printf("race %d, starting at node %d\n", race, node);
    if (strcmp(platform->name, "null") == 0) {
        /* headless: the walker asks the answers itself and "presses" Enter when
         * the dialogue waits, so the whole conversation prints and terminates */
        dialog_set_chooser(dialog_choose);
        input_set_pump(dialog_pump_headless);
    } else {
        /* a window: the ported answer-list screen, the player's own keys */
        g_pump.platform = platform;
        g_pump.screen = &screen;
        g_pump.pal = &pal;
        g_pump.max_frames = max_frames;
        g_pump.frames = 0;
        memset(&g_pump.in, 0, sizeof(g_pump.in));
        sc3_clock_reset(platform->ticks_ms());
        input_set_pump(dialog_pump_window);
        input_frame(&g_pump.in);
    }
    /* the dialogue screen's rectangles, flags and portrait key for this race.
     * `dialog_palette_save` is what the game's `init_game_subsystems` calls:
     * without it the saved palette is zeros and the background picture renders
     * black (the head loads its own palette over it, which is why only the head
     * showed). */
    dialog_palette_save();
    /* `--nested`: the conversation a *unit* opens over the screen, the way the
     * ICOM/thresher one does (`../src/artverb1.c:90` -> `dialog_run_nested(10,
     * 0x54C)`).  The nested path skips `dialog_redraw` (the screen under it is
     * whatever was up) and sets its own rects, so it is the path the reported
     * "ICOM's second reply is black" comes from. */
    if (want_nested)
        dialog_run_nested((signed char)race, (unsigned short)node);
    else
        race_dialog_start((signed char)race, (unsigned short)node);
    /* The screen the dialogue just put up - the background picture, its frame
     * and the head - as `.open`; then one clip of the animation, whose first
     * frame the hook above dumps under the dump's own name; the end of the walk
     * gets `.end`. */
    if (dump_path != NULL) {
        char open_path[SC3_PATH_MAX];
        int clip;

        palette_from_lut(&pal);
        snprintf(open_path, sizeof(open_path), "%s.open", dump_path);
        frame_dump(&screen, &pal, open_path);
        /* the animation itself, driven from here: the walk below answers every
         * line at once, so its idle clips (2 500 ms of clock each) never reach a
         * frame.  This plays the race's own clip and the hook takes the frame
         * inside it - the moment the frame around the head used to go black. */
        clip = dialog_clip_find((signed char)race, dialog_portrait_key, dialog_portrait_key, 0, 0);
        if (clip >= 0) {
            set_viewport(dialog_viewport_x, dialog_viewport_y);
            dialog_clip_play(dialog_clip_table[clip].clip);
            dialog_draw_portrait(dialog_portrait_index((signed char)race,
                                                       dialog_portrait_key));
            if (g_dialog_dump.path != NULL) {
                /* no clip frame came (no .Q in this data set): the opening frame
                 * is the answer then */
                palette_from_lut(&pal);
                frame_dump(&screen, &pal, g_dialog_dump.path);
                g_dialog_dump.path = NULL;
                dialog_clip_set_after(NULL);
            }
        } else {
            palette_from_lut(&pal);
            frame_dump(&screen, &pal, g_dialog_dump.path != NULL ? g_dialog_dump.path
                                                                 : open_path);
            g_dialog_dump.path = NULL;
            dialog_clip_set_after(NULL);
        }
        snprintf(dialog_end_path, sizeof(dialog_end_path), "%s.end", dump_path);
        dump_path = dialog_end_path;      /* used after this block: not a local of it */
    }
    dialog_run_tree((unsigned short)node);
    printf("end: %d line(s) said, %d answer list(s) asked, %d callback(s) that need the "
           "per-race slots\n", dialog_lines, hook_dialog_choices, hook_dialog_slots);

    if (dump_path != NULL) {
        sc3_input in;
        int running;
        int frames = 0;

        memset(&in, 0, sizeof(in));
        sc3_clock_reset(platform->ticks_ms());
        for (;;) {
            running = platform->poll(&in);
            sc3_clock_update(platform->ticks_ms());
            if (!running || in.quit)
                break;
            palette_from_lut(&pal);
            platform->present(&screen, &pal);
            frames++;
            if (max_frames > 0 && frames >= max_frames)
                break;
            platform->sleep_ms(SC3_FRAME_MS);
        }
        frame_dump(&screen, &pal, dump_path);
    }

    input_set_pump(NULL);
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    sc3_data_close(&data);
    text_database_close();
}

/* The orbit view of one planet: system -> orbit -> the planet's dialogue.
 * `--orbit --planet N` opens it; in a window Enter starts the dialogue of the
 * colony's race, and `--frames N` closes it after N frames.
 *
 * `--orbit-verb VA` is the *player's own* way into a conversation: the orbit view
 * is open, `orbit_planet` is set, and the object verb at VA is run as the slot
 * menu runs it (`art_verb_run(va, 1)`, the mode `../src/artverb1.c` uses for "Talk
 * to").  It is the route this project could not drive headless until 2026-11-27,
 * and it is how ICOM's conversation (`0x29C90`, `obj_verb_icom_talk` ->
 * `race_dialog_start(11, 0xD2B)`) is reached with the orbit screen under it. */
static unsigned int orbit_verb_va;

static void run_orbit(const sc3_platform *platform, const char *data_dir, const char *game_dir,
                      const char *exe_path, int planet, int system, int claim_race, int race,
                      int orbit_dialog_id, int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_data data;
    sc3_input in;
    char dbpath[SC3_PATH_MAX];
    char err[256];
    int frames = 0;
    int pressed_was = 0;

    game_files_set_game_dir(game_dir);
    /* The view draws from the picture packs of the CD and is meant for a window:
     * headless it would build the widgets and never present them. */
    if (data_dir != NULL) {
        game_files_set_data_dir(data_dir);
    }
    err[0] = '\0';
    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") < 0
            || !sc3_file_exists(dbpath)) {
        fprintf(stderr, "orbit: %s not found (game dir '%s')\n", dbpath, game_dir);
        return;
    }
    err[0] = '\0';
    if (text_database_open(dbpath, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        text_database_close();
        return;
    }
    random_init_world(&data);
    plasma_init_world(&data);        /* the surface map's variables, 0x0B0D6C.. */
    if (world_init(&data) != 0 || objects_init_world(&data) != 0) {
        fprintf(stderr, "orbit: the world tables are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    /* ../src/iface.c: what `init_game_subsystems` (0x14890) does once at
     * start-up: the planet bounds the surface and the temperature use */
    planet_compute_bounds();
    if (colony_init_world(&data) != 0 || fleet_init_world(&data) != 0) {
        fprintf(stderr, "orbit: the colony or fleet tables are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (dialog_init(&data) != 0 || orbit_init(&data) != 0) {
        fprintf(stderr, "orbit: the dialogue or the orbit templates are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - orbit";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 1) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    if (data_dir != NULL) {
        /* the game's own palette: the grey ramp of sprite.c, and the ranges the
         * picture loads then replace on top of it */
        reset_palette_lut();
        palette_set_defaults();
        palette_from_lut(&pal);
    } else {
        demo_build_palette(&pal);
    }
    clear_screen(0);
    init_text_system();
    hooks_reset();
    if (input_init(&data) != 0) {
        fprintf(stderr, "the key tables are not in this SC3.EXE\n");
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (gui_init() != 0) {
        fprintf(stderr, "out of memory\n");
        input_reset();
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (data_dir == NULL) {
        /* without the picture packs of the CD the widgets must not draw: the
         * failed loads leave empty sprites.  The structure is still built. */
        fprintf(stderr, "orbit: no --data: the view is built but not drawn\n");
        gui_set_draw_enabled(0);
    }

    /* `--system N` reaches the orbit the way the game does: through the system.
     * The first planet of the system is the one visited. */
    if (planet < 0 && system >= 0) {
        int first = system_get_first_planet((short)system);
        int count = system_get_planet_count((short)system);

        if (count <= 0) {
            fprintf(stderr, "orbit: system %d has no planets\n", system);
            gui_shutdown();
            input_reset();
            font_cache_free_all();
            game_video_shutdown();
            platform->shutdown();
            sc3_data_close(&data);
            text_database_close();
            return;
        }
        planet = first;
        printf("orbit: system %d (%s) -> planet %d of %d\n", system,
               system_name((short)system), planet, count);
    }
    if (planet < 0) {
        fprintf(stderr, "orbit: give --planet N or --system N\n");
        gui_shutdown();
        input_reset();
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }

    /* `--orbit-dialog N` needs a colony, the fleets and the slots of the view to
     * be the game's own, so it runs the scenario the game starts with (the 26
     * colonies and 101 fleets) unless `--claim` already founded one. */
    if (orbit_dialog_id > 0) {
        hooks_seed_rng(1);
        colonies_init_scenario();
        fleets_init_scenario();
        if (claim_race < 0) {
            int i;

            for (i = 0; i < colony_count; i++) {
                if (colony_list[i].planet == (short)planet) {
                    claim_race = -2;    /* already there: do not found another */
                    break;
                }
            }
        }
    }

    /* `--claim R` founds a colony of race R on the planet first, so the screen
     * has something to show and Enter has someone to talk to (the game's own
     * `colony_create`). */
    if (claim_race >= 0) {
        struct colony *c = colony_find((short)planet);

        if (c == NULL) {
            c = colony_create((short)planet, (signed char)claim_race, 100);
            /* The player founds it, which is what `orbit_open_create_colony`
             * does right after its own `colony_create`: the side is the player's
             * (0), not the race's class. */
            if (c != NULL)
                c->side = 0;
            printf("orbit: claimed planet %d for race %d: %s\n", planet, claim_race,
                   c != NULL ? "colony founded" : "the colony table is full");
        } else {
            printf("orbit: planet %d already has a colony of race %d\n", planet, (int)c->race);
        }
    }

    /* The plasma seed is `current_system * 0xE1 + orbit_planet` (0x1DED0); the
     * original's galaxy map keeps `current_system` (0x0B4850) up to date as the
     * player flies, and the galaxy map is not ported - so the driver sets it to
     * the system of the planet it orbits. */
    if (current_system_ptr() != NULL)
        *current_system_ptr() = (short)planet_get_system((short)planet);

    orbit_enter_planet((short)planet);
    orbit_view_open();

    {
        struct colony *c = colony_find((short)planet);

        printf("orbit: planet %d, widgets %d+%d+%d+%d, colony %s\n", planet,
               widget1_count(), widget2_count(), widget3_count(), widget4_count(),
               c != NULL ? "yes" : "no");
    }

    /* `--orbit-dialog N` opens one of the view's dialogs the way its own widget
     * event does, so its frame can be dumped: 1 the RU transfer, 3 the crew
     * transfer, 5 a race's crew transfer, 6 a ship's crew, 10 the colony's
     * transfer, 11 the dig site's.  7 (the starbase upgrades) and 8/9 (a new
     * colony or dig site) need slots or a marker the driver does not fake. */
    if (orbit_dialog_id > 0) {
        struct ui_event de;

        memset(&de, 0, sizeof(de));
        de.type = SC3_EV_WIDGET;
        de.key = 4;
        de.pos.x = 0x140;
        de.pos.y = 0x140;
        switch (orbit_dialog_id) {
        case 1:
            de.f8 = 0;
            orbit_transfer_click(&de);
            break;
        case 3:
            de.f8 = 2;
            orbit_transfer_click(&de);
            break;
        case 5:
            de.f8 = 0x11;
            orbit_action_click(&de);
            break;
        case 6:
            de.f8 = 0x22;
            orbit_open_ship_crew(&de);
            break;
        case 10:
        case 11:
            de.f8 = orbit_dialog_id == 10 ? 0x44 : 0x45;
            orbit_open_site_transfer(&de);
            break;
        default:
            printf("orbit: there is no dialog %d the driver can open\n", orbit_dialog_id);
            break;
        }
        printf("orbit: dialog asked for %d, opened %d, %d+%d+%d rows\n", orbit_dialog_id,
               orbit_dialog, widget2_count(), widget3_count(), widget5_count());
        orbit_view_redraw();
    }

    if (race >= 0) {
        /* the orbit screen's way into the dialogue: the race's conversation,
         * walked headless by the port's own chooser */
        dialog_set_trace(dialog_trace_line);
        if (strcmp(platform->name, "null") == 0) {
            dialog_set_chooser(dialog_choose);
            input_set_pump(dialog_pump_headless);
        }
        dialog_lines = 0;
        hooks_reset();
        dialog_palette_save();          /* the game's init_game_subsystems does it */
        race_dialog_start((signed char)race, 0xFFFFu);
        dialog_run_tree(0xFFFFu);
        input_set_pump(NULL);
        dialog_set_chooser(NULL);
        printf("orbit: the dialogue of race %d: %d line(s)\n", race, dialog_lines);

    }

    /* `--orbit-verb VA`: the unit's own "Talk to", with the orbit view open.
     * The verb runs the conversation itself (`race_dialog_start` -> the slot's
     * `run` -> `dialog_run_tree`), so the walk happens inside the call. */
    if (orbit_verb_va != 0) {
        char *label = art_verb_run(orbit_verb_va, 0);

        printf("orbit: verb %#x is \"%s\"\n", orbit_verb_va, label != NULL ? label : "");
        dialog_set_trace(dialog_trace_line);
        if (strcmp(platform->name, "null") == 0) {
            dialog_set_chooser(dialog_choose);
            input_set_pump(dialog_pump_headless);
        }
        dialog_lines = 0;
        hooks_reset();
        dialog_palette_save();          /* the game's init_game_subsystems does it */
        art_verb_run(orbit_verb_va, 1);
        input_set_pump(NULL);
        dialog_set_chooser(NULL);
        printf("orbit: the verb's dialogue: %d line(s), %d choice list(s)\n", dialog_lines,
               hook_dialog_choices);
        orbit_view_redraw();
    }
    memset(&in, 0, sizeof(in));

    for (;;) {
        struct gui_event e;
        int running = platform->poll(&in);
        short mx = 0, my = 0;
        int k;

        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        input_frame(&in);
        mouse_get_state(&mx, &my);
        memset(&e, 0, sizeof(e));
        if ((in.mouse_buttons & 1) && !pressed_was) {
            e.type = 4;
            e.key = 1;
        } else if (!(in.mouse_buttons & 1) && pressed_was) {
            e.type = 8;
            e.key = 1;
        } else {
            e.type = 2;
            e.key = 0;
        }
        e.x = mx;
        e.y = my;
        gui_dispatch_event(&e);
        pressed_was = (in.mouse_buttons & 1) != 0;
        /* Enter starts the dialogue of the planet's colony, Esc leaves */
        while ((k = poll_key()) != 0) {
            if (k == 27) {
                in.quit = 1;
            } else if (k == 13) {
                struct colony *c = colony_find((short)planet);

                if (c != NULL) {
                    dialog_set_trace(dialog_trace_line);
                    race_dialog_start(c->race, 0xFFFFu);
                    dialog_run_tree(0xFFFFu);
                    printf("orbit: the dialogue of race %d ended (%d line(s))\n",
                           (int)c->race, dialog_lines);
                }
            }
        }
        orbit_view_redraw();
        if (data_dir != NULL)
            palette_from_lut(&pal);
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }

    if (dump_path != NULL) {
        if (data_dir != NULL)
            palette_from_lut(&pal);
        frame_dump(&screen, &pal, dump_path);
    }

    orbit_view_close();
    gui_shutdown();
    input_set_pump(NULL);
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    sc3_data_close(&data);
    text_database_close();
}
/* The system screen of one system: the planets on the background art of the
 * system type, the labels in the left column and the radar that doubles as the
 * flight console.  A left click on a planet - on the art above y=0xEF or on the
 * radar left of x=0xEC - picks it (`system_view_pick_planet`,
 * `system_view_pick_radar_planet`); the driver then opens that planet's orbit
 * view, which is the arrival path of the original without the flight. */
/* `--orbit-at N`: the planet the command fleet is standing at, i.e. the game's
 * `orbit_planet` - the one the system screen draws *turning*.  It is set here
 * rather than taken from `--pick`, which leaves the screen for the orbit view. */
int orbit_at_planet = -1;

static void run_system_screen(const sc3_platform *platform, const char *data_dir,
                              const char *game_dir, const char *exe_path, int system, int pick,
                              int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_data data;
    sc3_input in;
    char dbpath[SC3_PATH_MAX];
    char err[256];
    int frames = 0;
    int pressed_was = 0;
    int chosen = -1;
    int k;

    if (system < 0 || system >= SC3_SYSTEM_COUNT) {
        fprintf(stderr, "system-screen: system %d is not a system (0..%d)\n", system,
                SC3_SYSTEM_COUNT - 1);
        return;
    }
    game_files_set_game_dir(game_dir);
    if (data_dir != NULL)
        game_files_set_data_dir(data_dir);
    err[0] = '\0';
    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") < 0
            || !sc3_file_exists(dbpath)) {
        fprintf(stderr, "system-screen: %s not found (game dir '%s')\n", dbpath, game_dir);
        return;
    }
    err[0] = '\0';
    if (text_database_open(dbpath, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        text_database_close();
        return;
    }
    random_init_world(&data);
    plasma_init_world(&data);
    if (world_init(&data) != 0 || objects_init_world(&data) != 0) {
        fprintf(stderr, "system-screen: the world tables are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    planet_compute_bounds();
    if (colony_init_world(&data) != 0 || fleet_init_world(&data) != 0) {
        fprintf(stderr, "system-screen: the colony or fleet tables are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (orbit_init(&data) != 0 || system_view_init_world(&data) != 0) {
        fprintf(stderr, "system-screen: the templates of the screen are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - system";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 1) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    reset_palette_lut();
    palette_set_defaults();
    clear_screen(0);
    init_text_system();
    hooks_reset();
    if (input_init(&data) != 0) {
        fprintf(stderr, "system-screen: the key tables are not in this SC3.EXE\n");
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (gui_init() != 0) {
        fprintf(stderr, "out of memory\n");
        input_reset();
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (data_dir == NULL) {
        fprintf(stderr, "system-screen: no --data: the view is built but not drawn\n");
        gui_set_draw_enabled(0);
    }

    *current_system_ptr() = (short)system;
    /* the world a new game starts with: the 26 colonies and the fleets of the
     * scenario (the same calls `--colonies` and `--fleets` make) */
    hooks_reset();
    hooks_seed_rng(1);
    colonies_init_scenario();
    fleets_init_scenario();
    system_view_open();
    if (orbit_at_planet >= 0) {
        /* the fleet standing at a planet: `planet_draw_orbit_anim` only turns the
         * planet `orbit_planet` names, so without this a headless run can never
         * see the rotation at all */
        *orbit_planet_ptr() = (short)orbit_at_planet;
        printf("system-screen: the fleet is at planet %d (%s) - it turns\n", orbit_at_planet,
               planet_format_name((short)orbit_at_planet));
    }
    printf("system-screen: system %d (%s), planets %d..%d, %d orbit(s)\n", system,
           system_name((short)system), (int)system_view_first_planet(),
           (int)system_view_last_planet(), system_view_visible_count());
    printf("system-screen: fleet window: mode %d, fleet %d, %d column(s), %d ship(s)\n",
           system_view_window_mode(), *sv_window_fleet_ptr(), system_view_column_count(),
           system_view_grid_ships());

    /* `--pick N` is the click a headless run cannot make: the cursor is put on
     * the planet's centre and the same `system_view_pick_planet` a real click
     * runs decides - so a test drives the hit test and the transition, not a
     * short cut. */
    if (pick >= 0) {
        struct system_planet *pl = system_planet_get((short)pick);

        if (pl != NULL) {
            *system_view_cursor_x_ptr() = pl->x;
            *system_view_cursor_y_ptr() = pl->y;
            system_view_pick_planet();
            if (*system_view_hover_ptr() == (short)pick) {
                chosen = pick;
                printf("system-screen: picked planet %d (%s)\n", chosen,
                       planet_format_name((short)chosen));
            } else {
                fprintf(stderr, "system-screen: planet %d is not under its own centre\n", pick);
            }
        } else {
            fprintf(stderr, "system-screen: planet %d is not in the table\n", pick);
        }
    }

    memset(&in, 0, sizeof(in));
    for (;;) {
        struct gui_event e;
        int running = platform->poll(&in);
        short mx = 0, my = 0;

        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        input_frame(&in);
        mouse_get_state(&mx, &my);
        *system_view_cursor_x_ptr() = mx;
        *system_view_cursor_y_ptr() = my;
        memset(&e, 0, sizeof(e));
        if ((in.mouse_buttons & 1) && !pressed_was) {
            e.type = 4;
            e.key = 1;
        } else if (!(in.mouse_buttons & 1) && pressed_was) {
            e.type = 8;
            e.key = 1;
        } else {
            e.type = 2;
            e.key = 0;
        }
        e.x = mx;
        e.y = my;
        gui_dispatch_event(&e);
        if ((in.mouse_buttons & 1) && !pressed_was) {
            /* the planet branches of `system_view_click`: the art first, then
             * the radar (the fleet window branch is not ported yet) */
            if (my < SC3_SYSTEM_PLANET_AREA)
                system_view_pick_planet();
            else if (mx <= SC3_SYSTEM_RADAR_AREA)
                system_view_pick_radar_planet();
            if (*system_view_hover_ptr() >= 0) {
                chosen = *system_view_hover_ptr();
                printf("system-screen: picked planet %d (%s)\n", chosen,
                       planet_format_name((short)chosen));
                pressed_was = (in.mouse_buttons & 1) != 0;
                break;
            }
        }
        pressed_was = (in.mouse_buttons & 1) != 0;
        while ((k = poll_key()) != 0) {
            if (k == 27)
                in.quit = 1;
        }
        system_view_refresh();
        palette_from_lut(&pal);
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }

    if (dump_path != NULL) {
        palette_from_lut(&pal);
        frame_dump(&screen, &pal, dump_path);
    }

    system_view_close();
    gui_shutdown();
    input_reset();
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    sc3_data_close(&data);
    text_database_close();

    if (chosen >= 0) {
        /* the arrival: the planet becomes the orbit target and the orbit view
         * opens (in the original `fleet_arrive` does this after the flight) */
        printf("system-screen: opening the orbit of planet %d\n", chosen);
        run_orbit(platform, data_dir, game_dir, exe_path, chosen, -1, -1, -1, -1, scale, max_frames,
                  NULL);
    }
}

/* --- --help-screen: the help pages (../src/uihelp*.c) --------------------
 *
 * `--help-screen N` opens the page list `show_help_screen(N)` would play (1 the
 * quadrant/system help of F1, 2 the system interface, 3 the orbit, 4 the
 * colony, 6 the controls, 7 "STAR CONTROL 3 HELP", 8 "MAIN MENU HELP", 9
 * "HYPER MELEE HELP").
 *
 * The screen wants a key for every page and a driver has no hand, so the
 * backend's frame is pumped from `poll_event`'s hook (`input_set_pump`): each
 * poll presents the frame - what a player would be looking at while the help is
 * up - and when the frame budget runs out (or the window closes) it presses Esc,
 * which is how the original's page loop leaves.  `--help-page P` stops at page P
 * and dumps *that* page: the dump is taken inside the pump, because
 * `show_help_screen` puts the saved screen back when it returns.
 */
static const sc3_platform *help_platform;
static sc3_surface *help_screen;
static sc3_palette *help_pal;
static sc3_input *help_input;
static int help_frames;                        /* frames the pump has presented  */
static int help_budget;                        /* frames the pump may run        */
static int help_want_page;                     /* stop (and dump) at this page   */
static int help_dumped;
static int help_leaving;                       /* the Esc has been pressed       */
static const char *help_dump_path;

static void help_press_escape(void)
{
    /* Every call: a page's wait starts with `key_flush`, so the Esc of the last
     * pump may already be gone and the next wait would spin for ever. */
    sc3_input_push_key(help_input, SC3_SCAN_ESC);
    sc3_input_push_key(help_input, SC3_SCAN_ESC | 0x80);
    input_frame(help_input);
}

static int help_pump(void)
{
    int running = help_platform->poll(help_input);

    sc3_clock_update(help_platform->ticks_ms());
    input_frame(help_input);
    help_frames++;
    palette_from_lut(help_pal);
    help_platform->present(help_screen, help_pal);
    if (!help_dumped && help_dump_path != NULL && help_want_page > 0
            && game_uihelp_pages_played >= help_want_page) {
        help_dumped = 1;
        frame_dump(help_screen, help_pal, help_dump_path);
        help_leaving = 1;
    }
    if (!running || help_input->quit
            || (help_budget > 0 && help_frames >= help_budget))
        help_leaving = 1;
    if (help_leaving)
        help_press_escape();
    return running;
}

static void run_help_screen(const sc3_platform *platform, const char *data_dir,
                            const char *game_dir, const char *exe_path, int which, int page,
                            int scale, int max_frames, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_data data;
    sc3_input in;
    char err[256];

    game_files_set_game_dir(game_dir);
    if (data_dir != NULL)
        game_files_set_data_dir(data_dir);
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    if (game_uihelp_init_world(&data) != 0) {
        fprintf(stderr, "help-screen: the pages are not in this SC3.EXE\n");
        sc3_data_close(&data);
        return;
    }
    {   /* the list `which` names, before anything is drawn */
        const struct help_page *pages;
        int count = 0;

        pages = game_uihelp_pages((char)which, &count);
        if (pages == NULL) {
            fprintf(stderr, "help-screen: %d is not a help (1, 2, 3, 4, 6, 7, 8, 9)\n",
                    which);
            sc3_data_close(&data);
            return;
        }
        printf("help-screen: %d, %d page(s)\n", which, count);
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - help";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 1) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        sc3_data_close(&data);
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    reset_palette_lut();
    palette_set_defaults();
    clear_screen(0);
    init_text_system();
    init_picture_cache();
    hooks_reset();
    if (input_init(&data) != 0) {
        fprintf(stderr, "help-screen: the key tables are not in this SC3.EXE\n");
        picture_cache_flush();
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        return;
    }

    memset(&in, 0, sizeof(in));
    help_platform = platform;
    help_screen = &screen;
    help_pal = &pal;
    help_input = &in;
    help_frames = 0;
    help_dumped = 0;
    help_leaving = 0;
    help_want_page = page;
    help_dump_path = dump_path;
    help_budget = (strcmp(platform->name, "null") == 0)
                      ? (max_frames > 0 ? max_frames : 120) : 0;
    input_set_pump(help_pump);
    show_help_screen((char)which);
    input_set_pump(NULL);
    printf("help-screen: %d page(s) played, %d frame(s) presented, %d picture(s),"
           " %d wait(s)\n", game_uihelp_pages_played, help_frames,
           game_uihelp_pictures, game_uihelp_waits);

    /* The screen restores what was under it, so a frame dumped here is the
     * blank one - unless the pump took it while a page was up (`--help-page`). */
    if (dump_path != NULL && page <= 0) {
        palette_from_lut(&pal);
        frame_dump(&screen, &pal, dump_path);
    }

    input_reset();
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    sc3_data_close(&data);
}

/* The galaxy map: the 132 stars of the image projected onto the screen with the
 * map turning a degree per frame.  A click picks the star nearest to the cursor
 * (the driver's own hit test; the screen's `galaxy_map_handle_event` is not
 * ported yet) and the picked system then opens its system screen - the flight of
 * the original without the fuel. */
static void run_galaxy_map(const sc3_platform *platform, const char *data_dir, const char *game_dir,
                           const char *exe_path, int pick, int scale, int max_frames,
                           const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_data data;
    sc3_input in;
    char dbpath[SC3_PATH_MAX];
    char err[256];
    int frames = 0;
    int pressed_was = 0;
    int chosen = -1;
    int k;

    game_files_set_game_dir(game_dir);
    if (data_dir != NULL)
        game_files_set_data_dir(data_dir);
    err[0] = '\0';
    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") < 0
            || !sc3_file_exists(dbpath)) {
        fprintf(stderr, "galaxy-map: %s not found (game dir '%s')\n", dbpath, game_dir);
        return;
    }
    err[0] = '\0';
    if (text_database_open(dbpath, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        text_database_close();
        return;
    }
    random_init_world(&data);
    if (world_init(&data) != 0) {
        fprintf(stderr, "galaxy-map: the world tables are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (colony_init_world(&data) != 0 || fleet_init_world(&data) != 0
            || objects_init_world(&data) != 0 || galaxy_init_world(&data) != 0) {
        fprintf(stderr, "galaxy-map: the tables of the map are not in this SC3.EXE\n");
        sc3_data_close(&data);
        text_database_close();
        return;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - galaxy";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 1) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    reset_palette_lut();
    palette_set_defaults();
    clear_screen(0);
    init_text_system();
    hooks_reset();
    if (input_init(&data) != 0 || gui_init() != 0) {
        fprintf(stderr, "galaxy-map: the input tables are not in this SC3.EXE\n");
        input_reset();
        font_cache_free_all();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        text_database_close();
        return;
    }
    if (data_dir == NULL) {
        fprintf(stderr, "galaxy-map: no --data: the map is built but not drawn\n");
        gui_set_draw_enabled(0);
    }

    galaxy_map_open();
    printf("galaxy-map: %d systems, %d visible, the turn %d degrees\n",
           SC3_GALAXY_SYSTEM_COUNT, galaxy_visible_count(), *galaxy_angle_ptr());

    if (pick >= 0) {
        const struct galaxy_star *st = galaxy_star_pos(pick);

        if (st != NULL) {
            *galaxy_mouse_x_ptr() = st->x;
            *galaxy_mouse_y_ptr() = st->y;
            if (galaxy_star_at(st->x, st->y, 6) == pick) {
                chosen = pick;
                printf("galaxy-map: picked system %d (%s)\n", chosen, system_name((short)chosen));
            } else {
                fprintf(stderr, "galaxy-map: system %d is not under its own projection\n", pick);
            }
        } else {
            fprintf(stderr, "galaxy-map: system %d is not in the table\n", pick);
        }
    }

    memset(&in, 0, sizeof(in));
    for (;;) {
        struct gui_event e;
        int running = platform->poll(&in);
        short mx = 0, my = 0;
        int star;

        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        input_frame(&in);
        mouse_get_state(&mx, &my);
        *galaxy_mouse_x_ptr() = mx;
        *galaxy_mouse_y_ptr() = my;
        memset(&e, 0, sizeof(e));
        if ((in.mouse_buttons & 1) && !pressed_was) {
            e.type = 4;
            e.key = 1;
        } else if (!(in.mouse_buttons & 1) && pressed_was) {
            e.type = 8;
            e.key = 1;
        } else {
            e.type = 2;
            e.key = 0;
        }
        e.x = mx;
        e.y = my;
        gui_dispatch_event(&e);
        if ((in.mouse_buttons & 1) && !pressed_was) {
            star = galaxy_star_at(mx, my, 6);
            if (star >= 0) {
                chosen = star;
                printf("galaxy-map: picked system %d (%s)\n", chosen, system_name((short)chosen));
                pressed_was = (in.mouse_buttons & 1) != 0;
                break;
            }
        }
        pressed_was = (in.mouse_buttons & 1) != 0;
        while ((k = poll_key()) != 0) {
            if (k == 27)
                in.quit = 1;
        }
        galaxy_map_update();
        galaxy_map_redraw();
        palette_from_lut(&pal);
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }

    if (dump_path != NULL) {
        palette_from_lut(&pal);
        frame_dump(&screen, &pal, dump_path);
    }

    galaxy_map_close();
    gui_shutdown();
    input_reset();
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    sc3_data_close(&data);
    text_database_close();

    if (chosen >= 0) {
        printf("galaxy-map: entering the system screen of system %d\n", chosen);
        run_system_screen(platform, data_dir, game_dir, exe_path, chosen, -1, scale, max_frames,
                          NULL);
    }
}

/* --- the game itself: `--play` ---------------------------------------------
 * `game_interface_loop` (0x14940) is the original's own main loop: it owns the
 * interface mode and hands every event to the screen of that mode, so from here
 * on the screens switch themselves - a click on a star flies the fleet, the
 * panel's buttons change the view, Esc opens the menu and its Quit leaves.
 *
 * The loop is written against `ui_get_event`, which needs *something* to poll
 * the backend, so the driver installs the same pump the dialogue walk uses: it
 * polls, hands the input to the ported keyboard/mouse, presents the frame.  What
 * the loop asks for and the port does not have yet (the sound, the help screen,
 * save/load, the orbit view's sub-dialogs and the galaxy map's INI file) is
 * counted in game_hooks.c - see the header there. */

/* The interval the pump presents a frame at when the backend's clock is a real
 * one (60 Hz: what a screen looks like); the battle has its own 25 fps pace. */
#define PLAY_FRAME_MS 16

typedef struct play_pump {
    const sc3_platform *platform;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    int frames;
    int limit;              /* the driver's frame budget, 0 = none */
    int headless;           /* the null backend: nobody can press anything   */
    uint32_t last_frame_ms; /* when the last frame was presented             */
    const char *dump_path;  /* --dump, taken when --dump-mode says so */
} play_pump;

static play_pump g_play;

/* PORT-ONLY: leaving a *window* run the way the game leaves, instead of freezing it.
 * Every screen loop of the game ends on a key, a click or its own frame budget, and
 * a driver cannot press a key - so a pump that runs out (the window was closed, or
 * `--frames` was spent) hands each loop the budget of one frame, which is the exit
 * the headless runs already use, and stops the interface.  A pump that simply
 * returned 0 left the window alive and dead: no input, no presentation, and - since
 * the port's clock ticks on its own now (sc3_clock_set_source) - nothing that would
 * ever end by itself. */
static int g_play_stopping;

static void play_request_stop(void)
{
    if (g_play_stopping)
        return;
    g_play_stopping = 1;
    interface_loop_set_frame_limit(1);
    main_menu_set_frame_limit(1);
    hyper_melee_set_frame_limit(1);
    melee_ui_set_frame_limit(1);
    interface_stop();
}

static int play_pump_frame(void);

/* PORT-ONLY harness switch: press HyperMelee's Fight key once the screen is up
 * (`--hypermelee-fight`), so a battle can be started without a hand. */
static int g_hm_fight;
static int g_hm_fight_sent;
static int g_hm_clicks;         /* the launch screen's clicks (two players) */

/* PORT-ONLY, and only for the harness (`--hypermelee-fleets`): HyperMelee's Fight is
 * disabled until the fleet directory holds two fleets, and a fresh install ships
 * none - so the switch writes two one-ship fleets exactly the way the editor's Save
 * does (`fleet_roster_add_ship` into the side's roster, then `fleet_save_file`).
 * It has a switch of its own and is never implied by `--hypermelee-fight`: the
 * writing lands in the *game* directory, which on a real install is the player's
 * (and the oracle's reference) - so it is only given to a staged copy. */
static void play_seed_fleets(void)
{
    int side;
    int i;

    if (fleet_dir_has_files())
        return;
    set_save_dir(fleet_dir_name_str());         /* "FLEET", as the screen loads them */
    for (side = 0; side < 2; side++) {
        char *name = *fleet_name_cell();

        if (name == NULL) {
            name = (char *)malloc(0x20);
            if (name == NULL)
                return;
            *fleet_name_cell() = name;
        }
        memset(name, 0, 0x20);
        snprintf(name, 0x20, "PORT FLEET %d", side + 1);
        for (i = 0; i < 25; i++)
            melee_names_ptr()[side][i] = -1;
        for (i = 0; i < 28; i++)
            melee_player_ptr()[side][i] = 0;
        melee_score_ptr()[side] = 0;
        *melee_edit_side_ptr() = (unsigned short)side;
        /* the classes `test_melee_launch_round` flies: 5 for player 1, 7 for player 2 */
        fleet_roster_add_ship((unsigned short)(side == 0 ? 4 : 6));
        fleet_save_file(side, save_file_name(side));
    }
    printf("play: hypermelee: two fleets written to the fleet directory\n");
}

/* NOTE for the next session: the save/load dialogs' own event loops need a hand
 * (the F3 path of `--play --script` gets one from `script_dialog`, which lives in
 * the *script* pump).  A plain `--menu-choice 2` cannot be driven yet: with
 * `save_dialog_set_ask(1)` the picker waits for a click nobody makes, and with 0
 * it answers "no game was loaded" at once (an empty world, "the loop ran 0
 * frame(s)").  A hand was tried here (mouse into the list's first row, Enter, then
 * 'Y' on the confirm box) and hung, so it is out until someone finds out why -
 * the scripted pump is the place to compare against, it does exactly this and
 * works.  Frame-bounded, the failure is at least visible: `--frames N` ends the
 * run and the report says `1 unported call(s)` (the dialog's own counter). */

/* --- `--monkey SEED`: random input for crash hunting (PORT-ONLY) -----------
 * A seeded stream of clicks (held over a few pumps, so the screens see the
 * press and the release - see `script_click`), mouse moves and key presses,
 * played into a `--play` run.  It finds what a player finds by poking around:
 * run it headless under AddressSanitizer for many seeds (`portable_docs/
 * KNOWN-ISSUES.md`, section E).  Every action is a breadcrumb, so a crash
 * report shows the last ones. */
static struct {
    int      on;
    uint32_t seed;
    int      hold;              /* pumps the current button stays down        */
    int      wait;              /* pumps until the next action                */
    int      x, y;
    uint8_t  buttons;
    unsigned actions;
} g_monkey;

static uint32_t monkey_rand(void)
{
    g_monkey.seed = g_monkey.seed * 1103515245u + 12345u;
    return (g_monkey.seed >> 16) & 0x7FFFu;
}

static void monkey_step(sc3_input *in)
{
    /* the keys the screens answer to; Esc and the quit keys are rare on purpose,
     * so a run does not end in the first minute */
    static const uint8_t keys[] = {
        0x1C, 0x39, 0x48, 0x50, 0x4B, 0x4D, 0x0F,               /* Enter Space arrows Tab */
        0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,  /* 1..9 */
        0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43,  /* F1..F9 */
        0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,  /* A B C D E F G H I */
        0x31, 0x18, 0x19, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11,  /* N O P R S T U V W */
        0x15, 0x2C, 0x49, 0x51, 0x47, 0x4F                     /* Y Z PgUp PgDn Home End */
    };

    /* the hand waits for the game itself: the main menu is `--menu-choice`'s */
    if (!g_monkey.on || in == NULL || interface_loop_frames() == 0)
        return;
    in->mouse_x = g_monkey.x;
    in->mouse_y = g_monkey.y;
    if (g_monkey.hold > 0) {
        g_monkey.hold--;
        in->mouse_buttons = g_monkey.buttons;
        return;
    }
    in->mouse_buttons = 0;
    if (g_monkey.wait > 0) {
        g_monkey.wait--;
        return;
    }
    g_monkey.wait = 1 + (int)(monkey_rand() % 8u);
    g_monkey.actions++;
    {
        uint32_t r = monkey_rand() % 1000u;

        if (r < 560) {
            g_monkey.x = (int)(monkey_rand() % 640u);
            g_monkey.y = (int)(monkey_rand() % 480u);
            g_monkey.buttons = (monkey_rand() % 8u) == 0 ? SC3_MOUSE_RIGHT : SC3_MOUSE_LEFT;
            g_monkey.hold = 3 + (int)(monkey_rand() % 6u);
            in->mouse_x = g_monkey.x;
            in->mouse_y = g_monkey.y;
            game_crumb("monkey #%u: %s click at %d,%d", g_monkey.actions,
                       g_monkey.buttons == SC3_MOUSE_RIGHT ? "right" : "left",
                       g_monkey.x, g_monkey.y);
        } else if (r < 700) {
            g_monkey.x = (int)(monkey_rand() % 640u);
            g_monkey.y = (int)(monkey_rand() % 480u);
            game_crumb("monkey #%u: move to %d,%d", g_monkey.actions, g_monkey.x, g_monkey.y);
        } else {
            uint8_t k;

            if (r < 703)
                k = SC3_SCAN_ESC;
            else
                k = keys[monkey_rand() % (uint32_t)(sizeof(keys) / sizeof(keys[0]))];
            sc3_input_push_key(in, k);
            sc3_input_push_key(in, (uint8_t)(k | 0x80));
            game_crumb("monkey #%u: key 0x%02X", g_monkey.actions, (unsigned)k);
        }
    }
}

static int play_pump_frame(void)
{
    static int trace_n;
    const char *trace = getenv("SC3_PLAY_TRACE");
    int stopping = 0;

    if (g_play.platform == NULL)
        return 0;
    /* PORT-ONLY: a help screen's waits are the one wait a headless run cannot
     * leave by itself.  `ui_wait_key_or_timeout(0)` is `while (!poll_event());`,
     * and `poll_event` answers only from a pump that delivers a key or a held
     * button - so the original's first-run help (`main_menu_loop` plays it when
     * the folder holds no save) spun for ever, and with it the documented
     * `--play --menu-choice 1` recipe on any folder without a `*.SAV`.  The
     * screen itself stays authentic - a player clicks it away, and it is the
     * original's own behaviour on a first run - and the driver presses a key for
     * the runs that have nobody at the keyboard, as it already does for the load
     * dialog and the melee screens.  The key is framed here, *before* the budget
     * and stop checks: those return without framing anything, and a help left
     * waiting over a spent budget would never end either. */
    if (g_play.headless && game_uihelp_is_active()) {
        sc3_input_push_key(&g_play.in, SC3_SCAN_SPACE);
        sc3_input_push_key(&g_play.in, (uint8_t)(SC3_SCAN_SPACE | 0x80));
        input_frame(&g_play.in);
    }
    if (g_play.limit > 0 && g_play.frames >= g_play.limit) {
        /* A headless run is bounded by the budgets `run_play` installs, so this is
         * just the end of the pump.  A window run used to be *frozen* here - the
         * pump stopped and with it the input, the clock and the picture - which a
         * player saw as "the game stopped answering"; now it leaves the game. */
        if (g_play.headless)
            return 0;
        play_request_stop();
        stopping = 1;
    }
    if (!g_play.platform->poll(&g_play.in) || g_play.in.quit) {
        /* the window is closing: leave the game the way Quit does, so the run
         * reports and the process ends instead of spinning on a dead window */
        if (!g_play.headless)
            play_request_stop();
        return 0;
    }
    if (stopping) {
        /* The picture and the budget are done, but the *input* is not: the screens
         * that are unwinding have waits of their own that end only when the input
         * is framed (`mouse_wait_release`'s `while (mouse_buttons()) pump();`,
         * the hot keys).  A pump that returned here would spin them for ever. */
        input_frame(&g_play.in);
        return 0;
    }
    /* SC3_PLAY_TRACE=<n>: how far a run got inside the game's own loops - the
     * window runs of this session hung inside one of them with nothing printed at
     * all, because the driver's report is a report and not a trace.  Free when
     * unset. */
    if (trace != NULL && trace_n < atoi(trace)) {
        trace_n++;
        printf("play: pump %d: frames %d, hypermelee %d, melee screens %d, state %d,"
               " fight sent %d, clicks %d\n",
               trace_n, g_play.frames, hyper_melee_frames(), melee_ui_frames(),
               (int)*melee_state_ptr(), g_hm_fight_sent, g_hm_clicks);
    }
    if (g_hm_fight && !g_hm_fight_sent && hyper_melee_frames() > 0) {
        ui_post_event(UI_EVENT_KEY, 'F');
        g_hm_fight_sent = 1;
        printf("play: hypermelee: pressing Fight\n");
    } else if (g_hm_fight && g_hm_clicks < 6 && *melee_state_ptr() == 0
               && melee_ui_frames() > 0 && (g_play.frames % 10) == 0) {
        /* `--hypermelee-fight` continues where Fight leads: both players default to
         * a keyboard (LEGEND.INI has no PLAYERn= line), so each one chooses on the
         * launch screen - a click on slot 0 of their own fleet, posted the way
         * `test_melee_launch_round` does it (the mouse has to be framed first, or
         * `ui_post_event` carries the stack).  A click on the HyperMelee screen
         * itself lands on no button, so the extra ones are harmless. */
        input_frame(&g_play.in);
        mouse_warp((short)(melee_slot_pos[0].x + 1), (short)(melee_slot_pos[0].y + 1));
        ui_post_event(UI_EVENT_BUTTON_DOWN, 1);
        g_hm_clicks++;
        printf("play: hypermelee: clicking slot 0 of the launch screen\n");
    }
    monkey_step(&g_play.in);
    input_frame(&g_play.in);
    sc3_clock_update(g_play.platform->ticks_ms());
    /* The pump is the presenter too, and a screen loop asks it as often as it likes
     * (every `ui_get_event` that finds nothing) - on a real clock that is hundreds
     * of times a second, so the picture would be redrawn far faster than the game
     * runs and `--frames` would be spent in a fraction of a second.  One frame per
     * PLAY_FRAME_MS of the backend's clock is what a screen looks like at 60 Hz, and
     * a *battle* presents through the same pump at its own 25 fps pace
     * (`melee_frame_step`), which is slower and always passes.  The headless
     * backend moves its clock 40 ms per poll, so its runs present (and count) every
     * call, exactly as they did. */
    {
        uint32_t now = g_play.platform->ticks_ms();

        if ((uint32_t)(now - g_play.last_frame_ms) >= (uint32_t)PLAY_FRAME_MS) {
            g_play.last_frame_ms = now;
            palette_from_lut(&g_play.pal);
            g_play.platform->present(&g_play.screen, &g_play.pal);
            frame_dump_if_mode(&g_play.screen, &g_play.pal, g_play.dump_path);
            g_play.frames++;
        }
    }
    return 1;
}

/* `melee_frame_step` presents a frame through the hook the embedder installs
 * (`melee_set_present`), and a `--play` battle has no other pump: the round's own
 * loop reads the players' devices directly instead of asking `ui_get_event`, so
 * without this hook nothing polls the window, nothing frames the mouse for the
 * ships' devices and nothing shows the fight - the pre-battle picture stayed on
 * screen.  The hook is a frame, so it is the same pump. */
static void play_melee_present(void)
{
    (void)play_pump_frame();
}

/* PORT-ONLY: `commit_palette`'s "show the palette and the frame now" (game_video.h).
 * A screen that changes only the palette - the credits' reveal, 32 steps of one
 * colour - draws nothing between its steps, so without this the fade was invisible
 * until the next pumped frame.  It presents without polling or counting a frame. */
static void play_present_now(void)
{
    if (g_play.platform == NULL)
        return;
    palette_from_lut(&g_play.pal);
    g_play.platform->present(&g_play.screen, &g_play.pal);
}

/* PORT-ONLY: the interface loop's pace in a window run (`interface_loop_set_pace`).
 * Every pass of `game_interface_loop` ends here and waits until the pump's next
 * frame is due, so the next pass's pump presents it: one pass per presented
 * frame, as the original's loop did (it presented in `draw_end` every pass and had
 * no other wait - ../src/iface.c:321-361).  Without it the loop ran ~5000 passes
 * a second (the tester's log: "the game's interface loop ends after 11825038
 * frame(s)" after 2384 s) and the galaxy map, which turns one degree a pass
 * (../src/galdraw.c:68), spun 14 times a second (KNOWN-ISSUES A1); now it turns
 * ~60 degrees a second, a turn in ~6 s.  A pass that already took a frame or
 * more (a conversation, a load, a dialog's own loop) does not wait. */
static void play_pace_pass(void)
{
    uint32_t now;
    uint32_t due;

    if (g_play.platform == NULL || g_play.headless || g_play_stopping)
        return;
    now = g_play.platform->ticks_ms();
    due = g_play.last_frame_ms + (uint32_t)PLAY_FRAME_MS;
    if ((int32_t)(due - now) > 0 && (uint32_t)(due - now) <= (uint32_t)PLAY_FRAME_MS)
        g_play.platform->sleep_ms(due - now);
}

/* --- the scripted player (`--play --script`) ------------------------------
 * The interface loop is driven the way a *player* drives it: every pump call
 * sets the mouse and the keys the ported input machine reads, so each screen
 * sees its own events - a mouse move, a click, a key press - and decides what
 * to do with them.  No screen is poked from the driver; the script only says
 * where the hand is.
 *
 * The script is keyed on the interface mode:
 *   galaxy map  ->  hover the star of the current system, click (the map
 *                   pauses), click again (the fleet flies in)
 *   system      ->  click planet 461's centre (the fleet flies there and calls
 *                   `orbit_enter_planet`), then the command panel's Orbit button
 *   orbit view  ->  the command panel's Colony button
 *   colony      ->  F2 (save), F3 (load), then the game ends the way Quit does
 * The save/load dialogs run their own event loops; while one is up the pump
 * plays that dialog instead (`save_dialog_active`): the pointer into the list's
 * first row, Enter to pick and keep the name, Y for the load's confirmation.
 *
 * The acceptance is `portable_docs/ORACLE.md`: every screen entered on a frame
 * a second run repeats (printed at the end), and `--state-save-loop` a file the
 * second run reproduces byte for byte. */
typedef struct play_script {
    const sc3_platform *platform;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    int frames;                 /* pump calls = frames the loops took           */
    int mode_last;              /* the interface mode the last call saw         */
    int step;                   /* the step of the current screen               */
    int dialog_step;
    int dialog_active;
    int click_frame;            /* the interface frame the button went down on  */
    int hand_frame;             /* the interface frame the hand last moved on   */
    int landed;                 /* the fleet stood at planet 461 (orbit target) */
    int done;
    const char *dump_path;      /* --dump, taken when --dump-mode says so       */
} play_script;

static play_script g_script;

/* one key press: down and up, so the keyboard machine hands the key over */
static void script_key(int scan)
{
    sc3_input_push_key(&g_script.in, (uint8_t)scan);
    sc3_input_push_key(&g_script.in, (uint8_t)(scan | 0x80));
}

static void script_mouse(int x, int y)
{
    g_script.in.mouse_x = x;
    g_script.in.mouse_y = y;
}

/* One click of the scripted hand, held across two interface frames.
 *
 * The pump runs several times per frame of `game_interface_loop` (once for the
 * loop's own `ui_get_event(0xF)` and once for every posted event it drains), and
 * a screen only ever sees a *transition* of the buttons: the system screen's
 * `system_view_mouse_state` compares this frame with the last, and the widget
 * layer presses a button on the same edge (`widget1_handle_event`, event type 4).
 * A press and a release inside one frame are therefore invisible - the click is
 * simply lost, which is what happened to the system screen's click on planet 461
 * (the fleet never flew, the run then walked into the plot's raid), and to the
 * orbit view's Colony button afterwards.  So the button stays down until the
 * interface has drawn two frames with it down.
 *
 * The caller passes the step the click starts at and drives it with
 * `g_script.step`: three pumps (move, press, release).  Returns 1 when done. */
static int script_click(int base, int x, int y)
{
    if (g_script.step == base) {
        script_mouse(x, y);
        g_script.step++;
        return 0;
    }
    if (g_script.step == base + 1) {
        g_script.in.mouse_buttons = 1;
        g_script.click_frame = interface_loop_frames();
        g_script.step++;
        return 0;
    }
    if (interface_loop_frames() < g_script.click_frame + 2)
        return 0;                       /* the screen has not drawn it yet */
    g_script.in.mouse_buttons = 0;
    g_script.step++;
    return 1;
}

static int script_dialog(void)
{
    if (!g_script.dialog_active) {
        g_script.dialog_active = 1;
        g_script.dialog_step = 0;
    }
    switch (g_script.dialog_step) {
    case 0:
        script_mouse(0x50, 0x40);           /* the list's first row */
        break;
    case 1:
    case 2:
    case 3:    case 4:
        script_key(SC3_SCAN_ENTER);         /* pick the row, keep the name */
        break;
    default:
        script_key(0x15);                   /* Y: the load's confirmation */
        break;
    }
    g_script.dialog_step++;
    return 1;
}

/* --- the menu's Load hand (`--play --menu-choice 2`) -----------------------
 * The Load entry opens the load dialog, whose own event loop reads the *keyboard
 * and the mouse* (`ui_get_event(0xF)`) - `save_dialog_set_ask(1)` makes it wait
 * for a real answer, and with nobody at the keyboard it waited for ever (the
 * older runs answered "no game was loaded" instead, which is why
 * `--menu-choice 2` used to report "the loop ran 0 frame(s)").  This pump is the
 * hand: while the dialog is up it plays the same sequence the scripted
 * playthrough's F3 path uses (`script_dialog`: the pointer onto the list's first
 * row, Enter to pick it, Y to confirm the load), and otherwise it only polls and
 * presents, so the menu itself is left alone.  `game_startup_run` installs it
 * after the intro through `game_startup_options.menu_pump`. */
static int play_pump_menu_load(void)
{
    sc3_input polled;

    if (g_play.platform == NULL)
        return 0;
    if (!g_play.platform->poll(&polled) || polled.quit)
        return 0;
    g_play.frames++;
    if (save_dialog_active()) {
        script_dialog();
    } else if (dialog_is_running()) {
        /* the loaded game's own conversation: the same hand the scripted run
         * uses - press through the line, or the line's timer holds the run */
        script_key(SC3_SCAN_SPACE);
    } else {
        g_script.dialog_active = 0;
    }
    input_frame(&g_script.in);
    sc3_clock_update(g_play.platform->ticks_ms());
    palette_from_lut(&g_play.pal);
    g_play.platform->present(&g_play.screen, &g_play.pal);
    return 1;
}

static int script_play_step(void)
{
    int mode = interface_mode_get();
    struct system_planet *pl;

    if (mode != g_script.mode_last) {
        g_script.mode_last = mode;
        g_script.step = 0;
        /* a mode change in the middle of a click would leave the button down for
         * ever; the new screen sees a fresh hand */
        g_script.in.mouse_buttons = 0;
    }
    /* the fleet stands at planet 461: that is `fleet_arrive` -> `orbit_enter_planet`,
     * which sets the orbit target - the arrival the script waits for.  It is
     * checked before the click, because a fleet that is *already* there must go
     * on to the Orbit button instead of being sent off again. */
    if (!g_script.landed && orbit_planet_ptr() != NULL && *orbit_planet_ptr() == 461)
        g_script.landed = 1;
    switch (mode) {
    case 1:                                 /* the galaxy map */
        /* the command panel's System button (the map's button 7: 602..636 by
         * 328..362 - the same five-button column the other screens have);
         * clicking the star itself asks the map to spend the fuel of a flight,
         * and the fleet already stands in this system */
        script_click(0, 602 + 0x11, 328 + 0x11);
        return 1;
    case 2:                                 /* the system screen */
        if (g_script.landed && g_script.step < 3) {
            /* the fleet arrived while the planet's click was still in flight:
             * the click is over, and its button must come up or the next click
             * has no edge to be seen on */
            g_script.step = 3;
            g_script.in.mouse_buttons = 0;
        }
        if (!g_script.landed) {
            if (g_script.step < 3) {
                pl = system_planet_get(461);
                if (pl != NULL)
                    script_click(0, pl->x, pl->y);     /* click planet 461's centre */
            }
            /* else: the fleet is flying; nothing to do but wait for the arrival,
             * which `fleet_arrive` -> `orbit_enter_planet` answers */
        } else if (g_script.step < 6) {
            script_click(3, 602 + 0x11, 366 + 0x11);   /* the panel's Orbit button */
        }
        return 1;
    case 3:                                 /* the orbit view */
        if (g_script.step < 3)
            script_click(0, 602 + 0x11, 404 + 0x11);   /* the panel's Colony button */
        return 1;
    case 4:                                 /* the colony screen */
        if (g_script.step == 0) {
            script_key(0x3C);               /* F2: save */
            g_script.step++;
        } else if (g_script.step == 1) {
            script_key(0x3D);               /* F3: load */
            g_script.step++;
        } else if (g_script.step == 2) {
            interface_stop();               /* the run is over (as Quit ends it) */
            g_script.done = 1;
            g_script.step++;
        }
        return 1;
    default:                                /* the menu and the prologue */
        /* a key skips the splash and the story's movies, the way a player
         * pressing through them does; the menu ignores it.  The button is let
         * go first: a run whose budget ends in the middle of a click must not
         * leave the menu's `mouse_wait_release` waiting for a release. */
        g_script.in.mouse_buttons = 0;
        script_key(SC3_SCAN_SPACE);
        return 1;
    }
}

static int play_pump_script(void)
{
    int loop_frame;
    sc3_input polled;

    if (g_script.platform == NULL)
        return 0;
    /* The backend is polled like every other driver's pump is, and its *input* is
     * thrown away: the hand below is the only one that moves.  This is not
     * optional - the backend's clock is the one the whole game reads
     * (`get_ticks`, `delay_ticks`, the movie player, the event queue's due times),
     * and a scripted run that kept its own clock fought it: `delay_ticks` (every
     * message movie's fade, every button's press animation) pulls the platform's
     * clock in through `sc3_clock_update`, which *restarts the game clock's base*
     * when the backend is behind - and the backend never moved, because only the
     * script's own counter advanced.  The whole run's time then jumped backwards,
     * the posted events kept their old (future) times, and `game_interface_loop`
     * stopped reading input at all while the queue was non-empty ("the clicks only
     * reach the orbit").  One clock, 40 ms a poll, deterministic. */
    if (!g_script.platform->poll(&polled) || polled.quit)
        return 0;
    g_script.frames++;
    /* The hand moves once per interface frame, not once per pump: the pump is
     * called several times inside one turn of `game_interface_loop` (by the
     * loop's own `ui_get_event(0xF)` and again by every miss of the drain loop),
     * and a screen reads the buttons *once* per frame.  A hand that advanced on
     * every pump therefore stepped press-then-release between two reads, and the
     * click was lost - the widget layer never saw its edge (`widget1_handle_event`,
     * event type 4), so the system screen's Orbit button and the orbit view's
     * Colony button were unreachable while the galaxy map's own System button
     * (which the *keyboard-less* map handles from coordinates) worked.  Before
     * the loop starts - the start-up chain and the menu - there is no frame
     * counter, so the hand keeps its old one-step-per-pump pace there. */
    loop_frame = interface_loop_frames();
    if (save_dialog_active()) {
        /* the save/load dialog runs its own event loop, inside which the
         * interface's frame counter does not move: the hand keeps its old pace */
        script_dialog();
    } else if (dialog_is_running()) {
        /* a conversation is waiting on its line timer: press through it.  A key
         * is level-triggered (`key_pressed` stays true until it is taken), so this
         * one is safe on every pump - and it has to be, for the same reason: the
         * conversation's own loop does not advance the frame counter. */
        g_script.dialog_active = 0;
        script_key(SC3_SCAN_SPACE);
    } else {
        g_script.dialog_active = 0;
        if (loop_frame == 0 || loop_frame != g_script.hand_frame) {
            g_script.hand_frame = loop_frame;
            if (!g_script.done)
                script_play_step();
        }
    }
    input_frame(&g_script.in);
    palette_from_lut(&g_script.pal);
    g_script.platform->present(&g_script.screen, &g_script.pal);
    frame_dump_if_mode(&g_script.screen, &g_script.pal, g_script.dump_path);
    return 1;
}

/* The driver of the game: it owns the image and the window, and hands the
 * chain itself to `game_startup.c` - the ported `main` of SC3.EXE (0x12D40).
 * What is left here is what a library needs and the DOS game did not have: the
 * frame pump, the window surface, the scripted player, the frame budget and the
 * report the gate reads. */
/* PORT-ONLY: the launcher's "sound: muted" choice.  An override for the run, not
 * a copy of the game's own setting: LEGEND.INI's CONFIG line keeps whatever the
 * game's volume panel last wrote, and this silences the three channels after the
 * game has read it. */
static int play_audio_muted;

static void run_play(const sc3_platform *platform, const char *data_dir, const char *game_dir,
                     const char *exe_path, int system, int menu_choice, int scale,
                     int max_frames, const char *dump_path, const char *state_save,
                     int state_save_startup, const char *state_save_loop, int script,
                     unsigned seed, int no_intro, int allow_startup_save, int hyper_fight,
                     int seed_fleets)
{
    sc3_surface screen;
    sc3_palette pal;
    sc3_data data;
    game_startup_config cfg;
    game_startup_options opt;
    char err[256];
    int headless_dialog = 0;
    int menu_load_hand = 0;         /* --menu-choice 2: the load dialog's hand */

    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.platform = platform;
    cfg.image = &data;
    cfg.data_dir = data_dir;
    cfg.game_dir = game_dir;
    cfg.exe_path = exe_path;
    cfg.scale = scale;
    cfg.system = system;

    /* system_init + init_game_paths, in the original's order */
    if (game_startup_init(&cfg, err, sizeof(err)) != 0) {
        /* The reason has to survive the console: a window run's stderr goes away
         * with the process, and "I press Play and the program just exits" is
         * exactly what that looks like from the outside.  It goes into the run
         * log next to the executable as well. */
        fprintf(stderr, "play: %s\n", err[0] != '\0' ? err : "the start failed");
        game_log("play: the start failed: %s", err[0] != '\0' ? err : "?");
        sc3_data_close(&data);
        return;
    }
    if (play_audio_muted) {
        /* after the game's own options were read, so the file stays as it was */
        music_enable(0);
        sound_enable(0);
        voice_enable(0);
    }
    printf("play: sound %s, %d record(s) in the bank\n",
           audio_device_open() ? platform->name : "silent (no device)", audio_bank_count());

    /* The frame pump: one frame per call, presenting the game's own surface.
     * A scripted run (`--script`) reaches the same loops with a hand instead of
     * the backend's input, and pins the generator: `init_game_paths` seeds it
     * from the clock, which would make two runs differ in every number. */
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    g_play.platform = platform;
    g_play.screen = screen;
    memset(&g_play.pal, 0, sizeof(g_play.pal));
    g_play.frames = 0;
    g_play.limit = max_frames;
    g_play.headless = strcmp(platform->name, "null") == 0;
    g_play_stopping = 0;
    g_play.dump_path = dump_path;
    memset(&g_play.in, 0, sizeof(g_play.in));
    g_play.last_frame_ms = 0;
    memset(&g_script, 0, sizeof(g_script));
    g_script.platform = platform;
    g_script.screen = screen;
    g_script.mode_last = -1;
    g_script.dump_path = dump_path;
    input_set_pump(play_pump_frame);
    /* a window run paces the interface loop at its presented frames (a headless
     * run's clock is the null backend's, and the scripted run's cadence is pinned) */
    interface_loop_set_pace(g_play.headless ? NULL : play_pace_pass);
    /* a window run can put a palette change on the screen at once (the credits'
     * fade writes nothing but a colour per step); a headless run has no screen */
    game_video_set_present_hook(g_play.headless ? NULL : play_present_now);
    /* The battle's own pump.  `game_main_loop` presents through the hook
     * `melee_set_present` installs and reads the devices directly, so a window run
     * needs it or the fight is neither shown nor steered (`play_melee_present`);
     * a headless run has its own presentation (the null backend's `present` is the
     * checksum) and no window to keep alive, and a scripted run's pump is the
     * script's. */
    melee_set_present((g_play.headless || script) ? NULL : play_melee_present);
    save_dialog_reset();
    /* with the null backend nobody can click a list, so the dialogs answer at once -
     * unless the scripted player clicks them, or the run is the menu's Load entry
     * (which *is* a dialog: without a hand it answers "no" and the run ends with an
     * empty world - `--menu-choice 2` printed "0 colonies, the loop ran 0 frame(s)") */
    /* the Load entry opens the load dialog, and this run has a hand for it
     * (`play_pump_menu_load`) - so the dialog must wait for that hand */
    menu_load_hand = menu_choice == SC3_MENU_LOAD_GAME;
    save_dialog_set_ask((script || menu_load_hand) ? 1
                          : (strcmp(platform->name, "null") != 0));
    /* The interface loop's own budget counts *loop iterations*, which are cheap and
     * come hundreds to the second; it is the headless runs' bound (there the pump
     * makes one iteration one 40 ms frame).  A window run is bounded by the pump's
     * presented frames instead - a player's game must not be cut short because the
     * loop happened to spin - and `play_request_stop` ends it when `--frames` is
     * spent or the window closes. */
    if (max_frames > 0 && g_play.headless)
        interface_loop_set_frame_limit(max_frames);
    /* PORT-ONLY, and for the **headless** backend only: the melee's own screens have
     * no exit a driver can reach - their ways out are a key, a click, the Quit
     * entry, Esc - and the pump cannot report a spent budget (its type is `void`).
     * `hyper_melee_screen` and `melee_ship_select_screen` therefore get a frame
     * budget of their own, and the way it leaves is the way Esc does: the launch
     * answers "no ship" and the round is given up.
     *
     * In a **window** that is the bug a player reported as "choosing the ships for
     * the battle leads nowhere" (2026-11-28): every documented invocation passes
     * `--frames`, so the pre-battle screen was given a budget of that many frames;
     * when it ran out - 400 frames is 16 seconds, easily spent choosing - the launch
     * was abandoned, `game_main_loop` returned and the HyperMelee screen was back.
     * A player has a hand, so the window keeps the screens unbounded; the run itself
     * is still bounded by the pump's own `--frames` (every pump call is a frame). */
    if (max_frames > 0
            && (strcmp(platform->name, "null") == 0 || hyper_fight)) {
        /* --hypermelee-fight is the harness's way in (it presses Fight itself), so a
         * *window* run of it keeps the budget the docs promise; a player never passes
         * it, and their screens stay unbounded (they have a hand). */
        hyper_melee_set_frame_limit(max_frames);
        melee_ui_set_frame_limit(max_frames);
    }
    /* PORT-ONLY, for the harness: `--hypermelee-fight` presses the screen's own
     * Fight hot key ('F') once it is up, so a run without a hand can start a
     * battle.  The key goes into the *event queue*, which is what
     * `hyper_melee_screen`'s `ui_get_event(0x7FFF, ...)` reads. */
    if (hyper_fight)
        g_hm_fight = 1;
    if (seed_fleets)
        play_seed_fleets();             /* an empty fleet directory would forbid Fight */
    g_hm_clicks = 0;
    interface_loop_set_end_save(state_save_loop);

    if (script) {
        /* the scripted player drives the menu, the prologue, every screen and the
         * dialogs; the generator's seed is pinned for the oracle's byte compare */
        hooks_seed_rng(seed);
        dialog_set_chooser(dialog_choose);
        input_set_pump(play_pump_script);
    } else {
        /* The dialogue's scripted chooser and pump are what a headless run that
         * *enters a game* needs: New Game's prologue schedules conversations of
         * its own, and a conversation otherwise waits for the player.  They are
         * installed *after* the start-up chain runs (see below), because the
         * pump answers every wait with a synthetic key - and the chain's three
         * start-up messages test `poll_key()` between them, so an installed pump
         * turned three messages into one and answered the splash's wait too. */
        headless_dialog = strcmp(platform->name, "null") == 0
                          && (menu_choice == SC3_MENU_NEW_GAME || menu_choice == SC3_MENU_LOAD_GAME);
        /* the Load hand plays the dialog *and* whatever the loaded game starts
         * with (a conversation of the plot), so it needs the chooser as well */
        if (menu_load_hand)
            dialog_set_chooser(dialog_choose);
    }

    memset(&opt, 0, sizeof(opt));
    opt.menu_choice = menu_choice;
    opt.max_frames = max_frames;
    opt.menu_frames = script ? 3 : 0;
    opt.no_intro = no_intro;
    opt.startup_save = allow_startup_save;
    opt.state_save = state_save != NULL;
    opt.state_save_startup = state_save_startup;
    opt.state_save_path = state_save;
    if (menu_load_hand)
        opt.menu_pump = play_pump_menu_load;

    /* `gamemain.c`'s main(), ported: detect_performance_mode, the splash and the
     * three messages, the menu music, init_game_subsystems, save_game, the
     * menu, restore_text_mode */
    game_startup_run(&opt);
    /* and only now the dialogue's pump: the chain above must be answered by
     * nobody, or its own key tests (the three start-up messages) see a key that
     * was never pressed */
    if (headless_dialog) {
        dialog_set_chooser(dialog_choose);
        input_set_pump(dialog_pump_headless);
    }

    input_set_pump(play_pump_frame);
    if (!menu_load_hand)
        dialog_set_chooser(NULL);
    printf("play: the main menu ran %d frame(s), %d entries, the choice was %d\n",
           main_menu_frames(), ui_button_count, main_menu_last_choice());
    if (main_menu_last_choice() == SC3_MENU_NEW_GAME
            || main_menu_last_choice() == SC3_MENU_LOAD_GAME) {
        /* the colony count is the session's, not the exit state: the menu's own
         * shutdown frees the scenario when the loop returns (../src/mmenu.c:207) */
        printf("play: interface mode %d, %d colonies, a fleet array of %d slots, %d planets\n",
               interface_mode_get(), interface_loop_colonies(), interface_loop_fleets(),
               SC3_PLANET_COUNT);
        printf("play: the loop ran %d frame(s), last screen mode %d\n", interface_loop_frames(),
               interface_loop_last_mode());
        printf("play: screens entered: galaxy %d, system %d, orbit %d, colony %d, menu %d\n",
               interface_loop_mode_entries(1), interface_loop_mode_entries(2),
               interface_loop_mode_entries(3), interface_loop_mode_entries(4),
               interface_loop_mode_entries(6));
        if (script) {
            /* the acceptance of the scripted run: every screen on a frame a
             * second run repeats (portable_docs/ORACLE.md) */
            printf("script: galaxy %d@%d, system %d@%d, orbit %d@%d, colony %d@%d, "
                   "pump frames %d\n",
                   interface_loop_mode_entries(1), interface_loop_mode_first_frame(1),
                   interface_loop_mode_entries(2), interface_loop_mode_first_frame(2),
                   interface_loop_mode_entries(3), interface_loop_mode_first_frame(3),
                   interface_loop_mode_entries(4), interface_loop_mode_first_frame(4),
                   g_script.frames);
            if (state_save_loop != NULL)
                printf("script: the end state saved to %s\n", state_save_loop);
        }
    }
    if (main_menu_last_choice() == SC3_MENU_MELEE) {
        /* the screen's own numbers (taken inside it - by now `ui_button_count`
         * is the main menu's again): its bar, whether Fight could start, the two
         * fleets the fleet files gave it, and how it left */
        printf("play: hypermelee %d button(s), fight %d, ships %d/%d, score %d/%d, "
               "fleet files %d, %d frame(s), left by %s\n",
               hyper_melee_record(0), hyper_melee_record(1), hyper_melee_record(2),
               hyper_melee_record(3), hyper_melee_record(4), hyper_melee_record(5),
               hyper_melee_record(6), hyper_melee_frames(), hyper_melee_left_by());
    }
    if (melee_ui_frames() > 0) {
        /* a battle the run walked into: the wrapper's screens and the round loop
         * share the driver's budget (the port's own answer for "nobody is at the
         * keyboard"), so how the fight ended is part of the report */
        printf("play: melee screens %d frame(s), fight over, left by %s\n",
               melee_ui_frames(), melee_ui_left_by());
        /* ... and whether the round was ever entered: a player's report of
         * "choosing the ships for the battle leads nowhere" is exactly this line */
        printf("play: the battle: melee_state %d, %d object(s) in the arena\n",
               (int)*melee_state_ptr(), game_melee_object_count());
    }
    printf("play: %d frame(s) presented, %d sound call(s), %d story message(s), %d unported call(s)\n",
           g_play.frames, audio_sfx_calls(), game_movie_message_calls(), hook_ui_events);
    /* PORT-ONLY: the same figure into the run log.  "The sound plays but the
     * window is empty" is answered by whether frames were presented at all, and
     * a window run's console goes away with the process. */
    game_log("play: %d frame(s) presented, %d sound call(s), %d story message(s)",
             g_play.frames, audio_sfx_calls(), game_movie_message_calls());

    input_set_pump(NULL);
    interface_loop_set_pace(NULL);
    melee_set_present(NULL);
    game_video_set_present_hook(NULL);
    g_play.platform = NULL;
    g_script.platform = NULL;
    if (dump_path != NULL && dump_mode < 0) {
        /* with --dump-mode the frame was taken when that screen was up; the one at
         * the end of the run is whatever the run left (the save/load dialogs) */
        palette_from_lut(&pal);
        frame_dump(&screen, &pal, dump_path);
    }

    game_startup_shutdown();
    sc3_data_close(&data);
}

/* Writes every string of SC3STR.DAT as "segment<TAB>record<TAB>text", the same
 * shape Tools/sc3_formats/sc3str.py dump writes, so the two can be diffed. */
static void run_dump_strings(const char *game_dir, const char *path)
{
    char dbpath[SC3_PATH_MAX];
    char err[256];
    char buf[4096];
    FILE *f;
    int seg;
    int rec;
    int total = 0;
    const sc3_strdat *db;

    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") < 0) {
        fprintf(stderr, "bad --game-dir\n");
        return;
    }
    err[0] = '\0';
    if (text_database_open(dbpath, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        text_database_close();
        return;
    }
    db = text_database();
    for (seg = 0; seg < sc3_strdat_segments(db); seg++) {
        for (rec = 0; rec < sc3_strdat_records(db, seg); rec++) {
            char *p;

            if (sc3_strdat_get(db, seg, rec, buf, sizeof(buf)) < 0)
                continue;
            fprintf(f, "%d\t%d\t", seg, rec);
            for (p = buf; *p; p++) {
                if (*p == '\n')
                    fputs("\\n", f);
                else
                    fputc(*p, f);
            }
            fputc('\n', f);
            total++;
        }
    }
    fclose(f);
    printf("%s: %d strings written\n", path, total);
    text_database_close();
}

/* Prints the world model the game's data describes: races, star systems and
 * planets, all read through the ported accessors of ../src/race.c, system2.c and
 * planet*.c. */
static void run_world(const char *exe_path)
{
    sc3_data data;
    char err[256];
    int i;
    int s;

    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    if (world_init(&data) != 0) {
        fprintf(stderr, "cannot bind the world tables inside %s\n", exe_path);
        sc3_data_close(&data);
        return;
    }

    printf("races: %d\n", race_count());
    for (i = 0; i < race_count(); i++) {
        struct race *r = race_get((signed char)i);

        if (r == NULL)
            continue;
        printf("  race %2d: class %d, dialog node %3d, flags %#06x, env %3d %3d %3d %3d,"
               " temp %d..%d\n",
               i, (int)r->cls, (int)r->node, (unsigned)r->flags, r->env[0], r->env[1],
               r->env[2], r->env[3], r->temp_min, r->temp_max);
    }

    printf("star systems: %d\n", SC3_SYSTEM_COUNT);
    for (s = 0; s < 10; s++) {
        const char *name = system_name((short)s);

        printf("  system %3d: %-14s %2d planets, first planet %3d, at %4d,%4d,%4d\n",
               s, name ? name : "?", system_get_planet_count((short)s),
               system_get_first_planet((short)s), system_data_x((short)s),
               system_data_y((short)s), system_data_z((short)s));
    }

    planet_compute_bounds();
    printf("planet bounds: max_x %d, min_y %d, max_z %d\n", planet_bounds()[0],
           planet_get_min_y(), planet_get_max_z());

    printf("planets of the first systems:\n");
    for (i = 0; i < 14; i++)
        printf("  planet %4d: %-18s system %3d, x %6d, moon %d\n", i,
               planet_format_name((short)i), planet_get_system((short)i),
               planet_get_x((short)i), (int)planet_test_flag((short)i, SC3_PLANET_FLAG_MOON));

    sc3_data_close(&data);
}

/* Runs the colony scenario the game starts with and a few production periods:
 * colony_create, colonies_init_scenario, colony_apportion_points,
 * colony_run_action and production_advance do all the work. */
static void run_colonies(const char *exe_path)
{
    sc3_data data;
    char err[256];
    int i;
    int period;

    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    random_init_world(&data);
    if (world_init(&data) != 0 || colony_init_world(&data) != 0 || objects_init_world(&data) != 0) {
        fprintf(stderr, "cannot bind the world tables inside %s\n", exe_path);
        sc3_data_close(&data);
        return;
    }

    hooks_reset();
    hooks_seed_rng(1);
    colonies_init_scenario();
    printf("starting colonies: %d\n", colony_count);
    for (i = 0; i < colony_count; i++) {
        const struct colony *c = &colony_list[i];

        printf("  %-16s planet %4d  race %2d  side %d  pop %3d  at %3d,%3d\n",
               planet_format_name(c->planet), c->planet, (int)c->race, (int)c->side,
               (int)c->pop, (int)c->a, (int)c->b);
    }

    /* Orbit one of them, so that the RU of that colony is collected into the
     * player's pool the way the game does it. */
    *orbit_planet_ptr() = 461;
    printf("production periods (1500 ticks each, orbit planet %s):\n",
           planet_format_name(461));
    printf("  period  phase     raw  material      RU   population\n");
    for (period = 0; period < 8; period++) {
        int raw = 0;
        int material = 0;
        int ru = 0;
        int pop = 0;

        *world_time_ptr() = (period + 1) * 1500;
        production_advance();
        for (i = 0; i < colony_count; i++) {
            const struct colony *c = &colony_list[i];

            if (c->planet == -1)
                continue;
            raw += c->raw;
            material += c->material;
            ru += c->ru;
            pop += c->pop;
        }
        printf("  %6d  %5d %7d %9d %7d %12d\n", period + 1, *colony_phase_ptr(), raw,
               material, ru, pop);
    }
    printf("collected: RU pool %d, research points %d\n", resource_pool_get(), *research_points_ptr());

    colonies_free();
    sc3_data_close(&data);
}

/* Prints the fleets the scenario starts with: the 47 fleets of the table, the
 * three ships every colony gets and the ships per side. */
static void run_fleets(const char *exe_path)
{
    sc3_data data;
    char err[256];
    int i;
    int used = 0;
    int ships = 0;
    int per_side[4] = { 0, 0, 0, 0 };
    int shown = 0;

    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    random_init_world(&data);
    if (world_init(&data) != 0 || colony_init_world(&data) != 0 || fleet_init_world(&data) != 0 || objects_init_world(&data) != 0) {
        fprintf(stderr, "cannot bind the game tables inside %s\n", exe_path);
        sc3_data_close(&data);
        return;
    }
    hooks_reset();
    hooks_seed_rng(1);
    colonies_init_scenario();
    fleets_init_scenario();

    for (i = 0; i < fleet_max; i++) {
        const struct fleet *f = fleet_get(i);

        if (f == NULL)
            continue;
        used++;
        ships += f->count;
        if (f->side >= 0 && f->side < 4)
            per_side[f->side] += f->count;
    }
    printf("fleets in use: %d of %d slots, ships: %d\n", used, fleet_max, ships);
    printf("ships per side: 0(you) %d, 1 %d, 2 %d, 3 %d\n", per_side[0], per_side[1],
           per_side[2], per_side[3]);

    printf("the first fleets:\n");
    for (i = 0; i < fleet_max && shown < 16; i++) {
        const struct fleet *f = fleet_get(i);
        char where[48];

        if (f == NULL)
            continue;
        if (f->planet >= 0)
            snprintf(where, sizeof(where), "at %s", planet_format_name(f->planet));
        else if (f->system >= 0)
            snprintf(where, sizeof(where), "system %s", system_name((short)f->system));
        else
            snprintf(where, sizeof(where), "in space");
        printf("  fleet %3d: side %d, %-20s ships %2d, first ship race %2d, pos %d,%d\n", i,
               (int)f->side, where, (int)f->count, fleet_get_ship_race(i), f->x >> 16,
               f->y >> 16);
        shown++;
    }

    fleets_shutdown();
    colonies_free();
    sc3_data_close(&data);
}

/* Composes a frame out of the game's own pieces: a .PIC background, a bevelled
 * panel, wrapped text from SC3STR.DAT and a sprite - all through the ported
 * drawing, text and sprite code.  This is a demonstration of the ported layers,
 * not one of the game's own screens (those need orbit/galmap code). */
static void run_screen(const sc3_platform *platform, const char *data_dir, const char *game_dir,
                       const char *pic_path, int pic_index, int text_index,
                       int scale, int max_frames, const char *dump_path)
{
    sc3_pic_file file;
    sc3_picture pic;
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    struct surface bg;
    struct sprite ship;
    unsigned char *line;
    char err[256];
    char dbpath[SC3_PATH_MAX];
    int frames = 0;
    int running;
    int i;
    int lit = 0;

    game_files_set_game_dir(game_dir);

    /* the text database */
    if (sc3_path_join(dbpath, sizeof(dbpath), game_dir, "SC3STR.DAT") >= 0)
        text_database_open(dbpath, err, sizeof(err));

    /* the background picture */
    err[0] = '\0';
    if (sc3_pic_open(pic_path, &file, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }
    if (sc3_pic_load(&file, pic_index, &pic, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        sc3_pic_close(&file);
        return;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - a composed screen";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 10) : 0;
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        goto done;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        fprintf(stderr, "out of memory\n");
        goto done;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);

    /* the palette of the picture, as read_picture_header leaves it */
    sc3_palette_black(&pal);
    if (pic.has_palette && pic.palette_count > 0) {
        int first = pic.palette_first / 3;
        int count = pic.palette_count / 3;

        for (i = 0; i < count && first + i < 256; i++)
            sc3_palette_set(&pal, first + i, pic.palette[i * 3], pic.palette[i * 3 + 1],
                            pic.palette[i * 3 + 2]);
    } else {
        sc3_palette_grey(&pal);
    }

    /* the background through init_surface + blit_engine */
    {
        unsigned size = (unsigned)(pic.width * pic.height);
        unsigned char **handle = mem_alloc(size);

        if (handle == NULL) {
            fprintf(stderr, "out of memory for the picture\n");
            goto done;
        }
        memcpy(*handle, pic.pixels, size);
        init_surface(&bg, handle, 0, 0, (short)pic.width, (short)pic.height, size);
        clear_screen(0);
        blit_engine(0, &bg, 0, 0, (short)(pic.width - 1), (short)(pic.height - 1),
                    &screen_surface, 0, 0);
        release_surface_pixels(&bg);
    }

    /* a panel and the dialog text in it: the text is wrapped by the game's own
     * text_context_write, the way the real screens do it */
    init_text_system();
    reset_box_colors();
    text_contexts_reset();
    draw_box(16, 300, SCREEN_W - 17, SCREEN_H - 17, 4);
    line = text_get(SC3_TEXT_ID(0, (unsigned)text_index));
    if (line != NULL) {
        int n = push_text_context(28, 312, SCREEN_W - 29, SCREEN_H - 31);

        /* dark text on the light panel the context paints; the dialog engine
         * uses its own palette colours here (../src/dlgeng.c: 0xFE / 0xFF) */
        set_text_context(n, 0, 0, -1);
        text_context_write(n, line);
    }
    set_clip_rect(0, 0, SCREEN_W - 1, SCREEN_H - 1);

    /* a ship sprite on top of the background */
    ship = sprite_init();
    if (load_sprite(&ship, (6u << 16) | 0u))
        draw_sprite_at(&ship, 300, 120);
    sprite_free(&ship);

    for (i = 0; i < SCREEN_W * SCREEN_H; i++)
        lit += (*screen_surface.pixels)[i] != 0 ? 1 : 0;
    printf("screen: picture %dx%d, text record %d, %d pixels drawn\n", pic.width,
           pic.height, text_index, lit);

    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    for (;;) {
        running = platform->poll(&in);
        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        platform->present(&screen, &pal);
        frames++;
        if (max_frames > 0 && frames >= max_frames)
            break;
        platform->sleep_ms(SC3_FRAME_MS);
    }
    printf("frames=%d checksum=%016llx\n", frames,
           (unsigned long long)frame_checksum(&screen));
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);

    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    (void)data_dir;

done:
    sc3_picture_free(&pic);
    sc3_pic_close(&file);
}
static void print_usage(void)
{
    printf("sc3_portable %s - portable Star Control 3 core\n\n", SC3_VERSION_STRING);
    printf("usage: sc3_portable [options]\n\n");
    printf("  --backend NAME   %s (default: %s)\n", sc3_platform_list(), SC3_DEFAULT_BACKEND);
    printf("  --exe PATH       SC3.EXE or the directory that contains it\n");
    printf("  --selftest       run the core self tests\n");
    printf("  --info           load SC3.EXE and describe the image\n");
    printf("  --show-pic FILE  show a record of a .PIC picture pack\n");
    printf("  --show-sprite P  play a sprite sequence of pack P (e.g. 210)\n");
    printf("  --show-text S    draw S with the game's font module ('@N' = text N of SC3STR.DAT)\n");
    printf("  --tctx           write SC3STR.DAT text into a text context (wrap, '- MORE -')\n");
    printf("  --dialog         walk the dialogue tree from --index NODE and print it\n");
    printf("  --race N         the race the dialogue belongs to (default 0)\n");
    printf("  --dump-strings P write every SC3STR.DAT string to P\n");
    printf("  --world          print the races, systems and planets of the game data\n");
    printf("  --colonies       run the colony scenario and some production periods\n");
    printf("  --fleets         print the fleets and ships of the scenario\n");
    printf("  --screen         compose a frame from a picture, a panel, text and a sprite\n");
    printf("  --game-dir DIR   the game's own directory (SC3.EXE, *.FNT)\n");
    printf("  --unpack-volume  write the retail CD's packed game half here (STARCON3.001)\n");
    printf("  --volume FILE    where that container is (default: next to the exe, then on the CD)\n");
    printf("  --unpack-to DIR  where its files go (default: the folder this exe is in)\n");
    printf("  --data DIR       the directory with the game's CD data (STAR*.PIC)\n");
    printf("  --index N        record to show (default 1; for --tctx the text record)\n");
    printf("  --count N        frames to load for --show-sprite (default 1)\n");
    printf("  --orbit          open the orbit view (needs --planet N or --system N)\n");
    printf("  --system-screen N  open the system screen of system N\n");
    printf("  --galaxy-map     open the galaxy map (--pick P enters system P)\n");
    printf("  --play           the game itself, from its main menu on: New Game loads\n");
    printf("                   RESTART.DAT and enters game_interface_loop (needs --data\n");
    printf("                   to draw)\n");
    printf("  --audio          the sound: open the bank and play what --sfx/--voice/\n");
    printf("                   --music name; with --backend null it is captured, not played\n");
    printf("  --sfx N          play effect N of the sound bank (e.g. 0xF11 for the menu's)\n");
    printf("  --voice N        play voice-over N (e.g. 929) through the mixer\n");
    printf("  --music N        play track N of GM.XMI through the game's own MDI driver\n");
    printf("                   (MDI.INI) and the OPL3 emulation\n");
    printf("  --music-regs N F write the driver calls and OPL writes of track N to F\n");
    printf("                   (--seconds S, default 10; tools/music_ref.py checks it)\n");
    printf("  --wav FILE       write what the mixer produced to FILE (a WAV)\n");
    printf("  --seconds S      how long --audio may run (default 2)\n");
    printf("  --menu-choice N  press entry N of the main menu: 0 HyperMelee, 1 new game,\n");
    printf("                   2 load, 3 credits, 4 quit\n");
    printf("  --hypermelee-fight   the harness's hand: press HyperMelee's Fight and click\n");
    printf("                   slot 0 of the launch screen (a battle without a player)\n");
    printf("  --hypermelee-fleets  write two one-ship fleets into the game directory first\n");
    printf("                   (Fight is off while the fleet directory is empty - a\n");
    printf("                   STAGED copy only: the files land in the game directory)\n");
    printf("  --pick N         click planet N of the system screen (then its orbit)\n");
    printf("  --planet N       the planet whose orbit is opened\n");
    printf("  --system N       the system: its first planet is visited\n");
    printf("  --claim R        found a colony of race R on that planet first\n");
    printf("  --orbit-dialog N open one of the orbit view's dialogs before drawing: 1\n");
    printf("                   the RU transfer, 3 the crew transfer, 5 a race's crew,\n");
    printf("                   6 a ship's crew, 10 the colony's, 11 the dig site's\n");
    printf("  --orbit-verb VA  run the artifact verb at VA the way the slot menu does,\n");
    printf("                   with the orbit view open (0x29C90 = ICOM's Talk to)\n");
    printf("  --help-screen N  open help N the way the help keys do: 1 the quadrant\n");
    printf("                   help, 2 the system interface, 3 the orbit, 4 the colony,\n");
    printf("                   6 the controls, 7/8/9 the title, menu and melee helps\n");
    printf("  --help-page P    stop at page P of that help and --dump it\n");
    printf("  --trace FILE     write the state trace of the run (tools/oracle/ reads it)\n");
    printf("  --log FILE       the run log (default: sc3_portable.log in the game dir; '-' = none);\n");
    printf("                   a crash writes sc3_crash.txt next to it\n");
    printf("  --crash-test     crash on purpose (checks that sc3_crash.txt gets written)\n");
    printf("  --monkey SEED    --play with random clicks and keys (crash hunting)\n");
    printf("  --state-save F   the oracle's mirror: run New Game up to the prologue and\n");
    printf("                   save the state to F (comparable to the retail RESTART.DAT\n");
    printf("                   only in the --state-save-startup moment, see ORACLE.md)\n");
    printf("  --state-save-startup  save right after init_game_subsystems - the moment\n");
    printf("  --state-save-loop F   save when the interface loop ends (the scripted run's\n");
    printf("                        byte-for-byte state; needs an absolute path)\n");
    printf("  --script              play with a scripted hand: galaxy map -> system ->\n");
    printf("                        orbit -> colony -> save/load, driven through the game's\n");
    printf("                        own events; needs --backend null and --menu-choice 1\n");
    printf("  --seed N              the scenario's generator seed for --script (default 1234)\n");
    printf("  --no-intro            skip the splash and the three start-up messages\n");
    printf("  --allow-startup-save  let the start-up chain write RESTART.DAT (the\n");
    printf("                        DOS main does; the retail file is the oracle's)\n");
    printf("                   the DOS main writes RESTART.DAT, so the files compare\n");
    printf("  --race N         the race the dialogue belongs to (default 0; with\n");
    printf("                   --orbit it plays that race's dialogue on the screen)\n");
    printf("  --demo           the port's own frame loop (starfield + ring): a self\n");
    printf("                   check that needs no game data at all\n");
    printf("  --launcher       PORT-ONLY: ask for the game's folders even when\n");
    printf("                   sc3_port.cfg already answers.  Started with no mode at\n");
    printf("                   all, the port plays straight away when the cfg is good\n");
    printf("                   and opens the launcher when it is not\n");
    printf("  --cfg FILE       PORT-ONLY: read another configuration file than\n");
    printf("                   sc3_port.cfg next to the executable\n");
    printf("  --frames N       stop after N frames\n");
    printf("  --dump PATH      write the last frame as a PPM (P6) image (--orbit too)\n");
    printf("  --dump-mode N    dump the frame of interface mode N (1 galaxy, 2 system,\n");
    printf("                   3 orbit, 4 colony, 6 menu) the first time it is up\n");
    printf("  --scale N        window magnification (default 1)\n");
    printf("  --help           this text\n");
}


/* ======================================================================== */
/* --audio: the sound, checked without ears                                 */
/*                                                                          */
/* A capture `device` with the same contract a backend has: the mixer's fill */
/* lands in a buffer instead of a speaker, so a headless run can be measured  */
/* (peak, RMS, length) and written out as a WAV that any player can open.    */
/* With a real backend and no --wav the device plays it instead, which is    */
/* what a human checks by ear.                                              */
/* ======================================================================== */

static struct {
    sc3_audio_fill_fn fill;
    int32_t  frames;
    int32_t  channels;
    int16_t *pcm;
    size_t   len;              /* in frames */
    size_t   cap;
    int16_t  peak;
    double   sum_sq;
    int      bursts;
} cap;

static int cap_open(const sc3_audio_config *cfg, sc3_audio_fill_fn fill, char *err, size_t errcap)
{
    (void)err;
    (void)errcap;
    memset(&cap, 0, sizeof(cap));
    cap.fill = fill;
    cap.frames = cfg->frames > 0 ? cfg->frames : 512;
    cap.channels = cfg->channels == 2 ? 2 : 1;
    return 0;                               /* 0 = "a device is playing" */
}

static void cap_close(void)
{
    cap.fill = NULL;
}

/* One burst of the device, appended to the capture. */
static int cap_poll(sc3_input *in)
{
    int16_t block[1024];
    int32_t n = cap.frames;
    size_t need;
    int32_t i;

    if (in != NULL)
        in->quit = 0;
    if (cap.fill == NULL)
        return 1;
    if (n > (int32_t)(sizeof(block) / sizeof(block[0])))
        n = (int32_t)(sizeof(block) / sizeof(block[0]));
    cap.fill(block, n);
    need = cap.len + (size_t)n * (size_t)cap.channels;
    if (need > cap.cap) {
        size_t want = cap.cap ? cap.cap : 16384;
        int16_t *p;

        while (want < need)
            want *= 2;
        p = (int16_t *)realloc(cap.pcm, want * sizeof(int16_t));
        if (p == NULL)
            return 0;
        cap.pcm = p;
        cap.cap = want;
    }
    memcpy(cap.pcm + cap.len * (size_t)cap.channels, block,
           (size_t)n * (size_t)cap.channels * sizeof(int16_t));
    for (i = 0; i < n * cap.channels; i++) {
        int32_t v = block[i];
        int32_t a = v < 0 ? -v : v;

        if (a > cap.peak)
            cap.peak = (int16_t)a;
        cap.sum_sq += (double)v * (double)v;
    }
    cap.len += (size_t)n;
    cap.bursts++;
    return 1;
}

static int write_wav(const char *path, const int16_t *pcm, size_t frames, int rate, int channels)
{
    FILE *f;
    unsigned char hdr[44];
    uint32_t data_bytes = (uint32_t)(frames * (size_t)channels * sizeof(int16_t));
    uint32_t byte_rate = (uint32_t)(rate * channels * 2);

    if (path == NULL || pcm == NULL)
        return -1;
    f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        return -1;
    }
    memcpy(hdr, "RIFF", 4);
    hdr[4] = (unsigned char)(36 + data_bytes);
    hdr[5] = (unsigned char)((36 + data_bytes) >> 8);
    hdr[6] = (unsigned char)((36 + data_bytes) >> 16);
    hdr[7] = (unsigned char)((36 + data_bytes) >> 24);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    hdr[16] = 16; hdr[17] = 0; hdr[18] = 0; hdr[19] = 0;
    hdr[20] = 1; hdr[21] = 0;                       /* PCM */
    hdr[22] = (unsigned char)channels;
    hdr[23] = 0;
    hdr[24] = (unsigned char)rate;
    hdr[25] = (unsigned char)(rate >> 8);
    hdr[26] = (unsigned char)(rate >> 16);
    hdr[27] = (unsigned char)(rate >> 24);
    hdr[28] = (unsigned char)byte_rate;
    hdr[29] = (unsigned char)(byte_rate >> 8);
    hdr[30] = (unsigned char)(byte_rate >> 16);
    hdr[31] = (unsigned char)(byte_rate >> 24);
    hdr[32] = (unsigned char)(channels * 2);
    hdr[33] = 0;
    hdr[34] = 16; hdr[35] = 0;                      /* 16-bit */
    memcpy(hdr + 36, "data", 4);
    hdr[40] = (unsigned char)data_bytes;
    hdr[41] = (unsigned char)(data_bytes >> 8);
    hdr[42] = (unsigned char)(data_bytes >> 16);
    hdr[43] = (unsigned char)(data_bytes >> 24);
    fwrite(hdr, 1, sizeof(hdr), f);
    fwrite(pcm, 1, data_bytes, f);
    fclose(f);
    return 0;
}

/* "Nobody presses a key": the pump the voice's blocking loop asks about. */
static int audio_no_key(void)
{
    return 0;
}

static void run_audio(const sc3_platform *platform, const char *exe_path, const char *game_dir_in,
                      const char *data_dir_in, int sfx, int voice, int music, double seconds,
                      const char *wav_path)
{
    sc3_data data;
    sc3_platform cap_platform;
    const sc3_platform *drv;
    sc3_platform_config cfg;
    sc3_input in;
    char err[256];
    char gdir_buf[SC3_PATH_MAX];
    char stats[256];
    const char *gdir = game_dir_in;
    double limit = seconds > 0.0 ? seconds : 2.0;
    uint32_t start;
    int capture;

    if (gdir == NULL) {
        sc3_path_dirname(exe_path, gdir_buf, sizeof(gdir_buf));
        gdir = gdir_buf;
    }
    game_files_set_game_dir(gdir);
    game_files_set_data_dir(data_dir_in != NULL ? data_dir_in : gdir);
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return;
    }

    capture = (wav_path != NULL) || (strcmp(platform->name, "null") == 0);
    drv = platform;
    if (capture) {
        memset(&cap, 0, sizeof(cap));
        cap_platform = *sc3_platform_find("null");
        cap_platform.name = "capture";
        cap_platform.open_audio = cap_open;
        cap_platform.close_audio = cap_close;
        cap_platform.poll = cap_poll;
        drv = &cap_platform;
    } else {
        memset(&cfg, 0, sizeof(cfg));
        cfg.title = "Star Control 3 - audio";
        cfg.width = SCREEN_W;
        cfg.height = SCREEN_H;
        cfg.scale = 1;
        err[0] = '\0';
        if (platform->init(&cfg, err, sizeof(err)) != 0) {
            fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
            sc3_data_close(&data);
            return;
        }
    }

    err[0] = '\0';
    if (audio_init(drv, &data, err, sizeof(err)) != 0) {
        fprintf(stderr, "no sound bank: %s\n", err[0] != '\0' ? err : "STAR001.VOC not found");
        if (!capture)
            platform->shutdown();
        sc3_data_close(&data);
        return;
    }
    audio_stats(stats, sizeof(stats));
    printf("audio: %s, device=%s\n", stats, capture ? "capture" : "backend");

    if (music >= 0) {
        music_play_with_trigger((short)music, 0);
        printf("audio: music %d requested, %d sequence(s) in GM.XMI, %s\n", music,
               audio_music_bank_count(),
               music_is_playing((short)music)
                   ? "and it plays (the MDI driver on the OPL3 emulation)"
                   : (audio_music_slot_sequence((short)music)
                          ? "its XMIDI is loaded but the music is off (no MDI driver, see stderr)"
                          : "and the track is silent"));
    }
    if (sfx >= 0) {
        int bytes = voice_record_field((short)sfx);
        unsigned ms = sfx_duration_ms((short)sfx);

        play_sfx((short)sfx, 1, NULL);
        printf("audio: sfx 0x%X: %d byte(s), %u ms, playing=%d\n", sfx, bytes, ms,
               sfx_is_playing((short)sfx));
    }
    if (voice >= 0) {
        printf("audio: voice %d: %d byte(s), playing it through the mixer\n", voice,
               voice_record_field((short)voice));
        audio_enable_voice(1);
        input_set_pump(audio_no_key);
        voice_play_blocking((short)voice, 0);
        input_set_pump(NULL);
    }

    /* Let the mixer run out (or the clock run out) so the capture fills. */
    memset(&in, 0, sizeof(in));
    start = platform->ticks_ms();
    while ((double)(platform->ticks_ms() - start) < limit * 1000.0) {
        int active = sc3_mixer_active() != 0;

        if (!drv->poll(&in) || in.quit)
            break;
        if (!active && !capture)
            break;
        if (!active && cap.len > 0 && sc3_mixer_active() == 0)
            break;
        /* A capture has no wall clock of its own (the null backend's ticks only
         * move in its own poll), and the music loops for ever - so the limit of
         * a capture run is a budget of mixed frames, not time. */
        if (capture && (double)cap.len >= limit * (double)sc3_mixer_rate())
            break;
        platform->sleep_ms(5);
    }

    if (capture) {
        double rms = cap.len > 0 ? sqrt(cap.sum_sq / (double)cap.len / (double)cap.channels) : 0.0;

        printf("audio: captured %u frame(s) (%.0f ms), peak %d, rms %.0f\n", (unsigned)cap.len,
               cap.len * 1000.0 / (double)sc3_mixer_rate(), (int)cap.peak, rms);
        if (wav_path != NULL) {
            if (write_wav(wav_path, cap.pcm, cap.len, sc3_mixer_rate(), cap.channels) == 0)
                printf("audio: wrote %s\n", wav_path);
        }
        free(cap.pcm);
        cap.pcm = NULL;
    }

    audio_shutdown();
    if (!capture)
        platform->shutdown();
    sc3_data_close(&data);
}

/* --- --melee: a battle (P5) ---------------------------------------------
 * Two ways to fight: `--scenario N` puts two named classes into the arena (the
 * pairs below), `--autoplay N` lets the game build two computer fleets the way
 * `melee_fleet_generate` does and runs up to N frames of the real battle -
 * `melee_collision_pass`, `melee_update_world`, the ships' own movement, their
 * weapons, the AI.  The frame that is drawn and dumped is the game's own
 * renderer: the starfield, every object by its class, the HUD bar and the two
 * crew/energy bars. */
static void run_melee(const sc3_platform *platform, const char *exe_path, const char *data_dir,
                      int scenario, int autoplay, int fleet_limit, int steps, int loop,
                      int scale, int max_frames,
                      const char *dump_path, unsigned seed)
{
    static const int pairs[3][2] = { { 4, 5 }, { 1, 2 }, { 12, 13 } };
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    sc3_data data;
    char err[256];
    int i;
    int lit = 0;
    int distinct = 0;
    int seen[256];
    int frames_run = 0;
    int cls0 = 0;
    int cls1 = 0;

    game_files_set_data_dir(data_dir != NULL ? data_dir : ".");
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "melee: %s\n", err);
        return;
    }
    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - melee";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    cfg.headless_frames = (strcmp(platform->name, "null") == 0)
                              ? (max_frames > 0 ? max_frames : 2) : 0;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        platform->shutdown();
        sc3_data_close(&data);
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    reset_palette_lut();
    palette_set_defaults();
    init_text_system();
    init_picture_cache();
    hooks_reset();
    /* the same list every driver binds (`sc3_worlds_bind`): the battle needs the
     * melee's templates, its globals and the fleet module alike */
    err[0] = '\0';
    if (sc3_worlds_bind(&data, err, sizeof(err)) != 0) {
        fprintf(stderr, "melee: %s\n", err);
        platform->shutdown();
        sc3_data_close(&data);
        return;
    }
    if (game_melee_starfield_init() != 0) {
        fprintf(stderr, "melee: the star sprite (STAR001.PIC record 0) is missing - pass --data\n");
        goto done;
    }
    if (!audio_open_virtual(&data, err, sizeof(err)))
        fprintf(stderr, "melee: the sound is silent: %s\n", err);
    if (loop) {
        /* the game's own wrapper: game_main_loop runs the rounds and the frames
         * itself (game_melee_loop.c); the driver only supplies the fleets, the
         * clock and the presentation */
        if (game_melee_battle_prepare_fleets(seed, 5, 7, fleet_limit) != 0) {
            fprintf(stderr, "melee: the fleets could not be generated\n");
            goto done;
        }
        /* a headless run does not wait 40 ms a frame */
        *(signed char *)sc3_data_at(&data, 0x000C1206u) = 1;
        melee_set_present(NULL);
        game_main_loop();
        frames_run = melee_frames_run();
        printf("melee: the loop ran %d frame(s) of the game's own wrapper\n", frames_run);
    } else if (autoplay > 0) {
        /* two computer fleets, generated from the catalogue */
        if (game_melee_battle_start(seed, 5, 7, 0, 0, fleet_limit) != 0) {
            fprintf(stderr, "melee: the fleets could not be generated\n");
            goto done;
        }
    } else {
        if (scenario < 0 || scenario >= 3) {
            fprintf(stderr, "melee: there is no scenario %d (0..2)\n", scenario);
            goto done;
        }
        cls0 = pairs[scenario][0];
        cls1 = pairs[scenario][1];
        if (game_melee_battle_start(seed, 6, 6, cls0, cls1, 0) != 0) {
            fprintf(stderr, "melee: scenario %d does not start\n", scenario);
            goto done;
        }
    }
    if (!loop) {
        int limit = autoplay > 0 ? autoplay : (steps > 0 ? steps : 60);

        if (steps > 0 && steps < limit)
            limit = steps;
        int side;

        {
            /* SC3_MELEE_TRACE: the battle as a timeline (a driver instrument, so the
             * engine keeps its own code; every field is the record's own). */
            const char *tr_path = getenv("SC3_MELEE_TRACE");
            const char *tr_every = getenv("SC3_MELEE_TRACE_EVERY");
            FILE *tr = (tr_path != NULL) ? fopen(tr_path, "w") : NULL;
            int every = (tr_every != NULL) ? atoi(tr_every) : 60;

            if (every <= 0)
                every = 60;
            if (tr != NULL)
                fprintf(tr, "melee battle: seed %u, fleet limit %d, budget %d frame(s)\n",
                        seed, fleet_limit, limit);
            for (i = 0; i < limit; i++) {
                frames_run++;
                if (tr != NULL && (i % every) == 0) {
                    int sd;

                    fprintf(tr, "f=%d objects=%d over=%d winner=%d\n", i,
                            game_melee_object_count(), game_melee_battle_over(),
                            game_melee_battle_winner());
                    for (sd = 0; sd < 2; sd++) {
                        const struct melee_ship *s = game_melee_battle_ship_record(sd);
                        const struct melee_obj *o = game_melee_battle_ship(sd);

                        if (s == NULL)
                            continue;
                        fprintf(tr, "  side %d: cls=%d crew=%d/%d energy=%d/%d", sd,
                                (int)s->cls, (int)s->crew, (int)s->max_crew,
                                (int)s->energy, (int)s->max_energy);
                        if (o != NULL)
                            fprintf(tr, " pos=(%d,%d) vel=(%d,%d) ang=%d hp=%d face=%d",
                                    o->pos.x >> 16, o->pos.y >> 16, o->vel.x >> 16,
                                    o->vel.y >> 16, (int)o->vel.angle, (int)o->hp,
                                    (int)o->facing);
                        fprintf(tr, "\n");
                    }
                    fflush(tr);
                }
                if (game_melee_battle_frame()) {
                    if (tr != NULL)
                        fprintf(tr, "f=%d the battle is over after %d frame(s), winner %d\n",
                                i, frames_run, game_melee_battle_winner());
                    break;
                }
            }
            if (tr != NULL) {
                fclose(tr);
                printf("melee: the battle trace is in %s\n", tr_path);
            }
        }
        if (autoplay > 0) {
            printf("melee: autoplay: %d frame(s), %s, winner %d, %d object(s)\n",
                   frames_run, game_melee_battle_over() ? "over" : "still running",
                   game_melee_battle_winner(), game_melee_battle_ship_count());
            for (side = 0; side < 2; side++) {
                const struct melee_ship *s = game_melee_battle_ship_record(side);

                if (s != NULL)
                    printf("melee: side %d: class %d, crew %d/%d, energy %d/%d, waiting %d\n",
                           side, (int)s->cls, (int)s->crew, (int)s->max_crew,
                           (int)s->energy, (int)s->max_energy, melee_player_count(side));
            }
        } else {
            printf("melee: scenario %d (classes %d and %d): %d frame(s), %d object(s)\n",
                   scenario, cls0, cls1, frames_run, game_melee_battle_ship_count());
        }
    }
    {
        int side;

        for (side = 0; side < 2; side++) {
            struct melee_obj *o = game_melee_battle_ship(side);
            const struct melee_ship *s = game_melee_battle_ship_record(side);

            printf("melee: ship %d: class %d, object class %d, position %d,%d, facing %d, "
                   "%d object(s)\n",
                   side, s != NULL ? (int)s->cls : -1, o != NULL ? (int)o->cls : -1,
                   o != NULL ? (o->pos.x >> 16) : -1, o != NULL ? (o->pos.y >> 16) : -1,
                   o != NULL ? (int)o->facing : -1, game_melee_battle_ship_count());
        }
    }
    clear_screen(0);
    game_melee_battle_render();
    for (i = 0; i < 256; i++)
        seen[i] = 0;
    for (i = 0; i < SCREEN_W * SCREEN_H; i++) {
        unsigned char c = (*screen_surface.pixels)[i];

        if (c != 0)
            lit++;
        seen[c] = 1;
    }
    for (i = 0; i < 256; i++)
        distinct += seen[i] ? 1 : 0;
    printf("melee: %d pixel(s) drawn, %d colour(s) used\n", lit, distinct);
    for (i = 0; i < 256; i++)
        sc3_palette_set(&pal, i, palette_lut[i * 3], palette_lut[i * 3 + 1], palette_lut[i * 3 + 2]);
    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    for (i = 0; i < (max_frames > 0 ? max_frames : 2); i++) {
        int running = platform->poll(&in);

        sc3_clock_update(platform->ticks_ms());
        if (!running || in.quit)
            break;
        platform->present(&screen, &pal);
        platform->sleep_ms(SC3_FRAME_MS);
    }
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);
done:
    audio_shutdown();
    game_melee_starfield_free();
    game_melee_shutdown();
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
}

/* --- --movie: play a movie of the game's own film library ---------------
 * `--movie ID` opens `STARnnn.Q` (asset kind 4, found in the data directory or
 * its `Q` subdirectory), decodes the chunk stream and draws each frame with the
 * game's own code: the decoder, the viewport, the palette and - when the sound
 * bank is there - the soundtrack.  `--frames N` bounds it; a headless run can
 * `--dump` the frame it stopped on. */
static void run_movie(const sc3_platform *platform, const char *exe_path, const char *data_dir,
                      int id, int max_frames, int scale, const char *dump_path)
{
    sc3_platform_config cfg;
    sc3_surface screen;
    sc3_palette pal;
    sc3_input in;
    sc3_data data;
    char err[256];
    int frames = 0;
    int running = 1;

    game_files_set_data_dir(data_dir != NULL ? data_dir : ".");
    err[0] = '\0';
    if (sc3_data_open(&data, exe_path, err, sizeof(err)) != 0) {
        fprintf(stderr, "movie: %s\n", err);
        return;
    }
    memset(&cfg, 0, sizeof(cfg));
    cfg.title = "Star Control 3 - movie";
    cfg.width = SCREEN_W;
    cfg.height = SCREEN_H;
    cfg.scale = scale > 0 ? scale : 1;
    err[0] = '\0';
    if (platform->init(&cfg, err, sizeof(err)) != 0) {
        fprintf(stderr, "backend %s failed: %s\n", platform->name, err);
        sc3_data_close(&data);
        return;
    }
    if (game_video_init(SCREEN_W, SCREEN_H) != 0) {
        platform->shutdown();
        sc3_data_close(&data);
        return;
    }
    sc3_surface_wrap(&screen, game_video_pixels(NULL, NULL, NULL), SCREEN_W, SCREEN_H, SCREEN_W);
    reset_palette_lut();
    palette_set_defaults();
    clear_screen(0);
    init_text_system();
    hooks_reset();
    game_movie_bind_image(&data);
    game_movie_set_clock(sc3_clock_ms, platform->sleep_ms);
    game_movie_set_viewport(0, 0x50);
    err[0] = '\0';
    if (audio_init(platform, &data, err, sizeof(err)) == 0)
        printf("movie: sound %s\n", audio_device_open() ? "on" : "silent (no device)");
    if (!game_movie_open_asset(id)) {
        fprintf(stderr, "movie: STAR%03d.Q not found (data dir '%s')\n", id, game_files_data_dir());
        audio_shutdown();
        game_video_shutdown();
        platform->shutdown();
        sc3_data_close(&data);
        return;
    }
    printf("movie: STAR%03d.Q: %dx%d, %d frame(s) at %d fps\n", id, game_movie_width(),
           game_movie_height(), game_movie_frames_shown(), game_movie_fps());
    memset(&in, 0, sizeof(in));
    sc3_clock_reset(platform->ticks_ms());
    while (running) {
        if (!game_movie_render_frame())
            break;
        game_movie_show_frame();
        {
            int i;

            for (i = 0; i < 256; i++)
                sc3_palette_set(&pal, i, palette_lut[i * 3], palette_lut[i * 3 + 1],
                                palette_lut[i * 3 + 2]);
        }
        platform->present(&screen, &pal);
        frames++;
        running = platform->poll(&in);
        if (max_frames > 0 && frames >= max_frames)
            break;
        game_movie_sync(game_movie_fps());
    }
    printf("movie: %d frame(s) drawn, last frame %d\n", frames, game_movie_frame_no());
    if (dump_path != NULL)
        frame_dump(&screen, &pal, dump_path);
    game_movie_close();
    audio_shutdown();
    font_cache_free_all();
    game_video_shutdown();
    platform->shutdown();
    sc3_data_close(&data);
}

/* --- --qmovie: the .Q decoder, frame by frame ---------------------------
 * Frames come out as hashes (and as a PPM when --dump is given), which is how
 * the decoder was checked: the same frames from Tools/sc3_formats/q_decode.py,
 * which is itself checked against the game's code in an emulator. */
static uint32_t q_fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    size_t i;

    for (i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

static void run_qmovie(const char *path, const char *exe_path, int dump_index,
                       const char *dump_path, int want_frames)
{
    FILE *f;
    long len;
    uint8_t *file;
    sc3_q_header hdr;
    sc3_q_decoder dec;
    sc3_q_surface surface;
    uint8_t *pixels;
    uint8_t patterns[512];
    uint8_t palette[256 * 3];
    int have_palette = 0;
    sc3_data data;
    const int32_t *offs = NULL;
    char err[256];
    size_t pos;
    int index = 0;
    int audio_chunks = 0;
    int riff = 0;

    if (exe_path != NULL) {
        err[0] = '\0';
        if (sc3_data_open(&data, exe_path, err, sizeof(err)) == 0) {
            offs = (const int32_t *)sc3_data_at_n(&data, 0xDD25C, 256 * 4);
        } else {
            fprintf(stderr, "qmovie: %s\n", err);
        }
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "qmovie: cannot open %s\n", path);
        return;
    }
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    file = (uint8_t *)malloc((size_t)len);
    if (file == NULL || fread(file, 1, (size_t)len, f) != (size_t)len) {
        fprintf(stderr, "qmovie: cannot read %s\n", path);
        fclose(f);
        free(file);
        return;
    }
    fclose(f);

    if (sc3_q_parse_header(file, (size_t)len, &hdr) != 0) {
        fprintf(stderr, "qmovie: %s is not a .Q movie\n", path);
        free(file);
        return;
    }
    printf("qmovie: %s: %dx%d pixels (%dx%d blocks), %d frame(s), fps %d, flags 0x%04X, "
           "%ld bytes\n", path, hdr.width_blocks * 4, hdr.height_blocks * 4, hdr.width_blocks,
           hdr.height_blocks, hdr.frames, hdr.fps, hdr.flags, len);

    sc3_q_decoder_init(&dec, hdr.width_blocks, hdr.height_blocks);
    sc3_q_bind_offsets(&dec, offs);
    pixels = (uint8_t *)calloc(1, (size_t)hdr.height_blocks * 4u * (size_t)SC3_Q_STRIDE);
    if (pixels == NULL) {
        free(file);
        return;
    }
    surface.pixels = pixels;
    surface.size = (size_t)hdr.height_blocks * 4u * (size_t)SC3_Q_STRIDE;
    memset(patterns, 0, sizeof(patterns));
    memset(palette, 0, sizeof(palette));

    pos = SC3_Q_HEADER;
    for (;;) {
        sc3_q_chunk ch;
        int rc = sc3_q_chunk_next(file, (size_t)len, &pos, &ch);
        sc3_q_stats st;

        if (rc == 0)
            break;
        if (rc < 0) {
            fprintf(stderr, "qmovie: a chunk runs past the end of the file (op %d)\n", ch.op);
            break;
        }
        if (ch.op == 1 && ch.len == 768) {
            memcpy(palette, file + ch.off, 768);
            have_palette = 1;
        } else if (ch.op == 5 && ch.len <= sizeof(patterns)) {
            /* the game reads every pattern chunk into the same buffer, so they
             * accumulate: a frame uses the set current at its place */
            memcpy(patterns, file + ch.off, ch.len);
        } else if (ch.op == 8) {
            riff = (int)ch.len;
        } else if (ch.op == 10) {
            audio_chunks++;
        } else if (ch.op == 2 || ch.op == 9 || ch.op == 11) {
            int delta = ch.op == 11;

            sc3_q_set_patterns(&dec, patterns, sizeof(patterns));
            if (sc3_q_decode_frame(&dec, &surface, &surface, file + ch.off, ch.len, delta, &st) != 0) {
                fprintf(stderr, "qmovie: frame %d does not decode\n", index);
                break;
            }
            printf("frame %3d: op %2d cells %5u consumed %6u patterns>=128 %u fnv %08X%s\n",
                   index, ch.op, st.cells, st.consumed, st.hi_pattern,
                   q_fnv(pixels, surface.size), ch.op == 9 ? "  (the base: decoded, not shown)" : "");
            if ((index == dump_index || (dump_index < 0 && dump_path != NULL)) && dump_path != NULL) {
                /* a PPM: the palette is the game's 6-bit one, expanded the way
                 * the CD's pictures are - or the raw surface for a `.raw` name
                 * (what Tools/sc3_formats/q_decode.py writes, so the two can
                 * be compared byte for byte).  `--index -1` writes every
                 * frame as "<path>.<NN>.raw". */
                char outpath[SC3_PATH_MAX];
                FILE *out;
                int y;
                size_t n;

                if (dump_index < 0)
                    snprintf(outpath, sizeof(outpath), "%s.%02d.raw", dump_path, index);
                else
                    snprintf(outpath, sizeof(outpath), "%s", dump_path);
                out = fopen(outpath, "wb");
                n = strlen(outpath);

                if (out != NULL && n >= 4 && strcmp(outpath + n - 4, ".raw") == 0) {
                    fwrite(pixels, 1, surface.size, out);
                    fclose(out);
                    printf("qmovie: frame %d written to %s (%u bytes)\n", index, outpath,
                           (unsigned)surface.size);
                    out = NULL;
                }
                if (out != NULL) {
                    fprintf(out, "P6\n%d %d\n255\n", hdr.width_blocks * 4, hdr.height_blocks * 4);
                    for (y = 0; y < hdr.height_blocks * 4; y++) {
                        int x;

                        for (x = 0; x < hdr.width_blocks * 4; x++) {
                            unsigned idx = pixels[(size_t)y * SC3_Q_STRIDE + (size_t)x];
                            unsigned char rgb[3];

                            if (have_palette) {
                                unsigned r = palette[idx * 3] & 0x3F;
                                unsigned g = palette[idx * 3 + 1] & 0x3F;
                                unsigned b = palette[idx * 3 + 2] & 0x3F;

                                rgb[0] = (unsigned char)((r << 2) | (r >> 4));
                                rgb[1] = (unsigned char)((g << 2) | (g >> 4));
                                rgb[2] = (unsigned char)((b << 2) | (b >> 4));
                            } else {
                                rgb[0] = rgb[1] = rgb[2] = (unsigned char)idx;
                            }
                            fwrite(rgb, 1, 3, out);
                        }
                    }
                    fclose(out);
                    printf("qmovie: frame %d written to %s\n", index, dump_path);
                }
            }
            index++;
            if (want_frames > 0 && index >= want_frames)
                break;
        }
    }
    printf("qmovie: %d frame(s) decoded, %d audio chunk(s) of %d byte(s), RIFF header %d byte(s)\n",
           index, audio_chunks, 4410, riff);
    free(pixels);
    free(file);
}

int main(int argc, char **argv)
{
    static char stdout_line_buffer[8192];
    const char *backend = NULL;
    const char *exe = NULL;
    int want_selftest = 0;
    int want_info = 0;
    int frames = 0;
    int scale = 1;
    int scale_given = 0;                /* --scale N was given: it wins over the cfg */
    const char *dump_path = NULL;
    const char *show_pic = NULL;
    int pic_index = 1;
    int show_sprite = -1;
    int sprite_count = 1;
    const char *data_dir = NULL;
    const char *game_dir = NULL;
    const char *volume = NULL;          /* --volume: the retail CD's container   */
    int want_unpack = 0;                /* --unpack-volume                       */
    const char *unpack_to = NULL;       /* --unpack-to: where the members go    */
    const char *show_text = NULL;
    const char *dump_strings = NULL;
    int want_world = 0;
    int want_colonies = 0;
    int want_fleets = 0;
    int want_screen = 0;
    int want_tctx = 0;
    int want_dialog = 0;
    int want_orbit = 0;
    int planet = -1;
    int system_index = -1;
    int system_screen = -1;
    int want_galaxy = 0;
    int want_play = 0;
    int pick_planet = -1;
    int menu_choice = -1;
    int race_given = 0;
    int claim_race = -1;
    int want_orbit_dialog = 0;
    int help_which = 0;                 /* --help-screen N: the help to open    */
    int help_page = 0;                  /* --help-page P: stop and dump at P    */
    const char *trace_path = NULL;      /* --trace FILE: the oracle's trace    */
    const char *log_path = NULL;        /* --log FILE: the run log ("-" = none) */
    int want_crash_test = 0;            /* --crash-test: crash on purpose        */
    const char *state_save = NULL;      /* --state-save FILE: the oracle's save */
    const char *state_save_loop = NULL; /* --state-save-loop FILE: the loop's end */
    int state_save_startup = 0;         /* --state-save-startup: the DOS main's moment */
    int want_script = 0;                /* --script: the scripted player of --play */
    int want_hyper_fight = 0;           /* --hypermelee-fight: press Fight headless */
    int want_hm_fleets = 0;             /* --hypermelee-fleets: write two fleets    */
    int no_intro = 0;                   /* --no-intro: skip the splash and the messages */
    int allow_startup_save = 0;         /* --allow-startup-save: write RESTART.DAT     */
    int want_audio = 0;
    int audio_sfx_id = -1;
    int audio_voice_id = -1;
    int audio_music_id = -1;
    double audio_seconds = 0.0;
    const char *wav_path = NULL;
    const char *qmovie_path = NULL;
    int movie_id = -1;
    int want_melee = 0;
    int scenario = 0;
    int autoplay = 0;
    int fleet_limit = 0;
    int melee_loop = 0;
    unsigned battle_seed = 1234u;
    int steps = 0;
    int race = 0;
    /* PORT-ONLY: the installed start (include/sc3/sc3_cfg.h,
     * portable_docs/LAUNCHER.md).  `cfg` has to live for the whole of main: the
     * play path keeps pointers into its directory strings. */
    int want_demo = 0;                  /* --demo: the frame-loop self check       */
    int want_launcher = 0;              /* --launcher: ask, whatever the cfg says  */
    const char *cfg_path = NULL;        /* --cfg FILE: another configuration file  */
    int installed_start = 0;            /* no mode was named: the game, or the launcher */
    int cfg_found = 0;                  /* sc3_port.cfg was read                    */
    sc3_cfg cfg;
    char cfg_exe[SC3_PATH_MAX];
    int i;
    const sc3_platform *platform;

    /* One write, one flush: the driver's report is how a run that stopped part way
     * says where it stopped, and a buffered stdout hides exactly that (a window run
     * of this session hung and printed nothing at all).  Unbuffered, not line
     * buffered: this CRT does not honour `_IOLBF` on a redirected stdout.  The
     * buffer argument is required - MSVC rejects a size of 0 by failing the
     * process fast, before a single line of the report. */
    setvbuf(stdout, stdout_line_buffer, _IONBF, sizeof(stdout_line_buffer));
    /* The crash report (game_crash.c): always on, `SC3_CRASH_TRACE=0` turns it
     * off.  A crash writes sc3_crash.txt (the exception, the stack with names
     * when the PDB is there, the game's last steps) next to the run log. */
    game_crash_trace_install();

    /* PORT-ONLY: `cfg` is only filled when the run is an installed start, but the
     * log's own default path looks at it; zeroed here so that "was it read" is
     * the flag (`cfg_found`) and never an accident of the stack. */
    memset(&cfg, 0, sizeof(cfg));

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage();
            return 0;
        } else if (strcmp(argv[i], "--selftest") == 0) {
            want_selftest = 1;
        } else if (strcmp(argv[i], "--info") == 0) {
            want_info = 1;
        } else if (strcmp(argv[i], "--demo") == 0) {
            /* the port's own frame loop: a self check that needs no game data */
            want_demo = 1;
        } else if (strcmp(argv[i], "--launcher") == 0) {
            /* PORT-ONLY: ask for the folders even when the cfg already answers */
            want_launcher = 1;
        } else if (strcmp(argv[i], "--unpack-volume") == 0) {
            /* PORT-ONLY: write the retail CD's packed game half into a folder */
            want_unpack = 1;
        } else if (strcmp(argv[i], "--volume") == 0 && i + 1 < argc) {
            volume = argv[++i];
        } else if (strcmp(argv[i], "--unpack-to") == 0 && i + 1 < argc) {
            unpack_to = argv[++i];
        } else if (strcmp(argv[i], "--cfg") == 0 && i + 1 < argc) {
            /* PORT-ONLY: another configuration file than the one next to the exe */
            cfg_path = argv[++i];
        } else if (strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
            backend = argv[++i];
        } else if (strcmp(argv[i], "--exe") == 0 && i + 1 < argc) {
            exe = argv[++i];
        } else if (strcmp(argv[i], "--show-pic") == 0 && i + 1 < argc) {
            show_pic = argv[++i];
        } else if (strcmp(argv[i], "--show-sprite") == 0 && i + 1 < argc) {
            show_sprite = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--show-text") == 0 && i + 1 < argc) {
            show_text = argv[++i];
        } else if (strcmp(argv[i], "--screen") == 0) {
            want_screen = 1;
        } else if (strcmp(argv[i], "--tctx") == 0) {
            want_tctx = 1;
        } else if (strcmp(argv[i], "--fleets") == 0) {
            want_fleets = 1;
        } else if (strcmp(argv[i], "--colonies") == 0) {
            want_colonies = 1;
        } else if (strcmp(argv[i], "--world") == 0) {
            want_world = 1;
        } else if (strcmp(argv[i], "--dump-strings") == 0 && i + 1 < argc) {
            dump_strings = argv[++i];
        } else if (strcmp(argv[i], "--game-dir") == 0 && i + 1 < argc) {
            game_dir = argv[++i];
        } else if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (strcmp(argv[i], "--count") == 0 && i + 1 < argc) {
            sprite_count = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--index") == 0 && i + 1 < argc) {
            pic_index = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--dialog") == 0) {
            want_dialog = 1;
        } else if (strcmp(argv[i], "--nested") == 0) {
            /* --dialog --nested: the conversation is a *nested* one (a unit's
             * dialogue over the current screen), not the full dialogue screen */
            want_nested = 1;
        } else if (strcmp(argv[i], "--orbit") == 0) {
            want_orbit = 1;
        } else if (strcmp(argv[i], "--galaxy-map") == 0) {
            want_galaxy = 1;
        } else if (strcmp(argv[i], "--play") == 0) {
            want_play = 1;
        } else if (strcmp(argv[i], "--system-screen") == 0 && i + 1 < argc) {
            system_screen = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--pick") == 0 && i + 1 < argc) {
            pick_planet = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--orbit-at") == 0 && i + 1 < argc) {
            /* the planet the command fleet is standing at (`orbit_planet`): the
             * one the system screen draws turning, and the target the orbit view
             * would open - set *without* leaving the screen, which `--pick` does */
            orbit_at_planet = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--menu-choice") == 0 && i + 1 < argc) {
            menu_choice = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--system") == 0 && i + 1 < argc) {
            system_index = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--claim") == 0 && i + 1 < argc) {
            claim_race = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--planet") == 0 && i + 1 < argc) {
            planet = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--race") == 0 && i + 1 < argc) {
            race = atoi(argv[++i]);
            race_given = 1;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--orbit-dialog") == 0 && i + 1 < argc) {
            want_orbit_dialog = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--orbit-verb") == 0 && i + 1 < argc) {
            /* hex (0x...) or decimal: the artifact verb the orbit view's slot menu
             * would run - 0x29C90 is ICOM's "Talk to" */
            const char *va = argv[++i];

            orbit_verb_va = (unsigned int)strtoul(va, NULL, 0);
        } else if (strcmp(argv[i], "--help-screen") == 0 && i + 1 < argc) {
            help_which = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--help-page") == 0 && i + 1 < argc) {
            help_page = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--monkey") == 0 && i + 1 < argc) {
            g_monkey.on = 1;
            g_monkey.seed = (uint32_t)strtoul(argv[++i], NULL, 0);
            g_monkey.x = 320;
            g_monkey.y = 240;
        } else if (strcmp(argv[i], "--crash-test") == 0) {
            want_crash_test = 1;
        } else if (strcmp(argv[i], "--log") == 0 && i + 1 < argc) {
            log_path = argv[++i];
        } else if (strcmp(argv[i], "--trace") == 0 && i + 1 < argc) {
            trace_path = argv[++i];
        } else if (strcmp(argv[i], "--state-save") == 0 && i + 1 < argc) {
            state_save = argv[++i];
        } else if (strcmp(argv[i], "--state-save-loop") == 0 && i + 1 < argc) {
            state_save_loop = argv[++i];
        } else if (strcmp(argv[i], "--state-save-startup") == 0) {
            state_save_startup = 1;
        } else if (strcmp(argv[i], "--script") == 0) {
            want_script = 1;
    } else if (strcmp(argv[i], "--hypermelee-fight") == 0) {
        want_hyper_fight = 1;
    } else if (strcmp(argv[i], "--hypermelee-fleets") == 0) {
        /* writes two one-ship fleets into the game directory: a staged copy only */
        want_hm_fleets = 1;
        } else if (strcmp(argv[i], "--no-intro") == 0) {
            no_intro = 1;
        } else if (strcmp(argv[i], "--allow-startup-save") == 0) {
            allow_startup_save = 1;
        } else if (strcmp(argv[i], "--audio") == 0) {
            want_audio = 1;
        } else if (strcmp(argv[i], "--sfx") == 0 && i + 1 < argc) {
            audio_sfx_id = (int)strtol(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--voice") == 0 && i + 1 < argc) {
            audio_voice_id = (int)strtol(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--music") == 0 && i + 1 < argc) {
            audio_music_id = (int)strtol(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--music-regs") == 0 && i + 2 < argc) {
            /* the music engine's register log (game_music.c reads its own
             * options: --seconds, --game-dir, --music-fade/-master/-stop ...) */
            return music_regs_main(argc, argv);
        } else if (strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
            audio_seconds = atof(argv[++i]);
        } else if (strcmp(argv[i], "--wav") == 0 && i + 1 < argc) {
            wav_path = argv[++i];
        } else if (strcmp(argv[i], "--melee") == 0) {
            want_melee = 1;
        } else if (strcmp(argv[i], "--loop") == 0) {
            melee_loop = 1;
        } else if (strcmp(argv[i], "--autoplay") == 0 && i + 1 < argc) {
            autoplay = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--fleet") == 0 && i + 1 < argc) {
            fleet_limit = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--steps") == 0 && i + 1 < argc) {
            steps = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            battle_seed = (unsigned)strtoul(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--scenario") == 0 && i + 1 < argc) {
            scenario = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--movie") == 0 && i + 1 < argc) {
            movie_id = (int)strtol(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--qmovie") == 0 && i + 1 < argc) {
            qmovie_path = argv[++i];
        } else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
            dump_path = argv[++i];
        } else if (strcmp(argv[i], "--dump-mode") == 0 && i + 1 < argc) {
            dump_mode = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
            scale = atoi(argv[++i]);
            scale_given = 1;
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            print_usage();
            return 2;
        }
    }

    /* The oracle's trace (game_trace.h): every driver writes the same format, so
     * `tools/oracle/compare.py` can diff two runs - or a run against the DOS
     * build's own trace. */
    if (trace_path != NULL) {
        if (game_trace_open(trace_path) != 0) {
            fprintf(stderr, "trace: cannot write '%s'\n", trace_path);
            return 1;
        }
        atexit(game_trace_close);
    }

    if (want_selftest || want_info) {
        if (want_info) {
            sc3_data data;
            char err[256];
            char line[512];
            char found[SC3_PATH_MAX];

            if (exe == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found)))
                exe = found;
            if (exe == NULL) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            err[0] = '\0';
            if (sc3_data_open(&data, exe, err, sizeof(err)) != 0) {
                fprintf(stderr, "%s\n", err);
                return 1;
            }
            sc3_data_describe(&data, line, sizeof(line));
            printf("%s\n", line);
            printf("  page size      %u\n", (unsigned)data.le.page_size);
            printf("  pages          %u\n", (unsigned)data.le.page_count);
            printf("  stub offset    %06X\n", (unsigned)data.le.stub_offset);
            printf("  LE offset      %06X\n", (unsigned)data.le.le_offset);
            printf("  entry object   %u + %06X\n", (unsigned)data.le.entry_object,
                   (unsigned)data.le.entry_offset);
            printf("  fixups         %u applied, %u rel32, %u skipped, %u bad\n",
                   (unsigned)data.le.fixup_count, (unsigned)data.le.rel32_count,
                   (unsigned)data.le.fixup_skipped, (unsigned)data.le.fixup_bad);
            printf("  data at _edata %p\n", sc3_data_at(&data, 0xDF930u));
            sc3_data_close(&data);
        }
        if (want_selftest) {
            int rc = sc3_selftest_run(exe, 1);

            if (rc == SC3_SELFTEST_SKIPPED) {
                printf("selftest: SKIPPED (no SC3.EXE)\n");
                return SC3_SELFTEST_SKIPPED;
            }
            return rc == SC3_SELFTEST_OK ? 0 : 1;
        }
        return 0;
    }

    if (qmovie_path != NULL) {
        char exe_path[SC3_PATH_MAX];
        const char *path = exe;

        if (path == NULL && sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path)))
            path = exe_path;
        run_qmovie(qmovie_path, path, pic_index, dump_path, frames);
        return 0;
    }

    /* PORT-ONLY: the installed start ---------------------------------------
     * The original was installed by its own installer and started by its own
     * launcher, so "where is the game" was never a question.  A portable copy is
     * dropped anywhere: it answers the question once, in sc3_port.cfg next to the
     * executable, and the launcher screen fills that file in.
     *
     * Three starts, one rule:
     *   a mode was named (`--play`, `--demo`, `--selftest`, ...) - that mode;
     *   no mode, the cfg points at a usable game - the game, straight away;
     *   no mode, the cfg is missing or stale - the launcher, which says what it
     *   was looking for and where.
     * The demo loop that used to be the fallback is now `--demo`: a mode of its
     * own, not something a player falls into. */
    {
        int any_mode = want_selftest || want_info || want_demo || want_play || want_melee
                    || movie_id >= 0 || want_audio || want_screen || want_tctx
                    || want_dialog || want_galaxy || system_screen >= 0 || help_which > 0
                    || want_orbit || want_world || dump_strings != NULL
                    || show_text != NULL || show_sprite >= 0 || show_pic != NULL
                    || want_unpack;

        installed_start = want_launcher || (!any_mode && !want_unpack);
        /* The file is read for an installed start, and for `--play` too: the
         * play path keeps its own way of finding the game (that is what the
         * oracle and the documented recipes use), but a copy that *has* a
         * configuration must still keep its LEGEND.INI next to it and not in
         * the game folder (portable_docs/LAUNCHER.md §5).  `--unpack-volume` reads
         * and *writes* it: the volume it found is worth remembering. */
        if (installed_start || want_play || want_unpack || cfg_path != NULL) {
            char dir[SC3_PATH_MAX];

            if (cfg_path != NULL)
                cfg_found = sc3_cfg_load(&cfg, cfg_path) == 0;
            else
                cfg_found = sc3_cfg_load_default(&cfg) == 0;

            if (installed_start || want_unpack) {
                /* The command line still wins - for this run only, so a look at
                 * another copy of the game does not rewrite the installed one. */
                if (game_dir != NULL)
                    sc3_path_normalize(cfg.game_dir, sizeof(cfg.game_dir), game_dir);
                else if (exe != NULL && sc3_path_is_dir(exe))
                    sc3_path_normalize(cfg.game_dir, sizeof(cfg.game_dir), exe);
                else if (exe != NULL && sc3_path_dirname(exe, dir, sizeof(dir)) >= 0)
                    sc3_path_normalize(cfg.game_dir, sizeof(cfg.game_dir), dir);
                if (data_dir != NULL)
                    sc3_path_normalize(cfg.data_dir, sizeof(cfg.data_dir), data_dir);
                if (scale_given)
                    cfg.scale = scale;
                if (no_intro)
                    cfg.skip_intro = 1;
                if (backend == NULL && strcmp(cfg.backend, "auto") != 0)
                    backend = cfg.backend;

                if (!cfg_found)
                    printf("start: no %s yet, starting from the defaults\n", SC3_CFG_NAME);
            }
        }
    }

    if (want_unpack) {
        /* PORT-ONLY: the retail CD's packed game half, written once into a folder.
         * No window is opened and nothing else is loaded: this is the step a player
         * presses on the launcher, a script runs, and a test pins. */
        sc3_pvl_unpack_report urep;
        char dest[SC3_PATH_MAX];
        int urc;

        /* A folder nobody has configured yet: look around (the executable's own
         * folder, the two-folder layout, then the drives) before giving up - the
         * "just unzipped it" case must not need an argument. */
        if (cfg.data_dir[0] == '\0' || cfg.game_dir[0] == '\0')
            sc3_cfg_probe(&cfg);
        if (volume != NULL)
            snprintf(cfg.volume, sizeof(cfg.volume), "%s", volume);
        if (!sc3_cfg_find_volume(&cfg)) {
            fprintf(stderr, "unpack: no STARCON3.001 found - name it with --volume "
                            "or set the data folder to the CD\n");
            return 2;
        }
        if (unpack_to != NULL) {
            snprintf(dest, sizeof(dest), "%s", unpack_to);
            if (sc3_path_mkdir(dest) != 0) {
                fprintf(stderr, "unpack: cannot create %s\n", dest);
                return 1;
            }
        } else if (sc3_cfg_unpack_dir(dest, sizeof(dest)) < 0) {
            fprintf(stderr, "unpack: cannot tell where this executable is\n");
            return 1;
        }
        urc = sc3_pvl_unpack(cfg.volume, dest, &urep);
        if (urc == -2) {
            fprintf(stderr, "unpack: %s\n", urep.err);
            return 2;
        }
        printf("unpack: %d file(s), %llu byte(s), %d kept, %d seed(s) left alone -> %s\n",
               urep.written, urep.bytes, urep.kept, urep.seeds, dest);
        if (urc != 0) {
            fprintf(stderr, "unpack: %s %s\n",
                    urep.failed_name[0] ? urep.failed_name : "a member",
                    urep.err[0] ? urep.err : "failed");
            return 1;
        }
        /* the folder that now holds the game half is the game folder */
        snprintf(cfg.game_dir, sizeof(cfg.game_dir), "%s", dest);
        sc3_cfg_save(&cfg);
        return 0;
    }

    platform = sc3_platform_find(backend);
    if (platform == NULL) {
        fprintf(stderr, "backend '%s' is not available (available: %s)\n",
                backend ? backend : "auto", sc3_platform_list());
        return 2;
    }

    if (installed_start) {
        /* The launcher is shown **every** time this way - a copy that was played
         * yesterday still opens on the screen that says which game it is about to
         * play, and Play is one keystroke away because the cursor starts there.
         * `--play` is the way past it: that is what the scripts, the oracle and
         * the documented recipes use. */
        int action = sc3_launcher_run(platform, &cfg, frames, dump_path);

        /* Headless there is no hand to press Play with, so the launcher answers
         * what it would have answered and the run stops here - the form `ctest`
         * uses (tests/CMakeLists.txt).  A headless *game* is what `--play` is
         * for. */
        if (strcmp(platform->name, "null") == 0) {
            printf("launcher: headless, the game is not started\n");
            platform->shutdown();
            return 0;
        }
        if (action == SC3_LAUNCHER_QUIT) {
            platform->shutdown();         /* nothing else is going to use it */
            return 0;
        }
        /* Play and Continue are the play path, with the folders the cfg names */
        want_play = 1;
        game_dir = cfg.game_dir;
        data_dir = cfg.data_dir;
        if (sc3_cfg_exe_path(&cfg, cfg_exe, sizeof(cfg_exe)) == 0)
            exe = cfg_exe;
        no_intro = cfg.skip_intro;
        scale = cfg.scale > 0 ? cfg.scale : 1;
        play_audio_muted = cfg.audio_muted;
        if (action == SC3_LAUNCHER_CONTINUE)
            menu_choice = SC3_MENU_LOAD_GAME;
        /* the port owns its LEGEND.INI (game_files_ini_home): the player's file
         * in the game folder is read once, as the seed, and never written */
        {
            char home[SC3_PATH_MAX];

            if (sc3_path_dirname(cfg.path, home, sizeof(home)) >= 0)
                game_files_set_ini_home(home);
        }
    }
    /* PORT-ONLY: the run log and the crash report (game_log.c, game_crash.c).
     * Both go to the game directory - the one directory a player's run can be
     * expected to write to (the saves live there) - unless `--log FILE` names
     * the log; the crash report then goes next to the log. */
    {
        char log_buf[SC3_PATH_MAX];
        char dir_buf[SC3_PATH_MAX];
        const char *path = log_path;

        if (path == NULL) {
            /* PORT-ONLY: an installed copy logs next to its own files, not into
             * the game folder - the same rule the port's LEGEND.INI follows */
            char home_buf[SC3_PATH_MAX];

            if (cfg_found && sc3_path_dirname(cfg.path, home_buf, sizeof(home_buf)) >= 0
                    && sc3_path_join(log_buf, sizeof(log_buf), home_buf,
                                     "sc3_portable.log") >= 0) {
                path = log_buf;
            } else if (game_dir != NULL && game_dir[0] != '\0'
                    && sc3_path_join(log_buf, sizeof(log_buf), game_dir, "sc3_portable.log") >= 0) {
                path = log_buf;
            } else {
                path = "sc3_portable.log";
            }
        }
        if (strcmp(path, "-") != 0) {
            if (game_log_open(path) != 0)
                fprintf(stderr, "log: cannot write '%s' (the run goes on without it)\n", path);
            sc3_path_dirname(path, dir_buf, sizeof(dir_buf));
            game_crash_set_dir(dir_buf);
            atexit(game_log_close);
        }
        game_crash_set_gui(strcmp(platform->name, "null") != 0);
        game_log("sc3_portable, built %s %s; backend %s", __DATE__, __TIME__, platform->name);
        {
            char cmd[1024];
            size_t used = 0;
            int a;

            cmd[0] = '\0';
            for (a = 1; a < argc && used + 2 < sizeof(cmd); a++) {
                int n = snprintf(cmd + used, sizeof(cmd) - used, "%s%s", a > 1 ? " " : "",
                                 argv[a]);

                if (n < 0)
                    break;
                used += (size_t)n;
                if (used >= sizeof(cmd))
                    used = sizeof(cmd) - 1;
            }
            game_log("arguments: %s", cmd);
        }
    }
    if (want_crash_test) {
        /* the crash report's own check: a few breadcrumbs, then a write through
         * NULL - sc3_crash.txt must name this function and list the crumbs */
        volatile int *volatile nowhere = NULL;

        game_crumb("crash test: step 1");
        game_crumb("crash test: step 2 - the next line writes through NULL");
        *nowhere = 1;
        return 3;
    }
    if (want_melee) {
        char exe_path[SC3_PATH_MAX];
        const char *path = exe;

        if (path == NULL && sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path)))
            path = exe_path;
        if (path == NULL) {
            fprintf(stderr, "melee: no SC3.EXE found: set SC3_ROOT or pass --exe\n");
            return 1;
        }
        run_melee(platform, path, data_dir, scenario, autoplay, fleet_limit, steps, melee_loop,
                  scale, frames, dump_path,
                  battle_seed);
        return 0;
    }
    if (movie_id >= 0) {
        char exe_path[SC3_PATH_MAX];
        const char *path = exe;

        if (path == NULL && sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path)))
            path = exe_path;
        if (path == NULL) {
            fprintf(stderr, "movie: no SC3.EXE found: set SC3_ROOT or pass --exe\n");
            return 1;
        }
        run_movie(platform, path, data_dir, movie_id, frames, scale, dump_path);
        return 0;
    }
    if (want_audio) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_audio(platform, path, gdir, data_dir, audio_sfx_id, audio_voice_id, audio_music_id,
                  audio_seconds, wav_path);
        return 0;
    }
    if (want_screen) {
        char found[SC3_PATH_MAX];
        char found2[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        char ddir_buf[SC3_PATH_MAX];
        char pic[SC3_PATH_MAX];
        const char *ddir = data_dir;
        const char *gdir = game_dir;
        const char *ppath = show_pic;

        /* each search gets its own buffer: sharing one turned the game directory
         * into the path of whatever the next search found */
        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (ddir == NULL && sc3_selftest_find_pic(NULL, found2, sizeof(found2))) {
            sc3_path_dirname(found2, ddir_buf, sizeof(ddir_buf));
            ddir = ddir_buf;
        }
        if (ppath == NULL) {
            if (ddir == NULL || sc3_path_join(pic, sizeof(pic), ddir, "STAR210.PIC") < 0) {
                fprintf(stderr, "no game data found: set SC3_ROOT or pass --data\n");
                return 1;
            }
            ppath = pic;
        }
        run_screen(platform, ddir ? ddir : ".", gdir ? gdir : ".", ppath,
                   pic_index, sprite_count > 1 ? sprite_count : 12,
                   scale, frames, dump_path);
        return 0;
    }
    if (want_tctx) {
        char found[SC3_PATH_MAX];
        const char *gdir = game_dir;

        if (gdir == NULL) {
            if (sc3_selftest_find_exe(NULL, found, sizeof(found))) {
                sc3_path_dirname(found, found, sizeof(found));
                gdir = found;
            } else {
                gdir = ".";
            }
        }
        run_tctx(platform, gdir, pic_index, scale, frames, dump_path);
        return 0;
    }
    if (want_dialog) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_dialog(platform, gdir ? gdir : ".", path, pic_index, race, scale, frames, dump_path);
        return 0;
    }
    if (want_play) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        /* PORT-ONLY: a copy that has a configuration keeps its LEGEND.INI next
         * to it (portable_docs/LAUNCHER.md §5) - also on this path, where the
         * folders still come from the search rather than from the file. */
        if (!installed_start && cfg.path[0] != '\0')
            {
                char home[SC3_PATH_MAX];

                if (sc3_path_dirname(cfg.path, home, sizeof(home)) >= 0)
                    game_files_set_ini_home(home);
            }

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_play(platform, data_dir, gdir ? gdir : ".", path,
                 system_index, menu_choice, scale, frames, dump_path,
                 state_save, state_save_startup, state_save_loop, want_script,
                 battle_seed, no_intro, allow_startup_save, want_hyper_fight,
                 want_hm_fleets);
        return 0;
    }
    if (want_galaxy) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_galaxy_map(platform, data_dir, gdir ? gdir : ".", path, pick_planet, scale, frames,
                       dump_path);
        return 0;
    }
    if (system_screen >= 0) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_system_screen(platform, data_dir, gdir ? gdir : ".", path, system_screen,
                          pick_planet, scale, frames, dump_path);
        return 0;
    }
    if (help_which > 0) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_help_screen(platform, data_dir, gdir ? gdir : ".", path, help_which, help_page,
                        scale, frames, dump_path);
        return 0;
    }
    if (want_orbit) {
        char found[SC3_PATH_MAX];
        char exe_path[SC3_PATH_MAX];
        char gdir_buf[SC3_PATH_MAX];
        const char *gdir = game_dir;
        const char *path = exe;

        if (gdir == NULL && sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(found, gdir_buf, sizeof(gdir_buf));
            gdir = gdir_buf;
        }
        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, exe_path, sizeof(exe_path))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = exe_path;
        }
        run_orbit(platform, data_dir, gdir ? gdir : ".", path, planet, system_index, claim_race, race_given ? race : -1, want_orbit_dialog, scale,
                  frames, dump_path);
        return 0;
    }
    if (want_world) {
        char found[SC3_PATH_MAX];
        const char *path = exe;

        if (path == NULL) {
            if (!sc3_selftest_find_exe(NULL, found, sizeof(found))) {
                fprintf(stderr, "no SC3.EXE found: set SC3_ROOT or pass --exe\n");
                return 1;
            }
            path = found;
        }
        run_world(path);
        return 0;
    }
    if (dump_strings != NULL) {
        char found[SC3_PATH_MAX];
        const char *gdir = game_dir;

        if (gdir == NULL) {
            if (sc3_selftest_find_exe(NULL, found, sizeof(found))) {
                sc3_path_dirname(found, found, sizeof(found));
                gdir = found;
            } else {
                gdir = ".";
            }
        }
        run_dump_strings(gdir, dump_strings);
        return 0;
    }
    if (show_text != NULL) {
        char found[SC3_PATH_MAX];
        const char *gdir = game_dir;

        if (gdir == NULL) {
            if (sc3_selftest_find_exe(NULL, found, sizeof(found))) {
                sc3_path_dirname(found, found, sizeof(found));
                gdir = found;
            } else {
                gdir = ".";
            }
        }
        run_text(platform, gdir, show_text, scale, frames, dump_path);
        return 0;
    }
    if (show_sprite >= 0) {
        char found[SC3_PATH_MAX];
        const char *dir = data_dir;

        if (dir == NULL) {
            if (sc3_selftest_find_pic(NULL, found, sizeof(found))) {
                sc3_path_dirname(found, found, sizeof(found));
                dir = found;
            } else {
                dir = ".";
            }
        }
        run_sprites(platform, dir, show_sprite, pic_index, sprite_count, scale, frames,
                    dump_path);
        return 0;
    }
    if (show_pic != NULL) {
        run_picture(platform, show_pic, pic_index, scale, frames, dump_path);
        return 0;
    }
    if (want_demo) {
        demo_run(platform, exe, scale, frames, dump_path);
        return 0;
    }
    /* Unreachable from a normal start (no mode means "installed start", above),
     * but a driver that got here must say so instead of quietly running the
     * demo loop - which is what a player used to see. */
    fprintf(stderr, "no mode: give --play, --demo or --launcher (see --help)\n");
    return 2;
}
