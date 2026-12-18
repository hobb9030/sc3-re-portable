/* The game's sound: the slot machine of ../src/sndslot.c and its neighbours,
 * over game_audio_ail.c (which is the AIL surface) and game_audio_bank.c (which
 * reads the two banks).  See game_audio.h and portable_docs/AUDIO-SOURCES.md.
 */
#include "game_audio.h"
#include "game_log.h"

#include "game_hooks.h"   /* delay_ticks (../src/timer.c on the port clock) */

#include "game_audio_ail.h"
#include "game_audio_bank.h"
#include "game_files.h"
#include "game_music.h"
#include "game_random.h"     /* sub_06171c: the menu tune's draw */
#include "game_input.h"

#include "sc3/sc3_adpcm.h"
#include "sc3/sc3_clock.h"
#include "sc3/sc3_data.h"
#include "sc3/sc3_mixer.h"
#include "sc3/sc3_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUDIO_VOICE_STREAMS   4
#define AUDIO_VOICE_BUFSIZE   0x113A     /* ../src's VBUFSIZE                 */
#define AUDIO_STEP_TABLE_VA   0xDD8A8    /* the ADPCM step table in SC3.EXE   */
#define AUDIO_STEP_TABLE_LEN  256

/* ../src/sound.h's `struct audio_slot`, with `data` a plain host block and
 * `handle` an AIL sample or sequence handle.  The original packs the record
 * into 0x16 bytes because the game writes it into its own data space; the port
 * keeps the fields and drops the packing. */
struct audio_slot {
    unsigned short age;
    short          kind;
    unsigned char  state;
    char           locked;
    short          id;
    int            handle;
    uint8_t       *data;
    int            size;
    unsigned short volume;
};

typedef struct audio_voice_stream {
    int      sample;        /* the AIL handle, 0 = the slot is free          */
    uint8_t *pcm;           /* the decoded record                            */
    uint32_t frames;        /* samples in it                                 */
    uint32_t pos;           /* the next sample to hand over                  */
    int      bits;
} audio_voice_stream;

/* --- the module's state, the names ../src/sound.h uses ------------------- */
char mdi_driver_installed, dig_driver_installed, voice_available;
char music_on, sound_on, voice_on;
unsigned char music_level, sound_level, voice_level;
int  music_bank_handle, sound_bank_handle;
int  voice_count;
int  mdi_driver, dig_driver;
short music_current;
static uint32_t *voice_dir;             /* = the bank's directory            */
static uint8_t *voice_buf[2];
static unsigned voice_buf_size;
static unsigned voice_remaining;

static struct audio_slot audio_slot_pool[AUDIO_SLOTS];
static audio_voice_stream voice_streams[AUDIO_VOICE_STREAMS];

static sc3_audio_bank  audio_bank_state;
static sc3_music_bank  audio_music_state;
static int             audio_music_open;
static int             audio_bank_open_flag;
static const sc3_platform *audio_platform;
static int             audio_device;    /* a backend device is playing       */
static int             audio_virtual;   /* headless: the caller pumps        */
static int             audio_open_flag;
static int             audio_voice_requested;

static void (*audio_trace_fn)(int id, int loops);
static int audio_last_sfx_id;
static int audio_sfx_count;

/* The slot machine and the voice helpers are this file's own: nothing outside
 * needs the pool's layout, so they are static and forward-declared here (the
 * original's `audio_slot_*` were external for the memory manager's sake). */
static struct audio_slot *audio_slot_find(int kind, short id);
static void audio_slot_free(struct audio_slot *s);
static struct audio_slot *audio_slot_alloc(void);
static struct audio_slot *audio_slot_prepare(unsigned kind, short id, int load);
static void sample_load(struct audio_slot *s);
static void music_sequence_load(struct audio_slot *s);
static struct audio_slot *music_start(void);
static void sample_eos_callback(int h);
static int voice_stream_open(const uint8_t *riff);
/* The voice stream, public for the dialogue's line loop (../src/dlgeng.c
 * drives `voice_play`/`voice_stream_refill`/`voice_stop` itself while it plays
 * the head's speech clips - the port's dialog_say_line does the same). */
int   voice_play(short n);
void  voice_stop(int h);
char  voice_stream_refill(int h);

/* The game passes the EOS callback of `play_sfx` as a `void *` (that is AIL's
 * own signature); the union keeps the function-pointer conversion out of the
 * compiler's warnings. */
static ail_eos_fn eos_from_void(void *p)
{
    union {
        void *p;
        ail_eos_fn f;
    } u;

    u.p = p;
    return u.f;
}

/* ======================================================================== */
/* ../src/sndslot.c: the slot machine                                       */
/* ======================================================================== */

char music_enabled(void)
{
    return music_on;
}

char sound_enabled(void)
{
    return sound_on;
}

char voice_enabled(void)
{
    return voice_on;
}

/* ../src/sound.c:233 - the three switches of the sound, as the INI's CONFIG
 * line and the interface's volume screen drive them.  `music_enable` restarts
 * the current sequence when it turns the music back on; `sound_enable` stops
 * every effect when it turns them off; `voice_enable` (../src/wip/sndwip.c) can
 * only turn the voice on when a voice was found. */
char music_enable(char on)
{
    char old;

    old = music_on;
    if (on != old) {
        if (on) {
            music_on = mdi_driver_installed;
            music_start();
        } else {
            music_stop(-2);
            music_on = 0;
        }
    }
    return old;
}

/* ../src/sound.c:250 */
char sound_enable(char on)
{
    char old;

    old = sound_on;
    if (on != old) {
        if (on) {
            sound_on = dig_driver_installed;
        } else {
            sfx_stop(-2);
            sound_on = 0;
        }
    }
    return old;
}

/* ../src/wip/sndwip.c:7 - the draft, `equiv.py`-checked: the original keeps
 * `on` in al and the old value in ah, which is a register choice, not a
 * behaviour; the port writes the body the draft says. */
char voice_enable(char on)
{
    char old;

    old = voice_on;
    if (on != old) {
        if (on)
            on = voice_available;
        voice_on = on;
    }
    return old;
}

/* The memory manager used to call these when it was short of memory (owners
 * 0x11/0x12).  The port has no such manager: samples are ordinary blocks, so
 * nothing ever calls a purge.  Kept because the slot table's contract names
 * them. */
