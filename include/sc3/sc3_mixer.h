/* The software mixer: 8 voices of 8-bit unsigned or 16-bit signed mono PCM,
 * mixed into signed 16-bit output at the device's rate.
 *
 * This is the port's own arithmetic.  The original's sample engine is not in
 * SC3.EXE at all - the Miles AIL 3.03 entry points there are tracing wrappers
 * around the loaded driver module (`SBLASTER.DIG`, `AIL3MDI`, ...), see
 * portable_docs/AUDIO-SOURCES.md - so what is reconstructed is the *game's use*
 * of AIL (play, stop, loop count, EOS, status, volume) and not the waveform.
 * Concretely: nearest-neighbour resampling, a linear volume and pan law, and a
 * clamp at the end of the sum.
 *
 * Threading: single-threaded by design.  The backend calls `sc3_mixer_render`
 * from whatever it owns (in this port: from `poll`, on the game's own thread),
 * and the game submits voices from that same thread - so no lock is needed and
 * none is taken.  If a backend ever grows a real audio thread, the render side
 * is the single consumer and the submit side must gain a queue first.
 */
#ifndef SC3_MIXER_H
#define SC3_MIXER_H

#include "sc3_types.h"

#define SC3_MIXER_VOICES 8
#define SC3_MIXER_RATE   22050          /* what every record of the bank carries */

/* Called when a voice reaches the end of its sample (the `EOS` callback of
 * AIL_register_EOS_callback).  It runs from `sc3_mixer_render`, after the mix
 * of the current block, so it may call back into the mixer. */
typedef void (*sc3_mixer_eos_fn)(void *user);

/* A streaming source: hand over the next chunk and return 1, or return 0 when
 * there is nothing left. */
typedef int (*sc3_mixer_pull_fn)(void *user, const void **pcm, uint32_t *frames, int *bits);

int     sc3_mixer_open(int32_t rate, int32_t channels);
void    sc3_mixer_close(void);
int     sc3_mixer_is_open(void);
int32_t sc3_mixer_rate(void);
int32_t sc3_mixer_channels(void);

/* Starts one sample and returns its voice (1..SC3_MIXER_VOICES), or 0 when
 * every voice is busy.  `loops`: 0 = forever, 1 = once, N = N times.
 * `bits`: 8 (unsigned) or 16 (signed little-endian).  `rate` is the sample's
 * own rate; the mixer resamples to the device's.  `volume` and `pan` are the
 * game's 0..127 (pan 64 = centre). */
int  sc3_mixer_play(const void *pcm, uint32_t frames, int bits, int32_t rate,
                    int volume, int pan, int loops, sc3_mixer_eos_fn eos, void *user);

/* The streaming variant: the chunk is pulled when the voice needs more. */
int  sc3_mixer_play_pull(sc3_mixer_pull_fn pull, void *pull_user, int bits, int32_t rate,
                         int volume, int pan, sc3_mixer_eos_fn eos, void *eos_user);

void sc3_mixer_stop(int voice);              /* 0 or -1 stops every voice  */
void sc3_mixer_stop_all(void);
int  sc3_mixer_playing(int voice);           /* 1 while it plays          */
int  sc3_mixer_active(void);                 /* number of playing voices  */

void sc3_mixer_set_volume(int voice, int volume);
int  sc3_mixer_volume(int voice);
void sc3_mixer_set_pan(int voice, int pan);
void sc3_mixer_set_rate(int voice, int32_t rate);

/* Mixes `frames` interleaved frames into dst.  With dst == NULL the voices are
 * still advanced (and their EOS callbacks still fire) - that is what a headless
 * run needs. */
void sc3_mixer_render(int16_t *dst, int32_t frames);
void sc3_mixer_pump(int32_t frames);

/* Frames rendered since `sc3_mixer_open` (the self test's "it really ran"). */
int32_t sc3_mixer_rendered(void);

/* PORT-ONLY: the render may run on a backend's audio thread.
 *
 * `sc3_mixer_lock`/`unlock` - one recursive lock.  Every function above takes
 * it; `sc3_mixer_render` holds it for the whole block, so a pull callback runs
 * under it.  Code that shares state with a pull callback (the AIL stream
 * buffers, the music producer) takes it around that state.
 *
 * `sc3_mixer_set_threaded(1)` - a backend says its render runs on another
 * thread: the end-of-sample callbacks are then queued instead of fired from the
 * render, and `sc3_mixer_dispatch` (which the backend calls from `poll`, on the
 * game's thread) fires them.  Without it (headless, the tests) the render fires
 * them itself, as before.
 *
 * Voice handles carry a generation: a handle of a sound that has ended and whose
 * slot was reused is stale, and every call with it is a no-op. */
void sc3_mixer_lock(void);
void sc3_mixer_unlock(void);
void sc3_mixer_set_threaded(int on);
void sc3_mixer_dispatch(void);

#endif /* SC3_MIXER_H */
