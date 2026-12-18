/* The game's sound: what `../src/sound.c` + `sndslot.c`, `sndail.c`, `sndvol.c`,
 * `sndfxvol.c`, `sndmus.c`, `sndvoice.c`, `sndfeed.c`, `sfxplay.c`, `musstart.c`
 * and `vstream.c` do, with the AIL calls answered by game_audio_ail.c over
 * sc3_mixer.c.
 *
 * The slot machine is the original's: 16 slots of {kind 1 = music, 2 = sample},
 * states 0 free / 1 empty / 2 loaded / 3 playing / 4 stopped, reused
 * oldest-first (`audio_slot_alloc`), and samples come out of the sound bank
 * (`VOCDATA` = `STAR001.VOC`, 3879 records) through a *streamed* handle - the
 * file is 276 MB and is never read whole (game_files.h).
 *
 * Deviations, all written down in portable_docs/AUDIO-SOURCES.md: no DPMI and
 * no movable memory (plain malloc), no INI (P7) so the driver names and levels
 * are constants, and the voice stream decodes a whole record instead of feeding
 * the decoder in 4 410-byte pieces.
 */
#ifndef SC3_GAME_AUDIO_H
#define SC3_GAME_AUDIO_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_platform.h"

struct sc3_data;
struct sc3_audio_bank;

#define AUDIO_SLOTS 16

/* --- the game's own AIL surface (../src/sound.h) -------------------------- */
void play_sfx(short n, int loops, void *eos);        /* 0x66370              */
void sfx_stop(short n);                              /* 0x66700              */
void sfx_set_params(short n, int rate, int volume, int pan);
int  sfx_is_playing(short n);                        /* 0x666C0              */
void sfx_prepare(short n);
void sfx_prepare_list(short *list, int n);
void sfx_lock(short n);
void sfx_unlock(short n);
unsigned sfx_duration_ms(short n);                   /* 0x66460              */
void sfx_set_volume(short n, unsigned char v);
/* ../src/wip/sndwip.c:37 - walk a playing effect's volume to `v` over `ms` */
void sfx_fade(short n, unsigned char v, int ms);
/* PORT-ONLY: wait until effect `n` has played out (a blocking audio wait, at
 * most ~3 s) - the ship launch's stand-in for the CD load the original's take-off
 * sound played over (game_melee_ship.c, melee_launch_next_ship). */
void sfx_wait(short n);
/* ../src/sound.c:155/190/203/211 - the bank's close and the teardown halves */
void sound_bank_close(void);
void shutdown_music(void);
void shutdown_sound(void);
void shutdown_audio(void);

char music_enabled(void);
char sound_enabled(void);
char voice_enabled(void);
/* the switches (../src/sound.c:233 and :250, ../src/wip/sndwip.c:7): each
 * returns the previous state and can only be turned on when its driver was
 * installed; turning the music on restarts the current sequence. */
char music_enable(char on);
char sound_enable(char on);
char voice_enable(char on);
unsigned char music_volume(void);
unsigned char set_music_volume(unsigned char v);
unsigned char sound_volume(void);
unsigned char set_sound_volume(unsigned char v);
unsigned char voice_volume(void);
unsigned char set_voice_volume(unsigned char v);

/* ../src's sequence surface.  The sequences play for real: AIL's XMIDI
 * sequencer and the game's own MDI driver into an OPL3 emulation (game_music.h,
 * portable_docs/AUDIO-SOURCES.md "the music").  Without a driver (MDI.INI and
 * its .MDI in the game directory) the music is off, as in the original. */
void music_play_with_trigger(short n, int trigger);  /* 0x65A50              */
void music_stop(short n);                            /* 0x65C90              */
void music_select(short n);
void music_preload(short n);
void music_preload_list(short *list, int n);
void music_set_playing_volume(short n, unsigned char v);
void music_set_sequence_volume(short n, unsigned char v, int ms);
int  music_is_playing(short n);
void melee_play_menu_music(void);                    /* the melee's menu tune */