int purge_music_buffer(void *p)
{
    struct audio_slot *s;
    unsigned i;

    for (s = audio_slot_pool, i = 0; i < AUDIO_SLOTS; i++, s++)
        if (s->kind == 1 && s->state != 3 && p == (void *)s->data) {
            audio_slot_free(s);
            return 1;
        }
    return 0;
}

int purge_sample_buffer(void *p)
{
    struct audio_slot *s;
    unsigned i;

    for (s = audio_slot_pool, i = 0; i < AUDIO_SLOTS; i++, s++)
        if (s->kind == 2 && s->state != 3 && p == (void *)s->data && !s->locked) {
            audio_slot_free(s);
            return 1;
        }
    return 0;
}

static struct audio_slot *audio_slot_find(int kind, short id)
{
    struct audio_slot *s, *p;
    unsigned i;
    for (p = audio_slot_pool, i = 0; i < AUDIO_SLOTS; i++, p++) {
        s = p;
        if (kind == s->kind && (id == s->id || id == -1 || (id == -2 && s->state == 3)))
            return s;
    }
    return NULL;
}

static void audio_slot_free(struct audio_slot *s)
{
    if (s == NULL)
        return;
    if (s->state) {
        switch (s->kind) {
        case 1:
            music_stop(s->id);
            free(s->data);
            break;
        case 2:
            sfx_stop(s->id);
            free(s->data);
            break;
        }
        s->data = NULL;
        s->size = 0;
    }
    s->age = 0;
    s->kind = 0;
    s->state = 0;
    s->locked = 0;
    s->id = 0;
    s->volume = 0;
    s->handle = 0;
}

static struct audio_slot *audio_slot_alloc(void)
{
    struct audio_slot *s, *best;
    unsigned i;
    int oldest;

    for (i = 0; i < AUDIO_SLOTS; i++)
        if (!audio_slot_pool[i].locked)
            audio_slot_pool[i].age++;
    best = NULL;
    oldest = 0;
    for (i = 0; i < AUDIO_SLOTS; i++) {
        s = &audio_slot_pool[i];
        if (s->age > oldest && s->state != 3) {
            best = s;
            oldest = audio_slot_pool[i].age;
        }
    }
    audio_slot_free(best);
    return best;
}

/* --- music -------------------------------------------------------------- */

#define AUDIO_MENU_TRACKS_VA  0xC15FC   /* short menu_music_tracks[4]         */

static const struct sc3_data *audio_music_image;   /* the image, for the tables */

/* The music is the original's chain, run for real (AUDIO-SOURCES.md, "the
 * music"): `music_start` hands the sequence to AIL (game_audio_ail.c), whose
 * sequence calls are the music engine (game_music.c) - SC3.EXE's own XMIDI
 * sequencer, translated, playing the MDI driver MDI.INI names (SBLASTER.MDI in
 * the shipped set) through the port's real-mode interpreter into an OPL3
 * emulation, as a pull voice of the mixer.  The two volumes are AIL's own:
 * `set_music_volume` is AIL_set_XMIDI_master_volume, `music_set_sequence_volume`
 * AIL_set_sequence_volume (with its ramp); both scale the CC7 the sequencer
 * sends to the driver, nothing is a mixer fader any more. */

int music_sequence_size(short n)
{
    if (!mdi_driver_installed || !audio_music_open)
        return 0;
    return music_bank_size(&audio_music_state, n);
}

static void music_sequence_load(struct audio_slot *s)
{
    uint8_t *data = NULL;
    uint32_t size = 0;

    if (music_bank_sequence(&audio_music_state, s->id, &data, &size) != 0)
        return;
    s->data = data;
    s->size = (int)size;
    s->state = 2;
}

/* PORT-ONLY, for the run log: how many sequences the engine is playing (the
 * original never plays two - music_start stops the one that plays first). */
static int music_sequences_playing(void)
{
    int h, n = 0;

    for (h = 1; h <= AIL_SEQUENCE_HANDLES; h++)
        if (AIL_sequence_status(h) & AIL_STATUS_PLAYING)
            n++;
    return n;
}

static struct audio_slot *music_start(void)          /* ../src/musstart.c */
{
    struct audio_slot *s;
    struct audio_slot *p;

    if (!music_on)
        return NULL;
    p = audio_slot_find(1, music_current);
    if (p != NULL && p->state == 3)
        return NULL;
    music_stop(-2);
    s = audio_slot_prepare(1, music_current, 1);
    if (s != NULL && s->state == 2) {
        s->handle = AIL_allocate_sequence_handle(mdi_driver);
        if (s->handle == 0)
            return NULL;
        AIL_init_sequence(s->handle, s->data, 0);
        AIL_set_sequence_loop_count(s->handle, 0);
        AIL_start_sequence(s->handle);
        s->state = 3;
        game_log("music: track %d starts (sequence %d, %d playing)", (int)s->id, s->handle,
                 music_sequences_playing());
    }
    return s;
}

unsigned char music_volume(void)
{
    return music_level;
}

unsigned char set_music_volume(unsigned char v)
{
    if (!music_on)
        return 0;
    music_level = v < 0x7F ? v : 0x7F;
    AIL_set_XMIDI_master_volume(mdi_driver, music_level);
    return music_level;
}

void music_play_with_trigger(short n, int trigger)
{
    struct audio_slot *s;

    if (!music_on)
        return;
    music_current = n;
    s = music_start();
    if (s != NULL && s->state == 3 && trigger != 0)
        AIL_register_trigger_callback(s->handle, (void *)(intptr_t)trigger);
}

void music_set_playing_volume(short n, unsigned char v)
{
    struct audio_slot *s;

    if (!music_on)
        return;
    s = audio_slot_find(1, n);
    if (s != NULL && s->state == 3)
        AIL_set_sequence_volume(s->handle, v < 0x7F ? v : 0x7F, 0);
}

void music_set_sequence_volume(short n, unsigned char v, int ms)
{
    struct audio_slot *s;

    if (!music_on)
        return;
    s = audio_slot_find(1, n);
    if (s != NULL)
        AIL_set_sequence_volume(s->handle, v < 0x7F ? v : 0x7F, ms);
}

void music_preload(short n)
{
    if (music_on)
        audio_slot_prepare(1, n, 1);
}

