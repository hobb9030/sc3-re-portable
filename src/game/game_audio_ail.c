/* The AIL 3.5 surface over the mixer: see game_audio_ail.h.
 *
 * The shape of every function here is the original's (the ported `snd*.c` files
 * call exactly these); what it forwards to is sc3_mixer.c instead of a loaded
 * `AIL3DIG` module.  The sequences forward to the music engine
 * (game_music.c): the original's XMIDI sequencer through the game's own MDI
 * driver.
 */
#include "game_audio_ail.h"
#include "game_music.h"

#include "sc3/sc3_mixer.h"

#include <stdlib.h>
#include <string.h>

typedef struct ail_sample {
    int      used;
    const uint8_t *pcm;         /* payload: after the record's RIFF header   */
    uint32_t frames;
    int      bits;
    int32_t  rate;
    int      volume;
    int      pan;
    int      loops;
    ail_eos_fn eos;
    int      voice;             /* the mixer voice while it plays, 0 = none  */
    int      streaming;         /* the double-buffered voice path            */
    uint8_t  buf[AIL_STREAM_SLOTS][AIL_STREAM_BUFFER];
    int      buf_len[AIL_STREAM_SLOTS];
    int      buf_state[AIL_STREAM_SLOTS];   /* 0 empty, 1 filled, 2 playing  */
    unsigned buf_seq[AIL_STREAM_SLOTS];     /* load order: played oldest first */
    unsigned load_seq;
    int      depth;             /* buffers in use: 2 (AIL's), up to SLOTS    */
    unsigned play_id;           /* which start an end-of-sample belongs to   */
} ail_sample;

/* The mixer's user pointer of an end-of-sample: the handle and the start it
 * belongs to.  The end of a sound reaches the game later than it happened (the
 * render runs on the audio thread, `sc3_mixer_dispatch` fires it from `poll`),
 * and by then the handle may have been released and given to a new sample: an
 * end that is not this start's is ignored. */
#define AIL_EOS_USER(h, id) ((void *)(intptr_t)((int)(((id) & 0xFFFFFFu) << 8) | (h)))

typedef struct ail_seq {
    int      used;
    const void *data;
    void   (*trigger)(int seq);
} ail_seq;

static ail_sample samples[AIL_SAMPLE_HANDLES];
static unsigned ail_play_counter;
static ail_seq sequences[AIL_SEQUENCE_HANDLES];
static int master_volume = 0x7F;

static ail_sample *sample_at(int h)
{
    if (h < 1 || h > AIL_SAMPLE_HANDLES)
        return NULL;
    return samples[h - 1].used ? &samples[h - 1] : NULL;
}

static ail_seq *seq_at(int s)
{
    if (s < 1 || s > AIL_SEQUENCE_HANDLES)
        return NULL;
    return sequences[s - 1].used ? &sequences[s - 1] : NULL;
}

void ail_reset(void)
{
    int i;

    sc3_mixer_lock();
    for (i = 0; i < AIL_SAMPLE_HANDLES; i++) {
        if (samples[i].used && samples[i].voice != 0)
            sc3_mixer_stop(samples[i].voice);
    }
    memset(samples, 0, sizeof(samples));
    memset(sequences, 0, sizeof(sequences));
    sc3_mixer_unlock();
}

int ail_handle_count(void)
{
    int i;
    int n = 0;

    for (i = 0; i < AIL_SAMPLE_HANDLES; i++)
        n += samples[i].used ? 1 : 0;
    return n;
}

const ail_sample_info *ail_sample_state(int h)
{
    static ail_sample_info info;

    ail_sample *s;

    sc3_mixer_lock();
    s = sample_at(h);
    memset(&info, 0, sizeof(info));
    if (s == NULL) {
        sc3_mixer_unlock();
        return &info;
    }
    info.used = 1;
    info.playing = s->voice != 0 && sc3_mixer_playing(s->voice);
    info.frames = s->frames;
    info.bits = s->bits;
    info.rate = s->rate;
    info.volume = s->volume;
    info.pan = s->pan;
    info.streaming = s->streaming;
    {
        int i;

        for (i = 0; i < AIL_STREAM_SLOTS; i++)
            info.buffers_ready += s->buf_state[i] == 1 ? 1 : 0;
    }
    sc3_mixer_unlock();
    return &info;
}

/* --- the mixer's end-of-sample ------------------------------------------- */

