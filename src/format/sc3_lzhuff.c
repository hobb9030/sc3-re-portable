/* LZ + canonical Huffman decompressor - a C port of Tools/sc3_formats/lzhuff.py.
 *
 * Everything here follows that file function by function, because it is the
 * only description of the codec that is both complete and verified against the
 * game's data:
 *
 *   read_huff_lens   <- FUN_0008e920   code lengths, 3 bits with a 7 -> ... extension
 *   read_c_lens      <- FUN_0008ea08   literal/length lengths via the pt table (escapes 0/1/2)
 *   read_block_header                  u16 numcodes + the three tables
 *   decompress                         the token loop
 *   BitReader                          MSB-first bit stream
 *   Huffman                            canonical codes from code lengths
 *
 * Kept deliberately close to the Python: same names, same order, same corner
 * cases.  The self tests hash the output and compare with the Python hashes.
 */
#include "sc3/sc3_lzhuff.h"

#include <string.h>

#define LZH_MAX_LEN     32      /* the longest Huffman code the format can build  */
#define LZH_MAX_SYMBOLS 0x200   /* 0x1FE literal/length symbols                  */
#define LZH_MAX_DIST    0x20

/* --- bit reader ----------------------------------------------------------- */
typedef struct bit_reader {
    const uint8_t *data;
    size_t size;
    size_t pos;
    uint64_t buf;
    int bits;
    int error;
} bit_reader;

static void br_init(bit_reader *br, const uint8_t *data, size_t size, size_t pos)
{
    memset(br, 0, sizeof(*br));
    br->data = data;
    br->size = size;
    br->pos = pos;
}

static void br_fill(bit_reader *br, int want)
{
    while (br->bits < want) {
        if (br->pos >= br->size) {
            br->error = 1;
            return;
        }
        br->buf = (br->buf << 8) | (uint64_t)br->data[br->pos++];
        br->bits += 8;
    }
}

static uint32_t br_peek(bit_reader *br, int nbits)
{
    if (nbits <= 0)
        return 0;
    br_fill(br, nbits);
    if (br->error)
        return 0;
    return (uint32_t)((br->buf >> (br->bits - nbits)) & (((uint64_t)1 << nbits) - 1));
}

static void br_consume(bit_reader *br, int nbits)
{
    if (nbits <= 0)
        return;
    br_fill(br, nbits);
    if (br->error)
        return;
    br->bits -= nbits;
    br->buf &= ((uint64_t)1 << br->bits) - 1;
}

static uint32_t br_read(bit_reader *br, int nbits)
{
    uint32_t v = br_peek(br, nbits);

    br_consume(br, nbits);
    return v;
}

static int br_bit(bit_reader *br)
{
    return (int)br_read(br, 1);
}

/* --- canonical Huffman ---------------------------------------------------- */
typedef struct huffman {
    int constant;                               /* >= 0: every symbol decodes to it */
    int maxlen;
    int count[LZH_MAX_LEN + 2];
    int first_code[LZH_MAX_LEN + 2];
    int first_index[LZH_MAX_LEN + 2];
    unsigned short symbols[LZH_MAX_SYMBOLS];
    int nsym;
} huffman;

static void huffman_build(huffman *h, const unsigned char *lens, int n, int constant)
{
    int i, len, code, idx;

    memset(h, 0, sizeof(*h));
    h->constant = constant;
    if (constant >= 0)
        return;
    if (n > LZH_MAX_SYMBOLS)
        n = LZH_MAX_SYMBOLS;

    h->maxlen = 0;
    for (i = 0; i < n; i++)
        if (lens[i] > h->maxlen)
            h->maxlen = lens[i];
    if (h->maxlen > LZH_MAX_LEN)
        h->maxlen = LZH_MAX_LEN;
    for (i = 0; i < n; i++)
        if (lens[i] > 0)
            h->count[lens[i]]++;

    code = 0;
    idx = 0;
    for (len = 1; len <= h->maxlen; len++) {
        code = (code + h->count[len - 1]) << 1;
        h->first_code[len] = code;
        h->first_index[len] = idx;
        idx += h->count[len];
    }
    idx = 0;
    for (len = 1; len <= h->maxlen; len++)
        for (i = 0; i < n; i++)
            if (lens[i] == len)
                h->symbols[idx++] = (unsigned short)i;
    h->nsym = idx;
}

static int huffman_decode(const huffman *h, bit_reader *br)
{
    int len;
    int code = 0;

    if (h->constant >= 0)
        return h->constant;
    for (len = 1; len <= h->maxlen; len++) {
        int off;

        code = (code << 1) | br_bit(br);
        if (br->error)
            return -1;
        off = code - h->first_code[len];
        if (off >= 0 && off < h->count[len])
            return h->symbols[h->first_index[len] + off];
    }
    return -1;
}

