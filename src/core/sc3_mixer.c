/* The mixer: 8 voices of the game's 8/16-bit mono PCM into s16 output.
 *
 * See sc3_mixer.h for the contract and portable_docs/AUDIO-SOURCES.md for why
 * the arithmetic is ours and the API shape is the original's.
 *
 * One voice is one AIL "sample handle": the game allocates it, points it at a
 * block of PCM, sets volume/pan/rate/loop count, registers an EOS callback and
 * starts it.  The bank's records are 8-bit unsigned or 16-bit signed, mono,
 * 22050 Hz; a voice's own rate is resampled to the device rate by a 16.16 read
 * position (nearest neighbour - see the header).
 */
#include "sc3/sc3_mixer.h"

#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif

/* --- the audio lock -------------------------------------------------------
 * PORT-ONLY.  A backend that renders on its own thread (the Win32 and SDL3 ones
 * do since the spoken lines stuttered: the main thread fed the device from
 * `poll`, and every wait of the game that did not poll - a clip frame's sleep, a
 * file read - starved it) calls `sc3_mixer_render` there, while the game changes
 * the voices from the main thread.  One recursive lock serialises the two: every
 * public function takes it, the render holds it for the whole block (so a pull
 * callback runs under it), and the game's own audio layer takes it around the
 * state it shares with a pull callback (game_audio_ail.c). */
#if defined(_WIN32)
static CRITICAL_SECTION mix_cs;
static INIT_ONCE mix_cs_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK mix_cs_init(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    (void)once;
    (void)param;
    (void)ctx;
    InitializeCriticalSection(&mix_cs);
    return TRUE;
}

void sc3_mixer_lock(void)
{
    InitOnceExecuteOnce(&mix_cs_once, mix_cs_init, NULL, NULL);
    EnterCriticalSection(&mix_cs);
}

void sc3_mixer_unlock(void)
{
    LeaveCriticalSection(&mix_cs);
}
#else
static pthread_mutex_t mix_mutex;
static pthread_once_t mix_mutex_once = PTHREAD_ONCE_INIT;

static void mix_mutex_init(void)
{
    pthread_mutexattr_t a;

    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mix_mutex, &a);
    pthread_mutexattr_destroy(&a);
}

void sc3_mixer_lock(void)
{
    pthread_once(&mix_mutex_once, mix_mutex_init);
    pthread_mutex_lock(&mix_mutex);
}

void sc3_mixer_unlock(void)
{
    pthread_mutex_unlock(&mix_mutex);
}
#endif

typedef struct sc3_mix_voice {
    const uint8_t *data;        /* mono samples: u8 or s16 little endian     */
    uint32_t  frames;           /* how many sample frames `data` holds       */
    /* 16.16 fixed point, but 64 bits wide: the voice record of STAR001.VOC is
     * up to 28 s (617 388 frames), and `frames << 16` does not fit in 32. */
    uint64_t  pos;              /* read position inside `data`               */
    uint32_t  step;             /* 16.16 source frames per output frame      */
    int32_t   remaining;        /* plays left; <0 = endless (loop_count 0)   */
    int32_t   volume;           /* 0..127                                    */
    int32_t   pan;              /* 0..127, 64 = centre                       */
    int       bits;             /* 8 or 16                                   */
    int       active;
    int       streaming;
    sc3_mixer_pull_fn pull;
    void     *pull_user;
    sc3_mixer_eos_fn eos;
    void     *eos_user;
    int       eos_pending;      /* set by the mix loop, fired after it       */
    uint32_t  gen;              /* the allocation this voice belongs to      */
} sc3_mix_voice;

/* An end-of-sample the render found, waiting for `sc3_mixer_dispatch`. */
typedef struct sc3_mix_eos {
    sc3_mixer_eos_fn fn;
    void            *user;
} sc3_mix_eos;

#define SC3_MIX_EOS_QUEUE 32

static struct {
    int          open;
    int32_t      rate;
    int32_t      channels;
    int32_t      rendered;
    int          threaded;      /* a backend thread renders: defer the EOS   */
    uint32_t     gen;           /* the last generation handed out            */
    sc3_mix_voice voice[SC3_MIXER_VOICES];
    sc3_mix_eos  eos_queue[SC3_MIX_EOS_QUEUE];
    int          eos_count;
} mix;

/* A voice handle is the slot (1..SC3_MIXER_VOICES) plus 16 times the slot's
 * allocation number.  With the end of a voice reported later than the voice
 * stopped (a render on another thread), a handle the game still holds may name a
 * slot that has been given to a new sound since; the generation makes such a
 * handle stale instead of letting it stop or re-tune the new sound. */