/* The mixer calls this (with the handle as its user pointer) when a voice runs
 * out; the game's own `sample_eos_callback(int h)` is then called exactly as
 * the original's AIL callback would have been. */
static void ail_eos(void *user)
{
    int h = (int)((intptr_t)user & 0xFF);
    unsigned id = (unsigned)(((uintptr_t)user >> 8) & 0xFFFFFFu);
    ail_sample *s;
    ail_eos_fn fn = NULL;

    /* Runs on the game's thread (`sc3_mixer_dispatch`), after the voice ended. */
    sc3_mixer_lock();
    s = sample_at(h);
    if (s != NULL && (s->play_id & 0xFFFFFFu) == id) {
        s->voice = 0;
        fn = s->eos;
    }
    sc3_mixer_unlock();
    if (fn != NULL)
        fn(h);
}

/* --- a streaming voice's buffers ----------------------------------------- */

/* The mixer asks for the next chunk.  The two buffers have three states, not
 * two: 0 = empty (refillable), 1 = filled and waiting, **2 = handed over and
 * being played**.  Marking a buffer empty at the moment it was handed over (which
 * the port used to do) let `voice_stream_refill` overwrite the chunk the mixer
 * was still reading - heard as a stuttering spoken line, and measured as 26
 * position jumps in a 929 capture with only 68.7 % of the record ever played.  A
 * chunk is released only when the mixer comes back for the next one, which it
 * does exactly when the previous chunk has run out (`voice_advance`,
 * `sc3_mixer.c:243-269`). */
static int ail_pull(void *user, const void **pcm, uint32_t *frames, int *bits)
{
    int h = (int)(intptr_t)user;
    ail_sample *s = sample_at(h);
    int i, best;

    if (s == NULL)
        return 0;
    for (i = 0; i < AIL_STREAM_SLOTS; i++)
        if (s->buf_state[i] == 2)
            s->buf_state[i] = 0;        /* played out: refillable again */
    /* the oldest filled buffer: with more than two, the load order matters */
    best = -1;
    for (i = 0; i < s->depth && i < AIL_STREAM_SLOTS; i++)
        if (s->buf_state[i] == 1 && (best < 0 || (int)(s->buf_seq[i] - s->buf_seq[best]) < 0))
            best = i;
    if (best < 0)
        return 0;
    s->buf_state[best] = 2;
    *pcm = s->buf[best];
    *frames = (uint32_t)(s->buf_len[best] / ((s->bits == 16) ? 2 : 1));
    *bits = s->bits;
    return 1;
}

/* --- the sample API ------------------------------------------------------ */

static int ail_allocate_sample_handle_body(int driver)
{
    int i;

    SC3_UNUSED(driver);
    for (i = 0; i < AIL_SAMPLE_HANDLES; i++) {
        if (!samples[i].used) {
            memset(&samples[i], 0, sizeof(samples[i]));
            samples[i].used = 1;
            samples[i].volume = 0x7F;
            samples[i].pan = 64;
            samples[i].rate = SC3_MIXER_RATE;
            samples[i].loops = 1;
            samples[i].depth = 2;
            return i + 1;
        }
    }
    return 0;
}

int AIL_allocate_sample_handle(int driver)
{
    int r;

    sc3_mixer_lock();
    r = ail_allocate_sample_handle_body(driver);
    sc3_mixer_unlock();
    return r;
}

static int ail_init_sample_body(int h)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    if (s->voice != 0) {
        sc3_mixer_stop(s->voice);
        s->voice = 0;
    }
    s->pcm = NULL;
    s->frames = 0;
    s->streaming = 0;
    memset(s->buf_len, 0, sizeof(s->buf_len));
    memset(s->buf_state, 0, sizeof(s->buf_state));
    s->load_seq = 0;
    return 1;
}

int AIL_init_sample(int h)
{
    int r;

    sc3_mixer_lock();
    r = ail_init_sample_body(h);
    sc3_mixer_unlock();
    return r;
}

/* ../src/sound.h's `struct voice_rec`: the record's RIFF header (44 bytes, the
 * last field being the data-chunk size) followed by the samples.  This is
 * `AIL_set_sample_file` - the sample type and rate come out of the header. */
