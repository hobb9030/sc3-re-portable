/* LE (Linear Executable) loader: a C port of Tools/rebuild/le.py.
 *
 * Both readers are kept deliberately identical to the Python one - the field
 * offsets below are the ones le.py uses, and they were verified against the
 * retail image: the data pages end exactly at the end of the file, which a
 * wrong offset would not do.
 *
 * Header fields used (all dwords, relative to the "LE" signature):
 *   0x14  module page count          0x18  entry object      0x1C  entry offset
 *   0x28  page size                  0x2C  size of the last page
 *   0x40  object table offset        0x44  object table entries
 *   0x48  object page map offset     0x68  fixup page table offset
 *   0x6C  fixup record table offset  0x80  data pages offset, relative to the stub
 */
#include "sc3/sc3_le.h"
#include "sc3/sc3_path.h"

#include <stdlib.h>
#include <string.h>

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void set_error(char *err, size_t cap, const char *fmt, ...)
{
    (void)fmt;
    if (err && cap)
        err[0] = '\0';
}

/* Writes `b[0..n)` at virtual address `va`, walking over the objects when the
 * range crosses a boundary (the original's addresses never do, but a corrupt
 * fixup record must not write outside the image). */
static int le_put(sc3_le_image *img, uint32_t va, const uint8_t *b, size_t n)
{
    int i;

    for (i = 0; i < img->object_count; i++) {
        sc3_le_object *o = &img->objects[i];

        if (va >= o->base && va < o->base + o->vsize) {
            uint32_t off = va - o->base;
            size_t room = (size_t)(o->vsize - off);
            size_t take = (n < room) ? n : room;

            memcpy(o->mem + off, b, take);
            if (take < n)
                return le_put(img, va + (uint32_t)take, b + take, n - take);
            return 0;
        }
    }
    return -1;
}

void *sc3_le_ptr(const sc3_le_image *img, uint32_t va)
{
    int i;

    if (img == NULL)
        return NULL;
    for (i = 0; i < img->object_count; i++) {
        const sc3_le_object *o = &img->objects[i];

        if (va >= o->base && va < o->base + o->vsize)
            return o->mem + (va - o->base);
    }
    return NULL;
}

int sc3_le_object_of(const sc3_le_image *img, uint32_t va)
{
    int i;

    if (img == NULL)
        return 0;
    for (i = 0; i < img->object_count; i++) {
        const sc3_le_object *o = &img->objects[i];

        if (va >= o->base && va < o->base + o->vsize)
            return i + 1;
    }
    return 0;
}

int sc3_le_read(const sc3_le_image *img, uint32_t va, void *out, size_t n)
{
    const uint8_t *p = (const uint8_t *)sc3_le_ptr(img, va);
    const sc3_le_object *o;
    size_t room;

    if (p == NULL)
        return -1;
    o = &img->objects[sc3_le_object_of(img, va) - 1];
    room = (size_t)(o->vsize - (va - o->base));
    if (n > room)
        return -1;
    memcpy(out, p, n);
    return 0;
}

static uint32_t find_stub(const uint8_t *d, size_t size, uint32_t le)
{
    uint32_t p;

    /* The MZ stub whose e_lfanew points at the LE header. */
    for (p = le - 2; p + 0x40 < size; p -= 2) {
        if (d[p] == 'M' && d[p + 1] == 'Z' && rd_u32(d + p + 0x3C) + p == le)
            return p;
        if (p < 2)
            break;
    }
    return 0;
}