void music_preload_list(short *list, int n)
{
    int i;

    if (!music_on)
        return;
    for (i = 0; i < n; i++)
        audio_slot_prepare(1, list[i], 1);
}

void music_select(short n)
{
    if (music_on)
        music_current = n;
}

int music_is_playing(short n)                        /* ../src/sndmus.c */
{
    struct audio_slot *s;

    if (music_on && (s = audio_slot_find(1, n)) != NULL && s->handle != 0
            && (AIL_sequence_status(s->handle) & AIL_STATUS_PLAYING))
        return 1;
    return 0;
}

void music_stop(short n)
{
    struct audio_slot *s;

    if (!music_on)
        return;
    s = audio_slot_find(1, n);
    if (s != NULL && s->handle != 0) {
        game_log("music: track %d stops (sequence %d)", (int)s->id, s->handle);
        AIL_set_sequence_volume(s->handle, 0, 0);
        AIL_stop_sequence(s->handle);
        AIL_release_sequence_handle(s->handle);
        s->handle = 0;
        s->state = 4;
    }
}

/* ../src/uimusic.c: melee_play_menu_music (0x30020).  One of the four menu
 * tracks of the image (`menu_music_tracks`, 0xC15FC), drawn with the game's own
 * generator - unless one of them plays already.  (The port played the current
 * track again while the music was a silent surface; with real sequences the
 * original's choice is audible, and so is its draw of `sub_06171c`.)  Without
 * the image (a test that opens no SC3.EXE) the current track is the stand-in. */
void melee_play_menu_music(void)
{
    const short *tracks = NULL;
    int i;

    if (audio_music_image != NULL)
        tracks = (const short *)sc3_data_at_n(audio_music_image, AUDIO_MENU_TRACKS_VA,
                                              4 * sizeof(short));
    if (tracks == NULL) {
        music_play_with_trigger(music_current, 0);
        return;
    }
    for (i = 0; i < 4; i++)
        if (music_is_playing(tracks[i]))
            return;
    music_play_with_trigger(tracks[sub_06171c() & 3], 0);
}

/* --- samples ------------------------------------------------------------ */

unsigned voice_dir_lookup(short n)
{
    if (dig_driver_installed && n >= 0 && n < voice_count && voice_dir != NULL)
        return voice_dir[n];
    return 0;
}

int voice_record_field(short n)
{
    sc3_bank_record rec;

    if (bank_record(&audio_bank_state, n, &rec) != 0)
        return 0;
    return (int)bank_data_bytes(&rec);      /* ../src: r.length = the samples  */
}

/* ../src/sndslot.c's sample_load: the record becomes a block of
 * [44-byte RIFF header][samples], which is what AIL_set_sample_file takes.  The
 * original allocated it through the game's movable-memory manager; the port
 * decodes straight into a plain block. */
static void sample_load(struct audio_slot *s)
{
    uint8_t *pcm = NULL;
    uint32_t frames = 0;
    uint32_t bytes;
    int bits = 8;
    int rate = 0;
    sc3_bank_record rec;
    uint8_t *block;

    if (bank_record(&audio_bank_state, s->id, &rec) != 0)
        return;
    if (bank_load(&audio_bank_state, s->id, &pcm, &frames, &bits, &rate) != 0)
        return;
    bytes = frames * (uint32_t)(bits == 16 ? 2 : 1);
    block = (uint8_t *)malloc((size_t)bytes + 44u);
    if (block == NULL) {
        free(pcm);
        return;
    }
    memcpy(block, rec.riff, 44);
    memcpy(block + 44, pcm, bytes);
    free(pcm);
    s->data = block;
    s->size = (int)(bytes + 44u);
    s->state = 2;
}

static struct audio_slot *audio_slot_prepare(unsigned kind, short id, int load)
{
    struct audio_slot *s;

    s = audio_slot_find(kind, id);
    if (s != NULL) {
        s->age = 0;
        if (s->state == 4) {
            s->state = 2;
        } else if (s->kind == 2 && s->state == 3) {
            AIL_stop_sample(s->handle);
            AIL_release_sample_handle(s->handle);
            s->handle = 0;
            s->state = 2;
        }
    } else {
        s = audio_slot_alloc();
        if (s == NULL)
            return NULL;
        s->state = 1;
        s->kind = (short)kind;
        s->id = id;
    }
    if (load && s->state == 1) {
        switch (kind) {
        case 1:
            music_sequence_load(s);
            break;
        case 2:
            sample_load(s);
            break;
        }
    }
    return s;
}

/* ======================================================================== */
/* ../src/sfxplay.c: play_sfx                                               */
/* ======================================================================== */

void play_sfx(short n, int loops, void *eos)
{
    struct audio_slot *s;

    /* The trace fires whatever the sound state: the tests that used to count
     * `hook_sfx` now check *which* sound the ported code asked for. */
    audio_sfx_count++;
    audio_last_sfx_id = n;
    if (audio_trace_fn != NULL)
        audio_trace_fn(n, loops);

    if (!sound_on)
        return;
    s = audio_slot_prepare(2, n, 1);
    if (s == NULL || s->state != 2)
        return;
    s->handle = AIL_allocate_sample_handle(dig_driver);
    if (s->handle == 0)
        return;
    AIL_init_sample(s->handle);
    s->volume = sound_level;
    AIL_set_sample_volume(s->handle, s->volume);
    AIL_set_sample_file(s->handle, s->data, s->size);
    if (eos != NULL)
        AIL_register_EOS_callback(s->handle, eos_from_void(eos));
    else
        AIL_register_EOS_callback(s->handle, sample_eos_callback);
    AIL_set_sample_loop_count(s->handle, loops);
    AIL_start_sample(s->handle);
    s->state = 3;
}

/* ======================================================================== */
/* ../src/sndvol.c and sndfxvol.c                                           */
/* ======================================================================== */

unsigned char sound_volume(void)
{
    return sound_level;
}

unsigned char set_sound_volume(unsigned char v)
{
    struct audio_slot *s;
    unsigned i;

    if (!sound_on)
        return 0;
    sound_level = v < 0x7F ? v : 0x7F;
    for (i = 0; i < AUDIO_SLOTS; i++) {
        s = &audio_slot_pool[i];
        if (s->kind == 2 && s->state == 3)
            AIL_set_sample_volume(s->handle,
                                  (unsigned char)((s->volume * sound_level + 0x7F) >> 7));
    }
    return sound_level;
}

