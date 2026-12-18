/* The battle's picture: the flat view of the arena, the HUD bar, the crew and
 * energy bars, the world-space lines and boxes, and the redraw of the scene.
 *
 *   ../src/wip/mrendwip.c  melee_render_2d_scene (0x3F190) and the scaled blit
 *   ../src/wip/mhudwip.c   melee_draw_hud_ships (0x3ED30)
 *   ../src/mentity3.c      melee_draw_player_crew_bar (0x3ECB0)
 *   ../src/wip/mentiwp3.c  melee_draw_bar_segments (0x3EBE0)
 *   ../src/mworld.c        melee_draw_world_line / _rect (0x3E0D0)
 *   ../src/mscene.c        melee_redraw_scene (0x3EF00)
 *
 * Every object is drawn by its class: 1 a pixel, 2 a line from its last
 * position, 3 and 4 its sprite-set frame scaled (3 flashed in its colour), a
 * missing frame a 20x20 box.  The sprite sets are the battle's own
 * (`melee_sets`, game_melee_entity.c), so a hull, a shot and an explosion all
 * come out of the image's pictures with no code per class.
 */
#include "game_melee_battle.h"

#include "game_draw.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdlib.h>

/* --- the scene's own variables of the image ----------------------------- */
#define VA_RADAR_ON     0x000C1978u
#define VA_VIEW_ALL     0x000C1979u
#define VA_VIEW_SMOOTH  0x000C197Eu
#define VA_HUD_DIRTY    0x000C2204u

/* --- the scaled sprite blit (0x410A0) -----------------------------------
 * `num/den` is the scale: the original's `melee_blit_sprite_scaled(flash, frame,
 * x, y, 0x22, 100)` draws a hull at 34 %, `(zoom, 100)` at the current zoom.
 * Colour **0xFF** is transparent (the melee's transparent index, see the loop
 * below); `flash` >= 0 paints the hull in that colour instead of its pixels (the
 * class 3 "hit" flash).
 *
 * WHERE it draws (`Tools/rebuild/disasm.py 410A0`, 0x410DC-0x41149): a frame's
 * `x`/`y` are where the picture sits on a 640x480 screen whose centre (0x140,
 * 0xF0) is the object's point - the hot spot - so the picture's top left is
 * `x + (frame->x - 0x140) * scale`, `y + (frame->y - 0xF0) * scale`, scaled by
 * `scale = num * 256 / den` (8.8) and shifted down by 8, and its last column and
 * row are `(w - 1) * scale >> 8` and `(h - 1) * scale >> 8` further.  The port
 * used to put the picture's top left on the object's point, so every hull, shot
 * and explosion of a battle (both views) and every ship tile of the fleet
 * screens was drawn half its size down and to the right of where the game puts
 * it - while the pixels and lines (class 1 and 2: the engine trail, lasers) are
 * drawn on the point itself: the trail came out beside the ship, not behind it.
 *
 * The rest is the original's too: a frame one pixel wide or high is not drawn;
 * the source advances by `step = den * 256 / num` (8.8) per destination pixel,
 * its fraction carried by a byte that counts *down* (`sub ah, bh` / `adc ebp,
 * esi`, 0x412A1); the first visible column and row skip `(clip - start) * 256 /
 * scale` source pixels; a frame whose visible width or height is a single pixel
 * (`x2 - x1 <= 0`) is not drawn.  The original clips the right (bottom) edge only
 * when the left (top) one was not clipped and writes past the clip otherwise;
 * the port clips both, so a huge frame cannot write outside the screen. */
