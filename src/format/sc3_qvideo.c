/* The `.Q` frame decoder: see sc3_qvideo.h.
 *
 * A port of `Tools/sc3_formats/q_decode.py`'s `QDecoder`, which is a port of the
 * game's own `q_frame_decode` (0x75E60) verified frame for frame against the
 * real code running under the Ghidra emulator (`QOracle.java`).  The comments
 * name the machine-code addresses the Python names, so the three can be read
 * side by side: this file, the Python and `sc3analysis/decomp/q_decoder.asm`.
 *
 * The one thing that makes this decoder strange, and worth knowing before
 * reading it: the whole position of the frame is *one* 32-bit counter `ctr` -
 * bits 0..15 the flat cell index, 16..23 the rows left, 24..31 `w-1-col` -
 * and the "register" `esi` carries a *source address* from one command to the
 * next (a copy leaves the source of its last cell there, and the mask commands
 * read their patterns from it).
 */
#include "sc3/sc3_qvideo.h"

#include <string.h>

#define M32 0xFFFFFFFFu

/* --- the two mask tables (0xDCE5C / 0xDCA5C) ---------------------------- */
/* 256 dwords: byte k is 0xFF when bit (bit0-k) of the pattern byte is set -
 * byte 0 being the cell's *left* pixel.  MaskHi covers rows 0 and 2 (bits 7..4
 * of the pattern), MaskLo rows 1 and 3 (bits 3..0). */
static uint32_t mask_hi[256];
static uint32_t mask_lo[256];
static int tables_built;

static void build_mask(uint32_t *tab, int bit0)
{
    int v, k;

    for (v = 0; v < 256; v++) {
        uint32_t w = 0;

        for (k = 0; k < 4; k++)
            if ((v >> (bit0 - k)) & 1)
                w |= 0xFFu << (8 * k);
        tab[v] = w;
    }
}

static void build_tables(void)
{
    if (tables_built)
        return;
    build_mask(mask_hi, 7);     /* 0xDCE5C: rows 0 and 2, pattern bits 7..4 */
    build_mask(mask_lo, 3);     /* 0xDCA5C: rows 1 and 3, pattern bits 3..0 */
    tables_built = 1;
}

static uint32_t expand8(uint32_t b)
{
    return (b & 0xFFu) * 0x01010101u;
}

/* A cell's row: the pixel is B where the pattern bit is set, A otherwise. */
static uint32_t blend(uint32_t mask, uint32_t a, uint32_t b)
{
    return (mask & expand8(a ^ b)) ^ expand8(a);
}

/* --- reading ------------------------------------------------------------ */
static uint8_t u8at(const sc3_q_decoder *d, int32_t i)
{
    return (i >= 0 && (uint32_t)i < d->data_len) ? d->data[i] : 0;
}

static uint32_t u16at(const sc3_q_decoder *d, int32_t i)
{
    return (uint32_t)u8at(d, i) | ((uint32_t)u8at(d, i + 1) << 8);
}

static uint32_t u32at(const sc3_q_decoder *d, int32_t i)
{
    return (uint32_t)u8at(d, i) | ((uint32_t)u8at(d, i + 1) << 8)
           | ((uint32_t)u8at(d, i + 2) << 16) | ((uint32_t)u8at(d, i + 3) << 24);
}

static uint8_t pattern_at(sc3_q_decoder *d, uint32_t idx)
{
    if (idx >= 256)
        d->stats.hi_pattern++;
    return idx < d->patterns_len ? d->patterns[idx] : 0;
}

/* --- the surface -------------------------------------------------------- */
static uint32_t rd32(sc3_q_decoder *d, int64_t addr, const sc3_q_surface *s)
{
    const uint8_t *b;

    if (s == NULL)
        s = d->frame;
    if (addr < 0 || addr + 4 > (int64_t)s->size) {
        /* the original reads a not-yet-drawn or foreign place; in DOS that is 0 */
        d->stats.out_of_surface++;
        return 0;
    }
    b = s->pixels + addr;
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16)
           | ((uint32_t)b[3] << 24);
}

static void wr32(sc3_q_decoder *d, int64_t addr, uint32_t val)
{
    uint8_t *b;

    if (addr < 0 || addr + 4 > (int64_t)d->frame->size) {
        d->stats.out_of_surface++;
        return;
    }
    b = d->frame->pixels + addr;
    b[0] = (uint8_t)val;
    b[1] = (uint8_t)(val >> 8);
    b[2] = (uint8_t)(val >> 16);
    b[3] = (uint8_t)(val >> 24);
}