/* ../src/sndvol.c:63.  The original compares `h` with every slot's handle, of
 * any kind: its handles are AIL's pointers (an HSAMPLE and an HSEQUENCE are
 * different structures), so a sample's can only be its own slot's.  The
 * port's handles are small numbers of two separate pools (samples 1..16,
 * sequences 1..8, game_audio_ail.c), so sample 1 ending used to match the
 * music's slot holding sequence 1: the slot lost its handle and went to
 * "stopped" while the sequence played on, and from then on every
 * `music_start` played its track on top of it (KNOWN-ISSUES, "melodies
 * overlap").  The kind test restores the original's uniqueness. */
static void sample_eos_callback(int h)
{
    struct audio_slot *s;
    unsigned i;

    for (s = audio_slot_pool, i = 0; i < AUDIO_SLOTS; i++, s++)
        if (s->kind == 2 && h == s->handle) {
            AIL_release_sample_handle(s->handle);
            s->handle = 0;
            s->state = 4;
            return;
        }
}

void sfx_lock(short n)
{
    struct audio_slot *s;

    if (sound_on && (s = audio_slot_prepare(2, n, 1)) != NULL && s->data != NULL) {
        s->locked = 1;
        s->age = 0;
    }
}

void sfx_unlock(short n)
{
    struct audio_slot *s;

    if (sound_on && (s = audio_slot_prepare(2, n, 1)) != NULL && s->data != NULL) {
        s->locked = 0;
        s->age = 0x7FFF;
    }
}

void sfx_prepare(short n)
{
    if (sound_on)
        audio_slot_prepare(2, n, 1);
}

void sfx_prepare_list(short *list, int n)
{
    int i;

    if (!sound_on)
        return;
    for (i = 0; i < n; i++)
        audio_slot_prepare(2, list[i], 1);
}

unsigned sfx_duration_ms(short n)
{
    struct audio_slot *s;

    if (sound_on && (s = audio_slot_prepare(2, n, 1)) != NULL && s->state == 2
            && s->data != NULL)
        return riff_duration_ms(s->data);
    return 0;
}

void sfx_set_volume(short n, unsigned char v)
{
    struct audio_slot *s;

    if (!sound_on)
        return;
    s = audio_slot_find(2, n);
    if (s != NULL && s->state == 3) {
        s->volume = v < 0x7F ? v : 0x7F;
        AIL_set_sample_volume(s->handle, (unsigned char)((s->volume * sound_level + 0x7F) >> 7));
    }
}

/* ======================================================================== */
/* ../src/sndail.c: sfx_set_params, sfx_is_playing, sfx_stop                */
/* ======================================================================== */

void sfx_set_params(short n, int rate, int volume, int pan)
{
    struct audio_slot *s;

    if (!sound_on)
        return;
    s = audio_slot_find(2, n);
    if (s == NULL)
        return;
    if (rate > 0)
        AIL_set_sample_playback_rate(s->handle, rate);
    if (volume >= 0) {
        if (volume >= 0x7F)
            volume = 0x7F;
        s->volume = (unsigned short)volume;
        AIL_set_sample_volume(s->handle, (sound_level * s->volume + 0x7F) >> 7);
    }
    if (pan >= 0)
        AIL_set_sample_pan(s->handle, pan);
}

int sfx_is_playing(short n)
{
    struct audio_slot *s;

    if (sound_on && (s = audio_slot_find(2, n)) != NULL && s->handle != 0
            && (AIL_sample_status(s->handle) & AIL_STATUS_PLAYING))
        return 1;
    return 0;
}

void sfx_stop(short n)
{
    struct audio_slot *s;
    unsigned i;

    if (!dig_driver_installed)
        return;
    for (i = 0; i < AUDIO_SLOTS; i++) {
        s = &audio_slot_pool[i];
        if (s->kind == 2 && (n == s->id || n == -1 || n == -2) && s->state == 3) {
            AIL_stop_sample(s->handle);
            AIL_release_sample_handle(s->handle);
            s->handle = 0;
            s->state = 4;
        }
    }
}

/* ======================================================================== */
/* ../src/sndmus.c, sndvoice.c, sndfeed.c, vstream.c: the voice             */
/* ======================================================================== */

unsigned char voice_volume(void)
{
    return voice_level;
}

unsigned char set_voice_volume(unsigned char v)
{
    if (!voice_on)
        return 0;
    return voice_level = v < 0x7F ? v : 0x7F;
}

static audio_voice_stream *voice_stream_find(int h)
{
    int i;

    if (h == 0)
        return NULL;
    for (i = 0; i < AUDIO_VOICE_STREAMS; i++)
        if (voice_streams[i].sample == h)
            return &voice_streams[i];
    return NULL;
}

static audio_voice_stream *voice_stream_alloc(int h)
{
    int i;

    for (i = 0; i < AUDIO_VOICE_STREAMS; i++) {
        if (voice_streams[i].sample == 0) {
            memset(&voice_streams[i], 0, sizeof(voice_streams[i]));
            voice_streams[i].sample = h;
            return &voice_streams[i];
        }
    }
    return NULL;
}

/* ../src/sndmus.c's voice_stream_open: an AIL handle whose type and rate come
 * out of the record's RIFF header (`riff_setup_sample`). */
static int voice_stream_open(const uint8_t *riff)
{
    int h;
    int type = 0;
    int format = 0;
    int rate = SC3_MIXER_RATE;
    unsigned first = 0;
    unsigned len = 0;

    if (!dig_driver_installed || riff == NULL)
        return 0;
    if (!riff_setup_sample(riff, &type, &format, &rate, &first, &len))
        return 0;
    h = AIL_allocate_sample_handle(dig_driver);
    if (h == 0)
        return 0;
    AIL_init_sample(h);
    AIL_set_sample_volume(h, voice_level);
    AIL_set_sample_type(h, type, format);
    AIL_set_sample_playback_rate(h, rate);
    return h;
}

void sample_stop_release(int h)
{
    if (dig_driver_installed && h != 0) {
        AIL_stop_sample(h);
        AIL_release_sample_handle(h);
    }
}

