/* The game's video layer: surfaces, clip rectangle, dirty rows. */
#include "game_video.h"
#include "game_mem.h"
#include "game_draw.h"          /* set_color, for set_graphics_mode            */
#include "game_font.h"          /* font_cache_free_all, init_text_system       */
#include "game_ini.h"           /* ini_get_fallback, for graphics_startup      */
#include "game_piccache.h"      /* the picture packs init_graphics resets      */
#include "game_sprite.h"        /* set_draw_origin                             */
#include "game_tctx.h"          /* text_context_get_origin, draw origin ctx    */

#include "sc3/sc3_lzhuff.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ../src/gfx.c keeps `graphics_mode` as a global of the image (font.c reads it
 * as the language of the loaded font); the port defines it in game_font.c. */
extern char graphics_mode;

/* --- module state --------------------------------------------------------- */
struct surface screen_surface;
struct surface unpack_surface;
struct surface *draw_surface;
short screen_pitch;
unsigned short video_mode = 0x25;      /* the VESA 640x480x8 mode of the original */
unsigned char transparent_color;
short clip_left, clip_right = 639, clip_top, clip_bottom = 479;
short dirty_top = 480, dirty_bottom = 0;
short draw_busy;
unsigned char palette_lut[768];
int palette_dirty;

/* ../src/gfx.c / ../src/sprite.c: the fade state.  `palette_black` is the
 * original's "the DAC is black" latch, `palette_fade_step` its "a fade is
 * running" flag, and `palette_shown` the palette the last commit presented (the
 * original compares against the DAC instead). */
static int palette_black;
static int palette_fade_step;
static unsigned char palette_shown[768];

/* PORT-ONLY: "put what is drawn and this palette on the screen now".  The
 * original's DAC write does exactly that by itself; here the LUT is presented with
 * the next frame, and a screen that changes only the palette (the credits'
 * reveal) would show nothing between its steps.  The embedder installs it. */
static void (*present_hook)(void);

void game_video_set_present_hook(void (*fn)(void))
{
    present_hook = fn;
}

void game_video_present_now(void)
{
    if (present_hook != NULL)
        present_hook();
}

/* ../src/sprite.c: 0x117A18, `struct fade_slot[4]`.  The original's records are
 * 0x10 bytes and live in the image; nothing else reads them, so the port keeps
 * its own (the field names are the ones ../src/sprite.c uses). */
struct palette_fade_slot {
    int fn;
    int next;
    short from, to;
    short next_from, next_to;
    int f0;
};
static struct palette_fade_slot palette_fade_queue[4];

/* drawing module state */
short line_x, line_y;
short draw_mode;
short draw_color;
short draw_corner;
unsigned char *draw_undo;
short draw_undo_pos;

/* box colours */
int box_face, box_light, box_depth, box_shadow, box_shade;
/* text_bg is game_font.c's (declared in game_video.h) */

/* ../src/gfx.c:90: the palette filter a screen may install (`palette_filter` in
 * the original; the credits clear it and nothing else sets one). */
static unsigned char *(*palette_filter)(unsigned char *pal, int first, int last);

void set_palette_filter_hook(unsigned char *(*fn)(unsigned char *pal, int first, int last))
{
    palette_filter = fn;
}

/* --- ../src/video.c ------------------------------------------------------ */
unsigned char *get_pixel_addr(short x, short y)
{
    return *draw_surface->pixels + x + y * draw_surface->w;
}

void set_draw_surface(struct surface *s)
{
    draw_surface = s;
    screen_pitch = (short)s->w;
}

void bind_primary_surface(void)
{
    draw_surface = &screen_surface;
    screen_pitch = 640;
}

void mark_dirty_rows(short y1, short y2)
{
    short t;

    if (y1 > y2) {
        t = y1;
        y1 = y2;
        y2 = t;
    }
    if (y1 < 0)
        dirty_top = 0;
    else if (y1 < dirty_top)
        dirty_top = y1;
    if (y2 > 479)
        dirty_bottom = 479;
    else if (y2 > dirty_bottom)
        dirty_bottom = y2;
}

