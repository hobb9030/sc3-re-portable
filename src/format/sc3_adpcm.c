/* The sound bank's ADPCM decoder: see sc3_adpcm.h for the format.
 *
 * The reference implementation this was checked against is
 * `Tools/vox_extractor2/sc3devoc.py` (`decompress`), and the step table is the
 * image's own 256 bytes at 0xDD8A8.  Two independent descriptions of the same
 * bytes - the rule PORTING.md asks a new subsystem's test to follow.
 */
#include "sc3/sc3_adpcm.h"

#include <string.h>

static const int8_t *step_table;

void sc3_adpcm_bind_table(const int8_t *table)
{
    step_table = table;
}

const int8_t *sc3_adpcm_table(void)
{
    return step_table;
}

static int32_t clamp_sample(int32_t v)
{
    if (v < 0)
        return 0;
    if (v > 0xFF)
        return 0xFF;
    return v;
}

int sc3_adpcm_decode_block(const uint8_t *src, uint8_t *dst, uint32_t packed,
                           uint32_t samples, uint32_t frame)
{
    uint32_t rpos = 0;              /* next packed byte                     */
    uint32_t out = 0;               /* samples written                      */
    uint32_t acc = 0;               /* the current input byte               */
    uint32_t used = 8;              /* bits taken from it; 8+ = refill      */
    int32_t sample = 0x80;          /* the last decoded sample              */
    int32_t prev = 0;               /* the previous table value (catch-up)  */

    if (src == NULL || dst == NULL || packed == 0 || samples == 0)
        return 0;
    if (step_table == NULL)
        return 0;                   /* not bound: the game never gets here  */

    while (out < samples && rpos < packed) {
        uint32_t op = src[rpos++];

        if (op & 0x80u) {
            /* a 7-bit literal: the top 8 bits of the sample */
            sample = (int32_t)((op & 0x7Fu) << 1);
            dst[out++] = (uint8_t)sample;
            prev = 0;
            continue;
        }
        if (op & 0x40u) {
            /* repeat the last sample (op & 0x3F) + 1 times */
            uint32_t n = (op & 0x3Fu) + 1u;

            while (n-- != 0 && out < samples)
                dst[out++] = (uint8_t)sample;
            prev = 0;
            continue;
        }

        /* a frame of relative samples */
        {
            uint32_t kind = (op >> 4) & 3u;     /* 1, 2 or 4 bits per sample */
            uint32_t row = op & 0x0Fu;
            uint32_t bits;
            uint32_t base;                      /* where the row's values start */
            uint32_t mask;
            const int8_t *tab;
            uint32_t i;

            switch (kind) {
            case 1:
                bits = 1;
                base = 7;
                break;
            case 2:
                bits = 2;
                base = 6;
                break;
            case 3:
                bits = 4;
                base = 0;
                break;
            default:
                /* kind 0 has no width: the original's code path is undefined
                 * there (Ghidra even drops it as unreachable) and the reference
                 * decompressor rejects the stream.  Stop rather than invent. */
                return (int)out;
            }
            mask = (1u << bits) - 1u;
            tab = step_table + (size_t)row * 16u + base;
            /* The previous table value of the catch-up rule starts at 0 for
             * every frame - `t1` is local to the frame in the original
             * (`t0 = 0; t1 = 0;` before its sample loop).  Carrying it over
             * from the frame before changes 14 samples of record 929, 486 of
             * record 1 and 87 of 3698 - see the self test, which pins the
             * decoded hashes. */
            prev = 0;

            for (i = 0; i < frame && out < samples; i++) {
                int32_t t;
                int32_t cur;
                int32_t bump;

                if (used > 7) {
                    if (rpos >= packed)
                        break;                  /* the frame is cut short */
                    acc = src[rpos++];
                    used = 0;
                }
                t = tab[acc & mask];
                acc >>= bits;
                used += bits;

                cur = clamp_sample(sample + t);
                /* The catch-up rule: when the step is the row's full swing and
                 * it is exactly the opposite of the previous one, the previous
                 * output moves by half of it as well (the original writes into
                 * dst[i-1], which the port keeps inside the bound). */
                if ((t < 0 ? -t : t) == (int32_t)(row + 1u) && t == -prev) {
                    bump = (-prev - (t >> 7)) >> 1;
                    if (out > 0)
                        dst[out - 1] = (uint8_t)clamp_sample((int32_t)dst[out - 1] + bump);
                }
                prev = t;
                sample = cur;
                dst[out++] = (uint8_t)cur;
            }
        }
    }
    return (int)out;
}