/* ../src/sndvoice.c's voice_play.  The original sought the record in the bank
 * and let the streaming decoder read it piece by piece; the port decodes the
 * record once (at most 617 388 samples, 28 s - the *file* is still streamed)
 * and `voice_stream_refill` hands it over in the original's buffer size. */
int voice_play(short n)
{
    uint8_t *pcm = NULL;
    uint32_t frames = 0;
    int bits = 8;
    int rate = SC3_MIXER_RATE;
    sc3_bank_record rec;
    audio_voice_stream *vs;
    int h;

    if (!voice_on || poll_event())
        return 0;
    game_crumb("voice line %d", (int)n);
    if (bank_record(&audio_bank_state, n, &rec) != 0)
        return 0;
    if (bank_load(&audio_bank_state, n, &pcm, &frames, &bits, &rate) != 0)
        return 0;
    /* The AIL handle needs the 44-byte header for its type and rate; the
     * record carries it inline. */
    h = voice_stream_open(rec.riff);
    if (h == 0) {
        free(pcm);
        return 0;
    }
    /* PORT-ONLY: a line queues four buffers instead of AIL's two.  The refill
     * runs once per frame of the talking head's clip; the original's DOS loop
     * met its double buffer's deadline every time, a modern OS does not always
     * (a file read for the next clip, the scheduler) - and every miss was a gap
     * in the spoken line.  Two more buffers (another 200-400 ms) absorb those
     * misses; the refill below fills every free buffer, so it catches up. */
    ail_set_stream_depth(h, AIL_STREAM_SLOTS);
    vs = voice_stream_alloc(h);
    if (vs == NULL) {
        free(pcm);
        sample_stop_release(h);
        return 0;
    }
    vs->pcm = pcm;
    vs->frames = frames;
    vs->pos = 0;
    vs->bits = bits;
    voice_remaining = frames * (unsigned)(bits == 16 ? 2 : 1);
    return h;
}

void voice_stop(int h)
{
    audio_voice_stream *vs;

    if (h == 0)
        return;
    vs = voice_stream_find(h);
    if (vs != NULL) {
        free(vs->pcm);
        memset(vs, 0, sizeof(*vs));
    }
    sample_stop_release(h);
}

/* The port's clock for a blocking wait: with a device open it fires the
 * end-of-sample callbacks and sleeps (the backend's audio thread is what frees a
 * buffer); without one it advances the mixer so that a headless run terminates.
 * See AUDIO-SOURCES.md, deviation 4.
 *
 * Without a device the pump *is* the sound card, so it plays what the clock has
 * moved since the last pump - not a fixed 20 ms.  The spoken line's loop
 * (`dialog_say_line`, `../src/dlgeng.c:263-271`) refills once per frame of the
 * head's clip, i.e. once per ~100 ms of the clock, and a fixed 20 ms per refill
 * played the line at a fifth of its speed: a 22.5 s line kept the head talking
 * for 123 s of the clock (null backend, race 10 node 0).  At least 20 ms, so that
 * a loop that does not move the clock (`voice_play_blocking` headless) still
 * ends; at most 250 ms, so that the first pump after a long silence does not
 * swallow a new line's whole queue at once. */
static uint32_t audio_pump_clock;

static int audio_pump_once(void)
{
    if (audio_platform != NULL && audio_device) {
        /* The device is fed by the backend's own audio thread (win32: waveOut's
         * event thread; SDL3: the stream callback), so all a wait has to do on
         * the game's thread is fire the end-of-sample callbacks the render
         * queued - the one sound duty of the backend's `poll`.
         *
         * It used to call `poll` itself, with a throwaway `sc3_input`: every
         * window message dispatched there - a mouse button, a key - went into
         * that local and was lost.  This wait runs between the frames of a
         * spoken line (`voice_stream_refill`, ../src/dlgeng.c:263-271), all
         * through a voiced movie (`voice_stream_feed`, which waits here for a
         * free buffer for most of every frame) and in `voice_play_blocking`, so
         * the click or key that should skip the line or the movie was dispatched
         * here, not in the game's pump, and the skip "did not always work" (round
         * 4, bug 1).  A lost release was worse: the button stayed down in the
         * game's input until the next click.  The messages now wait in the
         * window's queue for the game's own pump (`poll_event`'s), as the
         * original's int 33h state waited for its next poll. */
        sc3_mixer_dispatch();
        audio_platform->sleep_ms(2);
        return 1;
    }
    if (sc3_mixer_is_open()) {
        uint32_t now = sc3_clock_ms();
        uint32_t ms = now - audio_pump_clock;

        if (now < audio_pump_clock || ms < 20)
            ms = 20;                        /* 441 frames at 22050 Hz */
        else if (ms > 250)
            ms = 250;
        audio_pump_clock = now;
        sc3_mixer_pump((int32_t)(ms * (uint32_t)SC3_MIXER_RATE / 1000u));
        return 1;
    }
    return 0;
}

/* PORT-ONLY: the time a sound needs, given back where the original spent it on
 * a load (game_audio.h).  The wait is the blocking audio wait above: with a
 * device it sleeps while the backend's thread plays the effect, without one it
 * plays it on the mixer, so it ends either way; 1500 turns (3 s at 2 ms, longer
 * than any effect of the bank) bound it in case the effect never ends. */
void sfx_wait(short n)
{
    int turns;

    for (turns = 0; turns < 1500 && sfx_is_playing(n); turns++)
        if (!audio_pump_once())
            break;
}

/* ../src/vstream.c's voice_stream_refill, with the two semantics that decide when
 * a spoken line ends:
 *
 *   1. "no buffer free" is *success* (`../src/vstream.c:13-14` returns 1), not a
 *      failure - the original never blocks here, the caller's clip loop is the
 *      clock, and the line ends on `AIL_sample_status(h) & 4` clearing, not on
 *      this function giving up.  The port used to return 0 when the pump could not
 *      free a buffer, which cut the last syllable off and froze the head.
 *   2. the source running out is *also* success (`../src/vstream.c:24-31`: with
 *      `voice_remaining == 0` it reads a zero-length block, `got == want`, and
 *      returns 1) - the queued audio still has to play.  The port returned 0 the
 *      moment the last byte was *queued*, i.e. up to two buffers (2 x 4410 bytes =
 *      400 ms) early, and then `voice_stop` threw them away.
 *
 * The pump stays as the substitute for the sound card's interrupt (deviation 4 of
 * AUDIO-SOURCES.md): without it the mixer never consumes and no buffer is ever
 * free again.  A zero-length load is not issued, because the port's AIL surface
 * reads it as end-of-sample (`game_audio_ail.c`). */
