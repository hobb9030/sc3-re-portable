/* The retail CD's PVL volume: the record walk and the members' coder.
 *
 * The container and the coder are described in `sc3/sc3_pvl.h`; this file is the
 * code.  Two halves:
 *
 *   the record walk   a five-byte prologue, 48 records of 59 bytes, and the tag
 *                     0x42 whose absence ends the run (the trailer that follows
 *                     shares the same 59-byte grid but carries no names);
 *   the inflater      DEFLATE, written from RFC 1951 and nothing else - the tree
 *                     has no zlib and SOURCES.md does not allow borrowing source,
 *                     so this is the port's own arithmetic, kept in one place.
 *
 * `tools/lif_extract.py` is the oracle for the coder: it decodes the same blocks
 * with zlib and checks each against the record's CRC-32 (48 of 48 on the retail
 * disc).  The self test compares this reader against the same numbers.
 *
 * Two details of DEFLATE that are easy to get wrong and are got right here:
 *   * a STORED block starts at the next byte boundary, and the bit reader may have
 *     pre-loaded whole bytes that then belong to the block (see pvl_stored);
 *   * the FIXED Huffman tables are the *complete* ones of RFC 1951 3.2.6 - 288
 *     literal/length codes and 32 distance codes.  The two extra symbols of each
 *     alphabet are invalid, but leaving them out makes the code incomplete and
 *     every symbol after them decodes to the wrong value.
 */
#include "sc3/sc3_pvl.h"
#include "sc3/sc3_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the inflater --------------------------------------------------------- */
#define PVL_MAX_BITS 15
#define PVL_LIT_CODES 288       /* the fixed alphabet: 286 used, 2 invalid */
#define PVL_DIST_CODES 32       /* ditto: 30 used, 2 invalid              */
#define PVL_MAX_LIT 286         /* what a dynamic block may declare       */
#define PVL_MAX_DIST 30
#define PVL_CODE_CODES 19       /* the code-length alphabet               */

typedef struct pvl_bits {
    const uint8_t *data;
    size_t size;
    size_t pos;
    uint32_t buf;               /* bit accumulator, the next bit is bit 0 */
    int count;
    int error;
} pvl_bits;

typedef struct pvl_huff {
    short count[PVL_MAX_BITS + 1];  /* how many codes of each length */
    short symbol[PVL_LIT_CODES];
} pvl_huff;

static int pvl_get(pvl_bits *b, int need)
{
    /* DEFLATE packs bits least significant first, so the value of `need` bits is
     * simply the low bits of the accumulator. */
    uint32_t val;

    while (b->count < need) {
        if (b->pos >= b->size) {
            b->error = 1;
            return 0;
        }
        b->buf |= (uint32_t)b->data[b->pos++] << b->count;
        b->count += 8;
    }
    val = b->buf & ((1u << need) - 1u);
    b->buf >>= need;
    b->count -= need;
    return (int)val;
}

/* Builds the canonical code: counts first, then the symbols in code order (RFC
 * 1951 3.2.2).  Returns 0 for a complete code, < 0 for an over-subscribed one and
 * > 0 for an incomplete one (legal only where nothing needs the missing codes). */
static int pvl_build(pvl_huff *h, const short *lengths, int n)
{
    short offs[PVL_MAX_BITS + 1];
    int len;
    int sym;
    int left;

    for (len = 0; len <= PVL_MAX_BITS; len++)
        h->count[len] = 0;
    for (sym = 0; sym < n; sym++)
        h->count[lengths[sym]]++;
    if (h->count[0] == n)
        return 0;                       /* no code at all: legal for distances */

    left = 1;
    for (len = 1; len <= PVL_MAX_BITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0)
            return left;
    }
    offs[1] = 0;
    for (len = 1; len < PVL_MAX_BITS; len++)
        offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (sym = 0; sym < n; sym++)
        if (lengths[sym] != 0)
            h->symbol[offs[lengths[sym]]++] = (short)sym;
    return left;
}

