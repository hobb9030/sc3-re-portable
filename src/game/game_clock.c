/* The game clock - see game_clock.h. */
#include "game_clock.h"

#include "game_colony.h"     /* world_time_ptr, world_day_ptr */
#include "game_hooks.h"      /* get_ticks */

static int clock_speed;                  /* units per tick, *256             */
static int clock_ticks;                  /* get_ticks() at the last advance  */
static int clock_frac;                   /* the sub-unit remainder           */
static char clock_paused;

int *clock_speed_ptr(void)
{
    return &clock_speed;
}

int *clock_ticks_ptr(void)
{
    return &clock_ticks;
}

int *clock_frac_ptr(void)
{
    return &clock_frac;
}

char clock_is_paused(void)
{
    return clock_paused;
}

/* 0x29160: a new game starts at day 0 with speed 400 and the clock running. */
void clock_reset(void)
{
    if (world_day_ptr() != NULL)
        *world_day_ptr() = 0;
    if (world_time_ptr() != NULL)
        *world_time_ptr() = 0;
    clock_speed = 400;
    clock_resume();
}

void clock_pause(void)
{
    clock_paused = 1;
}

void clock_resume(void)
{
    clock_ticks = get_ticks();
    clock_paused = 0;
}

int clock_get_speed(void)
{
    return clock_speed;
}

void clock_set_speed(int speed)
{
    clock_speed = speed;
}

/* 0x29240: `world_time += dt * speed / 256`, the remainder kept for the next
 * call so slow speeds still add up.  The tick counter follows even while the
 * clock is paused, which is why a pause does not produce a jump on resume. */
void clock_advance(void)
{
    int dt;

    if (!clock_paused) {
        dt = get_ticks() - clock_ticks;
        if (dt > 0) {
            clock_frac += dt * clock_speed;
            if (world_time_ptr() != NULL)
                *world_time_ptr() += clock_frac >> 8;
            clock_frac &= 0xFF;
            if (world_day_ptr() != NULL && world_time_ptr() != NULL)
                *world_day_ptr() = *world_time_ptr() >> 16;
        }
    }
    clock_ticks = get_ticks();
}
