/* The 100 Hz clock and the 25 fps frame pacing of the original. */
#include "sc3/sc3_clock.h"

static uint32_t clock_base_ms;
static uint32_t clock_now_ms;
static uint32_t frame_base_ms;
static uint32_t ticks_value;
static int      frame_skip_armed;
/* PORT-ONLY: the backend's own clock, when it has one (see sc3_clock.h). */
static uint32_t (*clock_source)(void);

void sc3_clock_set_source(uint32_t (*fn)(void))
{
    clock_source = fn;
}

/* What "now" is: the source's own reading when the backend ticks by itself, the
 * last value fed in otherwise. */
static uint32_t clock_now(void)
{
    return clock_source != NULL ? clock_source() : clock_now_ms;
}

void sc3_clock_reset(uint32_t now_ms)
{
    clock_base_ms = now_ms;
    clock_now_ms = now_ms;
    frame_base_ms = now_ms;
    ticks_value = 0;
    frame_skip_armed = 0;
}

void sc3_clock_update(uint32_t now_ms)
{
    /* A backend clock that went backwards (a wrap, or a reset after a mode
     * switch) restarts the base instead of producing huge tick counts. */
    if (now_ms < clock_now_ms)
        clock_base_ms = now_ms;
    clock_now_ms = now_ms;
    ticks_value = (now_ms - clock_base_ms) / (1000u / SC3_TICKS_PER_SEC);
}

uint32_t sc3_ticks(void)
{
    if (clock_source != NULL)
        return (clock_now() - clock_base_ms) / (1000u / SC3_TICKS_PER_SEC);
    return ticks_value;
}

uint32_t sc3_clock_ms(void)
{
    return clock_now() - clock_base_ms;
}

int sc3_frame_due(uint32_t now_ms)
{
    if (now_ms - frame_base_ms < (uint32_t)SC3_FRAME_MS)
        return 0;
    frame_base_ms += SC3_FRAME_MS;
    /* The original drops a late frame instead of running two back to back
     * (melee_frame_step); this is that rule, expressed on the accumulator. */
    if (now_ms - frame_base_ms >= (uint32_t)SC3_FRAME_MS) {
        frame_base_ms = now_ms;
        frame_skip_armed = 1;
    }
    return 1;
}

void sc3_frame_mark_skipped(void)
{
    if (frame_skip_armed) {
        frame_skip_armed = 0;
        return;
    }
    frame_base_ms += SC3_FRAME_MS;
}