/* --- block header --------------------------------------------------------- */
/* FUN_0008e920: `count` code lengths of `nbits` bits each, with the 7 -> ...
 * extension and, after the `skip_at`-th value, a 2-bit run of zeros. */
static int read_huff_lens(bit_reader *br, unsigned char *lens, int count, int nbits, int skip_at,
                          int *constant)
{
    int n;
    int i;

    memset(lens, 0, (size_t)count);
    *constant = -1;
    n = (int)br_read(br, nbits);
    if (br->error)
        return -1;
    if (n == 0) {
        *constant = (int)br_read(br, nbits);
        return br->error ? -1 : 0;
    }
    i = 0;
    while (i < n) {
        int v;
        int idx;

        v = (int)br_peek(br, 3);
        if (v < 7) {
            br_consume(br, 3);
        } else if ((br_peek(br, 4) & 1) == 0) {
            v = 7;
            br_consume(br, 4);
        } else {
            idx = 3;
            while ((br_peek(br, idx + 1) & 1) == 1 && idx < LZH_MAX_LEN) {
                idx++;
                if (br->error)
                    break;
            }
            v = idx + 4;
            br_consume(br, idx + 1);
        }
        if (br->error)
            return -1;
        if (i < count)
            lens[i] = (unsigned char)(v > 255 ? 255 : v);
        i++;
        if (skip_at > 0 && i == skip_at) {
            int skip = (int)br_read(br, 2);

            if (br->error)
                return -1;
            i += skip;
        }
    }
    return 0;
}

/* FUN_0008ea08: the literal/length lengths, coded with the pt table; symbols
 * 0/1/2 are runs of zeros. */
static int read_c_lens(bit_reader *br, const huffman *pt, unsigned char *lens, int count,
                       int *constant)
{
    int n;
    int i;

    memset(lens, 0, (size_t)count);
    *constant = -1;
    n = (int)br_read(br, 9);
    if (br->error)
        return -1;
    if (n == 0) {
        *constant = (int)br_read(br, 9);
        return br->error ? -1 : 0;
    }
    i = 0;
    while (i < n) {
        int sym = huffman_decode(pt, br);

        if (sym < 0)
            return -1;
        if (sym < 3) {
            int run = (sym == 0) ? 1 : (sym == 1) ? (int)br_read(br, 4) + 3
                                                  : (int)br_read(br, 9) + 0x14;

            if (br->error)
                return -1;
            i += run;
        } else {
            if (i < count)
                lens[i] = (unsigned char)(sym - 2);
            i++;
        }
    }
    return 0;
}

/* --- the token loop ------------------------------------------------------- */
int sc3_lzhuff_decompress(const uint8_t *data, size_t size, size_t pos,
                          uint8_t *out, size_t out_size)
{
    bit_reader br;
    unsigned char pt_lens[0x13];
    unsigned char c_lens[LZH_MAX_SYMBOLS];
    unsigned char d_lens[0x0D];
    huffman pt;
    huffman c;
    huffman d;
    size_t produced = 0;

    if (data == NULL || out == NULL || pos > size)
        return -1;
    br_init(&br, data, size, pos);

    while (produced < out_size) {
        int pt_const, c_const, d_const;
        int numcodes;
        int k;

        numcodes = (int)br_read(&br, 16);
        if (br.error)
            return -1;

        if (read_huff_lens(&br, pt_lens, (int)sizeof(pt_lens), 5, 3, &pt_const) != 0)
            return -1;
        huffman_build(&pt, pt_lens, (int)sizeof(pt_lens), pt_const);
        if (read_c_lens(&br, &pt, c_lens, (int)sizeof(c_lens), &c_const) != 0)
            return -1;
        huffman_build(&c, c_lens, (int)sizeof(c_lens), c_const);
        if (read_huff_lens(&br, d_lens, (int)sizeof(d_lens), 4, -1, &d_const) != 0)
            return -1;
        huffman_build(&d, d_lens, (int)sizeof(d_lens), d_const);

        if (numcodes == 0)
            numcodes = 0x10000;

        for (k = 0; k < numcodes && produced < out_size; k++) {
            int sym = huffman_decode(&c, &br);

            if (sym < 0)
                return -1;
            if (sym <= 0xFF) {
                out[produced++] = (uint8_t)sym;
            } else {
                int length = sym - 0xFD;
                int dsym = huffman_decode(&d, &br);
                uint32_t value = 0;
                uint32_t back;
                int j;

                if (dsym < 0)
                    return -1;
                if (dsym != 0) {
                    value = ((uint32_t)1 << (dsym - 1)) + br_read(&br, dsym - 1);
                    if (br.error)
                        return -1;
                }
                back = value + 1;
                for (j = 0; j < length && produced < out_size; j++) {
                    out[produced] = (back <= produced) ? out[produced - back] : 0;
                    produced++;
                }
            }
        }
    }
    return (produced == out_size) ? 0 : -2;
}