char voice_stream_refill(int h)
{
    int b = -1;
    int got;
    unsigned want;
    unsigned bytes_per;
    audio_voice_stream *vs;

    if (h == 0)
        return 0;
    vs = voice_stream_find(h);
    if (vs == NULL)
        return 0;
    b = AIL_sample_buffer_ready(h);
    if (b < 0) {
        /* one pump, then let the caller's clip frame run: the original's refill
         * does not wait at all, the sound card's interrupt does the draining */
        audio_pump_once();
        return 1;                       /* ../src/vstream.c:14 */
    }
    if (vs->pos >= vs->frames) {
        audio_pump_once();              /* keep the queue draining */
        return 1;                       /* the source is spent, not the line */
    }
    bytes_per = (unsigned)(vs->bits == 16 ? 2 : 1);
    /* PORT-ONLY: every free buffer, not just one (the line's queue is deeper
     * than AIL's, voice_play); AIL copies the bytes, so one scratch buffer does */
    while (b >= 0 && vs->pos < vs->frames) {
        want = (vs->frames - vs->pos) * bytes_per;
        if (want > voice_buf_size)
            want = voice_buf_size;
        got = (int)want;
        memcpy(voice_buf[0], vs->pcm + (size_t)vs->pos * bytes_per, (size_t)got);
        vs->pos += (uint32_t)(got / (int)bytes_per);
        voice_remaining -= (unsigned)got;
        AIL_load_sample_buffer(h, b, voice_buf[0], (unsigned)got);
        b = AIL_sample_buffer_ready(h);
    }
    return 1;
}

/* ../src/sndfeed.c: the animation player feeds a voice straight from a file.
 * Nothing in the port uses it yet (the VQA player is P3), and the AIL surface
 * has the same call, so this is the same body. */
/* The pending chunk: ../src/sndfeed.c's own feed blocks until a buffer is free
 * (the sound card's interrupt frees it), so it never loses one.  A headless run
 * has no card to free it faster than the pump drains it, and the port used to
 * *drop* the chunk when its guard tripped - a swallowed piece of the
 * soundtrack.  One chunk is held here instead and handed over on the next call
 * (or the next pump that frees a buffer); nothing is discarded. */
static unsigned char voice_pending[0x113A];
static unsigned voice_pending_len;
static int voice_pending_handle = -1;

/* Delivers the held chunk if it still belongs to `h` and a buffer is free. */
static int voice_deliver_pending(int h)
{
    int b;

    if (voice_pending_handle != h || voice_pending_len == 0)
        return 1;                       /* nothing pending for this handle */
    b = AIL_sample_buffer_ready(h);
    if (b < 0)
        return 0;                       /* still nothing free: keep holding */
    AIL_load_sample_buffer(h, b, voice_pending, voice_pending_len);
    voice_pending_len = 0;
    voice_pending_handle = -1;
    return 1;
}

static void voice_stream_feed(int h, void *src, unsigned n)
{
    int b;
    unsigned m;
    int guard;

    if (!dig_driver_installed || h == 0 || src == NULL)
        return;
    if (!voice_deliver_pending(h))
        ;                               /* the held chunk goes first; this one waits */
    for (guard = 0; guard < 500; guard++) {
        b = AIL_sample_buffer_ready(h);
        if (b >= 0)
            break;
        if (!audio_pump_once())
            return;
    }
    m = n < voice_buf_size ? n : voice_buf_size;
    if (b < 0) {
        /* no buffer after the wait: hold the chunk rather than lose it */
        memcpy(voice_pending, src, m);
        voice_pending_len = m;
        voice_pending_handle = h;
        return;
    }
    /* AIL copies the bytes: the first scratch buffer serves every slot */
    memcpy(voice_buf[0], src, m);
    AIL_load_sample_buffer(h, b, voice_buf[0], m);
}

/* ../src/sndvol.c's voice_play_blocking: the dialogue's "say the line and wait
 * for it".  The port's signature keeps the caller's (game_dialog.c passes 0),
 * where the original took a callback. */
int voice_play_blocking(short n, int flags)
{
    int h;
    short stop;
    int guard;

    SC3_UNUSED(flags);
    h = voice_play(n);
    stop = 0;
    guard = 0;
    while (h != 0 && voice_stream_refill(h) && guard++ < 4000) {
        if (!(AIL_sample_status(h) & AIL_STATUS_PLAYING))
            break;
        if ((stop = (short)poll_event()) != 0)
            break;
    }
    /* The loop above ends when the source runs dry, which leaves the last two
     * buffers still queued; stopping there would cut about 0.4 s off every
     * line.  The original does cut it (its `voice_stop` releases the handle at
     * once); the port lets what is already queued play out, because the line
     * is the dialogue's own pause.  AUDIO-SOURCES.md, deviation 6. */
    for (guard = 0; h != 0 && (AIL_sample_status(h) & AIL_STATUS_PLAYING) && guard < 400;
         guard++)
        audio_pump_once();
    voice_stop(h);
    return stop;
}

/* ======================================================================== */
/* ../src/sound.c: the start-up, the shut-down and the three enable flags   */
/* ======================================================================== */

static void audio_fill(int16_t *dst, int32_t frames)
{
    sc3_mixer_render(dst, frames);
}

static void audio_reset_state(void)
{
    unsigned i;

    for (i = 0; i < AUDIO_SLOTS; i++)
        audio_slot_free(&audio_slot_pool[i]);
    for (i = 0; i < AUDIO_VOICE_STREAMS; i++) {
        free(voice_streams[i].pcm);
        memset(&voice_streams[i], 0, sizeof(voice_streams[i]));
    }
    memset(audio_slot_pool, 0, sizeof(audio_slot_pool));
}

static void audio_set_levels(void)
{
    /* The three volumes of LEGEND.INI's CONFIG key, at their defaults.  (A
     * sequence's own volume is AIL's: every AIL_init_sequence starts it at the
     * default 0x7F, game_music_seq.c.) */
    music_level = 0x7F;
    sound_level = 0x7F;
    voice_level = 0x7F;
}