static int pvl_decode(pvl_bits *b, const pvl_huff *h)
{
    int len;
    int code = 0;
    int first = 0;
    int index = 0;

    for (len = 1; len <= PVL_MAX_BITS; len++) {
        int bit = pvl_get(b, 1);

        if (b->error)
            return -1;
        code |= bit;
        if (code - h->count[len] < first)
            return h->symbol[index + (code - first)];
        index += h->count[len];
        first += h->count[len];
        first <<= 1;
        code <<= 1;
    }
    return -1;                          /* no code matched */
}

static const short pvl_len_base[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27,
    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const short pvl_len_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
    2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const short pvl_dist_base[PVL_MAX_DIST] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
    6145, 8193, 12289, 16385, 24577
};
static const short pvl_dist_extra[PVL_MAX_DIST] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
    6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

/* The literal/length and distance codes of one block, applied to `out`.
 * Returns 0 on success, -1 on a malformed or truncated stream. */
static long pvl_codes(pvl_bits *b, const pvl_huff *lit, const pvl_huff *dist,
                      uint8_t *out, size_t out_size, size_t *produced)
{
    for (;;) {
        int sym = pvl_decode(b, lit);
        int extra;
        size_t len;
        int dsym;
        int dextra;
        size_t distance;

        if (sym < 0 || b->error)
            return -1;
        if (sym < 256) {                        /* a literal */
            if (*produced >= out_size)
                return -1;
            out[(*produced)++] = (uint8_t)sym;
            continue;
        }
        if (sym == 256)                         /* end of the block */
            return 0;
        sym -= 257;
        if (sym >= 29)                          /* 286/287 are invalid */
            return -1;
        extra = pvl_get(b, pvl_len_extra[sym]);
        len = (size_t)(pvl_len_base[sym] + extra);
        dsym = pvl_decode(b, dist);
        if (dsym < 0 || dsym >= PVL_MAX_DIST || b->error)
            return -1;
        dextra = pvl_get(b, pvl_dist_extra[dsym]);
        if (b->error)
            return -1;
        distance = (size_t)(pvl_dist_base[dsym] + dextra);
        if (distance > *produced)               /* a match before the start */
            return -1;
        if (*produced + len > out_size)
            return -1;
        while (len--) {                         /* byte by byte: the ranges overlap */
            out[*produced] = out[*produced - distance];
            (*produced)++;
        }
    }
}

static long pvl_stored(pvl_bits *b, uint8_t *out, size_t out_size, size_t *produced)
{
    unsigned len;
    unsigned nlen;
    unsigned i;

    /* A stored block starts at the next byte boundary.  The accumulator may hold
     * whole bytes it has not consumed yet (a read loads 8 bits at a time), so they
     * go back to the stream; only the partial bits of the last byte are the
     * padding DEFLATE asks us to skip. */
    b->pos -= (size_t)(b->count / 8);
    b->buf = 0;
    b->count = 0;
    len = (unsigned)pvl_get(b, 16);
    nlen = (unsigned)pvl_get(b, 16);
    if (b->error || ((len ^ 0xFFFFu) != nlen))
        return -1;
    if (*produced + len > out_size)
        return -1;
    for (i = 0; i < len; i++) {
        int byte = pvl_get(b, 8);

        if (b->error)
            return -1;
        out[(*produced)++] = (uint8_t)byte;
    }
    return 0;
}

static long pvl_fixed(pvl_bits *b, uint8_t *out, size_t out_size, size_t *produced)
{
    static pvl_huff lit;
    static pvl_huff dist;
    static int built;

    if (!built) {
        short lengths[PVL_LIT_CODES];
        int i;

        for (i = 0; i < 144; i++) lengths[i] = 8;
        for (; i < 256; i++) lengths[i] = 9;
        for (; i < 280; i++) lengths[i] = 7;
        for (; i < PVL_LIT_CODES; i++) lengths[i] = 8;      /* 280..287 */
        pvl_build(&lit, lengths, PVL_LIT_CODES);
        for (i = 0; i < PVL_DIST_CODES; i++) lengths[i] = 5;
        pvl_build(&dist, lengths, PVL_DIST_CODES);
        built = 1;
    }
    return pvl_codes(b, &lit, &dist, out, out_size, produced);
}