/* --- ../src/vidsurf.c ---------------------------------------------------- */
short create_surface(struct surface *s, short x, short y, short w, short h)
{
    unsigned char **pixels;
    unsigned size;

    size = (unsigned)((int)w * (int)h);
    if ((pixels = mem_alloc(size)) == NULL)
        return -26;
    memset(*pixels, 0, size);
    init_surface(s, pixels, x, y, w, h, size);
    return 0;
}

short init_surface(struct surface *s, unsigned char **pixels, short x, short y,
                   short w, short h, unsigned size)
{
    s->packed = 0;
    s->x = x;
    s->y = y;
    s->w = w;
    s->h = h;
    s->pixels = pixels;
    s->size = size;
    mem_set_owner(s->pixels, 6);
    return 0;
}

int release_surface_pixels(struct surface *s)
{
    if (s == NULL)
        return -28;
    if (s->pixels == NULL) {
        if (s->w == 0 && s->h == 0)
            return 0;
        return -28;
    }
    mem_free(s->pixels);
    s->pixels = NULL;
    return 0;
}

int fill_surface(struct surface *s, short color)
{
    if (s && s->pixels) {
        memset(*s->pixels, color, s->size);
        return 0;
    }
    return -28;
}

void set_clip_rect(short x1, short y1, short x2, short y2)
{
    clip_left = x1 < 0 || x1 > 639 ? 0 : x1;
    clip_top = y1 < 0 || y1 > 479 ? 0 : y1;
    clip_right = x2 < 0 || x2 > 639 ? 639 : x2;
    clip_bottom = y2 < 0 || y2 > 479 ? 479 : y2;
}

/* ../src/gfx.c:80 - the whole screen. */
void reset_clip_rect(void)
{
    set_clip_rect(0, 0, 0x27F, 0x1DF);
}

/* ../src/gfx.c:85 - a rectangle by its size, inclusive of both ends. */
void set_clip_rect_wh(short x, short y, short w, short h)
{
    set_clip_rect(x, y, (short)(x + w - 1), (short)(y + h - 1));
}

int clear_screen(short color)
{
    dirty_top = 0;
    dirty_bottom = 479;
    fill_surface(&screen_surface, color);
    return 0;
}

/* --- ../src/vidsurf.c: the packed-surface path ---------------------------- */
struct surface *decompress_surface(struct surface *s, short in_place)
{
    int r;

    release_surface_pixels(&unpack_surface);
    if (create_surface(&unpack_surface, s->x, s->y, s->w, s->h)) {
        if (in_place)
            release_surface_pixels(s);
        return NULL;
    }
    mem_lock(unpack_surface.pixels);
    mem_lock(s->pixels);
    /* The original calls lz_huff_decompress_chunked(s->size, s->w * s->h, dst, src):
     * the compressed length, the uncompressed length, destination, source. */
    r = sc3_lzhuff_decompress(*s->pixels, s->size, 0, *unpack_surface.pixels,
                              (size_t)s->w * (size_t)s->h);
    mem_unlock(unpack_surface.pixels);
    mem_unlock(s->pixels);
    if (r) {
        release_surface_pixels(&unpack_surface);
        if (in_place)
            release_surface_pixels(s);
        return NULL;
    }
    if (in_place) {
        mem_free(s->pixels);
        s->pixels = unpack_surface.pixels;
        s->size = unpack_surface.size;
        s->packed = 0;
        unpack_surface.pixels = NULL;
    } else {
        s = &unpack_surface;
    }
    return s;
}

