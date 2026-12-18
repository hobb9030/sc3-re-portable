/* The sound/voice bank and the music bank: see game_audio_bank.h.
 *
 * The readers follow `sc3analysis/decomp/sc3_decompiled.c`:
 *   music_bank_count 0x78920, music_bank_open 0x78970, music_bank_size 0x78A50,
 *   music_bank_load_sequence 0x78A90, music_bank_close 0x78B20,
 *   FUN_00081480 0x81480 (the n-th XMIDI FORM), riff_find_chunks 0x791D0,
 *   riff_setup_sample 0x79250, riff_duration_ms 0x79340.
 *
 * The streamed handle is what makes this affordable: the bank is 276 MB and
 * `open_asset_file` would read all of it.  Only the directory (u16 + count*4 =
 * 15 518 bytes) stays in memory; a record is read when it is wanted.
 */
#include "game_audio_bank.h"

#include "game_files.h"

#include "sc3/sc3_adpcm.h"

#include <stdlib.h>
#include <string.h>

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8)
           | (uint32_t)p[3];
}

/* --- the sound and voice bank -------------------------------------------- */

int bank_open(sc3_audio_bank *b, int fh)
{
    int count;
    int i;
    long len;

    if (b == NULL || fh == 0)
        return -1;
    memset(b, 0, sizeof(*b));
    len = handle_length(fh);
    if (len < 6)
        return -1;
    if (seek_handle(fh, 0, 0) != 0)
        return -1;
    count = file_read_word(fh);              /* the u16 the file starts with */
    if (count <= 0)
        return -1;
    b->dir = (uint32_t *)malloc((size_t)count * sizeof(uint32_t));
    if (b->dir == NULL)
        return -1;
    /* ../src/sound.c reads `count * 4` bytes here (not count - 1): the last
     * word belongs to the last record and the buffer ends exactly there. */
    if (read_handle(fh, b->dir, count * 4) != count * 4) {
        free(b->dir);
        b->dir = NULL;
        return -1;
    }
    for (i = 0; i < count; i++)
        b->dir[i] = le32((const uint8_t *)&b->dir[i]);   /* host may be BE */
    b->fh = fh;
    b->count = count;
    b->size = (size_t)len;
    return 0;
}

void bank_close(sc3_audio_bank *b)
{
    if (b == NULL)
        return;
    free(b->dir);
    memset(b, 0, sizeof(*b));
}

int bank_count(const sc3_audio_bank *b)
{
    return b != NULL ? b->count : 0;
}

int bank_record(const sc3_audio_bank *b, int id, sc3_bank_record *out)
{
    uint8_t raw[50];

    if (b == NULL || out == NULL || id < 0 || id >= b->count)
        return -1;
    if (b->dir[id] == 0)                     /* an empty record */
        return -1;
    if ((size_t)b->dir[id] + sizeof(raw) > b->size)
        return -1;
    if (seek_handle(b->fh, (long)b->dir[id], 0) != 0)
        return -1;
    if (read_handle(b->fh, raw, (int)sizeof(raw)) != (int)sizeof(raw))
        return -1;
    memset(out, 0, sizeof(*out));
    out->format = le16(raw);
    out->packed = le32(raw + 2);
    memcpy(out->riff, raw + 6, sizeof(out->riff));
    return 0;
}

int bank_channels(const sc3_bank_record *r)
{
    return r != NULL ? (int)le16(r->riff + 22) : 0;
}

int bank_bits(const sc3_bank_record *r)
{
    return r != NULL ? (int)le16(r->riff + 34) : 0;
}

int bank_rate(const sc3_bank_record *r)
{
    return r != NULL ? (int)le32(r->riff + 24) : 0;
}

/* `riff_duration_ms` 0x79340: data size * 1000 / rate, halved for a stereo or a
 * 16-bit record. */
unsigned bank_duration_ms(const sc3_bank_record *r)
{
    if (r == NULL)
        return 0;
    return riff_duration_ms(r->riff);
}

unsigned riff_duration_ms(const uint8_t *riff)
{
    uint32_t size;
    uint32_t rate;
    uint32_t ms;

    if (riff == NULL)
        return 0;
    size = le32(riff + 40);
    rate = le32(riff + 24);
    if (rate == 0)
        return 0;
    ms = size * 1000u / rate;
    if (le16(riff + 22) == 2)
        ms /= 2;
    if (le16(riff + 34) == 16)
        ms /= 2;
    return ms;
}

