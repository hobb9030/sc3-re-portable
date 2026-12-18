/* The .PIC picture pack reader. */
#include "game_pic.h"

#include "sc3/sc3_lzhuff.h"
#include "sc3/sc3_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

static int16_t rd_i16(const uint8_t *p)
{
    return (int16_t)rd_u16(p);
}

int sc3_pic_open(const char *path, sc3_pic_file *f, char *err, size_t errcap)
{
    memset(f, 0, sizeof(*f));
    if (sc3_file_read_all(path, &f->data, &f->size, err, errcap) != 0)
        return -1;
    if (f->size < 2) {
        if (err && errcap)
            snprintf(err, errcap, "%s: too short for a .PIC header", path);
        sc3_pic_close(f);
        return -1;
    }
    f->count = (int)rd_u16(f->data);
    if (f->count < 0 || 2 + (size_t)f->count * SC3_PIC_RECORD > f->size) {
        if (err && errcap)
            snprintf(err, errcap, "%s: %d records do not fit in %lu bytes", path, f->count,
                     (unsigned long)f->size);
        sc3_pic_close(f);
        return -1;
    }
    return 0;
}

void sc3_pic_close(sc3_pic_file *f)
{
    if (f == NULL)
        return;
    free(f->data);
    memset(f, 0, sizeof(*f));
}

int sc3_pic_count(const sc3_pic_file *f)
{
    return f ? f->count : 0;
}

int sc3_pic_entry(const sc3_pic_file *f, int index, sc3_pic_record *e)
{
    const uint8_t *p;
    size_t at;

    if (f == NULL || e == NULL || index < 0 || index >= f->count)
        return -1;
    at = 2 + (size_t)index * SC3_PIC_RECORD;
    if (at + SC3_PIC_RECORD > f->size)
        return -1;
    p = f->data + at;
    e->offset = rd_u32(p + 0);
    e->length = rd_u32(p + 4);
    e->mode = p[8];
    e->has_palette = p[9];
    e->x = rd_i16(p + 10);
    e->y = rd_i16(p + 12);
    e->w = rd_i16(p + 14);
    e->h = rd_i16(p + 16);
    return 0;
}

int sc3_pic_load(const sc3_pic_file *f, int index, sc3_picture *pic, char *err, size_t errcap)
{
    sc3_pic_record e;
    size_t n;
    size_t at;
    size_t stream;

    memset(pic, 0, sizeof(*pic));
    if (sc3_pic_entry(f, index, &e) != 0) {
        if (err && errcap)
            snprintf(err, errcap, "record %d is out of range", index);
        return -1;
    }
    if (e.w <= 0 || e.h <= 0) {
        if (err && errcap)
            snprintf(err, errcap, "record %d has no pixels (%dx%d)", index, (int)e.w, (int)e.h);
        return -1;
    }
    n = (size_t)e.w * (size_t)e.h;
    if ((size_t)e.offset + 4 > f->size) {
        if (err && errcap)
            snprintf(err, errcap, "record %d starts outside the file", index);
        return -1;
    }

    pic->pixels = (unsigned char *)malloc(n);
    if (pic->pixels == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "out of memory for %dx%d pixels", (int)e.w, (int)e.h);
        return -1;
    }
    pic->width = e.w;
    pic->height = e.h;

    at = e.offset;
    /* An uncompressed record is exactly as long as its pixels. */
    if (e.length >= n) {
        memcpy(pic->pixels, f->data + at, n);
        return 0;
    }

    stream = at;
    if (e.has_palette == 0xFF) {
        int first = (int)rd_u16(f->data + at);
        int count = (int)rd_u16(f->data + at + 2);
        size_t avail = f->size - (at + 4);

        if (count > 0 && (size_t)count <= avail) {
            if (count > 768)
                count = 768;
            memcpy(pic->palette, f->data + at + 4, (size_t)count);
            pic->has_palette = 1;
            pic->palette_first = first;
            pic->palette_count = count;
            stream = at + 4 + (size_t)rd_u16(f->data + at + 2);
        }
    }

    if (sc3_lzhuff_decompress(f->data, f->size, stream, pic->pixels, n) != 0) {
        if (err && errcap)
            snprintf(err, errcap,
                     "record %d (%dx%d): the LZ+Huffman stream at %#lx did not decode",
                     index, (int)e.w, (int)e.h, (unsigned long)stream);
        sc3_picture_free(pic);
        return -1;
    }
    return 0;
}

void sc3_picture_free(sc3_picture *pic)
{
    if (pic == NULL)
        return;
    free(pic->pixels);
    pic->pixels = NULL;
    pic->width = pic->height = 0;
}
