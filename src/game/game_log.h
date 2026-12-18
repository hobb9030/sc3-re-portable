/* The port's run log and its breadcrumbs - see game_log.c.
 *
 * PORT-ONLY.  Two instruments for "where was the game when it died":
 *
 *   game_log(...)    one line in `sc3_portable.log` (flushed at once, so the
 *                    file survives a crash): screens entered, conversations,
 *                    battles, saves and loads, story events.
 *   game_crumb(...)  a breadcrumb: one entry in an in-memory ring of the last
 *                    256 steps (no I/O, cheap enough for every event the
 *                    interface dispatches).  The crash report prints the ring
 *                    (game_crash.c), oldest first, so the last line is the step
 *                    the game was in when it crashed.
 *
 * Both are no-ops until something is recorded; the log file is opened by the
 * driver (`game_log_open`), the ring needs nothing.
 */
#ifndef SC3_GAME_LOG_H
#define SC3_GAME_LOG_H

#include <stdio.h>

/* Opens (truncates) the log file.  0 on success, -1 when it cannot be created
 * (the log then stays off; the breadcrumbs still work). */
int  game_log_open(const char *path);
void game_log_close(void);
const char *game_log_path(void);     /* "" while no file is open */
FILE *game_log_file(void);           /* NULL while no file is open */

/* A line of the log, prefixed with the time since the log was opened. */
void game_log(const char *fmt, ...);

/* A breadcrumb: a short text (copied, cut at 55 characters). */
void game_crumb(const char *fmt, ...);

/* The same, but a run of crumbs with one TAG (non-zero) in a row keeps one
 * entry: the newest text and a repeat count - so 500 mouse moves do not push
 * everything else out of the ring. */
void game_crumb_tagged(unsigned tag, const char *fmt, ...);

/* Writes the last N breadcrumbs, oldest first, one per line, each prefixed
 * with PREFIX.  Used by the crash report; safe to call at any time. */
void game_crumb_dump(FILE *f, const char *prefix, int last_n);

/* Milliseconds since the log/crumbs started (the port's own wall clock). */
unsigned long game_log_ms(void);

#endif /* SC3_GAME_LOG_H */