/* --- binding ------------------------------------------------------------- */
int game_video_init(int width, int height)
{
    if (screen_surface.pixels != NULL)
        release_surface_pixels(&screen_surface);

    if (create_surface(&screen_surface, 0, 0, (short)width, (short)height) != 0)
        return -1;

    bind_primary_surface();
    if (width != 640)
        set_draw_surface(&screen_surface);      /* the original screen is 640 wide */

    clip_left = 0;
    clip_top = 0;
    clip_right = (short)(width - 1);
    clip_bottom = (short)(height - 1);
    dirty_top = (short)height;
    dirty_bottom = 0;
    draw_busy = 0;

    draw_mode = 0;
    draw_color = 0;
    line_x = 0;
    line_y = 0;
    draw_corner = 0;
    draw_undo = NULL;
    draw_undo_pos = 0;
    /* The image's own byte at `0x0DC6D5` (`names.csv`: "unsigned char: skipped by
     * blit modes 4 and 5") is **0xFF**, and 0xFF is also the background of every
     * melee sprite: the pre-battle screen's ship tiles are mostly 0xFF (the
     * Precursor's `0x80000` tile: 4318 of its 87x92 pixels), the battle hulls 490
     * of 2000.  The port started this at 0 - an ordinary colour in those pictures
     * - so modes 4 and 5 painted every spare pixel of a tile in whatever colour
     * the palette gives 0xFF (a bright blue) and dropped the genuinely black ones.
     * That is the "blue tile around the ships" of the pre-battle screen, and the
     * blue blocks in the system screen's fleet window. */
    transparent_color = 0xFF;
    text_bg = 0;

    /* ../src/gfxbox.c reset_box_colors */
    box_face = 10;
    box_light = 4;
    box_depth = 3;
    box_shadow = 0x11;
    box_shade = 0x1F;
    return 0;
}

void game_video_shutdown(void)
{
    release_surface_pixels(&screen_surface);
    release_surface_pixels(&unpack_surface);
    if (draw_undo != NULL) {
        free(draw_undo);
        draw_undo = NULL;
    }
    draw_surface = NULL;
}

unsigned char *game_video_pixels(int *width, int *height, int *pitch)
{
    if (screen_surface.pixels == NULL)
        return NULL;
    if (width)
        *width = screen_surface.w;
    if (height)
        *height = screen_surface.h;
    if (pitch)
        *pitch = screen_surface.w;
    return *screen_surface.pixels;
}

/* --- ../src/video.c: the video mode -------------------------------------
 * The original programs a VESA mode (0x25 = 640x480x8 and the 0xB7/0xB8/0xB9
 * fallbacks) and keeps a bank map; the port has one surface in host memory and
 * the backend presents it, so `set_video_mode` keeps the *state* the game reads
 * (`video_mode`, the dirty rows) and nothing else.  `mode` 0 is the text mode
 * the game returns to when it quits, which a window cannot really do - the
 * backend shuts down instead. */
void set_video_mode(unsigned short mode)
{
    if (graphics_mode != 0 && video_mode != mode)
        clear_palette();                /* the original clears the DAC per set */
    video_mode = mode;
    dirty_top = 480;
    dirty_bottom = 0;
}

/* ../src/gfx.c:38 - the mode the game asks for, mapped to the VESA number */
void set_graphics_mode(int mode)
{
    if (mode == graphics_mode)
        return;
    reset_palette_fade_queue();
    graphics_mode = (char)mode;
    switch (mode) {
    case 3:
        set_video_mode(8);
        break;
    case 6:
        set_video_mode(0xB7);
        break;
    case 7:
        set_video_mode(0xB8);
        break;
    case 8:
        set_video_mode(0xB9);
        break;
    case 5:
        set_video_mode(0x25);
        break;
    default:
        /* The original prints its message and exits; the port has one surface,
         * so an unknown mode is reported once and the 640x480 mode kept. */
        fprintf(stderr, "graphics: the game asked for mode %d; the port draws "
                "640x480x8 only\n", mode);
        set_video_mode(0x25);
        break;
    }
    reset_clip_rect();
    set_color(15);
}

/* ../src/gfx.c:71 - back to the text mode on the way out of the game.  The
 * original's `disable_drawing()` there is the *software cursor*'s switch
 * (`../src/mousetmr.c`); the port has no software cursor, so it is not called. */
void restore_text_mode(void)
{
    if (graphics_mode) {
        graphics_mode = 0;
        set_video_mode(0);
    }
}

/* ../src/video.c:193 - the union of two dirty bands */
void mark_dirty_rows_merge(short y1, short y2)
{
    short t;

    if (y1 > y2) {
        t = y1;
        y1 = y2;
        y2 = t;
    }
    if (y1 < dirty_bottom && y1 > dirty_top && y2 >= dirty_bottom)
        dirty_bottom = y1;
    if (y1 <= dirty_top && y2 > dirty_top && y2 < dirty_bottom)
        dirty_top = y2;
}

