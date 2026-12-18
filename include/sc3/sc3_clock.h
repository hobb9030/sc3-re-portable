/* The 100 Hz clock and the 25 fps frame pacing of the original.
 *
 * The game times everything from a PIT-based 100 Hz counter (../src/pit.c) and
 * the AIL timer; a battle frame is 40 ms and a late frame is skipped once
 * (../src/mframe.c).  The port keeps the same tick semantics on top of whatever
 * millisecond clock the backend provides, so ported logic that compares ticks
 * keeps working.
 */
#ifndef SC3_CLOCK_H
#define SC3_CLOCK_H

#include "sc3_types.h"

#define SC3_TICKS_PER_SEC 100
#define SC3_FRAME_MS      40    /* 25 fps, the battle frame of the original */

/* Feed the backend's millisecond clock; advances the 100 Hz tick counter. */
void     sc3_clock_update(uint32_t now_ms);

/* A *real* backend's clock ticks on its own, exactly as the original's PIT does
 * (`../src/pit.c` counts while the game works, not while somebody pumps it).
 * That matters for the original's busy waits - `../src/mframe.c` paces a battle
 * frame with `while (get_ticks() < NEXT_FRAME());` - which spin on a clock that
 * no pump advances: in a `--play` battle nothing calls `ui_get_event`, so the
 * port's clock stood still and the wait never ended.  A test (or the headless
 * backend, whose virtual clock moves one 40 ms frame per poll) installs no
 * source and keeps driving time through `sc3_clock_update`. */
void     sc3_clock_set_source(uint32_t (*fn)(void));

uint32_t sc3_ticks(void);          /* 100 Hz ticks since start                */
uint32_t sc3_clock_ms(void);       /* milliseconds since start                */
void     sc3_clock_reset(uint32_t now_ms);

/* Frame pacing: returns non-zero when the next 40 ms frame is due.
 * `skip_once` reproduces the original's behaviour of dropping a late frame
 * instead of running two frames back to back. */
int  sc3_frame_due(uint32_t now_ms);
void sc3_frame_mark_skipped(void);

#endif /* SC3_CLOCK_H */