#define SC3_MIX_HANDLE(slot, gen) ((int)((slot) + 1 + (int)(((gen) & 0x3FFFFFu) << 4)))

static uint32_t step_for(int32_t src_rate)
{
    if (src_rate <= 0 || mix.rate <= 0)
        return 65536;                       /* no resampling: 1:1 */
    return (uint32_t)(((int64_t)src_rate << 16) / mix.rate);
}

int sc3_mixer_open(int32_t rate, int32_t channels)
{
    int threaded;

    uint32_t gen;

    sc3_mixer_lock();
    threaded = mix.threaded;
    gen = mix.gen;
    memset(&mix, 0, sizeof(mix));
    mix.threaded = threaded;            /* the backend's, not the mixer's state */
    mix.gen = gen;                      /* old handles stay stale            */
    mix.rate = rate > 0 ? rate : SC3_MIXER_RATE;
    mix.channels = (channels == 2) ? 2 : 1;
    mix.open = 1;
    sc3_mixer_unlock();
    return 0;
}

void sc3_mixer_close(void)
{
    int threaded;

    uint32_t gen;

    sc3_mixer_lock();
    threaded = mix.threaded;
    gen = mix.gen;
    memset(&mix, 0, sizeof(mix));
    mix.threaded = threaded;
    mix.gen = gen;
    sc3_mixer_unlock();
}

void sc3_mixer_set_threaded(int on)
{
    sc3_mixer_lock();
    mix.threaded = on ? 1 : 0;
    sc3_mixer_unlock();
    if (!on)
        sc3_mixer_dispatch();
}

/* Fires the end-of-sample callbacks the render queued, outside the lock and on
 * the caller's thread - the game's `sample_eos_callback` frees its slot there,
 * and it must not run on the audio thread. */
void sc3_mixer_dispatch(void)
{
    sc3_mix_eos q[SC3_MIX_EOS_QUEUE];
    int n, i;

    sc3_mixer_lock();
    n = mix.eos_count;
    if (n > 0)
        memcpy(q, mix.eos_queue, (size_t)n * sizeof(q[0]));
    mix.eos_count = 0;
    sc3_mixer_unlock();
    for (i = 0; i < n; i++)
        if (q[i].fn != NULL)
            q[i].fn(q[i].user);
}

int sc3_mixer_is_open(void)
{
    return mix.open;
}

int32_t sc3_mixer_rate(void)
{
    return mix.rate;
}

int32_t sc3_mixer_channels(void)
{
    return mix.channels;
}

static sc3_mix_voice *voice_at(int v)
{
    int slot;
    sc3_mix_voice *vo;

    if (v < 1)
        return NULL;
    slot = (v & 15) - 1;
    if (slot < 0 || slot >= SC3_MIXER_VOICES)
        return NULL;
    vo = &mix.voice[slot];
    if (vo->gen != ((uint32_t)v >> 4))
        return NULL;                    /* a handle of an earlier sound */
    return vo;
}

static int voice_handle(const sc3_mix_voice *v)
{
    return SC3_MIX_HANDLE((int)(v - mix.voice), v->gen);
}

static sc3_mix_voice *voice_alloc(void)
{
    int i;

    for (i = 0; i < SC3_MIXER_VOICES; i++) {
        if (!mix.voice[i].active) {
            memset(&mix.voice[i], 0, sizeof(mix.voice[i]));
            mix.gen = (mix.gen + 1) & 0x3FFFFFu;
            if (mix.gen == 0)
                mix.gen = 1;
            mix.voice[i].gen = mix.gen;
            mix.voice[i].active = 1;
            mix.voice[i].volume = 0x7F;
            mix.voice[i].pan = 64;
            mix.voice[i].step = 65536;
            mix.voice[i].remaining = 1;
            return &mix.voice[i];
        }
    }
    return NULL;
}

