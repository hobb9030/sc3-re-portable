/* The sound bank's ADPCM decoder.
 *
 * `../src` does not have this: `adpcm_decode_block` (0x78F80) and its streaming
 * twin (0x78BE0) were never rewritten into the reconstruction, so the bodies in
 * `sc3analysis/decomp/sc3_decompiled.c` are the source of truth, checked
 * against `Tools/vox_extractor2/sc3devoc.py`'s decompressor (which was written
 * independently, from the same format).
 *
 * The format is not IMA ADPCM: it is a stream of *opcodes*, each a whole byte -
 *
 *   0x80..0xFF  a 7-bit literal, doubled into the top 8 bits of the sample
 *   0x40..0x7F  repeat the last sample (op & 0x3F) + 1 times
 *   0x00..0x3F  a frame of `frame` relative samples (32 in every record),
 *               each one `1`, `2` or `4` bits wide (bits 4..5 of the opcode)
 *               read from a 16-byte row of the step table, and the low nibble
 *               picks the row
 *
 * The step table is not ours either: it is 256 bytes of SC3.EXE at **0xDD8A8**
 * (16 rows of 16 signed bytes), bound from the loaded image by game_audio.c.
 */
#ifndef SC3_ADPCM_H
#define SC3_ADPCM_H

#include "sc3_types.h"

/* Binds the step table (0xDD8A8, 256 bytes).  The decoder does nothing until
 * this has run; the self test checks the table against sc3devoc.py's TAB. */
void sc3_adpcm_bind_table(const int8_t *table);
const int8_t *sc3_adpcm_table(void);

/* Decodes one packed record into `dst` (8-bit unsigned samples).
 *   src     the packed bytes (the bank record's payload)
 *   packed  how many bytes those are
 *   dst     room for `samples` bytes
 *   samples how many the RIFF header says (the data-chunk size)
 *   frame   the record's frame count (its first word: 32 for ADPCM, 0 for PCM)
 * Returns the number of samples written.  The original decodes until the
 * packed bytes run out and trusts the header; the port bounds both, and a
 * short result means the record is inconsistent (the self test pins the
 * records the game plays, so this cannot drift silently). */
int sc3_adpcm_decode_block(const uint8_t *src, uint8_t *dst, uint32_t packed,
                           uint32_t samples, uint32_t frame);

#endif /* SC3_ADPCM_H */