static long pvl_dynamic(pvl_bits *b, uint8_t *out, size_t out_size, size_t *produced)
{
    static const short order[PVL_CODE_CODES] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };
    static pvl_huff lit;
    static pvl_huff dist;
    static pvl_huff clen;
    short lengths[PVL_MAX_LIT + PVL_MAX_DIST];
    int nlen;
    int ndist;
    int ncode;
    int i;

    nlen = pvl_get(b, 5) + 257;
    ndist = pvl_get(b, 5) + 1;
    ncode = pvl_get(b, 4) + 4;
    if (b->error || nlen > PVL_MAX_LIT || ndist > PVL_MAX_DIST)
        return -1;
    for (i = 0; i < PVL_CODE_CODES; i++)
        lengths[i] = 0;
    for (i = 0; i < ncode; i++)
        lengths[order[i]] = (short)pvl_get(b, 3);
    if (b->error || pvl_build(&clen, lengths, PVL_CODE_CODES) != 0)
        return -1;

    i = 0;
    while (i < nlen + ndist) {
        int sym = pvl_decode(b, &clen);
        int repeat;
        short value;

        if (sym < 0 || b->error)
            return -1;
        if (sym < 16) {
            lengths[i++] = (short)sym;
            continue;
        }
        if (sym == 16) {
            if (i == 0)
                return -1;              /* nothing to repeat */
            value = lengths[i - 1];
            repeat = 3 + pvl_get(b, 2);
        } else if (sym == 17) {
            value = 0;
            repeat = 3 + pvl_get(b, 3);
        } else {
            value = 0;
            repeat = 11 + pvl_get(b, 7);
        }
        if (b->error || i + repeat > nlen + ndist)
            return -1;
        while (repeat--)
            lengths[i++] = value;
    }
    if (lengths[256] == 0)              /* a block with no end-of-block code */
        return -1;
    /* The literal/length code may be incomplete in one case only - a single code
     * of one bit (RFC 1951 3.2.7); everything else must be complete or the
     * symbol table would not line up. */
    {
        int err = pvl_build(&lit, lengths, nlen);

        if (err < 0)
            return -1;
        if (err > 0 && !(nlen == clen.count[0] + clen.count[1]))
            return -1;
    }
    if (pvl_build(&dist, lengths + nlen, ndist) < 0)
        return -1;
    return pvl_codes(b, &lit, &dist, out, out_size, produced);
}

long sc3_pvl_inflate(const uint8_t *data, size_t size, uint8_t *out, size_t out_size)
{
    pvl_bits b;
    size_t produced = 0;
    int last;

    if (data == NULL || out == NULL)
        return -1;
    memset(&b, 0, sizeof(b));
    b.data = data;
    b.size = size;

    do {
        int type;

        last = pvl_get(&b, 1);
        type = pvl_get(&b, 2);
        if (b.error)
            return -1;
        if (type == 0) {
            if (pvl_stored(&b, out, out_size, &produced) != 0)
                return -1;
        } else if (type == 1) {
            if (pvl_fixed(&b, out, out_size, &produced) != 0)
                return -1;
        } else if (type == 2) {
            if (pvl_dynamic(&b, out, out_size, &produced) != 0)
                return -1;
        } else {
            return -1;                          /* type 3 is reserved */
        }
    } while (!last);
    return (long)produced;
}

/* --- CRC-32 --------------------------------------------------------------- */
uint32_t sc3_pvl_crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < size; i++) {
        crc ^= data[i];
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}

/* --- the container -------------------------------------------------------- */
static uint32_t pvl_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int pvl_name_ok(const uint8_t *name, size_t n)
{
    size_t i;
    size_t len = 0;

    for (i = 0; i < n && name[i] != 0; i++) {
        uint8_t c = name[i];

        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_'))
            return 0;
        len++;
    }
    return len >= 3;
}

/* How many records a run must have before it is taken for the directory.  The
 * retail volume has 48; the threshold is low enough that a container written for a
 * test (a handful of members) is still recognised, and high enough that the tag
 * byte's many coincidences inside the packed data cannot produce one. */
#define PVL_MIN_RECORDS 8

/* The length of the record run that starts at `start`, or 0. */
static int pvl_run_at(const uint8_t *v, size_t size, size_t start)
{
    int count = 0;
    size_t pos = start;

    while (pos + SC3_PVL_RECORD <= size) {
        const uint8_t *rec = v + pos;

        if (rec[0] != SC3_PVL_TAG || !pvl_name_ok(rec + 1, 13))
            break;
        count++;
        pos += SC3_PVL_RECORD;
    }
    return count;
}