static int ail_set_sample_file_body(int h, void *file, int block)
{
    ail_sample *s = sample_at(h);
    const uint8_t *riff = (const uint8_t *)file;
    int channels;
    int bits;
    int rate;
    uint32_t size;

    if (s == NULL || riff == NULL || block < 44)
        return 0;
    if (memcmp(riff, "RIFF", 4) != 0 || memcmp(riff + 8, "WAVE", 4) != 0)
        return 0;
    /* "fmt " sits at +12 (RIFF,4 size,4 WAVE,4), the audio format at +20 and the
     * samples' own chunk at +36 - the offsets of the block, not of the record. */
    if (memcmp(riff + 12, "fmt ", 4) != 0 || memcmp(riff + 36, "data", 4) != 0)
        return 0;
    channels = (int)((uint32_t)riff[22] | ((uint32_t)riff[23] << 8));
    rate = (int)((uint32_t)riff[24] | ((uint32_t)riff[25] << 8) | ((uint32_t)riff[26] << 16)
                 | ((uint32_t)riff[27] << 24));
    bits = (int)((uint32_t)riff[34] | ((uint32_t)riff[35] << 8));
    size = (uint32_t)riff[40] | ((uint32_t)riff[41] << 8) | ((uint32_t)riff[42] << 16)
           | ((uint32_t)riff[43] << 24);
    /* The bank is mono; a stereo record would need a stereo mixer path that
     * nothing in the game asks for (P2 has no such record in use). */
    if (channels != 1 || (bits != 8 && bits != 16) || size == 0)
        return 0;
    s->pcm = riff + 44;
    s->bits = bits;
    s->rate = rate;
    s->frames = (bits == 16) ? size / 2u : size;
    return 1;
}

int AIL_set_sample_file(int h, void *file, int block)
{
    int r;

    sc3_mixer_lock();
    r = ail_set_sample_file_body(h, file, block);
    sc3_mixer_unlock();
    return r;
}

/* riff_setup_sample 0x79250's call: `type` is 0 for 8-bit and 1 for 16-bit,
 * `format` is 0 (mono 8), 2 (stereo 8), 1 (mono 16) or 3 (stereo 16). */
static int ail_set_sample_type_body(int h, int type, int format)
{
    ail_sample *s = sample_at(h);

    SC3_UNUSED(type);
    if (s == NULL)
        return 0;
    s->bits = (format & 1) ? 16 : 8;
    return 1;
}

int AIL_set_sample_type(int h, int type, int format)
{
    int r;

    sc3_mixer_lock();
    r = ail_set_sample_type_body(h, type, format);
    sc3_mixer_unlock();
    return r;
}

static int ail_set_sample_volume_body(int h, int volume)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    s->volume = SC3_CLAMP(volume, 0, 0x7F);
    if (s->voice != 0)
        sc3_mixer_set_volume(s->voice, s->volume);
    return 1;
}

int AIL_set_sample_volume(int h, int volume)
{
    int r;

    sc3_mixer_lock();
    r = ail_set_sample_volume_body(h, volume);
    sc3_mixer_unlock();
    return r;
}

static int ail_set_sample_pan_body(int h, int pan)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    s->pan = SC3_CLAMP(pan, 0, 0x7F);
    if (s->voice != 0)
        sc3_mixer_set_pan(s->voice, s->pan);
    return 1;
}

int AIL_set_sample_pan(int h, int pan)
{
    int r;

    sc3_mixer_lock();
    r = ail_set_sample_pan_body(h, pan);
    sc3_mixer_unlock();
    return r;
}

static int ail_set_sample_playback_rate_body(int h, int rate)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    if (rate > 0)
        s->rate = rate;
    if (s->voice != 0 && s->streaming)
        sc3_mixer_set_rate(s->voice, s->rate);
    return 1;
}

int AIL_set_sample_playback_rate(int h, int rate)
{
    int r;

    sc3_mixer_lock();
    r = ail_set_sample_playback_rate_body(h, rate);
    sc3_mixer_unlock();
    return r;
}

static int ail_set_sample_loop_count_body(int h, int count)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    s->loops = count;
    return 1;
}

int AIL_set_sample_loop_count(int h, int count)
{
    int r;

    sc3_mixer_lock();
    r = ail_set_sample_loop_count_body(h, count);
    sc3_mixer_unlock();
    return r;
}

static int ail_register_EOS_callback_body(int h, ail_eos_fn fn)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    s->eos = fn;
    return 1;
}

int AIL_register_EOS_callback(int h, ail_eos_fn fn)
{
    int r;

    sc3_mixer_lock();
    r = ail_register_EOS_callback_body(h, fn);
    sc3_mixer_unlock();
    return r;
}

