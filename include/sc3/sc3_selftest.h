/* Self tests of the portable core.
 *
 * The same checks run from `sc3_portable --selftest` and from ctest, so there is
 * one definition of "the core works".  The data-layer check needs a copy of
 * SC3.EXE; when it is absent the suite reports it as skipped rather than failed
 * (the tests never require game files to be present).
 */
#ifndef SC3_SELFTEST_H
#define SC3_SELFTEST_H

#include "sc3_types.h"

/* Return codes of sc3_selftest_run(). */
#define SC3_SELFTEST_OK      0
#define SC3_SELFTEST_FAILED  1
#define SC3_SELFTEST_SKIPPED 77

/* Finds SC3.EXE: $SC3_ROOT/sc3_game/SC3.EXE, then the directory given, then a
 * few well known relative locations.  Writes the path into out; returns 1 when
 * found. */
int sc3_selftest_find_exe(const char *hint_dir, char *out, size_t cap);

/* Same for the game's CD data: looks for STAR000.PIC in the directory given,
 * in $SC3_ROOT/sc3_data and, walking up from the working directory, in
 * sc3_data/ and DOSBox-X/sc3_run/. */
int sc3_selftest_find_pic(const char *hint_dir, char *out, size_t cap);

/* Runs every check.  Returns SC3_SELFTEST_OK, SC3_SELFTEST_FAILED when any
 * check failed, or SC3_SELFTEST_SKIPPED when nothing could be checked at all. */
int sc3_selftest_run(const char *data_hint, int verbose);

#endif /* SC3_SELFTEST_H */