/* ../src/gfx.c:122 - fade `pal` in from black in `step`-sized steps.
 *
 * The source is snapshotted first: `set_palette` reaches `set_palette_range`,
 * which copies the faded buffer back **into `palette_lut`** - and the callers
 * pass `palette_lut` itself (`game_startup.c`'s splash, the messages' fade).  With
 * `pal == palette_lut` the first step (k = 0) zeroed the LUT and every later step
 * then read zeros, so the fade ended all-black: the splash and the credits'
 * reveal came out black instead of faded in. */
void fade_in_palette(signed char *pal, int step)
{
    unsigned char src[0x300];
    unsigned char tmp[0x300];
    int i, k;

    if (step <= 0)
        step = 1;
    memcpy(src, pal, sizeof(src));
    palette_fade_step = 0;
    for (k = 0; k <= 0x40; k += step) {
        for (i = 0; i < 0x300; i++)
            tmp[i] = (unsigned char)(src[i] * k / 64);
        set_palette(tmp);
        /* per step, the way the original's DAC writes are: see the hook's comment */
        if (present_hook != NULL)
            present_hook();
    }
    palette_black = 0;
}

/* The port's stand-in for "a DAC write happened": ../src/gfx.c's
 * set_palette_range latches `palette_black = 0` because programming any colour
 * means the screen is no longer black.  Here the LUT *is* what is presented, so
 * every writer of it - the picture palettes, the plasma map, the font greys -
 * has to say so, or a later `fade_out_palette` would think the screen was
 * already out. */
void palette_lut_changed(void)
{
    palette_dirty = 1;
    palette_black = 0;
}

/* --- ../src/gfx.c, ../src/sprite.c: the palette --------------------------
 * There the DAC is written through ports 0x3C8/0x3C9; here `palette_lut` is what
 * the backend presents, so setting a range copies it in and marks the frame. */
void set_palette_range(unsigned char *pal, int first, int last)
{
    size_t n;

    if (first < 0)
        first = 0;
    if (last > 0xFF)
        last = 0xFF;
    if (last < first)
        return;
    if (palette_filter != NULL)
        pal = palette_filter(pal, first, last);
    n = (size_t)(last - first + 1) * 3;
    if (pal != palette_lut + (size_t)first * 3)
        memcpy(palette_lut + (size_t)first * 3, pal, n);
    palette_lut_changed();              /* ../src/gfx.c:114 latches black off */
}

void set_palette(unsigned char *pal)
{
    set_palette_range(pal, 0, 0xFF);
}

/* ../src/gfx.c:135: fade the palette to black in `step`-sized steps.  The
 * original's `palette_black` latch is expressed by the LUT itself (a frame is
 * presented as a whole here): once it is black a second call writes black
 * again, which is what the latch meant. */
void fade_out_palette(unsigned char *pal, short step)
{
    unsigned char tmp[0x300];
    int i, k;

    if (palette_black)                  /* ../src/gfx.c:140 - already out */
        return;
    if (step <= 0)
        step = 1;
    palette_fade_step = 0;
    for (k = 0x40; k >= 0; k -= step) {
        for (i = 0; i < 0x300; i++)
            tmp[i] = (unsigned char)(pal[i] * k / 0x40);
        set_palette(tmp);
        /* PORT-ONLY: the original's `set_palette` is the DAC write, so every step of
         * the fade is on the screen; here it is presented with the next frame and a
         * fade draws nothing in between - see `commit_palette`'s hook. */
        if (present_hook != NULL)
            present_hook();
    }
    memset(pal, 0, 0x300);
    set_palette(pal);
    if (present_hook != NULL)
        present_hook();
    palette_black = 1;
}

void clear_palette(void)
{
    /* the original blacks the DAC and leaves palette_lut alone; a frame here is
     * presented as a whole, so there is nothing to hide */
    palette_dirty = 1;
}

/* ../src/gfx.c:166 - the palette a new screen starts from: everything black.
 * The original also blacks the DAC and latches `palette_black`, which the fade
 * helpers use; a frame is presented as a whole here, so the LUT is enough. */
