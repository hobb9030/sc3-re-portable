/* The `.Q` player, the message movies and the dialogue's clips: see
 * game_movie.h.  Ported from `../src/qmovie.c` (the chunk loop, the viewport,
 * the timing), `../src/msgshow.c` (`sub_013ba0`, `show_message_by_id`, the two
 * fades) and `../src/dlgclip.c` (`dialog_clip_*`).
 */
#include "game_movie.h"
#include "game_log.h"

#include "game_audio.h"
#include "game_dialog.h"
#include "game_draw.h"
#include "game_files.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_sprite.h"
#include "game_video.h"

#include "sc3/sc3_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The chunk types of ../src/qmovie.c. */
enum {
    Q_SOUND = 0, Q_PALETTE = 1, Q_FRAME2 = 2, Q_FRAME3 = 3, Q_FRAME4 = 4,
    Q_PATTERNS = 5, Q_CELLS = 6, Q_NODECODE = 7, Q_SOUND_OPEN = 8, Q_FRAME9 = 9,
    Q_BLOCK = 10, Q_FRAME11 = 11, Q_SUBFRAME = 12, Q_END = 0xFFFF
};

static struct {
    uint8_t  *file;             /* the whole .Q file, or NULL                */
    size_t    size;
    int       asset_fh;         /* when the file came from the asset layer  */
    int       owned;            /* the buffer is malloc'd and ours          */
    size_t    pos;              /* the next chunk header                    */
    sc3_q_header hdr;
    sc3_q_decoder dec;
    sc3_q_surface surface;
    uint8_t  patterns[512];
    uint8_t  palette[768];
    const int32_t *offs;        /* 0xDD25C, bound from the image            */
    int       palette_dirty;
    int       frame_ready;
    int       frame_no;
    int       frames_shown;
    int       subframe;
    int       voice;            /* the soundtrack's AIL handle              */
    int       sound_chunks;
    int       audio_lag;
    int       audio_sync;
    int       vx, vy;           /* the viewport                             */
    uint32_t (*ticks)(void);
    void    (*sleep_ms)(uint32_t);
    int32_t   frame_ticks;
    int32_t   lag;
} mv;


/* The message movies, recorded for the tests that used to count
 * `hook_ui_events`: every `show_message_by_id` is reported, whether or not the
 * .Q file is next to the game. */
static int movie_last_message;
static int movie_message_calls;
static void (*movie_trace)(int id);

void game_movie_set_trace(void (*fn)(int id))
{
    movie_trace = fn;
}

int game_movie_last_message(void)
{
    return movie_last_message;
}

int game_movie_message_calls(void)
{
    return movie_message_calls;
}

void game_movie_reset(void)
{
    movie_message_calls = 0;
    movie_last_message = 0;
}

void game_movie_bind_image(const struct sc3_data *exe_image)
{
    if (exe_image == NULL)
        return;
    mv.offs = (const int32_t *)sc3_data_at_n(exe_image, 0xDD25C, 256 * 4);
}

/* ../src/qmovie.c's set_viewport (0x60410): where the next movie is drawn. */
void set_viewport(short x, short y)
{
    game_movie_set_viewport(x, y);
}

void game_movie_set_viewport(int x, int y)
{
    mv.vx = x;
    mv.vy = y;
}

int game_movie_viewport_x(void)
{
    return mv.vx;
}

int game_movie_viewport_y(void)
{
    return mv.vy;
}

void game_movie_set_clock(uint32_t (*ticks_fn)(void), void (*sleep_fn)(uint32_t))
{
    mv.ticks = ticks_fn;
    mv.sleep_ms = sleep_fn;
}

void game_movie_get_clock(uint32_t (**ticks_fn)(void), void (**sleep_fn)(uint32_t))
{
    if (ticks_fn != NULL)
        *ticks_fn = mv.ticks;
    if (sleep_fn != NULL)
        *sleep_fn = mv.sleep_ms;
}