void melee_blit_sprite_scaled(int flash, const struct surface *frame, int x, int y,
                              int num, int den)
{
    const unsigned char *src;
    const unsigned char *row;
    unsigned step, scale;
    unsigned char frac;
    unsigned char yacc;
    int w1, h1, x1, y1, x2, y2, cols, rows, skipx, skipy, d, i, j;

    if (frame == NULL || frame->pixels == NULL || num <= 0 || den <= 0)
        return;
    src = *frame->pixels;
    if (src == NULL)
        return;
    w1 = (int)frame->w - 1;
    h1 = (int)frame->h - 1;
    if (w1 < 1 || h1 < 1)
        return;
    step = ((unsigned)den << 8) / (unsigned)num;
    scale = ((unsigned)num << 8) / (unsigned)den;
    if (scale == 0)
        return;                 /* PORT-ONLY: the image divides by it blindly */
    x1 = x + ((((int)frame->x - 0x140) * (int)scale) >> 8);
    y1 = y + ((((int)frame->y - 0xF0) * (int)scale) >> 8);
    x2 = x1 + ((w1 * (int)scale) >> 8);
    y2 = y1 + ((h1 * (int)scale) >> 8);
    mark_dirty_rows((short)y1, (short)y2);
    cols = x2 - x1;
    skipx = 0;
    if (x1 < clip_left) {
        d = clip_left - x1;
        cols -= d;
        skipx = (d << 8) / (int)scale;
        x1 = clip_left;
    }
    if (x1 + cols > clip_right)
        cols = clip_right - x1;
    if (cols <= 0)
        return;
    rows = y2 - y1;
    skipy = 0;
    if (y1 < clip_top) {
        d = clip_top - y1;
        rows -= d;
        skipy = (d << 8) / (int)scale;
        y1 = clip_top;
    }
    if (y1 + rows > clip_bottom)
        rows = clip_bottom - y1;
    if (rows <= 0)
        return;
    row = src + skipy * (int)frame->w + skipx;
    frac = (unsigned char)step;
    yacc = 0;
    for (j = 0; j <= rows; j++) {
        const unsigned char *p = row;
        unsigned char *dst = get_pixel_addr((short)x1, (short)(y1 + j));
        unsigned char xacc = 0;

        for (i = 0; i <= cols; i++) {
            /* The transparent colour of every melee sprite is **0xFF**, not 0:
             * the plain loop tests it at 0x4129A (`cmp cl,0xff / je`), the flash
             * one at 0x412DC (`inc cl / je`, the same test as an overflow).  The
             * pre-battle screen's ship tiles are mostly 0xFF - the Precursor's
             * `0x80000` tile is 87x92 with 4318 of its pixels 0xFF - so skipping
             * 0 instead drew every tile inside a blue box. */
            if (*p != 0xFF)
                dst[i] = (unsigned char)(flash >= 0 ? flash : *p);
            p += (step >> 8) + (xacc < frac ? 1u : 0u);
            xacc = (unsigned char)(xacc - frac);
        }
        row += (int)frame->w * (int)(step >> 8);
        if (yacc < frac)
            row += frame->w;
        yacc = (unsigned char)(yacc - frac);
    }
}

/* The frame of an object's sprite set the battle draws, or NULL. */
static const struct surface *object_frame(const struct melee_obj *o)
{
    const struct melee_sprset *s = (const struct melee_sprset *)o->set;
    const struct sprite *sp;

    if (s == NULL || s->sets1 == NULL)
        return NULL;
    sp = &s->sets1[(signed char)o->frame];
    if (sp->used == 0 || sp->frames == NULL)
        return NULL;
    if (s->frames == 0x40) {
        unsigned idx = (unsigned char)(o->facing + 0x42) / 4;

        if (idx >= sp->used)
            idx = 0;
        return &sp->frames[idx];
    }
    return sp->frames;
}