static int ail_start_sample_body(int h)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    if (s->voice != 0)
        return 1;
    s->play_id = ++ail_play_counter;    /* global: a reused handle gets a new id */
    if (s->streaming) {
        s->voice = sc3_mixer_play_pull(ail_pull, (void *)(intptr_t)h, s->bits, s->rate,
                                       s->volume, s->pan, ail_eos, AIL_EOS_USER(h, s->play_id));
    } else {
        if (s->pcm == NULL || s->frames == 0)
            return 0;
        s->voice = sc3_mixer_play(s->pcm, s->frames, s->bits, s->rate, s->volume, s->pan,
                                  s->loops, ail_eos, AIL_EOS_USER(h, s->play_id));
    }
    return s->voice != 0;
}

int AIL_start_sample(int h)
{
    int r;

    sc3_mixer_lock();
    r = ail_start_sample_body(h);
    sc3_mixer_unlock();
    return r;
}

static int ail_stop_sample_body(int h)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    if (s->voice != 0) {
        sc3_mixer_stop(s->voice);
        s->voice = 0;
    }
    return 1;
}

int AIL_stop_sample(int h)
{
    int r;

    sc3_mixer_lock();
    r = ail_stop_sample_body(h);
    sc3_mixer_unlock();
    return r;
}

static int ail_release_sample_handle_body(int h)
{
    ail_sample *s = sample_at(h);

    if (s == NULL)
        return 0;
    AIL_stop_sample(h);
    memset(s, 0, sizeof(*s));
    return 1;
}

int AIL_release_sample_handle(int h)
{
    int r;

    sc3_mixer_lock();
    r = ail_release_sample_handle_body(h);
    sc3_mixer_unlock();
    return r;
}

static int ail_sample_status_body(int h)
{
    ail_sample *s = sample_at(h);

    if (s == NULL || s->voice == 0)
        return 0;
    return sc3_mixer_playing(s->voice) ? AIL_STATUS_PLAYING : 0;
}

int AIL_sample_status(int h)
{
    int r;

    sc3_mixer_lock();
    r = ail_sample_status_body(h);
    sc3_mixer_unlock();
    return r;
}

static int ail_sample_buffer_ready_body(int h)
{
    ail_sample *s = sample_at(h);
    int i;

    if (s == NULL)
        return -1;
    for (i = 0; i < s->depth && i < AIL_STREAM_SLOTS; i++)
        if (s->buf_state[i] == 0)
            return i;
    return -1;
}

int AIL_sample_buffer_ready(int h)
{
    int r;

    sc3_mixer_lock();
    r = ail_sample_buffer_ready_body(h);
    sc3_mixer_unlock();
    return r;
}

/* The original's streaming sample plays the buffers as they are loaded - and
 * `../src` never calls AIL_start_sample for it (vstream.c only loads buffers),
 * so the first load is what starts the voice here.  Written down because it is
 * an adaptation, not a reconstruction. */
static int ail_load_sample_buffer_body(int h, int buf, void *data, unsigned n)
{
    ail_sample *s = sample_at(h);
    unsigned take;

    if (s == NULL || data == NULL || buf < 0 || buf >= s->depth || buf >= AIL_STREAM_SLOTS)
        return 0;
    if ((unsigned)n > (unsigned)AIL_STREAM_BUFFER)
        n = (unsigned)AIL_STREAM_BUFFER;
    s->streaming = 1;
    take = n;
    memcpy(s->buf[buf], data, take);
    s->buf_len[buf] = (int)take;
    s->buf_state[buf] = 1;
    s->buf_seq[buf] = s->load_seq++;
    if (s->voice == 0)
        AIL_start_sample(h);
    return 1;
}

int AIL_load_sample_buffer(int h, int buf, void *data, unsigned n)
{
    int r;

    sc3_mixer_lock();
    r = ail_load_sample_buffer_body(h, buf, data, n);
    sc3_mixer_unlock();
    return r;
}

int ail_set_stream_depth(int h, int depth)
{
    ail_sample *s;
    int ok = 0;

    sc3_mixer_lock();
    s = sample_at(h);
    if (s != NULL) {
        s->depth = SC3_CLAMP(depth, 2, AIL_STREAM_SLOTS);
        ok = 1;
    }
    sc3_mixer_unlock();
    return ok;
}