int sc3_mixer_play(const void *pcm, uint32_t frames, int bits, int32_t rate,
                   int volume, int pan, int loops, sc3_mixer_eos_fn eos, void *user)
{
    sc3_mix_voice *v;
    int h;

    if (pcm == NULL || frames == 0)
        return 0;
    sc3_mixer_lock();
    v = voice_alloc();
    if (v == NULL) {
        sc3_mixer_unlock();
        return 0;
    }
    v->data = (const uint8_t *)pcm;
    v->frames = frames;
    v->bits = (bits == 16) ? 16 : 8;
    v->step = step_for(rate);
    v->volume = SC3_CLAMP(volume, 0, 0x7F);
    v->pan = SC3_CLAMP(pan, 0, 0x7F);
    /* `play_sfx(n, loops, eos)` passes the AIL loop count straight through:
     * 0 is "for ever" (game_system.c plays 0xF13 that way and stops it with
     * sfx_stop), 1 is "once". */
    v->remaining = (loops == 0) ? -1 : (loops > 0 ? loops : 1);
    v->eos = eos;
    v->eos_user = user;
    h = voice_handle(v);
    sc3_mixer_unlock();
    return h;
}

int sc3_mixer_play_pull(sc3_mixer_pull_fn pull, void *pull_user, int bits, int32_t rate,
                        int volume, int pan, sc3_mixer_eos_fn eos, void *eos_user)
{
    sc3_mix_voice *v;
    int h;

    if (pull == NULL)
        return 0;
    sc3_mixer_lock();
    v = voice_alloc();
    if (v == NULL) {
        sc3_mixer_unlock();
        return 0;
    }
    v->streaming = 1;
    v->pull = pull;
    v->pull_user = pull_user;
    v->bits = (bits == 16) ? 16 : 8;
    v->step = step_for(rate);
    v->volume = SC3_CLAMP(volume, 0, 0x7F);
    v->pan = SC3_CLAMP(pan, 0, 0x7F);
    v->remaining = 1;
    v->eos = eos;
    v->eos_user = eos_user;
    /* The first chunk: a streaming voice with nothing queued yet is silent
     * until the source can answer, which is exactly what a double-buffered
     * AIL sample does. */
    h = voice_handle(v);
    sc3_mixer_unlock();
    return h;
}

void sc3_mixer_stop(int voice)
{
    sc3_mix_voice *v;

    if (voice <= 0) {
        sc3_mixer_stop_all();
        return;
    }
    sc3_mixer_lock();
    v = voice_at(voice);
    if (v != NULL) {
        v->active = 0;
        v->eos_pending = 0;
    }
    sc3_mixer_unlock();
}

void sc3_mixer_stop_all(void)
{
    int i;

    sc3_mixer_lock();
    for (i = 0; i < SC3_MIXER_VOICES; i++) {
        mix.voice[i].active = 0;
        mix.voice[i].eos_pending = 0;
    }
    sc3_mixer_unlock();
}

int sc3_mixer_playing(int voice)
{
    sc3_mix_voice *v;
    int on;

    sc3_mixer_lock();
    v = voice_at(voice);
    on = v != NULL && v->active;
    sc3_mixer_unlock();
    return on;
}

int sc3_mixer_active(void)
{
    int i;
    int n = 0;

    sc3_mixer_lock();
    for (i = 0; i < SC3_MIXER_VOICES; i++)
        n += mix.voice[i].active ? 1 : 0;
    sc3_mixer_unlock();
    return n;
}

void sc3_mixer_set_volume(int voice, int volume)
{
    sc3_mix_voice *v;

    sc3_mixer_lock();
    v = voice_at(voice);
    if (v != NULL)
        v->volume = SC3_CLAMP(volume, 0, 0x7F);
    sc3_mixer_unlock();
}

int sc3_mixer_volume(int voice)
{
    sc3_mix_voice *v;
    int vol;

    sc3_mixer_lock();
    v = voice_at(voice);
    vol = v ? v->volume : 0;
    sc3_mixer_unlock();
    return vol;
}

void sc3_mixer_set_pan(int voice, int pan)
{
    sc3_mix_voice *v;

    sc3_mixer_lock();
    v = voice_at(voice);
    if (v != NULL)
        v->pan = SC3_CLAMP(pan, 0, 0x7F);
    sc3_mixer_unlock();
}

void sc3_mixer_set_rate(int voice, int32_t rate)
{
    sc3_mix_voice *v;

    sc3_mixer_lock();
    v = voice_at(voice);
    if (v != NULL)
        v->step = step_for(rate);
    sc3_mixer_unlock();
}

/* One source sample as a signed 16-bit value.  8-bit records are unsigned in
 * the bank (0x80 is silence), 16-bit ones are signed little endian - read byte
 * by byte so that no alignment is assumed of a pointer into a bank record. */
