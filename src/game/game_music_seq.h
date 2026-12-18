/* The AIL 3 XMIDI sequencer, as SC3.EXE has it (Miles AIL 3.03, statically
 * linked; the code sits in the library area at 0x81230-0x843D3).
 *
 * This is a translation of that code, function by function, with the
 * original's structure layouts kept as named fields (the MSS `MDI_DRIVER` and
 * `SEQUENCE`).  Where a body comes from:
 *
 *   mss_mdi_install        0x82B60 (the MDI half of AIL_install_MDI_driver_file)
 *   + io parameters        0x82A30 (copy to image+0x16, message 0x304)
 *   mss_alloc_sequence     0x83480    mss_release_sequence   0x83500
 *   mss_init_sequence      0x83520 (+ 0x81480, the n-th FORM XMID)
 *   mss_start_sequence     0x838E0    mss_stop_sequence      0x83920
 *   mss_end_sequence       0x83A80    mss_set_loop_count     0x83AB0
 *   mss_set_volume         0x83B30    mss_sequence_status    0x83BB0
 *   mss_set_master_volume  0x83C00    mss_sequence_position  0x83EC0
 *   mss_branch_index       0x83F30    mss_register_trigger   0x83FE0
 *   lock_channel           0x840D0    release_channel        0x84270
 *   map_channel            0x843A0
 *   mss_mdi_service        0x82280 (the 120 Hz timer callback)
 *   the helpers            0x81230 (one message into the driver buffer),
 *     0x811E0 (flush it: message 0x502, CX = messages), 0x81410 (VLQ),
 *     0x81740 (the controller log), 0x81910 (one channel message: AIL's
 *     controllers 107-119, CC7 scaling), 0x81DA0/0x81E70 (note-offs of the
 *     queue), 0x81F20 (restore a channel), 0x82160 (reset), 0x82240 (resend
 *     CC7)
 *
 * The preferences are the ones SC3 runs with: ail_preferences_defaults_reset
 * 0x7EB2B plus init_audio's AIL_set_preference(0xD, 0x7F): 120 Hz service,
 * 8 sequences, default volume 127, quantisation 1, no loop branching, bend
 * range 2.
 *
 * Checked by running SC3.EXE's own code (`tools/music_ref.py`): the driver
 * calls and the MIDI messages in them must be equal, call for call.
 */
#ifndef GAME_MUSIC_SEQ_H
#define GAME_MUSIC_SEQ_H

#include "game_music_mdi.h"

#define MSS_PREF_SERVICE_RATE   120     /* pref 0x0B */
#define MSS_PREF_SEQUENCES      8       /* pref 0x0C */
#define MSS_PREF_DEFAULT_VOLUME 0x7F    /* pref 0x0D (init_audio sets it again) */
#define MSS_PREF_QUANT_ADVANCE  1       /* pref 0x0E */
#define MSS_PREF_LOOP_BRANCHING 0       /* pref 0x0F */
#define MSS_PREF_BEND_RANGE     2       /* pref 0x10 */
#define MSS_PREF_AUTODETECT     1       /* pref 0x11 */

#define MSS_SEQ_FREE    1
#define MSS_SEQ_DONE    2
#define MSS_SEQ_PLAYING 4
#define MSS_SEQ_STOPPED 8

/* the controller log (MSS CTRL_LOG), 16 entries each */
enum {
    MSS_LOG_PROGRAM = 0x00, MSS_LOG_PITCH_L = 0x10, MSS_LOG_PITCH_H = 0x20,
    MSS_LOG_LOCK = 0x30, MSS_LOG_PROTECT = 0x40, MSS_LOG_MUTE = 0x50,
    MSS_LOG_VPROTECT = 0x60, MSS_LOG_BANK = 0x70, MSS_LOG_INDIRECT = 0x80,
    MSS_LOG_CALLBACK = 0x90, MSS_LOG_MOD = 0xA0, MSS_LOG_VOL = 0xB0, MSS_LOG_PAN = 0xC0,
    MSS_LOG_EXP = 0xD0, MSS_LOG_SUS = 0xE0, MSS_LOG_REVERB = 0xF0, MSS_LOG_CHORUS = 0x100,
    MSS_LOG_BEND = 0x110, MSS_LOG_SIZE = 0x120
};