/* --- opening ------------------------------------------------------------ */
/* q_movie_open: the header, then the stream is ready at its first chunk.  The
 * original's `q_header.w`/`h` are the size in 4x4 blocks and `cell_h` is 4. */
static int movie_start(uint8_t *data, size_t size, int asset_fh, int owned)
{
    sc3_q_header hdr;
    size_t bytes;

    game_movie_close();
    if (data == NULL || sc3_q_parse_header(data, size, &hdr) != 0) {
        if (owned)
            free(data);
        return 0;
    }
    if (hdr.fps <= 0)
        hdr.fps = 5;                        /* the original's default */
    bytes = (size_t)hdr.height_blocks * 4u * (size_t)SC3_Q_STRIDE;
    mv.surface.pixels = (uint8_t *)calloc(1, bytes);
    if (mv.surface.pixels == NULL) {
        if (owned)
            free(data);
        return 0;
    }
    mv.surface.size = bytes;
    mv.file = data;
    mv.size = size;
    mv.asset_fh = asset_fh;
    mv.owned = owned;
    mv.pos = SC3_Q_HEADER;
    mv.hdr = hdr;
    mv.palette_dirty = 0;
    mv.frame_ready = 0;
    mv.frame_no = 0;
    mv.frames_shown = 0;
    mv.subframe = 0;
    mv.voice = 0;
    mv.sound_chunks = 0;
    /* ../src/qmovie.c:134-153: LEGEND.INI's AUDIOLAG key, four values -
     * -1/0 = no sync, 1 = sync (the default a missing key falls back to),
     * 2 = lag without sync, 3 = both. */
    {
        int lag = ini_get_fallback("AUDIOLAG", 1, NULL, 0);

        switch (lag) {
        case 1:
            mv.audio_sync = 1;
            mv.audio_lag = 0;
            break;
        case 2:
            mv.audio_sync = 0;
            mv.audio_lag = 1;
            break;
        case 3:
            mv.audio_sync = 1;
            mv.audio_lag = 1;
            break;
        case -1:
        case 0:
        default:
            mv.audio_sync = 0;
            mv.audio_lag = 0;
            break;
        }
    }
    mv.lag = 0;
    mv.frame_ticks = 0;
    /* ../src/qmovie.c:209-216: a clip taller than the screen is shifted up so its
     * last row lands on 0x1DF.  Without this a 640x480 clip at the y = 0x50
     * viewport the start-up chain uses walks 80 rows past the surface (the
     * `get_pixel_addr` below the drawing loop is unchecked), which is the
     * 0xC0000005 the two 640x480 intro clips died of. */
    {
        int bottom = hdr.height_blocks * 4 + mv.vy - 1;

        if (bottom >= 0x1E0) {
            mv.vy -= (short)(bottom - 0x1DF);
            bottom = 0x1DF;
        }
    }
    sc3_q_decoder_init(&mv.dec, hdr.width_blocks, hdr.height_blocks);
    sc3_q_bind_offsets(&mv.dec, mv.offs);
    memset(mv.patterns, 0, sizeof(mv.patterns));
    memset(mv.palette, 0, sizeof(mv.palette));
    return 1;
}