/* A cell is a dword on each of four rows, 0x280 bytes apart. */
static const uint32_t cell_rows[4] = { 0, 0x280, 0x500, 0x780 };

/* Copies a 4x4 cell and, like `movsd`, leaves `esi` at src + 4. */
static void copy_cell(sc3_q_decoder *d, int64_t dst, int64_t src, const sc3_q_surface *s)
{
    const uint8_t *b;
    int r;

    if (s == NULL)
        s = d->frame;
    if (src < 0 || src + 0x784 > (int64_t)s->size) {
        d->stats.out_of_surface++;
        for (r = 0; r < 4; r++)
            wr32(d, dst + cell_rows[r], 0);
        d->esi = (uint32_t)(src + 4);
        return;
    }
    b = s->pixels;
    for (r = 0; r < 4; r++) {
        int64_t a = dst + cell_rows[r];

        if (a >= 0 && a + 4 <= (int64_t)d->frame->size)
            memcpy(d->frame->pixels + a, b + src + cell_rows[r], 4);
        else
            d->stats.out_of_surface++;
    }
    d->esi = (uint32_t)(src + 4);
}

/* A row of n cells; `esi` ends at src + 0x780 + 4n (as 0x763E0 leaves it). */
static void copy_run(sc3_q_decoder *d, int64_t dst, int64_t src, uint32_t n,
                     const sc3_q_surface *s)
{
    uint32_t k;

    for (k = 0; k < n; k++)
        copy_cell(d, dst + 4 * (int64_t)k, src + 4 * (int64_t)k, s);
    d->esi = (uint32_t)(src + 0x780 + 4 * (int64_t)n);
}

/* --- the state machine's sites ------------------------------------------ */
/* The eleven entry points of the unrolled loop (0x75E90 .. 0x77780): each has
 * its own table of handlers, and which one is reached is decided by the command
 * that ran before.  Q_NONE ends the decode. */
enum { Q_A, Q_B, Q_C, Q_D, Q_E, Q_F, Q_G, Q_H, Q_I, Q_J, Q_K, Q_NONE };

/* --- the cell counter --------------------------------------------------- */
static int row_step(sc3_q_decoder *d)
{
    d->ctr = (d->ctr + d->rowstep) & M32;
    if ((d->ctr & 0xFF0000u) == 0)
        return 0;
    d->dest = d->rowptr;
    d->rowptr += 0xA00;
    return 1;
}

static int tail_single(sc3_q_decoder *d, int site)
{
    int borrow = d->ctr < 0xFFFFFFu;

    d->ctr = (d->ctr - 0xFFFFFFu) & M32;
    if (!borrow)
        return site;
    return row_step(d) ? Q_A : Q_NONE;
}

static int tail_multi(sc3_q_decoder *d, int site)
{
    if (d->ctr < 0xFF000000u)
        return site;
    return row_step(d) ? Q_A : Q_NONE;
}

static void add_cells(sc3_q_decoder *d, uint32_t n)
{
    d->ctr = (d->ctr & 0xFFFF0000u) | ((d->ctr + n) & 0xFFFFu);
}

/* `sub ebp, n<<24` + `add bp, n`: n cells accounted for in bulk. */
static void take_cells(sc3_q_decoder *d, uint32_t n)
{
    d->ctr = (d->ctr - (n << 24)) & M32;
    add_cells(d, n);
}

static int64_t cell_addr(sc3_q_decoder *d, int32_t x, int base)
{
    int64_t i = (int64_t)x + base;

    if (i < 0 || i >= (int64_t)d->n) {
        /* the original reads a dword from the byte before the table (0x102314 -
         * the end of the pattern table); in DOS that is outside the frame and
         * reads as zeros, so -1 is "unreadable". */
        d->stats.out_of_surface++;
        return -1;
    }
    return (i / d->w) * 0xA00 + (i % d->w) * 4;
}

static int64_t prev_addr(const sc3_q_decoder *d, uint32_t idx)
{
    idx &= 0xFFFFu;
    return ((int64_t)(idx / (uint32_t)d->w)) * 0xA00 + (idx % (uint32_t)d->w) * 4;
}

/* --- the commands ------------------------------------------------------- */