int sc3_le_load(const char *path, sc3_le_image *img, char *err, size_t errcap)
{
    uint32_t le, ot, pm, fixpage, fixrec, data_pages, npages, last_page, page_size;
    const uint8_t *d;
    size_t size;
    uint32_t *page_va = NULL;
    int i;

    memset(img, 0, sizeof(*img));
    if (sc3_file_read_all(path, &img->file, &img->file_size, err, errcap) != 0)
        return -1;

    d = img->file;
    size = img->file_size;

    /* "LE\0\0" - the first occurrence, as le.py does. */
    le = 0;
    {
        size_t k;

        for (k = 0; k + 4 <= size; k++) {
            if (d[k] == 'L' && d[k + 1] == 'E' && d[k + 2] == 0 && d[k + 3] == 0) {
                le = (uint32_t)k;
                break;
            }
        }
    }
    if (le == 0) {
        if (err && errcap)
            snprintf(err, errcap, "%s: no LE header", path);
        sc3_le_free(img);
        return -1;
    }
    if (le < 0x40) {
        if (err && errcap)
            snprintf(err, errcap, "%s: LE header too close to the start", path);
        sc3_le_free(img);
        return -1;
    }

    img->le_offset = le;
    img->stub_offset = find_stub(d, size, le);
    if (img->stub_offset == 0) {
        if (err && errcap)
            snprintf(err, errcap, "%s: no MZ stub pointing at the LE header", path);
        sc3_le_free(img);
        return -1;
    }

    page_size = rd_u32(d + le + 0x28);
    npages = rd_u32(d + le + 0x14);
    last_page = rd_u32(d + le + 0x2C);
    data_pages = rd_u32(d + le + 0x80) + img->stub_offset;
    if (page_size == 0 || page_size > 0x10000u || npages == 0 || npages > 0x10000u) {
        if (err && errcap)
            snprintf(err, errcap, "%s: implausible page size %u / count %u",
                     path, (unsigned)page_size, (unsigned)npages);
        sc3_le_free(img);
        return -1;
    }
    img->page_size = page_size;
    img->page_count = npages;
    img->data_pages_offset = data_pages;

    ot = le + rd_u32(d + le + 0x40);
    img->object_count = (int)rd_u32(d + le + 0x44);
    pm = le + rd_u32(d + le + 0x48);
    fixpage = le + rd_u32(d + le + 0x68);
    fixrec = le + rd_u32(d + le + 0x6C);

    if (img->object_count <= 0 || img->object_count > SC3_LE_MAX_OBJECTS) {
        if (err && errcap)
            snprintf(err, errcap, "%s: %d objects", path, img->object_count);
        sc3_le_free(img);
        return -1;
    }

    /* --- pages of every object ------------------------------------------- */
    page_va = (uint32_t *)calloc(npages + 1, sizeof(uint32_t));
    if (page_va == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "out of memory");
        sc3_le_free(img);
        return -1;
    }

    for (i = 0; i < img->object_count; i++) {
        sc3_le_object *o = &img->objects[i];
        const uint8_t *ent = d + ot + (size_t)i * 24;
        uint32_t k;

        o->vsize = rd_u32(ent + 0);
        o->base = rd_u32(ent + 4);
        o->flags = rd_u32(ent + 8);
        o->first_page = rd_u32(ent + 12);
        o->page_count = rd_u32(ent + 16);
        if (o->vsize == 0 || o->page_count > npages) {
            if (err && errcap)
                snprintf(err, errcap, "%s: object %d is implausible", path, i + 1);
            free(page_va);
            sc3_le_free(img);
            return -1;
        }
        o->stored = o->page_count * page_size;
        {
            size_t alloc = (o->stored > o->vsize) ? (size_t)o->stored : (size_t)o->vsize;

            o->mem = (uint8_t *)calloc(1, alloc);
            if (o->mem == NULL) {
                if (err && errcap)
                    snprintf(err, errcap, "out of memory for object %d", i + 1);
                free(page_va);
                sc3_le_free(img);
                return -1;
            }
        }
        for (k = 0; k < o->page_count; k++) {
            uint32_t p = o->first_page + k;
            uint32_t entry_off, page_index, file_off, copy;
            const uint8_t *pe;

            if (p == 0 || p > npages)
                continue;
            /* The page map entry of this extender is a 24-bit big-endian page
             * index followed by a pad byte: le.py reads it as ">HBB" and
             * combines ((hi << 8) | lo). */
            pe = d + pm + (size_t)(p - 1) * 4;
            entry_off = ((uint32_t)pe[0] << 16) | ((uint32_t)pe[1] << 8) | (uint32_t)pe[2];
            page_index = entry_off - 1;          /* 1-based in the file */
            file_off = data_pages + page_index * page_size;
            copy = (p == npages) ? last_page : page_size;
            if (file_off + copy > size)
                copy = (uint32_t)((file_off < size) ? (size - file_off) : 0);
            if (copy > page_size)
                copy = page_size;
            if (copy != 0)
                memcpy(o->mem + (size_t)k * page_size, d + file_off, copy);
            page_va[p] = o->base + k * page_size;
        }
    }

    /* --- entry point ------------------------------------------------------ */
    {
        uint32_t eobj = rd_u32(d + le + 0x18);
        uint32_t eoff = rd_u32(d + le + 0x1C);

        img->entry_object = eobj;
        img->entry_offset = eoff;
        if (eobj >= 1 && (int)eobj <= img->object_count)
            img->entry_va = img->objects[eobj - 1].base + eoff;
    }

    /* --- fixups ----------------------------------------------------------- */
    for (i = 1; (uint32_t)i <= npages; i++) {
        uint32_t a = rd_u32(d + fixpage + (size_t)(i - 1) * 4);
        uint32_t b = rd_u32(d + fixpage + (size_t)(i - 1) * 4 + 4);
        size_t pos = (size_t)fixrec + a;
        size_t end = (size_t)fixrec + b;
        uint32_t pva = page_va[i];

        if (pva == 0 || end > size || pos > end)
            continue;
        while (pos + 2 <= end) {
            uint8_t src = d[pos];
            uint8_t flg = d[pos + 1];
            int32_t src_off;
            uint32_t target_obj;
            uint32_t target_off;
            uint32_t stype;
            uint32_t nlist = 1;
            size_t k;

            pos += 2;
            if (src & 0x20) {                       /* a list of offsets */
                if (pos + 1 > end)
                    break;
                nlist = d[pos];
                pos += 1;
                src_off = 0;
            } else {
                if (pos + 2 > end)
                    break;
                src_off = (int16_t)rd_u16(d + pos);
                pos += 2;
            }
            if ((flg & 3) != 0) {                   /* external reference */
                img->fixup_skipped++;
                break;
            }
            if (flg & 0x40) {
                if (pos + 2 > end)
                    break;
                target_obj = rd_u16(d + pos);
                pos += 2;
            } else {
                if (pos + 1 > end)
                    break;
                target_obj = d[pos];
                pos += 1;
            }
            stype = src & 0x0F;
            if (stype == 2) {                       /* 16-bit selector */
                target_off = 0;
            } else if (flg & 0x10) {
                if (pos + 4 > end)
                    break;
                target_off = rd_u32(d + pos);
                pos += 4;
            } else {
                if (pos + 2 > end)
                    break;
                target_off = rd_u16(d + pos);
                pos += 2;
            }
            if (src & 0x20) {
                if (pos + 2 * (size_t)nlist > end)
                    break;
            }
            if (target_obj < 1 || (int)target_obj > img->object_count) {
                img->fixup_bad++;
                pos += (src & 0x20) ? 2 * (size_t)nlist : 0;
                continue;
            }
            {
                uint32_t target_va = img->objects[target_obj - 1].base + target_off;

                for (k = 0; k < nlist; k++) {
                    int32_t off = src_off;
                    uint32_t src_va;

                    if (src & 0x20) {
                        off = (int16_t)rd_u16(d + pos);
                        pos += 2;
                    }
                    src_va = pva + (uint32_t)off;
                    if (stype == 7) {               /* 32-bit self-relative? no: offset32 */
                        uint8_t buf[4];

                        buf[0] = (uint8_t)(target_va & 0xFF);
                        buf[1] = (uint8_t)((target_va >> 8) & 0xFF);
                        buf[2] = (uint8_t)((target_va >> 16) & 0xFF);
                        buf[3] = (uint8_t)((target_va >> 24) & 0xFF);
                        if (le_put(img, src_va, buf, 4) != 0)
                            img->fixup_bad++;
                        else
                            img->fixup_count++;
                    } else if (stype == 8) {        /* 32-bit relative */
                        uint32_t rel = target_va - (src_va + 4);
                        uint8_t buf[4];

                        buf[0] = (uint8_t)(rel & 0xFF);
                        buf[1] = (uint8_t)((rel >> 8) & 0xFF);
                        buf[2] = (uint8_t)((rel >> 16) & 0xFF);
                        buf[3] = (uint8_t)((rel >> 24) & 0xFF);
                        if (le_put(img, src_va, buf, 4) != 0)
                            img->fixup_bad++;
                        else {
                            img->fixup_count++;
                            img->rel32_count++;
                        }
                    } else if (stype == 2) {        /* 16-bit selector: nothing to patch */
                        img->fixup_count++;
                    } else {
                        img->fixup_skipped++;
                    }
                }
            }
        }
    }

    free(page_va);
    SC3_UNUSED(set_error);
    return 0;
}

void sc3_le_free(sc3_le_image *img)
{
    int i;

    if (img == NULL)
        return;
    for (i = 0; i < img->object_count; i++) {
        free(img->objects[i].mem);
        img->objects[i].mem = NULL;
    }
    free(img->file);
    memset(img, 0, sizeof(*img));
}
