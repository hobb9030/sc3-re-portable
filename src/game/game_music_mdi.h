/* The game's AIL3 MDI music driver (`SBLASTER.MDI`, `OPL3.MDI`, ...), run by
 * the port's real-mode interpreter (sc3/sc3_x86rm.h).
 *
 * PORT-ONLY.  The driver is a file of the user's game directory; AIL loaded it
 * into conventional memory and called it through DPMI's "simulate real-mode
 * interrupt" (`AIL_call_driver` 0x71003 -> FUN_0007e037 0x7E037).  This module
 * is that call and the machine around it:
 *
 *   - `mdi_open` reads MDI.INI the way AIL_API_read_INI's parser (FUN_0007e508
 *     0x7E508) does, loads the driver it names (or OPL3.MDI / SBLASTER.MDI when
 *     there is none) and runs AIL_install_driver's part (FUN_0007e7e9 0x7E7E9:
 *     busy = 0, the handle number, message 0x300);
 *   - `mdi_call` is FUN_0007e037: AX = the message, BX = the handle at
 *     image+0x32, CX/DX/SI/DI = words 2..5 of the in-parameters, and the six
 *     words AX..DI back as the out-parameters; the result is AX, sign-extended;
 *   - the INT 21h file services the driver uses for its timbre bank (open,
 *     read, lseek, close of `SAMPLE.<ext>` in the game directory);
 *   - the OPL ports: every OUT goes to `on_write` as an OPL3 register write
 *     (bank 1 for the high ports), and IN of a status port answers the way an
 *     OPL3 does (the driver's detection starts timer 1 and expects 0xC0).
 */
#ifndef GAME_MUSIC_MDI_H
#define GAME_MUSIC_MDI_H

#include "sc3/sc3_x86rm.h"

#include <stdio.h>

#define MDI_SEG      0x0100u            /* the driver image's segment            */
#define MDI_FILES    8

/* An OPL register write (reg 0x000..0x1FF) and every raw OUT, for the log. */
typedef void (*mdi_write_fn)(void *user, uint16_t reg, uint8_t value);
typedef void (*mdi_out_fn)(void *user, uint16_t port, uint8_t value);
/* Every driver call, before it runs (message, CX). */
typedef void (*mdi_call_fn)(void *user, uint16_t msg, uint16_t cx);

typedef struct mdi_driver {
    sc3_x86rm cpu;
    uint8_t *mem;                       /* SC3_X86RM_MEM_SIZE bytes               */
    uint32_t image_size;
    char name[16];                      /* the driver's file name (upper case)   */
    char game_dir[512];
    int16_t ini_io[4];                  /* MDI.INI: IO_ADDR, IRQ, DMA_8, DMA_16  */
    uint16_t io;                        /* the base the driver was given         */
    int timer_hz;                       /* its own service rate (0x302), 0 = none */
    /* the OPL status port */
    uint8_t opl_addr[2];
    uint8_t st_flags, st_run, st_mask, st_addr;
    /* DOS files */
    FILE *files[MDI_FILES];
    /* where the writes go */
    mdi_write_fn on_write;
    mdi_out_fn on_out;
    mdi_call_fn on_call;
    void *user;
    uint32_t calls;
    int failed;                         /* a run stopped: the driver is dead     */
    char error[160];
} mdi_driver;

/* Loads the driver named by MDI.INI in `game_dir` (or `name` when not NULL)
 * and runs message 0x300.  Returns 0, or -1 with `error` set.  The hooks
 * (`on_write`, `on_out`, `on_call`, `user`) are kept: set them before. */
int  mdi_open(mdi_driver *d, const char *game_dir, const char *name);
void mdi_close(mdi_driver *d);

/* One call through the driver's INT 66h entry.  `in`/`out` are AIL's six-word
 * parameter blocks (either may be NULL).  Returns AX as a signed value. */
int  mdi_call(mdi_driver *d, uint16_t msg, const uint16_t *in, uint16_t *out);

/* The image's bytes, by offset inside the driver segment. */
uint8_t *mdi_image(mdi_driver *d, uint16_t off);
uint16_t mdi_peek16(const mdi_driver *d, uint32_t lin);
void     mdi_poke16(mdi_driver *d, uint32_t lin, uint16_t v);
/* A real-mode far pointer (seg << 16 | off) as a linear address. */
uint32_t mdi_far_to_linear(uint32_t far);

#endif /* GAME_MUSIC_MDI_H */