/* Where the directory starts, or 0 when there is none.
 *
 * The container is self-describing only in *shape*: a run of 59-byte records that
 * each carry the tag 0x42 and a DOS name.  The retail volume's trailer also ends
 * with the directory's own offset, but reading that field is a guess about a
 * trailer whose other 961 bytes are undocumented, while the record grid is
 * measured - so the walk finds the longest run and takes the *last* one, and the
 * retail disc's 0x13D815 falls out of it rather than being assumed. */
static size_t pvl_find_directory(const uint8_t *v, size_t size)
{
    size_t best = 0;
    int best_count = 0;
    size_t pos;

    if (size < (size_t)PVL_MIN_RECORDS * SC3_PVL_RECORD)
        return 0;
    for (pos = size - (size_t)PVL_MIN_RECORDS * SC3_PVL_RECORD + 1; pos-- > 0;) {
        int count;

        if (v[pos] != SC3_PVL_TAG)
            continue;
        count = pvl_run_at(v, size, pos);
        if (count > best_count || (count == best_count && count >= PVL_MIN_RECORDS
                                   && pos > best)) {
            best_count = count;
            best = pos;
        }
    }
    return best_count >= PVL_MIN_RECORDS ? best : 0;
}

static int pvl_parse(sc3_pvl *out, char *err, size_t errcap)
{
    const uint8_t *v = out->volume;
    size_t size = out->volume_size;
    size_t pos;
    int cap = 0;
    int count = 0;

    if (size < (size_t)PVL_MIN_RECORDS * SC3_PVL_RECORD) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "the volume is too short (%lu bytes)",
                     (unsigned long)size);
        return -1;
    }
    /* The directory is the run of 59-byte records whose names look like DOS names;
     * the walk stops at the first record that is not one (the trailer that follows
     * uses the same grid but has no names). */
    pos = pvl_find_directory(v, size);
    for (;;) {
        const uint8_t *rec;
        sc3_pvl_entry *e;
        size_t i;
        uint32_t end;

        if (pos == 0 || pos + SC3_PVL_RECORD > size)
            break;
        rec = v + pos;
        if (rec[0] != SC3_PVL_TAG || !pvl_name_ok(rec + 1, 13))
            break;
        if (count == cap) {
            int want = cap != 0 ? cap * 2 : 64;
            sc3_pvl_entry *grown = (sc3_pvl_entry *)realloc(out->entries,
                                                           (size_t)want * sizeof(*grown));

            if (grown == NULL) {
                if (err != NULL && errcap > 0)
                    snprintf(err, errcap, "out of memory for %d records", want);
                return -1;
            }
            out->entries = grown;
            cap = want;
        }
        e = &out->entries[count];
        memset(e, 0, sizeof(*e));
        for (i = 0; i < SC3_PVL_NAME_MAX - 1 && rec[1 + i] != 0; i++)
            e->name[i] = (char)rec[1 + i];
        e->name[i] = '\0';
        e->comp_size = pvl_u32(rec + 15);
        e->crc32 = pvl_u32(rec + 23);
        e->size = pvl_u32(rec + 30);
        /* +55 is the END of the member's own data.  The last records share the
         * trailer's grid and their field is garbage, so it is only believed when it
         * puts the block inside the volume; the walk below repairs the rest. */
        end = pvl_u32(rec + 55);
        if (end >= e->comp_size && (size_t)end <= size)
            e->offset = end - e->comp_size;
        else
            e->offset = 0xFFFFFFFFu;
        count++;
        pos += SC3_PVL_RECORD;
    }
    if (count == 0) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap,
                     "no run of %d records found: not a PVL volume, or a layout "
                     "this reader does not know", PVL_MIN_RECORDS);
        return -1;
    }
    /* Members are contiguous in directory order: each starts where the previous
     * ended.  That is the authority, so it repairs the offset of any record whose
     * own +55 field did not survive the trailer's grid.
     *
     * The walk is done in record order, but a record whose offset is unknown must
     * not disturb the ones after it: it takes the running cursor and the cursor then
     * advances by its block. */
    {
        uint32_t cursor = 0;
        int i;

        for (i = 0; i < count; i++) {
            sc3_pvl_entry *e = &out->entries[i];

            if (e->offset == 0xFFFFFFFFu)
                e->offset = cursor;
            cursor = e->offset + e->comp_size;
        }
    }
    out->count = count;
    return 0;
}

