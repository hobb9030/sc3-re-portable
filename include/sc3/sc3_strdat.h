/* The game's text database, SC3STR.DAT.
 *
 * Layout (the same that Tools/sc3_formats/sc3str.py and the Qtool unpacker read):
 *
 *   u16 segments
 *   per segment: u16 stringCount, i32 segmentSize
 *   per segment: stringCount * u16 packedSize
 *   u16 mtabLen, mtab[mtabLen]     - the binary Huffman tree (LSB-first bits)
 *   u16 otabLen, otab[otabLen]     - offsets of the dictionary strings
 *   u16 strtabLen, strtab[strtabLen]
 *   data: per segment the strings of their packedSize, then a jump by segmentSize
 *
 * A token descends the tree from `mtab[mtabLen-2]` (bit 0 -> +0, bit 1 -> +1)
 * while the value is >= 0x8000; the symbol is `(-value-1) & 0xFF`.  Symbol 26
 * with a non-empty dictionary prefixes the next token, which is an index into
 * `otab` whose `strtab` string is copied.
 *
 * This is the portable side of the text subsystem: `game_text.c` layers the
 * game's `text_get` (ids, the decompression cache) on top of it.
 */
#ifndef SC3_STRDAT_H
#define SC3_STRDAT_H

#include "sc3/sc3_types.h"

typedef struct sc3_strdat {
    uint8_t *file;
    size_t   size;

    int      segments;
    int     *counts;            /* strings per segment */
    int32_t *sizes;             /* bytes per segment   */
    uint16_t **packed;          /* counts[i] packed sizes per segment */

    const uint16_t *mtab;
    int             mtab_len;
    const uint16_t *otab;
    int             otab_len;
    const uint8_t  *strtab;
    int             strtab_len;

    size_t   data_offset;       /* where the first segment's strings start */
} sc3_strdat;

int  sc3_strdat_open(const char *path, sc3_strdat *d, char *err, size_t errcap);
void sc3_strdat_close(sc3_strdat *d);

int  sc3_strdat_segments(const sc3_strdat *d);
int  sc3_strdat_records(const sc3_strdat *d, int segment);

/* Unpacks one record into `out` as a NUL-terminated string.
 * Returns the length, or -1 when the record does not exist / does not fit. */
int  sc3_strdat_get(const sc3_strdat *d, int segment, int index, char *out, size_t outcap);

#endif /* SC3_STRDAT_H */