/* `init_audio` 0x64C50, minus the INI and minus installing a driver file: see
 * AUDIO-SOURCES.md. */
static int audio_start(const sc3_platform *platform, const struct sc3_data *exe_image,
                       int virtual_mode, char *err, size_t errcap)
{
    sc3_audio_config cfg;

    audio_shutdown();
    if (err != NULL && errcap > 0)
        err[0] = '\0';
    audio_set_levels();
    audio_virtual = virtual_mode;
    /* `audio_shutdown` only runs when something was open, so the counters are
     * cleared here (the tests read them straight after a start). */
    audio_sfx_count = 0;
    audio_last_sfx_id = 0;

    /* The ADPCM step table is the image's own 256 bytes at 0xDD8A8. */
    if (exe_image != NULL) {
        const void *tab = sc3_data_at_n(exe_image, AUDIO_STEP_TABLE_VA, AUDIO_STEP_TABLE_LEN);

        if (tab != NULL)
            sc3_adpcm_bind_table((const int8_t *)tab);
    }
    sc3_mixer_open(SC3_MIXER_RATE, 1);
    ail_reset();

    /* the sound and voice bank, streamed */
    sound_bank_handle = open_asset_file_stream(3, 1);
    if (sound_bank_handle != 0 && bank_open(&audio_bank_state, sound_bank_handle) == 0) {
        audio_bank_open_flag = 1;
        voice_count = bank_count(&audio_bank_state);
        voice_dir = audio_bank_state.dir;
        voice_buf[0] = (uint8_t *)calloc(1, AUDIO_VOICE_BUFSIZE);
        voice_buf[1] = (uint8_t *)calloc(1, AUDIO_VOICE_BUFSIZE);
        voice_buf_size = AUDIO_VOICE_BUFSIZE;
        if (voice_buf[0] != NULL && voice_buf[1] != NULL)
            voice_available = 1;
        dig_driver_installed = 1;
    }

    /* the music bank (the MDI driver is installed once the device is known) */
    music_bank_handle = game_files_open_path("GM.XMI", "rb");
    if (music_bank_handle != 0 && music_bank_open(&audio_music_state, music_bank_handle) == 0) {
        audio_music_open = 1;
        audio_music_image = exe_image;
    }

    /* the device */
    cfg.rate = SC3_MIXER_RATE;
    cfg.channels = 1;
    cfg.frames = 1024;
    if (platform != NULL) {
        int rc = platform->open_audio(&cfg, audio_fill, err, errcap);

        if (rc == 0) {
            audio_device = 1;
            audio_platform = platform;
        } else {
            audio_device = 0;
            /* a backend that accepts and discards is not an error; one that
             * fails leaves the game silent but playable */
            if (rc < 0 && err != NULL && errcap > 0 && err[0] == '\0')
                snprintf(err, errcap, "no sound device");
        }
    }

    /* ../src: music_on = mdi_driver_installed, sound_on = dig_driver_installed,
     * voice_on = voice_available.  The port adds one condition: with no device
     * and no virtual pump there is nobody to hear it, so the samples are not
     * loaded (a headless `--play` must not read 276 MB of samples). */
    /* the MDI driver MDI.INI names (init_audio's AIL_install_MDI_INI): without
     * one there is no music, as in the original's "no_music" branch.  The chip
     * runs only for a device; a headless or virtual run sequences the music on
     * the mixer's clock (when anything pumps it) without the OPL3. */
    if (audio_music_open) {
        char merr[256];

        if (music_engine_open(game_files_game_dir(), audio_device && !audio_virtual, merr,
                              sizeof(merr)) == 0) {
            mdi_driver_installed = 1;
            mdi_driver = 1;
            game_log("music: %s (MDI.INI)%s", music_engine_driver(),
                     audio_device && !audio_virtual ? "" : ", no chip (no sound device)");
        } else {
            fprintf(stderr, "%s\n", merr);
            game_log("%s", merr);
        }
    }
    music_on = (char)(mdi_driver_installed != 0);
    sound_on = (char)(dig_driver_installed && (audio_device || audio_virtual));
    /* The original's rule, as the comment above states it: the voice is on when
     * there is one.  The port used to AND it with `audio_voice_requested`, which
     * is the *port's* switch (`audio_enable_voice`: the `--audio` driver, and
     * `--audio` muted) and starts at 0 - a leftover of the P3 stand-in that kept
     * the voice off "so that the dialogue keeps its text (the port has no clips
     * yet)".  The clips exist now, and the AND was invisible for as long as every
     * LEGEND.INI in the tree carried `CONFIG=1 1 ...`, whose third field turns the
     * voice back on through `load_audio_options`.  A folder made by Unpack has the
     * volume's LEGEND.INI, which has **no CONFIG line at all**, so nothing turned
     * it on: the talking heads stood still and said nothing (KNOWN-ISSUES A43). */
    voice_on = (char)(voice_available != 0);
    audio_open_flag = 1;
    return dig_driver_installed ? 0 : -1;
}

int audio_init(const sc3_platform *platform, const struct sc3_data *exe_image, char *err,
               size_t errcap)
{
    return audio_start(platform, exe_image, 0, err, errcap);
}

int audio_open_virtual(const struct sc3_data *exe_image, char *err, size_t errcap)
{
    return audio_start(NULL, exe_image, 1, err, errcap);
}

/* --- ../src/sound.c:190-224 - the two halves of the teardown --------------
 * `shutdown_music` drops the sequence bank and the MDI driver, `shutdown_sound`
 * the sample bank with the voice buffers; `shutdown_audio` is the pair in the
 * original's order.  The port's `audio_shutdown` calls them and then closes the
 * mixer and the device (which the original does not have - AIL owns its own). */
void sound_bank_close(void)
{
    if (sound_bank_handle != 0) {
        file_close(sound_bank_handle);
        sound_bank_handle = 0;
    }
}

void shutdown_music(void)
{
    if (music_bank_handle != 0) {
        file_close(music_bank_handle);
        music_bank_handle = 0;
        if (audio_music_open) {
            music_bank_close(&audio_music_state);
            audio_music_open = 0;
        }
        if (mdi_driver)
            mdi_driver = 0;
    }
    mdi_driver_installed = 0;
    music_on = 0;
}

