/* The music: the game's XMIDI through the game's own FM driver, in real time.
 *
 * PORT-ONLY glue around three pieces (portable_docs/AUDIO-SOURCES.md, "the
 * music"):
 *
 *   game_music_seq.c   SC3.EXE's AIL 3 XMIDI sequencer, translated;
 *   game_music_mdi.c   the retail `.MDI` driver named by MDI.INI, run by the
 *                      real-mode interpreter (sc3/sc3_x86rm.h);
 *   Nuked-OPL3         the chip (src/third_party/nuked_opl3, LGPL-2.1+).
 *
 * The service runs at 120 Hz of the *mixer's* sample clock: the engine is a
 * pull voice of sc3_mixer, and while it produces samples it runs the
 * sequencer's timer callback every 49716/120 chip samples.  The chip runs at
 * its native 49 716 Hz and a windowed-sinc filter brings it down to the
 * mixer's rate (mono).  In a headless run (`render` = 0) the sequencer and the
 * driver still run on the same clock, the chip does not.
 *
 * Threading: the pull callback runs under the mixer lock (on the backend's
 * audio thread when it has one); every function here takes that lock.  A CC
 * 119 trigger found by the service is queued and delivered by `music_poll` -
 * which every function below calls after it has dropped the lock - on the
 * game's thread.
 */
#ifndef GAME_MUSIC_H
#define GAME_MUSIC_H

#include "sc3/sc3_types.h"

#define MUSIC_HANDLES  8                /* AIL_set_preference(0xC, 8)          */
#define MUSIC_OPL_RATE 49716            /* the chip's own rate                  */

/* AILTRIGGERCB: (sequence handle, channel 0..15, controller value) */
typedef void (*music_trigger_fn)(int seq, int channel, int value);
/* the register log (tests, `--music-regs`): one line per event, no newline */
typedef void (*music_log_fn)(void *user, const char *line);

/* Loads and installs the driver of `game_dir` (MDI.INI).  `render` 0: no
 * chip (a headless run).  0, or -1 with `err` set. */
int  music_engine_open(const char *game_dir, int render, char *err, size_t errcap);
/* The same with the driver file named (NULL: MDI.INI's) - the tests pin one. */
int  music_engine_open_driver(const char *game_dir, const char *driver, int render, char *err,
                              size_t errcap);
void music_engine_close(void);
int  music_engine_is_open(void);
const char *music_engine_driver(void);   /* "SBLASTER.MDI", or "" */

/* --- the AIL sequence surface: handles 1..MUSIC_HANDLES -------------------- */
int  music_seq_allocate(void);
int  music_seq_init(int h, const void *data, int track);    /* 1, 0 or -1 */
int  music_seq_set_loop_count(int h, int count);
int  music_seq_start(int h);
int  music_seq_stop(int h);
int  music_seq_release(int h);
int  music_seq_status(int h);           /* 1 free, 2 done, 4 playing, 8 stopped */
int  music_seq_set_volume(int h, int volume, int ms);
int  music_set_master_volume(int volume);
music_trigger_fn music_seq_register_trigger(int h, music_trigger_fn fn);

/* Delivers the queued CC 119 triggers (game thread). */
void music_poll(void);

/* --- tests and tools -------------------------------------------------------- */
void music_engine_set_log(music_log_fn fn, void *user);
void music_engine_tick(void);           /* one service by hand (no samples)     */
uint32_t music_engine_ticks(void);
/* Renders `frames` mono samples at `rate` as the pull voice would. */
int  music_engine_render(int16_t *out, int frames, int32_t rate);
const char *music_engine_error(void);

/* `--music-regs SEQ OUT.txt [--seconds S] [--game-dir DIR] [--music-driver F]
 * [--music-xmi FILE] [--music-fade T:V:MS] [--music-master T:V]
 * [--music-stop T] [--music-loops N]`: the register log of one sequence, the format of
 * tools/music_ref.py. */
int  music_regs_main(int argc, char **argv);

#endif /* GAME_MUSIC_H */
