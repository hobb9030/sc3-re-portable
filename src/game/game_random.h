/* The game's random generator - ../src 0x061716, 0x06171C and 0x061740.
 *
 * The original has three tiny functions around one variable of the image:
 *
 *   0x061716  `return &dat_0dbcb4` - the address of the state
 *   0x06171C  the C runtime's `rand`:
 *                 s = s * 0x41C64E6D + 0x3039;  return (s >> 16) & 0x7FFF;
 *   0x061740  `srand`: `*state = seed`
 *
 * The disassembly at 0x061716 is `mov eax, 0xdbcb4`, so the state is a *data
 * variable of the game* and not a host global: binding it means every ported
 * caller draws the one sequence the original draws.  That matters because the
 * sequence is shared by the planet surface (`plasma_map_generate`), the colony
 * screen positions (`colony_create`), the dialogue slots, `melee_rand` and the
 * battle.
 *
 * Who seeds it, in the original: `rng_seed_from_time` (0x2EEC0) and
 * `init_game_paths` (0x12EA0) once per game, `melee_starfield_init` (0x478D0),
 * `net_sync_control_state` (0x42170) and - the one this port needs for the
 * orbit view - `orbit_draw_planet_surface` (0x1DED0), which seeds per planet
 * with `current_system * 0xE1 + orbit_planet`, so a surface is reproducible.
 *
 * `melee_rand` (0x041FD0) is the network wrapper around 0x06171C: with a link
 * active it returns 0 unless the caller insists on real randomness.  Ported
 * with the same signature; a non-networked game always takes the local path.
 */
#ifndef SC3_GAME_RANDOM_H
#define SC3_GAME_RANDOM_H

#include "sc3/sc3_data.h"

#define SC3_RAND_STATE_VA   0x000DBCB4u   /* the state 0x061716 returns        */
#define SC3_NET_ACTIVE_VA   0x000C2876u   /* dat_000c2876: a link is active    */

/* Binds the generator's state inside the loaded image.  Returns 0, or -1 when
 * the variable is not there (the port then keeps a local state, which is the
 * same arithmetic - only not the same sequence as the image's other callers). */
int  random_init_world(const sc3_data *data);
void random_unbind(void);          /* PORT-ONLY: before the image is closed */

/* The bound state, for a test that wants to see it move.  NULL before
 * `random_init_world`. */
unsigned *rand_state_ptr(void);

/* The generator's value right now (the image's variable when it is bound, the
 * port's own fallback before that).  The oracle's trace prints it, so two runs
 * can be told apart by the sequence and not only by the seed. */
unsigned rand_value(void);

int  sub_06171c(void);                    /* 0x06171C: rand                    */
void sub_061740(int seed);                /* 0x061740: srand                   */
unsigned melee_rand(char local);          /* 0x041FD0: ../src/net.c            */

/* The port's drivers and tests seed through the game's own door. */
void hooks_seed_rng(unsigned seed);

#endif /* SC3_GAME_RANDOM_H */
