/* The `.Q` player of `../src/qmovie.c` (SC3.EXE 0x602A0-0x616D3), the story's
 * message movies (`../src/msgshow.c`) and the dialogue's talking-head clips
 * (`../src/dlgclip.c`'s `dialog_clip_*`).
 *
 * The port holds the whole file in memory (at most 10 MB for the biggest movie)
 * instead of the original's 32 KB block buffer, so the chunk walk is a buffer
 * scan with no `seek_handle`/`read_handle` and none of the `q_in_memory`
 * branching.  Everything else is the original's: one frame per call of
 * `game_movie_render_frame`, op 9 decoded but never shown (it is the base the
 * following frames are deltas over), the pattern chunk accumulating, the
 * soundtrack chunks feeding the voice stream, and the end of the stream looping
 * back to the header's loop offset.
 */
#ifndef SC3_GAME_MOVIE_H
#define SC3_GAME_MOVIE_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_qvideo.h"

struct sc3_data;

/* The cell-offset table the decoder's relative copies read (0xDD25C).  The
 * driver binds it once, from the player's own SC3.EXE. */
void game_movie_bind_image(const struct sc3_data *exe_image);

/* q_movie_init: where on the 640x480 screen the frames are drawn. */
void game_movie_set_viewport(int x, int y);
/* ../src/qmovie.c's own name for it, which the dialogue and the story call. */
void set_viewport(short x, short y);
int  game_movie_viewport_x(void);
int  game_movie_viewport_y(void);

/* q_movie_open: everything from a path, or an asset of kind 4 (`STARnnn.Q`).
 * Returns 1 on success. */
int  game_movie_open_path(const char *path);
int  game_movie_open_asset(int id);
void game_movie_close(void);                    /* q_movie_close */
void game_movie_shutdown(void);

/* q_movie_render_frame: walks the chunk stream until a *shown* frame is
 * decoded.  Returns 1 when one is (it is already in the movie's surface), 0 at
 * the end of the stream - which, as in the original, rewinds to the loop point
 * and makes `game_movie_frame_no` 0, so the next call plays the movie again. */
int  game_movie_render_frame(void);
int  game_movie_frame_no(void);
int  game_movie_frames_shown(void);
int  game_movie_width(void);                    /* pixels */
int  game_movie_height(void);
int  game_movie_fps(void);
const uint8_t *game_movie_pixels(void);         /* width x height, stride 640 */
const uint8_t *game_movie_palette(void);        /* 768 bytes, 6-bit */

/* q_frame_commit + the viewport: the decoded frame goes to the screen (a blit
 * into `screen_surface` at the viewport) and the palette into `palette_lut`,
 * which is what the backend presents. */
void game_movie_show_frame(void);

/* q_movie_sync_frame / q_movie_wait_ticks.  The original busy-waits on the
 * 100 Hz tick and estimates its own lag; the port paces with the platform's
 * clock and sleep, which is the same thing without burning a core.  The clock
 * must be the *wall* clock (the platform's ticks), not the game's - the game
 * clock only moves when the pump polls, and a sync that measures it burns its
 * whole guard (that was the "intro plays at 1 fps" bug). */
void game_movie_set_clock(uint32_t (*ticks_fn)(void), void (*sleep_fn)(uint32_t));
/* PORT-ONLY: the pair a test swaps for a fake (and puts back afterwards). */
void game_movie_get_clock(uint32_t (**ticks_fn)(void), void (**sleep_fn)(uint32_t));
void game_movie_sync(int fps);
/* PORT-ONLY: the two flags `game_movie_sync` reads (LEGEND.INI's AUDIOLAG and
 * "this clip has a voice"), so a test can drive the three arms of
 * `../src/qmovie.c:585-597` without a movie and a sound card. */
void game_movie_set_audio_sync(int on);
void game_movie_set_voice(int on);
void game_movie_wait(int fps);

/* ../src/msgshow.c: play movie ID to its end (or to FRAMES frames) with sound
 * SFX, and the story's message movies with their voice. */
void game_movie_play(int id, int frames, short sfx, unsigned char fade);
/* the original's name for the same body (0x13BA0), which `show_message_by_id`
 * and the port's own calls use */
void sub_013ba0(int id, int frames, short sfx, unsigned char fade);
/* ../src/msgshow.c:40 - the machine's speed from LEGEND.INI's PRELOAD key, else
 * measured from ten frames of asset 0x38D; a slow machine plays the message
 * movie's voice as a sound effect instead */
void detect_performance_mode(void);
void show_message_by_id(int id);
/* The message movies, recorded for the tests: every call is reported, whether
 * or not its .Q file is next to the game. */
void game_movie_set_trace(void (*fn)(int id));
int  game_movie_last_message(void);
int  game_movie_message_calls(void);
void game_movie_reset(void);
void sub_013cb0(void);
void sub_013cf0(void);

/* ../src/dlgclip.c: the dialogue's clips - a talking head played over the
 * portrait, one frame per call. */
int  dialog_clip_play(int clip);
int  dialog_clip_open(int clip);
void dialog_clip_reopen(void);
/* the two hooks a slot installs around the clip's frame (../src/dlgclip.c) */
void dialog_clip_set_after(void (*fn)(void));
void dialog_clip_set_before(void (*fn)(void));
char dialog_clip_frame(void);
void dialog_clip_close(void);

/* ../src/qmovie.c: the two DAC writes of a frame's fade */
void game_movie_blank_palette(void);
void game_movie_restore_palette(void);

#endif /* SC3_GAME_MOVIE_H */
