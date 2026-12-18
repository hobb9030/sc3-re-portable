/* Loader for the LE (Linear Executable) image of SC3.EXE.
 *
 * This is a C port of Tools/rebuild/le.py, the loader that makes the game's own
 * binary readable: it parses the DOS/4GW stub and the LE header, pages both
 * objects into flat memory and applies the 19 219 internal fixups, so the
 * result is exactly the image the DOS extender builds at run time.
 *
 * Why the port needs it: every game global is reached as `dat_0XXXXXX`, i.e. by
 * virtual address inside object 2.  Once the image is loaded and relocated,
 * `sc3_le_ptr(img, 0xA1234)` is that global - the data tables, the string pool
 * and the function pointer tables all come back without re-deriving them.
 *
 * Object layout of the retail SC3.EXE (MD5 33C3EED1C80033C75EDEBF759366A7C2):
 *   object 1  code   0x010000, 0x81935 bytes, 130 pages
 *   object 2  data   0x0A0000, 0x7DAB0 bytes,  64 pages (the rest is BSS)
 *   entry     _entry 0x066A8C
 */
#ifndef SC3_LE_H
#define SC3_LE_H

#include "sc3_types.h"

#define SC3_LE_MAX_OBJECTS 4

typedef struct sc3_le_object {
    uint32_t vsize;        /* virtual size in bytes                       */
    uint32_t base;         /* virtual address                             */
    uint32_t flags;        /* LE object flags (bit 2 = executable, 4 = rw)*/
    uint32_t first_page;   /* 1-based page index of the object's first pg */
    uint32_t page_count;
    uint8_t *mem;          /* vsize bytes, pages copied, fixups applied   */
    uint32_t stored;       /* bytes actually present in the file          */
} sc3_le_object;

typedef struct sc3_le_image {
    uint8_t *file;              /* the whole file                              */
    size_t   file_size;
    uint32_t stub_offset;       /* start of the MZ stub that points at the LE  */
    uint32_t le_offset;         /* start of the "LE" header                    */
    uint32_t page_size;
    uint32_t page_count;
    uint32_t data_pages_offset; /* offsets below are relative to stub_offset   */

    int      object_count;
    sc3_le_object objects[SC3_LE_MAX_OBJECTS];

    uint32_t entry_object;      /* 1-based                                     */
    uint32_t entry_offset;      /* relative to the object base                 */
    uint32_t entry_va;          /* absolute virtual address                    */

    uint32_t fixup_count;       /* applied fixups                              */
    uint32_t fixup_skipped;     /* records of a type this loader ignores       */
    uint32_t fixup_bad;         /* records that ran out of bounds              */
    uint32_t rel32_count;
} sc3_le_image;

/* Loads and relocates the image.  Returns 0 on success, -1 with a reason in
 * err on failure. */
int  sc3_le_load(const char *path, sc3_le_image *img, char *err, size_t errcap);
void sc3_le_free(sc3_le_image *img);

/* Pointer to a virtual address inside the loaded image, or NULL when the
 * address is outside every object. */
void *sc3_le_ptr(const sc3_le_image *img, uint32_t va);

/* Object that contains `va`, 1-based; 0 when none. */
int sc3_le_object_of(const sc3_le_image *img, uint32_t va);

/* Reads `n` bytes at a virtual address into `out`.  0 on success. */
int sc3_le_read(const sc3_le_image *img, uint32_t va, void *out, size_t n);

#endif /* SC3_LE_H */