int sc3_pvl_open_memory(const uint8_t *volume, size_t size, sc3_pvl *out,
                        char *err, size_t errcap)
{
    if (out == NULL)
        return -1;
    memset(out, 0, sizeof(*out));
    if (volume == NULL || size == 0) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "no volume");
        return -1;
    }
    out->volume = (uint8_t *)malloc(size);
    if (out->volume == NULL) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "out of memory for %lu bytes",
                     (unsigned long)size);
        return -1;
    }
    memcpy(out->volume, volume, size);
    out->volume_size = size;
    if (pvl_parse(out, err, errcap) != 0) {
        sc3_pvl_close(out);
        return -1;
    }
    return 0;
}

int sc3_pvl_load(const char *path, sc3_pvl *out, char *err, size_t errcap)
{
    uint8_t *data = NULL;
    size_t size = 0;
    int rc;

    if (out == NULL)
        return -1;
    memset(out, 0, sizeof(*out));
    if (sc3_file_read_all(path, &data, &size, err, errcap) != 0)
        return -1;
    rc = sc3_pvl_open_memory(data, size, out, err, errcap);
    free(data);
    return rc;
}

void sc3_pvl_close(sc3_pvl *pvl)
{
    if (pvl == NULL)
        return;
    free(pvl->volume);
    free(pvl->entries);
    pvl->volume = NULL;
    pvl->entries = NULL;
    pvl->volume_size = 0;
    pvl->count = 0;
}

static int pvl_name_eq(const char *a, const char *b)
{
    size_t i;

    for (i = 0;; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];

        if (ca >= 'a' && ca <= 'z')
            ca = (unsigned char)(ca - 'a' + 'A');
        if (cb >= 'a' && cb <= 'z')
            cb = (unsigned char)(cb - 'a' + 'A');
        if (ca != cb)
            return 0;
        if (ca == 0)
            return 1;
    }
}

int sc3_pvl_find(const sc3_pvl *pvl, const char *name)
{
    int i;

    if (pvl == NULL || name == NULL)
        return -1;
    for (i = 0; i < pvl->count; i++)
        if (pvl_name_eq(pvl->entries[i].name, name))
            return i;
    return -1;
}

int sc3_pvl_read(const sc3_pvl *pvl, int index, uint8_t *out, size_t out_size)
{
    const sc3_pvl_entry *e;
    long got;

    if (pvl == NULL || index < 0 || index >= pvl->count || out == NULL)
        return -1;
    e = &pvl->entries[index];
    if ((size_t)e->size != out_size)
        return -2;
    if ((size_t)e->offset + (size_t)e->comp_size > pvl->volume_size)
        return -1;
    got = sc3_pvl_inflate(pvl->volume + e->offset, e->comp_size, out, out_size);
    if (got != (long)e->size)
        return -1;
    if (sc3_pvl_crc32(out, out_size) != e->crc32)
        return -3;
    return 0;
}

/* --- unpacking the volume next to the executable -------------------------- */
/* `LEGEND.INI` is the one member that is *not* data: the game's own screens write
 * it back (the retail disc's 49 bytes become a played game's 100), and it is the
 * file the port seeds its own copy from.  Restoring it by CRC-32 would throw the
 * player's settings away every time the unpack runs, so it is only ever created. */
static int pvl_is_seed(const char *name)
{
    return pvl_name_eq(name, "LEGEND.INI");
}

/* Does `path` already hold this member, byte for byte? */
static int pvl_file_matches(const char *path, const sc3_pvl_entry *e)
{
    uint8_t *data = NULL;
    size_t size = 0;
    char err[128];
    int same = 0;

    err[0] = '\0';
    if (sc3_file_read_all(path, &data, &size, err, sizeof(err)) != 0)
        return 0;
    if (size == (size_t)e->size && sc3_pvl_crc32(data, size) == e->crc32)
        same = 1;
    free(data);
    return same;
}

