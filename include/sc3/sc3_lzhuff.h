/* LZ + canonical Huffman decompressor (the `lz_huff_decompress_chunked` of the
 * original, SC3.EXE 0x7D1E4).
 *
 * The game's pictures and packed surfaces are compressed with an LHA -lh5- style
 * codec: block headers describe three canonical Huffman tables (code lengths
 * `pt`, literals/lengths `c`, distances `d`), and the tokens are either literals
 * or (length, distance) matches over the already produced output.
 *
 * The reference for this port is Tools/sc3_formats/lzhuff.py, which was restored
 * from the decompilation (0x88D80 LZ loop, 0x8EB40 literal/length, 0x8EBF4
 * distance, 0x8E920 code lengths) and verified on the game's own .PIC files.
 * The self tests compare this C port against checksums that the Python
 * implementation produces from the same data, so the two must agree byte for byte.
 */
#ifndef SC3_LZHUFF_H
#define SC3_LZHUFF_H

#include "sc3/sc3_types.h"

/* Decompresses `out_size` bytes from data[pos..size) into out[0..out_size).
 * Returns 0 on success, -1 when the stream is malformed or truncated, -2 when
 * the output does not reach out_size. */
int sc3_lzhuff_decompress(const uint8_t *data, size_t size, size_t pos,
                          uint8_t *out, size_t out_size);

#endif /* SC3_LZHUFF_H */
