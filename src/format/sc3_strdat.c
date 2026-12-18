/* SC3STR.DAT loader and text unpacker - a C port of Tools/sc3_formats/sc3str.py. */
#include "sc3/sc3_strdat.h"
#include "sc3/sc3_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int32_t rd_i32(const uint8_t *p)
{
    uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16)
                 | ((uint32_t)p[3] << 24);

    return (int32_t)v;
}

typedef struct reader {
    const uint8_t *d;
    size_t size;
    size_t p;
    int    error;
} reader;

static uint16_t r_u16(reader *r)
{
    if (r->p + 2 > r->size) {
        r->error = 1;
        return 0;
    }
    {
        uint16_t v = rd_u16(r->d + r->p);

        r->p += 2;
        return v;
    }
}

static int32_t r_i32(reader *r)
{
    if (r->p + 4 > r->size) {
        r->error = 1;
        return 0;
    }
    {
        int32_t v = rd_i32(r->d + r->p);

        r->p += 4;
        return v;
    }
}

void sc3_strdat_close(sc3_strdat *d)
{
    int i;

    if (d == NULL)
        return;
    if (d->packed != NULL) {
        for (i = 0; i < d->segments; i++)
            free(d->packed[i]);
        free(d->packed);
    }
    free(d->counts);
    free(d->sizes);
    free(d->file);
    memset(d, 0, sizeof(*d));
}

int sc3_strdat_open(const char *path, sc3_strdat *d, char *err, size_t errcap)
{
    reader r;
    int i;
    int total;

    memset(d, 0, sizeof(*d));
    if (sc3_file_read_all(path, &d->file, &d->size, err, errcap) != 0)
        return -1;

    r.d = d->file;
    r.size = d->size;
    r.p = 0;
    r.error = 0;

    d->segments = (int)r_u16(&r);
    if (r.error || d->segments <= 0 || d->segments > 0x1000) {
        if (err && errcap)
            snprintf(err, errcap, "%s: %d segments is implausible", path, d->segments);
        goto fail;
    }

    d->counts = (int *)calloc((size_t)d->segments, sizeof(int));
    d->sizes = (int32_t *)calloc((size_t)d->segments, sizeof(int32_t));
    d->packed = (uint16_t **)calloc((size_t)d->segments, sizeof(uint16_t *));
    if (d->counts == NULL || d->sizes == NULL || d->packed == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "out of memory");
        goto fail;
    }

    total = 0;
    for (i = 0; i < d->segments; i++) {
        d->counts[i] = (int)r_u16(&r);
        d->sizes[i] = r_i32(&r);
        total += d->counts[i];
    }
    if (r.error) {
        if (err && errcap)
            snprintf(err, errcap, "%s: truncated segment table", path);
        goto fail;
    }

    for (i = 0; i < d->segments; i++) {
        int j;

        d->packed[i] = (uint16_t *)calloc((size_t)d->counts[i] + 1, sizeof(uint16_t));
        if (d->packed[i] == NULL) {
            if (err && errcap)
                snprintf(err, errcap, "out of memory");
            goto fail;
        }
        for (j = 0; j < d->counts[i]; j++)
            d->packed[i][j] = r_u16(&r);
        if (r.error) {
            if (err && errcap)
                snprintf(err, errcap, "%s: truncated packed-size table", path);
            goto fail;
        }
    }

    /* The tables point into the file, so they stay valid as long as it is open. */
    {
        int mtab_len = (int)r_u16(&r);

        if (r.error || mtab_len < 0 || r.p + (size_t)mtab_len * 2 > r.size) {
            if (err && errcap)
                snprintf(err, errcap, "%s: the Huffman tree does not fit", path);
            goto fail;
        }
        d->mtab = (const uint16_t *)(const void *)(r.d + r.p);
        d->mtab_len = mtab_len;
        r.p += (size_t)mtab_len * 2;
    }
    {
        int otab_len = (int)r_u16(&r);

        if (r.error || otab_len < 0 || r.p + (size_t)otab_len * 2 > r.size) {
            if (err && errcap)
                snprintf(err, errcap, "%s: the dictionary table does not fit", path);
            goto fail;
        }
        d->otab = (const uint16_t *)(const void *)(r.d + r.p);
        d->otab_len = otab_len;
        r.p += (size_t)otab_len * 2;
    }
    {
        int strtab_len = (int)r_u16(&r);

        if (r.error || strtab_len < 0 || r.p + (size_t)strtab_len > r.size) {
            if (err && errcap)
                snprintf(err, errcap, "%s: the dictionary does not fit", path);
            goto fail;
        }
        /* Without a dictionary the string table is meaningless (sc3str.py
         * reads it only when otab is non-empty). */
        d->strtab = r.d + r.p;
        d->strtab_len = d->otab_len > 0 ? strtab_len : 0;
        r.p += (size_t)strtab_len;
    }
    d->data_offset = r.p;
    return 0;