enum {
    HQ_FILL, HQ_SKIPN, HQ_RUNC_ABS, HQ_RUNC_ABS2, HQ_RUNC_PLUS, HQ_RUNC_PLUS2,
    HQ_RUNC_REL, HQ_RUNC_REL2, HQ_RUNC_PREV, HQ_SKIP1, HQ_MASKFILL, HQ_RUNC_U16,
    HQ_RAWMASK, HQ_MASKED2, HQ_FILLRUN, HQ_DELTA, HQ_C0, HQ_C2, HQ_C4, HQ_C5,
    HQ_C6, HQ_C7
};

/* case 1 and case 3 of each site's table (0xDC8DC .. 0xDCA1C). */
static const int site_case1[SC3_Q_STATES] = {
    HQ_FILL,       HQ_SKIPN,      HQ_RUNC_ABS,   HQ_RUNC_PLUS,  HQ_RUNC_REL,
    HQ_RUNC_PREV,  HQ_SKIP1,      HQ_MASKFILL,   HQ_FILL,       HQ_FILL,
    HQ_FILL
};
static const int site_case3[SC3_Q_STATES] = {
    HQ_DELTA,      HQ_DELTA,      HQ_RUNC_ABS2,  HQ_RUNC_PLUS2, HQ_RUNC_REL2,
    HQ_DELTA,      HQ_DELTA,      HQ_RUNC_U16,   HQ_RAWMASK,    HQ_MASKED2,
    HQ_FILLRUN
};

/* The four rows of a cell from the colours in the context of the last ordinary
 * cell and two pattern bytes (the "direct patterns" commands). */
static void blend_rows(sc3_q_decoder *d, int64_t addr, uint32_t p01, uint32_t p23)
{
    uint32_t a = d->ctx_a;
    uint32_t b = d->ctx_b;

    wr32(d, addr, blend(mask_hi[p01], a, b));
    wr32(d, addr + 0x280, blend(mask_lo[p01], a, b));
    wr32(d, addr + 0x500, blend(mask_hi[p23], a, b));
    wr32(d, addr + 0x780, blend(mask_lo[p23], a, b));
}

/* A cell painted with two flat colours: rows 0/1 in c01, rows 2/3 in c23. */
static void flat_cell(sc3_q_decoder *d, int64_t addr, uint32_t c01, uint32_t c23)
{
    uint32_t v1 = expand8(c01);
    uint32_t v2 = expand8(c23);

    wr32(d, addr, v1);
    wr32(d, addr + 0x280, v1);
    wr32(d, addr + 0x500, v2);
    wr32(d, addr + 0x780, v2);
}

/* 0x76060: case 7 - skip one cell, one byte. */
static int h_c7(sc3_q_decoder *d)
{
    d->dp += 1;
    d->dest += 4;
    return tail_single(d, Q_B);
}

/* 0x77BA0: skip one cell, two bytes. */
static int h_skip1(sc3_q_decoder *d)
{
    d->dp += 2;
    d->dest += 4;
    return tail_single(d, Q_A);
}

/* 0x76090: skip N cells. */
static int h_skipn(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);

    take_cells(d, n);
    d->dest += 4 * n;
    d->dp += 2;
    return tail_multi(d, Q_A);
}

