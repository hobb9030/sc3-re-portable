/* The game's video layer, portable: 8-bit surfaces in the host's memory.
 *
 * In the original this is the module of video.c (0x6BDC0-0x6D375): `struct
 * surface` with a movable-memory handle, the drawing target, the clip
 * rectangle, the dirty-row list and the functions that create, fill and free
 * surfaces.  Everything here is a straight port of ../src/vidsurf.c plus the
 * helpers of ../src/video.c - the only thing that disappeared is the hardware:
 * there is no mode set, no bank switching and no page copy, because the port
 * draws into ordinary memory and the platform backend presents it.
 */
#ifndef SC3_GAME_VIDEO_H
#define SC3_GAME_VIDEO_H

#include "sc3/sc3_types.h"

/* ../src/surface.h, unchanged: 0x11 bytes, packed. */
SC3_PACK_PUSH
struct surface {
    short x, y;                 /* +0x00 */
    unsigned short w, h;        /* +0x04 */
    unsigned char **pixels;     /* +0x08: movable memory handle */
    unsigned size;              /* +0x0C */
    char packed;                /* +0x10: pixels are compressed */
};
SC3_PACK_POP

/* --- the state of the module (../src/video.h) ---------------------------- */
extern struct surface screen_surface;
extern struct surface unpack_surface;
extern struct surface *draw_surface;
extern short screen_pitch;
extern unsigned short video_mode;
extern unsigned char transparent_color;
extern short clip_left, clip_right, clip_top, clip_bottom;
extern short dirty_top, dirty_bottom;
extern short draw_busy;
/* the 6-bit palette the game programs into the DAC (../src/video.h) */
extern unsigned char palette_lut[768];
extern int palette_dirty;

/* --- ../src/gfx.c, ../src/sprite.c: the palette --------------------------
 * In the original these program the DAC (ports 0x3C8/0x3C9); the port keeps the
 * wanted palette in `palette_lut` and the backend presents it every frame, so
 * "commit" only has to mark it dirty.  `clear_palette` blacks the *screen* in the
 * original without touching palette_lut - presenting garbage is impossible here
 * (a frame is presented as a whole), so it only marks the palette dirty. */
void set_palette_range(unsigned char *pal, int first, int last);
void set_palette(unsigned char *pal);
void clear_palette(void);
void commit_palette(void);
/* PORT-ONLY: the embedder's "show this frame and this palette now".  In the
 * original a palette write *is* the DAC write, visible at once; here the LUT is
 * presented with the next frame, so a screen that changes nothing but the palette
 * (the credits' reveal fades one colour over 32 steps) showed no steps at all and
 * the line jumped in instead of fading.  The driver installs a function that
 * presents the surface and `palette_lut`.  Free when it is not installed (a
 * headless run, a test). */
void game_video_set_present_hook(void (*fn)(void));
/* PORT-ONLY: the same hook for a screen that draws and then waits without
 * pumping - the original draws into video memory, so every step of an
 * animation timed by `delay_ticks` is on the screen as it is drawn; here it is
 * not until the next pumped frame (the fleet screen's slot flash and fade,
 * game_melee_fleet.c).  Free when no hook is installed. */
void game_video_present_now(void);
/* "a DAC write happened": every direct writer of `palette_lut` (the picture
 * palettes, the plasma map, the font greys) calls this instead of setting
 * `palette_dirty`, so a later `fade_out_palette` does not think the screen is
 * still black (../src/gfx.c:114 clears its `palette_black` latch there). */
void palette_lut_changed(void);

/* ../src/gfx.c:90 - the palette filter a screen may install; set_palette_range
 * runs it over the colours it is about to write (the credits clear it). */
void set_palette_filter_hook(unsigned char *(*fn)(unsigned char *pal, int first, int last));

/* ../src/gfx.c:135 - fade `pal` to black in `step`-sized steps and leave it
 * there (the screen of a game over and the movies use it).  The original also
 * latches `palette_black` so a second call returns at once; a frame here is
 * presented as a whole, so the LUT being black is the same thing. */
void fade_out_palette(unsigned char *pal, short step);

