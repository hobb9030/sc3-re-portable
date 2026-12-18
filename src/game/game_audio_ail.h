/* The Miles AIL 3.5 surface the ported sound module calls, over sc3_mixer.
 *
 * In SC3.EXE these are thin tracing wrappers (`AIL_set_sample_file`, for one,
 * increments a trace counter, prints `AIL_set_sample_file(0x%X,0x%X,%d)` and
 * calls its real implementation at 0x80F4E - see AUDIO-SOURCES.md); the sample
 * engine they forward to is not in the executable at all but in the loaded
 * driver module.  So this file is the port's replacement for that surface: the
 * *shape* is the original's (which call, with which arguments, and the status
 * bits the game tests), the engine behind it is sc3_mixer.c.
 *
 * What the game depends on, and therefore what is faithful here:
 *   - a sample handle is allocated first, pointed at a RIFF block, then started;
 *   - `AIL_sample_status(h) & 4` means "playing";
 *   - `AIL_set_sample_loop_count(h, 0)` means "for ever", 1 means "once";
 *   - `AIL_sample_buffer_ready(h)` is the index of a free buffer or -1, and
 *     `AIL_load_sample_buffer` fills it (the double buffering the voice uses);
 *   - the EOS callback is called with the *handle*, from the mixer.
 *
 * Sequences (the music) are the music engine's (game_music.h): SC3.EXE's own
 * AIL XMIDI sequencer, translated, playing the game's MDI driver into an OPL3
 * emulation; the status, the loop count, the volume ramp, the master volume
 * and the CC 119 trigger behave as AIL's do.
 */
#ifndef SC3_GAME_AUDIO_AIL_H
#define SC3_GAME_AUDIO_AIL_H

#include "sc3/sc3_types.h"

#define AIL_SAMPLE_HANDLES  16
#define AIL_STREAM_BUFFER   0x1400      /* > the voice's VBUFSIZE (0x113A)   */
#define AIL_STREAM_SLOTS    4           /* the deepest queue (see below)     */
#define AIL_SEQUENCE_HANDLES 8

/* The status bit the game tests (`if (AIL_sample_status(h) & 4)`). */
#define AIL_STATUS_PLAYING 0x04

/* The engine's own state, for the self test and for `audio_stats`. */
typedef struct ail_sample_info {
    int      used;
    int      playing;
    uint32_t frames;
    int      bits;
    int32_t  rate;
    int      volume;
    int      pan;
    int      streaming;
    int      buffers_ready;
} ail_sample_info;

/* An AIL IO_PARMS, as ../src/sound.h has it: the MDI/DIG driver's parameters.
 * The port installs no driver file, so only the shape matters. */
typedef struct ail_io_parms {
    int16_t io, irq, dma_8_bit, dma_16_bit;
    int32_t reserved[4];
} ail_io_parms;

void ail_reset(void);                   /* forget every handle               */
int  ail_handle_count(void);            /* allocated sample handles          */

/* The sample handles, for the self tests. */
const ail_sample_info *ail_sample_state(int h);

/* PORT-ONLY: how many buffers a streaming sample queues.  AIL's is a double
 * buffer (2, the default); a dialogue line asks for AIL_STREAM_SLOTS so that a
 * slow clip frame on a modern OS (a file read, a scheduler hiccup) does not let
 * the spoken line run dry - see voice_play in game_audio.c.  The movies keep 2:
 * their picture is paced by the feed, and a deeper queue would put the picture
 * ahead of the voice. */
int ail_set_stream_depth(int h, int depth);

/* The EOS callback type: the game's `sample_eos_callback(int h)`. */
typedef void (*ail_eos_fn)(int handle);

/* --- the sample API the ported code calls -------------------------------- */
int  AIL_allocate_sample_handle(int driver);
int  AIL_init_sample(int h);
int  AIL_set_sample_file(int h, void *file, int block);
int  AIL_set_sample_type(int h, int type, int format);
int  AIL_set_sample_volume(int h, int volume);
int  AIL_set_sample_pan(int h, int pan);
int  AIL_set_sample_playback_rate(int h, int rate);
int  AIL_set_sample_loop_count(int h, int count);
int  AIL_register_EOS_callback(int h, ail_eos_fn fn);
int  AIL_start_sample(int h);
int  AIL_stop_sample(int h);
int  AIL_release_sample_handle(int h);
int  AIL_sample_status(int h);
int  AIL_sample_buffer_ready(int h);
int  AIL_load_sample_buffer(int h, int buf, void *data, unsigned n);

/* --- the sequence (music) API -------------------------------------------- */
int  AIL_allocate_sequence_handle(int driver);
int  AIL_init_sequence(int seq, void *data, int track);
int  AIL_set_sequence_loop_count(int seq, int count);
int  AIL_start_sequence(int seq);
int  AIL_sequence_status(int seq);
int  AIL_stop_sequence(int seq);
int  AIL_release_sequence_handle(int seq);
int  AIL_set_sequence_volume(int seq, int volume, int ms);
int  AIL_set_XMIDI_master_volume(int driver, int volume);
int  AIL_register_trigger_callback(int seq, void *fn);

/* --- installation (no driver file exists in the port) -------------------- */
int  AIL_set_preference(int n, int value);
int  AIL_set_GTL_filename_prefix(char *prefix);
int  AIL_install_MDI_INI(int *driver);
int  AIL_install_MDI_driver_file(char *name, ail_io_parms *parms);
int  AIL_MDI_driver_type(int driver);
int  AIL_install_DIG_INI(int *driver);
int  AIL_install_DIG_driver_file(char *name, ail_io_parms *parms);

#endif /* SC3_GAME_AUDIO_AIL_H */