int  voice_record_field(short n);                    /* 0x65790              */
unsigned voice_dir_lookup(short n);                  /* 0x65760              */
int  voice_play_blocking(short n, int flags);        /* 0x66130              */
/* ../src's `voice_play`/`voice_stream_refill`/`voice_stop` (0x66100/…): the
 * dialogue's line loop drives them itself - the voice plays while the head's
 * speech clips run, one refill per clip frame (../src/dlgeng.c:258-274). */
int  voice_play(short n);
char voice_stream_refill(int h);
void voice_stop(int h);
/* ../src's `voice_remaining`: what the streaming loop still owes the voice. */
unsigned audio_voice_remaining(void);

/* ../src's `voice_stream_open`/`voice_stream_feed`/`sample_stop_release`, which
 * the movie player uses for a movie's soundtrack: the `.Q` files carry a
 * RIFF/WAVE header (op 8) and 4 410-byte PCM chunks (op 0). */
int  audio_voice_stream_open(const uint8_t *riff);
void audio_voice_stream_feed(int h, const void *src, unsigned n);
void audio_voice_stream_stop(int h);

/* --- start-up -------------------------------------------------------------
 * `audio_init` is `init_audio` (0x64C50) without LEGEND.INI: it binds the
 * ADPCM step table out of the image (0xDD8A8), opens the sound bank as a
 * stream, opens the music bank and asks the backend for a device.  A missing
 * bank, a missing GM.XMI or a device that will not open are all survivable -
 * the game plays on, silently.
 *
 * `audio_open_virtual` is the same without a device: the mixer then only moves
 * when the caller pumps it (`audio_pump`).  That is what `--audio` and the self
 * test use, so the mixing can be checked with numbers and no speakers. */
int  audio_init(const sc3_platform *platform, const struct sc3_data *exe_image, char *err,
                size_t errcap);
int  audio_open_virtual(const struct sc3_data *exe_image, char *err, size_t errcap);
void audio_shutdown(void);
int  audio_is_open(void);
int  audio_device_open(void);        /* a backend is really playing          */
void audio_pump(int32_t frames);     /* headless: advance the mixer          */
int  audio_stats(char *out, size_t cap);

/* The game's sound calls, recorded for the tests that used to count
 * `hook_sfx`: every play_sfx is reported, whatever the sound state. */
void audio_set_trace(void (*fn)(int id, int loops));
int  audio_last_sfx(void);
int  audio_sfx_calls(void);

/* The port's own voice switch, for the driver: `--audio --voice N` turns it on to
 * play the record the command line named, and `--audio` muted turns it off.  The
 * *game* does not go through this - its switch is `voice_enable`
 * (../src/sndwip.c), which the CONFIG line and the volume panel drive, and the
 * start-up sets it from `voice_available`, as the original does.  This call used
 * to answer "the voice is off by default so that the dialogue keeps its text (the
 * original draws none when a voice plays; the port has no clips yet - P3)" - and
 * that stand-in kept the talking heads silent once a game folder could exist with
 * no CONFIG line (KNOWN-ISSUES A43). */
int  audio_enable_voice(int on);

/* --- what the self test looks at ----------------------------------------- */
typedef struct audio_slot_info {
    int   used;
    int   kind;         /* 0 free, 1 music, 2 sample */
    int   state;        /* 0 free, 2 loaded, 3 playing, 4 stopped */
    int   locked;
    short id;
    int   volume;
    int   handle;
    int   size;
} audio_slot_info;

const audio_slot_info *audio_slots(void);            /* AUDIO_SLOTS entries  */
int  audio_slot_find_index(int kind, short id);
int  audio_bank_count(void);                         /* 3879 for STAR001.VOC */
/* The open bank, for the self test's record-by-record checks. */
const struct sc3_audio_bank *audio_bank(void);
int  audio_music_bank_count(void);                   /* 32 in GM.XMI         */
int  audio_music_slot_sequence(short n);             /* 1 when the track has a sequence */

#endif /* SC3_GAME_AUDIO_H */
