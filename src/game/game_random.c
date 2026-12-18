/* The game's random generator - see game_random.h. */
#include "game_random.h"

#include <time.h>   /* rng_seed_from_time */

static unsigned *rand_state;              /* the image's variable (0x0DBCB4) */
static unsigned rand_state_local;         /* until random_init_world ran     */

static unsigned *state(void)
{
    return rand_state != NULL ? rand_state : &rand_state_local;
}

int random_init_world(const sc3_data *data)
{
    rand_state = (unsigned *)sc3_data_at_n(data, SC3_RAND_STATE_VA, sizeof(unsigned));
    return rand_state != NULL ? 0 : -1;
}

/* PORT-ONLY: back to the module's own variable, for a caller that is about to
 * close the image the state was bound to (each self test opens its own) */
void random_unbind(void)
{
    rand_state = NULL;
}

unsigned *rand_state_ptr(void)
{
    return rand_state;
}

/* The value the generator is on right now - the image's variable when it is
 * bound, the port's own before that.  The trace of the oracle prints it, and a
 * test can tell "the same sequence" from "the same seed". */
unsigned rand_value(void)
{
    return *state();
}

/* 0x06171C: `imul edx, [eax], 0x41C64E6D / add edx, 0x3039 / mov [eax], edx /
 * shr eax, 16 / and eax, 0x7FFF`.  The multiply is 32-bit and wraps, exactly as
 * the original's does. */
int sub_06171c(void)
{
    unsigned *s = state();
    unsigned v = *s * 0x41C64E6Du + 0x3039u;

    *s = v;
    return (int)((v >> 16) & 0x7FFFu);
}

/* 0x061740: `*state = seed`, nothing else. */
void sub_061740(int seed)
{
    *state() = (unsigned)seed;
}

/* 0x041FD0: ../src/net.c's wrapper.  `dat_000c2876` is the "a link is active"
 * flag; with no netplay in the port it is 0 and the generator always runs. */
unsigned melee_rand(char local)
{
    (void)local;
    return (unsigned)sub_06171c();
}

void hooks_seed_rng(unsigned seed)
{
    sub_061740((int)seed);
}

/* --- ../src/wip/plcfgwip.c: the seed from the clock ----------------------
 * `rng_seed_from_time` (0x2EEC0) seeds the generator with `time(NULL)`, and
 * doubles a seed of exactly 1 (the original guards against its own "unset"
 * value).  It sits next to `load_player_configs` in the reconstruction; the
 * port keeps it here, with the rest of the generator. */
static long rng_seed;

void rng_seed_from_time(void)
{
    time_t t;

    time(&t);
    rng_seed = (long)t;   /* the original's `long`, which is `time_t` in DOS */
    if (rng_seed == 1)
        rng_seed *= 2;
    sub_061740((int)rng_seed);
}

long rng_seed_get(void)
{
    return rng_seed;
}