/* --- the sequence API: the music engine ---------------------------------
 * SC3.EXE's own AIL XMIDI sequencer, translated (game_music_seq.c), playing
 * through the game's own MDI driver and an OPL3 (game_music.c).  The handle
 * is the engine's (1..8, AIL's MDI_SEQUENCES); `sequences[]` remembers the
 * ones this surface handed out, so that `ail_reset` forgets them as it forgets
 * the samples.  Each call takes the mixer lock inside the engine. */

int AIL_allocate_sequence_handle(int driver)
{
    int h;

    SC3_UNUSED(driver);
    h = music_seq_allocate();
    if (h < 1 || h > AIL_SEQUENCE_HANDLES)
        return 0;
    memset(&sequences[h - 1], 0, sizeof(sequences[h - 1]));
    sequences[h - 1].used = 1;
    return h;
}

/* 1 = ready, 0 = not an XMIDI sequence, -1 = the driver refused the timbres
 * (AIL_init_sequence's three answers). */
int AIL_init_sequence(int seq, void *data, int track)
{
    ail_seq *s = seq_at(seq);

    if (s == NULL)
        return 0;
    s->data = data;
    return music_seq_init(seq, data, track);
}

int AIL_set_sequence_loop_count(int seq, int count)
{
    return seq_at(seq) != NULL && music_seq_set_loop_count(seq, count);
}

int AIL_start_sequence(int seq)
{
    return seq_at(seq) != NULL && music_seq_start(seq);
}

/* AIL's SEQ_ status: 1 free, 2 done, 4 playing, 8 stopped - the game tests
 * `& 4` (`music_is_playing`). */
int AIL_sequence_status(int seq)
{
    return seq_at(seq) != NULL ? music_seq_status(seq) : 0;
}

int AIL_stop_sequence(int seq)
{
    return seq_at(seq) != NULL && music_seq_stop(seq);
}

int AIL_release_sequence_handle(int seq)
{
    ail_seq *s = seq_at(seq);

    if (s == NULL)
        return 0;
    music_seq_release(seq);
    memset(s, 0, sizeof(*s));
    return 1;
}

/* The sequence volume, ramped over `ms` by the sequencer itself (one step of
 * volume per period, CC7 re-sent every eighth service: 0x83B30, 0x82280). */
int AIL_set_sequence_volume(int seq, int volume, int ms)
{
    return seq_at(seq) != NULL && music_seq_set_volume(seq, volume, ms);
}

/* The master scales every CC7 the sequencer sends: vol * cc7 * master / 127^2
 * (0x81910). */
int AIL_set_XMIDI_master_volume(int driver, int volume)
{
    SC3_UNUSED(driver);
    master_volume = SC3_CLAMP(volume, 0, 0x7F);
    music_set_master_volume(master_volume);
    return master_volume;
}

/* AILTRIGGERCB: fn(sequence, channel, value) on CC 119, delivered on the
 * game's thread (music_poll) instead of the timer interrupt. */
int AIL_register_trigger_callback(int seq, void *fn)
{
    union {
        void *p;
        music_trigger_fn f;
    } u;

    if (seq_at(seq) == NULL)
        return 0;
    u.p = fn;
    music_seq_register_trigger(seq, fn != NULL ? u.f : NULL);
    return 1;
}

/* --- installation -------------------------------------------------------- */

int AIL_set_preference(int n, int value)
{
    SC3_UNUSED(n);
    SC3_UNUSED(value);
    return 1;
}

int AIL_set_GTL_filename_prefix(char *prefix)
{
    SC3_UNUSED(prefix);
    return 1;
}

int AIL_install_MDI_INI(int *driver)
{
    if (driver != NULL)
        *driver = 1;
    return 0;                    /* 0 = "installed", the original's success  */
}

int AIL_install_MDI_driver_file(char *name, ail_io_parms *parms)
{
    SC3_UNUSED(name);
    SC3_UNUSED(parms);
    return 1;
}

int AIL_MDI_driver_type(int driver)
{
    SC3_UNUSED(driver);
    return 1;
}

int AIL_install_DIG_INI(int *driver)
{
    if (driver != NULL)
        *driver = 1;
    return 0;
}

int AIL_install_DIG_driver_file(char *name, ail_io_parms *parms)
{
    SC3_UNUSED(name);
    SC3_UNUSED(parms);
    return 1;
}