/* --- ../src/wip/mrendwip.c: melee_render_2d_scene (0x3F190) ------------- */
void melee_render_2d_scene(struct melee_obj *a, struct melee_obj *b)
{
    int dx;
    struct melee_obj *o;
    short zoom;
    short x1;
    int y;
    int ex;
    int ey;
    short x;
    const struct surface *f;
    short c;
    int dy;
    int range;

    dx = 0;
    dy = 0;
    if (!MB(VA_VIEW_ALL))
        game_melee_camera_center_on_ships(a, b, &dx, &dy);
    /* F8 (`../src/wip/mrendwip.c:82-86`): the centre (5000, 5000) and the range
     * 10000 at 12 %, written every frame while the key's byte is set; without it
     * the camera follows the ships again.  The port only set its own `view_all`
     * here and never cleared it: the first F8 kept the old centre and range (the
     * view froze where it was, the hulls drawn at 12 %), and from the second one
     * on every frame was the whole arena, F8 or not. */
    game_melee_set_view_all(MB(VA_VIEW_ALL) != 0);
    if (MB(VA_VIEW_ALL)) {
        zoom = (short)game_melee_update_camera(a, b);
    } else if (MW(VA_VIEW_SMOOTH)) {
        game_melee_set_smooth_zoom(1);
        zoom = (short)game_melee_update_camera(a, b);
    } else {
        game_melee_set_smooth_zoom(0);
        zoom = (short)game_melee_update_camera(a, b);
    }
    range = game_melee_view_range();
    if (range <= 0)
        range = 1250;
    set_clip_rect(0, 0x18, 0x27F, 0x1DF);
    game_melee_draw_starfield(zoom);
    for (o = game_melee_object_first(); o; o = o ? o->next : NULL) {
        if (!o->cls)
            continue;
        x = (short)((short)(game_melee_world_to_screen_x(o->old.x) >> 16) * 0x1C8 / range + 0x5C);
        y = (short)((short)(game_melee_world_to_screen_y(o->old.y) >> 16) * 0x1C8 / range + 0x18);
        switch (o->cls) {
        case 1:
            if (o->color != 0xFF) {
                put_pixel(x, (short)y, (short)o->color);
                if (zoom == 100) {
                    x1 = (short)(x + 1);
                    put_pixel(x1, (short)y, (short)o->color);
                    put_pixel(x, (short)(y + 1), (short)o->color);
                    put_pixel(x1, (short)(y + 1), (short)o->color);
                }
            }
            break;
        case 3:
        case 4:
            if (x < -0x100 || x > 0x37F || (short)y < -0x100 || (short)y > 0x2DF)
                break;
            f = object_frame(o);
            if (f != NULL) {
                if (f->w * zoom <= 100 || f->h * zoom <= 100)
                    melee_blit_sprite_scaled((short)(o->cls == 3 ? o->color : -1), f, x,
                                             (short)y, 0x22, 100);
                else
                    melee_blit_sprite_scaled((short)(o->cls == 3 ? o->color : -1), f, x,
                                             (short)y, zoom, 100);
                break;
            }
            c = 0xF;
            goto box;
        case 2:
            set_color((short)o->color);
            ex = (short)((short)(game_melee_world_to_screen_x(o->old.x - o->vel.x) >> 16) * 0x1C8 / range + 0x5C);
            ey = (short)((short)(game_melee_world_to_screen_y(o->old.y - o->vel.y) >> 16) * 0x1C8 / range + 0x18);
            if ((o->vel.x >= 0 ? 1 : -1) != (x - (short)ex >= 0 ? 1 : -1))
                break;
            if ((o->vel.y >= 0 ? 1 : -1) != ((short)y - (short)ey >= 0 ? 1 : -1))
                break;
            draw_line(x, (short)y, (short)ex, (short)ey);
            if (zoom == 100) {
                draw_line((short)(x + 1), (short)y, (short)(ex + 1), (short)ey);
                draw_line(x, (short)(y + 1), (short)ex, (short)(ey + 1));
                draw_line((short)(x + 1), (short)(y + 1), (short)(ex + 1), (short)(ey + 1));
            }
            break;
        default:
            c = (short)o->color;
        box:
            set_color(c);
            set_color((short)(o->color ? o->color : 0xF));
            fill_rect_engine((short)(x - 10), (short)(y - 10), (short)(x + 10), (short)(y + 10), 2);
            break;
        }
    }
    reset_clip_rect();
}