struct mss_mdi;
struct mss_seq;

/* CC 119: the sequence, its channel (0..15) and the value */
typedef void (*mss_trigger_cb)(void *user, struct mss_seq *s, int channel, int value);
/* the end of a sequence whose loop count ran out */
typedef void (*mss_eos_cb)(void *user, struct mss_seq *s);

typedef struct mss_seq {
    struct mss_mdi *driver;
    int32_t status;
    const uint8_t *data;                /* the FORM XMID (owned by the caller) */
    uint32_t size;
    int32_t timb, rbrn, evnt;           /* chunk offsets, -1 = none            */
    uint32_t evnt_ptr;                  /* the next event                      */
    const uint8_t *ica;                 /* AIL_register_ICA_array: not used    */
    int trigger_on;                     /* a trigger callback is registered    */
    int32_t loop_count;
    int32_t interval_count;
    int32_t interval_num;
    int32_t volume, volume_target, volume_accum, volume_period;
    int32_t tempo_percent, tempo_target, tempo_accum, tempo_period, tempo_error;
    int32_t beat_count, measure_count, time_numerator, time_fraction, beat_fraction;
    int32_t time_per_beat;
    uint32_t for_ptr[4];
    int32_t for_count[4];
    int32_t chan_map[16];
    int32_t log[MSS_LOG_SIZE];
    int32_t note_count;
    int32_t note_chan[32];
    int32_t note_num[32];
    int32_t note_time[32];
} mss_seq;

typedef struct mss_mdi {
    mdi_driver *drv;
    uint32_t ddt, dst;                  /* linear addresses in the driver memory */
    int32_t interval_time;              /* microseconds per service             */
    int32_t disable;
    mss_seq seq[MSS_PREF_SEQUENCES];
    int32_t lock[16];
    mss_seq *locker[16], *owner[16], *user[16];
    int32_t state[16];
    int32_t notes[16];
    int32_t message_count;              /* in the 0x502 buffer                   */
    int32_t offset;                     /* bytes in it                           */
    int32_t master_volume;
    int in_service;                     /* dat_0decdc                            */
    int in_isr;                         /* FUN_0007e14e: the service is running  */
    mss_trigger_cb on_trigger;
    mss_eos_cb on_eos;
    void *user_data;
    char error[96];                     /* AIL_last_error                        */
} mss_mdi;

/* Install: `d` is an opened driver (mdi_open ran 0x300).  0 or -1. */
int  mss_mdi_install(mss_mdi *m, mdi_driver *d);
void mss_mdi_uninstall(mss_mdi *m);

/* The 120 Hz service: one call per timer interrupt. */
void mss_mdi_service(mss_mdi *m);

mss_seq *mss_alloc_sequence(mss_mdi *m);
void mss_release_sequence(mss_seq *s);
int  mss_init_sequence(mss_seq *s, const uint8_t *data, uint32_t size, int n);
void mss_start_sequence(mss_seq *s);
void mss_stop_sequence(mss_seq *s);
void mss_end_sequence(mss_seq *s);
void mss_set_loop_count(mss_seq *s, int count);
void mss_set_volume(mss_seq *s, int volume, int ms);
int  mss_sequence_status(const mss_seq *s);
void mss_set_master_volume(mss_mdi *m, int volume);
void mss_sequence_position(mss_seq *s, int32_t *beat, int32_t *measure);
void mss_branch_index(mss_seq *s, unsigned marker);
int  mss_register_trigger(mss_seq *s, int on);

#endif /* GAME_MUSIC_SEQ_H */
