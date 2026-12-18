/* The two banks the sound module opens: the sound/voice bank (`VOCDATA`,
 * `STAR001.VOC`, 276 MB) and the music bank (`GM.XMI`, 209 KB).
 *
 * Both formats are read out of `sc3analysis/decomp/sc3_decompiled.c`
 * (`music_bank_count` 0x78920, `music_bank_open` 0x78970, `FUN_00081480`
 * 0x81480, `riff_find_chunks` 0x791D0, `riff_setup_sample` 0x79250,
 * `riff_duration_ms` 0x79340) - `../src` has none of them.
 */
#ifndef SC3_GAME_AUDIO_BANK_H
#define SC3_GAME_AUDIO_BANK_H

#include "sc3/sc3_types.h"

/* --- the sound and voice bank: VOCDATA -----------------------------------
 * u16 count, then count little-endian offsets (0 = an empty record); at each
 * offset a 50-byte record: u16 format, u32 packed size, and the 44 bytes of a
 * RIFF/WAVE header (`fmt ` data at +20, the `data` size at +40).  `format` is 0
 * for raw PCM and 32 for ADPCM - and it doubles as the ADPCM frame count.
 * All records are mono 22050 Hz; 150 of the 3879 are PCM and 65 are 16-bit. */
typedef struct sc3_bank_record {
    uint16_t format;        /* 0 = PCM, else the ADPCM frame count (32)      */
    uint32_t packed;        /* bytes in the bank after the 50-byte header     */
    uint8_t  riff[44];      /* the RIFF header, verbatim                      */
} sc3_bank_record;

typedef struct sc3_audio_bank {
    int       fh;           /* the streamed handle (open_asset_file_stream)   */
    int       count;        /* the u16 the file starts with                   */
    size_t    size;         /* the file's length, for the sanity checks       */
    uint32_t *dir;          /* count offsets; dir[0] is record 1              */
} sc3_audio_bank;

int  bank_open(sc3_audio_bank *b, int fh);
void bank_close(sc3_audio_bank *b);
int  bank_count(const sc3_audio_bank *b);

/* Reads record `id`'s 50-byte header (the game's own numbering: `id` indexes
 * the directory, so record `id` is the (id+1)-th offset in the file - the
 * "+1" of Tools/sc3_formats/voice_map.py).  Returns 0 on success. */
int  bank_record(const sc3_audio_bank *b, int id, sc3_bank_record *out);

int  bank_channels(const sc3_bank_record *r);
int  bank_bits(const sc3_bank_record *r);
int  bank_rate(const sc3_bank_record *r);
uint32_t bank_data_bytes(const sc3_bank_record *r);
unsigned bank_duration_ms(const sc3_bank_record *r);
/* riff_duration_ms 0x79340 over a 44-byte RIFF header (sndfxvol.c's
 * `sfx_duration_ms` hands it the header of a loaded sample). */
unsigned riff_duration_ms(const uint8_t *riff);
/* riff_find_chunks 0x791D0 / riff_setup_sample 0x79250: the AIL sample type
 * (0/2 = 8-bit mono/stereo, 1/3 = 16-bit mono/stereo), the rate, the offset of
 * the samples in the block and their size.  Returns 0 when the header is not a
 * RIFF/WAVE this port can play. */
int  riff_setup_sample(const uint8_t *riff, int *type, int *format, int *rate,
                       unsigned *first, unsigned *len);

/* Loads one record as playable mono PCM.  `*pcm` is malloc'd and the caller
 * owns it; `*frames` is in samples (not bytes) and `*bits` is 8 or 16.  An
 * ADPCM record is decoded on the way in (bounded by the header's own length -
 * at most 617 388 samples, 28 s).  Returns 0 on success. */
int  bank_load(const sc3_audio_bank *b, int id, uint8_t **pcm, uint32_t *frames, int *bits,
               int *rate);

/* --- the music bank: GM.XMI ---------------------------------------------
 * FORM XDIR / INFO (a u16 count at +0x14) / CAT XMID / count x FORM XMID.
 * Sequence sizes are big-endian IFF sizes, as `FUN_00081480` reads them. */
typedef struct sc3_music_bank {
    uint8_t  *data;
    uint32_t  size;
    int       count;
    uint32_t *offsets;      /* count + 1: [i]..[i+1] is sequence i           */
} sc3_music_bank;

int  music_bank_open(sc3_music_bank *mb, int fh);
void music_bank_close(sc3_music_bank *mb);
int  music_bank_count(const sc3_music_bank *mb);
int  music_bank_size(const sc3_music_bank *mb, int n);
/* A copy of sequence `n` (the XMIDI FORM as it sits in the bank). */
int  music_bank_sequence(const sc3_music_bank *mb, int n, uint8_t **data, uint32_t *size);

#endif /* SC3_GAME_AUDIO_BANK_H */