/* The palettes a screen starts from: `reset_palette_lut` (../src/gfx.c:166)
 * black, `palette_set_defaults` (../src/sprite.c:150) the grey ramp in 0..15
 * plus the two accents, `palette_init_grey` (../src/gfx.c:174) just the ramp.
 * A screen of the game loads its own pictures on top of these. */
void reset_palette_lut(void);
void palette_set_defaults(void);
void palette_init_grey(void);

/* --- ../src/gfx.c, ../src/video.c: the mode -----------------------------
 * `set_graphics_mode` is ../src/gfx.c:38 (mode -> VESA number, clip, colour),
 * `restore_text_mode` :71, `fade_in_palette` :122, `set_video_mode` is
 * ../src/video.c:23 kept as state only (the surface is host memory), and
 * `mark_dirty_rows_merge` ../src/video.c:193. */
void set_video_mode(unsigned short mode);
void set_graphics_mode(int mode);
void restore_text_mode(void);
void fade_in_palette(signed char *pal, int step);
void mark_dirty_rows_merge(short y1, short y2);

/* --- ../src/sprite.c: the picture packs and the fade queue ---------------
 * `init_graphics` (sprite.c:24) sets the mode and drops every picture pack,
 * `graphics_close` (:42) does the same and restores the text mode,
 * `graphics_startup` (:7) and `graphics_shutdown` (:13) are the pair around a
 * screen, `palette_fade_queue_set` (:130) and `reset_palette_fade_queue` (:139)
 * are the fade queue `commit_palette` steps, and `set_draw_origin_ctx` (:215)
 * aims the drawing origin at a text context.  The original animates a queued
 * fade from its 100 Hz timer; the port only keeps the queue (`palette_fade_active`
 * is the flag a screen can test). */
void init_graphics(short mode);
void graphics_close(int restore);
void graphics_startup(void);
void graphics_shutdown(int restore);
void palette_fade_queue_set(char from, char to, int fn, int slot);
void reset_palette_fade_queue(void);
int  palette_fade_active(void);
void set_draw_origin_ctx(int ctx);

/* --- the state of the drawing module (../src/draw.h) --------------------- */
extern short line_x, line_y;
extern short draw_mode;
extern short draw_color;
extern short draw_corner;
extern unsigned char *draw_undo;
extern short draw_undo_pos;

/* --- colours of bevelled boxes (../src/gfxbox.c) ------------------------- */
extern int box_face, box_light, box_depth, box_shadow, box_shade;
extern int text_bg;

/* --- binding the port to a frame buffer ----------------------------------
 * Creates the 640x480 screen surface in host memory and makes it the drawing
 * target: the portable replacement of video_init + set_video_mode.
 * Returns 0, or -1 when the memory is not available. */
int  game_video_init(int width, int height);
void game_video_shutdown(void);

/* The pixels the backend has to present, and their geometry. */
unsigned char *game_video_pixels(int *width, int *height, int *pitch);

/* --- helpers of ../src/video.c ------------------------------------------ */
unsigned char *get_pixel_addr(short x, short y);
void set_draw_surface(struct surface *s);
void bind_primary_surface(void);          /* 640 wide, as in the original */
void mark_dirty_rows(short y1, short y2);

/* --- ../src/vidsurf.c --------------------------------------------------- */
short create_surface(struct surface *s, short x, short y, short w, short h);
short init_surface(struct surface *s, unsigned char **pixels, short x, short y,
                   short w, short h, unsigned size);
int  release_surface_pixels(struct surface *s);
int  fill_surface(struct surface *s, short color);
void set_clip_rect(short x1, short y1, short x2, short y2);
/* ../src/gfx.c:80 and :85 */
void reset_clip_rect(void);
void set_clip_rect_wh(short x, short y, short w, short h);
int  clear_screen(short color);

/* Not ported yet: the LZ+Huffman decoder of ../src/gwfile.c is needed for
 * packed surfaces.  Returns NULL and reports once, like a missing feature. */
struct surface *decompress_surface(struct surface *s, short in_place);

/* ../src/mscale.c: `src` scaled into `dst` at pct percent, clipped */
void sprite_scale_blit(struct surface *dst, struct surface *src, int pct);

#endif /* SC3_GAME_VIDEO_H */