int sc3_pvl_unpack_into(const sc3_pvl *pvl, const char *dest_dir,
                        sc3_pvl_unpack_report *report)
{
    sc3_pvl_unpack_report local;
    int i;

    if (report == NULL)
        report = &local;
    memset(report, 0, sizeof(*report));
    if (pvl == NULL || dest_dir == NULL || dest_dir[0] == '\0') {
        snprintf(report->err, sizeof(report->err), "no volume or no destination");
        report->failed = 1;
        return -1;
    }
    if (!sc3_path_writable(dest_dir)) {
        snprintf(report->err, sizeof(report->err),
                 "%s does not take files (a read-only folder, or a disc)", dest_dir);
        report->failed = 1;
        return -1;
    }

    for (i = 0; i < pvl->count; i++) {
        const sc3_pvl_entry *e = &pvl->entries[i];
        char path[SC3_PATH_MAX];
        char temp[SC3_PATH_MAX];
        uint8_t *data;
        int j;
        int seen = 0;

        /* Two records may name the same file (`SAMPLE.AD` and `SAMPLE.OPL` each
         * appear twice on the retail disc, with identical blocks): write each name
         * once. */
        for (j = 0; j < i; j++)
            if (pvl_name_eq(pvl->entries[j].name, e->name)) {
                seen = 1;
                break;
            }
        if (seen)
            continue;

        if (sc3_path_join(path, sizeof(path), dest_dir, e->name) < 0) {
            snprintf(report->err, sizeof(report->err), "path too long for %s", e->name);
            report->failed++;
            continue;
        }
        if (sc3_file_exists(path)) {
            if (pvl_is_seed(e->name)) {
                report->seeds++;        /* the player's settings, not our data */
                continue;
            }
            if (pvl_file_matches(path, e)) {
                report->kept++;
                continue;
            }
            /* else: ours and wrong (a half-written file from an interrupted run, or
             * one of SC3.EXE's two spellings) - fall through and rewrite it */
        }

        data = (uint8_t *)malloc(e->size != 0 ? (size_t)e->size : 1);
        if (data == NULL) {
            snprintf(report->err, sizeof(report->err),
                     "out of memory for %s (%lu bytes)", e->name,
                     (unsigned long)e->size);
            report->failed++;
            continue;
        }
        if (sc3_pvl_read(pvl, i, data, e->size) != 0) {
            snprintf(report->err, sizeof(report->err),
                     "%s does not decode with this volume", e->name);
            free(data);
            report->failed++;
            if (report->failed_name[0] == '\0')
                snprintf(report->failed_name, sizeof(report->failed_name), "%s", e->name);
            continue;
        }
        /* `<name>.part` and a rename: a run that dies half way leaves no file under
         * the real name, and the next run overwrites the leftover. */
        snprintf(temp, sizeof(temp), "%s.part", path);
        if (sc3_file_write_all(temp, data, e->size, report->err, sizeof(report->err)) != 0) {
            report->failed++;
            if (report->failed_name[0] == '\0')
                snprintf(report->failed_name, sizeof(report->failed_name), "%s", e->name);
            remove(temp);
            free(data);
            continue;
        }
        remove(path);
        if (rename(temp, path) != 0) {
            snprintf(report->err, sizeof(report->err), "cannot rename %s into place",
                     e->name);
            remove(temp);
            report->failed++;
            free(data);
            continue;
        }
        report->written++;
        report->bytes += e->size;
        free(data);
    }
    return report->failed == 0 ? 0 : -1;
}

int sc3_pvl_unpack(const char *volume_path, const char *dest_dir,
                   sc3_pvl_unpack_report *report)
{
    sc3_pvl pvl;
    char err[256];
    int rc;

    if (report == NULL)
        return -1;
    memset(report, 0, sizeof(*report));
    err[0] = '\0';
    if (sc3_pvl_load(volume_path, &pvl, err, sizeof(err)) != 0) {
        snprintf(report->err, sizeof(report->err), "%s", err);
        report->failed = 1;
        return -2;
    }
    rc = sc3_pvl_unpack_into(&pvl, dest_dir, report);
    sc3_pvl_close(&pvl);
    return rc;
}
