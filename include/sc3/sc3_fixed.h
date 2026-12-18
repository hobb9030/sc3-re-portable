/* 16.16 fixed point: the arithmetic the whole game is written in.
 *
 * In the original these are `#pragma aux` inline routines (../src/vecmath.c,
 * ../src/mship.h, ../src/fleet.h).  Here they are ordinary C, with the exact
 * same results - see the self tests, which check them against the original
 * instruction sequences translated literally.
 */
#ifndef SC3_FIXED_H
#define SC3_FIXED_H

#include "sc3_types.h"

#define SC3_FIX_ONE  0x00010000
#define SC3_FIX_HALF 0x00008000
#define SC3_FIX_PI   0x0003243F   /* 3.14159 in 16.16 */
#define SC3_FIX_2PI  0x0006487F
#define SC3_FIX_E    0x0002B7E1

/* a * b in 16.16, rounded the way the original rounds it.
 * Original: "imul edx" "shrd eax,edx,16" "adc eax,0"
 *   = ((int64)a * b + 0x8000) >> 16  (the adc adds the bit that shrd shifted out) */
int32_t sc3_fixmul(int32_t a, int32_t b);

/* a / b in 16.16.
 * Original: "xor eax,eax" "shrd eax,edx,16" "sar edx,16" "idiv ebx"
 *   = ((int64)a << 16) / b, with the quotient truncated toward zero.
 * A zero divisor traps (`#DE`) in the original; here it returns 0. */
int32_t sc3_fixdiv(int32_t a, int32_t b);

/* Bitwise square root of a 16.16 value: the original inlines it as a 44-byte
 * assembler blob (../src/vecmath.c).  This is that blob, translated literally,
 * so the result is identical, not merely close. */
int32_t sc3_fixsqrt(int32_t s);

/* sin/cos of an angle 0..255, read from the game's own `sin_table[256]`
 * (16.16 entries, `extern int sin_table[256]` in ../src/mship.h).
 * Original: "and ebx,0FFh" "mov eax,sin_table[ebx*4]" / fcos adds 0x40 first. */
int32_t sc3_fsin(const int32_t *sin_table, uint16_t angle);
int32_t sc3_fcos(const int32_t *sin_table, uint16_t angle);

/* Integer square root of a 32-bit value (not fixed point), the floor root in
 * standard C - the reference of `sc3_fixsqrt`'s self-test.  It is NOT the
 * original's `isqrt32` (0x419B0, ../src/wip/vecwip.c: Newton steps that round
 * up, one more for ~3 in 4 values); the battle's `isqrt32`
 * (game_melee_entity.c) is that one. */
uint32_t sc3_isqrt32(uint32_t value);

/* Build a sine table of the game's shape: table[i] = round(sin(i*2*pi/256) * 65536)
 * for i in 0..255.  The port has no business inventing one - the real table is
 * loaded from the data object - but tools and the demo need a stand-in. */
void sc3_fixed_build_sin_table(int32_t table[256]);

#endif /* SC3_FIXED_H */
