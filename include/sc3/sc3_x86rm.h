/* A small 16-bit real-mode x86 interpreter: enough of an 80186 to run the
 * game's own AIL3 MDI music driver (`SBLASTER.MDI`, `OPL3.MDI`, ...) the way
 * AIL's `AIL_call_driver` (SC3.EXE 0x71003) runs it through DPMI's "simulate
 * real-mode interrupt".  PORT-ONLY: the driver is a file of the user's game
 * directory, not reconstructed code - see portable_docs/AUDIO-SOURCES.md.
 *
 * What it is:
 *   - the 8086 integer instruction set plus the 80186 additions (PUSHA/POPA,
 *     PUSH imm, IMUL imm, shifts by imm, ENTER/LEAVE, INS/OUTS, BOUND), in
 *     real mode, with a 1 MB + 64 KB flat memory (no A20 wrap);
 *   - no FPU, no protected mode, no 32-bit operand or address prefixes: an
 *     instruction outside the set stops the run with a message in `error`,
 *     it never crashes the host;
 *   - IN/OUT and INT go to host callbacks (an INT the host does not take goes
 *     through the interrupt vector table, as on the hardware).
 *
 * Flags are computed eagerly, the undefined ones the way a 386+ leaves them
 * for the common cases (AF after logic = 0).  Compiled C code does not branch
 * on undefined flags, and the driver is compiled C plus a little assembly.
 */
#ifndef SC3_X86RM_H
#define SC3_X86RM_H

#include "sc3_types.h"

#define SC3_X86RM_MEM_SIZE 0x110000u      /* 1 MB + the 64 KB above FFFF:0000 */

/* register numbers in the x86 encoding order */
enum { SC3_AX, SC3_CX, SC3_DX, SC3_BX, SC3_SP, SC3_BP, SC3_SI, SC3_DI };
enum { SC3_ES, SC3_CS, SC3_SS, SC3_DS };

#define SC3_FLAG_CF 0x0001u
#define SC3_FLAG_PF 0x0004u
#define SC3_FLAG_AF 0x0010u
#define SC3_FLAG_ZF 0x0040u
#define SC3_FLAG_SF 0x0080u
#define SC3_FLAG_TF 0x0100u
#define SC3_FLAG_IF 0x0200u
#define SC3_FLAG_DF 0x0400u
#define SC3_FLAG_OF 0x0800u

typedef struct sc3_x86rm sc3_x86rm;

/* An IN: return the byte the port reads.  An OUT: the byte written. */
typedef uint8_t (*sc3_x86rm_in_fn)(void *user, uint16_t port);
typedef void (*sc3_x86rm_out_fn)(void *user, uint16_t port, uint8_t value);
/* An INT n: return 1 when the host serviced it (the registers it left are
 * what the program sees after the INT), 0 to take the vector in memory. */
typedef int (*sc3_x86rm_int_fn)(void *user, sc3_x86rm *cpu, uint8_t n);

struct sc3_x86rm {
    uint16_t r[8];                  /* AX CX DX BX SP BP SI DI          */
    uint16_t seg[4];                /* ES CS SS DS                      */
    uint16_t ip;
    uint16_t flags;
    uint8_t *mem;                   /* SC3_X86RM_MEM_SIZE bytes          */
    sc3_x86rm_in_fn in;
    sc3_x86rm_out_fn out;
    sc3_x86rm_int_fn intr;
    void *user;
    uint32_t steps;                 /* instructions executed, in total  */
    int halted;                     /* the last run ended on HLT        */
    char error[96];                 /* why the last run stopped, or ""  */
};

/* Zeroes the registers and binds the memory (the caller owns it). */
void sc3_x86rm_init(sc3_x86rm *cpu, uint8_t *mem);

/* Runs from CS:IP until an HLT (returns 0), an instruction it does not know,
 * an unhandled INT with an empty vector, a divide error, or `max_steps`
 * instructions (returns -1, `error` says which and where). */
int sc3_x86rm_run(sc3_x86rm *cpu, uint32_t max_steps);

/* Linear address of seg:off (real mode: seg * 16 + off). */
static inline uint32_t sc3_x86rm_linear(uint16_t seg, uint16_t off)
{
    return ((uint32_t)seg << 4) + off;
}

#endif /* SC3_X86RM_H */