void reset_palette_lut(void)
{
    palette_fade_step = 0;
    memset(palette_lut, 0, sizeof(palette_lut));
    set_palette(palette_lut);
    palette_black = 1;
}

/* ../src/sprite.c:150 - the grey ramp in 0..15 that the bevelled boxes, the
 * font highlight and the text contexts are drawn with, plus the two UI accents
 * at 0xF8 and 0xFE.  Screens start from this and the picture packs then replace
 * the ranges they own (read_picture_header). */
void palette_set_defaults(void)
{
    int i;

    for (i = 0; i < 0x30; i++)
        palette_lut[i] = (unsigned char)(i / 3 * 63 / 15);
    palette_lut[0x2E8] = 0x3F;          /* 0xF8: R */
    palette_lut[0x2E9] = 0x3C;          /* 0xF8: G */
    palette_lut[0x2EA] = 0;             /* 0xF8: B */
    palette_lut[0x2FA] = 0x10;          /* 0xFE: R */
    palette_lut[0x2FB] = 0x10;
    palette_lut[0x2FC] = 0x10;
    palette_lut[0x2FD] = 0x3F;          /* 0xFF: white */
    palette_lut[0x2FE] = 0x3F;
    palette_lut[0x2FF] = 0x3F;
    palette_lut_changed();
}

/* ../src/gfx.c:174 - the same ramp without the colour accents. */
void palette_init_grey(void)
{
    int i;

    for (i = 0; i < 0x30; i++)
        palette_lut[i] = (unsigned char)(i / 3 * 63 / 15);
    palette_lut[0x2FD] = 0x3F;
    palette_lut[0x2FE] = 0x3F;
    palette_lut[0x2FF] = 0x3F;
    set_palette(palette_lut);
    palette_black = 0;
}

void commit_palette(void){
    int i;
    int active;

    palette_fade_step = 0;
    if (palette_dirty) {
        palette_dirty = 0;
        if (palette_black)
            /* ../src/sprite.c:177 passes its `unsigned char` LUT to a
             * `signed char *` parameter; wcc386 did not mind, MSVC /W4 does */
            fade_in_palette((signed char *)palette_lut, 4);
        else
            set_palette(palette_lut);
        memcpy(palette_shown, palette_lut, sizeof(palette_shown));
    }
    active = 0;
    for (i = 0; i < 4; i++) {
        palette_fade_queue[i].f0 = 0;
        palette_fade_queue[i].fn = palette_fade_queue[i].next;
        palette_fade_queue[i].from = palette_fade_queue[i].next_from;
        palette_fade_queue[i].to = palette_fade_queue[i].next_to;
        palette_fade_queue[i].next = 0;
        if (palette_fade_queue[i].fn)
            active = 1;
    }
    palette_fade_step = active;
    /* PORT-ONLY: in the original a palette write *is* the DAC, so every one of them
     * is on the screen immediately; here the LUT is presented with the next frame,
     * and a screen that changes nothing but the palette (`../src/halfspr.c`'s
     * `sub_013f60`, the credits' reveal: 32 steps of one colour) presents nothing
     * between its steps - the player saw the line jump in instead of fading.  The
     * embedder installs the hook (the driver: present the current surface and the
     * LUT); free when it is not installed (a headless run, a test). */
    if (present_hook != NULL)
        present_hook();
}

/* --- ../src/sprite.c: the fade queue and the draw origin ------------------ */
void palette_fade_queue_set(char from, char to, int fn, int slot)
{
    if (slot >= 0 && slot < 4) {
        palette_fade_queue[slot].next = fn;
        palette_fade_queue[slot].next_from = from;
        palette_fade_queue[slot].next_to = to;
    }
}

void reset_palette_fade_queue(void)
{
    int i;

    palette_fade_step = 0;
    for (i = 0; i < 4; i++) {
        palette_fade_queue[i].fn = 0;
        palette_fade_queue[i].next = 0;
    }
}

/* The original animates a running fade from its 100 Hz timer
 * (`palette_fade_timer_start`, ../src/mousetmr.c): the port has no interrupt, so
 * the queue is bookkeeping here and the LUT is what a frame shows.  A screen that
 * needs the animation drives it between frames itself. */