int game_movie_open_path(const char *path)
{
    FILE *f;
    long len;
    uint8_t *buf;

    if (path == NULL)
        return 0;
    game_log("movie: %s", path);
    f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (uint8_t *)malloc((size_t)len);
    if (buf == NULL || fread(buf, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        free(buf);
        return 0;
    }
    fclose(f);
    return movie_start(buf, (size_t)len, 0, 1);
}

/* build_asset_path(4, id) + q_movie_open: the asset layer holds the file and
 * the movie plays straight out of its buffer. */
int game_movie_open_asset(int id)
{
    const unsigned char *buf;
    size_t len = 0;
    int fh;

    fh = open_asset_file(4, id);
    if (fh == 0)
        return 0;
    buf = game_files_buffer(fh, &len);
    if (!movie_start((uint8_t *)buf, len, fh, 0)) {
        file_close(fh);
        return 0;
    }
    return 1;
}

void game_movie_close(void)
{
    mv.frames_shown = 0;
    mv.frame_no = 0;
    if (mv.voice != 0) {
        audio_voice_stream_stop(mv.voice);
        mv.voice = 0;
    }
    free(mv.surface.pixels);
    mv.surface.pixels = NULL;
    mv.surface.size = 0;
    if (mv.file != NULL) {
        if (mv.owned)
            free(mv.file);
        else if (mv.asset_fh != 0)
            file_close(mv.asset_fh);
        mv.file = NULL;
        mv.asset_fh = 0;
        mv.owned = 0;
        mv.size = 0;
    }
    /* The viewport stays (the original keeps it in globals across movies); the
     * clip's own header does not. */
    memset(&mv.hdr, 0, sizeof(mv.hdr));
    memset(&mv.palette, 0, sizeof(mv.palette));
    mv.palette_dirty = 0;
}

void game_movie_shutdown(void)
{
    game_movie_close();
}

/* --- the chunk loop ----------------------------------------------------- */
/* The end of the stream (op 0xFFFF), `../src/qmovie.c:361-368` and `:512-517`:
 * the original rewinds every movie - a file read in 32 KB blocks (`:192`,
 * header +0x12 = 0x8000 and +0x16 non-zero: the start-up and message movies) to
 * its second block at 0x8000, a streamed one (every dialogue clip) to the
 * header's loop offset (+0x0C; 0x320 in all of them, the patterns chunk before
 * the base frame) - sets `q_frame_no` to **0** and returns.  That 0 is how
 * every caller learns the movie is over: `dialog_clip_frame` returns
 * `q_frame_no > 0` (`../src/dlgclip.c:192`), so `dialog_clip_play` plays a clip
 * exactly once; `sub_013ba0` stops on it (`../src/msgshow.c:97`).  And a caller
 * that keeps the same clip open and asks for another frame (the spoken line's
 * loop and the answer list's idle head, `../src/dlgeng.c:263-271`,
 * `../src/wip/dlglist.c:120-133`, when the random pick repeats the clip that is
 * open: `dialog_clip_open` does not reopen it) gets it again from the loop point.
 *
 * The port used to stop at the end with the frame count left as it was, unless
 * `dialog_clip_play` had set a port-only "loop" flag - then it jumped to the
 * loop offset and *went on* decoding, so the frame count never reached 0 and
 * `dialog_clip_play` never returned: a pose change of a talking head (and every
 * idle or scripted clip played that way) repeated until the player pressed a
 * key or clicked.  Without the flag (a clip opened by `dialog_clip_open`) the
 * head froze on its last frame when the same clip was picked again.  Here the
 * end does what the original's does; the port only finds it one call later (its
 * chunk walk sees op 0xFFFF after the last frame, not with it), so that call
 * returns 0 without a frame - the last frame was shown by the call before. */
static int movie_end_of_stream(void)
{
    size_t to;
    unsigned blocks = 0;

    if (mv.size >= SC3_Q_HEADER)
        blocks = (unsigned)mv.file[0x16] | ((unsigned)mv.file[0x17] << 8);
    if (mv.hdr.flags == 0x8000 && blocks != 0)
        to = 0x8000;
    else
        to = (size_t)mv.hdr.loop_offset;
    /* a target that is not inside the chunk stream: stay at the end (the next
     * call ends again) rather than walk the header as chunks */
    if (to >= SC3_Q_HEADER && to < mv.size)
        mv.pos = to;
    mv.frame_no = 0;
    mv.sound_chunks = 0;
    return 0;
}

/* q_movie_render_frame: one frame per call.  `op 9` is the *base*: the original
 * decodes it, marks the frame ready and keeps reading, so it is never shown -
 * every frame after it is a delta over it. */
int game_movie_render_frame(void)
{
    if (mv.file == NULL)
        return 0;
    mv.frames_shown = mv.frame_no;
    for (;;) {
        sc3_q_chunk ch;
        int rc = sc3_q_chunk_next(mv.file, mv.size, &mv.pos, &ch);

        if (rc == 0 || mv.pos >= mv.size)           /* the end of the stream */
            return movie_end_of_stream();
        if (rc < 0)
            return 0;
        switch (ch.op) {
        case Q_PALETTE:
            if (ch.len <= sizeof(mv.palette)) {
                memcpy(mv.palette, mv.file + ch.off, ch.len);
                mv.palette_dirty = 1;
            }
            continue;
        case Q_PATTERNS:
            /* the game reads every pattern chunk into the same 512-byte buffer,
             * so they accumulate: a frame uses the set current at its place */
            if (ch.len <= sizeof(mv.patterns))
                memcpy(mv.patterns, mv.file + ch.off, ch.len);
            continue;
        case Q_SOUND_OPEN:
            if (ch.len != 0 && voice_enabled())
                mv.voice = audio_voice_stream_open(mv.file + ch.off);
            continue;
        case Q_SOUND:
            if (mv.voice != 0 && ++mv.sound_chunks > mv.audio_lag)
                audio_voice_stream_feed(mv.voice, mv.file + ch.off, ch.len);
            continue;
        case Q_NODECODE:
        case Q_CELLS:
        case Q_BLOCK:                               /* the 32 KB blocking: we hold it all */
        case Q_SUBFRAME:
            mv.subframe = (ch.op == Q_SUBFRAME);
            continue;
        case Q_FRAME11:
        case Q_FRAME2:
        case Q_FRAME3:
        case Q_FRAME4:
        case Q_FRAME9: {
            sc3_q_stats st;
            int delta = (ch.op == Q_FRAME11);
            int base = (ch.op == Q_FRAME9);

            /* op 3/4 carry a sub-rectangle after the payload; no file of the CD
             * uses them (sc3analysis/notes/video.md), so the rect is skipped. */
            if (!mv.subframe)
                mv.frame_no++;
            mv.subframe = 0;
            sc3_q_set_patterns(&mv.dec, mv.patterns, sizeof(mv.patterns));
            if (sc3_q_decode_frame(&mv.dec, &mv.surface, &mv.surface, mv.file + ch.off,
                                   ch.len, delta, &st) != 0)
                return 0;
            mv.frame_ready = 1;
            if (base)
                continue;                           /* decoded, never shown */
            return 1;
        }
        case Q_END:
            return movie_end_of_stream();
        default:
            mv.frame_no++;
            continue;
        }
    }
}

int game_movie_frame_no(void)
{
    return mv.frame_no;
}

int game_movie_frames_shown(void)
{
    return mv.frames_shown;
}

int game_movie_width(void)
{
    return mv.hdr.width_blocks * 4;
}

int game_movie_height(void)
{
    return mv.hdr.height_blocks * 4;
}

int game_movie_fps(void)
{
    return mv.hdr.fps > 0 ? mv.hdr.fps : 5;
}

const uint8_t *game_movie_pixels(void)
{
    return mv.surface.pixels;
}

const uint8_t *game_movie_palette(void)
{
    return mv.palette;
}

/* q_frame_commit + present: the frame's rows go into the screen at the
 * viewport, the palette into the LUT the backend presents, and the rows are
 * marked dirty so a windowed run still only copies what changed. */
void game_movie_show_frame(void)
{
    const uint8_t *src = mv.surface.pixels;
    int w = game_movie_width();
    int h = game_movie_height();
    int y;
    int i;

    if (src == NULL)
        return;
    if (screen_surface.pixels != NULL) {
        for (y = 0; y < h; y++) {
            unsigned char *dst;

            /* belt and braces with the clamp in `movie_start`: never write a row
             * outside the surface, whatever viewport a caller set */
            if (mv.vy + y < 0 || mv.vy + y >= 0x1E0)
                break;
            dst = get_pixel_addr((short)mv.vx, (short)(mv.vy + y));
            if (dst == NULL)
                break;
            for (i = 0; i < w; i++)
                dst[i] = src[(size_t)y * SC3_Q_STRIDE + (size_t)i];
        }
        mark_dirty_rows((short)mv.vy, (short)(mv.vy + h - 1));
    }
    if (mv.palette_dirty) {
        /* ../src/qmovie.c:563-575: a frame's palette chunk pushes the first
         * **0xF8** DAC entries and stops - 0xF8..0xFF are the interface's own
         * greys (`game_video.c:471-486`), which no movie ever touches.  Copying
         * all 768 gave the clip's colours to the UI's greys too. */
        memcpy(palette_lut, mv.palette, 0xF8 * 3);
        mv.palette_dirty = 0;
    }
}

/* --- timing ------------------------------------------------------------- */
/* q_movie_blank_palette / q_movie_restore_palette: the DAC's 0xF8 entries,
 * zeroed and then put back - the fade q_movie_sync_frame performs between the
 * two presents of a frame.  The original writes outp(0x3C8/0x3C9) directly; the
 * port fills the LUT and marks it dirty, and the presenter shows it with the
 * next frame.  `commit_palette` is deliberately not called: it is the LUT's
 * *consumer* (and with the palette_black latch set it rewrites the LUT), so
 * calling it here would fade the very colours this writes. */
void game_movie_blank_palette(void)
{
    memset(palette_lut, 0, 0xF8 * 3);
    palette_lut_changed();
}

void game_movie_restore_palette(void)
{
    memcpy(palette_lut, mv.palette, 0xF8 * 3);
    palette_lut_changed();
}

/* q_movie_sync_frame: the pace of one frame.
 *
 * `../src/qmovie.c:585-597` has three arms, and the one that matters is the
 * audio-synchronised one: with `q_audio_sync && q_voice != 0` there is **no
 * timed wait at all** - the blocking audio feed is the clock and the picture
 * follows it.  The port ignored `mv.audio_sync` and waited on the wall clock *on
 * top of* the feed's own wait, so a voice-over movie ran at max(audio, wall
 * clock) and its picture lagged the soundtrack for the whole clip.  The palette
 * fade-in the same function performs is `game_movie_blank_palette` +
 * `game_movie_restore_palette` above, which the port's presenter does not need
 * (one present per frame). */
void game_movie_sync(int fps)
{
    int32_t until, now, t;
    int guard;

    if (mv.ticks == NULL)
        return;
    if (mv.audio_sync && mv.voice != 0) {
        /* the soundtrack paces the frames (qmovie.c:585: no wait; the frame
         * time and the lag are left as they are, as the original leaves them) */
        return;
    }
    /* ../src/qmovie.c:599-613: the wait runs to a *deadline* - one frame after
     * the previous frame was shown, less the measured lag and 5 ms - so the
     * time the frame took to decode and draw is part of the frame, not added to
     * it.  The port used to wait `1000 / fps - 5` from *now* (and stored a
     * duration in `frame_ticks`), so every clip frame lasted its work plus a
     * whole period: the talking heads ran slow, and the spoken line - refilled
     * once per clip frame - ran dry between refills. */
    until = (int32_t)(1000 / (fps > 0 ? fps : 5)) + mv.frame_ticks - mv.lag - 5;
    for (guard = 0; guard < 1000; guard++) {
        now = (int32_t)mv.ticks();
        if (now - until >= 0)
            break;
        if (mv.sleep_ms == NULL)
            break;
        /* A backend whose sleep does not move the clock (the null one, and any
         * headless run) must not spin here: the guard bounds it. */
        mv.sleep_ms(1);
    }
    t = (int32_t)mv.ticks();
    /* the original presents here; the port presented in game_movie_show_frame */
    mv.frame_ticks = (int32_t)mv.ticks();
    mv.lag = ((mv.frame_ticks - t) * 15 + mv.lag + 8) / 16;
    if (mv.lag > 100)
        mv.lag = 100;
}

/* PORT-ONLY: the two flags the sync reads, for the self test. */
void game_movie_set_audio_sync(int on)
{
    mv.audio_sync = (char)(on ? 1 : 0);
}

void game_movie_set_voice(int on)
{
    mv.voice = (short)(on ? 1 : 0);
}

/* q_movie_wait_ticks (../src/qmovie.c:640-648): wait until one period after the
 * end of the previous wait.  A deadline, not a sleep: the port used to sleep a
 * whole `1000 / fps` after the frame's work, which made every dialogue clip
 * frame its work longer than the original's (see game_movie_sync).  The
 * original's `q_wait_ticks` is a global that nothing resets, so the first frame
 * after a pause does not wait at all - the same here. */
static int32_t movie_wait_ticks;

void game_movie_wait(int fps)
{
    int32_t until;
    int guard;

    if (mv.ticks == NULL || mv.sleep_ms == NULL)
        return;
    until = movie_wait_ticks + (int32_t)(1000 / (fps > 0 ? fps : 5));
    for (guard = 0; guard < 1000; guard++) {
        if ((int32_t)mv.ticks() - until >= 0)
            break;
        mv.sleep_ms(1);
    }
    movie_wait_ticks = (int32_t)mv.ticks();
}

/* --- ../src/msgshow.c --------------------------------------------------- */

/* NOTE: the port's own `movie_fade_out` lived here - 64 steps with a 2 ms sleep
 * each, i.e. 128 ms of a fade the original does not spend (`../src/gfx.c:135-151`
 * has no delay between the steps and latches `palette_black`).  It is gone:
 * `sub_013cb0` calls the ported `fade_out_palette` now, the same body the rest of
 * the game fades with. */

/* detect_performance_mode: LEGEND.INI's PRELOAD key, else ten frames of asset
 * 0x38D timed on the 100 Hz clock (> 0x3B6 = slower than the original expects).
 * The answer is `dat_0ae808` of ../src: on a slow machine the message movies
 * lose their voice and the voice-over becomes a sound effect instead. */
static char movie_slow;

void detect_performance_mode(void)
{
    int r;
    int t0;
    int i;
    char voice;
    int dt;

    r = ini_get_fallback("PRELOAD", 1, NULL, 0);
    if (r >= 0) {
        movie_slow = (char)(r > 0);
        return;
    }
    voice = voice_enabled();
    voice_enable(0);
    if (game_movie_open_asset(0x38D)) {
        t0 = get_ticks();
        for (i = 0; i < 10; i++) {
            game_movie_render_frame();
            game_movie_show_frame();
        }
        dt = get_ticks() - t0;
        game_movie_close();
        clear_screen(0);
        if (dt > 0x3B6)
            movie_slow = 1;
    }
    voice_enable(voice);
}

/* ../src/msgshow.c's `dat_0ae808`, which `show_message_by_id` reads. */
static int movie_slow_machine(void)
{
    return movie_slow;
}

/* sub_013ba0: play movie ID to its end, or to FRAMES frames, with sound SFX.
 * 0x39B leaves the screen faded out for a second; 0x39D is the one that keeps
 * its last picture instead of clearing it. */
void sub_013ba0(int id, int frames, short sfx, unsigned char fade)
{
    char played;

    SC3_UNUSED(fade);       /* the original's q_movie_sync_frame(fps, fade) uses it
                             * for a blank-present-restore DAC swap, which a frame
                             * presented as a whole does not need */
    if (id == 0) {
        if (sfx)
            play_sfx(sfx, 1, NULL);
        return;
    }
    if (!game_movie_open_asset(id))
        return;
    hide_mouse_cursor();
    reset_palette_lut();
    clear_screen(0);
    present_screen_cursor();
    played = 0;
    if (sfx)
        sfx_prepare(sfx);
    do {
        if (!game_movie_render_frame())
            break;          /* the port's decoder reports the end of the stream */
        game_movie_show_frame();
        game_movie_sync(game_movie_fps());
        if (sfx && !played) {
            played = 1;
            play_sfx(sfx, 1, NULL);
        }
    } while ((frames == 0 || frames >= game_movie_frame_no()) && game_movie_frame_no() > 0
             && !poll_event());
    if (sfx)
        sfx_stop(sfx);
    game_movie_close();
    if (id == 0x39B) {
        fade_out_palette(palette_lut, 1);
        delay_ticks(1000);
    }
    if (id != 0x39D) {
        reset_palette_lut();
        clear_screen(0);
        present_screen_cursor();
    }
}

/* The port's own name for the same body, kept for the callers that use it. */
void game_movie_play(int id, int frames, short sfx, unsigned char fade)
{
    sub_013ba0(id, frames, sfx, fade);
}


/* show_message_by_id 0x13D20: the story speaks through these; on a slow machine
 * the voice-over of the movie is a sound effect of the bank instead. */
void show_message_by_id(int id)
{
    static const struct {
        short id, sfx;
    } tab[24] = {
        { 0x385, 0xEF3 }, { 0x386, 0xEF4 }, { 0x387, 0xEF5 }, { 0x388, 0xEF6 },
        { 0x389, 0xEF7 }, { 0x38A, 0xEF8 }, { 0x38B, 0xEF9 }, { 0x38D, 0xEFB },
        { 0x38E, 0xEFC }, { 0x38F, 0xEFD }, { 0x390, 0xEFE }, { 0x391, 0xEFF },
        { 0x392, 0xF00 }, { 0x393, 0xF01 }, { 0x394, 0xF02 }, { 0x395, 0xF03 },
        { 0x396, 0xF04 }, { 0x397, 0xF05 }, { 0x398, 0xF06 }, { 0x399, 0xF07 },
        { 0x39A, 0xF08 }, { 0x39B, 0xF09 }, { 0x39C, 0xF0A }, { 0x39D, 0xF0B }
    };
    char voice = voice_enabled();
    short sfx = 0;
    int slow = movie_slow_machine();
    int i;

    movie_message_calls++;
    movie_last_message = id;
    if (movie_trace != NULL)
        movie_trace(id);
    if (poll_event())
        return;
    if (slow) {
        audio_enable_voice(0);
        for (i = 0; i < 24; i++) {
            if (id == tab[i].id) {
                sfx = tab[i].sfx;
                break;
            }
        }
    } else {
        audio_enable_voice(1);
    }
    if (get_draw_depth()) {
        draw_end();
        sub_013ba0(id, 0, sfx, 1);
        draw_begin();
    } else {
        sub_013ba0(id, 0, sfx, 1);
    }
    audio_enable_voice(voice);
    poll_key();
    delay_ticks(100);
}

/* The two fades the plot wraps a message in (0x13CB0 darkens the screen and
 * stops the music, 0x13CF0 brings both back).  `../src/msgshow.c:115-127`: the
 * darkening is `fade_out_palette(palette_lut, 1)` - the port had a copy of its
 * own that slept 2 ms between the 64 steps (128 ms the original does not spend)
 * and never latched `palette_black`, so the scene after it did not fade back in;
 * and the bring-back sets the arrow cursor, which the port had dropped. */
void sub_013cb0(void)
{
    music_set_sequence_volume(-2, 0, 2000);
    delay_ticks(1000);
    fade_out_palette(palette_lut, 1);
    poll_input_event();
}

void sub_013cf0(void)
{
    music_set_sequence_volume(-2, 0x7F, 1000);
    delay_ticks(1000);
    set_cursor_arrow();
    poll_input_event();
}

/* --- ../src/dlgclip.c: the dialogue's talking heads --------------------- */
/* `dialog_clip_current` is the dialogue's own variable (game_dialog.h), exactly
 * as the original keeps it in dlgclip.c. */

int dialog_clip_play(int clip)
{
    int stopped = 0;

    /* ../src/dlgclip.c:131-132: a nested conversation plays no clip - and must
     * not try, because `dialog_clip_frame` answers 1 there without a frame, so
     * the loop below would spin until a key */
    if (dialog_nested)
        return 0;
    if (clip == 0)
        return stopped;
    dialog_clip_open(clip);
    /* once through the clip: the end of its stream makes the frame count 0
     * (`movie_end_of_stream`), as `../src/dlgclip.c:136-141` expects */
    while (dialog_clip_frame()) {
        if (poll_event()) {
            stopped = 1;
            break;
        }
    }
    dialog_clip_close();
    poll_input_event();
    return stopped;
}

int dialog_clip_open(int clip)
{
    game_crumb("dialog clip %d", clip);
    if (!dialog_nested && clip != dialog_clip_current) {      /* ../src/dlgclip.c:149 */
        if (game_movie_open_asset(clip))
            dialog_clip_current = clip;
        else
            dialog_clip_current = 0;
    }
    return dialog_clip_current;
}

void dialog_clip_reopen(void)
{
    if (!dialog_nested && dialog_clip_current != 0) {          /* ../src/dlgclip.c:159 */
        game_movie_close();
        if (!game_movie_open_asset(dialog_clip_current))
            dialog_clip_current = 0;
    }
}

/* ../src/dlgclip.c: what a slot wants drawn around the clip's frame - the race's
 * own picture under it, the panel over it.  Both are optional. */
static void (*dialog_clip_before)(void);
static void (*dialog_clip_after)(void);

void dialog_clip_set_after(void (*fn)(void))
{
    dialog_clip_after = fn;
}

void dialog_clip_set_before(void (*fn)(void))
{
    dialog_clip_before = fn;
}

char dialog_clip_frame(void)
{
    if (dialog_nested)
        return 1;
    if (dialog_clip_current != 0) {
        draw_begin();
        if (dialog_clip_before != NULL)
            dialog_clip_before();
        if (!game_movie_render_frame()) {
            draw_end();
            return 0;
        }
        game_movie_show_frame();
        /* ../src/dlgclip.c:176-191: the clip syncs at 60 Hz and *then* waits
         * one frame of the header's rate (`q_movie_sync_frame(0x3C, 0)` and
         * `q_movie_wait_ticks(q_header[0x10])`).  The port synced at the
         * header's rate and waited the same again - two waits per frame,
         * half the original's speed. */
        game_movie_sync(0x3C);
        /* PORT-ONLY: give the dialogue screen its palette back after the frame.
         *
         * A dialogue clip is a `.Q` whose palette chunk pushes the first **0xF8**
         * entries into `palette_lut` (`game_movie_show_frame`, the port's
         * `q_movie_restore_palette`; the original's `q_palette` *is*
         * `palette_lut`, `../src/mainpath.c:65`).  For the talking heads those
         * 0xF8 entries are black in **0..0x2F** (48 of 48 black in STAR195/198/
         * 202/208/210/213) while the dialogue's frame picture owns exactly those
         * entries - `dialog_palette_save` copies 0x90 bytes of STAR800#0 - so the
         * first frame of the animation blacked the whole screen except the head
         * (the Daktaklakpak's clip flooded it blue instead of black).
         *
         * The original only programs the DAC when something asks it to, and
         * `dialog_palette_commit` (above all the pose change's, `../src/dlgeng.c:
         * 233-235`, and the answer list's) is what asks next; here the LUT *is*
         * the presented palette on every frame, so the restore has to be
         * explicit.  `dialog_palette_commit` is the original's own call for it. */
        dialog_palette_commit();
        if (dialog_clip_after != NULL)
            dialog_clip_after();
        draw_end();
        game_movie_wait(game_movie_fps());
    }
    return game_movie_frame_no() > 0 ? 1 : 0;
}

void dialog_clip_close(void)
{
    game_movie_close();
    dialog_clip_current = 0;
}

