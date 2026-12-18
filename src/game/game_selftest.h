/* Self tests of the ported game layer (video, memory, drawing, blitting). */
#ifndef SC3_GAME_SELFTEST_H
#define SC3_GAME_SELFTEST_H

#include "sc3/sc3_types.h"

/* Runs the checks; returns the number of failures and prints them on stderr.
 * *checks is incremented by the number of checks performed. */
int game_selftest_run(int verbose, int *checks);

#endif /* SC3_GAME_SELFTEST_H */
