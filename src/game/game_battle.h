/* The automatic battle of two fleets - ../src/battauto.c (battle_autoresolve,
 * SC3.EXE 0x2CC00-0x2CD9F) and ../src/battduel.c (battle_duel_round,
 * 0x2CDA0-0x2CEAF).
 *
 * These are the two pieces of the battle that need no screen and no player: the
 * story's fleets meet, `sub_010720` calls `battle_autoresolve`, and the fleets
 * fight it out over the 29 x 29 table of `battle_matrix` at 0x0C0B68 - one
 * unsigned byte of "who is stronger" for every pair of ship classes.  The
 * player's own battle (mship*.c, 344 functions) is a different subsystem.
 *
 * The matrix is the game's own data, so `battle_init_world` binds it.
 */
#ifndef SC3_GAME_BATTLE_H
#define SC3_GAME_BATTLE_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "game_fleet.h"

#define SC3_BATTLE_MATRIX_VA 0x000C0B68u   /* unsigned char[29][29] */
#define SC3_SHIP_CLASSES     29

int  battle_init_world(const sc3_data *data);
int  battle_world_ready(void);

/* The matrix, for the tests and for whatever reads it later. */
unsigned char (*battle_matrix_ptr(void))[SC3_SHIP_CLASSES];

/* 0x2CC00: two fleets fight until one of them is gone.  The winner stays, the
 * loser is destroyed; nothing is returned. */
void battle_autoresolve(int a, int b);

/* 0x2CDA0: one exchange between two ships - both lose crew, and the answer is
 * whether the second one lost the exchange. */
char battle_duel_round(struct ship *a, struct ship *b);

#endif /* SC3_GAME_BATTLE_H */