/* --- ../src/mworld.c ---------------------------------------------------- */
void melee_draw_world_rect(int x1, int y1, int x2, int y2, int color)
{
    int w, h;
    int sx, sy, ex, ey;
    int range = game_melee_view_range();

    if (range <= 0)
        range = 1250;
    if (MU(VA_RADAR_ON) && color != 0) {
        w = x2 - x1;
        h = y2 - y1;
        sx = (game_melee_world_to_screen_x(x1) >> 16) * 0x1C8 / range + 0x5C;
        sy = (game_melee_world_to_screen_y(y1) >> 16) * 0x1C8 / range + 0x18;
        ex = sx + (w >> 16) * 0x1C8 / range;
        ey = sy + (h >> 16) * 0x1C8 / range;
        set_color((short)abs(color));
        fill_rect_engine((short)sx, (short)sy, (short)ex, (short)ey, 1);
    }
}

void melee_draw_world_line(int x1, int y1, int x2, int y2, int color)
{
    int sx, w, sy, ex, h, ey;
    int range = game_melee_view_range();

    if (range <= 0)
        range = 1250;
    if (MU(VA_RADAR_ON) && color != 0) {
        w = x2 - x1;
        h = y2 - y1;
        sx = (game_melee_world_to_screen_x(x1) >> 16) * 0x1C8 / range + 0x5C;
        sy = (game_melee_world_to_screen_y(y1) >> 16) * 0x1C8 / range + 0x18;
        ex = sx + (w >> 16) * 0x1C8 / range;
        ey = sy + (h >> 16) * 0x1C8 / range;
        set_color((short)abs(color));
        draw_line((short)sx, (short)sy, (short)ex, (short)ey);
        if (color >= 0) {
            draw_line((short)(sx + 1), (short)sy, (short)(ex + 1), (short)ey);
            draw_line((short)sx, (short)(sy + 1), (short)ex, (short)(ey + 1));
            draw_line((short)(sx + 1), (short)sy, (short)(ex + 1), (short)(ey + 1));
        }
    }
}

/* --- ../src/wip/mentiwp3.c: melee_draw_bar_segments (0x3EBE0) ----------- */
void melee_draw_bar_segments(int x, int y, int n, short c1, short c2, int filled)
{
    int i;
    short k;

    set_color(c1);
    for (i = 0; i < filled; i++) {
        k = (short)(x + i * 2 + 4);
        fill_rect_engine(k, (short)(y + 0x10), k, (short)(y + 0x14), 2);
    }
    set_color(c2);
    for (i = filled; i < n; i++) {
        k = (short)(x + i * 2 + 4);
        fill_rect_engine(k, (short)(y + 0x10), k, (short)(y + 0x14), 2);
    }
}

/* --- ../src/mentity3.c: melee_draw_player_crew_bar (0x3ECB0) ------------ */
void melee_draw_player_crew_bar(unsigned short p)
{
    struct melee_ship *s;
    int x;
    unsigned player = (unsigned)(p & 1);

    s = melee_fleet[player];
    if (player == 0)
        x = 0x1D;
    else
        x = 0x27F - ((s->max_crew + s->max_energy) * 2 + 0x2E);
    if (s && s->cls) {
        melee_draw_bar_segments(x, 0, s->max_crew, 10, 6, s->crew);
        melee_draw_bar_segments(s->max_crew * 2 + x + 0x1D, 0, s->max_energy, 12, 0x1D, s->energy);
    }
}

