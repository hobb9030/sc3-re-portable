/* The game clock - ../src/clock.c (SC3.EXE 0x29140-0x2929F).
 *
 * Game time is not the wall clock: every timer tick adds `clock_speed / 256`
 * units to `world_time` (0x0E5824) and the day is its high half
 * (`world_day` = world_time >> 16, 0x0E5820).  A new game starts at speed 400,
 * date 0; pausing freezes the accumulation but keeps the tick counter current,
 * so resuming does not jump.
 *
 * The two save-chunk functions of the module (`save_chunk_golb`/`load_chunk_golb`
 * over the 159-entry `golb_table`) arrive with the save system.
 */
#ifndef SC3_GAME_CLOCK_H
#define SC3_GAME_CLOCK_H

#include "sc3/sc3_types.h"

void clock_reset(void);                  /* date 0, speed 400, running        */
void clock_pause(void);
void clock_resume(void);
char clock_is_paused(void);
int  clock_get_speed(void);
void clock_set_speed(int speed);
/* 0x29240: fold the ticks since the last call into the game time */
void clock_advance(void);

/* the state, for the loop and the tests */
int *clock_speed_ptr(void);
int *clock_ticks_ptr(void);
int *clock_frac_ptr(void);

#endif /* SC3_GAME_CLOCK_H */