fail:
    sc3_strdat_close(d);
    return -1;
}

int sc3_strdat_segments(const sc3_strdat *d)
{
    return d ? d->segments : 0;
}

int sc3_strdat_records(const sc3_strdat *d, int segment)
{
    if (d == NULL || segment < 0 || segment >= d->segments)
        return 0;
    return d->counts[segment];
}

/* The token loop of sc3str.py `unpack`. */
static int unpack(const uint8_t *data, size_t n, const sc3_strdat *d, char *out, size_t outcap)
{
    size_t i = 0;
    size_t o = 0;
    unsigned buf = 0;
    int bits = 0;
    int copy = 0;

    if (outcap == 0)
        return -1;

    while (i != n) {
        int ch = d->mtab_len - 2;

        for (;;) {
            if (bits == 0) {
                if (i >= n)
                    break;
                buf = data[i] & 0xFFu;
                i++;
                bits = 8;
            }
            if (ch < 0 || ch + 1 >= d->mtab_len) {
                ch = -1;
                break;
            }
            ch = (int)d->mtab[ch | (int)(buf & 1u)];
            buf >>= 1;
            bits--;
            if (ch >= 0x8000)
                break;
        }
        if (ch < 0)
            break;
        ch = (-ch - 1) & 0xFF;
        if (copy) {
            if (ch < d->otab_len) {
                int off = (int)d->otab[ch];
                int end = off;

                while (end < d->strtab_len && d->strtab[end] != 0)
                    end++;
                while (off < end) {
                    if (o + 1 < outcap)
                        out[o++] = (char)d->strtab[off];
                    off++;
                }
            }
            copy = 0;
        } else if (ch == 26 && d->otab_len > 0) {
            copy = 1;
        } else if (i != n || ch != 0) {
            if (o + 1 < outcap)
                out[o++] = (char)ch;
        }
        if (i > n)
            break;
    }
    out[o < outcap ? o : outcap - 1] = '\0';
    return (int)o;
}

int sc3_strdat_get(const sc3_strdat *d, int segment, int index, char *out, size_t outcap)
{
    size_t at;
    int i;
    int len;
    const uint8_t *rec;

    if (d == NULL || out == NULL || outcap == 0)
        return -1;
    if (segment < 0 || segment >= d->segments)
        return -1;
    if (index < 0 || index >= d->counts[segment])
        return -1;

    at = d->data_offset;
    for (i = 0; i < segment; i++)
        at += (size_t)d->sizes[i];
    for (i = 0; i < index; i++)
        at += d->packed[segment][i];
    len = d->packed[segment][index];
    if (at + (size_t)len > d->size)
        return -1;
    rec = d->file + at;

    if (d->mtab_len > 1)
        return unpack(rec, (size_t)len, d, out, outcap);

    /* No tree: the record is stored as is, minus its terminator. */
    if (len > 0)
        len--;
    if ((size_t)len + 1 > outcap)
        return -1;
    memcpy(out, rec, (size_t)len);
    out[len] = '\0';
    return len;
}
