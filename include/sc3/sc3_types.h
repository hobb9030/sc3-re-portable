/* Value model and portability macros of the portable Star Control 3 core.
 *
 * The reconstructed sources (../src, ../src/wip) were written for Watcom
 * C/C++ 10.0a, whose `char` is unsigned and whose `int` is 32 bits.  Every file
 * of this project includes this header, so the two properties are checked once,
 * at compile time, instead of being remembered by a human:
 *
 *   -funsigned-char  (GCC/Clang)   /J  (MSVC)
 *
 * The game data taken from the player's own SC3.EXE also contains 32-bit
 * pointers, which is why the build is 32-bit by default (see cmake/Sc3Platform).
 */
#ifndef SC3_TYPES_H
#define SC3_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <assert.h>

#ifdef __cplusplus
#error "The portable core is C11. Compile it as C, or wrap it in extern \"C\"."
#endif

/* --- value model of the original ----------------------------------------- */
_Static_assert(sizeof(char) == 1, "char is not 8 bits");
_Static_assert(sizeof(short) == 2, "short is not 16 bits");
_Static_assert(sizeof(int) == 4, "the game value model requires a 32-bit int");
_Static_assert((char)255 > 0,
               "char must be UNSIGNED: build with -funsigned-char (GCC/Clang) or /J (MSVC)");

/* --- packing --------------------------------------------------------------
 * The original uses `#pragma pack(1)` around every struct that is stored in the
 * game's data or in a save file; MSVC, GCC and Clang all accept the same
 * spelling, so the game headers can be reused as they are. */
#if defined(_MSC_VER)
#define SC3_PACK_PUSH __pragma(pack(push, 1))
#define SC3_PACK_POP  __pragma(pack(pop))
#else
#define SC3_PACK_PUSH _Pragma("pack(push, 1)")
#define SC3_PACK_POP  _Pragma("pack(pop)")
#endif

/* --- calling convention ---------------------------------------------------
 * `__watcall`/`__cdecl` of wcc386 only ever affected the generated code, never
 * the semantics, so in the port they collapse to the host's default.  Keeping
 * the macro lets a ported prototype be pasted from ../src unchanged. */
#define __watcall
#ifndef __cdecl
#define __cdecl
#endif

/* --- helpers -------------------------------------------------------------- */
#define SC3_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
#define SC3_UNUSED(x)    ((void)(x))
#define SC3_MIN(a, b)    ((a) < (b) ? (a) : (b))
#define SC3_MAX(a, b)    ((a) > (b) ? (a) : (b))
#define SC3_CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))

#if defined(_MSC_VER)
#define SC3_NOINLINE __declspec(noinline)
#define SC3_NORETURN __declspec(noreturn)
#define SC3_RESTRICT __restrict
#else
#define SC3_NOINLINE __attribute__((noinline))
#define SC3_NORETURN __attribute__((noreturn))
#define SC3_RESTRICT restrict
#endif

/* Address of a game variable inside the data object loaded from SC3.EXE.
 * The original reaches its globals as `dat_0XXXXXX`; the port resolves the same
 * virtual address inside the loaded data image (see sc3_data.h). */
typedef uint32_t sc3_va;

#endif /* SC3_TYPES_H */