void shutdown_sound(void)
{
    if (sound_bank_handle != 0) {
        file_close(sound_bank_handle);
        sound_bank_handle = 0;
        if (voice_dir != NULL) {
            /* the original mallocs the directory in init_audio; the port's
             * `voice_dir` aliases the bank's own directory, which `bank_close`
             * frees - a free here is the same block twice (heap corruption) */
            voice_dir = NULL;
            if (dig_driver)
                dig_driver = 0;
        }
    }
    dig_driver_installed = 0;
    sound_on = 0;
    free(voice_buf[0]);
    voice_buf[0] = NULL;
    free(voice_buf[1]);
    voice_buf[1] = NULL;
    voice_buf_size = 0;
    voice_available = 0;
    voice_on = 0;
}

void shutdown_audio(void)
{
    music_stop(-2);
    sfx_stop(-2);
    shutdown_music();
    shutdown_sound();
}

void audio_shutdown(void)
{
    if (!audio_open_flag)
        return;
    /* ../src/sound.c:216 - the original's order first: stop what is playing and
     * drop the two banks, and only then reset the AIL surface (stopping a
     * released handle is a free of freed memory) */
    shutdown_audio();
    audio_reset_state();
    ail_reset();
    sc3_mixer_stop_all();
    music_engine_close();               /* AIL_uninstall_driver: 0x306 closes the bank */
    audio_music_image = NULL;
    if (audio_bank_open_flag) {
        bank_close(&audio_bank_state);
        audio_bank_open_flag = 0;
    }
    if (audio_platform != NULL && audio_device)
        audio_platform->close_audio();
    audio_device = 0;
    audio_platform = NULL;
    sc3_mixer_close();
    voice_count = 0;
    voice_remaining = 0;
    audio_open_flag = 0;
    audio_sfx_count = 0;
    audio_last_sfx_id = 0;
    audio_sfx_count = 0;
}

int audio_is_open(void)
{
    return audio_open_flag;
}

int audio_device_open(void)
{
    return audio_device;
}

void audio_pump(int32_t frames)
{
    if (frames > 0)
        sc3_mixer_pump(frames);
}

int audio_stats(char *out, size_t cap)
{
    if (out == NULL || cap == 0)
        return 0;
    snprintf(out, cap,
             "backend=%s virtual=%d records=%d music=%d sequences slots=%d voices=%d "
             "rendered=%d sfx=%d",
             audio_platform != NULL ? audio_platform->name : "-", audio_virtual,
             audio_bank_open_flag ? voice_count : 0,
             audio_music_open ? music_bank_count(&audio_music_state) : 0,
             sc3_mixer_active(), sc3_mixer_active(), (int)sc3_mixer_rendered(), audio_sfx_count);
    return 0;
}

/* --- the questions the self tests ask ------------------------------------ */

void audio_set_trace(void (*fn)(int id, int loops))
{
    audio_trace_fn = fn;
}

int audio_last_sfx(void)
{
    return audio_last_sfx_id;
}

unsigned audio_voice_remaining(void)
{
    return voice_remaining;
}

/* The soundtrack of a `.Q` movie: its RIFF header (op 8) opens an AIL
 * streaming sample, its 4 410-byte PCM chunks (op 0) feed it.  The same two
 * functions the voice-over path uses - exposed because the movie player is
 * another module. */
int audio_voice_stream_open(const uint8_t *riff)
{
    return voice_stream_open(riff);
}

void audio_voice_stream_feed(int h, const void *src, unsigned n)
{
    voice_stream_feed(h, (void *)src, n);
}

void audio_voice_stream_stop(int h)
{
    sample_stop_release(h);
}

int audio_sfx_calls(void)
{
    return audio_sfx_count;
}

int audio_enable_voice(int on)
{
    audio_voice_requested = on ? 1 : 0;
    voice_on = (char)(voice_available && audio_voice_requested);
    return voice_on;
}

const audio_slot_info *audio_slots(void)
{
    static audio_slot_info info[AUDIO_SLOTS];
    int i;

    for (i = 0; i < AUDIO_SLOTS; i++) {
        info[i].used = audio_slot_pool[i].kind != 0;
        info[i].kind = audio_slot_pool[i].kind;
        info[i].state = audio_slot_pool[i].state;
        info[i].locked = audio_slot_pool[i].locked;
        info[i].id = audio_slot_pool[i].id;
        info[i].volume = audio_slot_pool[i].volume;
        info[i].handle = audio_slot_pool[i].handle;
        info[i].size = audio_slot_pool[i].size;
    }
    return info;
}

int audio_slot_find_index(int kind, short id)
{
    struct audio_slot *s = audio_slot_find(kind, id);

    if (s == NULL)
        return -1;
    return (int)(s - audio_slot_pool);
}

int audio_bank_count(void)
{
    return audio_bank_open_flag ? voice_count : 0;
}

const struct sc3_audio_bank *audio_bank(void)
{
    return audio_bank_open_flag ? &audio_bank_state : NULL;
}

int audio_music_bank_count(void)
{
    return audio_music_open ? music_bank_count(&audio_music_state) : 0;
}

int audio_music_slot_sequence(short n)
{
    struct audio_slot *s = audio_slot_find(1, n);

    return s != NULL && s->data != NULL && s->size > 0;
}

/* --- ../src/wip/sndwip.c:37 - fade a playing effect to a volume -------------
 * The draft (equiv.py: 12 lines vs the original's 12, the register of `on` the
 * only difference): the current volume is the slot's own times the master level,
 * and the fade walks from it to the new one in `ms / steps` steps. */
void sfx_fade(short n, unsigned char v, int ms)
{
    struct audio_slot *s;
    int from, to, steps, i;

    if (!sound_on)
        return;
    s = audio_slot_find(2, n);
    if (s == NULL || s->state != 3)
        return;
    from = (s->volume * sound_level + 0x7F) >> 7;
    s->volume = v < 0x7F ? v : 0x7F;
    to = (v * sound_level + 0x7F) >> 7;
    if (from != to) {
        steps = to - from;
        steps = steps < 0 ? -steps : steps;
        if (steps == 0)
            return;
        for (i = 0; i <= steps; i++) {
            AIL_set_sample_volume(s->handle,
                                  (unsigned char)(i * (to - from) / steps + from));
            delay_ticks(ms / steps);
        }
    }
    AIL_set_sample_volume(s->handle, to);
}