uint32_t bank_data_bytes(const sc3_bank_record *r)
{
    return r != NULL ? le32(r->riff + 40) : 0;
}

/* riff_setup_sample 0x79250: the mapping of (channels, bits) to the AIL sample
 * type is the original's, and so are the two outputs `*first`/`*len`. */
int riff_setup_sample(const uint8_t *riff, int *type, int *format, int *rate,
                      unsigned *first, unsigned *len)
{
    int channels;
    int bits;

    if (riff == NULL)
        return 0;
    if (memcmp(riff, "RIFF", 4) != 0 || memcmp(riff + 8, "WAVE", 4) != 0)
        return 0;
    /* +12 is "fmt " (RIFF + size + WAVE), +36 is the samples' chunk. */
    if (memcmp(riff + 12, "fmt ", 4) != 0 || memcmp(riff + 36, "data", 4) != 0)
        return 0;
    channels = (int)le16(riff + 22);
    bits = (int)le16(riff + 34);
    if (channels == 1 && bits == 8) {
        *type = 0;
        *format = 0;
    } else if (channels == 2 && bits == 8) {
        *type = 0;
        *format = 2;
    } else if (channels == 1 && bits == 16) {
        *type = 1;
        *format = 1;
    } else if (channels == 2 && bits == 16) {
        *type = 1;
        *format = 3;
    } else {
        return 0;
    }
    if (rate != NULL)
        *rate = (int)le32(riff + 24);
    if (first != NULL)
        *first = 44;                        /* data chunk + 8, from the block start */
    if (len != NULL)
        *len = le32(riff + 40);
    return 1;
}

int bank_load(const sc3_audio_bank *b, int id, uint8_t **pcm, uint32_t *frames, int *bits, int *rate)
{
    sc3_bank_record rec;
    uint32_t bytes;
    uint8_t *out;

    if (pcm == NULL || frames == NULL || bits == NULL || rate == NULL)
        return -1;
    if (bank_record(b, id, &rec) != 0)
        return -1;
    bytes = le32(rec.riff + 40);             /* the data chunk's size */
    if (bytes == 0)
        return -1;
    if (seek_handle(b->fh, (long)(b->dir[id] + 50u), 0) != 0)
        return -1;

    if (rec.format == 0) {
        /* raw PCM: the bytes are the samples */
        out = (uint8_t *)malloc(bytes);
        if (out == NULL)
            return -1;
        if (read_handle(b->fh, out, (int)bytes) != (int)bytes) {
            free(out);
            return -1;
        }
    } else {
        /* ADPCM: `packed` bytes in, `bytes` samples out */
        uint8_t *packed = (uint8_t *)malloc(rec.packed);
        int got;

        if (packed == NULL)
            return -1;
        if (read_handle(b->fh, packed, (int)rec.packed) != (int)rec.packed) {
            free(packed);
            return -1;
        }
        out = (uint8_t *)malloc(bytes);
        if (out == NULL) {
            free(packed);
            return -1;
        }
        got = sc3_adpcm_decode_block(packed, out, rec.packed, bytes, rec.format);
        free(packed);
        if (got <= 0) {
            free(out);
            return -1;
        }
    }
    *pcm = out;
    *bits = bank_bits(&rec);
    *rate = bank_rate(&rec);
    /* Frames are samples: a 16-bit record's data size is twice its frame count. */
    *frames = (*bits == 16) ? bytes / 2u : bytes;
    return 0;
}

/* --- the music bank ------------------------------------------------------ */

/* FUN_00081480 (0x81480): the offset of the n-th FORM XMID inside GM.XMI, or 0.
 * The loop skips chunks while the chunk type at +8 is not "XMID" (that is how
 * it finds the CAT container); the sizes are big-endian IFF sizes. */
