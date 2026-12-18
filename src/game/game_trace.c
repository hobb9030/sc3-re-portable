/* The trace of the game's state - the port's half of the differential oracle.
 *
 * Why it exists: every ported function is verified *locally* (`equiv.py` on one
 * function, or a self test on the numbers of the image), and nothing verifies
 * the port against a *running* copy of the game.  A trace turns "the port feels
 * wrong" into a diff: both sides write one line per frame, and the first line
 * that differs is the frame and the field where the behaviours parted.
 *
 * Format (text, LF, one record per line, `#` starts a comment):
 *
 *   # sc3trace 1
 *   H <what> key=value ...        the run's settings (side, seed, fleet, ...)
 *   F <frame> key=value ...       one frame: the state after it was simulated
 *   B <frame> key=value ...       a battle begins (the RNG is reseeded here)
 *
 * The fields of an `F` line are the ones both sides can produce: the RNG state
 * (`rng`), the game clock (`day`, `time`), the interface mode, and the melee's
 * own counters and a hash of its object list.  `tools/oracle/compare.py` reads
 * two traces and reports the first divergence - see
 * `portable_docs/ORACLE.md`.
 *
 * The trace is off unless `--trace FILE` asks for it, and it never changes the
 * game: `game_trace_line` formats into a buffer and appends a newline.
 */
#include "game_trace.h"

#include <stdarg.h>
#include <stdio.h>

static FILE *trace_file;
static int trace_lines;

int game_trace_open(const char *path)
{
    if (path == NULL)
        return -1;
    if (trace_file != NULL)
        game_trace_close();
    trace_file = fopen(path, "wb");
    if (trace_file == NULL)
        return -1;
    trace_lines = 0;
    fprintf(trace_file, "# sc3trace 1\n");
    return 0;
}

void game_trace_close(void)
{
    if (trace_file != NULL) {
        fflush(trace_file);
        fclose(trace_file);
        trace_file = NULL;
    }
}

int game_trace_enabled(void)
{
    return trace_file != NULL;
}

int game_trace_line_count(void)
{
    return trace_lines;
}

void game_trace_line(const char *fmt, ...)
{
    va_list ap;

    if (trace_file == NULL)
        return;
    va_start(ap, fmt);
    vfprintf(trace_file, fmt, ap);
    va_end(ap);
    fputc('\n', trace_file);
    trace_lines++;
}
