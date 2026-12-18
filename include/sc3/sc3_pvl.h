/* The retail CD's packed game half: `STARCON3.001`, an INSTALIT PVL volume.
 *
 * Why this exists: a player of this port owns the CD and nothing else.  The *data*
 * half of the game is loose on the disc (`STAR*.PIC`, `STAR001.VOC`, `Q\`), and the
 * *game* half - `SC3.EXE`, `SC3STR.DAT`, the six `*.FNT`, `GM.XMI`, the Miles driver
 * set, `SETSOUND.*`, `SC3.ICO`, `SC3.PIF`, the pristine `LEGEND.INI`, 2 177 025 bytes
 * in 46 names - sits inside one container, so the retail flow needed one DOS step
 * (`INSTALL.EXE`).  With this reader the port can take the game half straight from
 * the disc and that step disappears.
 *
 * The container (measured against the retail disc, 2026-12-09):
 *
 *     [members' blocks][5-byte prologue][48 x 59-byte records][969-byte trailer]
 *
 * and a record is
 *
 *     +0   0x42        tag: a file member
 *     +1   name        13 bytes, ASCII, NUL padded
 *     +15  u32         compressed size = the block's length
 *     +23  u32         CRC-32 of the PLAINTEXT, little-endian
 *     +30  u32         uncompressed size
 *     +55  u32         END of the member's data in the volume
 *
 * so a member's block is `volume[end - comp_size : end]`, and the members are
 * contiguous in directory order.
 *
 * **The coder is plain DEFLATE**: every block is a raw deflate stream (RFC 1951) -
 * no zlib header, no trailer, no per-member header at all, and the block's recorded
 * length is exactly the stream's length for all 48 members.  The four bytes that
 * every earlier attempt read as "coder state" (`EC 5B 0B 74`, ...) are the stream's
 * first bytes: a DEFLATE block header carries BFINAL in bit 0 and BTYPE in bits 1..2,
 * and 47 of the 48 members begin with BTYPE = 10b (dynamic Huffman), the 48th with
 * 01b (fixed Huffman, which is what an encoder emits for a 49-byte input).
 *
 * The tree has no zlib, so the inflater below is written from the specification.
 * Its oracle is written down: `tools/lif_extract.py` decodes the same volume with
 * zlib and checks every member against the record's CRC-32, and the self test
 * (`sc3_selftest.c`, "the volume") repeats that against the disc when it is present.
 */
#ifndef SC3_PVL_H
#define SC3_PVL_H

#include "sc3/sc3_types.h"

#define SC3_PVL_NAME_MAX 14     /* 13 bytes in the record, NUL terminated here */
#define SC3_PVL_RECORD 59
#define SC3_PVL_TAG 0x42

typedef struct sc3_pvl_entry {
    char name[SC3_PVL_NAME_MAX];
    uint32_t offset;            /* start of the member's block in the volume  */
    uint32_t comp_size;         /* the block's length                        */
    uint32_t size;              /* the decoded file's length                 */
    uint32_t crc32;             /* CRC-32 of the decoded file, as recorded   */
} sc3_pvl_entry;

typedef struct sc3_pvl {
    uint8_t *volume;            /* the whole file, malloc'ed (owned)         */
    size_t volume_size;
    sc3_pvl_entry *entries;     /* malloc'ed (owned)                         */
    int count;
} sc3_pvl;

/* Parses a volume already in memory (it is copied).  Returns 0 on success, -1 with
 * `err` filled when the file is not this container. */
int sc3_pvl_open_memory(const uint8_t *volume, size_t size, sc3_pvl *out,
                        char *err, size_t errcap);

/* Reads `path` and parses it.  Same returns. */
int sc3_pvl_load(const char *path, sc3_pvl *out, char *err, size_t errcap);

void sc3_pvl_close(sc3_pvl *pvl);

/* Case-insensitive: the records carry DOS 8.3 names.  -1 when absent. */
int sc3_pvl_find(const sc3_pvl *pvl, const char *name);

/* Decodes one member into `out`, which must hold the entry's `size` bytes.
 * Returns 0 on success, -1 for a malformed stream, -2 when `out_size` does not
 * match the record, -3 when the plaintext's CRC-32 is not the recorded one. */
int sc3_pvl_read(const sc3_pvl *pvl, int index, uint8_t *out, size_t out_size);

/* The coder on its own: a raw deflate stream into `out`.  `out_size` is an upper
 * bound; the return value is the number of bytes produced, or -1.  (This is what
 * `sc3_pvl_read` calls, and what a caller with an already-cut block needs.) */
long sc3_pvl_inflate(const uint8_t *data, size_t size, uint8_t *out, size_t out_size);

/* CRC-32 (the zlib polynomial), for a caller that wants to check its own bytes
 * against a record's field. */
uint32_t sc3_pvl_crc32(const uint8_t *data, size_t size);

/* The newest volumes seen; the retail one is 0x13D815.  The reader no longer
 * *needs* it - the directory is found by the shape of its record grid, so a
 * container written for a test parses too - but the tools and the documents quote
 * the retail offset, so it stays named in one place. */
#define SC3_PVL_FIRST_RECORD 0x13D815u

/* --- unpacking the volume into a folder ------------------------------------
 * This is what makes the port playable from the retail CD with one optional step:
 * the game half (46 files, 2 184 269 bytes) is written into the folder that holds
 * `sc3_portable.exe`, and from then on the disc is only needed for its loose data
 * half.  The semantics are the ones `DISC-INSTALL-NEXT.md` §3 fixes:
 *
 *   * a member already there with the right size and CRC-32 is left alone, so a
 *     second run writes nothing;
 *   * `NAME.part` and a rename, so an interrupted run leaves no half file;
 *   * `LEGEND.INI` is only ever *created*: the game rewrites it (49 bytes on the
 *     disc, 100+ after a session) and it is the file the port seeds its own copy
 *     from, so restoring it would throw the player's settings away;
 *   * two records naming the same file (`SAMPLE.AD`, `SAMPLE.OPL`) are written once;
 *   * nothing else in the folder is touched.
 */
typedef struct sc3_pvl_unpack_report {
    int written;                                /* files created or replaced     */
    int kept;                                   /* already there and correct     */
    int seeds;                                  /* LEGEND.INI left alone         */
    int failed;                                 /* members that could not be had */
    unsigned long long bytes;                   /* written, uncompressed         */
    char failed_name[SC3_PVL_NAME_MAX];         /* the first one that failed     */
    char err[256];                              /* what went wrong, in words     */
} sc3_pvl_unpack_report;

/* Loads `volume_path` and writes its members into `dest_dir`, which must exist and
 * take files.  Returns 0 when every member is either written or already correct,
 * -1 when a member failed (the report names it) and -2 when the volume itself
 * could not be read or parsed. */
int sc3_pvl_unpack(const char *volume_path, const char *dest_dir,
                   sc3_pvl_unpack_report *report);

/* The same for a volume that is already parsed (the self test drives this with a
 * container it builds itself, so no game data is needed). */
int sc3_pvl_unpack_into(const sc3_pvl *pvl, const char *dest_dir,
                        sc3_pvl_unpack_report *report);

#endif /* SC3_PVL_H */
