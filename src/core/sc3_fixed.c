/* 16.16 fixed point and the integer square root.
 *
 * These replace the `#pragma aux` inline assembler of the original.  The
 * reference for every formula is the original instruction sequence, quoted
 * below; sc3_selftest.c checks each one, including its rounding.
 */
#include "sc3/sc3_fixed.h"

#include <math.h>

/* Original (../src/vecmath.c, ../src/mship.h, ../src/fleet.h):
 *   #pragma aux fixmul = "imul edx" "shrd eax,edx,16" "adc eax,0"
 *                       parm [eax] [edx] value [eax] modify [edx];
 * `imul edx` forms the 64-bit product edx:eax; `shrd` shifts it right by 16 and
 * leaves the last bit shifted out in CF; `adc eax,0` adds that bit back.  That
 * is rounding to nearest: (a * b + 0x8000) >> 16. */
int32_t sc3_fixmul(int32_t a, int32_t b)
{
    int64_t product = (int64_t)a * (int64_t)b;

    return (int32_t)((product + 0x8000) >> 16);
}

/* Original:
 *   #pragma aux fixdiv = "xor eax,eax" "shrd eax,edx,16" "sar edx,16" "idiv ebx"
 *                       parm [edx] [ebx] value [eax] modify [edx];
 * With eax = 0 the `shrd` puts the low half of (a << 16) into eax and `sar edx`
 * its high half, so `idiv` divides the 64-bit a<<16 by b - truncating toward
 * zero, as idiv does.  A zero divisor traps in the original; the port returns 0
 * instead of taking the process down. */
int32_t sc3_fixdiv(int32_t a, int32_t b)
{
    if (b == 0)
        return 0;

    return (int32_t)(((int64_t)a << 16) / (int64_t)b);
}

/* Original (../src/vecmath.c): the 44-byte blob
 *   31 C0              xor  eax,eax
 *   BB 00 00 00 40     mov  ebx,40000000h
 *   89 CA              mov  edx,ecx            ; <-- loop entry
 *   29 DA              sub  edx,ebx
 *   7C 14              jl   skip
 *   29 C2              sub  edx,eax
 *   7C 10              jl   skip
 *   89 D1              mov  ecx,edx
 *   D1 E8              shr  eax,1
 *   09 D8              or   eax,ebx
 *   C1 EB 02           shr  ebx,2
 *   75 EB              jne  loop entry
 *   C1 E0 08           shl  eax,8
 *   EB 0A              jmp  done
 * skip:   D1 E8          shr  eax,1
 *         C1 EB 02       shr  ebx,2
 *         75 DF          jne  loop entry
 *         C1 E0 08       shl  eax,8
 * done:   90             nop
 * Translated literally, so the result is identical rather than merely close. */
int32_t sc3_fixsqrt(int32_t s)
{
    uint32_t a = 0;
    uint32_t b = 0x40000000u;
    uint32_t v = (uint32_t)s;

    for (;;) {
        uint32_t d = v - b;                 /* mov edx,ecx ; sub edx,ebx */

        if ((int32_t)d >= 0) {              /* jl skip, first test        */
            d -= a;                         /* sub edx,eax                */
            if ((int32_t)d >= 0) {          /* jl skip, second test       */
                v = d;                      /* mov ecx,edx                */
                a >>= 1;                    /* shr eax,1                  */
                a |= b;                     /* or  eax,ebx                */
                b >>= 2;                    /* shr ebx,2                  */
                if (b == 0)
                    break;
                continue;
            }
        }
        a >>= 1;
        b >>= 2;
        if (b == 0)
            break;
    }

    return (int32_t)(a << 8);
}

/* Original (../src/mship.h):
 *   #pragma aux fsin = "and ebx,0FFh" "mov eax,sin_table[ebx*4]"
 *   #pragma aux fcos = "add bx,40h" "and ebx,0FFh" "mov eax,sin_table[ebx*4]"
 * `sin_table` is the game's own 256-entry 16.16 table, which the port reads out
 * of the data object (see sc3_data_int_table). */
int32_t sc3_fsin(const int32_t *sin_table, uint16_t angle)
{
    return sin_table[angle & 0xFFu];
}

int32_t sc3_fcos(const int32_t *sin_table, uint16_t angle)
{
    return sin_table[(uint16_t)(angle + 0x40u) & 0xFFu];
}

/* Integer square root, bit by bit (Hacker's Delight, "isqrt"). */
uint32_t sc3_isqrt32(uint32_t value)
{
    uint32_t root = 0;
    uint32_t bit = 0x40000000u;
    uint32_t rem = value;

    while (bit > rem)
        bit >>= 2;
    while (bit != 0) {
        if (rem >= root + bit) {
            rem -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

/* A stand-in for the game's sin_table, for tools and the demo.  The real table
 * is data of the game, not of the engine: it comes from the data object. */
void sc3_fixed_build_sin_table(int32_t table[256])
{
    int i;

    for (i = 0; i < 256; i++) {
        double angle = (double)i * 2.0 * 3.14159265358979323846 / 256.0;

        table[i] = (int32_t)(sin(angle) * 65536.0);
    }
}