static uint32_t music_sequence_offset(const sc3_music_bank *mb, int n)
{
    uint32_t pos = 0;
    uint32_t limit;
    int index = n;

    if (mb == NULL || mb->data == NULL || mb->size < 20)
        return 0;
    limit = mb->size;
    /* The walk: while the chunk at `pos` is not the XMID container, step over
     * it.  `memcmp(p, "FORM", 4) && memcmp(p, "CAT ", 4)` is the original's
     * "neither a FORM nor a CAT" test. */
    for (;;) {
        uint32_t step;

        if (pos + 12 > limit)
            return 0;
        if (memcmp(mb->data + pos, "FORM", 4) != 0 && memcmp(mb->data + pos, "CAT ", 4) != 0)
            return 0;
        step = be32(mb->data + pos + 4) + 8u;
        if (memcmp(mb->data + pos + 8, "XMID", 4) == 0)
            break;                              /* the CAT XMID */
        if (step < 12 || pos + step > limit)
            return 0;
        pos += step;
    }
    /* Inside the container: the chunks start at +0xC and each one that holds an
     * "XMID" is a sequence.  Sequence 0 is the first one. */
    {
        uint32_t end = pos + be32(mb->data + pos + 4) + 8u;
        uint32_t p = pos + 0xCu;

        if (memcmp(mb->data + pos, "FORM", 4) == 0) {
            /* a bare FORM XMID: the sequence itself */
            if (index == 0)
                return pos;
        }
        while (p + 12 <= limit && p < end) {
            uint32_t step = be32(mb->data + p + 4) + 8u;

            if (memcmp(mb->data + p + 8, "XMID", 4) == 0) {
                if (index == 0)
                    return p;
                index--;
            }
            if (step < 12)
                break;
            p += step;
        }
    }
    return 0;
}

int music_bank_open(sc3_music_bank *mb, int fh)
{
    long len;
    int i;
    int count;

    if (mb == NULL)
        return -1;
    memset(mb, 0, sizeof(*mb));
    len = handle_length(fh);
    if (len < 20)
        return -1;
    mb->data = (uint8_t *)malloc((size_t)len);
    if (mb->data == NULL)
        return -1;
    if (seek_handle(fh, 0, 0) != 0 || read_handle(fh, mb->data, (int)len) != (int)len) {
        music_bank_close(mb);
        return -1;
    }
    mb->size = (uint32_t)len;
    /* music_bank_count 0x78920: "FORM" at 0, "XDIRINFO" at 8, a u16 at 0x14. */
    if (memcmp(mb->data, "FORM", 4) != 0 || memcmp(mb->data + 8, "XDIR", 4) != 0
            || memcmp(mb->data + 12, "INFO", 4) != 0) {
        music_bank_close(mb);
        return -1;
    }
    count = (int)le16(mb->data + 0x14);
    if (count <= 0) {
        music_bank_close(mb);
        return -1;
    }
    mb->offsets = (uint32_t *)malloc(((size_t)count + 1u) * sizeof(uint32_t));
    if (mb->offsets == NULL) {
        music_bank_close(mb);
        return -1;
    }
    for (i = 0; i < count; i++) {
        uint32_t off = music_sequence_offset(mb, i);

        if (off == 0) {                       /* not found: stop the index here */
            count = i;
            break;
        }
        mb->offsets[i] = off;
    }
    /* music_bank_open 0x78970 stores the file's own length as the last entry, so
     * the last sequence runs to the end of the file. */
    mb->offsets[count] = mb->size;
    mb->count = count;
    return count > 0 ? 0 : -1;
}

void music_bank_close(sc3_music_bank *mb)
{
    if (mb == NULL)
        return;
    free(mb->offsets);
    free(mb->data);
    memset(mb, 0, sizeof(*mb));
}

int music_bank_count(const sc3_music_bank *mb)
{
    return mb != NULL ? mb->count : 0;
}

int music_bank_size(const sc3_music_bank *mb, int n)
{
    if (mb == NULL || mb->offsets == NULL || n < 0 || n >= mb->count)
        return 0;
    return (int)(mb->offsets[n + 1] - mb->offsets[n]);
}

int music_bank_sequence(const sc3_music_bank *mb, int n, uint8_t **data, uint32_t *size)
{
    int len;

    if (data == NULL || size == NULL)
        return -1;
    len = music_bank_size(mb, n);
    if (len <= 0)
        return -1;
    *data = (uint8_t *)malloc((size_t)len);
    if (*data == NULL)
        return -1;
    memcpy(*data, mb->data + mb->offsets[n], (size_t)len);
    *size = (uint32_t)len;
    return 0;
}
