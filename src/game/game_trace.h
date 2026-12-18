/* The trace of the game's state - see game_trace.c and portable_docs/ORACLE.md.
 *
 * Off by default: the drivers turn it on with `--trace FILE`, and the self test
 * writes one to a scratch file and reads it back.
 */
#ifndef SC3_GAME_TRACE_H
#define SC3_GAME_TRACE_H

#include "sc3/sc3_types.h"

/* Opens (or truncates) PATH and writes the header.  0 on success, -1 when the
 * file cannot be created (the trace stays off). */
int  game_trace_open(const char *path);
void game_trace_close(void);
int  game_trace_enabled(void);
int  game_trace_line_count(void);

/* Appends one line.  A no-op while the trace is off, so a caller may sprinkle
 * its points anywhere without a cost at run time. */
void game_trace_line(const char *fmt, ...);

#endif /* SC3_GAME_TRACE_H */