static int32_t voice_sample(const sc3_mix_voice *v, uint32_t frame)
{
    if (v->bits == 16) {
        const uint8_t *p = v->data + (size_t)frame * 2u;

        return (int32_t)(int16_t)(uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
    }
    return ((int32_t)v->data[frame] - 128) << 8;
}

/* Moves a voice that ran out of data to its next play, or ends it.  Returns 1
 * when there is something to mix afterwards. */
static int voice_advance(sc3_mix_voice *v)
{
    uint64_t end = (uint64_t)v->frames << 16;

    if (v->streaming) {
        const void *pcm = NULL;
        uint32_t frames = 0;
        int bits = v->bits;

        if (v->pull == NULL || !v->pull(v->pull_user, &pcm, &frames, &bits) || pcm == NULL
                || frames == 0) {
            v->active = 0;
            v->eos_pending = 1;
            return 0;
        }
        v->data = (const uint8_t *)pcm;
        v->frames = frames;
        v->bits = (bits == 16) ? 16 : 8;
        v->pos = 0;
        return 1;
    }
    if (v->remaining < 0) {                 /* endless (loop_count 0) */
        v->pos = 0;
        return 1;
    }
    if (v->remaining > 1) {
        v->remaining--;
        v->pos = 0;
        return 1;
    }
    v->active = 0;
    v->eos_pending = 1;
    SC3_UNUSED(end);
    return 0;
}

void sc3_mixer_render(int16_t *dst, int32_t frames)
{
    int32_t i;
    int v;
    int stereo = (mix.channels == 2);
    int threaded;

    if (frames <= 0)
        return;
    sc3_mixer_lock();
    if (!mix.open) {
        sc3_mixer_unlock();
        if (dst != NULL)
            memset(dst, 0, (size_t)frames * (size_t)(stereo ? 2 : 1) * sizeof(int16_t));
        return;
    }

    for (i = 0; i < frames; i++) {
        int32_t acc_l = 0;
        int32_t acc_r = 0;

        for (v = 0; v < SC3_MIXER_VOICES; v++) {
            sc3_mix_voice *vo = &mix.voice[v];
            int32_t s;
            int32_t gain_l;
            int32_t gain_r;

            if (!vo->active)
                continue;
            if (vo->pos >= ((uint64_t)vo->frames << 16)) {
                if (!voice_advance(vo))
                    continue;
            }
            s = voice_sample(vo, (uint32_t)(vo->pos >> 16));
            /* Linear volume and pan in 0..127, in Q14 so that the product
             * fits a 32-bit int: gain = vol * (127 - pan) / 127. */
            gain_l = (vo->volume * (0x7F - vo->pan) * 16384) / (0x7F * 0x7F);
            gain_r = (vo->volume * vo->pan * 16384) / (0x7F * 0x7F);
            acc_l += (s * gain_l) >> 14;
            acc_r += (s * gain_r) >> 14;
            vo->pos += vo->step;
        }

        if (dst != NULL) {
            int32_t l = stereo ? acc_l : (acc_l + acc_r) / 2;
            int32_t r = stereo ? acc_r : l;

            *dst++ = (int16_t)SC3_CLAMP(l, -32768, 32767);
            if (stereo)
                *dst++ = (int16_t)SC3_CLAMP(r, -32768, 32767);
        }
    }

    mix.rendered += frames;

    /* End-of-sample callbacks fire after the block, so an implementation may
     * start the next sound from one (the game's `sample_eos_callback` only
     * frees the slot).  They are queued here and fired by `sc3_mixer_dispatch`
     * - at once when the render runs on the game's thread, from the backend's
     * `poll` when it runs on the audio thread. */
    for (v = 0; v < SC3_MIXER_VOICES; v++) {
        sc3_mix_voice *vo = &mix.voice[v];

        if (vo->eos_pending) {
            vo->eos_pending = 0;
            if (vo->eos != NULL && mix.eos_count < SC3_MIX_EOS_QUEUE) {
                mix.eos_queue[mix.eos_count].fn = vo->eos;
                mix.eos_queue[mix.eos_count].user = vo->eos_user;
                mix.eos_count++;
            }
            vo->eos = NULL;
        }
    }
    threaded = mix.threaded;
    sc3_mixer_unlock();
    if (!threaded)
        sc3_mixer_dispatch();
}

void sc3_mixer_pump(int32_t frames)
{
    sc3_mixer_render(NULL, frames);
    sc3_mixer_dispatch();
}

int32_t sc3_mixer_rendered(void)
{
    int32_t n;

    sc3_mixer_lock();
    n = mix.rendered;
    sc3_mixer_unlock();
    return n;
}
