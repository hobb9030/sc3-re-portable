/* The game's data, taken from the player's own copy of SC3.EXE. */
#ifndef SC3_DATA_H
#define SC3_DATA_H

#include "sc3_types.h"
#include "sc3_le.h"
#include "sc3_path.h"

typedef struct sc3_data {
    sc3_le_image le;
    const uint8_t *blob;     /* object 2 with fixups applied = _DATA + _BSS   */
    uint32_t blob_base;      /* 0x0A0000 in the retail image                 */
    uint32_t blob_size;
    const uint8_t *code;     /* object 1, kept for offset tables / debugging */
    uint32_t code_base;
    uint32_t code_size;
    char     exe_path[SC3_PATH_MAX];
} sc3_data;

/* Opens the game executable (or a directory that contains it) and relocates
 * it.  Returns 0 on success, -1 with a message in err. */
int  sc3_data_open(sc3_data *d, const char *exe_or_dir, char *err, size_t errcap);
void sc3_data_close(sc3_data *d);

/* Resolves a game virtual address (e.g. the address of `dat_0abc54`) to a host
 * pointer.  Returns NULL when the address is outside the data object. */
void *sc3_data_at(const sc3_data *d, uint32_t va);

/* Same, with a bounds check of `n` bytes. */
void *sc3_data_at_n(const sc3_data *d, uint32_t va, size_t n);

/* A table of `count` int32 values inside the image (e.g. `sin_table[256]`),
 * with the range checked.  Returns NULL when it is not inside the data object. */
const int32_t *sc3_data_int_table(const sc3_data *d, uint32_t va, int count);

/* A block inside the *code* object.  A few of the game's tables live there
 * rather than in _DATA - the save/load module's table of mutable globals
 * (0x28AFC, 159 records of {pointer, size}) is one - so the same resolution is
 * needed for the other object.  Read-only: nothing may write into it. */
const void *sc3_data_code_at(const sc3_data *d, uint32_t va, size_t n);

/* Summary line for --info: object sizes, fixup count, entry point. */
void sc3_data_describe(const sc3_data *d, char *out, size_t cap);

#endif /* SC3_DATA_H */