int palette_fade_active(void)
{
    return palette_fade_step != 0;
}

/* ../src/sprite.c:215 - the drawing origin of a text context (the dialog's
 * lines are drawn relative to it) */
void set_draw_origin_ctx(int ctx)
{
    int x, y;

    if (ctx < 0) {
        set_draw_origin(0, 0);
    } else {
        text_context_get_origin(ctx, &x, &y);
        set_draw_origin((short)x, (short)y);
    }
}

/* --- ../src/sprite.c: the picture packs' lifecycle ------------------------
 * `init_graphics` sets the mode and throws away every picture pack, so the game
 * starts from no pictures at all; `graphics_close` frees them again and (on the
 * way out) restores the text mode.  The port's picture cache (game_piccache.c)
 * is the slot table these packs live in - `picture_cache_flush` is the "no
 * pictures" state, and it closes the files the packs hold. */
void init_graphics(short mode)
{
    int m = mode;

    if (m < 3)
        m = 5;
    set_graphics_mode(m);
    picture_cache_flush();
}

void graphics_startup(void)
{
    /* the original's init_mouse() and palette_fade_timer_start() here are the
     * host's cursor and the 100 Hz timer: no-ops in the port (S6) */
    init_graphics((short)ini_get_fallback("MODE", 1, NULL, 0));
    init_text_system();
    text_contexts_reset();
}

void graphics_close(int restore)
{
    picture_cache_flush();
    if (restore)
        restore_text_mode();
}

void graphics_shutdown(int restore)
{
    text_contexts_close(0);
    font_cache_free_all();
    graphics_close(restore);
}

/* --- ../src/mscale.c: a surface scaled into another ----------------------
 * The battle's sprite scaling (0x3DAF0): a nearest-neighbour sample of `src`
 * into `dst` at `pct` percent, clipped by the current clip rectangle.  The
 * original walks the destination with two error accumulators (`xstep`/`xerr0`
 * for the columns, `ystep`/`yerr` for the rows) and steps the source when the
 * error goes negative - the same shape as the blit engine, which is why it is
 * here and not in the melee module. */
void sprite_scale_blit(struct surface *dst, struct surface *src, int pct)
{
    int m, y2, y, n, xstep, d, xe, x, sh, xerr0, x2, sp, ystep, ye, yerr;
    int cnt, sx, sy, sw, err;
    unsigned char *srow, *s, *drow, *dp;

    if (dst == NULL || src == NULL || dst->pixels == NULL || src->pixels == NULL)
        return;
    if (pct <= 0)
        return;
    sx = 0;
    sy = 0;
    sw = src->w - 1;
    sh = src->h - 1;
    if (sw < 1 || sh < 1)
        return;
    x = 0;
    y = 0;
    x2 = x + dst->w - 1;
    y2 = y + dst->h - 1;
    if (clip_left > x2 && clip_right < x && clip_top > y2 && clip_bottom < y)
        return;
    n = x2 - x;
    xstep = n ? n * 2 : 1;
    xe = sw * 2;
    xerr0 = xe - n;
    if (x < clip_left) {
        d = clip_left - x;
        n -= d;
        sx = d * 100 / pct;
    } else if (n + x > clip_right) {
        n = clip_right - x;
    }
    if (n <= 0)
        return;
    m = y2 - y;
    if (m)
        ystep = m * 2;
    else
        ystep = 1;
    ye = sh * 2;
    yerr = ye - m;
    if (y < clip_top) {
        d = clip_top - y;
        m -= d;
        sy = d * 100 / pct;
    } else if (m + y > clip_bottom) {
        m = clip_bottom - y;
    }
    if (m <= 0)
        return;
    sp = src->w;
    srow = *src->pixels + sy * sp + sx;
    drow = *dst->pixels;
    dp = drow;
    do {
        s = srow;
        cnt = n;
        err = xerr0;
        do {
            *dp++ = *s;
            while (err >= 0) {
                err -= xstep;
                s++;
            }
            err += xe;
        } while (--cnt >= 0);
        while (yerr >= 0) {
            yerr -= ystep;
            srow += sp;
        }
        yerr += ye;
        drow += dst->w;
        dp = drow;
    } while (--m >= 0);
}