/* --- ../src/wip/mhudwip.c: melee_draw_hud_ships (0x3ED30) --------------- */
void melee_draw_hud_ships(int y)
{
    unsigned short i;
    unsigned short j;
    unsigned short xx;
    short bottom;
    int py;
    int w;
    int x;
    int right;
    short top;

    draw_begin();
    draw_sprite_at(get_cached_picture(6, 1), 0, (short)y);
    py = y + 2;
    bottom = (short)(y + 0x15);
    top = (short)y;
    top = (short)(top + 2);
    for (i = 0; i < 2; i++) {
        if (melee_fleet[i] && melee_fleet[i]->cls) {
            const struct melee_class_info *ci = melee_class_record(melee_fleet[i]->cls);

            w = (melee_fleet[i]->max_crew + melee_fleet[i]->max_energy) * 2 + 0x36;
            x = i == 0 ? 0xB : 0x27F - (w + 0xA);
            right = x + w;
            set_color(0);
            fill_rect_engine((short)(x + 1), top, (short)(right - 2), bottom, 2);
            if (ci != NULL) {
                draw_sprite_at(get_cached_picture(ci->hud, 1), (short)x, (short)py);
                draw_sprite_at(get_cached_picture(ci->hud2, 1),
                               (short)(melee_fleet[i]->max_crew * 2 + x + 0x19), (short)py);
            }
            for (j = 0; j < (unsigned short)melee_queue_ship_count((int)i); j++) {
                short queued;

                xx = (unsigned short)(i == 0 ? right + 1 + j * 7 : x - 0xA - (int)j * 7);
                if (melee_queue_ship_item((int)i, (int)j, &queued))
                    draw_sprite_at(get_cached_picture((unsigned)queued, 1), (short)xx, (short)py);
            }
        }
    }
    draw_end();
    MU(VA_HUD_DIRTY) = 0;
}

/* --- ../src/mscene.c: melee_redraw_scene (0x3EF00) ---------------------- */
void melee_redraw_scene(void)
{
    struct melee_obj *a = melee_fleet[0] ? melee_fleet[0]->ent : NULL;
    struct melee_obj *b = melee_fleet[1] ? melee_fleet[1]->ent : NULL;

    draw_begin();
    set_draw_origin(0, 0);
    set_color(0);
    fill_rect_engine(0, 0x18, 0x27F, 0x1DF, 2);
    /* `../src/mscene.c:39-41`: the star plane of the 3D view is cleared with the
     * frame, and the 3D view itself is rebuilt from its own reset - which is where
     * the camera's defaults live (`melee_view_reset`: zoom 3000, pitch 0x0E, eye
     * 0x2800).  The iso camera draws the scene as it goes; the flat one renders
     * after the clear, as the port always did. */
    melee_grid_clear_checked();
    if (MW(0x000C197Cu)) {              /* dat_0c197c: the 3D (isometric) view */
        melee_view_reset();
        melee_camera_iso_update(a, b);
    } else {
        melee_render_2d_scene(a, b);
    }
    melee_draw_hud_ships(0);
    melee_draw_player_crew_bar(0);
    melee_draw_player_crew_bar(1);
    draw_end();
}

/* --- ../src/wip/vecwip.c: a 16.16 value as text ---------------------------
 * The HUD prints a fixed-point number with `digits` decimals; the original
 * keeps four rotating buffers, so two calls in one printf do not overwrite each
 * other. */
static char fixstr_buf[4][16];
static int fixstr_index;

char *fix_to_str(int v, short digits)
{
    char *buf;
    int n, i, frac;

    buf = fixstr_buf[fixstr_index];
    if ((unsigned)++fixstr_index >= 4)
        fixstr_index = 0;
    snprintf(buf, sizeof(fixstr_buf[0]), "%d", v >> 16);
    for (n = 0; buf[n]; n++)
        ;
    if (digits > 0) {
        buf[n++] = '.';
        frac = v & 0xFFFF;
        for (i = 0; i < digits; i++) {
            frac *= 10;
            buf[n++] = (char)((frac >> 16) + '0');
            frac &= 0xFFFF;
        }
    }
    buf[n] = '\0';
    return buf;
}

/* --- ../src/mscene.c: the round's clock -----------------------------------
 * `"%02d:%02d:%02d.%d"` - hours, minutes, seconds, tenths - into the image's own
 * buffer (0x0E8014), which the HUD reads back. */
static char melee_time_text[16];

char *melee_time_string(int ms)
{
    int h, m, s, t;

    h = ms / 3600000;
    m = ms % 3600000 / 60000;
    s = ms % 60000 / 1000;
    t = ms % 1000 / 100;
    snprintf(melee_time_text, sizeof(melee_time_text), "%02d:%02d:%02d.%d", h, m, s, t);
    return melee_time_text;
}