/* 0x75FD0: fill N cells with the pattern of the cell before the counter. */
static int h_fill(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    int64_t src;
    uint32_t d0, d1, d2, d3, k;

    d->ctr = (d->ctr - (n << 24)) & M32;
    src = cell_addr(d, (int32_t)(d->ctr & 0xFFFFu), -1);
    add_cells(d, n);
    d->dp += 2;
    d->esi = d->dest;
    d0 = rd32(d, src, NULL);
    d1 = rd32(d, src + 0x280, NULL);
    d2 = rd32(d, src + 0x500, NULL);
    d3 = rd32(d, src + 0x780, NULL);
    for (k = 0; k < n; k++) {
        int64_t base = (int64_t)d->dest + 4 * (int64_t)k;

        wr32(d, base, d0);
        wr32(d, base + 0x280, d1);
        wr32(d, base + 0x500, d2);
        wr32(d, base + 0x780, d3);
    }
    d->dest += 4 * n;
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x763E0: N cells copied from the cell `dist` before the counter's index. */
static int h_runc_abs(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t dist = u8at(d, d->dp - 1);
    int64_t src;

    d->ctr = (d->ctr - (n << 24)) & M32;
    src = cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) - dist), -1);
    add_cells(d, n);
    d->dp += 2;
    copy_run(d, d->dest, src, n, NULL);
    d->dest += 4 * n;
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x766B0: N cells copied from `dist` *after* the counter's index. */
static int h_runc_plus(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t dist = u8at(d, d->dp - 1);
    int64_t src;

    d->ctr = (d->ctr - (n << 24)) & M32;
    src = cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) + dist), 1);
    add_cells(d, n);
    d->dp += 2;
    copy_run(d, d->dest, src, n, NULL);
    d->dest += 4 * n;
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x76970: N cells copied from `dest + offsets[dist]` (the 0xDD25C table). */
static int h_runc_rel(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t dist = u8at(d, d->dp - 1);
    int64_t src;

    take_cells(d, n);
    src = (int64_t)d->dest + (d->offs != NULL ? d->offs[dist] : 0);
    d->dp += 2;
    copy_run(d, d->dest, src, n, NULL);
    d->dest += 4 * n;
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x762C0: two cells from the header {0xFB, N, d0, d1}, then one byte each. */
static int h_runc_abs2(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left;
    uint32_t d0, d1, dist;

    d->ctr = (d->ctr - (n << 24)) & M32;
    d->dp += 4;
    d0 = u8at(d, d->dp - 2);
    d1 = u8at(d, d->dp - 1);
    copy_cell(d, d->dest, cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) - d0), -1), NULL);
    copy_cell(d, d->dest + 4, cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) - d1), 0), NULL);
    add_cells(d, 2);
    d->dest += 8;
    left = (n - 2) & 0xFFu;
    while (left) {
        dist = u8at(d, d->dp);
        d->dp += 1;
        copy_cell(d, d->dest, cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) - dist), -1), NULL);
        add_cells(d, 1);
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x76590: two cells via tab[idx+d+1] / tab[idx+d+2], then one byte each. */
static int h_runc_plus2(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left;
    uint32_t d0, d1, dist;

    d->ctr = (d->ctr - (n << 24)) & M32;
    d->dp += 4;
    d0 = u8at(d, d->dp - 2);
    d1 = u8at(d, d->dp - 1);
    copy_cell(d, d->dest, cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) + d0), 1), NULL);
    copy_cell(d, d->dest + 4, cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) + d1), 2), NULL);
    add_cells(d, 2);
    d->dest += 8;
    left = (n - 2) & 0xFFu;
    while (left) {
        dist = u8at(d, d->dp);
        d->dp += 1;
        copy_cell(d, d->dest, cell_addr(d, (int32_t)((d->ctr & 0xFFFFu) + dist), 1), NULL);
        add_cells(d, 1);
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x76860: two cells via the 0xDD25C table, then one byte each. */
static int h_runc_rel2(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left;
    uint32_t d0, d1, idx;

    take_cells(d, n);
    d->dp += 4;
    d0 = u8at(d, d->dp - 2);
    d1 = u8at(d, d->dp - 1);
    copy_cell(d, d->dest, (int64_t)d->dest + (d->offs != NULL ? d->offs[d0] : 0), NULL);
    copy_cell(d, d->dest + 4, (int64_t)d->dest + (d->offs != NULL ? d->offs[d1] : 0), NULL);
    d->dest += 8;
    left = (n - 2) & 0xFFu;
    while (left) {
        idx = u8at(d, d->dp);
        d->dp += 1;
        copy_cell(d, d->dest, (int64_t)d->dest + (d->offs != NULL ? d->offs[idx] : 0), NULL);
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x76C00: N cells copied out of the *previous* frame at the counter's index. */
static int h_runc_prev(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    int64_t src;

    d->ctr = (d->ctr - (n << 24)) & M32;
    src = prev_addr(d, d->ctr & 0xFFFFu);
    add_cells(d, n);
    d->dp += 2;
    copy_run(d, d->dest, src, n, d->prev);
    d->dest += 4 * n;
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x77040: fill N cells with the "top-left" dwords of the previous frame. */
static int h_maskfill(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    int64_t src;
    uint32_t d0, d1, d2, d3, k;

    take_cells(d, n);
    d->dp += 2;
    src = (int64_t)d->esi;
    d0 = rd32(d, src - 4, d->prev);
    d1 = rd32(d, src + 0x27C, d->prev);
    d2 = rd32(d, src + 0x4FC, d->prev);
    d3 = rd32(d, src + 0x77C, d->prev);
    for (k = 0; k < n; k++) {
        int64_t base = (int64_t)d->dest + 4 * (int64_t)k;

        wr32(d, base, d0);
        wr32(d, base + 0x280, d1);
        wr32(d, base + 0x500, d2);
        wr32(d, base + 0x780, d3);
    }
    d->dest += 4 * n;
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x76F30: header {0xFB, N, u16, u16}, then one u16 index per cell. */
static int h_runc_u16(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left;

    take_cells(d, n);
    d->dp += 6;
    copy_cell(d, d->dest, cell_addr(d, (int32_t)u16at(d, d->dp - 4), 0), NULL);
    copy_cell(d, d->dest + 4, cell_addr(d, (int32_t)u16at(d, d->dp - 2), 0), NULL);
    d->dest += 8;
    left = (n - 2) & 0xFFu;
    while (left) {
        copy_cell(d, d->dest, cell_addr(d, (int32_t)u16at(d, d->dp), 0), NULL);
        d->dp += 2;
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x77180: header {0xFB, N, p23, p01, p23, p01}, then two bytes per cell. */
static int h_rawmask(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left;

    take_cells(d, n);
    d->dp += 6;
    blend_rows(d, d->dest, u8at(d, d->dp - 3), u8at(d, d->dp - 4));
    d->dest += 4;
    blend_rows(d, d->dest, u8at(d, d->dp - 1), u8at(d, d->dp - 2));
    d->dest += 4;
    left = (n - 2) & 0xFFu;
    while (left) {
        blend_rows(d, d->dest, u8at(d, d->dp + 1), u8at(d, d->dp));
        d->dp += 2;
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x773A0: header {0xFB, N, P} (four bytes when P & 0x80), then one byte each. */
static int h_masked2(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t first, p, left;

    take_cells(d, n);
    d->dp += 2;
    first = u8at(d, d->dp);
    if (first & 0x80u) {
        blend_rows(d, d->dest, u8at(d, d->dp + 1), first);
        d->dp += 2;
    } else {
        blend_rows(d, d->dest, pattern_at(d, 2 * first + 1), pattern_at(d, 2 * first));
        d->dp += 1;
    }
    d->dest += 4;
    left = (n - 1) & 0xFFu;
    while (left) {
        p = u8at(d, d->dp);
        if (p & 0x80u) {
            blend_rows(d, d->dest, u8at(d, d->dp + 1), p);
            d->dp += 2;
        } else {
            blend_rows(d, d->dest, pattern_at(d, 2 * p + 1), pattern_at(d, 2 * p));
            d->dp += 1;
        }
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x77830: two cells from the header {0xFB, N, c23, c01}, then one byte each. */
static int h_fillrun(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left, c;

    take_cells(d, n);
    d->dp += 4;
    flat_cell(d, d->dest, u8at(d, d->dp - 1), u8at(d, d->dp - 2));
    d->dest += 8;
    left = (n - 2) & 0xFFu;
    while (left) {
        c = u8at(d, d->dp);
        d->dp += 1;
        flat_cell(d, d->dest, c, c);
        d->dest += 4;
        left = (left - 1) & 0xFFu;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x77910 (case 3 of a delta): {0xFB, N} + N records, each either 16 bytes of
 * pixels or a compact record of 2- or 3-bit palette indices. */
static int h_delta(sc3_q_decoder *d)
{
    uint32_t n = u8at(d, d->dp + 1);
    uint32_t left;

    take_cells(d, n);
    d->dp += 2;
    left = n;
    for (;;) {
        uint32_t v = u32at(d, d->dp);

        if ((v & 0xFFu) >= 0xF8u) {
            uint32_t sub = v & 7u;
            int bits;

            if (sub == 0 || sub == 7) {         /* skip a cell: the series ends */
                d->dp += 2;
                d->dest += 4;
                return tail_single(d, Q_A);
            }
            bits = (sub == 1 || sub == 2) ? 2 : 3;
            {
                uint32_t k = v & 7u;
                uint32_t src, src2 = 0;
                uint32_t base;
                int r, kk;

                if (bits == 2) {
                    d->dp += 5;
                    src = u32at(d, d->dp - 4);
                } else {
                    d->dp += 7;
                    src = u32at(d, d->dp - 6);
                    src2 = u32at(d, d->dp - 3);
                }
                base = d->dp;
                for (r = 0; r < 4; r++) {
                    uint32_t val = 0;

                    for (kk = 0; kk < 4; kk++) {
                        uint32_t j = (uint32_t)(4 * r + kk);
                        uint32_t idx = (bits == 2)
                                           ? ((src >> (2 * j)) & 3u)
                                           : (((j < 8 ? src : src2) >> (3 * (j % 8))) & 7u);

                        val |= (uint32_t)u8at(d, (int32_t)(base + idx)) << (8 * kk);
                    }
                    wr32(d, (int64_t)d->dest + cell_rows[r], val);
                }
                d->dp += 2 + k;
                d->dest += 4;
            }
        } else {
            wr32(d, d->dest, v);
            wr32(d, d->dest + 0x280, u32at(d, d->dp + 4));
            wr32(d, d->dest + 0x500, u32at(d, d->dp + 8));
            wr32(d, d->dest + 0x780, u32at(d, d->dp + 12));
            d->dp += 16;
            d->dest += 4;
        }
        left = (left - 1) & 0xFFu;
        if (!left)
            break;
    }
    d->stats.cells += n;
    return tail_multi(d, Q_A);
}

/* 0x76A00 (case 0): a sub-opcode in the second byte. */
static int h_c0(sc3_q_decoder *d)
{
    uint32_t sub;

    d->esi = (uint32_t)prev_addr(d, d->ctr & 0xFFFFu);
    sub = u8at(d, d->dp + 1);
    if (sub == 0xFBu) {                          /* 0x76B10: 16 bytes of pixels */
        int r;

        for (r = 0; r < 4; r++) {
            uint32_t old = rd32(d, (int64_t)d->esi + cell_rows[r], d->prev);
            uint32_t val = 0;
            int k;

            for (k = 0; k < 4; k++) {
                uint32_t db = u8at(d, d->dp + 2 + 4 * r + k);
                uint32_t pb = (old >> (8 * k)) & 0xFFu;

                val |= (db == 0xF8u ? pb : db) << (8 * k);
            }
            wr32(d, (int64_t)d->dest + cell_rows[r], val);
        }
        d->dest += 4;
        d->dp += 0x12;
        d->stats.cells += 1;
        return tail_single(d, Q_G);
    }
    if (sub == 0xF8u) {                          /* a copy of the previous frame's cell */
        copy_cell(d, d->dest, (int64_t)d->esi, d->prev);
        d->dp += 2;
        return tail_single(d, Q_F);
    }
    {
        /* 0x76A70: {0xF8, c, p23, p01} - repaint by mask over the previous frame */
        uint32_t c = u8at(d, d->dp + 1);
        uint32_t p23 = u8at(d, d->dp + 2);
        uint32_t p01 = u8at(d, d->dp + 3);
        uint32_t cc = expand8(c);
        int64_t src = (int64_t)d->esi;

        wr32(d, d->dest, (mask_hi[p01] & (rd32(d, src, d->prev) ^ cc)) ^ cc);
        wr32(d, d->dest + 0x280, (mask_lo[p01] & (rd32(d, src + 0x280, d->prev) ^ cc)) ^ cc);
        wr32(d, d->dest + 0x500, (mask_hi[p23] & (rd32(d, src + 0x500, d->prev) ^ cc)) ^ cc);
        wr32(d, d->dest + 0x780, (mask_lo[p23] & (rd32(d, src + 0x780, d->prev) ^ cc)) ^ cc);
        d->ctx_a = d->ctx_b = c;
        d->dp += 4;
        d->dest += 4;
        d->stats.cells += 1;
        return tail_single(d, Q_G);
    }
}

/* 0x76E10 (case 2): {0xFA, u16 idx} - a copy of tab[idx]. */
static int h_c2(sc3_q_decoder *d)
{
    uint32_t idx = u16at(d, d->dp + 1);

    copy_cell(d, d->dest, cell_addr(d, (int32_t)idx, 0), NULL);
    d->dp += 3;
    d->dest += 4;
    d->stats.cells += 1;
    return tail_single(d, Q_H);
}

/* 0x76740 (case 4): a copy of the cell at dest + offsets[d]. */
static int h_c4(sc3_q_decoder *d)
{
    uint32_t dist = u8at(d, d->dp + 1);
    int64_t off = d->offs != NULL ? d->offs[dist] : 0;

    copy_cell(d, d->dest, (int64_t)d->dest + off, NULL);
    d->dp += 2;
    d->dest += 4;
    d->stats.cells += 1;
    return tail_single(d, Q_E);
}

/* 0x76470 (case 5): a copy of tab[(ctr & 0xFFFF) + d + 1]. */
static int h_c5(sc3_q_decoder *d)
{
    int32_t idx = (int32_t)(d->ctr & 0xFFFFu) + (int32_t)u8at(d, d->dp + 1);

    copy_cell(d, d->dest, cell_addr(d, idx, 1), NULL);
    d->dp += 2;
    d->dest += 4;
    d->stats.cells += 1;
    return tail_single(d, Q_D);
}

/* 0x76190 (case 6): a copy of tab[(ctr & 0xFFFF) - d - 1]. */
static int h_c6(sc3_q_decoder *d)
{
    int32_t idx = (int32_t)(d->ctr & 0xFFFFu) - (int32_t)u8at(d, d->dp + 1);

    copy_cell(d, d->dest, cell_addr(d, idx, -1), NULL);
    d->dp += 2;
    d->dest += 4;
    d->stats.cells += 1;
    return tail_single(d, Q_C);
}

/* The ordinary cell: {A, B, P} (or {A, B, P23, P01} when P & 0x80), or a flat
 * fill when A == B. */
static int h_normal(sc3_q_decoder *d)
{
    uint32_t b0 = u8at(d, d->dp);
    uint32_t b1 = u8at(d, d->dp + 1);

    if (b1 == b0) {
        uint32_t v = expand8(b0);

        wr32(d, d->dest, v);
        wr32(d, d->dest + 0x280, v);
        wr32(d, d->dest + 0x500, v);
        wr32(d, d->dest + 0x780, v);
        d->dp += 2;
        d->dest += 4;
        d->stats.cells += 1;
        d->ctx_a = d->ctx_b = b0;
        d->esi = 0;
        return tail_single(d, Q_K);
    }
    {
        uint32_t p01, p23;
        int raw = (u8at(d, d->dp + 2) & 0x80u) != 0;

        if (raw) {
            p23 = u8at(d, d->dp + 2);
            p01 = u8at(d, d->dp + 3);
            d->dp += 4;
        } else {
            uint32_t p = u8at(d, d->dp + 2);

            p01 = pattern_at(d, 2 * p + 1);
            p23 = pattern_at(d, 2 * p);
            d->dp += 3;
        }
        d->ctx_a = b0;
        d->ctx_b = b1;
        d->esi = expand8(b0 ^ b1);
        wr32(d, d->dest, blend(mask_hi[p01], b0, b1));
        wr32(d, d->dest + 0x280, blend(mask_lo[p01], b0, b1));
        wr32(d, d->dest + 0x500, blend(mask_hi[p23], b0, b1));
        wr32(d, d->dest + 0x780, blend(mask_lo[p23], b0, b1));
        d->dest += 4;
        d->stats.cells += 1;
        /* the "direct patterns" cell goes to site I (0x770D0), table 0xDC93C */
        return tail_single(d, raw ? Q_I : Q_J);
    }
}

/* --- the dispatcher ----------------------------------------------------- */
int sc3_q_decode_frame(sc3_q_decoder *d, const sc3_q_surface *frame, const sc3_q_surface *prev,
                       const uint8_t *data, size_t size, int delta, sc3_q_stats *stats)
{
    static const int global_case[8] = { HQ_C0, -1, HQ_C2, -1, HQ_C4, HQ_C5, HQ_C6, HQ_C7 };
    int site = Q_A;
    int32_t limit;
    int32_t steps = 0;

    build_tables();
    if (d == NULL || frame == NULL || frame->pixels == NULL)
        return -1;
    memset(&d->stats, 0, sizeof(d->stats));
    d->data = data;
    d->data_len = size;
    d->frame = frame;
    d->prev = (prev != NULL && prev->pixels != NULL) ? prev : frame;
    d->delta = delta;
    d->dp = 0;
    /* q_movie_open 0x60450: the counter the decoder steps down. */
    d->ctr = (((uint32_t)(d->w - 1) * 0x100u + (uint32_t)d->h) << 16) & M32;
    d->rowstep = (((uint32_t)(d->w - 1) * 0xFFFFFFu + (uint32_t)d->w + 0xFEFFFFu) & M32);
    d->dest = 0;
    d->rowptr = 0xA00;              /* [esp] when the code enters at 0x75E84 */
    d->esi = 0;
    d->ctx_a = d->ctx_b = 0;

        limit = (int32_t)(4 * size) + 4096;
    while (site != Q_NONE) {
        uint32_t op;
        int handler;

        steps++;
        if (steps > limit)
            break;
        if (d->dp < 0 || (size_t)d->dp >= size)
            break;                  /* the data ran out */
        op = u8at(d, d->dp);
        if (op >= 0xF8u) {
            uint32_t c = op & 7u;

            if (c == 1)
                handler = site_case1[site];
            else if (c == 3)
                handler = d->delta ? HQ_DELTA : site_case3[site];
            else
                handler = global_case[c];
        } else {
            handler = -1;           /* the ordinary cell */
        }
        switch (handler) {
        case HQ_FILL:     site = h_fill(d); break;
        case HQ_SKIPN:    site = h_skipn(d); break;
        case HQ_RUNC_ABS: site = h_runc_abs(d); break;
        case HQ_RUNC_ABS2: site = h_runc_abs2(d); break;
        case HQ_RUNC_PLUS: site = h_runc_plus(d); break;
        case HQ_RUNC_PLUS2: site = h_runc_plus2(d); break;
        case HQ_RUNC_REL: site = h_runc_rel(d); break;
        case HQ_RUNC_REL2: site = h_runc_rel2(d); break;
        case HQ_RUNC_PREV: site = h_runc_prev(d); break;
        case HQ_SKIP1:    site = h_skip1(d); break;
        case HQ_MASKFILL: site = h_maskfill(d); break;
        case HQ_RUNC_U16: site = h_runc_u16(d); break;
        case HQ_RAWMASK:  site = h_rawmask(d); break;
        case HQ_MASKED2:  site = h_masked2(d); break;
        case HQ_FILLRUN:  site = h_fillrun(d); break;
        case HQ_DELTA:    site = h_delta(d); break;
        case HQ_C0:       site = h_c0(d); break;
        case HQ_C2:       site = h_c2(d); break;
        case HQ_C4:       site = h_c4(d); break;
        case HQ_C5:       site = h_c5(d); break;
        case HQ_C6:       site = h_c6(d); break;
        case HQ_C7:       site = h_c7(d); break;
        default:          site = h_normal(d); break;
        }
    }
    d->stats.consumed = (uint32_t)d->dp;
    d->stats.steps = steps;
    if (stats != NULL)
        *stats = d->stats;
    return 0;
}

void sc3_q_decoder_init(sc3_q_decoder *d, int width_blocks, int height_blocks)
{
    if (d == NULL)
        return;
    memset(d, 0, sizeof(*d));
    d->w = width_blocks > 0 ? width_blocks : 1;
    d->h = height_blocks > 0 ? height_blocks : 1;
    d->n = d->w * d->h;
}

void sc3_q_bind_offsets(sc3_q_decoder *d, const int32_t *offs)
{
    if (d != NULL)
        d->offs = offs;
}

void sc3_q_set_patterns(sc3_q_decoder *d, const uint8_t *patterns, size_t len)
{
    if (d == NULL)
        return;
    memset(d->patterns, 0, sizeof(d->patterns));
    d->patterns_len = 0;
    if (patterns == NULL || len == 0)
        return;
    if (len > sizeof(d->patterns))
        len = sizeof(d->patterns);
    memcpy(d->patterns, patterns, len);
    d->patterns_len = len;
}

/* --- the container ------------------------------------------------------ */
int sc3_q_parse_header(const uint8_t *data, size_t size, sc3_q_header *out)
{
    if (data == NULL || out == NULL || size < 26)
        return -1;
    if (((uint32_t)data[0] | ((uint32_t)data[1] << 8)) != SC3_Q_MAGIC)
        return -1;
    memset(out, 0, sizeof(*out));
    out->width_blocks = data[4];
    out->height_blocks = data[6];
    out->frames = (int)((uint32_t)data[0x0A] | ((uint32_t)data[0x0B] << 8));
    out->loop_offset = (uint32_t)data[0x0C] | ((uint32_t)data[0x0D] << 8)
                       | ((uint32_t)data[0x0E] << 16) | ((uint32_t)data[0x0F] << 24);
    out->fps = data[0x10];
    out->flags = (int)((uint32_t)data[0x12] | ((uint32_t)data[0x13] << 8));
    return 0;
}

int sc3_q_chunk_next(const uint8_t *data, size_t size, size_t *pos, sc3_q_chunk *out)
{
    uint32_t len;

    if (data == NULL || pos == NULL || out == NULL)
        return -1;
    if (*pos + 6 > size)
        return 0;
    out->op = (int)((uint32_t)data[*pos] | ((uint32_t)data[*pos + 1] << 8));
    len = (uint32_t)data[*pos + 2] | ((uint32_t)data[*pos + 3] << 8)
          | ((uint32_t)data[*pos + 4] << 16) | ((uint32_t)data[*pos + 5] << 24);
    out->len = len;
    out->off = (uint32_t)(*pos + 6);
    if (*pos + 6 + len > size)
        return -1;
    *pos = *pos + 6 + len;
    return 1;
}
