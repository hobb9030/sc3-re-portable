/* Reader for the game's .PIC picture packs.
 *
 * A .PIC file is the container the game's `open_picture_pack` (0x639B0) and
 * `read_picture_header` (0x63B80) read:
 *
 *   u16 count
 *   count * 0x14-byte record:
 *       +0  u32 offset          +4  u32 length
 *       +8  u8  mode            +9  u8  has_palette (0xFF = the record starts
 *                                        with a palette block)
 *       +10 i16 x, +12 i16 y    +14 i16 w, +16 i16 h, +18 i16 unused
 *
 * Record data:
 *   * `length == w*h`  -> raw pixels at `offset`;
 *   * with a palette   -> {u16 palette_first, u16 palette_count, palette[palette_count]}
 *                         (6-bit components) and then the LZ+Huffman stream;
 *   * otherwise        -> an LZ+Huffman stream at `offset`.
 *
 * Cross-checked against Tools/sc3_formats/pic.py, which was restored from the
 * decompilation and verified on the game's own CD data.
 */
#ifndef SC3_GAME_PIC_H
#define SC3_GAME_PIC_H

#include "sc3/sc3_types.h"

#define SC3_PIC_RECORD 0x14

typedef struct sc3_pic_record {
    uint32_t offset;
    uint32_t length;
    uint8_t  mode;
    uint8_t  has_palette;
    int16_t  x, y;
    int16_t  w, h;
} sc3_pic_record;

typedef struct sc3_pic_file {
    uint8_t *data;
    size_t   size;
    int      count;
} sc3_pic_file;

typedef struct sc3_picture {
    int width, height;
    int has_palette;
    int palette_first;              /* where the partial palette starts in the DAC map */
    int palette_count;              /* bytes of the partial palette                   */
    unsigned char palette[768];     /* 6-bit components, as stored in the file        */
    unsigned char *pixels;          /* width*height bytes, malloc'ed                  */
} sc3_picture;

/* Loads a whole .PIC file into memory.  0 on success. */
int  sc3_pic_open(const char *path, sc3_pic_file *f, char *err, size_t errcap);
void sc3_pic_close(sc3_pic_file *f);

/* Number of records, and one record's index entry. */
int  sc3_pic_count(const sc3_pic_file *f);
int  sc3_pic_entry(const sc3_pic_file *f, int index, sc3_pic_record *e);

/* Decodes one record.  0 on success; the caller frees pic->pixels. */
int  sc3_pic_load(const sc3_pic_file *f, int index, sc3_picture *pic, char *err, size_t errcap);
void sc3_picture_free(sc3_picture *pic);

#endif /* SC3_GAME_PIC_H */
